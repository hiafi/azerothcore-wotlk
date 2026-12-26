"""
Classless enchants W3, Legacy of the Arcanist: the spells `source/world/mystic_enchants_legacy_of_the_arcanist.py`
declares and the definition `lib/mystic_enchants_w3/legacy_of_the_arcanist.py`. The rules every enchant keeps are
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
from lib.mystic_enchants_w3 import legacy_of_the_arcanist as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_legacy_of_the_arcanist.py"
FIRST, LAST = 226880, 226899


class LegacyOfTheArcanistTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (46, FIRST, 79233))
        self.assertEqual(P.SPELL_LEGACY_OF_THE_ARCANIST_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)


if __name__ == "__main__":
    unittest.main()
