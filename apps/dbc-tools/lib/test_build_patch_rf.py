"""build_patch_rf.py (Reforged overlay): the row merge on tiny synthetic tables, archive selection, and the remap range.

Pure functions; no MPQ is read. The real build runs the same merge on the real archives and stops on an unknown
collision or an unknown shared DBC.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_build_patch_rf.py
"""

from __future__ import annotations

import contextlib
import copy
import io
import sys
import tempfile
import unittest
import unittest.mock
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import build_patch_rf as rf  # noqa: E402
from lib import dbcfile, dbcfmt, rf_overlay, source  # noqa: E402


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


def transform(id_, map_id, new_floor):
    return {"ID": id_, "MapID": map_id, "RegionMinX": -20000.0, "RegionMinY": -20000.0, "RegionMaxX": 20000.0,
            "RegionMaxY": 20000.0, "NewMapID": map_id, "RegionOffsetX": 0.0, "RegionOffsetY": 0.0,
            "NewDungeonMapID": new_floor}


def sound(id_, name):
    row = typed_row(dbcfmt.SOUNDENTRIES)
    row.update(ID=id_, Name=name)
    return row


def merge(stock, ours, reforged, names=None):
    names = names or list(stock)
    return rf.merge_tables(copy.deepcopy(stock), copy.deepcopy(ours), copy.deepcopy(reforged), names)


def ids(rows):
    return [r["ID"] for r in rows]


class LoginSceneSpliceTest(unittest.TestCase):
    """AccountLogin.lua: Reforged's copy with our login scene block, never either whole file."""
    PICK = ('\tif (IsStreamingTrial()) then\r\n\t\tAccountLoginCinematicsButton:Disable();\r\n'
            '\t\tAccountLogin:SetModel("a.m2");\r\n\telse\r\n\t\tAccountLogin:SetModel("b.m2");\r\n\tend\r\n')
    OURS = ("-- server: login scene begin\r\nLOGIN_SCENE = \"classic\";\r\n"
            "function AccountLogin_SetLoginScene(self)\r\nend\r\n-- server: login scene end\r\n\r\n"
            "function AccountLogin_OnLoad(self)\r\n\tself:SetCamera(0);\r\n"
            "\tAccountLogin_SetLoginScene(self); -- server: login scene\r\nend\r\n")
    RF = ("function AccountLogin_OnLoad(self)\r\n\tself:SetCamera(0);\r\n" + PICK +
          "\r\n\t-- Remover bot\xf5es\r\n\tAccountLoginTOSButton:Hide();\r\nend\r\n")

    def splice(self, ours=OURS, rf=RF):
        return rf_splice(ours, rf)

    def test_reforged_keeps_its_code_and_gets_our_block_and_call(self):
        out = self.splice()
        self.assertTrue(out.startswith("-- server: login scene begin\r\nLOGIN_SCENE"))
        self.assertIn("AccountLoginTOSButton:Hide();", out)
        self.assertIn("bot\xf5es", out)
        self.assertIn("\tself:SetCamera(0);\r\n\tAccountLogin_SetLoginScene(self); -- server: login scene\r\n", out)
        self.assertNotIn("SetModel", out)
        self.assertNotIn("IsStreamingTrial", out)

    def test_line_endings_follow_reforged(self):
        out = self.splice(rf=self.RF.replace("\r\n", "\n"))
        self.assertNotIn("\r", out)
        self.assertIn("LOGIN_SCENE", out)

    def test_missing_pieces_stop_the_build(self):
        with self.assertRaises(SystemExit):
            self.splice(ours=self.OURS.replace("-- server: login scene end", ""))
        with self.assertRaises(SystemExit):
            self.splice(ours=self.OURS.replace("\tAccountLogin_SetLoginScene(self);", "\tfoo();"))
        with self.assertRaises(SystemExit):
            self.splice(rf=self.RF.replace(self.PICK, ""))
        with self.assertRaises(SystemExit):
            self.splice(rf=self.OURS + self.RF)

    def test_only_account_login_is_spliced(self):
        self.assertEqual(rf.LUA_SPLICES, {"interface\\gluexml\\accountlogin.lua"})


