"""
Classless enchants W4, Blood and Guts: the spells `source/world/mystic_enchants_blood_and_guts.py` declares and the
definition `lib/mystic_enchants_w4/blood_and_guts.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w4 import blood_and_guts as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_blood_and_guts.py"
FIRST, LAST = 227050, 227069


class BloodAndGutsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (50, FIRST, 79248))
        self.assertEqual(P.SPELL_BLOOD_AND_GUTS_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_disembowel_is_reserved_in_the_block(self):
        # W4 WP1: IsRogueBleed names it already (EnchantBloodAndGuts.h); WP3 declares the spell.
        self.assertEqual(P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, FIRST + 1)


if __name__ == "__main__":
    unittest.main()
