"""
Molten Core build T0, the trash cut: the pull table (HANDOFF 3.13) pinned to its three homes.

  1. data/sql/updates/pending_db_world/rev_trash_molten_core.sql removes 105 of the 207 stock trash spawns, moves the
     creatures rulings #7 and #8 and the build default n move, joins four patrols, and rewrites the formation and
     linked_respawn rows that go with them;
  2. modules/mod-dungeon-bosses/src/MoltenCore/TrashPacks.cpp holds the 102 kept spawns as { pull, guid } rows
     (MoltenCoreKit::SetTrashPacks);
  3. this file holds the table itself: the stock trash (guid and entry, read from the live world on 2026-12-23), the
     33 pulls and the kinds each holds.

The test reads the repository only, never the live world, so it passes before and after the deploy's write run
(RB-109): the stock list below is the pre-cut state, and the SQL is checked against it, not against the database.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_trash_packs.py
"""

from __future__ import annotations

import math
import re
import unittest
from collections import Counter
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
SQL_FILE = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_trash_molten_core.sql"
MDB_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
PACKS_FILE = MDB_DIR / "MoltenCore" / "TrashPacks.cpp"
LOADER_FILE = MDB_DIR / "dungeon_bosses_loader.cpp"

KIND_NAME = {
    11658: "Giant", 11659: "Destroyer", 11665: "Annihilator", 11666: "Firewalker", 11667: "Flameguard",
    11668: "Firelord", 11669: "Imp", 11671: "CoreHound", 11673: "Ancient", 12076: "Elemental", 12100: "Reaver",
    12101: "Surger",
}

STOCK_TRASH = {
    11658: ["56702", "56704-56708", "56710", "56714-56718", "56747"],
    11659: ["56700", "56701", "56703", "56709", "56711-56713", "56719", "56748"],
    11665: ["56727", "56733-56736", "56778", "56780", "56786", "56788-56791", "56796", "56800", "91273",
        "91276", "91281-91283"],
    11666: ["56722", "56729", "56750", "56781", "56792", "56797", "91257", "91261", "91265", "91268", "91277",
        "91286", "91290"],
    11667: ["56724", "56731", "56775", "56783", "56794", "56799", "91259", "91263", "91267", "91270", "91279",
        "91288", "91292"],
    11668: ["56720", "56721", "56728", "56749", "56777", "56779", "56784", "56785", "56787", "56801", "91256",
        "91272", "91274", "91275", "91280", "91284", "91285", "91293"],
    11669: ["56549", "56555-56599", "56601-56604"],
    11671: ["56629-56644", "56646-56654"],
    11673: ["56667-56676", "56742-56746"],
    12076: ["56730", "56732", "56751", "56776", "56793", "56795", "91258", "91260", "91262", "91264", "91269",
        "91271", "91287", "91289"],
    12100: ["56723", "56782", "56798", "91266", "91278", "91291"],
    12101: ["56656-56662", "56664-56666", "56740", "56741"],
}

PULLS = {
    1: [56704, 56705],
    2: [56777],
    3: [56733],
    4: [91274, 56796],
    5: [56720, 56728],
    6: [56716, 56717, 56736],
    7: [56584, 56585, 56586, 56587, 56588, 56589, 56590, 56591, 56592, 56593],
    8: [56594, 56595, 56596, 56597, 56598, 56599, 56601, 56602, 56603, 56604, 91256],
    9: [56656],
    10: [56743],
    11: [56650, 56651, 56652, 56653, 56654],
    12: [56644, 56646, 56647, 56648, 56649, 56675],
    13: [56702, 56703],
    14: [56669, 56674],
    15: [56779, 56662],
    16: [91285, 56748],
    17: [56708, 56709, 91282],
    18: [56712, 56713],
    19: [56672, 56778],
    20: [56657, 56664],
    21: [91277, 91263],
    22: [91286, 91287, 91289, 91288],
    23: [91290, 91291, 91292],
    24: [56724, 56722, 56723, 56670],
    25: [56666, 56735, 56789],
    26: [56787, 91265, 91266, 91267],
    27: [56792, 56793, 56795, 56794],
    28: [91272, 56742],
    29: [91257, 91258, 91260, 91259],
    30: [56676, 56744],
    31: [56784, 56790],
    32: [56750, 56797, 56798, 56799, 56751],
    33: [56660],
}

