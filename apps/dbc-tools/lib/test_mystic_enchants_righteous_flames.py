"""
Classless enchants W3, Righteous Flames: the spells `source/world/mystic_enchants_righteous_flames.py` declares and the
definition `lib/mystic_enchants_w3/righteous_flames.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_types import KIND_SPELL, Requirement  # noqa: E402
from lib.mystic_enchants_w3 import righteous_flames as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_righteous_flames.py"
FIRST, LAST = 226800, 226819


ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ICE_LANCE_ICON = 186


class RighteousFlamesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (42, FIRST, 79229))
        self.assertEqual(P.SPELL_RIGHTEOUS_FLAMES_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 3)))
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_no_class_set_and_no_triple_damage_icon(self):
        self.assertEqual(P.ADDED_SPELLS, ())
        for spell in self.spells.values():
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON)
            self.assertEqual(spell["raw_overrides"].get("SpellClassSet", 0), 0, spell["id"])

    def test_the_clause_puts_holy_fire_first(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, ((Requirement(KIND_SPELL, P.HOLY_FIRE),),
                                           tuple(Requirement(KIND_SPELL, s) for s in P.FIRE_SPELLS)))

    def test_the_blaze_is_fire_and_holy_and_sets_nothing_off(self):
        blaze = self.spells[P.SPELL_RIGHTEOUS_BLAZE]
        self.assertEqual(blaze["school"], 0x4 | 0x2)
        self.assertGreater(blaze["effect1"]["_potency"]["sp_coefficient"], 0)
        self.assertTrue(blaze["raw_overrides"]["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertGreater(blaze["range_yards"], 100)
        self.assertEqual(blaze["category"], 0)

    def test_the_stacks(self):
        buff = self.spells[P.SPELL_RIGHTEOUS_FLAMES_BUFF]
        self.assertEqual(buff["raw_overrides"]["CumulativeAura"], P.MAX_STACKS)
        self.assertEqual(buff["duration_ms"], P.STACK_DURATION_S * 1000)

    def test_the_row_is_every_fire_or_holy_cast_of_any_family(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SchoolMask"], row["SpellFamilyName"], row["ProcFlags"],
                          row["SpellPhaseMask"], row["AttributesMask"]),
                         (FIRST, 0x6, 0, 0x14000, 1, 0))

    def test_the_texts_fit(self):
        for spell in self.spells.values():
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS", "")), 550)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {(FIRST, "spell_custom_righteous_flames_enchant")})


if __name__ == "__main__":
    unittest.main()
