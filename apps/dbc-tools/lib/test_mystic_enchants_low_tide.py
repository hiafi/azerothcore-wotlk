"""
Classless enchants W9, Low Tide: the spells `source/world/mystic_enchants_low_tide.py` declares and the definition
`lib/mystic_enchants_w9/low_tide.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w9 import low_tide as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_low_tide.py"
HEADER = TOOL_ROOT.parents[1] / "src/server/game/Entities/Player/EnchantLowTide.h"
FIRST, LAST = 228000, 228019


class LowTideTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (90, FIRST, 79303))
        self.assertEqual(P.SPELL_LOW_TIDE_AURA, FIRST)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([[[need.value for need in group] for group in clause.requires] for clause in enchant.clauses],
                         [[[P.RIPTIDE]], [[P.RIPTIDE], [P.HEALING_WAVE]], [[P.RIPTIDE]]])
        header = HEADER.read_text()
        for number, name in enumerate(("CLAUSE_CRIT", "CLAUSE_SPREAD", "CLAUSE_EXTENSION"), 1):
            self.assertEqual(getattr(P, name), number)
            self.assertRegex(header, rf"{name}\s*=\s*{number},")

    def test_the_numbers_of_the_header(self):
        header = HEADER.read_text()
        self.assertIn(f"CRIT_PCT = {P.CRIT_PCT}.0f;", header)
        self.assertIn(f"SPREAD_RANGE = {P.SPREAD_RANGE_YARDS}.0f;", header)
        self.assertIn(f"EXTENSION_MS = {P.EXTENSION_S * 1000};", header)
        self.assertIn(f"EXTENSION_LIMIT_MS = {P.EXTENSION_LIMIT_S * 1000};", header)

    def test_the_proc_row_is_healing_wave_and_riptide_criticals(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["ProcFlags"], row["SchoolMask"]), (FIRST, 0x44000, 0))
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (11, 0x40, 0, 0x10))
        self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["AttributesMask"]),
                         (2, 2, 2, 0))
        self.assertEqual(row["Chance"], 100)
        self.assertEqual({(r["spell_id"], r["ScriptName"]) for r in self.reg.spell_script_names},
                         {(FIRST, "spell_custom_low_tide")})     # none on Riptide 61295 or Healing Wave 331

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)


if __name__ == "__main__":
    unittest.main()
