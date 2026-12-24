"""
Molten Core build CP-MC: the dated checkpoint SQL for map 409 (modules/mod-dungeon-checkpoint/data/sql/db-world/
u_dungeon_checkpoint_2026_12_23_00.sql) holds eight boss-kill rows (orders 1 to 8, location index 0, the normal
creature entries of the eight boss rooms) and one reached row near Ragnaros (creature entry 0, location index 1, order
9, reach_advances 1). Each INSERT value list carries all eleven columns the statement names. RB-161 / rule 147: no row
lies inside a fight's arena (the nine polygons of MDB MoltenCoreRework.h, read from the header itself), measured in the
plane with a 5 yd margin or by height with a 5 yd gap; a boss row also stays 12 yd outside its own polygon. The one
named exception is Ragnaros's row: the user's ruling of 2026-12-22 puts the checkpoint near him, which is inside his 95
yd arena circle (armed at his pull). Reads the files on disk (RB-109), not the live table, so it passes before and
after the deploy.
"""
import math
import re
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[3]
SQL = REPO_ROOT / "modules/mod-dungeon-checkpoint/data/sql/db-world/u_dungeon_checkpoint_2026_12_23_00.sql"
HEADER = REPO_ROOT / "modules/mod-dungeon-bosses/src/MoltenCore/MoltenCoreRework.h"
MODULE = REPO_ROOT / "modules/mod-dungeon-checkpoint"
COLUMNS = 11
ROW = re.compile(r"^\((409), (\d+), (\d+), (\d+), (-?[\d.]+), (-?[\d.]+), (-?[\d.]+), ([\d.]+), (\d+), (\d),$", re.M)
MARGIN_XY = 5.0
MARGIN_Z = 5.0
OWN_MARGIN_XY = 12.0

# The eight kill rows, in the order of HANDOFF 3.8: the normal creature_template entries (stock instance_encounters
# 663 to 670 credit them) and the arena each one must stay out of.
BOSSES = [
    (12118, "Lucifron"), (11982, "Magmadar"), (12259, "Gehennas"), (12057, "Garr"), (12264, "Shazzrah"),
    (12056, "Geddon"), (12098, "Sulfuron"), (11988, "Golemagg"),
]
RAGNAROS_CENTER = (838.0, -831.0)
RAGNAROS_RADIUS = 95.0
RAGNAROS_Z = (-245.0, -195.0)
RAGNAROS_BOSS_SPOT = (838.308, -831.467)
# waypoint_data id 566600 (pull 33's Lava Surger patrol, the ring route), copied from the live table (SELECT
# 2026-12-23, 24 points); the row must stay out of its 22 yd aggro with a margin.
PATROL_566600 = [
    (912.38, -812.996), (917.847, -848.549), (913.787, -875.537), (890.594, -905.005), (860.603, -921.123),
    (816.981, -920.895), (782.662, -911.187), (816.977, -920.894), (860.603, -921.123), (890.594, -905.005),
    (913.787, -875.537), (917.847, -848.549), (912.38, -812.996), (909.269, -788.947), (895.716, -764.457),
    (879.352, -761.352), (865.04, -765.11), (884.021, -803.695), (889.686, -825.183), (865.612, -779.715),
    (865.04, -765.11), (879.352, -761.352), (895.716, -764.457), (909.269, -788.947),
]
PATROL_AGGRO_YD = 22.0
PATROL_MARGIN_YD = 6.0


def _rows():
    return [{"entry": int(m[2]), "index": int(m[3]), "order": int(m[4]), "pos": tuple(float(m[i]) for i in (5, 6, 7)),
             "o": float(m[8]), "reach": int(m[9]), "adv": int(m[10])}
            for m in ROW.finditer(SQL.read_text())]


def _arenas():
    """name -> (polygon, z min, z max), parsed from the header's *Arena() functions."""
    text = HEADER.read_text()
    out = {}
    for m in re.finditer(r"inline Arena (\w+)Arena\(\)\s*\{\s*return Arena\(ArenaRegion::Polygon\(\{(.*?)\}, "
                         r"(-?[\d.]+)f, (-?[\d.]+)f\)\);", text, re.S):
        pts = [(float(a), float(b)) for a, b in re.findall(r"\{ (-?[\d.]+)f, (-?[\d.]+)f \}", m[2])]
        out[m[1]] = (pts, float(m[3]), float(m[4]))
    return out


def _inside(poly, x, y):
    c = False
    for i in range(len(poly)):
        a, b = poly[i], poly[(i + 1) % len(poly)]
        if (a[1] > y) != (b[1] > y) and x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]:
            c = not c
    return c


