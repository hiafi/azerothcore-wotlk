"""
Sunken Temple build CP-ST: the dated checkpoint SQL for map 109 (modules/mod-dungeon-checkpoint/data/sql/db-world/
u_dungeon_checkpoint_2026_12_19_00.sql) holds seven reached-only rows, location_index 1..7, each INSERT value list
carrying all ten columns the statement names (reach_advances keeps its default 0). RB-161 / rule 147: no row lies inside
a fight's arena box (the nine rooms, the pit and the six statue ledges of MDB SunkenTempleRework.h), measured in the
plane with a 5 yd margin or by height with a 5 yd gap. Reads the files on disk (RB-109), not the live table, so it
passes before and after the deploy. The arena shapes are mirrored here and pinned against the header text, so a changed
room fails this test until the mirror and the rows are rechecked.
"""
import math
import re
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[3]
SQL = REPO_ROOT / "modules/mod-dungeon-checkpoint/data/sql/db-world/u_dungeon_checkpoint_2026_12_19_00.sql"
HEADER = REPO_ROOT / "modules/mod-dungeon-bosses/src/SunkenTemple/SunkenTempleRework.h"
COLUMNS = 10
ROW = re.compile(r"^\((109), (0), (\d+), (0), (-?[\d.]+), (-?[\d.]+), (-?[\d.]+), ([\d.]+), (\d+),$", re.M)
MARGIN_XY = 5.0
MARGIN_Z = 5.0

ALTAR = (-420.848, 94.7487, -174.196)
PIT_CENTER = (-467.59, 94.85)
STATUES = [(-515.553, 95.2582), (-419.849, 94.4837), (-491.4, 135.97), (-491.491, 53.4818), (-443.855, 136.101),
           (-443.417, 53.8312)]

# Each arena's defining lines in SunkenTempleRework.h (whitespace folded): the mirror below must match them.
HEADER_PINS = [
    "kRingZMin = -58.f", "kRingZMax = -49.f", "kRingCapYd = 60.f", "kPitRadiusYd = 50.f", "kLedgeDepthYd = 19.f",
    "kLedgeWidthYd = 26.f", "kLedgeStatueInsetYd = 3.f",
    "CappedBox(kDreamscytheSpot.XY(), kRingCapYd, -570.f, -400.f, -30.f, 70.f, kRingZMin, kRingZMax)",
    "CappedBox(kWeaverSpot.XY(), kRingCapYd, -570.f, -365.f, 120.f, 245.f, kRingZMin, kRingZMax)",
    "CappedBox(kPairSpot.XY(), kRingCapYd, -610.f, -515.f, 40.f, 200.f, kRingZMin, kRingZMax)",
    "kLairPocketX0 = -462.f", "kLairPocketX1 = -440.f", "kLairPocketY0 = -102.f", "kLairZMin = -94.f",
    "kLairZMax = -83.f", "Box(kLairPocketX1, -417.f, -128.f, -43.f, kLairZMin, kLairZMax)",
    "Box(kLairPocketX0, kLairPocketX1, -128.f, kLairPocketY0, kLairZMin, kLairZMax)",
    "Box(-520.f, kLairPocketX0, -128.f, -43.f, kLairZMin, kLairZMax)",
    "Box(-508.f, -426.f, 237.5f, 315.5f, -95.f, -85.f)",
    "Box(-703.4f, -620.4f, -62.8f, 20.2f, -95.f, -85.f)",
    "CappedBox(kPitCenter.XY(), kPitRadiusYd, -530.f, -405.f, 30.f, 160.f, -193.f, -183.f)",
    "RotatedRect(nearMid, out, kLedgeDepthYd, kLedgeWidthYd, -153.f, -144.f)",
    "kDreamscytheSpot{ -505.46f, 5.99f, -53.95f", "kWeaverSpot{ -464.85f, 193.80f, -53.95f",
    "kPairSpot{ -559.37f, 119.40f, -53.95f", "kPitCenter{ -467.59f, 94.85f, -189.73f",
    "kStairATop{ -372.62f, 111.52f, -53.95f", "kStairBTop{ -408.91f, 19.33f, -53.95f",
    "{ -515.553f, 95.2582f, -148.74f, -1.50098f }, { -419.849f, 94.4837f, -148.74f, 1.53589f }",
    "{ -491.4f, 135.97f, -148.74f, -2.68781f }, { -491.491f, 53.4818f, -148.74f, -0.610865f }",
    "{ -443.855f, 136.101f, -148.74f, 2.53073f }, { -443.417f, 53.8312f, -148.74f, 0.471239f }",
]


def _capped(center, cap, x0, x1, y0, y1, n=32):
    pts = []
    for i in range(n):
        a = i * 2 * math.pi / n
        p = (min(max(center[0] + cap * math.cos(a), x0), x1), min(max(center[1] + cap * math.sin(a), y0), y1))
        if not pts or math.dist(pts[-1], p) > 0.05:
            pts.append(p)
    if len(pts) > 1 and math.dist(pts[0], pts[-1]) <= 0.05:
        pts.pop()
    return pts


