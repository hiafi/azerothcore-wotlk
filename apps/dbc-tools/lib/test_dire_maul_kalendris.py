"""
Dire Maul build WP-D7, Magister Kalendris: source/npcs/dire_maul/magister_kalendris.py against the fight's C++
(modules/mod-dungeon-bosses src/DireMaul/KalendrisLogic.h, boss_magister_kalendris_rework.cpp) and its rev
(data/sql/updates/pending_db_world/rev_magister_kalendris_dire_maul.sql).

Checks:
  - every spell id equals KalendrisLogic.h's and sits in the kalendris slice; the Shade's id agrees;
  - Mend is the one kickable bar (InterruptFlags 0x08, PreventionType 1, Holy); the others are not kickable, with the
    spec's cast times;
  - Pain is a Magic, permanent, 255-stack PERIODIC_DAMAGE at 6% / 8% (hundredths, heroic in MiscValueB) bound to the
    kit's refflat script and spell_dm_kalendris_pain; Mind Flay a 3 s channel at 15% / 20% a second with a 50% slow;
  - the shape auras cut 40% of Physical / magic damage taken; Mind Blast's hit is a Shadow resolve copy;
  - the boss and the Shade bind the scripts the C++ registers, with the s3.6 health modifier;
  - the rev drops his SmartAI rows 0-6 and writes the six text groups.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_kalendris.py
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
LOGIC = MODULE_DIR / "KalendrisLogic.h"
BOSS = MODULE_DIR / "boss_magister_kalendris_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_magister_kalendris_dire_maul.sql"

_AURA_PERIODIC_DAMAGE = 3
_AURA_MOD_DECREASE_SPEED = 33
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_EFFECT_SCHOOL_DAMAGE = 2
_SCHOOL_HOLY = 2             # the row's school is a mask (1 << SpellSchools)
_SCHOOL_SHADOW = 32

_NAMES = (
    "SHADOWFORM", "MAGISTER", "SHIFT_SHADOW", "SHIFT_MAGISTER", "PAIN", "PAIN_END", "MIND_BLAST", "MIND_BLAST_HIT",
    "MEND", "MEND_LOOK", "MIND_FLAY", "TRADE_BAR", "TRADE_LOOK", "PAIN_LOOK",
)


def _logic_offset(name: str) -> int:
    found = re.findall(rf"\bSPELL_{name}\s*=\s*kSpellsKalendris\.first \+ (\d+),", LOGIC.read_text())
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


class KalendrisDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.common = skeleton._common()
        cls.reg = skeleton._load()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells}
        cls.creatures = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.bound = {(int(r["spell_id"]), r["ScriptName"]) for r in cls.reg.spell_script_names}
        cls.src = (skeleton.PACKAGE / "magister_kalendris.py").read_text()

    def _id(self, name: str) -> int:
        found = re.findall(rf"^{name} = (\d+)", self.src, re.M)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def _spell(self, name: str):
        return self.spells[self._id(name)]

    def test_ids_agree_and_sit_in_the_slice(self):
        first, last = self.common.SPELL_SLICES["kalendris"]
        self.assertEqual(first, 217720)
        for name in _NAMES:
            with self.subTest(name=name):
                value = self._id(name)
                self.assertEqual(value, first + _logic_offset(name))
                self.assertTrue(first <= value <= last)
                self.assertIn(value, self.spells)
        self.assertEqual(_logic_int("kSpellsUsed"), len(_NAMES))
        npc = self._id("NPC_SHADE")
        self.assertEqual(npc, _logic_int("NPC_SHADE"))
        self.assertIn(npc, self.creatures)
        self.assertTrue(301670 <= npc <= 301674)

    def test_bars(self):
        mend = self._spell("MEND")
        self.assertEqual(int(mend["cast_time_ms"]), 3000)
        self.assertEqual(_raw(mend, "InterruptFlags") & 0x08, 0x08)
        self.assertEqual(_raw(mend, "PreventionType"), 1)
        self.assertEqual(int(mend["school"]), _SCHOOL_HOLY)
        for name, cast_ms in (("SHIFT_SHADOW", 2000), ("SHIFT_MAGISTER", 2000), ("MIND_BLAST", 2500),
                              ("TRADE_BAR", 2000)):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(int(row["cast_time_ms"]), cast_ms)
                self.assertEqual(_raw(row, "InterruptFlags"), 0)
                self.assertEqual(_raw(row, "PreventionType"), 0)

    def test_pain(self):
        pain = self._spell("PAIN")
        eff = _effects(pain)[0]
        self.assertEqual(int(_field(eff, "apply_aura")), _AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(_field(eff, "base_points")) + 1, 600)
        self.assertEqual(int(_field(eff, "amplitude")), 3000)
        self.assertEqual(_raw(pain, "EffectMiscValueB_1"), 800)
        self.assertEqual(int(pain["dispel"]), 1, "Magic")
        self.assertEqual(int(pain["duration_ms"]), -1)
        self.assertEqual(_raw(pain, "CumulativeAura"), 255)
        self.assertEqual(int(pain["school"]), _SCHOOL_SHADOW)
        self.assertIn((self._id("PAIN"), "spell_dungeon_refflat_periodic"), self.bound)
        self.assertIn((self._id("PAIN"), "spell_dm_kalendris_pain"), self.bound)

    def test_mind_flay(self):
        flay = self._spell("MIND_FLAY")
        self.assertEqual(_raw(flay, "AttributesEx") & 0x4, 0x4, "channeled")
        self.assertEqual(int(flay["duration_ms"]), 3000)
        self.assertEqual(_raw(flay, "InterruptFlags"), 0)
        self.assertEqual(_raw(flay, "ChannelInterruptFlags"), 0)
        effs = _effects(flay)
        self.assertEqual(int(_field(effs[0], "apply_aura")), _AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(_field(effs[0], "base_points")) + 1, 1500)
        self.assertEqual(int(_field(effs[0], "amplitude")), 1000)
        self.assertEqual(_raw(flay, "EffectMiscValueB_1"), 2000)
        self.assertEqual(int(_field(effs[1], "apply_aura")), _AURA_MOD_DECREASE_SPEED)
        self.assertEqual(int(_field(effs[1], "base_points")) + 1, -50)
        self.assertIn((self._id("MIND_FLAY"), "spell_dungeon_refflat_periodic"), self.bound)

    def test_shapes_and_hit(self):
        for name, mask in (("SHADOWFORM", 1), ("MAGISTER", 126)):
            with self.subTest(name=name):
                eff = _effects(self._spell(name))[0]
                self.assertEqual(int(_field(eff, "apply_aura")), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
                self.assertEqual(int(_field(eff, "base_points")) + 1, -40)
                self.assertEqual(int(_field(eff, "misc_value")), mask)
                self.assertEqual(int(self._spell(name)["dispel"]), 0)
        self.assertEqual(_raw(self._spell("SHADOWFORM"), "SpellVisualID_1"), 3619)
        hit = self._spell("MIND_BLAST_HIT")
        self.assertEqual(int(hit["school"]), _SCHOOL_SHADOW)
        self.assertEqual(int(_field(_effects(hit)[0], "type")), _EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(_raw(hit, "AttributesEx3") & 0x20000000, 0x20000000, "ignores caster modifiers")

    def test_bindings(self):
        boss = self.edits[11487]
        self.assertEqual(boss["ScriptName"], "boss_magister_kalendris_rework")
        self.assertEqual(boss["AIName"], "")
        self.assertEqual(boss["CreatureImmunitiesId"], -251)
        self.assertAlmostEqual(boss["HealthModifier"] * 2442, 170000, delta=50)
        shade = self.creatures[301670]
        self.assertEqual(shade["ScriptName"], "npc_dm_shade_of_kalendris")
        cpp = BOSS.read_text()
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_magister_kalendris_rework,", cpp)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_dm_shade_of_kalendris,", cpp)
        self.assertIn("RegisterSpellScript(spell_dm_kalendris_pain);", cpp)
        self.assertIn('DireMaulTest::RegisterBoss("kalendris"', cpp)

    def test_rev(self):
        sql = REV.read_text()
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 11487 AND `source_type` = 0 AND `id` "
                      "BETWEEN 0 AND 6;", sql)
        groups = re.findall(r"^\(11487, (\d), 0, '", sql, re.M)
        self.assertEqual(sorted(int(g) for g in groups), list(range(6)))
        for line in sql.splitlines():
            self.assertLessEqual(len(line), 120, line)


if __name__ == "__main__":
    unittest.main()
