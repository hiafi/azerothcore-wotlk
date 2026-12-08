"""
Dire Maul build WP-D2, Hydrospawn: source/npcs/dire_maul/hydrospawn.py (his binding, the Hydroling's, the Massive
Geyser's SmartAI off, helpers 301635-301636 and spells 217310-217324), data/sql/updates/pending_db_world/
rev_hydrospawn_dire_maul.sql (his texts, the SmartAI rows, the spawn's wander) and the C++ they must agree with
(modules/mod-dungeon-bosses src/DireMaul/HydrospawnLogic.h and boss_hydrospawn_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_hydrospawn.py
"""

from __future__ import annotations

import ast
import re
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
LOGIC = MDB / "HydrospawnLogic.h"
SCRIPT = MDB / "boss_hydrospawn_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_hydrospawn_dire_maul.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "hydrospawn.py"
COMMON = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "_common.py"

SPELLS = ("SPELL_FLASH_FLOOD", "SPELL_FLASH_FLOOD_WAVES", "SPELL_FLOOD_WAVE", "SPELL_FLOOD_WAVE_LOOK",
          "SPELL_WATERSPOUT", "SPELL_SPOUT_ERUPT", "SPELL_SPOUT_LIFT", "SPELL_RIDING_THE_SPOUT", "SPELL_GEYSER_HIT",
          "SPELL_GEYSER_LOOK", "SPELL_DRINK_THE_SPOUT", "SPELL_RIPTIDE", "SPELL_RIPTIDE_HIT", "SPELL_SUBMERSION",
          "SPELL_WATER_BOLT")
FIRST = 217310


def _constants(path: Path) -> SimpleNamespace:
    """A DT file's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(path.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


def _header_value(text: str, name: str) -> str:
    match = re.search(rf"\b{name}\s*=\s*([^,;]+?)\s*[,;]", text)
    if not match:
        raise AssertionError(f"{name} not in HydrospawnLogic.h")
    return match.group(1).rstrip("f").strip()


class HydrospawnTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.dt_text = DT_FILE.read_text(encoding="utf-8")
        cls.dt = _constants(DT_FILE)
        cls.common = _constants(COMMON)

    def test_spell_ids_match_the_header(self):
        for offset, name in enumerate(SPELLS):
            self.assertEqual(int(_header_value(self.logic, name)), FIRST + offset, name)
            self.assertRegex(self.dt_text, rf"\n\w+_{FIRST + offset} = ", f"{name} declared in hydrospawn.py")
        self.assertIn("kSpellCount = 15", self.logic)

    def test_slice(self):
        lo, hi = self.common.SPELL_SLICES["hydrospawn"]
        self.assertEqual((lo, hi), (217310, 217369))
        for spell_id in map(int, re.findall(r"\n\w+_(\d{6}) = ", self.dt_text)):
            if spell_id >= 300000:
                continue    # creatures
            self.assertTrue(lo <= spell_id <= hi, spell_id)

    def test_creatures_match_the_header(self):
        self.assertEqual(int(_header_value(self.logic, "NPC_WATERSPOUT")), self.dt.WATERSPOUT)
        self.assertEqual(int(_header_value(self.logic, "NPC_WATER_STALKER")), self.dt.WATER_STALKER)
        lo, hi = self.common.CREATURE_RESERVATION
        for entry in (self.dt.WATERSPOUT, self.dt.WATER_STALKER):
            self.assertTrue(301635 <= entry <= 301639 and lo <= entry <= hi, entry)

    def test_timers_match_tune(self):
        self.assertEqual(int(_header_value(self.logic, "kFirstWaveMs")), self.dt.FLOOD_CAST_MS)
        self.assertEqual(int(_header_value(self.logic, "kChannelMs")), self.dt.CHANNEL_MS)
        self.assertEqual(int(_header_value(self.logic, "kRidingMs")), self.dt.RIDING_MS)
        self.assertEqual(int(_header_value(self.logic, "kRiptideCastMs")), self.dt.RIPTIDE_CAST_MS)
        self.assertEqual(int(_header_value(self.logic, "kSubmersionMs")), self.dt.SUBMERSION_MS)
        # The channel covers the technical ceiling's cast (5 s + 4 s per later wave).
        ceiling = int(_header_value(self.logic, "kWaveCeiling"))
        self.assertLessEqual(5000 + 4000 * (ceiling - 1), self.dt.CHANNEL_MS)

    def test_health_and_speed(self):
        # s3.6: 145,000 (class 2, level 57 base 2,227); the Hydroling 1,200 (class 1, level 57 base 2,784; R1 B,
        # Tune::kHydrolingHealth's normal figure).
        self.assertAlmostEqual(self.dt.HEALTH_MODIFIER_HYDROSPAWN * 2227, 145000, delta=50)
        hydroling = re.search(r"kHydrolingHealth\{\s*(\d+),\s*(\d+)\s*\}", self.logic)
        self.assertIsNotNone(hydroling)
        self.assertEqual(int(hydroling.group(1)), 1200)
        self.assertAlmostEqual(self.dt.HEALTH_MODIFIER_HYDROLING * 2784, int(hydroling.group(1)), delta=10)
        run = float(_header_value(self.logic, "kHydrolingRunYdPerSec"))
        self.assertAlmostEqual(self.dt.HYDROLING_SPEED_RUN * 7.0, run, delta=0.01)
        self.assertEqual(self.dt.STOCK_IMMUNITY_SET, -253)
        # R-1-E MINOR-6: the stock -6 is Frost school immunity; the Hydroling takes Frost slows, roots and damage.
        self.assertIn("speed_run=HYDROLING_SPEED_RUN, CreatureImmunitiesId=0,", self.dt_text)

    def test_script_names(self):
        self.assertIn("'boss_hydrospawn_rework'", self.dt_text)
        self.assertIn("ScriptName='npc_hydroling_rework'", self.dt_text)
        self.assertIn("struct boss_hydrospawn_rework", self.script)
        self.assertIn("struct npc_hydroling_rework", self.script)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_hydroling_rework", self.script)

    def test_sql(self):
        for entry, rows in ((13280, "BETWEEN 0 AND 3"), (14122, "BETWEEN 0 AND 1"), (14350, "= 0")):
            self.assertIn(f"`entryorguid` = {entry} AND `source_type` = 0 AND `id` {rows};", self.sql)
        self.assertIn("WHERE `guid` = 248418 AND `id` = 13280;", self.sql)
        groups = re.findall(r"\(13280, (\d), 0, '", self.sql)
        self.assertEqual(groups, ["0", "1", "2"])
        for name, group in (("EMOTE_FLASH_FLOOD", 0), ("EMOTE_ANOTHER_WAVE", 1), ("EMOTE_HYDROLING", 2)):
            self.assertEqual(int(_header_value(self.logic, name)), group)
        self.assertNotIn("\t", self.sql)

    def test_style(self):
        for path in (DT_FILE, SQL, Path(__file__)):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
                self.assertNotIn(chr(0x2014), line, f"{path.name}:{number} em dash")


if __name__ == "__main__":
    unittest.main()
