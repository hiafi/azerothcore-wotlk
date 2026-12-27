"""
Classless enchants W4, Fury of the Titans: the spells `source/world/mystic_enchants_fury_of_the_titans.py` declares and
the definition `lib/mystic_enchants_w4/fury_of_the_titans.py`. The rules every enchant keeps are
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
from lib.mystic_enchants_w4 import fury_of_the_titans as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_fury_of_the_titans.py"
FIRST, LAST = 227070, 227089


class FuryOfTheTitansTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (51, FIRST, 79249))
        self.assertEqual(P.SPELL_FURY_OF_THE_TITANS_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_builder_clause_is_the_second_and_needs_nothing(self):
        # W4 WP1: clause 1 Titanic Strike (WP4), clause 2 the builder; EnchantFuryOfTheTitans.h CLAUSE_BUILDER = 2.
        (enchant,) = P.ENCHANTS
        self.assertEqual(len(enchant.clauses), 2)
        builder = enchant.clauses[1]
        self.assertEqual(builder.text, P.BUILDER_TEXT)
        self.assertFalse(builder.requires)


if __name__ == "__main__":
    unittest.main()