class ReforgedVariantTest(unittest.TestCase):
    """reforged/** variants: packed as they are, only while their recorded base is Reforged's current copy."""
    RF = b"-- Reforged CharacterCreate.lua\r\n"

    def variant(self, base=RF):
        digest = rf.hashlib.sha256(base).hexdigest()
        return f"-- server: Reforged base sha256 {digest}\r\nMAX_CLASSES_PER_RACE = 11;\r\n".encode()

    def test_a_variant_on_the_current_copy_passes(self):
        rf.check_variant("x.lua", self.variant(), self.RF)

    def test_a_changed_reforged_copy_stops_the_build(self):
        with self.assertRaises(SystemExit):
            rf.check_variant("x.lua", self.variant(), self.RF + b"-- patched\r\n")

    def test_a_missing_or_doubled_base_line_stops_the_build(self):
        with self.assertRaises(SystemExit):
            rf.check_variant("x.lua", b"MAX_CLASSES_PER_RACE = 11;\r\n", self.RF)
        with self.assertRaises(SystemExit):
            rf.check_variant("x.lua", self.variant() + self.variant(), self.RF)

    def test_a_path_reforged_no_longer_ships_stops_the_build(self):
        with self.assertRaises(SystemExit):
            rf.check_variant("x.lua", self.variant(), None)

    def test_load_variants_keys_by_client_path_and_skips_dotfiles(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "Interface" / "GlueXML").mkdir(parents=True)
            (root / "Interface" / "GlueXML" / "CharacterCreate.lua").write_bytes(b"a")
            (root / "Interface" / "GlueXML" / ".CharacterCreate.lua.swp").write_bytes(b"b")
            out = rf.load_variants(root)
        self.assertEqual(out, {"interface\\gluexml\\charactercreate.lua":
                               ("Interface\\GlueXML\\CharacterCreate.lua", b"a")})

    def test_a_missing_folder_stops_and_none_means_no_variants(self):
        self.assertEqual(rf.load_variants(None), {})
        with self.assertRaises(SystemExit):
            rf.load_variants(Path("/nonexistent/reforged"))

    def test_a_missing_default_folder_only_warns(self):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(rf.load_variants(Path("/nonexistent/reforged"), required=False), {})
        self.assertIn("WARNING", out.getvalue())


def rf_splice(ours: str, reforged: str) -> str:
    return rf.splice_login_scene(ours.encode("latin-1"), reforged.encode("latin-1")).decode("latin-1")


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


class WorldMapTransformsTest(unittest.TestCase):
    """H1: Reforged's whole-map transforms force Reforged floors. On a map we cover the floor is dropped, so the
    transform must go too; Reforged ships the table and we do not."""

    def reforged(self, transforms):
        rf_tables = copy.deepcopy(DungeonMapTest.REFORGED)
        rf_tables["WorldMapTransforms"] = transforms
        return rf_tables

    def test_transforms_on_covered_maps_or_dropped_floors_go_and_the_rest_stay(self):
        stock_wmt = transform(4, 600, 50)  # stock-style: a TBC floor that stays
        res = merge(DungeonMapTest.STOCK, DungeonMapTest.OURS,
                    self.reforged([stock_wmt, transform(11, 36, 200), transform(12, 532, 203),
                                   transform(15, 0, 201)]))
        self.assertEqual(ids(res["WorldMapTransforms"].rows), [4, 12])
        self.assertTrue(any("dropped 2 Reforged row(s)" in line for line in res["WorldMapTransforms"].lines))

    def test_untouched_transforms_are_not_shipped(self):
        res = merge(DungeonMapTest.STOCK, DungeonMapTest.OURS, self.reforged([transform(12, 532, 203)]))
        self.assertNotIn("WorldMapTransforms", res)

    def test_an_unresolved_floor_reference_stops_the_build(self):
        with self.assertRaises(SystemExit) as e:
            merge(DungeonMapTest.STOCK, DungeonMapTest.OURS, self.reforged([transform(12, 532, 9999)]))
        self.assertIn("NewDungeonMapID 9999", str(e.exception))

    def test_dungeonmap_problems(self):
        tables = {"DungeonMap": [floor(1, 36, 1)], "DungeonMapChunk": [chunk(5, 36, 1, 1), chunk(6, 36, 2, 7)],
                  "WorldMapTransforms": [transform(2, 530, 0), transform(3, 36, 8)]}
        self.assertEqual(len(rf.dungeonmap_problems(tables)), 2)


class LayerTest(unittest.TestCase):
    STOCK = [sound(1, "a"), sound(2, "b"), sound(3, "c")]

    def test_later_copy_wins_conflicts_and_earlier_additions_survive(self):
        p = [sound(1, "a_p"), sound(2, "b_p"), sound(3, "c"), sound(19801, "p_only"), sound(990001, "shared")]
        s = [sound(1, "a"), sound(2, "b_s"), sound(3, "c"), sound(990001, "shared"), sound(990002, "s_only")]
        rows, lines = rf.layer(self.STOCK, [p, s])
        self.assertEqual({r["ID"]: r["Name"] for r in rows},
                         {1: "a_p", 2: "b_s", 3: "c", 19801: "p_only", 990001: "shared", 990002: "s_only"})
        self.assertIn("wins 1 row(s)", lines[0])

    def test_one_copy_is_unchanged(self):
        p = [sound(3, "c"), sound(1, "a")]
        self.assertEqual(rf.layer(self.STOCK, [p])[0], p)

    def test_layered_rows_take_our_diff_on_top(self):
        p = [*self.STOCK, sound(19801, "p_only")]
        s = [*self.STOCK, sound(990002, "s_only")]
        layered, _ = rf.layer(self.STOCK, [p, s])
        ours = [*self.STOCK, sound(90001, "ours")]
        res = merge({"SoundEntries": self.STOCK}, {"SoundEntries": ours}, {"SoundEntries": layered})
        self.assertEqual(sorted(ids(res["SoundEntries"].rows)), [1, 2, 3, 19801, 90001, 990002])

    def test_only_sound_entries_is_layered(self):
        self.assertEqual(rf.LAYERED_TABLES, frozenset({"SoundEntries"}))


