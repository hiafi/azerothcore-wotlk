"""build_patch_rf.py (Reforged overlay): the row merge on tiny synthetic tables, archive selection, and the remap range.

Pure functions; no MPQ is read. The real build runs the same merge on the real archives and stops on an unknown
collision or an unknown shared DBC.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_build_patch_rf.py
"""

from __future__ import annotations

import copy
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import build_patch_rf as rf  # noqa: E402
from lib import dbcfile, dbcfmt, source  # noqa: E402


def typed_row(table):
    """empty_row with float columns as 0.0, the way read_dbc returns them."""
    row = dbcfile.empty_row(table)
    for ch, col in zip(table.fmt, table.columns):
        if ch == "f":
            row[col] = 0.0
    return row


def model(id_, name, scale=1.0):
    row = typed_row(dbcfmt.CREATUREMODELDATA)
    row.update(ID=id_, ModelName=name, ModelScale=scale)
    return row


def display(id_, model_id, texture=""):
    row = typed_row(dbcfmt.CREATUREDISPLAYINFO)
    row.update(ID=id_, ModelID=model_id, CreatureModelScale=1.0, TextureVariation_1=texture)
    return row


def wma(id_, map_id, area_id, name):
    return {"ID": id_, "MapID": map_id, "AreaID": area_id, "AreaName": name, "LocLeft": 1.0, "LocRight": 0.0,
            "LocTop": 1.0, "LocBottom": 0.0, "DisplayMapID": -1, "DefaultDungeonFloor": 0, "ParentWorldMapID": -1}


def floor(id_, map_id, index):
    return {"ID": id_, "MapID": map_id, "FloorIndex": index, "MinX": 0.0, "MaxX": 1.0, "MinY": 0.0, "MaxY": 1.0,
            "ParentWorldMapID": 39}


def chunk(id_, map_id, group, floor_id):
    return {"ID": id_, "MapID": map_id, "WMOGroupID": group, "DungeonMapID": floor_id, "MinZ": -500.0}


def merge(stock, ours, reforged, names=None):
    names = names or list(stock)
    return rf.merge_tables(copy.deepcopy(stock), copy.deepcopy(ours), copy.deepcopy(reforged), names)


def ids(rows):
    return [r["ID"] for r in rows]


class DbcDiffTest(unittest.TestCase):
    STOCK = {"CreatureModelData": [model(1, "a.mdx"), model(2, "b.mdx"), model(3, "c.mdx")]}

    def test_reforged_edit_of_a_stock_row_survives_our_untouched_copy(self):
        ours = {"CreatureModelData": self.STOCK["CreatureModelData"] + [model(90001, "ours.mdx")]}
        reforged = {"CreatureModelData": [model(1, "a.mdx"), model(2, "b_hd.mdx"), model(3, "c.mdx")]}
        out = merge(self.STOCK, ours, reforged)["CreatureModelData"].rows
        self.assertEqual([(r["ID"], r["ModelName"]) for r in out],
                         [(1, "a.mdx"), (2, "b_hd.mdx"), (3, "c.mdx"), (90001, "ours.mdx")])

    def test_our_edit_of_a_stock_row_wins_over_reforgeds_edit(self):
        ours = {"CreatureModelData": [model(1, "a.mdx"), model(2, "b_ours.mdx", 2.0), model(3, "c.mdx")]}
        reforged = {"CreatureModelData": [model(1, "a_hd.mdx"), model(2, "b_hd.mdx"), model(3, "c.mdx")]}
        out = merge(self.STOCK, ours, reforged)["CreatureModelData"].rows
        self.assertEqual([(r["ID"], r["ModelName"]) for r in out],
                         [(1, "a_hd.mdx"), (2, "b_ours.mdx"), (3, "c.mdx")])
        self.assertEqual(out[1]["ModelScale"], 2.0)

    def test_our_deletion_of_a_stock_row_removes_it(self):
        ours = {"CreatureModelData": [model(1, "a.mdx"), model(3, "c.mdx")]}
        reforged = {"CreatureModelData": [model(1, "a_hd.mdx"), model(2, "b_hd.mdx"), model(3, "c.mdx")]}
        res = merge(self.STOCK, ours, reforged)["CreatureModelData"]
        self.assertEqual(ids(res.rows), [1, 3])
        self.assertIn("1 deleted", res.lines[0])

    def test_reforgeds_deletion_of_a_stock_row_survives(self):
        ours = {"CreatureModelData": self.STOCK["CreatureModelData"]}
        reforged = {"CreatureModelData": [model(1, "a.mdx"), model(3, "c.mdx")]}
        self.assertEqual(ids(merge(self.STOCK, ours, reforged)["CreatureModelData"].rows), [1, 3])

    def test_strings_compare_by_value_not_offset(self):
        # Same text at different string-block offsets in two files is not a change.
        t = dbcfmt.CREATUREMODELDATA
        stock_rows = [model(1, "a.mdx"), model(2, "b.mdx")]
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp) / "x.dbc"
            p.write_bytes(dbcfile.pack_dbc_bytes(t, list(reversed(stock_rows)), sort=False))
            reread = sorted(dbcfile.read_dbc(p, t), key=lambda r: r["ID"])
        d = rf.diff(stock_rows, reread)
        self.assertEqual((d.added, d.changed, d.deleted), ([], [], set()))

    def test_duplicate_ids_stop(self):
        ours = {"CreatureModelData": self.STOCK["CreatureModelData"]}
        reforged = {"CreatureModelData": self.STOCK["CreatureModelData"] + [model(3, "again.mdx")]}
        with self.assertRaises(SystemExit):
            merge(self.STOCK, ours, reforged)


