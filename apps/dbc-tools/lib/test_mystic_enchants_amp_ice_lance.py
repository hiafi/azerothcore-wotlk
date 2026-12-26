"""
Classless enchants W2, Splintering Ice (the Ice Lance amplifier; working name): the spells
`source/world/mystic_enchants_amp_ice_lance.py` declares and the definition `lib/mystic_enchants_w2/amp_ice_lance.py`.
The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w2 import amp_ice_lance as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_ice_lance.py"
FIRST, LAST = 226980, 226989


class AmpIceLanceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (36, FIRST, 79242))
        self.assertEqual(P.SPELL_AMP_ICE_LANCE_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)


if __name__ == "__main__":
    unittest.main()