def _seg_dist(x, y, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    ln = dx * dx + dy * dy
    t = 0.0 if ln == 0 else max(0.0, min(1.0, ((x - a[0]) * dx + (y - a[1]) * dy) / ln))
    return math.hypot(x - a[0] - t * dx, y - a[1] - t * dy)


def _edge_dist(poly, x, y):
    if _inside(poly, x, y):
        return 0.0
    return min(_seg_dist(x, y, poly[i], poly[(i + 1) % len(poly)]) for i in range(len(poly)))


def _outside(arena, pos, margin_xy):
    poly, z0, z1 = arena
    gap = 0.0 if z0 <= pos[2] <= z1 else min(abs(pos[2] - z0), abs(pos[2] - z1))
    return _edge_dist(poly, pos[0], pos[1]) >= margin_xy or gap >= MARGIN_Z


class MoltenCoreCheckpointRowsTest(unittest.TestCase):
    def test_header_names_eleven_columns_and_nine_rows(self):
        text = SQL.read_text()
        header = re.search(r"INSERT INTO `dungeon_checkpoint_location` \((.*?)\) VALUES", text, re.S)
        self.assertEqual(COLUMNS, len(re.findall(r"`\w+`", header[1])))
        self.assertEqual(9, len(ROW.findall(text)))
        self.assertEqual(9, len(re.findall(r"^    '.*'\)[,;]$", text, re.M)))

    def test_eight_kill_rows_in_order_then_one_reached_row(self):
        rows = [(int(m[2]), int(m[3]), int(m[4]), int(m[9]), int(m[10])) for m in ROW.finditer(SQL.read_text())]
        self.assertEqual([(e, 0, i + 1, 0, 0) for i, (e, _n) in enumerate(BOSSES)], rows[:8])
        self.assertEqual((0, 1, 9, 10, 1), rows[8])

    def test_arena_mirror_is_read_from_the_header(self):
        arenas = _arenas()
        self.assertEqual({n for _e, n in BOSSES} | {"Majordomo"}, set(arenas))
        self.assertIn("RagnarosArena", HEADER.read_text())
        self.assertIn("kRagnarosCenter{ 838.f, -831.f }", HEADER.read_text())
        self.assertIn("kRagnarosArenaYd = 95.f", HEADER.read_text())
        self.assertIn("ArenaRegion::Circle(kRagnarosCenter, kRagnarosArenaYd, -245.f, -195.f)", HEADER.read_text())
        m = re.search(r"kRagnarosCheckpoint\{ (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, ([\d.]+)f \}", HEADER.read_text())
        rag = _rows()[8]
        self.assertEqual(rag["pos"] + (rag["o"],), tuple(float(v) for v in m.groups()))

    def test_the_gm_travel_spots_are_the_same_points(self):
        spots = {m[1]: tuple(float(v) for v in m.groups()[1:]) for m in re.finditer(
            r'"after-(\w+)", \{ (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, ([\d.]+)f \}', HEADER.read_text())}
        self.assertEqual({name.lower(): row["pos"] + (row["o"],) for row, (_e, name) in zip(_rows(), BOSSES)}, spots)

    def test_no_row_inside_an_arena_and_boss_rows_twelve_yards_off_their_own(self):
        arenas = _arenas()
        for row, (_entry, name) in zip(_rows()[:8], BOSSES):
            for arena_name, arena in arenas.items():
                margin = OWN_MARGIN_XY if arena_name == name else MARGIN_XY
                self.assertTrue(_outside(arena, row["pos"], margin), f"{name} row inside {arena_name}'s arena")
            self.assertGreater(math.hypot(row["pos"][0] - RAGNAROS_CENTER[0], row["pos"][1] - RAGNAROS_CENTER[1]),
                               RAGNAROS_RADIUS + MARGIN_XY, f"{name} row inside Ragnaros's circle")

    def test_ragnaros_row_is_outside_every_room_and_named_inside_his_circle(self):
        rag = _rows()[8]
        for arena_name, arena in _arenas().items():
            self.assertTrue(_outside(arena, rag["pos"], MARGIN_XY), f"Ragnaros row inside {arena_name}'s arena")
        d = math.hypot(rag["pos"][0] - RAGNAROS_CENTER[0], rag["pos"][1] - RAGNAROS_CENTER[1])
        # The user's ruling (HANDOFF section 10 #11 B): near him, so inside the 95 yd circle, 45 to 75 yd from his spot,
        # on the floor band of the ring (z -245 to -195).
        self.assertLess(d, RAGNAROS_RADIUS)
        self.assertTrue(45.0 <= math.hypot(rag["pos"][0] - RAGNAROS_BOSS_SPOT[0],
                                            rag["pos"][1] - RAGNAROS_BOSS_SPOT[1]) <= 75.0)
        self.assertTrue(RAGNAROS_Z[0] <= rag["pos"][2] <= RAGNAROS_Z[1])

    def test_ragnaros_row_is_clear_of_pull_33_patrol_aggro(self):
        rag = _rows()[8]
        d = min(_seg_dist(rag["pos"][0], rag["pos"][1], PATROL_566600[i], PATROL_566600[(i + 1) % len(PATROL_566600)])
                for i in range(len(PATROL_566600)))
        self.assertGreaterEqual(d, PATROL_AGGRO_YD + PATROL_MARGIN_YD)
        # The handoff's mid-ring point stays inside the aggro (T0 report): it is why the spot moved.
        old = min(_seg_dist(852.0, -774.0, PATROL_566600[i], PATROL_566600[(i + 1) % len(PATROL_566600)])
                  for i in range(len(PATROL_566600)))
        self.assertLess(old, PATROL_AGGRO_YD)

    def test_deletes_only_its_own_rows_and_keeps_the_entrance(self):
        text = SQL.read_text()
        self.assertIn("DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 409 AND (`creature_entry` <> 0 OR "
                      "`location_index` > 0);", text)
        self.assertNotIn("(409, 0, 0,", text)

    def test_the_reached_row_waits_for_majordomo_and_the_raid_holds_its_ghosts(self):
        conf = (MODULE / "conf/mod_dungeon_checkpoint.conf.dist").read_text()
        code = (MODULE / "src/dungeon_checkpoint_mgr.cpp").read_text()
        slot = re.search(r"SLOT_MAJORDOMO\s*= (\d+),", HEADER.read_text())[1]
        gate = f"409:{_rows()[8]['order']}:{slot}"
        for key, value in (("ReachAfterBoss", gate), ("GhostDuringFightMaps", "409")):
            self.assertIn(f'\nDungeonCheckpoint.{key} = "{value}"\n', conf)
            self.assertIn(f'"DungeonCheckpoint.{key}", "{value}")', code)

    def test_orientations_are_radians(self):
        for row in _rows():
            self.assertTrue(0.0 <= row["o"] < 2 * math.pi)


if __name__ == "__main__":
    unittest.main()