class CollisionTest(unittest.TestCase):
    STOCK = {"CreatureModelData": [model(1, "a.mdx")], "CreatureDisplayInfo": [display(10, 1)]}

    def tables(self):
        ours = {"CreatureModelData": [model(1, "a.mdx"), model(90001, "ours.mdx")],
                "CreatureDisplayInfo": [display(10, 1), display(90001, 90001)]}
        reforged = {"CreatureModelData": [model(1, "a.mdx"), model(90001, "rf.mdx"), model(90002, "rf2.mdx")],
                    "CreatureDisplayInfo": [display(10, 90001), display(500, 90001), display(501, 90002)]}
        return ours, reforged

    def test_collision_moves_the_reforged_row_and_rewrites_its_references(self):
        ours, reforged = self.tables()
        res = merge(self.STOCK, ours, reforged)
        lo, _ = rf.REMAP_RANGES["CreatureModelData"]
        models = {r["ID"]: r["ModelName"] for r in res["CreatureModelData"].rows}
        self.assertEqual(models, {1: "a.mdx", 90001: "ours.mdx", lo: "rf.mdx", 90002: "rf2.mdx"})
        displays = {r["ID"]: r["ModelID"] for r in res["CreatureDisplayInfo"].rows}
        # Reforged's edit of stock display 10 and its new display 500 follow the moved model; ours stays on ours.
        self.assertEqual(displays, {10: lo, 500: lo, 501: 90002, 90001: 90001})
        self.assertIn(f"90001->{lo}", res["CreatureModelData"].lines[-1])
        self.assertIn("CreatureDisplayInfo.ModelID: 2 row(s)", res["CreatureModelData"].lines[-1])

    def test_identical_rows_are_not_a_collision(self):
        ours, reforged = self.tables()
        reforged["CreatureModelData"][1] = model(90001, "ours.mdx")
        res = merge(self.STOCK, ours, reforged)
        self.assertEqual(len(res["CreatureModelData"].lines), 1)  # no remap line
        self.assertEqual(ids(res["CreatureModelData"].rows), [1, 90001, 90002])

    def test_remap_skips_taken_ids(self):
        ours, reforged = self.tables()
        lo, _ = rf.REMAP_RANGES["CreatureModelData"]
        reforged["CreatureModelData"].append(model(lo, "rf_in_range.mdx"))
        res = merge(self.STOCK, ours, reforged)
        models = {r["ID"]: r["ModelName"] for r in res["CreatureModelData"].rows}
        self.assertEqual(models[lo], "rf_in_range.mdx")
        self.assertEqual(models[lo + 1], "rf.mdx")

    def test_referencing_table_outside_the_merge_is_rewritten_and_returned(self):
        ours, reforged = self.tables()
        res = rf.merge_tables({"CreatureModelData": self.STOCK["CreatureModelData"]},
                              {"CreatureModelData": ours["CreatureModelData"]}, copy.deepcopy(reforged),
                              ["CreatureModelData"])
        lo, _ = rf.REMAP_RANGES["CreatureModelData"]
        self.assertEqual({r["ID"]: r["ModelID"] for r in res["CreatureDisplayInfo"].rows},
                         {10: lo, 500: lo, 501: 90002})

    def test_collision_without_a_remap_rule_stops(self):
        stock = {"SpellVisualEffectName": []}
        row = {"ID": 90001, "Name": "x", "FileName": "ours.m2", "AreaEffectSize": 0.0, "Scale": 1.0,
               "MinAllowedScale": 0.0, "MaxAllowedScale": 0.0}
        ours = {"SpellVisualEffectName": [row]}
        reforged = {"SpellVisualEffectName": [dict(row, FileName="rf.m2")]}
        with self.assertRaises(SystemExit) as e:
            merge(stock, ours, reforged)
        self.assertIn("no remap rule", str(e.exception))