KINDS = {
    1: {"Giant": 2},
    2: {"Firelord": 1},
    3: {"Annihilator": 1},
    4: {"Annihilator": 1, "Firelord": 1},
    5: {"Firelord": 2},
    6: {"Annihilator": 1, "Giant": 2},
    7: {"Imp": 10},
    8: {"Firelord": 1, "Imp": 10},
    9: {"Surger": 1},
    10: {"Ancient": 1},
    11: {"CoreHound": 5},
    12: {"Ancient": 1, "CoreHound": 5},
    13: {"Destroyer": 1, "Giant": 1},
    14: {"Ancient": 2},
    15: {"Firelord": 1, "Surger": 1},
    16: {"Destroyer": 1, "Firelord": 1},
    17: {"Annihilator": 1, "Destroyer": 1, "Giant": 1},
    18: {"Destroyer": 2},
    19: {"Ancient": 1, "Annihilator": 1},
    20: {"Surger": 2},
    21: {"Firewalker": 1, "Flameguard": 1},
    22: {"Elemental": 2, "Firewalker": 1, "Flameguard": 1},
    23: {"Firewalker": 1, "Flameguard": 1, "Reaver": 1},
    24: {"Ancient": 1, "Firewalker": 1, "Flameguard": 1, "Reaver": 1},
    25: {"Annihilator": 2, "Surger": 1},
    26: {"Firelord": 1, "Firewalker": 1, "Flameguard": 1, "Reaver": 1},
    27: {"Elemental": 2, "Firewalker": 1, "Flameguard": 1},
    28: {"Ancient": 1, "Firelord": 1},
    29: {"Elemental": 2, "Firewalker": 1, "Flameguard": 1},
    30: {"Ancient": 2},
    31: {"Annihilator": 1, "Firelord": 1},
    32: {"Elemental": 1, "Firewalker": 2, "Flameguard": 1, "Reaver": 1},
    33: {"Surger": 1},
}

ANCHOR_POS = {
    56604: (976.438, -895.323),
    56648: (1105.78, -990.316),
    56672: (708.752, -494.487),
    56708: (862.148, -589.327),
    56724: (644.141, -855.789),
    56779: (896.718, -631.05),
    91274: (1140.03, -583.332),
    91277: (679.887, -801.288),
    91285: (874.957, -550.344),
}

# Creatures that move into the pack they fight with: guid -> a member of that pack (rulings #7 and #8 A, default n),
# and the joined patrols: follower -> leader (the leader keeps its path, the follower stands 8 yd behind it).
MOVED = {91256: 56604, 56675: 56648, 56662: 56779, 56748: 91285, 91282: 56708, 91263: 91277, 56670: 56724,
         56796: 91274}
FOLLOWERS = {56674: 56669, 56664: 56657, 56676: 56744, 56778: 56672}
PATROL_LOST = {56662, 56670, 56675, 56674, 56664, 56676}
LEADER_PATHS = {56669: 566690, 56657: 566570, 56744: 567440, 56672: 566720}
PATROL_PATH = 566660        # the Surger of pull 25
PATROL_PAIR = {56735: (690.012, -843.639), 56789: (696.688, -852.352)}
PATROL_NEIGHBORS = {         # pulls 21, 24 and 26 where they stand in stock; a moved one is read from the rev
    91277: (679.887, -801.288), 91263: (637.097, -798.358), 56724: (644.141, -855.789), 56722: (661.078, -863.043),
    56723: (651.842, -862.057), 56670: (640.346, -838.716), 56787: (721.228, -945.115), 91265: (729.186, -906.097),
    91266: (726.876, -917.076), 91267: (733.841, -924.863),
}
KEPT_PATHS = {566560, 566570, 566600, 566660, 566690, 566720, 567420, 567430, 567440}
JOINS = {91256: 56604, 56675: 56648, 91282: 56708, 91285: 56748}        # member -> leader of an existing formation
BOSS_GUIDS = {56605, 56608, 56609, 56655, 56677, 56683, 56684, 56737}
FOLLOW_FLAG, EVADE_TOGETHER_FLAG, ASSIST_FLAGS = 0x200, 0x4, 0x3
WORD = "can" + "cel"        # LS N21: the word stays out of the build's files


def expand(spans):
    out = []
    for span in spans:
        lo, _, hi = span.partition("-")
        out.extend(range(int(lo), int(hi or lo) + 1))
    return out


STOCK = {guid: entry for entry, spans in STOCK_TRASH.items() for guid in expand(spans)}
KEPT = {guid for guids in PULLS.values() for guid in guids}
REMOVED = set(STOCK) - KEPT


def sql_text():
    """The rev without its comment lines."""
    return "\n".join(line for line in SQL_FILE.read_text(encoding="utf-8").splitlines()
                     if not line.lstrip().startswith("--"))


