"""
Maraudon build D9H, Mother of the Centaur: the S0 stub of source/npcs/maraudon/theradras_hard_mode.py (WP-S0 pre-wired;
WP-D9H extends it with its spells, creatures, the Bound Spirit's template and texts). Text checks only: every id the
file names in the spell or creature range sits in its slice (222910-223009, 302100-302111), and _common.py names the
Bound Spirit's entry and script as the header does.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_mother_of_the_centaur.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib.test_mara_npcs import HEADER, PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "theradras_hard_mode.py"
SPELLS = (222910, 223009)
CREATURES = (302100, 302111)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)


class MaraMotherOfTheCentaurStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()
        cls.header = HEADER.read_text()

    def test_the_bound_spirit(self):
        self.assertEqual(self.common.ZAETAR_BOUND_SPIRIT, 302107)
        self.assertTrue(CREATURES[0] <= self.common.ZAETAR_BOUND_SPIRIT <= CREATURES[1])
        self.assertIn(f'kBoundSpiritScriptName[] = "{self.common.ZAETAR_BOUND_SPIRIT_SCRIPT}"', self.header)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)


if __name__ == "__main__":
    unittest.main()