class DungeonMapTest(unittest.TestCase):
    """Stock: one TBC floor (Karazhan 532) and a Wailing Caverns orphan floor. Ours: two Deadmines floors and the
    Wailing Caverns orphan deleted. Reforged: its own Deadmines floors (other ids), a TBC map of its own, and an edit
    of the orphan."""

    STOCK = {
        "WorldMapArea": [wma(39, 0, 40, "Westfall")],
        "DungeonMap": [floor(28, 43, 1), floor(50, 532, 1)],
        "DungeonMapChunk": [chunk(1, 43, 7, 28), chunk(2, 532, 9, 50)],
    }
    OURS = {
        "WorldMapArea": [wma(39, 0, 40, "Westfall"), wma(756, 36, 1581, "TheDeadmines")],
        "DungeonMap": [floor(50, 532, 1), floor(1000, 36, 1), floor(1001, 36, 2)],
        "DungeonMapChunk": [chunk(2, 532, 9, 50), chunk(10000, 36, 501, 1000), chunk(10001, 36, 502, 1001)],
    }
    REFORGED = {
        "WorldMapArea": [wma(39, 0, 40, "Westfall"), wma(756, 36, 1581, "TheDeadmines_rf"),
                         wma(799, 532, 3457, "Karazhan")],
        "DungeonMap": [dict(floor(28, 43, 1), MaxX=2.0), floor(50, 532, 1), floor(200, 36, 1), floor(201, 36, 2),
                       floor(202, 36, 3), floor(203, 532, 2)],
        "DungeonMapChunk": [chunk(1, 43, 7, 28), chunk(2, 532, 9, 50), chunk(3000, 36, 501, 200),
                            chunk(3001, 36, 777, 202), chunk(3002, 532, 10, 203)],
    }

    def test_our_maps_replace_reforgeds_and_tbc_stays(self):
        res = merge(self.STOCK, self.OURS, self.REFORGED)
        floors = res["DungeonMap"].rows
        self.assertEqual(sorted((r["MapID"], r["FloorIndex"], r["ID"]) for r in floors),
                         [(36, 1, 1000), (36, 2, 1001), (532, 1, 50), (532, 2, 203)])
        chunks = res["DungeonMapChunk"].rows
        self.assertEqual(sorted(ids(chunks)), [2, 3002, 10000, 10001])
        self.assertTrue(all(c["DungeonMapID"] in ids(floors) for c in chunks))
        areas = {r["ID"]: r["AreaName"] for r in res["WorldMapArea"].rows}
        self.assertEqual(areas, {39: "Westfall", 756: "TheDeadmines", 799: "Karazhan"})

    def test_no_duplicate_floors(self):
        res = merge(self.STOCK, self.OURS, self.REFORGED)
        pairs = [(r["MapID"], r["FloorIndex"]) for r in res["DungeonMap"].rows]
        self.assertEqual(len(pairs), len(set(pairs)))

    def test_drop_is_reported(self):
        res = merge(self.STOCK, self.OURS, self.REFORGED)
        self.assertTrue(any("dropped 3 Reforged row(s)" in line for line in res["DungeonMap"].lines))
        self.assertTrue(any("dropped 2 Reforged row(s)" in line for line in res["DungeonMapChunk"].lines))

    def test_a_floorless_map_of_ours_drops_reforgeds_floors(self):
        # Zul'Farrak: one WorldMapArea row, no floors. Reforged's floors there would mix two sets of art.
        ours = copy.deepcopy(self.OURS)
        ours["WorldMapArea"].append(wma(686, 209, 1176, "ZulFarrak"))
        reforged = copy.deepcopy(self.REFORGED)
        reforged["DungeonMap"].append(floor(300, 209, 1))
        res = merge(self.STOCK, ours, reforged)
        self.assertNotIn(209, {r["MapID"] for r in res["DungeonMap"].rows})

    def test_a_continent_zone_row_does_not_claim_the_continent(self):
        ours = copy.deepcopy(self.OURS)
        ours["WorldMapArea"].append(wma(900, 0, 6170, "Northshire"))
        reforged = copy.deepcopy(self.REFORGED)
        reforged["DungeonMap"].append(floor(301, 0, 1))
        res = merge(self.STOCK, ours, reforged)
        self.assertIn(301, ids(res["DungeonMap"].rows))

    def test_merged_floors_round_trip(self):
        res = merge(self.STOCK, self.OURS, self.REFORGED)
        rows = res["DungeonMap"].rows
        blob = dbcfile.pack_dbc_bytes(dbcfmt.DUNGEONMAP, rows, sort=False)
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp) / "DungeonMap.dbc"
            p.write_bytes(blob)
            self.assertEqual(dbcfile.read_dbc(p, dbcfmt.DUNGEONMAP), rows)