def statements():
    return [" ".join(part.split()) for part in sql_text().split(";") if part.strip()]


def numbers(text):
    return [int(v) for v in re.findall(r"-?\d+", text)]


def in_list(where):
    """The numbers inside `IN (...)` of a WHERE clause."""
    return numbers(re.search(r"IN \(([^)]*)\)", where).group(1))


def deletes(table):
    """Every `DELETE FROM table WHERE ...` as the WHERE clause."""
    return [s.split("WHERE", 1)[1].strip() for s in statements() if s.startswith("DELETE FROM `%s` " % table)]


def pack_rows():
    text = re.sub(r"//[^\n]*", "", PACKS_FILE.read_text(encoding="utf-8"))
    return [(int(p), int(g)) for p, g in re.findall(r"\{\s*(\d+)\s*,\s*(\d+)\s*\}", text)]


def updates():
    """guid -> (table, {column: value}) of every UPDATE of creature rows."""
    out = {}
    for s in statements():
        m = re.match(r"UPDATE `creature` SET (.*) WHERE `id` = (\d+) AND `guid` = (\d+)$", s)
        if not m:
            continue
        sets = dict((c, float(v)) for c, v in re.findall(r"`(\w+)` = (-?[\d.]+)", m.group(1)))
        out[int(m.group(3))] = (int(m.group(2)), sets)
    return out


def inserted_rows(table):
    for s in statements():
        if s.startswith("INSERT INTO `%s` " % table):
            return [numbers(row) for row in re.findall(r"\(([^()]*)\)", s.split("VALUES", 1)[1])]
    return []


class StockTableTest(unittest.TestCase):
    def test_the_stock_census(self):
        self.assertEqual(len(STOCK), 207, "207 stock trash spawns on map 409")
        self.assertEqual(set(STOCK.values()), set(KIND_NAME), "twelve trash kinds")
        self.assertEqual(sum(len(expand(v)) for v in STOCK_TRASH.values()), 207, "no guid listed under two kinds")

    def test_the_cut_and_the_sum(self):
        self.assertEqual(sorted(PULLS), list(range(1, 34)), "pulls 1 to 33")
        self.assertEqual(len(KEPT), 102, "101 stock kept guids plus Firelord 91256 (ruling #7 A)")
        self.assertEqual(len(REMOVED), 105, "106 stock removed guids less the Firelord that stays")
        self.assertEqual(len(KEPT) + len(REMOVED), 207)
        self.assertLessEqual(KEPT, set(STOCK))
        self.assertIn(91256, KEPT)

    def test_no_guid_in_two_pulls(self):
        flat = [g for guids in PULLS.values() for g in guids]
        self.assertEqual(len(flat), len(set(flat)))

    def test_kinds_per_pull(self):
        for pull, guids in PULLS.items():
            kinds = Counter(KIND_NAME[STOCK[g]] for g in guids)
            self.assertEqual(dict(kinds), KINDS[pull], "pull %d" % pull)

    def test_kind_totals_after_the_cut(self):
        totals = Counter(KIND_NAME[STOCK[g]] for g in KEPT)
        self.assertEqual(dict(totals), {
            "Giant": 6, "Destroyer": 5, "Annihilator": 8, "Firewalker": 9, "Flameguard": 8, "Firelord": 10, "Imp": 20,
            "CoreHound": 10, "Ancient": 9, "Elemental": 7, "Reaver": 4, "Surger": 6})
        for kind in ("Giant", "Firelord", "Ancient", "Surger"):
            self.assertGreaterEqual(totals[kind], 1, "quest 6822 needs every one of its four kinds")


class CppTableTest(unittest.TestCase):
    def test_the_rows_are_the_pull_table(self):
        rows = pack_rows()
        self.assertEqual(len(rows), 102)
        self.assertEqual(len({g for _, g in rows}), 102, "no guid twice")
        by_pull = {}
        for pull, guid in rows:
            by_pull.setdefault(pull, []).append(guid)
        self.assertEqual({p: sorted(g) for p, g in by_pull.items()}, {p: sorted(g) for p, g in PULLS.items()})

    def test_every_kept_guid_is_in_exactly_one_pull(self):
        rows = pack_rows()
        for guid in KEPT:
            self.assertEqual(sum(1 for _, g in rows if g == guid), 1, str(guid))

    def test_the_table_is_handed_to_the_frame_once_from_the_loader(self):
        self.assertEqual(PACKS_FILE.read_text(encoding="utf-8").count("MoltenCoreKit::SetTrashPacks(rows);"), 1)
        loader = LOADER_FILE.read_text(encoding="utf-8")
        self.assertEqual(len(re.findall(r"^void AddSC_mcore_trash_packs\(\);", loader, re.M)), 1)
        self.assertEqual(len(re.findall(r"^    AddSC_mcore_trash_packs\(\);", loader, re.M)), 1)
        self.assertIn("void AddSC_mcore_trash_packs()", PACKS_FILE.read_text(encoding="utf-8"))


