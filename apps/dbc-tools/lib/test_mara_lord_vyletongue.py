"""
Maraudon build D3, Lord Vyletongue: the S0 stub of source/npcs/maraudon/lord_vyletongue.py (WP-S0 pre-wired; WP-D3
extends it with its own spells, creatures and texts). Text checks only (fast; lib/test_mara_npcs.py loads the package
and checks the rows): the file binds 12236 once through boss_binding, every id it names in the spell or creature range
sits in its slice (222440-222509, 302046-302053), and _common.py names its script.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_lord_vyletongue.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib.test_mara_npcs import PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "lord_vyletongue.py"
ENTRY = 12236
SPELLS = (222440, 222509)
CREATURES = (302046, 302053)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)


class MaraLordVyletongueStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_the_boss_once(self):
        self.assertIn("VYLETONGUE = 12236", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(VYLETONGUE,", self.text)), 1)
        self.assertIn("boss_binding(VYLETONGUE", self.text)
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        self.assertIn(ENTRY, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)


if __name__ == "__main__":
    unittest.main()
