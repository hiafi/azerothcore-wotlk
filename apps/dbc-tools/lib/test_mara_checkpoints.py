"""
Maraudon build CP-MAR: the dated checkpoint SQL for map 349 (modules/mod-dungeon-checkpoint/data/sql/db-world/
u_dungeon_checkpoint_2026_12_17_00.sql) holds seven reached-only rows, location_index 1..7, each INSERT value list
carrying all ten columns the statement names (reach_advances keeps its default 0). Reads the file on disk (RB-109), not
the live table, so it passes before and after the deploy.
"""
import math
import re
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[3]
SQL = REPO_ROOT / "modules/mod-dungeon-checkpoint/data/sql/db-world/u_dungeon_checkpoint_2026_12_17_00.sql"
COLUMNS = 10
ROW = re.compile(r"^\((349), (0), (\d+), (0), (-?[\d.]+), (-?[\d.]+), (-?[\d.]+), ([\d.]+), (\d+),$", re.M)
# The Finder start of section 272 (lfg_dungeon_template) and the Pristine start (273): row 1 is the Purple start.
PURPLE_START = (752.91, -616.53, -33.11)
PRISTINE_START = (495.70, 17.34, -96.31)


def _rows():
    return [(int(m[3]), tuple(float(m[i]) for i in (5, 6, 7)), float(m[9]), float(m[8]))
            for m in ROW.finditer(SQL.read_text())]


class MaraudonCheckpointRowsTest(unittest.TestCase):
    def test_header_names_ten_columns_and_seven_rows(self):
        text = SQL.read_text()
        header = re.search(r"INSERT INTO `dungeon_checkpoint_location` \((.*?)\) VALUES", text, re.S)
        self.assertEqual(COLUMNS, len(re.findall(r"`\w+`", header[1])))
        self.assertEqual(7, len(ROW.findall(text)))
        self.assertEqual(7, len(re.findall(r"^    '.*'\)[,;]$", text, re.M)))

    def test_indexes_one_to_seven_all_reach_only(self):
        rows = _rows()
        self.assertEqual(list(range(1, 8)), [r[0] for r in rows])
        for idx, _pos, reach, _o in rows:
            self.assertTrue(20 <= reach <= 30, f"row {idx} reach {reach}")

    def test_purple_start_row_is_the_finder_start(self):
        idx, pos, _reach, _o = _rows()[0]
        self.assertEqual(1, idx)
        self.assertEqual(PURPLE_START, pos)

    def test_pristine_row_is_dry_floor_near_but_off_the_start(self):
        pos = _rows()[2][1]
        d = math.dist(pos, PRISTINE_START)
        self.assertTrue(40 < d < 100, d)

    def test_deletes_only_its_own_rows(self):
        text = SQL.read_text()
        self.assertIn("DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 349 AND `creature_entry` = 0 AND "
                      "`location_index` > 0;", text)


if __name__ == "__main__":
    unittest.main()