class ArchiveSelectionTest(unittest.TestCase):
    def archives(self, tmp, names):
        for n in names:
            (Path(tmp) / n).write_bytes(b"")
        return Path(tmp)

    def test_default_order_is_alphabetical_and_skips_the_overlay(self):
        with tempfile.TemporaryDirectory() as tmp:
            d = self.archives(tmp, ["patch-RF-S.mpq", "patch-RF-A.mpq", "patch-RF-P.mpq", "patch-RF-Z.mpq"])
            self.assertEqual([p.name for p in rf.rf_archives(d, "patch-RF-Z.mpq")],
                             ["patch-RF-A.mpq", "patch-RF-P.mpq", "patch-RF-S.mpq"])

    def test_explicit_order_must_name_every_archive(self):
        with tempfile.TemporaryDirectory() as tmp:
            d = self.archives(tmp, ["patch-RF-A.mpq", "patch-RF-P.mpq", "patch-RF-S.mpq"])
            self.assertEqual([p.name for p in rf.rf_archives(d, "patch-RF-Z.mpq", ["S", "A", "patch-RF-P.mpq"])],
                             ["patch-RF-S.mpq", "patch-RF-A.mpq", "patch-RF-P.mpq"])
            with self.assertRaises(SystemExit):
                rf.rf_archives(d, "patch-RF-Z.mpq", ["S", "A"])
            with self.assertRaises(SystemExit):
                rf.rf_archives(d, "patch-RF-Z.mpq", ["S", "A", "Q"])

    def test_later_archive_wins_and_shadows(self):
        a, b, c = Path("patch-RF-A.mpq"), Path("patch-RF-P.mpq"), Path("patch-RF-S.mpq")
        listings = {a: ["DBFilesClient/X.dbc"], b: ["DBFilesClient\\SoundEntries.dbc"],
                    c: ["DBFilesClient/soundentries.dbc"]}
        win = rf.winners(listings, [a, b, c])
        self.assertEqual(win["dbfilesclient\\soundentries.dbc"], (c, "DBFilesClient/soundentries.dbc", [b]))
        self.assertEqual(win["dbfilesclient\\x.dbc"][0], a)


class RemapRangeTest(unittest.TestCase):
    def test_remap_ranges_sit_outside_every_block_our_pipeline_mints_from(self):
        ids_yaml = source.load_ids(Path(rf.__file__).resolve().parent / "source" / "ids.yaml")
        for table, (lo, hi) in rf.REMAP_RANGES.items():
            block = ids_yaml[table.lower()]
            self.assertTrue(hi < block["start"] or lo > block["end"], f"{table} {lo}-{hi} overlaps {block}")
            for owner, blocks in (ids_yaml.get("reservations") or {}).items():
                if table.lower() in blocks:
                    b = blocks[table.lower()]
                    self.assertTrue(hi < b["start"] or lo > b["end"], f"{table} {lo}-{hi} overlaps {owner}")

    def test_every_remapped_table_names_its_references(self):
        for table in rf.REMAP_RANGES:
            self.assertIn(table, rf.REFERENCES)


if __name__ == "__main__":
    unittest.main()
