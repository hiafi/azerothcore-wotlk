"""
Classless enchants W4, Warrior's Edge: the spells `source/world/mystic_enchants_warriors_edge.py` declares and the
definition `lib/mystic_enchants_w4/warriors_edge.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w4 import warriors_edge as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_warriors_edge.py"
FIRST, LAST = 227090, 227109


class WarriorsEdgeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (52, FIRST, 79250))
        self.assertEqual(P.SPELL_WARRIORS_EDGE_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_one_clause_is_the_builder_heroic_strike_first(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.text, P.BUILDER_TEXT)
        (group,) = clause.requires
        self.assertEqual([r.value for r in group], [P.HEROIC_STRIKE, P.MORTAL_STRIKE, P.SLAM])

    def test_the_text_matches_fury_of_the_titans(self):
        from lib.mystic_enchants_w4 import fury_of_the_titans
        self.assertEqual(P.BUILDER_TEXT, fury_of_the_titans.BUILDER_TEXT)


if __name__ == "__main__":
    unittest.main()
