"""
Dire Maul build WP-D8, Prince Tortheldrin: source/npcs/dire_maul/prince_tortheldrin.py against the fight's C++
(modules/mod-dungeon-bosses src/DireMaul/PrinceLogic.h, boss_prince_tortheldrin_rework.cpp) and its rev
(data/sql/updates/pending_db_world/rev_prince_tortheldrin_dire_maul.sql).

Checks:
  - every spell id equals PrinceLogic.h's and sits in the prince slice; the Stream Source's id agrees;
  - the bars are not kickable, with the spec's cast times; the drink and the beam are channels;
  - the fire burn is a 4 s refflat PERIODIC_DAMAGE at 2% / 3%; the chills are the spec's slows;
  - the arcane enchant ignores Physical armor; Borrowed Power, Stolen Power and Starved carry the spec's percents;
  - the Counterspell locks are INTERRUPT_CAST with 4 s / 6 s durations; the hits are resolve copies;
  - the boss binds the script the C++ registers, with the s3.6 health modifier;
  - the rev drops his SmartAI rows 2-7 and writes text groups 1-8.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_prince.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_dire_maul_kit as skeleton  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
LOGIC = MODULE_DIR / "PrinceLogic.h"
BOSS = MODULE_DIR / "boss_prince_tortheldrin_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_prince_tortheldrin_dire_maul.sql"

_AURA_DUMMY = 4
_AURA_PERIODIC_DAMAGE = 3
_AURA_MOD_DECREASE_SPEED = 33
_AURA_MOD_DAMAGE_PERCENT_DONE = 79
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_AURA_MOD_TARGET_RESISTANCE = 123
_AURA_MOD_HEALING_DONE_PERCENT = 136
_EFFECT_SCHOOL_DAMAGE = 2
_EFFECT_INTERRUPT_CAST = 68
_SCHOOL_FIRE = 4             # the row's school is a mask (1 << SpellSchools)
_SCHOOL_FROST = 16
_SCHOOL_ARCANE = 64

_NAMES = (
    "ENCHANT_FIRE", "ENCHANT_FROST", "ENCHANT_ARCANE", "BLADE_BURN", "BLADE_CHILL", "FLAME_SWEEP", "FLAME_SWEEP_HIT",
    "FROST_LANCE", "FROST_LANCE_HIT", "FROST_LANCE_SLOW", "ARCANE_STEP_BLINK", "ARCANE_STEP", "ARCANE_STEP_HIT",
    "DRAUGHT", "STREAM_BEAM", "STREAM_HIT", "BORROWED_POWER", "STOLEN_POWER", "OVERCHARGED", "STARVED",
    "COUNTERSPELL", "COUNTER_LOCK", "COUNTER_LOCK_H", "COUNTER_HIT", "STREAM_SPOT",
)


def _logic_offset(name: str) -> int:
    found = re.findall(rf"\bSPELL_{name}\s*=\s*kSpellsPrince\.first \+ (\d+),", LOGIC.read_text())
    assert len(found) == 1, (name, found)
    return int(found[0])


def _logic_int(name: str) -> int:
    found = re.findall(rf"\b{name}\s*=\s*(\d+)[;,]", LOGIC.read_text())
    assert len(found) == 1, (name, found)
    return int(found[0])


def _field(effect, name):
    return effect[name] if isinstance(effect, dict) else getattr(effect, name)


def _effects(row) -> list:
    return [row[k] for k in ("effect1", "effect2", "effect3") if row.get(k)]


def _raw(row, key, default=0):
    return int(row["raw_overrides"].get(key, default))


class PrinceDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.common = skeleton._common()
        cls.reg = skeleton._load()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells}
        cls.creatures = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.bound = {(int(r["spell_id"]), r["ScriptName"]) for r in cls.reg.spell_script_names}
        cls.src = (skeleton.PACKAGE / "prince_tortheldrin.py").read_text()

    def _id(self, name: str) -> int:
        found = re.findall(rf"^{name} = (\d+)", self.src, re.M)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def _spell(self, name: str):
        return self.spells[self._id(name)]

    def _eff(self, name: str, index: int = 0):
        return _effects(self._spell(name))[index]

    def test_ids_agree_and_sit_in_the_slice(self):
        first, last = self.common.SPELL_SLICES["prince"]
        self.assertEqual(first, 217780)
        for name in _NAMES:
            with self.subTest(name=name):
                value = self._id(name)
                self.assertEqual(value, first + _logic_offset(name))
                self.assertTrue(first <= value <= last)
                self.assertIn(value, self.spells)
        self.assertEqual(_logic_int("kSpellsUsed"), len(_NAMES))
        npc = self._id("NPC_STREAM_SOURCE")
        self.assertEqual(npc, _logic_int("NPC_STREAM_SOURCE"))
        self.assertIn(npc, self.creatures)
        self.assertTrue(301675 <= npc <= 301679)
        self.assertEqual(self.creatures[npc]["ScriptName"], "")

    def test_bars(self):
        for name, cast_ms in (("FLAME_SWEEP", 2000), ("FROST_LANCE", 2000), ("ARCANE_STEP", 2000),
                              ("COUNTERSPELL", 2000)):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(int(row["cast_time_ms"]), cast_ms)
                self.assertEqual(_raw(row, "InterruptFlags"), 0)
                self.assertEqual(_raw(row, "PreventionType"), 0)
        for name, ms in (("DRAUGHT", 8000), ("STREAM_BEAM", 10000)):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(_raw(row, "AttributesEx") & 0x4, 0x4, "channeled")
                self.assertEqual(int(row["duration_ms"]), ms)
                self.assertEqual(_raw(row, "ChannelInterruptFlags"), 0)
        self.assertEqual(_raw(self._spell("STREAM_BEAM"), "SpellVisualID_1"), 12657)
        self.assertEqual(_raw(self._spell("ARCANE_STEP"), "SpellVisualID_1"), 8377)

    def test_enchants(self):
        for name in ("ENCHANT_FIRE", "ENCHANT_FROST", "ENCHANT_ARCANE"):
            with self.subTest(name=name):
                self.assertEqual(int(self._spell(name)["duration_ms"]), -1)
                self.assertNotEqual(_raw(self._spell(name), "SpellVisualID_1"), 0)
        arcane = self._eff("ENCHANT_ARCANE")
        self.assertEqual(int(_field(arcane, "apply_aura")), _AURA_MOD_TARGET_RESISTANCE)
        self.assertEqual(int(_field(arcane, "misc_value")), 1, "Physical")
        self.assertLessEqual(int(_field(arcane, "base_points")) + 1, -10000)
        burn = self._spell("BLADE_BURN")
        eff = _effects(burn)[0]
        self.assertEqual(int(_field(eff, "apply_aura")), _AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(_field(eff, "base_points")) + 1, 200)
        self.assertEqual(int(_field(eff, "amplitude")), 1000)
        self.assertEqual(_raw(burn, "EffectMiscValueB_1"), 300)
        self.assertEqual(int(burn["duration_ms"]), 4000)
        self.assertEqual(int(burn["school"]), _SCHOOL_FIRE)
        self.assertIn((self._id("BLADE_BURN"), "spell_dungeon_refflat_periodic"), self.bound)
        for name, pct in (("BLADE_CHILL", -30), ("FROST_LANCE_SLOW", -50)):
            with self.subTest(name=name):
                eff = self._eff(name)
                self.assertEqual(int(_field(eff, "apply_aura")), _AURA_MOD_DECREASE_SPEED)
                self.assertEqual(int(_field(eff, "base_points")) + 1, pct)
                self.assertEqual(int(self._spell(name)["duration_ms"]), 4000)

    def test_powers(self):
        borrowed = self._spell("BORROWED_POWER")
        eff = _effects(borrowed)[0]
        self.assertEqual(int(_field(eff, "apply_aura")), _AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(_field(eff, "base_points")) + 1, 15)
        self.assertEqual(int(borrowed["duration_ms"]), -1)
        self.assertEqual(_raw(borrowed, "CumulativeAura"), _logic_int("kBorrowedClientCap"))
        stolen = _effects(self._spell("STOLEN_POWER"))
        self.assertEqual([int(_field(e, "apply_aura")) for e in stolen],
                         [_AURA_MOD_DAMAGE_PERCENT_DONE, _AURA_MOD_HEALING_DONE_PERCENT])
        self.assertEqual([int(_field(e, "base_points")) + 1 for e in stolen], [20, 20])
        self.assertEqual(int(self._spell("STOLEN_POWER")["duration_ms"]), 15000)
        over = self._spell("OVERCHARGED")
        self.assertEqual(int(_field(_effects(over)[0], "apply_aura")), _AURA_DUMMY)
        self.assertEqual(int(over["duration_ms"]), 60000)
        self.assertEqual(int(over["dispel"]), 0)
        starved = self._spell("STARVED")
        eff = _effects(starved)[0]
        self.assertEqual(int(_field(eff, "apply_aura")), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(_field(eff, "base_points")) + 1, 25)
        self.assertEqual(int(starved["duration_ms"]), 8000)
        self.assertEqual(_raw(starved, "CumulativeAura"), 2)

    def test_counterspell_and_hits(self):
        for name, ms in (("COUNTER_LOCK", 4000), ("COUNTER_LOCK_H", 6000)):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(int(_field(_effects(row)[0], "type")), _EFFECT_INTERRUPT_CAST)
                self.assertEqual(int(row["duration_ms"]), ms)
        for name, school in (("FLAME_SWEEP_HIT", _SCHOOL_FIRE), ("FROST_LANCE_HIT", _SCHOOL_FROST),
                             ("ARCANE_STEP_HIT", _SCHOOL_ARCANE), ("STREAM_HIT", _SCHOOL_ARCANE),
                             ("COUNTER_HIT", _SCHOOL_ARCANE)):
            with self.subTest(name=name):
                hit = self._spell(name)
                self.assertEqual(int(hit["school"]), school)
                self.assertEqual(int(_field(_effects(hit)[0], "type")), _EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_raw(hit, "AttributesEx3") & 0x20000000, 0x20000000, "ignores caster modifiers")
                self.assertIn((self._id(name), "spell_boss_mechanics_resolve"), self.bound)

    def test_bindings(self):
        boss = self.edits[11486]
        self.assertEqual(boss["ScriptName"], "boss_prince_tortheldrin_rework")
        self.assertEqual(boss["AIName"], "")
        self.assertEqual(boss["CreatureImmunitiesId"], -251)
        self.assertAlmostEqual(boss["HealthModifier"] * 3144, 230000, delta=50)
        cpp = BOSS.read_text()
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_prince_tortheldrin_rework,", cpp)
        self.assertIn('DireMaulTest::RegisterBoss("prince"', cpp)

    def test_rev(self):
        sql = REV.read_text()
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 11486 AND `source_type` = 0 AND `id` "
                      "BETWEEN 2 AND 7;", sql)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 11486 AND `GroupID` BETWEEN 1 AND 8;", sql)
        groups = re.findall(r"^\(11486, (\d), 0, '", sql, re.M)
        self.assertEqual(sorted(int(g) for g in groups), list(range(1, _logic_int("kTextGroups"))))
        for line in sql.splitlines():
            self.assertLessEqual(len(line), 120, line)


if __name__ == "__main__":
    unittest.main()