def _rect(x0, x1, y0, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def _ledge(statue):
    s = STATUES[statue]
    out = math.atan2(s[1] - PIT_CENTER[1], s[0] - PIT_CENTER[0])
    near = (s[0] - 3.0 * math.cos(out), s[1] - 3.0 * math.sin(out))
    far = (near[0] + 19.0 * math.cos(out), near[1] + 19.0 * math.sin(out))
    side = out + math.pi / 2
    h = 13.0
    c, sn = math.cos(side), math.sin(side)
    return [(near[0] + h * c, near[1] + h * sn), (far[0] + h * c, far[1] + h * sn),
            (far[0] - h * c, far[1] - h * sn), (near[0] - h * c, near[1] - h * sn)]


# name -> (polygon, z min, z max); the ring floor band is z -58..-49.
ARENAS = {
    "dreamscythe": (_capped((-505.46, 5.99), 60, -570, -400, -30, 70), -58, -49),
    "weaver": (_capped((-464.85, 193.80), 60, -570, -365, 120, 245), -58, -49),
    "pair": (_capped((-559.37, 119.40), 60, -610, -515, 40, 200), -58, -49),
    # the lair less the kept packs' pocket (LairArena, three boxes; R-1 GA-m11): a subset of the old box
    "lair": (_rect(-440, -417, -128, -43), -94, -83),
    "lair_east": (_rect(-462, -440, -128, -102), -94, -83),
    "lair_south": (_rect(-520, -462, -128, -43), -94, -83),
    "avatar": (_rect(-508, -426, 237.5, 315.5), -95, -85),
    "shade": (_rect(-703.4, -620.4, -62.8, 20.2), -95, -85),
    "pit": (_capped(PIT_CENTER, 50, -530, -405, 30, 160), -193, -183),
}
for _i in range(6):
    ARENAS["ledge%d" % (_i + 1)] = (_ledge(_i), -153, -144)


def _inside(poly, x, y):
    c = False
    for i in range(len(poly)):
        a, b = poly[i], poly[(i + 1) % len(poly)]
        if (a[1] > y) != (b[1] > y) and x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]:
            c = not c
    return c


def _edge_dist(poly, x, y):
    if _inside(poly, x, y):
        return 0.0
    best = 1e9
    for i in range(len(poly)):
        a, b = poly[i], poly[(i + 1) % len(poly)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        ln = dx * dx + dy * dy
        t = 0.0 if ln == 0 else max(0.0, min(1.0, ((x - a[0]) * dx + (y - a[1]) * dy) / ln))
        best = min(best, math.hypot(x - a[0] - t * dx, y - a[1] - t * dy))
    return best


def nearest_arenas(x, y, z):
    """Every arena as (plane distance, height gap, name); the gap is 0 inside the arena's z band."""
    out = []
    for name, (poly, z0, z1) in ARENAS.items():
        gap = 0.0 if z0 <= z <= z1 else min(abs(z - z0), abs(z - z1))
        out.append((_edge_dist(poly, x, y), gap, name))
    return sorted(out)


def _rows():
    return [(int(m[3]), tuple(float(m[i]) for i in (5, 6, 7)), float(m[9]), float(m[8]))
            for m in ROW.finditer(SQL.read_text())]


class SunkenTempleCheckpointRowsTest(unittest.TestCase):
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
            self.assertTrue(10 <= reach <= 25, f"row {idx} reach {reach}")

    def test_deletes_only_its_own_rows(self):
        text = SQL.read_text()
        self.assertIn("DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 109 AND `creature_entry` = 0 AND "
                      "`location_index` > 0;", text)

    def test_the_arena_mirror_matches_the_header(self):
        text = " ".join(HEADER.read_text().split())
        for pin in HEADER_PINS:
            self.assertIn(pin, text, f"SunkenTempleRework.h changed: recheck the mirror and the rows ({pin})")

    def test_ring_rows_are_the_designer_stair_tops(self):
        rows = {r[0]: r[1] for r in _rows()}
        self.assertEqual((-372.62, 111.52, -53.95), rows[1])
        self.assertEqual((-408.91, 19.33, -53.95), rows[2])

    def test_no_row_inside_an_arena_box(self):
        for idx, pos, _reach, _o in _rows():
            for plane, gap, name in nearest_arenas(*pos):
                self.assertTrue(plane >= MARGIN_XY or gap >= MARGIN_Z,
                                f"row {idx} {pos} is {plane:.1f} yd (gap {gap:.1f}) from {name}")

    def test_each_rows_nearest_arena_is_listed(self):
        """RB-161: the nearest arena (plane distance, height gap) of every row, pinned so a drift shows."""
        expected = {1: ("ledge2", 31.4), 2: ("ledge6", 31.2), 3: ("ledge2", 112.4), 4: ("weaver", 36.5),
                    5: ("shade", 29.8), 6: ("ledge2", 9.3), 7: ("pit", 0.0)}
        for idx, pos, _reach, _o in _rows():
            name, dist = expected[idx]
            got = [a for a in nearest_arenas(*pos) if a[2] == name][0]
            self.assertAlmostEqual(dist, got[0], delta=1.0, msg=f"row {idx} {name}")

    def test_altar_row_sits_above_the_pit_floor_band_off_the_altar(self):
        pos = {r[0]: r[1] for r in _rows()}[7]
        self.assertGreaterEqual(math.dist(pos, ALTAR), 3.0)
        self.assertLess(math.dist(pos, ALTAR), 6.0)
        pit = ARENAS["pit"]
        self.assertGreaterEqual(pos[2] - pit[2], MARGIN_Z)

    def test_shade_row_is_clear_of_the_west_opening(self):
        pos = {r[0]: r[1] for r in _rows()}[5]
        self.assertGreaterEqual(math.dist(pos[:2], (-660.5, 18.0)), 30.0)


if __name__ == "__main__":
    unittest.main()