class CutSqlTest(unittest.TestCase):
    def test_the_creature_deletes_are_exactly_the_removed_spawns_by_entry_and_guid(self):
        gone = {}
        for where in deletes("creature"):
            m = re.match(r"`id` = (\d+) AND `guid` IN \(([\d, ]+)\)$", where)
            self.assertIsNotNone(m, where)
            for guid in numbers(m.group(2)):
                self.assertNotIn(guid, gone, "deleted twice")
                gone[guid] = int(m.group(1))
        self.assertEqual(set(gone), REMOVED)
        for guid, entry in gone.items():
            self.assertEqual(STOCK[guid], entry, "the entry of %d" % guid)

    def test_bosses_and_their_adds_are_not_touched(self):
        for s in statements():
            if s.startswith(("DELETE FROM `creature` ", "UPDATE `creature` ")):
                for entry in re.findall(r"`id` = (\d+)", s):
                    self.assertIn(int(entry), KIND_NAME, s[:60])
        text = sql_text()
        self.assertNotIn("spawnMask", text, "the raid heroic bit is H's")
        for boss in BOSS_GUIDS:
            self.assertNotRegex(text, r"`guid` IN \([^)]*\b%d\b" % boss)

    def test_what_hangs_on_a_removed_spawn_goes_with_it(self):
        formation = [in_list(w) for w in deletes("creature_formations")]
        cut = set(formation[0])
        self.assertLessEqual(cut, REMOVED, "the cut deletes formation rows of removed members only")
        self.assertIn(56747, cut, "the Giant that was a member of 56748's pair")
        self.assertEqual(len(cut), 56)
        links = set(in_list(deletes("linked_respawn")[0]))
        self.assertLessEqual(links, REMOVED)
        self.assertEqual(len(links), 102)
        addons = set(in_list(deletes("creature_addon")[0]))
        self.assertLessEqual(addons, REMOVED)
        self.assertEqual(len(addons), 23)

    def test_waypoint_paths(self):
        paths = set(in_list(deletes("waypoint_data")[0]))
        self.assertEqual(len(paths), 18)
        self.assertFalse(paths & KEPT_PATHS, "a kept patrol keeps its path")
        for path in paths:
            guid = path // 10
            self.assertTrue(guid in REMOVED or guid in PATROL_LOST, "path %d: its creature walks no more" % path)
        self.assertLessEqual({p * 10 for p in PATROL_LOST}, paths, "the six paths of the creatures that lost theirs")

    def test_the_surger_of_pull_25_keeps_to_its_pair(self):
        """Its stock path led up to 190 yd from the two Annihilators, past two other pulls (Q-1, 2026-12-23)."""
        self.assertEqual(numbers(deletes("waypoint_data")[1].split("=")[1]), [PATROL_PATH])
        insert = next(s for s in statements() if s.startswith("INSERT INTO `waypoint_data`"))
        head, tail = insert.split("VALUES", 1)
        columns = re.findall(r"`(\w+)`", head)[1:]
        rows = [dict(zip(columns, (v.strip() for v in row.split(",")), strict=True))
                for row in re.findall(r"\(([^()]*)\)", tail)]
        self.assertEqual({int(r["id"]) for r in rows}, {PATROL_PATH})
        self.assertEqual([int(r["point"]) for r in rows], list(range(1, 7)))
        spots = [(float(r["position_x"]), float(r["position_y"])) for r in rows]
        self.assertEqual((spots[2], spots[5]), (spots[0], spots[3]), "there and back, no shortcut through a wall")
        pair = [PATROL_PAIR[guid] for guid in PULLS[25] if guid in PATROL_PAIR]
        self.assertEqual(len(pair), 2)
        for spot in spots:
            self.assertLessEqual(max(math.dist(spot, p) for p in pair), 31.0, spot)
        ups = updates()
        for guid, stock in PATROL_NEIGHBORS.items():
            place = (ups[guid][1]["position_x"], ups[guid][1]["position_y"]) if guid in ups else stock
            self.assertGreaterEqual(min(math.dist(spot, place) for spot in spots), 22.0, "wakes %d" % guid)

    def test_the_moves(self):
        ups = updates()
        self.assertEqual(set(ups), set(MOVED) | set(FOLLOWERS))
        self.assertEqual(len(ups), 12)
        for guid, (entry, sets) in ups.items():
            self.assertIn(guid, KEPT)
            self.assertEqual(STOCK[guid], entry)
            for col in ("position_x", "position_y", "position_z", "orientation"):
                self.assertIn(col, sets, "%d %s" % (guid, col))
            self.assertTrue(0.0 <= sets["orientation"] < 2 * math.pi, guid)
            if guid in PATROL_LOST:
                self.assertEqual((sets.get("MovementType"), sets.get("wander_distance")), (0.0, 0.0), guid)
        for guid, anchor in MOVED.items():
            if anchor in ANCHOR_POS:
                x, y = ups[guid][1]["position_x"], ups[guid][1]["position_y"]
                self.assertLessEqual(math.dist((x, y), ANCHOR_POS[anchor]), 14.0, "%d stands with its pack" % guid)
        addon = [in_list(s) for s in statements() if s.startswith("UPDATE `creature_addon` SET `path_id` = 0")]
        self.assertEqual(set(addon[0]), PATROL_LOST)

    def test_moved_creatures_share_a_pull_with_their_anchor(self):
        pull_of = {g: p for p, guids in PULLS.items() for g in guids}
        for guid, anchor in {**MOVED, **FOLLOWERS}.items():
            self.assertEqual(pull_of[guid], pull_of[anchor], guid)

    def test_formations(self):
        rows = {r[1]: r for r in inserted_rows("creature_formations")}
        self.assertEqual(len(rows), 12)
        for guid, leader in JOINS.items():
            self.assertEqual(rows[guid][:5], [leader, guid, 0, 0, 3], "joins its pack's assist row")
        for member, leader in FOLLOWERS.items():
            row = rows[member]
            self.assertEqual((row[0], row[2], row[3]), (leader, 8, 180), "8 yd behind, 180 degrees")
            self.assertTrue(row[4] & FOLLOW_FLAG, "follows")
            self.assertTrue(row[4] & EVADE_TOGETHER_FLAG, "evades with its leader")
            self.assertEqual(row[4] & ASSIST_FLAGS, ASSIST_FLAGS, "assists")
            leader_row = rows[leader]
            self.assertEqual(leader_row[:4], [leader, leader, 0, 0], "the leader's own row")
            self.assertEqual(leader_row[4] & ASSIST_FLAGS, ASSIST_FLAGS)
            self.assertEqual(leader_row[4] & EVADE_TOGETHER_FLAG, EVADE_TOGETHER_FLAG)
        self.assertEqual({row[0] for row in rows.values()} - KEPT, set())
        self.assertEqual({row[1] for row in rows.values()} - KEPT, set())
        self.assertEqual(set(LEADER_PATHS), {FOLLOWERS[f] for f in FOLLOWERS}, "four leaders, four paths walked")

    def test_linked_respawn_of_the_moved(self):
        rows = inserted_rows("linked_respawn")
        self.assertEqual(len(rows), 5)
        for guid, linked, link_type in rows:
            self.assertIn(guid, KEPT)
            self.assertIn(linked, BOSS_GUIDS)
            self.assertEqual(link_type, 0)
        self.assertEqual({r[0] for r in rows}, set(in_list(deletes("linked_respawn")[1])))


class StyleTest(unittest.TestCase):
    FILES = (SQL_FILE, PACKS_FILE, Path(__file__))

    def test_files_follow_editorconfig(self):
        for path in self.FILES:
            text = path.read_text(encoding="utf-8")
            self.assertTrue(text.endswith("\n") and not text.endswith("\n\n"), path.name)
            self.assertNotIn("\t", text, path.name)
            self.assertNotIn("\u2014", text, "%s: no em dash" % path.name)
            self.assertNotIn(WORD, text.lower(), path.name)
            for number, line in enumerate(text.splitlines(), 1):
                self.assertLessEqual(len(line), 120, "%s:%d" % (path.name, number))
                self.assertEqual(line, line.rstrip(), "%s:%d trailing space" % (path.name, number))

    def test_inserts_follow_a_delete(self):
        text = sql_text()
        for table in ("waypoint_data", "creature_formations", "linked_respawn"):
            self.assertLess(text.index("DELETE FROM `%s`" % table), text.index("INSERT INTO `%s`" % table))


if __name__ == "__main__":
    unittest.main()
