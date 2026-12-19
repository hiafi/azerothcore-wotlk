"""
Sunken Temple build D8, the six statue Defenders: the S0 stub of source/npcs/sunken_temple/defenders.py (WP-S0
pre-wired; its WP extends it with its own spells, creatures and texts). Text checks only (fast; lib/test_sunk_npcs.py
loads the package and checks the rows): the file binds 5713, 5716, 5712, 5714, 5715, 5717 once each through
boss_binding, every id it names in the reservation's spell, creature or GameObject range sits in its slice (spells
224310-224369, creatures 302210-302219, GOs none), and _common.py names every entry it binds.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_defenders.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib.test_sunk_npcs import PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "defenders.py"
ENTRIES = {"GASHER": 5713, "ZULLOR": 5716, "ZOLO": 5712, "LORO": 5714, "HUKKU": 5715, "MIJAN": 5717}
SPELLS = (224310, 224369)
CREATURES = (302210, 302219)
GAMEOBJECTS = None
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)


class SunkDefendersStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_its_entries_once(self):
        self.assertEqual(len(re.findall(r"creature_template_columns\(", self.text)), len(ENTRIES))
        for const, entry in ENTRIES.items():
            with self.subTest(entry=entry):
                self.assertIn(f"{const} = {entry}", self.text)
                self.assertEqual(len(re.findall(rf"creature_template_columns\({const},", self.text)), 1)
                self.assertIn(f"boss_binding({const}", self.text)
                self.assertIn(entry, self.common.SCRIPT_NAMES)
                self.assertIn(entry, self.common.HEALTH_MODIFIER)
                self.assertIn(entry, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if value in S0_UNITS:
                continue
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)
            if RESERVATION_GAMEOBJECTS[0] <= value <= RESERVATION_GAMEOBJECTS[1]:
                self.assertIsNotNone(GAMEOBJECTS, value)
                self.assertTrue(GAMEOBJECTS[0] <= value <= GAMEOBJECTS[1], value)


if __name__ == "__main__":
    unittest.main()
