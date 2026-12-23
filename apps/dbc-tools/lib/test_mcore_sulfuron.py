"""
Molten Core build D7, Sulfuron Harbinger: source/npcs/molten_core/sulfuron.py. A stub by WP-S0 (the file is there and
imports only the package's own helpers and lib); D7 owns it. The slices, the script names and the skeleton's rev are
lib/test_mcore_npcs.py's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_sulfuron.py
"""

from __future__ import annotations

import ast
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
FILE = TOOL_ROOT / "source" / "npcs" / "molten_core" / "sulfuron.py"


class SulfuronDataTest(unittest.TestCase):
    def test_the_file_parses_and_names_its_owner(self):
        self.assertIn("Molten Core build D7:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))


if __name__ == "__main__":
    unittest.main()
