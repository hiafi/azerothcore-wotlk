"""
Dire Maul build WP-D6, Illyanna Ravenoak with Ferra: source/npcs/dire_maul/illyanna_ravenoak.py against the fight's C++
(modules/mod-dungeon-bosses src/DireMaul/IllyannaLogic.h, boss_illyanna_ravenoak_rework.cpp) and its rev
(data/sql/updates/pending_db_world/rev_illyanna_ravenoak_dire_maul.sql).

Checks:
  - every spell id equals IllyannaLogic.h's and sits in the illyanna slice; the stalker and trap object ids agree;
  - the hits are resolve copies of the right school; the Volley bar is not kickable and lasts 2 s;
  - the controls: the freeze and the knockdown are stuns at the 2 s limit or under; the slows' numbers; the burn and
    the mark are Magic (the dispel list);
  - Unleashed carries the two script-set effects (damage done, attack speed);
  - the boss and Ferra bind the scripts the C++ registers, with the s3.6 health modifiers;
  - the rev drops both SmartAI scripts, the patrol and the formation, upserts the three trap objects and writes the
    text groups (5 for her, 2 for Ferra).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_illyanna.py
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
LOGIC = MODULE_DIR / "IllyannaLogic.h"
BOSS = MODULE_DIR / "boss_illyanna_ravenoak_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_illyanna_ravenoak_dire_maul.sql"

_AURA_PERIODIC_DAMAGE = 3
_AURA_MOD_STUN = 12
_AURA_MOD_DECREASE_SPEED = 33
_AURA_MOD_DAMAGE_PERCENT_DONE = 79
_AURA_MOD_MELEE_HASTE = 138
_EFFECT_SCHOOL_DAMAGE = 2
_SCHOOL_PHYSICAL = 1         # the row's school is a mask (1 << SpellSchools)
_SCHOOL_FIRE = 4
_SCHOOL_FROST = 16
_SCHOOL_ARCANE = 64

_NAMES = (
    "THROW_TRAP", "IMMOLATION_HIT", "IMMOLATION_DOT", "FREEZING_HIT", "FREEZE", "FREEZE_SLOW", "EXPLOSIVE_HIT",
    "EXPLOSION_LOOK", "CONCUSSIVE", "SIC_EM_HIT", "KNOCKDOWN", "CHARGE_LOOK", "VOLLEY", "VOLLEY_HIT", "VOLLEY_LOOK",
    "MULTI_SHOT_HIT", "GRIEF", "UNLEASHED", "RAISE_LOOK", "FERRA_FROZEN", "FERRA_BURN", "UNLEASHED_HIT",
)


def _logic_offset(name: str) -> int:
    found = re.findall(rf"\bSPELL_{name}\s*=\s*kSpellsIllyanna\.first \+ (\d+),", LOGIC.read_text())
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


class IllyannaDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.common = skeleton._common()
        cls.reg = skeleton._load()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells}
        cls.creatures = {int(r["entry"]) for r in cls.reg.creature_templates}
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.src = (skeleton.PACKAGE / "illyanna_ravenoak.py").read_text()

    def _id(self, name: str) -> int:
        found = re.findall(rf"^{name} = (\d+)", self.src, re.M)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def _spell(self, name: str):
        return self.spells[self._id(name)]

    def test_ids_agree_and_sit_in_the_slice(self):
        first, last = self.common.SPELL_SLICES["illyanna"]
        self.assertEqual(first, 217660)
        for name in _NAMES:
            with self.subTest(name=name):
                value = self._id(name)
                self.assertEqual(value, first + _logic_offset(name))
                self.assertTrue(first <= value <= last)
                self.assertIn(value, self.spells)
        self.assertEqual(_logic_int("kSpellsUsed"), len(_NAMES))
        npc = self._id("NPC_GALLERY_STALKER")
        self.assertEqual(npc, _logic_int("NPC_GALLERY_STALKER"))
        self.assertIn(npc, self.creatures)
        self.assertTrue(301665 <= npc <= 301669)
        sql = REV.read_text()
        for entry in (301503, 301504, 301505):
            self.assertIn(f"({entry}, 5, ", sql)

    def test_hits_are_resolve_copies(self):
        for name, school in (("IMMOLATION_HIT", _SCHOOL_FIRE), ("FREEZING_HIT", _SCHOOL_FROST),
                             ("EXPLOSIVE_HIT", _SCHOOL_FIRE), ("SIC_EM_HIT", _SCHOOL_PHYSICAL),
                             ("UNLEASHED_HIT", _SCHOOL_PHYSICAL), ("VOLLEY_HIT", _SCHOOL_ARCANE),
                             ("MULTI_SHOT_HIT", _SCHOOL_ARCANE)):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(int(row["school"]), school)
                self.assertEqual(int(_field(_effects(row)[0], "type")), _EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_raw(row, "AttributesEx3") & 0x20000000, 0x20000000, "ignores caster modifiers")

    def test_volley_bar(self):
        row = self._spell("VOLLEY")
        self.assertEqual(int(row["cast_time_ms"]), _logic_int("kVolleyCastMs"))
        self.assertEqual(_raw(row, "InterruptFlags"), 0)
        self.assertEqual(_raw(row, "PreventionType"), 0)

    def test_controls(self):
        for name, ms in (("FREEZE", _logic_int("kFreezeMs")), ("KNOCKDOWN", _logic_int("kKnockdownMs"))):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(int(_field(_effects(row)[0], "apply_aura")), _AURA_MOD_STUN)
                self.assertEqual(int(row["duration_ms"]), ms)
                self.assertLessEqual(ms, 2000)
        for name, pct, ms, dispel in (("FREEZE_SLOW", 50, 8000, 0), ("CONCUSSIVE", 50, 4000, 1)):
            with self.subTest(name=name):
                row = self._spell(name)
                eff = _effects(row)[0]
                self.assertEqual(int(_field(eff, "apply_aura")), _AURA_MOD_DECREASE_SPEED)
                self.assertEqual(int(_field(eff, "base_points")) + 1, -pct)
                self.assertEqual(int(row["duration_ms"]), ms)
                self.assertEqual(int(row["dispel"]), dispel)
        burn = self._spell("IMMOLATION_DOT")
        eff = _effects(burn)[0]
        self.assertEqual(int(_field(eff, "apply_aura")), _AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(_field(eff, "amplitude")), _logic_int("kImmolationDotTickMs"))
        self.assertEqual(int(burn["duration_ms"]), _logic_int("kImmolationDotMs"))
        self.assertEqual(int(burn["dispel"]), 1)

    def test_unleashed(self):
        row = self._spell("UNLEASHED")
        auras = [int(_field(e, "apply_aura")) for e in _effects(row)]
        self.assertEqual(auras, [_AURA_MOD_DAMAGE_PERCENT_DONE, _AURA_MOD_MELEE_HASTE])
        # the script's amounts are exact: a DieSides of 1 would add 1 (SpellEffectInfo::CalcValue), 51% and 31%
        self.assertEqual([int(_field(e, "die_sides") or 0) for e in _effects(row)], [0, 0])
        self.assertEqual(int(row["duration_ms"]), -1)
        self.assertEqual(int(row["dispel"]), 0)
        self.assertEqual(int(self._spell("FERRA_FROZEN")["duration_ms"]), _logic_int("kSpringHoldMs"))

    def test_bindings(self):
        boss = self.edits[11488]
        self.assertEqual(boss["ScriptName"], "boss_illyanna_ravenoak_rework")
        self.assertEqual(boss["AIName"], "")
        self.assertEqual(boss["CreatureImmunitiesId"], -251)
        self.assertAlmostEqual(boss["HealthModifier"] * 2442, 100000, delta=10)
        ferra = self.edits[14308]
        self.assertEqual(ferra["ScriptName"], "npc_ferra_rework")
        self.assertEqual(ferra["AIName"], "")
        self.assertAlmostEqual(ferra["HealthModifier"] * 3052, 110000, delta=10)
        cpp = BOSS.read_text()
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_illyanna_ravenoak_rework,", cpp)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_ferra_rework,", cpp)
        self.assertIn('DireMaulTest::RegisterBoss("illyanna"', cpp)

    def test_rev(self):
        sql = REV.read_text()
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 11488", sql)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 14308", sql)
        self.assertIn("DELETE FROM `waypoint_data` WHERE `id` = 2480340;", sql)
        self.assertIn("DELETE FROM `creature_formations` WHERE `leaderGUID` = 248034", sql)
        groups = re.findall(r"^\(11488, (\d), 0, '", sql, re.M)
        self.assertEqual(sorted(int(g) for g in groups), list(range(_logic_int("kIllyannaTextGroups"))))
        groups = re.findall(r"^\(14308, (\d), 0, '", sql, re.M)
        self.assertEqual(sorted(int(g) for g in groups), list(range(_logic_int("kFerraTextGroups"))))
        for line in sql.splitlines():
            self.assertLessEqual(len(line), 120, line)


if __name__ == "__main__":
    unittest.main()