class FileRuleTest(unittest.TestCase):
    def test_classify(self):
        cases = [
            # (ours, rf, stock, ours_after_rf) -> action
            ((b"o", b"r", None, False), "ours"),
            ((b"o", b"o", None, False), None),        # identical
            ((b"o", b"r", None, True), None),         # W/X/Y/Z already win
            ((b"s", b"r", b"s", False), None),        # ours is stock, Reforged already wins (M1)
            ((b"s", b"r", b"s", True), "rf"),         # ours is stock but loads after Reforged: pack Reforged's
            ((b"o", b"r", b"s", False), "ours"),      # ours changed stock
        ]
        for args, want in cases:
            self.assertEqual(rf.classify_file(*args)[0], want, args)

    def test_model_family(self):
        self.assertEqual(rf.model_family("creature\\x\\x.m2"), "creature\\x\\x")
        self.assertEqual(rf.model_family("creature\\x\\x01.skin"), "creature\\x\\x")
        self.assertEqual(rf.model_family("creature\\x\\x0060-00.anim"), "creature\\x\\x")
        self.assertEqual(rf.model_family("world\\a_012.wmo"), "world\\a.wmo")
        self.assertIsNone(rf.model_family("creature\\x\\x.blp"))

    def test_split_family_is_reported(self):
        ours = {"c\\x.m2", "c\\x00.skin"}
        same = {"c\\x.m2", "c\\x00.skin"}
        more = {"c\\x.m2", "c\\x00.skin", "c\\x01.skin"}
        self.assertEqual(rf.split_families(ours, same, ["c\\x.m2"]), [])
        self.assertEqual(rf.split_families(ours, more, ["c\\x.m2"]), ["c\\x"])
        self.assertEqual(rf.split_families(ours, more, ["c\\y.blp"]), [])


class StockAndDeployTest(unittest.TestCase):
    def test_missing_stock_client_stops(self):
        with self.assertRaises(SystemExit):
            rf.load_stock(["dbfilesclient\\x.dbc"], Path("/nonexistent/stock"), None)

    def test_deploy_is_a_rename_from_a_root_dot_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "built.mpq"
            src.write_bytes(b"mpq")
            root = Path(tmp) / "root"
            out = rf.deploy(src, root, "patch-ZZ.mpq")
            self.assertEqual(out, root / "Data" / "patch-ZZ.mpq")
            self.assertEqual(out.read_bytes(), b"mpq")
            self.assertEqual(sorted(p.name for p in root.iterdir()), ["Data"])


class HookTest(unittest.TestCase):
    def test_refresh_only_for_the_live_root(self):
        live, rf_root = Path("/srv/live"), Path("/srv/rf")
        self.assertIsNone(rf_overlay.should_refresh("/srv/live", live, rf_root))
        self.assertIn("not the live", rf_overlay.should_refresh("/tmp/testroot", live, rf_root))
        self.assertIn("RF_DEPLOY_ROOT", rf_overlay.should_refresh("/srv/live", live, None))
        self.assertIn("not the live", rf_overlay.should_refresh("/srv/live", None, rf_root))

    def test_a_failed_rebuild_exits_non_zero(self):
        live, rf_root = Path("/srv/live"), Path("/srv/rf")
        failed = unittest.mock.Mock(returncode=2)
        with unittest.mock.patch.object(rf_overlay, "_config", return_value=(live, rf_root)), \
                unittest.mock.patch.object(rf_overlay.subprocess, "run", return_value=failed) as run, \
                contextlib.redirect_stderr(io.StringIO()) as err, contextlib.redirect_stdout(io.StringIO()):
            with self.assertRaises(SystemExit) as e:
                rf_overlay.refresh_after_deploy("/srv/live")
        self.assertEqual(e.exception.code, 1)
        self.assertIn("REFORGED OVERLAY REBUILD FAILED (exit 2)", err.getvalue())
        self.assertIn("/srv/live/Data", run.call_args[0][0])

    def test_a_test_root_does_not_run_the_build(self):
        with unittest.mock.patch.object(rf_overlay, "_config", return_value=(Path("/srv/live"), Path("/srv/rf"))), \
                unittest.mock.patch.object(rf_overlay.subprocess, "run") as run, \
                contextlib.redirect_stdout(io.StringIO()):
            self.assertFalse(rf_overlay.refresh_after_deploy("/tmp/testroot"))
        run.assert_not_called()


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
            self.assertIsNotNone(rf.order_warning(rf.rf_archives(d, "patch-RF-Z.mpq", ["S", "A", "P"])))
            self.assertIsNone(rf.order_warning(rf.rf_archives(d, "patch-RF-Z.mpq")))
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
