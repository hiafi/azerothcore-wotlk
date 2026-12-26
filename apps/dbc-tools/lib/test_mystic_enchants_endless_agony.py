"""
Classless enchants W2, Endless Agony: the spells `source/world/mystic_enchants_endless_agony.py` declares and the
definition `lib/mystic_enchants_w2/endless_agony.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w2 import endless_agony as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_endless_agony.py"
FIRST, LAST = 226720, 226739


class EndlessAgonyTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (35, FIRST, 79225))
        self.assertEqual(P.SPELL_ENDLESS_AGONY_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_clause_puts_a_bane_first(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        spell = KIND_SPELL
        self.assertEqual(clause.requires, ((Requirement(spell, P.BANE_OF_AGONY), Requirement(spell, P.BANE_OF_DOOM)),
                                           (Requirement(spell, P.MIND_FLAY),)))
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_stack_is_per_caster_and_holds_its_percent(self):
        stack = self.spells[P.SPELL_ENDLESS_AGONY_STACK]
        raw = stack["raw_overrides"]
        self.assertEqual(raw["CumulativeAura"], P.MAX_STACKS)
        self.assertTrue(raw["AttributesEx3"] & 0x80)
        self.assertEqual(stack["duration_ms"], P.STACK_DURATION_S * 1000)
        self.assertEqual(stack["effect1"]["base_points"] + stack["effect1"]["die_sides"], P.BANE_TAKEN_PCT_PER_STACK)
        self.assertEqual(raw.get("SpellClassSet", 0), 0)
        self.assertGreater(stack["range_yards"], 100)

    def test_no_proc_row_and_one_binding(self):
        self.assertEqual(self.reg.spell_procs, [])
        self.assertEqual(self.scripts, {(P.MIND_FLAY_TICK, "spell_custom_endless_agony_builder")})


if __name__ == "__main__":
    unittest.main()
