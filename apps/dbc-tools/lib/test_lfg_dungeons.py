"""
Dungeon finder declarations (lfg-classic-heroic): lib/dsl/lfg.py's lfg_group() / lfg_random() / lfg_heroic(), the rows
lib/lfg_dungeons.py builds from them, their SPELL_TABLES half (lfgdungeons_dbc, lfg_dungeon_template), the client
LFGDungeons.dbc / LFGDungeonGroup.dbc merge, the heroic final boss link, the scope reference check and the
generate.py wiring; lfg_dungeon() and last_encounter= (the Blackrock Depths sections, SectionTest); then the real
source/world/lfg_classic_heroic.py over the stock files.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_lfg_dungeons.py
"""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import generate  # noqa: E402
from lib import (  # noqa: E402
    dbcfile, dbcfmt, drop_guard, dungeon_heroic, lfg_dungeons, scope, source, spell_tables, state,
)
from lib.dsl import registry  # noqa: E402
from lib.table_testkit import codestyle_sql, generated_file, index_for, read_back, render, spec_for  # noqa: E402

IDS_CFG = {
    "lfgdungeons": {"start": 300, "end": 399}, "lfgdungeongroup": {"start": 12, "end": 31},
}
HEADER = "from lib.dsl.lfg import lfg_group, lfg_heroic, lfg_random\n"
DECLARATIONS = HEADER + (
    "lfg_group(12, name='Classic Heroic', order_index=5, type_id=5)\n"
    "lfg_group(1, order_index=6)\n"
    "lfg_random(300, 'Random Classic Heroic', group=12, like=260, expansion=0, min_level=60, max_level=62)\n"
    "lfg_heroic(301, normal=6, group=12)\n"
)
MASK = 0xFF01FE


def _load(text: str, ids_cfg: dict | None = None) -> dict:
    with tempfile.TemporaryDirectory() as d:
        path = Path(d) / "lfg_test.py"
        path.write_text(text)
        reg = registry.load_class_file(path, ids_cfg=IDS_CFG if ids_cfg is None else ids_cfg)
    return {key: list(getattr(reg, key)) for key in registry.MERGE_KEYS}


def _dungeon_row(id_, name, map_id, *, type_id=1, difficulty=0, group=1, texture="", expansion=0, min_level=15,
                 max_level=25, flags=3) -> dict:
    row = dbcfile.empty_row(dbcfmt.LFGDUNGEONS)
    row.update(
        ID=id_, Name_Lang_enUS=name, Name_Lang_deDE=f"{name} (de)", Name_Lang_Mask=MASK, MinLevel=min_level,
        MaxLevel=max_level, Target_Level=min_level + 4, Target_Level_Min=min_level + 2, Target_Level_Max=min_level + 5,
        MapID=map_id, Difficulty=difficulty, Flags=flags, TypeID=type_id, Faction=-1, TextureFilename=texture,
        ExpansionLevel=expansion, Group_Id=group, Description_Lang_Mask=0xFF01FC,
    )
    return row


STOCK_DUNGEONS = {
    6: _dungeon_row(6, "Deadmines", 36, texture="Deadmines"),
    40: _dungeon_row(40, "Stratholme - Main Gate", 329, texture="Stratholme", min_level=55, max_level=65),
    274: _dungeon_row(274, "Stratholme - Service Entrance", 329, texture="Stratholme", min_level=55, max_level=65),
    43: _dungeon_row(43, "Some Raid", 409, type_id=2, group=6),
    288: _dungeon_row(288, "The Crown Chemical Co.", 33, flags=15, group=11),
    260: _dungeon_row(260, "Random Burning Crusade Heroic", 0, type_id=6, difficulty=1, group=3, expansion=1,
                      min_level=70, max_level=73),
    258: _dungeon_row(258, "Random Classic Dungeon", 0, type_id=6, group=1, min_level=15, max_level=58),
}


def _group_row(id_, name, order, type_id) -> dict:
    row = dbcfile.empty_row(dbcfmt.LFGDUNGEONGROUP)
    row.update(ID=id_, Name_Lang_enUS=name, Name_Lang_Mask=MASK, OrderIndex=order, TypeID=type_id)
    return row


STOCK_GROUPS = {
    1: _group_row(1, "Classic Dungeons", 5, 1), 3: _group_row(3, "Burning Crusade Heroic", 3, 5),
    6: _group_row(6, "Classic Raid", 20, 2),
}
POSITIONS = {
    40: {"dungeonId": 40, "name": "Stratholme - Main Gate", "position_x": 3395.09, "position_y": -3380.25,
         "position_z": 142.702, "orientation": 0.1, "VerifiedBuild": 0},
}


def _heroic_dungeon(map_id: int, name: str) -> dict:
    return {"id": map_id, "map_id": map_id, "name": name, "heroic": {"encounter_ids": (1000,)}, "heroic_entries": {}}


def _credit(entry: int, normal_lfg: int, credit: int = 639) -> dict:
    return {
        "entry": entry, "creditType": 0, "creditEntry": credit, "lastEncounterDungeon": 0, "comment": "x - Heroic",
        "_normal_lfg": normal_lfg, dungeon_heroic.DERIVED: True,
    }


def _inputs(**kw) -> lfg_dungeons.LfgInputs:
    kw.setdefault("stock_dungeons", {k: dict(v) for k, v in STOCK_DUNGEONS.items()})
    kw.setdefault("stock_groups", {k: dict(v) for k, v in STOCK_GROUPS.items()})
    kw.setdefault("positions", dict(POSITIONS))
    return lfg_dungeons.LfgInputs(**kw)


def _expand(text: str = DECLARATIONS, dungeons=None, credits=None, **inputs):
    dsl = _load(text)
    dsl["dungeons"] = [_heroic_dungeon(36, "Deadmines")] if dungeons is None else dungeons
    dsl["instance_encounters"] = [_credit(1006, 6)] if credits is None else credits
    out = lfg_dungeons.expand(dsl, lambda: _inputs(**inputs))
    return dsl, out


class LayoutTest(unittest.TestCase):
    def test_lfg_dungeon_group_layout(self):
        table = dbcfmt.LFGDUNGEONGROUP
        self.assertEqual(len(table.fmt), 21)
        self.assertEqual(table.columns[:2], ("ID", "Name_Lang_enUS"))
        self.assertEqual(table.columns[17:], ("Name_Lang_Mask", "OrderIndex", "ParentGroupID", "TypeID"))
        self.assertEqual(table.sql_table, "")

    def test_lfg_dungeons_strings_are_read_as_strings(self):
        self.assertIn("TextureFilename", dbcfmt.LFGDUNGEONS.read_as_string)
        self.assertIn("Description_Lang_enUS", dbcfmt.LFGDUNGEONS.read_as_string)
        self.assertEqual(spell_tables.LFGDUNGEONS_COLUMNS, dbcfmt.LFGDUNGEONS.columns)

    def test_the_base_dump_columns_match(self):
        from lib import sql_dump, trainer_state  # noqa: PLC0415

        for table, columns in (("lfgdungeons_dbc", spell_tables.LFGDUNGEONS_COLUMNS),
                               ("lfg_dungeon_template", spell_tables.LFG_DUNGEON_TEMPLATE_COLUMNS)):
            with self.subTest(table=table):
                path = trainer_state.BASE_SQL_DIR / f"{table}.sql"
                self.assertEqual(tuple(sql_dump.parse_create_table_columns(path, table)), columns)

    def test_client_order_keeps_type_blocks_and_order_index(self):
        rows = [dict(r) for r in STOCK_DUNGEONS.values()]
        rows.append(_dungeon_row(301, "Deadmines", 36, type_id=5, difficulty=1, group=12))
        blob = dbcfile.pack_client_dbc(dbcfmt.LFGDUNGEONS, rows, rows)
        self.assertEqual([r["ID"] for r in scope.read_dbc_bytes(blob, dbcfmt.LFGDUNGEONS)],
                         [6, 40, 274, 288, 43, 301, 258, 260])
        groups = [*STOCK_GROUPS.values(), _group_row(12, "Classic Heroic", 5, 5)]
        groups[0] = {**groups[0], "OrderIndex": 6}
        blob = dbcfile.pack_client_dbc(dbcfmt.LFGDUNGEONGROUP, groups, groups)
        back = scope.read_dbc_bytes(blob, dbcfmt.LFGDUNGEONGROUP)
        self.assertEqual([r["ID"] for r in back], [3, 12, 1, 6])
        self.assertEqual(back[1]["Name_Lang_enUS"], "Classic Heroic")


class DeclarationTest(unittest.TestCase):
    def test_declarations_register(self):
        dsl = _load(DECLARATIONS)
        self.assertEqual([d["id"] for d in dsl["lfg_group_declarations"]], [12, 1])
        self.assertEqual([(d["id"], d["kind"]) for d in dsl["lfg_dungeon_declarations"]],
                         [(300, "random"), (301, "heroic")])
        self.assertTrue(dsl["lfg_group_declarations"][0]["new"])
        self.assertFalse(dsl["lfg_group_declarations"][1]["new"])

    def test_bad_arguments_raise(self):
        for call in (
            "lfg_group(12, order_index=5)",  # a new group needs a name and a type
            "lfg_group(12, name='x', order_index=-1, type_id=5)",
            "lfg_group(0, order_index=1)",
            "lfg_random(250, 'x', group=12, like=260, expansion=0, min_level=60, max_level=62)",  # outside the block
            "lfg_random(300, '', group=12, like=260, expansion=0, min_level=60, max_level=62)",
            "lfg_random(300, 'x', group=12, like=260, expansion=3, min_level=60, max_level=62)",
            "lfg_random(300, 'x', group=12, like=260, expansion=0, min_level=63, max_level=62)",
            "lfg_random(300, 'x', group=12, like=260, expansion=0, min_level=60, max_level=62, target_level=63)",
            "lfg_random(True, 'x', group=12, like=260, expansion=0, min_level=60, max_level=62)",
            "lfg_heroic(294, normal=6, group=12)",  # a stock id, outside the block
            "lfg_heroic(301, normal=0, group=12)",
            "lfg_heroic('301', normal=6, group=12)",
        ):
            with self.subTest(call=call), self.assertRaises(ValueError):
                _load(HEADER + call + "\n")

    def test_a_missing_block_raises(self):
        with self.assertRaises(ValueError):
            _load(HEADER + "lfg_heroic(301, normal=6, group=12)\n",
                  ids_cfg={"lfgdungeongroup": {"start": 12, "end": 31}})

    def test_one_id_twice_is_a_duplicate(self):
        with self.assertRaises(registry.DuplicateIdError):
            with tempfile.TemporaryDirectory() as d:
                for name in ("a.py", "b.py"):
                    (Path(d) / name).write_text(HEADER + "lfg_heroic(301, normal=6, group=12)\n")
                registry.load_classes_dir(Path(d), ids_cfg=IDS_CFG)


class ExpandTest(unittest.TestCase):
    def test_rows(self):
        dsl, out = _expand()
        self.assertEqual(out.errors, [])
        random, heroic = dsl["lfg_dungeons"]
        self.assertEqual(
            {k: random[k] for k in ("ID", "Name_Lang_enUS", "Name_Lang_deDE", "Name_Lang_Mask", "MinLevel", "MaxLevel",
                                    "Target_Level", "Target_Level_Min", "Target_Level_Max", "MapID", "Difficulty",
                                    "Flags", "TypeID", "ExpansionLevel", "Group_Id", "Faction")},
            {"ID": 300, "Name_Lang_enUS": "Random Classic Heroic", "Name_Lang_deDE": "", "Name_Lang_Mask": MASK,
             "MinLevel": 60, "MaxLevel": 62, "Target_Level": 60, "Target_Level_Min": 60, "Target_Level_Max": 62,
             "MapID": 0, "Difficulty": 1, "Flags": 3, "TypeID": 6, "ExpansionLevel": 0, "Group_Id": 12, "Faction": -1},
        )
        self.assertEqual(
            {k: heroic[k] for k in ("ID", "Name_Lang_enUS", "Name_Lang_deDE", "MinLevel", "MaxLevel", "Target_Level",
                                    "Target_Level_Min", "Target_Level_Max", "MapID", "Difficulty", "Flags", "TypeID",
                                    "TextureFilename", "ExpansionLevel", "Group_Id")},
            {"ID": 301, "Name_Lang_enUS": "Deadmines", "Name_Lang_deDE": "Deadmines (de)", "MinLevel": 60,
             "MaxLevel": 62, "Target_Level": 60, "Target_Level_Min": 60, "Target_Level_Max": 62, "MapID": 36,
             "Difficulty": 1, "Flags": 3, "TypeID": 5, "TextureFilename": "Deadmines", "ExpansionLevel": 0,
             "Group_Id": 12},
        )

    def test_groups(self):
        dsl, out = _expand()
        new, classic = sorted(dsl["lfg_groups"], key=lambda r: -r["ID"])
        self.assertEqual((new["ID"], new["Name_Lang_enUS"], new["OrderIndex"], new["TypeID"], new["Name_Lang_Mask"]),
                         (12, "Classic Heroic", 5, 5, MASK))
        self.assertEqual((classic["ID"], classic["Name_Lang_enUS"], classic["OrderIndex"], classic["TypeID"]),
                         (1, "Classic Dungeons", 6, 1))
        self.assertEqual(out.warnings, [])

    def test_a_shared_order_index_warns(self):
        _dsl, out = _expand(DECLARATIONS.replace("lfg_group(1, order_index=6)\n", ""))
        self.assertTrue(any("share OrderIndex 5" in w for w in out.warnings), out.warnings)

    def test_the_final_boss_points_at_the_heroic_entry(self):
        other = _credit(1001, 0, credit=643)
        dsl, out = _expand(credits=[_credit(1006, 6), other])
        self.assertEqual(out.errors, [])
        self.assertEqual(dsl["instance_encounters"][0]["lastEncounterDungeon"], 301)
        self.assertEqual(other["lastEncounterDungeon"], 0)
        self.assertTrue(any("completes on heroic encounter 1006" in n for n in out.notes))

    def test_a_second_expand_replaces(self):
        dsl, _out = _expand()
        lfg_dungeons.expand(dsl, lambda: _inputs())
        self.assertEqual([r["ID"] for r in dsl["lfg_dungeons"]], [300, 301])
        self.assertEqual(len(dsl["lfg_groups"]), 2)
        dsl["lfg_dungeon_declarations"] = []
        dsl["lfg_group_declarations"] = []
        lfg_dungeons.expand(dsl, lambda: self.fail("nothing declared: no inputs"))
        self.assertEqual((dsl["lfg_dungeons"], dsl["lfg_groups"]), ([], []))
        self.assertEqual(dsl["instance_encounters"][0]["lastEncounterDungeon"], 0)

    def test_positions_copy_the_normal_entry(self):
        text = DECLARATIONS + "lfg_heroic(304, normal=40, group=12)\nlfg_heroic(305, normal=274, group=12)\n"
        credits = [_credit(1006, 6), _credit(1033, 40, 10813), _credit(1040, 274, 10440)]
        dsl, out = _expand(text, dungeons=[_heroic_dungeon(36, "Deadmines"), _heroic_dungeon(329, "Stratholme")],
                           credits=credits)
        self.assertEqual(out.errors, [])
        (template,) = dsl["lfg_dungeon_templates"]
        self.assertEqual({c: template[c] for c in spell_tables.LFG_DUNGEON_TEMPLATE_COLUMNS}, {
            "dungeonId": 304, "name": "Stratholme - Main Gate (Heroic)", "position_x": 3395.09,
            "position_y": -3380.25, "position_z": 142.702, "orientation": 0.1, "VerifiedBuild": 0,
        })
        self.assertEqual([c["lastEncounterDungeon"] for c in credits], [301, 304, 305])
        self.assertTrue(any("draws from 301 Deadmines, 304 Stratholme - Main Gate, 305 Stratholme - Service "
                            "Entrance" in n for n in out.notes), out.notes)

    def test_errors(self):
        cases = {
            "not a stock normal dungeon row": (DECLARATIONS.replace("normal=6", "normal=43"), {}),
            "not seasonal": (DECLARATIONS.replace("normal=6", "normal=288"), {}),
            "has no declared heroic": (DECLARATIONS, {"dungeons": []}),
            "is a stock row": (DECLARATIONS, {"stock_dungeons": {**STOCK_DUNGEONS, 301: STOCK_DUNGEONS[6]}}),
            "could never complete": (DECLARATIONS, {"credits": [_credit(1006, 0)]}),
            "all end the run": (DECLARATIONS, {"credits": [_credit(1005, 6), _credit(1006, 6)]}),
            "is not a stock random row": (DECLARATIONS.replace("like=260", "like=6"), {}),
            "has no lfg_random()": (DECLARATIONS.replace("lfg_heroic(301, normal=6, group=12)",
                                                         "lfg_heroic(301, normal=6, group=3)"), {}),
            "already has random": (DECLARATIONS + "lfg_random(302, 'Again', group=12, like=260, expansion=0, "
                                                  "min_level=60, max_level=62)\n", {}),
            "already has heroic entry": (DECLARATIONS + "lfg_heroic(302, normal=6, group=12)\n", {}),
            "neither stock nor declared": (DECLARATIONS.replace("group=12, like", "group=13, like"), {}),
            "is a stock LFGDungeonGroup id": (DECLARATIONS, {"stock_groups": {**STOCK_GROUPS, 12: STOCK_GROUPS[1]}}),
            "no stock LFGDungeonGroup row 2": (DECLARATIONS + "lfg_group(2, order_index=7)\n", {}),
            "no stock LFGDungeons.dbc": (DECLARATIONS, {"stock_dungeons": None}),
            "no stock LFGDungeonGroup.dbc": (DECLARATIONS, {"stock_groups": None}),
        }
        for expected, (text, kw) in cases.items():
            with self.subTest(expected=expected):
                _dsl, out = _expand(text, **kw)
                self.assertTrue(any(expected in e for e in out.errors), out.errors)

    def test_an_unlisted_heroic_entry_is_a_note(self):
        _dsl, out = _expand(dungeons=[_heroic_dungeon(36, "Deadmines"), _heroic_dungeon(329, "Stratholme"),
                                      _heroic_dungeon(33, "Shadowfang Keep")])
        self.assertEqual(out.errors, [])
        self.assertFalse(any("map 33" in n for n in out.notes), out.notes)  # only the seasonal 288 there
        self.assertTrue(any("Stratholme (map 329) has a heroic but no lfg_heroic() for finder entries [40, 274]" in n
                            for n in out.notes), out.notes)

    def test_client_rows_carry_only_the_file_columns(self):
        dsl, _out = _expand()
        rows = lfg_dungeons.client_dungeon_rows(dsl["lfg_dungeons"])
        self.assertEqual(sorted(rows), [300, 301])
        self.assertEqual(tuple(rows[301]), dbcfmt.LFGDUNGEONS.columns)
        groups = lfg_dungeons.client_group_rows(dsl["lfg_groups"])
        self.assertEqual(tuple(groups[12]), dbcfmt.LFGDUNGEONGROUP.columns)


OVERRIDE = (
    "lfg_override(44, type_id=1, group=1, flags=3, min_level=55, max_level=65, "
    "position=(98.25, -300.75, 63.1, 4.94))\n"
)
HEADER_OVERRIDE = "from lib.dsl.lfg import lfg_group, lfg_heroic, lfg_override, lfg_random\n"


def _ubrs_stock() -> dict:
    """The stock rows around Blackrock Spire: 32 (LBRS, a dungeon entry) and 44 (UBRS, a raid-type one)."""
    return {
        **STOCK_DUNGEONS,
        32: _dungeon_row(32, "Lower Blackrock Spire", 229, texture="BLACKROCKSPIRE", min_level=55, max_level=65),
        44: _dungeon_row(44, "Upper Blackrock Spire", 229, type_id=2, group=6, texture="BlackrockSpire", min_level=56,
                         max_level=83, flags=0),
    }


class OverrideTest(unittest.TestCase):
    """lfg_override(): an edit of a stock LFGDungeons row (Upper Blackrock Spire, raid-type, made a dungeon entry)."""

    TEXT = DECLARATIONS.replace(HEADER, HEADER_OVERRIDE) + OVERRIDE + "lfg_heroic(306, normal=44, group=12)\n"

    def _run(self, text=TEXT, **kw):
        kw.setdefault("stock_dungeons", _ubrs_stock())
        return _expand(text, dungeons=[_heroic_dungeon(36, "Deadmines"), _heroic_dungeon(229, "Blackrock Spire")],
                       credits=[_credit(1006, 6), _credit(1054, 44, 10363)], **kw)

    def test_the_declaration(self):
        dsl = _load(self.TEXT)
        decl = next(d for d in dsl["lfg_dungeon_declarations"] if d["kind"] == "override")
        self.assertEqual(decl["id"], 44)
        self.assertEqual(decl["edits"], {"type_id": 1, "group": 1, "flags": 3, "min_level": 55, "max_level": 65})
        self.assertEqual(decl["position"], (98.25, -300.75, 63.1, 4.94))

    def test_bad_arguments_raise(self):
        for call in (
            "lfg_override(44)",  # nothing to edit
            "lfg_override(0, type_id=1)",
            "lfg_override(301, type_id=1)",  # a custom id (ids.yaml block)
            "lfg_override(44, type_id=3)",
            "lfg_override(44, min_level=70, max_level=60)",
            "lfg_override(44, min_level=-1)",
            "lfg_override(44, max_level=300)",
            "lfg_override(44, flags=True)",
            "lfg_override(44, position=(1.0, 2.0, 3.0))",
            "lfg_override(44, position=(1.0, 2.0, 3.0, 'x'))",
            "lfg_override('44', type_id=1)",
        ):
            with self.subTest(call=call), self.assertRaises(ValueError):
                _load(HEADER_OVERRIDE + call + "\n")

    def test_the_stock_row_is_replaced_and_the_rest_kept(self):
        dsl, out = self._run()
        self.assertEqual(out.errors, [])
        rows = {r["ID"]: r for r in dsl["lfg_dungeons"]}
        self.assertEqual(sorted(rows), [44, 300, 301, 306])
        edited, stock = rows[44], _ubrs_stock()[44]
        self.assertEqual((edited["TypeID"], edited["Group_Id"], edited["Flags"], edited["MinLevel"],
                          edited["MaxLevel"]), (1, 1, 3, 55, 65))
        for column in ("Name_Lang_enUS", "Name_Lang_deDE", "MapID", "Difficulty", "TextureFilename", "Target_Level",
                       "Target_Level_Min", "Target_Level_Max", "ExpansionLevel", "Faction"):
            self.assertEqual(edited[column], stock[column], column)
        self.assertEqual(_ubrs_stock()[44]["TypeID"], 2)  # the stock input is not touched

    def test_faction_edits_the_stock_rows_faction_and_the_heroic_copy_follows(self):
        """lfg_override(faction=): the Stormwind Stockade's Alliance-only row 12 opened to both factions (-1)."""
        text = DECLARATIONS.replace(HEADER, HEADER_OVERRIDE) + "lfg_override(6, faction=-1)\n"
        alliance = {**STOCK_DUNGEONS, 6: dict(STOCK_DUNGEONS[6], Faction=1)}
        decl = next(d for d in _load(text)["lfg_dungeon_declarations"] if d["kind"] == "override")
        self.assertEqual(decl["edits"], {"faction": -1})
        dsl, out = _expand(text, stock_dungeons=alliance)
        self.assertEqual(out.errors, [])
        rows = {r["ID"]: r for r in dsl["lfg_dungeons"]}
        self.assertEqual((rows[6]["Faction"], rows[301]["Faction"]), (-1, -1))  # the heroic copy takes the edit
        self.assertEqual(alliance[6]["Faction"], 1)  # the stock input is not touched
        for column in ("Name_Lang_enUS", "MapID", "TypeID", "Group_Id", "Flags", "MinLevel", "MaxLevel"):
            self.assertEqual(rows[6][column], alliance[6][column], column)  # the rest of the row stays stock
        client = lfg_dungeons.client_dungeon_rows(dsl["lfg_dungeons"])
        self.assertEqual(client[6]["Faction"], -1)
        for call in ("lfg_override(6, faction=2)", "lfg_override(6, faction=-2)", "lfg_override(6, faction=True)",
                     "lfg_override(6, faction='1')"):
            with self.subTest(call=call), self.assertRaises(ValueError):
                _load(HEADER_OVERRIDE + call + "\n")

    def test_a_heroic_entry_takes_the_edited_row_as_its_normal(self):
        dsl, out = self._run()
        self.assertEqual(out.errors, [])
        heroic = next(r for r in dsl["lfg_dungeons"] if r["ID"] == 306)
        self.assertEqual((heroic["TypeID"], heroic["Difficulty"], heroic["Flags"], heroic["MapID"], heroic["Group_Id"]),
                         (5, 1, 3, 229, 12))
        self.assertEqual((heroic["MinLevel"], heroic["MaxLevel"]), (60, 62))
        self.assertTrue(any("lfg_heroic(306, normal=44) completes on heroic encounter 1054" in n for n in out.notes))
        # without the edit the raid-type row is not a stock normal dungeon row
        _dsl, bad = self._run(DECLARATIONS + "lfg_heroic(306, normal=44, group=12)\n")
        self.assertTrue(any("not a stock normal dungeon row" in e for e in bad.errors), bad.errors)

    def test_the_entrance_position_goes_to_the_row_and_its_heroic_copy(self):
        dsl, out = self._run()
        self.assertEqual(out.errors, [])
        positions = {t["dungeonId"]: t for t in dsl["lfg_dungeon_templates"]}
        self.assertEqual(sorted(positions), [44, 306])
        first = positions[44]
        self.assertEqual({c: first[c] for c in spell_tables.LFG_DUNGEON_TEMPLATE_COLUMNS}, {
            "dungeonId": 44, "name": "Upper Blackrock Spire", "position_x": 98.25, "position_y": -300.75,
            "position_z": 63.1, "orientation": 4.94, "VerifiedBuild": 0,
        })
        copy = positions[306]
        self.assertEqual((copy["position_x"], copy["position_y"], copy["position_z"], copy["orientation"]),
                         (98.25, -300.75, 63.1, 4.94))
        self.assertEqual(copy["name"], "Upper Blackrock Spire (Heroic)")

    def test_an_edit_without_a_position_keeps_the_live_one(self):
        text = self.TEXT.replace(", position=(98.25, -300.75, 63.1, 4.94)", "")
        live = {44: {"dungeonId": 44, "name": "UBRS", "position_x": 1.0, "position_y": 2.0, "position_z": 3.0,
                     "orientation": 0.5, "VerifiedBuild": 0}}
        dsl, out = self._run(text, positions=live)
        self.assertEqual(out.errors, [])
        self.assertEqual([t["dungeonId"] for t in dsl["lfg_dungeon_templates"]], [306])  # 44's live row is not ours
        self.assertEqual(dsl["lfg_dungeon_templates"][0]["position_x"], 1.0)

    def test_errors(self):
        cases = {
            "no stock LFGDungeons row 999": (self.TEXT + "lfg_override(999, flags=3)\n", {}),
            "is edited twice": (self.TEXT + "lfg_override(44, flags=0)\n", {}),
            "MinLevel 90 is above MaxLevel 83": (
                self.TEXT.replace("min_level=55, max_level=65, ", "min_level=90, "), {}),
        }
        for expected, (text, kw) in cases.items():
            with self.subTest(expected=expected):
                _dsl, out = self._run(text, **kw)
                self.assertTrue(any(expected in e for e in out.errors), out.errors)

    def test_a_second_expand_replaces_the_edit(self):
        dsl, _out = self._run()
        lfg_dungeons.expand(dsl, lambda: _inputs(stock_dungeons=_ubrs_stock()))
        self.assertEqual(sorted(r["ID"] for r in dsl["lfg_dungeons"]), [44, 300, 301, 306])
        dsl["lfg_dungeon_declarations"] = []
        dsl["lfg_group_declarations"] = []
        lfg_dungeons.expand(dsl, lambda: self.fail("nothing declared: no inputs"))
        self.assertEqual((dsl["lfg_dungeons"], dsl["lfg_dungeon_templates"]), ([], []))

    def test_the_client_row_replaces_the_stock_row_in_the_merge(self):
        dsl, _out = self._run()
        rows = lfg_dungeons.client_dungeon_rows(dsl["lfg_dungeons"])
        self.assertEqual(tuple(rows[44]), dbcfmt.LFGDUNGEONS.columns)
        merged = {r["ID"]: r for r in _ubrs_stock().values()}
        merged.update(rows)
        self.assertEqual(len(merged), len(_ubrs_stock()) + 3)  # 300, 301 and 306 are new, 44 is replaced
        self.assertEqual((merged[44]["TypeID"], merged[44]["Group_Id"]), (1, 1))

    def test_the_sql_blocks_hold_row_44_and_its_start_point(self):
        dsl, _out = self._run()
        blocks = {t: render(t, index_for(t, []), dsl[spec_for(t).registry_key])
                  for t in ("lfgdungeons_dbc", "lfg_dungeon_template")}
        self.assertIn("(44)", blocks["lfgdungeons_dbc"].replace("\n", " "))
        self.assertIn("(44, 'Upper Blackrock Spire', 98.25, -300.75, 63.1, 4.94, 0)", blocks["lfg_dungeon_template"])
        done = codestyle_sql("\n\n".join(blocks.values()))
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        for table, rendered in blocks.items():  # a second build over the read-back state emits nothing
            spec = spec_for(table)
            live = read_back(rendered, table, spec.columns)
            self.assertEqual(render(table, index_for(table, live), dsl[spec.registry_key]), "", table)


# Blackrock Depths (map 230): stock finder entries 30 (Prison) and 276 (Upper City), a subset of its encounters, and the
# live kill credits (227 Gerstahn ends 30, 245 the Emperor ends 276; the base dump says the same).
HEADER_SECTIONS = "from lib.dsl.lfg import lfg_dungeon, lfg_group, lfg_heroic, lfg_override, lfg_random\n"
SECTIONS = (
    "lfg_override(30, last_encounter=230)\n"
    "lfg_dungeon(308, 'Blackrock Depths - Shadowforge City', map_id=230, like=30, min_level=48, max_level=58, "
    "target_level=53, last_encounter=235, position=(595.0, -92.0, -45.0, 1.5))\n"
    "lfg_dungeon(309, 'Blackrock Depths - Manufactory', map_id=230, like=30, min_level=50, max_level=60, "
    "target_level=55, last_encounter=237, position=(607.2, -47.8, -59.8, 0.2))\n"
    "lfg_override(276, position=(843.8, -167.8, -49.7, 3.1))\n"
)
SECTION_HEROICS = (
    "lfg_heroic(310, normal=30, group=12)\nlfg_heroic(311, normal=308, group=12)\n"
    "lfg_heroic(312, normal=309, group=12)\nlfg_heroic(313, normal=276, group=12)\n"
)
BRD_TEXT = DECLARATIONS.replace(HEADER, HEADER_SECTIONS) + SECTIONS + SECTION_HEROICS
BRD_ENCOUNTERS = {
    227: "High Interrogator Gerstahn", 230: "Ring of Law", 234: "Fineous Darkvire", 235: "Bael'Gar",
    237: "Golem Lord Argelmach", 245: "Emperor Dagran Thaurissan",
}
BRD_CREDITS = {227: (9018, 30), 230: (10096, 0), 234: (9056, 0), 235: (9016, 0), 237: (8983, 0), 245: (9019, 276)}
# The heroic copies dungeon_heroic derives (heroic id = normal id + 828: 227 -> 1055 ... 245 -> 1073).
HEROIC_OFFSET = 828


def _brd_stock() -> dict:
    return {
        **STOCK_DUNGEONS,
        30: _dungeon_row(30, "Blackrock Depths - Prison", 230, texture="BLACKROCKDEPTHS", min_level=47, max_level=57),
        276: _dungeon_row(276, "Blackrock Depths - Upper City", 230, texture="BLACKROCKDEPTHS", min_level=51,
                          max_level=61),
    }


def _brd_encounters() -> dict:
    rows = {e: {"ID": e, "MapID": 230, "Difficulty": 0, "Name_Lang_enUS": n} for e, n in BRD_ENCOUNTERS.items()}
    rows[167] = {"ID": 167, "MapID": 36, "Difficulty": 0, "Name_Lang_enUS": "VanCleef"}
    return rows


def _brd_credits(links: dict | None = None) -> dict:
    links = {**{e: lfg for e, (_c, lfg) in BRD_CREDITS.items()}, **(links or {})}
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": links[e],
                "comment": BRD_ENCOUNTERS[e]} for e, (c, _lfg) in BRD_CREDITS.items()}


def _brd_heroic_credits() -> list[dict]:
    """What lib/dungeon_heroic.py derives for map 230: one heroic row per normal credit, carrying the normal row's
    live link (`_normal_lfg`) and the normal encounter (`_normal_entry`)."""
    rows = []
    for entry, (credit, lfg) in BRD_CREDITS.items():
        row = _credit(entry + HEROIC_OFFSET, lfg, credit)
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = entry
        rows.append(row)
    return rows


# Scarlet Monastery (map 189, the Scarlet Monastery build WP-H): the four stock finder entries (18 Graveyard, 165
# Library, 163 Armory, 164 Cathedral) already end on Thalnos 445, Doan 447, Herod 448 and Whitemane 450; the heroic
# copies are 1084, 1088, 1091 and 1094 (FD-SM's pairing of 14 encounters in OrderIndex order).
SM_HEROIC_FIRST = 1081
SM_ENCOUNTERS = {445: "Bloodmage Thalnos", 447: "Arcanist Doan", 448: "Herod", 450: "High Inquisitor Whitemane"}
SM_CREDITS = {445: (4543, 18), 447: (6487, 165), 448: (3975, 163), 450: (3977, 164)}
SM_HEROIC = {1084: (445, 18), 1088: (447, 165), 1091: (448, 163), 1094: (450, 164)}  # heroic id -> (normal, lfg)
SM_STARTS = {
    18: (1688.99, 1053.48, 18.6775, 0.00117), 165: (255.346, -209.09, 18.6773, 6.26656),
    163: (1610.83, -323.433, 18.6738, 6.28022), 164: (855.683, 1321.5, 18.6709, 0.001747),
}


def _sm_positions() -> dict:
    names = {18: "Graveyard", 165: "Library", 163: "Armory", 164: "Cathedral"}
    return {i: {"dungeonId": i, "name": f"Scarlet Monastery - {names[i]}", "position_x": x, "position_y": y,
                "position_z": z, "orientation": o, "VerifiedBuild": 0} for i, (x, y, z, o) in SM_STARTS.items()}


def _sm_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": SM_ENCOUNTERS[e]} for e, (c, lfg) in SM_CREDITS.items()}


def _sm_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in SM_HEROIC.items():
        row = _credit(heroic_id, lfg, SM_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


# Ragefire Chasm (map 389, the Ragefire Chasm build WP-H): the one stock finder entry (4) ends on Taragaman the
# Hungerer (431, `lastEncounterDungeon` 4), whose heroic copy 1098 completes the heroic entry 318. Entry 4 has no
# lfg_dungeon_template row (the Finder falls back to the areatrigger), so the heroic entry copies no start.
RFC_HEROIC_FIRST = 1095
ZF_HEROIC_FIRST = 1099
RFC_ENCOUNTERS = {431: "Taragaman the Hungerer"}
RFC_CREDITS = {431: (11520, 4)}
RFC_HEROIC = {1098: (431, 4)}  # heroic id -> (normal, lfg)
# Zul'Farrak (the Zul'Farrak build): the stock final boss Ukorz (600) ends entry 24; its heroic copy 1104 ends 319
ZF_ENCOUNTERS = {600: "Chief Ukorz Sandscalp"}
ZF_CREDITS = {600: (7267, 24)}
ZF_HEROIC = {1104: (600, 24)}  # heroic id -> (normal, lfg)
# Stormwind Stockade (the Stormwind Stockade build): the stock final boss Bazil Thredd (539) ends entry 12; its heroic
# copy 1139 ends 328. Entry 12 is Alliance-only on the client (Faction 1), opened to both factions by lfg_override().
SS_ENCOUNTERS = {539: "Bazil Thredd"}
SS_CREDITS = {539: (1716, 12)}
SS_HEROIC = {1139: (539, 12)}  # heroic id -> (normal, lfg)
# Gnomeregan (the Gnomeregan build): stock entry 14 ended at Thermaplugg (382); the build moves its end to
# Electrocutioner (380) and ends the new entry 320 at Thermaplugg. The heroic copies 1110 and 1113 complete 321 and 322.
GN_HEROIC_FIRST = 1108
GN_ENCOUNTERS = {380: "Electrocutioner 6000", 382: "Mekgineer Thermaplugg"}
GN_CREDITS = {380: (6235, 0), 382: (7800, 14)}  # normal id -> (credit creature, stock lastEncounterDungeon)
GN_HEROIC = {1110: (380, 0), 1113: (382, 14)}  # heroic id -> (normal, stock lfg of the normal row)
GN_START_14 = {"dungeonId": 14, "name": "Gnomeregan", "position_x": -332.22, "position_y": -2.28,
               "position_z": -150.86, "orientation": 2.77, "VerifiedBuild": 0}
# Uldaman (the Uldaman build): stock entry 22 ended at Archaedas (554); the build moves its end to Ironaya (549), ends
# the new entry 323 at Grimlok (553) and the new entry 324 at Archaedas. The heroic copies 1118, 1122 and 1124 complete
# 325, 326 and 327.
UL_ENCOUNTERS = {549: "Ironaya", 553: "Grimlok", 554: "Archaedas"}
UL_CREDITS = {549: (7228, 0), 553: (4854, 0), 554: (2748, 22)}  # normal id -> (credit creature, stock lastEncounter)
UL_HEROIC = {1118: (549, 0), 1122: (553, 0), 1124: (554, 22)}  # heroic id -> (normal, stock lfg of the normal row)
UL_START_22 = {"dungeonId": 22, "name": "Uldaman", "position_x": -226.8, "position_y": 49.09,
               "position_z": -46.03, "orientation": 1.39, "VerifiedBuild": 0}


# Dire Maul (map 429, the Dire Maul build FD-DM): the three stock finder entries 34 East (ends at Alzzin 346), 36 West
# (ends at Prince Tortheldrin 361) and 38 North (ends at King Gordok 368). The build moves West's end to Immol'thar
# (349) and leaves Cho'Rush's row 367 as stock (credit creature 14324, no link): the instance script credits it.
DM_ENCOUNTERS = {
    343: "Zevrim Thornhoof", 344: "Hydrospawn", 345: "Lethtendris", 346: "Alzzin the Wildshaper",
    347: "Illyanna Ravenoak", 348: "Magister Kalendris", 349: "Immol'thar", 350: "Tendris Warpwood",
    361: "Prince Tortheldrin", 362: "Guard Mol'dar", 363: "Stomper Kreeg", 364: "Guard Fengus",
    365: "Guard Slip'kik", 366: "Captain Kromcrush", 367: "Cho'Rush the Observer", 368: "King Gordok",
}
DM_CREDITS = {  # normal id -> (credit creature, stock lastEncounterDungeon)
    343: (11490, 0), 344: (13280, 0), 345: (14327, 0), 346: (11492, 34), 347: (11488, 0), 348: (11487, 0),
    349: (11496, 0), 350: (11489, 0), 361: (11486, 36), 362: (14326, 0), 363: (14322, 0), 364: (14321, 0),
    365: (14323, 0), 366: (14325, 0), 367: (14324, 0), 368: (11501, 38),
}
DM_SECTIONS = "lfg_override(36, last_encounter=349)\n"


def _dm_stock() -> dict:
    return {
        **STOCK_DUNGEONS,
        34: _dungeon_row(34, "Dire Maul - East", 429, texture="DIREMAUL", min_level=53, max_level=63),
        36: _dungeon_row(36, "Dire Maul - West", 429, texture="DIREMAUL", min_level=55, max_level=65),
        38: _dungeon_row(38, "Dire Maul - North", 429, texture="DIREMAUL", min_level=55, max_level=65),
    }


def _dm_encounters() -> dict:
    return {e: {"ID": e, "MapID": 429, "Difficulty": 0, "Name_Lang_enUS": n} for e, n in DM_ENCOUNTERS.items()}


def _dm_normal_credits(links: dict | None = None) -> dict:
    links = {**{e: lfg for e, (_c, lfg) in DM_CREDITS.items()}, **(links or {})}
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": links[e],
                "comment": DM_ENCOUNTERS[e]} for e, (c, _lfg) in DM_CREDITS.items()}


# Dire Maul heroic (the Dire Maul build, WP-H): the sixteen heroic copies 1140-1155 in (OrderIndex, Bit, ID) order,
# heroic id -> (normal id, the stock link its normal row carries). The heroic Alzzin (1143) ends 329, the heroic
# Immol'thar (1147) ends 330 (FD-DM moved West's end from the Prince, whose heroic copy 1148 gives it up), the heroic
# King (1155) ends 331.
DM_HEROIC = {
    1140: (343, 0), 1141: (344, 0), 1142: (345, 0), 1143: (346, 34), 1144: (350, 0), 1145: (347, 0), 1146: (348, 0),
    1147: (349, 0), 1148: (361, 36), 1149: (362, 0), 1150: (363, 0), 1151: (364, 0), 1152: (365, 0), 1153: (366, 0),
    1154: (367, 0), 1155: (368, 38),
}
DM_HEROIC_ENDS = {1143: 329, 1147: 330, 1155: 331}
DM_STARTS = {  # lfg_dungeon_template rows 34, 36 and 38 (live, 2026-12-07)
    34: ("Dire Maul - East", 44.4499, -154.822, -2.71201, 0.0),
    36: ("Dire Maul - West", -62.9658, 159.867, -3.46206, 3.14788),
    38: ("Dire Maul - North", 255.249, -16.0561, -2.58737, 4.7),
}


def _dm_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in DM_HEROIC.items():
        row = _credit(heroic_id, lfg, DM_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


def _dm_positions() -> dict:
    return {i: {"dungeonId": i, "name": n, "position_x": x, "position_y": y, "position_z": z, "orientation": o,
                "VerifiedBuild": 0} for i, (n, x, y, z, o) in DM_STARTS.items()}


# Wailing Caverns (map 43, the Wailing Caverns build FD-WC): the stock entry 1 (levels 15-25, ended by Mutanus 592, no
# start row) is split in two. 1 "The Pit of Fangs" now ends at Lord Cobrahn (586), the new 332 "The Winding Chasm"
# (start (-118.1, -73.1, -68.1, 4.94)) at Verdan (591); Mutanus completes no entry and the rare has no row at all.
WC_ENCOUNTERS = {
    585: "Lady Anacondra", 586: "Lord Cobrahn", 587: "Kresh", 588: "Lord Pythas", 589: "Skum",
    590: "Lord Serpentis", 591: "Verdan the Everliving", 592: "Mutanus the Devourer",
}
WC_CREDITS = {  # normal id -> (credit creature, stock lastEncounterDungeon)
    585: (3671, 0), 586: (3669, 0), 587: (3653, 0), 588: (3670, 0), 589: (3674, 0), 590: (3673, 0), 591: (5775, 0),
    592: (3654, 1),
}
WC_SECTIONS = (
    "lfg_override(1, last_encounter=586)\n"
    "lfg_dungeon(332, \"Wailing Caverns - The Winding Chasm\", map_id=43, like=1, min_level=15, max_level=25,\n"
    "            target_level=19, last_encounter=591, position=(-118.1, -73.1, -68.1, 4.94))\n"
)
WC_PRE_WRITE = {586: 0, 591: 0, 592: 1}  # the deployed links (stock)
WC_POST_WRITE = {586: 1, 591: 332, 592: 0}  # what the write run leaves
# Wailing Caverns heroic (the Wailing Caverns build, WP-H): the eight heroic copies 1156-1163 in (OrderIndex, Bit, ID)
# order, heroic id -> (normal id, the stock link its normal row carries). The heroic Cobrahn (1157) ends 333, the heroic
# Verdan (1162) ends 334; the heroic Mutanus (1163) copies the stock link 1 of 592 and gives it up (entry 1 is ended
# by Cobrahn and 333 by his heroic copy, one link per entry).
WC_HEROIC = {1156: (585, 0), 1157: (586, 0), 1158: (587, 0), 1159: (588, 0), 1160: (589, 0), 1161: (590, 0),
             1162: (591, 0), 1163: (592, 1)}
WC_HEROIC_ENDS = {1157: 333, 1162: 334}


def _wc_stock() -> dict:
    return {**STOCK_DUNGEONS, 1: _dungeon_row(1, "Wailing Caverns", 43, texture="WAILINGCAVERNS")}


def _wc_encounters() -> dict:
    return {e: {"ID": e, "MapID": 43, "Difficulty": 0, "Name_Lang_enUS": n} for e, n in WC_ENCOUNTERS.items()}


def _wc_normal_credits(links: dict | None = None) -> dict:
    links = {**{e: lfg for e, (_c, lfg) in WC_CREDITS.items()}, **(links or {})}
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": links[e],
                "comment": WC_ENCOUNTERS[e]} for e, (c, _lfg) in WC_CREDITS.items()}


def _wc_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in WC_HEROIC.items():
        row = _credit(heroic_id, lfg, WC_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


# Razorfen Kraul (map 47, the Razorfen Kraul build WP-H): the stock entry 16 (levels 22-32, no start row) is ended by
# Charlga (443); its one heroic entry 335 completes on the heroic Charlga (1169). The six heroic copies 1164-1169 are in
# (OrderIndex, Bit, ID) order (Jargba's OrderIndex is -1000, so he is first); nothing else of the map is edited.
RK_ENCOUNTERS = {
    438: "Roogug", 439: "Aggem Thorncurse", 440: "Death Speaker Jargba", 441: "Overlord Ramtusk",
    443: "Charlga Razorflank", 883: "Agathelos the Raging",
}
RK_CREDITS = {  # normal id -> (credit creature, stock lastEncounterDungeon)
    438: (6168, 0), 439: (4424, 0), 440: (4428, 0), 441: (4420, 0), 443: (4421, 16), 883: (4422, 0),
}
RK_HEROIC = {1164: (440, 0), 1165: (438, 0), 1166: (439, 0), 1167: (441, 0), 1168: (883, 0), 1169: (443, 16)}
RK_HEROIC_ENDS = {1169: 335}


def _rk_encounters() -> dict:
    return {e: {"ID": e, "MapID": 47, "Difficulty": 0, "Name_Lang_enUS": n} for e, n in RK_ENCOUNTERS.items()}


def _rk_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": RK_ENCOUNTERS[e]} for e, (c, lfg) in RK_CREDITS.items()}


def _rk_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in RK_HEROIC.items():
        row = _credit(heroic_id, lfg, RK_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


# Blackfathom Deeps (map 48, the Blackfathom Deeps build WP-H): the stock entry 10 (levels 19-29, no start row) is ended
# by Aku'mai (226); its one heroic entry 336 completes on the heroic Aku'mai (1178). Baron's new normal row 1170 (S0)
# sits with the stock 219-222 and 224-226; the eight heroic copies 1171-1178 are in (OrderIndex, Bit, ID) order (Baron
# -1000, Ghamoo-ra 0, ... Kelris 6000, Serra'kis 6500, Aku'mai 7000).
BFD_ENCOUNTERS = {
    219: "Ghamoo-ra", 220: "Lady Sarevess", 221: "Gelihast", 222: "Lorgus Jett", 224: "Old Serra'kis",
    225: "Twilight Lord Kelris", 226: "Aku'mai", 1170: "Baron Aquanis",
}
BFD_CREDITS = {  # normal id -> (credit creature, stock lastEncounterDungeon)
    219: (4887, 0), 220: (4831, 0), 221: (6243, 0), 222: (12902, 0), 224: (4830, 0), 225: (4832, 0),
    226: (4829, 10), 1170: (12876, 0),
}
BFD_HEROIC = {1171: (1170, 0), 1172: (219, 0), 1173: (220, 0), 1174: (221, 0), 1175: (222, 0), 1176: (225, 0),
              1177: (224, 0), 1178: (226, 10)}
BFD_HEROIC_ENDS = {1178: 336}


def _bfd_encounters() -> dict:
    return {e: {"ID": e, "MapID": 48, "Difficulty": 0, "Name_Lang_enUS": n} for e, n in BFD_ENCOUNTERS.items()}


def _bfd_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": BFD_ENCOUNTERS[e]} for e, (c, lfg) in BFD_CREDITS.items()}


def _bfd_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in BFD_HEROIC.items():
        row = _credit(heroic_id, lfg, BFD_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


# Razorfen Downs (map 129, the Razorfen Downs build WP-H): the stock entry 20 (levels 32-42, no start row) is ended by
# Amnennar the Coldbringer (437); its one heroic entry 337 completes on the heroic Amnennar (1184). The Idol's new
# normal row 1179 (S0) sits with the stock 434-437; the five heroic copies 1180-1184 are in (OrderIndex, Bit, ID) order
# (the Idol -1000, Tuten'kash 0, Mordresh 1000, Glutton 2000, Amnennar 3000).
RFD_ENCOUNTERS = {
    434: "Tuten'kash", 435: "Mordresh Fire Eye", 436: "Glutton", 437: "Amnennar the Coldbringer", 1179: "The Idol",
}
RFD_CREDITS = {  # normal id -> (credit creature, stock lastEncounterDungeon)
    434: (7355, 0), 435: (7357, 0), 436: (8567, 0), 437: (7358, 20), 1179: (7356, 0),
}
RFD_HEROIC = {1180: (1179, 0), 1181: (434, 0), 1182: (435, 0), 1183: (436, 0), 1184: (437, 20)}
RFD_HEROIC_ENDS = {1184: 337}


def _rfd_encounters() -> dict:
    return {e: {"ID": e, "MapID": 129, "Difficulty": 0, "Name_Lang_enUS": n} for e, n in RFD_ENCOUNTERS.items()}


def _rfd_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": RFD_ENCOUNTERS[e]} for e, (c, lfg) in RFD_CREDITS.items()}


def _rfd_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in RFD_HEROIC.items():
        row = _credit(heroic_id, lfg, RFD_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


# Maraudon (map 349, the Maraudon build WP-H): three stock entries, 26 Orange Crystals (ended by Razorlash, 423), 272
# Purple Crystals (stock end Lord Vyletongue 424, moved to Celebras the Cursed 425 by `lfg_override(272,
# last_encounter=425)`) and 273 Pristine Waters (Theradras, 429), each with a stock start row. The heroic entries 338,
# 339 and 340 complete on the heroic Razorlash (1186), Celebras (1188) and Theradras (1192). The eight heroic copies
# 1185-1192 are in (OrderIndex, Bit, ID) order after the Rotgrip re-point (`repoint_encounter(428, order_index=3500)`:
# Noxxion 0, Razorlash 1000, Vyletongue 2000, Celebras 3000, Rotgrip 3500, Landslide 4000, Gizlock 5000, Theradras
# 7000).
MARA_ENCOUNTERS = {
    422: "Noxxion", 423: "Razorlash", 424: "Lord Vyletongue", 425: "Celebras the Cursed", 426: "Landslide",
    427: "Tinkerer Gizlock", 428: "Rotgrip", 429: "Princess Theradras",
}
MARA_CREDITS = {  # normal id -> (credit creature, stock lastEncounterDungeon)
    422: (13282, 0), 423: (12258, 26), 424: (12236, 272), 425: (12225, 0), 426: (12203, 0), 427: (13601, 0),
    428: (13596, 0), 429: (12201, 273),
}
MARA_HEROIC = {1185: (422, 0), 1186: (423, 26), 1187: (424, 272), 1188: (425, 0), 1189: (428, 0), 1190: (426, 0),
               1191: (427, 0), 1192: (429, 273)}
MARA_HEROIC_ENDS = {1186: 338, 1188: 339, 1192: 340}
MARA_STARTS = {26: (1019.69, -458.31, -43.43, 0.31), 272: (752.91, -616.53, -33.11, 1.37),
               273: (495.702, 17.3372, -96.3128, 3.11854)}


def _mara_positions() -> dict:
    names = {26: "Orange Crystals", 272: "Purple Crystals", 273: "Pristine Waters"}
    return {i: {"dungeonId": i, "name": f"Maraudon - {names[i]}", "position_x": x, "position_y": y,
                "position_z": z, "orientation": o, "VerifiedBuild": 0} for i, (x, y, z, o) in MARA_STARTS.items()}


def _mara_encounters() -> dict:
    return {e: {"ID": e, "MapID": 349, "Difficulty": 0, "Name_Lang_enUS": n} for e, n in MARA_ENCOUNTERS.items()}


def _mara_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": MARA_ENCOUNTERS[e]} for e, (c, lfg) in MARA_CREDITS.items()}


def _mara_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in MARA_HEROIC.items():
        row = _credit(heroic_id, lfg, MARA_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


# Sunken Temple (map 109, the Sunken Temple build WP-H): the stock entry 28 (levels 45-55, ended by the Shade of
# Eranikus, 493) and the new ring entry 341 (`lfg_dungeon(341, like=28, last_encounter=487)`, ended by Weaver); both
# start at the zone-in (S0's `lfg_override(28, position=...)` and 341's own position). The heroic entries 342 and 343
# complete on the heroic Shade (1199) and the heroic Weaver (1196). The eight heroic copies 1193-1200 are in
# (OrderIndex, Bit, ID) order after the four re-points (Dreamscythe 1000, Morphaz 1250, Hazzas 1500, Weaver 2000,
# Jammal'an 3000, the Avatar 7000, the Shade 8000, Atal'alarion 9000); the re-points are not in this test's
# declarations, the heroic copies are fixtures.
ST_ENCOUNTERS = {
    485: "Atal'alarion", 486: "Dreamscythe", 487: "Weaver", 488: "Jammal'an the Prophet", 490: "Morphaz", 491: "Hazzas",
    492: "Avatar of Hakkar", 493: "Shade of Eranikus",
}
ST_CREDITS = {  # normal id -> (credit creature, stock lastEncounterDungeon)
    485: (8580, 0), 486: (5721, 0), 487: (5720, 0), 488: (5710, 0), 490: (5719, 0), 491: (5722, 0), 492: (8443, 0),
    493: (5709, 28),
}
ST_HEROIC = {1193: (486, 0), 1194: (490, 0), 1195: (491, 0), 1196: (487, 0), 1197: (488, 0), 1198: (492, 0),
             1199: (493, 28), 1200: (485, 0)}
ST_HEROIC_ENDS = {1196: 343, 1199: 342}
SUNK_START = (-319.24, 99.9, -131.85, 3.19)


def _st_encounters() -> dict:
    return {e: {"ID": e, "MapID": 109, "Difficulty": 0, "Name_Lang_enUS": n} for e, n in ST_ENCOUNTERS.items()}


def _st_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": ST_ENCOUNTERS[e]} for e, (c, lfg) in ST_CREDITS.items()}


def _st_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in ST_HEROIC.items():
        row = _credit(heroic_id, lfg, ST_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


def _gn_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": GN_ENCOUNTERS[e]} for e, (c, lfg) in GN_CREDITS.items()}


def _gn_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in GN_HEROIC.items():
        row = _credit(heroic_id, lfg, GN_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


def _ul_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": UL_ENCOUNTERS[e]} for e, (c, lfg) in UL_CREDITS.items()}


def _ul_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in UL_HEROIC.items():
        row = _credit(heroic_id, lfg, UL_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


def _rfc_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": RFC_ENCOUNTERS[e]} for e, (c, lfg) in RFC_CREDITS.items()}


def _zf_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": ZF_ENCOUNTERS[e]} for e, (c, lfg) in ZF_CREDITS.items()}


def _ss_normal_credits() -> dict:
    return {e: {"entry": e, "creditType": 0, "creditEntry": c, "lastEncounterDungeon": lfg,
                "comment": SS_ENCOUNTERS[e]} for e, (c, lfg) in SS_CREDITS.items()}


def _ss_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in SS_HEROIC.items():
        row = _credit(heroic_id, lfg, SS_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


def _zf_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in ZF_HEROIC.items():
        row = _credit(heroic_id, lfg, ZF_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


def _rfc_heroic_credits() -> list[dict]:
    rows = []
    for heroic_id, (normal, lfg) in RFC_HEROIC.items():
        row = _credit(heroic_id, lfg, RFC_CREDITS[normal][0])
        row[lfg_dungeons.NORMAL_ENTRY_KEY] = normal
        rows.append(row)
    return rows


def _brd_run(text: str = BRD_TEXT, live_links: dict | None = None, **kw):
    kw.setdefault("stock_dungeons", _brd_stock())
    kw.setdefault("encounters", _brd_encounters())
    kw.setdefault("credits", _brd_credits(live_links))
    kw.setdefault("base_credits", _brd_credits())
    kw.setdefault("positions", {**POSITIONS, 30: {"dungeonId": 30, "name": "Blackrock Depths - Prison",
                                                  "position_x": 458.32, "position_y": 26.52, "position_z": -70.67,
                                                  "orientation": 4.95, "VerifiedBuild": 0}})
    dsl = _load(text)
    dsl["dungeons"] = [_heroic_dungeon(36, "Deadmines"), _heroic_dungeon(230, "Blackrock Depths")]
    dsl["instance_encounters"] = [_credit(1006, 6), *_brd_heroic_credits()]
    out = lfg_dungeons.expand(dsl, lambda: _inputs(**kw))
    return dsl, out


def _links(dsl: dict) -> dict[int, int]:
    return {r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK)}


def _heroic_links(dsl: dict) -> dict[int, int]:
    """Blackrock Depths' heroic copies (entries 1055-1073); Scarlet Monastery's (1081-1094) are `_sm_heroic_links`."""
    return {r["entry"] - HEROIC_OFFSET: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
            if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] < SM_HEROIC_FIRST}


def _sm_heroic_links(dsl: dict) -> dict[int, int]:
    return {r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
            if lfg_dungeons.NORMAL_ENTRY_KEY in r and SM_HEROIC_FIRST <= r["entry"] < RFC_HEROIC_FIRST}


def _rfc_heroic_links(dsl: dict) -> dict[int, int]:
    return {r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
            if lfg_dungeons.NORMAL_ENTRY_KEY in r and RFC_HEROIC_FIRST <= r["entry"] < ZF_HEROIC_FIRST}


class SectionTest(unittest.TestCase):
    """lfg_dungeon() (a new normal finder entry of a map), last_encounter= on it and on lfg_override(), and
    lfg_heroic() over a declared row: the Blackrock Depths sections (handoff §3.8, §7 #3)."""

    def test_the_declarations(self):
        dsl = _load(BRD_TEXT)
        decls = {(d["id"], d["kind"]): d for d in dsl["lfg_dungeon_declarations"]}
        section = decls[(308, "dungeon")]
        self.assertEqual(
            {k: section[k] for k in ("map_id", "like", "group", "flags", "min_level", "max_level", "target_level",
                                     "target_level_min", "target_level_max", "position", "last_encounter")},
            {"map_id": 230, "like": 30, "group": 1, "flags": 3, "min_level": 48, "max_level": 58, "target_level": 53,
             "target_level_min": 51, "target_level_max": 54, "position": (595.0, -92.0, -45.0, 1.5),
             "last_encounter": 235},
        )
        self.assertEqual(decls[(30, "override")]["edits"], {})
        self.assertEqual(decls[(30, "override")]["last_encounter"], 230)
        self.assertIsNone(decls[(276, "override")]["last_encounter"])
        self.assertEqual(decls[(311, "heroic")]["normal"], 308)

    def test_bad_arguments_raise(self):
        good = ("lfg_dungeon(308, 'S', map_id=230, like=30, min_level=48, max_level=58, target_level=53, "
                "last_encounter=235)")
        for call in (
            good.replace("308", "250"),  # outside the lfgdungeons block
            good.replace("'S'", "''"),
            good.replace("map_id=230", "map_id=0"),
            good.replace("like=30", "like=True"),
            good.replace("max_level=58", "max_level=47"),
            good.replace("target_level=53", "target_level=59"),
            good.replace("last_encounter=235", "last_encounter=0"),
            good.replace("last_encounter=235", "last_encounter='235'"),
            good[:-1] + ", position=(1.0, 2.0))",
            good[:-1] + ", target_level_min=54)",
            good[:-1] + ", target_level_max=52)",
            good[:-1] + ", flags=-1)",
            good[:-1] + ", group=0)",
            good.replace(", last_encounter=235", ""),  # required
            "lfg_override(30, last_encounter=-1)",
        ):
            with self.subTest(call=call), self.assertRaises((ValueError, TypeError)):
                _load(HEADER_SECTIONS + call + "\n")
        _load(HEADER_SECTIONS + good + "\n")
        _load(HEADER_SECTIONS + "lfg_override(30, last_encounter=230)\n")  # a final-boss move alone is an edit

    def test_the_target_levels_default_to_the_stock_shape_inside_the_window(self):
        dsl = _load(HEADER_SECTIONS + "lfg_dungeon(308, 'S', map_id=230, like=30, min_level=48, max_level=58, "
                                      "target_level=48, last_encounter=235)\n")
        decl = dsl["lfg_dungeon_declarations"][0]
        self.assertEqual((decl["target_level_min"], decl["target_level_max"]), (48, 49))

    def test_the_new_rows(self):
        dsl, out = _brd_run()
        self.assertEqual(out.errors, [])
        self.assertEqual(out.warnings, [])
        rows = {r["ID"]: r for r in dsl["lfg_dungeons"]}
        # 30 and 276 only move their final boss / start: the LFGDungeons rows stay stock and are not written
        self.assertEqual(sorted(rows), [300, 301, 308, 309, 310, 311, 312, 313])
        stock = _brd_stock()[30]
        section = rows[308]
        self.assertEqual(
            {k: section[k] for k in ("Name_Lang_enUS", "Name_Lang_deDE", "Name_Lang_Mask", "MapID", "TypeID",
                                     "Difficulty", "Flags", "Group_Id", "MinLevel", "MaxLevel", "Target_Level",
                                     "Target_Level_Min", "Target_Level_Max")},
            {"Name_Lang_enUS": "Blackrock Depths - Shadowforge City", "Name_Lang_deDE": "", "Name_Lang_Mask": MASK,
             "MapID": 230, "TypeID": 1, "Difficulty": 0, "Flags": 3, "Group_Id": 1, "MinLevel": 48, "MaxLevel": 58,
             "Target_Level": 53, "Target_Level_Min": 51, "Target_Level_Max": 54},
        )
        for column in ("TextureFilename", "Faction", "ExpansionLevel", "Description_Lang_Mask", "Order_Index"):
            self.assertEqual(section[column], stock[column], column)
        self.assertEqual((rows[309]["MinLevel"], rows[309]["MaxLevel"], rows[309]["Target_Level"]), (50, 60, 55))
        # the heroic copies of a declared row and of the stock rows
        for heroic, normal in ((310, 30), (311, 308), (312, 309), (313, 276)):
            row = rows[heroic]
            self.assertEqual((row["TypeID"], row["Difficulty"], row["MapID"], row["Group_Id"], row["MinLevel"]),
                             (5, 1, 230, 12, 60))
        self.assertEqual(rows[311]["Name_Lang_enUS"], "Blackrock Depths - Shadowforge City")
        self.assertEqual(rows[313]["Name_Lang_enUS"], "Blackrock Depths - Upper City")
        self.assertEqual(rows[310]["Name_Lang_deDE"], "Blackrock Depths - Prison (de)")

    def test_the_start_points(self):
        dsl, out = _brd_run()
        self.assertEqual(out.errors, [])
        positions = {t["dungeonId"]: (t["name"], t["position_x"], t["position_y"], t["position_z"], t["orientation"])
                     for t in dsl["lfg_dungeon_templates"]}
        self.assertEqual(positions, {
            308: ("Blackrock Depths - Shadowforge City", 595.0, -92.0, -45.0, 1.5),
            309: ("Blackrock Depths - Manufactory", 607.2, -47.8, -59.8, 0.2),
            276: ("Blackrock Depths - Upper City", 843.8, -167.8, -49.7, 3.1),
            # the heroic entries copy their normal entry's start (30's is the live stock row, not written)
            310: ("Blackrock Depths - Prison (Heroic)", 458.32, 26.52, -70.67, 4.95),
            311: ("Blackrock Depths - Shadowforge City (Heroic)", 595.0, -92.0, -45.0, 1.5),
            312: ("Blackrock Depths - Manufactory (Heroic)", 607.2, -47.8, -59.8, 0.2),
            313: ("Blackrock Depths - Upper City (Heroic)", 843.8, -167.8, -49.7, 3.1),
        })

    def test_the_final_bosses_move_and_the_heroic_copies_follow(self):
        dsl, out = _brd_run()
        self.assertEqual(out.errors, [])
        # normal rows: Gerstahn gives up 30, the Ring takes it, Bael'Gar and Argelmach end the new sections
        self.assertEqual(_links(dsl), {227: 0, 230: 30, 235: 308, 237: 309})
        link_227 = next(r for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK) and r["entry"] == 227)
        self.assertEqual((link_227["creditType"], link_227["creditEntry"], link_227["comment"]),
                         (0, 9018, "High Interrogator Gerstahn"))
        # heroic copies: each heroic entry completes on the heroic copy of its normal entry's (edited) final boss
        self.assertEqual(_heroic_links(dsl), {227: 0, 230: 310, 234: 0, 235: 311, 237: 312, 245: 313})
        for heroic, encounter in ((310, 230), (311, 235), (312, 237), (313, 245)):
            self.assertTrue(any(f"lfg_heroic({heroic}, normal=" in n and
                                f"completes on heroic encounter {encounter + HEROIC_OFFSET}" in n for n in out.notes),
                            out.notes)
        self.assertTrue(any("encounter 227 no longer ends finder entry 30" in n for n in out.notes), out.notes)

    def test_a_run_over_the_deployed_links_writes_the_same_rows_and_emits_nothing(self):
        dsl, out = _brd_run()
        first = [dict(r) for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK)]
        deployed = {227: 0, 230: 30, 235: 308, 237: 309}
        dsl2, out2 = _brd_run(live_links=deployed)
        self.assertEqual(out2.errors, [])
        self.assertEqual(_links(dsl2), deployed)  # 227 stays declared: the base dump still says 30
        self.assertEqual(_heroic_links(dsl2), _heroic_links(dsl))
        live = [{c: r[c] for c in spell_tables.INSTANCE_ENCOUNTERS_COLUMNS} for r in _brd_credits(deployed).values()]
        self.assertEqual(render("instance_encounters", index_for("instance_encounters", live), first), "")

    def test_the_sql_blocks(self):
        dsl, _out = _brd_run()
        live = [{c: r[c] for c in spell_tables.INSTANCE_ENCOUNTERS_COLUMNS} for r in _brd_credits().values()]
        normal = [r for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK)]
        blocks = {
            "instance_encounters": render("instance_encounters", index_for("instance_encounters", live), normal),
            "lfgdungeons_dbc": render("lfgdungeons_dbc", index_for("lfgdungeons_dbc", []), dsl["lfg_dungeons"]),
            "lfg_dungeon_template": render("lfg_dungeon_template", index_for("lfg_dungeon_template", []),
                                           dsl["lfg_dungeon_templates"]),
        }
        self.assertIn("(227, 0, 9018, 0, 'High Interrogator Gerstahn')", blocks["instance_encounters"])
        self.assertIn("(230, 0, 10096, 30, 'Ring of Law')", blocks["instance_encounters"])
        self.assertIn("(235, 0, 9016, 308, 'Bael''Gar')", blocks["instance_encounters"])
        self.assertNotIn("(245,", blocks["instance_encounters"])  # unchanged: nothing written
        self.assertNotIn("_lfg", "".join(blocks.values()))
        self.assertIn("'Blackrock Depths - Shadowforge City'", blocks["lfgdungeons_dbc"])
        self.assertIn("(276, 'Blackrock Depths - Upper City', 843.8, -167.8, -49.7, 3.1, 0)",
                      blocks["lfg_dungeon_template"])
        done = codestyle_sql("\n\n".join(blocks.values()))
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)

    def test_a_second_expand_replaces_and_dropping_the_declarations_clears(self):
        dsl, _out = _brd_run()
        lfg_dungeons.expand(dsl, lambda: _inputs(stock_dungeons=_brd_stock(), encounters=_brd_encounters(),
                                                 credits=_brd_credits(), base_credits=_brd_credits()))
        self.assertEqual(_links(dsl), {227: 0, 230: 30, 235: 308, 237: 309})
        self.assertEqual(len([r for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK)]), 4)
        dsl["lfg_dungeon_declarations"] = []
        dsl["lfg_group_declarations"] = []
        lfg_dungeons.expand(dsl, lambda: self.fail("nothing declared: no inputs"))
        self.assertEqual(_links(dsl), {})
        self.assertEqual(set(_heroic_links(dsl).values()), {0})

    def test_errors(self):
        heroics = SECTION_HEROICS
        cases = {
            "is not a normal encounter of map 230": (BRD_TEXT.replace("last_encounter=235", "last_encounter=167"), {}),
            "has no instance_encounters row": (BRD_TEXT, {"credits": {e: r for e, r in _brd_credits().items()
                                                                      if e != 237}}),
            "already ends finder entry 308": (BRD_TEXT.replace("last_encounter=237", "last_encounter=235"), {}),
            "finder entry 276 loses its final boss": (BRD_TEXT.replace("last_encounter=237", "last_encounter=245"),
                                                      {}),
            "like=276 is not a stock normal dungeon row": (BRD_TEXT, {"stock_dungeons": {
                **_brd_stock(), 276: _dungeon_row(276, "x", 230, type_id=2)}}),
            "group 7 is neither stock nor declared": (BRD_TEXT.replace("target_level=55,", "target_level=55, group=7,"),
                                                      {}),
            "LFGDungeons id 308 is a stock row": (BRD_TEXT, {"stock_dungeons": {**_brd_stock(),
                                                                                308: _brd_stock()[30]}}),
            "no stock DungeonEncounter.dbc": (BRD_TEXT, {"encounters": None}),
            "is not a stock normal dungeon row (LFGDungeons TypeID 1, Difficulty 0, not seasonal) or an lfg_dungeon()":
                (BRD_TEXT.replace(SECTIONS, "lfg_override(30, last_encounter=230)\n"
                                  "lfg_override(276, position=(843.8, -167.8, -49.7, 3.1))\n").replace(heroics, "")
                 + "lfg_heroic(311, normal=308, group=12)\n", {}),
        }
        cases["like=276 is not a stock normal dungeon row"] = (
            BRD_TEXT.replace("like=30, min_level=50", "like=276, min_level=50"),
            cases["like=276 is not a stock normal dungeon row"][1],
        )
        for expected, (text, kw) in cases.items():
            with self.subTest(expected=expected):
                _dsl, out = _brd_run(text, **kw)
                self.assertTrue(any(expected in e for e in out.errors), out.errors)

    def test_a_like_row_of_another_map_warns_and_no_position_is_a_note(self):
        text = BRD_TEXT.replace("like=30, min_level=50", "like=6, min_level=50").replace(
            ", position=(607.2, -47.8, -59.8, 0.2)", "")
        dsl, out = _brd_run(text)
        self.assertEqual(out.errors, [])
        self.assertTrue(any("like=6 is on map 36" in w for w in out.warnings), out.warnings)
        self.assertTrue(any("lfg_dungeon(309) has no position" in n for n in out.notes), out.notes)
        self.assertNotIn(309, {t["dungeonId"] for t in dsl["lfg_dungeon_templates"]})

    def test_a_cleared_row_deleted_live_stays_deleted(self):
        credits = {e: r for e, r in _brd_credits().items() if e != 227}
        dsl, out = _brd_run(credits=credits)
        self.assertEqual(out.errors, [])
        self.assertNotIn(227, _links(dsl))

    def test_the_patch_z_merge(self):
        dsl, _out = _brd_run()
        base = list(_brd_stock().values())
        merged = {r["ID"]: r for r in base}
        merged.update(lfg_dungeons.client_dungeon_rows(dsl["lfg_dungeons"]))
        self.assertEqual(merged[30], _brd_stock()[30])  # the stock rows 30 / 276 are not touched
        blob = dbcfile.pack_client_dbc(dbcfmt.LFGDUNGEONS, list(merged.values()), base)
        back = {r["ID"]: r for r in scope.read_dbc_bytes(blob, dbcfmt.LFGDUNGEONS)}
        self.assertEqual(len(back), len(base) + 8)
        self.assertEqual((back[308]["TypeID"], back[308]["Group_Id"], back[308]["MapID"], back[308]["TextureFilename"]),
                         (1, 1, 230, "BLACKROCKDEPTHS"))
        self.assertEqual(back[309]["Name_Lang_enUS"], "Blackrock Depths - Manufactory")
        self.assertEqual((back[312]["TypeID"], back[312]["Difficulty"]), (5, 1))

    def test_over_the_stock_files(self):
        dungeons_file = state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename
        groups_file = state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONGROUP.dbc_filename
        encounters_file = state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename
        if not all(f.is_file() for f in (dungeons_file, groups_file, encounters_file)):
            self.skipTest("stock LFGDungeons / LFGDungeonGroup / DungeonEncounter.dbc not in var/extractors/dbc/")
        base = dbcfile.read_dbc(dungeons_file, dbcfmt.LFGDUNGEONS)
        encounters = {int(r["ID"]): r for r in dbcfile.read_dbc(encounters_file, dbcfmt.DUNGEONENCOUNTER)}
        credits = _brd_credits()
        for entry in range(227, 246):  # the rest of the 19, no link
            credits.setdefault(entry, {"entry": entry, "creditType": 0, "creditEntry": entry, "lastEncounterDungeon": 0,
                                       "comment": encounters[entry]["Name_Lang_enUS"]})
        dsl, out = _brd_run(stock_dungeons={int(r["ID"]): r for r in base}, encounters=encounters, credits=credits,
                            base_credits=credits,
                            stock_groups={int(r["ID"]): r for r in dbcfile.read_dbc(groups_file,
                                                                                    dbcfmt.LFGDUNGEONGROUP)})
        self.assertEqual(out.errors, [])
        self.assertEqual(out.warnings, [])
        self.assertEqual(_links(dsl), {227: 0, 230: 30, 235: 308, 237: 309})
        stock_30 = next(r for r in base if r["ID"] == 30)
        rows = {r["ID"]: r for r in dsl["lfg_dungeons"]}
        for column in ("TextureFilename", "Faction", "ExpansionLevel", "Description_Lang_Mask", "Name_Lang_Mask"):
            self.assertEqual(rows[308][column], stock_30[column], column)
        merged = {r["ID"]: r for r in base}
        merged.update(lfg_dungeons.client_dungeon_rows(dsl["lfg_dungeons"]))
        blob = dbcfile.pack_client_dbc(dbcfmt.LFGDUNGEONS, list(merged.values()), base)
        back = {r["ID"]: r for r in scope.read_dbc_bytes(blob, dbcfmt.LFGDUNGEONS)}
        self.assertEqual(len(back), len(base) + 8)  # 300, 301, 308-313; no stock row written
        self.assertEqual((back[308]["Name_Lang_enUS"], back[308]["TextureFilename"], back[308]["Group_Id"]),
                         ("Blackrock Depths - Shadowforge City", "BLACKROCKDEPTHS", 1))
        self.assertEqual({c: back[30][c] for c in ("TypeID", "Group_Id", "MinLevel", "MaxLevel", "Name_Lang_enUS")},
                         {c: stock_30[c] for c in ("TypeID", "Group_Id", "MinLevel", "MaxLevel", "Name_Lang_enUS")})


class DireMaulSectionTest(unittest.TestCase):
    """Dire Maul's West credit move (the Dire Maul build FD-DM, handoff §7 #7 A and #8 A): `lfg_override(36,
    last_encounter=349)` moves entry 36's final boss from the Prince (361) to Immol'thar (349); East (346) and North
    (368) are untouched and Cho'Rush's row 367 stays the stock credit row with no link."""

    TEXT = DECLARATIONS.replace(HEADER, HEADER_SECTIONS) + DM_SECTIONS

    @staticmethod
    def _run(text: str = TEXT, live_links: dict | None = None, **kw):
        kw.setdefault("stock_dungeons", _dm_stock())
        kw.setdefault("encounters", _dm_encounters())
        kw.setdefault("credits", _dm_normal_credits(live_links))
        kw.setdefault("base_credits", _dm_normal_credits())
        dsl = _load(text)
        dsl["dungeons"] = [_heroic_dungeon(36, "Deadmines")]
        dsl["instance_encounters"] = [_credit(1006, 6)]
        out = lfg_dungeons.expand(dsl, lambda: _inputs(**kw))
        return dsl, out

    def test_the_declaration(self):
        decls = {(d["id"], d["kind"]): d for d in _load(self.TEXT)["lfg_dungeon_declarations"]}
        override = decls[(36, "override")]
        self.assertEqual(override["last_encounter"], 349)
        self.assertEqual([override.get(k) for k in ("type_id", "group", "flags", "min_level", "max_level", "position")],
                         [None] * 6)

    def test_the_credit_moves_from_the_prince_to_immolthar(self):
        dsl, out = self._run()
        self.assertEqual(out.errors, [])
        self.assertEqual(out.warnings, [])
        # only the two West rows are written: 349 takes the link, 361 gives it up (East 346 and North 368 keep theirs)
        self.assertEqual(_links(dsl), {349: 36, 361: 0})
        immolthar = next(r for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK) and r["entry"] == 349)
        self.assertEqual((immolthar["creditType"], immolthar["creditEntry"], immolthar["comment"]),
                         (0, 11496, "Immol'thar"))
        prince = next(r for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK) and r["entry"] == 361)
        self.assertEqual((prince["creditType"], prince["creditEntry"]), (0, 11486))

    def test_nothing_else_of_the_row_changes(self):
        dsl, out = self._run()
        self.assertEqual(out.errors, [])
        # a link-only edit writes no LFGDungeons row and no start (the live row and its template stay as they are)
        self.assertEqual({r["ID"] for r in dsl["lfg_dungeons"]}, {300, 301})
        self.assertNotIn(36, {t["dungeonId"] for t in dsl["lfg_dungeon_templates"]})
        # Cho'Rush's 367 is never written: the stock row (credit 14324, no link) already credits his entry
        self.assertNotIn(367, {r["entry"] for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK)})

    def test_a_run_over_the_deployed_links_writes_the_same_rows(self):
        dsl, out = self._run(live_links={349: 36, 361: 0})
        self.assertEqual(out.errors, [])
        self.assertEqual(_links(dsl), {349: 36, 361: 0})

    def test_errors(self):
        cases = {
            "finder entry 38 loses its final boss": (self.TEXT.replace("last_encounter=349", "last_encounter=368"), {}),
            "is not a normal encounter of map 429": (self.TEXT.replace("last_encounter=349", "last_encounter=167"), {}),
            "has no instance_encounters row": (self.TEXT, {"credits": {e: r for e, r in _dm_normal_credits().items()
                                                                       if e != 349}}),
        }
        for needle, (text, kw) in cases.items():
            with self.subTest(needle):
                encounters = {**_dm_encounters(), 167: {"ID": 167, "MapID": 36, "Difficulty": 0,
                                                        "Name_Lang_enUS": "VanCleef"}}
                kw.setdefault("encounters", encounters)
                _dsl, out = self._run(text, **kw)
                self.assertTrue(any(needle in e for e in out.errors), out.errors)


class WailingCavernsSectionTest(unittest.TestCase):
    """Wailing Caverns' two Finder sections (the Wailing Caverns build FD-WC, handoff 4.1 and 7 #7 A):
    `lfg_override(1, last_encounter=586)` moves entry 1's final boss from Mutanus (592) to Cobrahn (586), and
    `lfg_dungeon(332, ...)` adds the Winding Chasm, ended by Verdan (591). Mutanus completes no entry (592 -> 0), the
    other six normal rows and the rare get no link and no row."""

    TEXT = DECLARATIONS.replace(HEADER, HEADER_SECTIONS) + WC_SECTIONS

    @staticmethod
    def _run(text: str = TEXT, live_links: dict | None = None, **kw):
        kw.setdefault("stock_dungeons", _wc_stock())
        kw.setdefault("encounters", _wc_encounters())
        kw.setdefault("credits", _wc_normal_credits(live_links))
        kw.setdefault("base_credits", _wc_normal_credits())
        dsl = _load(text)
        dsl["dungeons"] = [_heroic_dungeon(36, "Deadmines")]
        dsl["instance_encounters"] = [_credit(1006, 6)]
        out = lfg_dungeons.expand(dsl, lambda: _inputs(**kw))
        return dsl, out

    def test_the_declarations(self):
        decls = {(d["id"], d["kind"]): d for d in _load(self.TEXT)["lfg_dungeon_declarations"]}
        override = decls[(1, "override")]
        self.assertEqual(override["last_encounter"], 586)
        self.assertEqual([override.get(k) for k in ("type_id", "group", "flags", "min_level", "max_level", "position")],
                         [None] * 6)
        chasm = decls[(332, "dungeon")]
        self.assertEqual((chasm["name"], chasm["map_id"], chasm["like"], chasm["min_level"], chasm["max_level"],
                          chasm["target_level"], chasm["last_encounter"], chasm["position"]),
                         ("Wailing Caverns - The Winding Chasm", 43, 1, 15, 25, 19, 591, (-118.1, -73.1, -68.1, 4.94)))

    def test_the_credit_moves_from_mutanus_to_cobrahn_and_verdan(self):
        dsl, out = self._run()
        self.assertEqual(out.errors, [])
        self.assertEqual(out.warnings, [])
        # three rows are written: Cobrahn ends 1, Verdan ends 332, Mutanus gives 1 up (he ends nothing)
        self.assertEqual(_links(dsl), WC_POST_WRITE)
        rows = {r["entry"]: r for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK)}
        for entry in (586, 591, 592):
            self.assertEqual((rows[entry]["creditType"], rows[entry]["creditEntry"], rows[entry]["comment"]),
                             (0, WC_CREDITS[entry][0], WC_ENCOUNTERS[entry]), entry)

    def test_the_winding_chasm_row_and_start(self):
        dsl, out = self._run()
        self.assertEqual(out.errors, [])
        rows = {r["ID"]: r for r in dsl["lfg_dungeons"]}
        stock = _wc_stock()[1]
        chasm = rows[332]
        self.assertEqual((chasm["Name_Lang_enUS"], chasm["MapID"], chasm["TypeID"], chasm["Difficulty"],
                          chasm["Group_Id"], chasm["Flags"], chasm["MinLevel"], chasm["MaxLevel"],
                          chasm["Target_Level"]),
                         ("Wailing Caverns - The Winding Chasm", 43, 1, 0, 1, 3, 15, 25, 19))
        for column in ("TextureFilename", "ExpansionLevel", "Faction"):  # like=1: the stock row's look and window
            self.assertEqual(chasm[column], stock[column], column)
        starts = {t["dungeonId"]: (t["position_x"], t["position_y"], t["position_z"], t["orientation"])
                  for t in dsl["lfg_dungeon_templates"]}
        self.assertEqual(starts[332], (-118.1, -73.1, -68.1, 4.94))

    def test_nothing_else_is_written(self):
        dsl, out = self._run()
        self.assertEqual(out.errors, [])
        # a link-only edit of entry 1 writes no LFGDungeons row and no start (the stock row and its fallback to
        # areatrigger 228 stay); the only new row is 332
        self.assertEqual({r["ID"] for r in dsl["lfg_dungeons"]}, {300, 301, 332})
        self.assertEqual({t["dungeonId"] for t in dsl["lfg_dungeon_templates"]} - {301}, {332})
        # no row for the other five normal encounters, and none for the rare (it has no instance_encounters row)
        written = {r["entry"] for r in dsl["instance_encounters"] if r.get(lfg_dungeons.LINK)}
        self.assertEqual(written, {586, 591, 592})
        self.assertNotIn(5912, {r.get("creditEntry") for r in dsl["instance_encounters"]})

    def test_a_run_over_either_state_writes_the_same_rows(self):
        """P44: the same declarations over the deployed (pre-write) links and over the post-write links."""
        for label, live in (("pre-write", WC_PRE_WRITE), ("post-write", WC_POST_WRITE)):
            with self.subTest(label):
                dsl, out = self._run(live_links=live)
                self.assertEqual(out.errors, [])
                self.assertEqual(_links(dsl), WC_POST_WRITE)

    def test_errors(self):
        cases = {
            # without the override, 332 taking Mutanus (592) would strip entry 1 of its final boss
            "finder entry 1 loses its final boss": (
                self.TEXT.replace("lfg_override(1, last_encounter=586)\n", "").replace("last_encounter=591",
                                                                                       "last_encounter=592"), {}),
            "is not a normal encounter of map 43": (self.TEXT.replace("last_encounter=591", "last_encounter=167"), {}),
            "has no instance_encounters row": (self.TEXT, {"credits": {e: r for e, r in _wc_normal_credits().items()
                                                                       if e != 591}}),
        }
        for needle, (text, kw) in cases.items():
            with self.subTest(needle):
                encounters = {**_wc_encounters(), 167: {"ID": 167, "MapID": 36, "Difficulty": 0,
                                                        "Name_Lang_enUS": "VanCleef"}}
                kw.setdefault("encounters", encounters)
                _dsl, out = self._run(text, **kw)
                self.assertTrue(any(needle in e for e in out.errors), out.errors)


class WailingCavernsLiveCreditTest(unittest.TestCase):
    """The deployed `instance_encounters` rows of map 43 against the Finder links (LESSONS P44): the test accepts
    both the pre-write state (Mutanus ends entry 1) and the post-write one (Cobrahn ends 1, Verdan ends 332, Mutanus
    ends nothing), so it neither fails before the write run nor stops the deploy after it. One SELECT through the
    drop guard's client; skipped where there is no live DB."""

    def test_the_map_43_links_are_one_of_the_two_states(self):
        command = drop_guard.mysql_command()
        if command is None:
            self.skipTest("no live DB client configured")
        ids = ",".join(str(e) for e in WC_ENCOUNTERS)
        try:
            text = drop_guard.run_sql(command, "SELECT entry, creditEntry, lastEncounterDungeon FROM "
                                               f"instance_encounters WHERE entry IN ({ids});")
        except drop_guard.GuardError as exc:
            self.skipTest(f"live instance_encounters not readable: {exc}")
        rows = {int(a): (int(b), int(c)) for a, b, c in (line.split("\t") for line in text.splitlines() if line)}
        self.assertEqual({e: rows[e][0] for e in WC_ENCOUNTERS}, {e: c for e, (c, _lfg) in WC_CREDITS.items()})
        zeros = {e: 0 for e in WC_ENCOUNTERS}
        self.assertIn({e: rows[e][1] for e in WC_ENCOUNTERS}, ({**zeros, **WC_PRE_WRITE}, {**zeros, **WC_POST_WRITE}))


class RenderTest(unittest.TestCase):
    TABLES = ("lfgdungeons_dbc", "lfg_dungeon_template", "instance_encounters")

    def setUp(self):
        text = DECLARATIONS + "lfg_heroic(304, normal=40, group=12)\n"
        self.dsl, out = _expand(text, dungeons=[_heroic_dungeon(36, "Deadmines"), _heroic_dungeon(329, "Strat")],
                                credits=[_credit(1006, 6), _credit(1033, 40, 10813)])
        self.assertEqual(out.errors, [])
        self.blocks = {t: render(t, index_for(t, []), self.dsl[spec_for(t).registry_key]) for t in self.TABLES}

    def test_blocks(self):
        self.assertIn("DELETE FROM `lfgdungeons_dbc` WHERE (`ID`) IN ((300), (301), (304));",
                      self.blocks["lfgdungeons_dbc"].replace("\n", " ").replace("  ", " "))
        self.assertIn("'Random Classic Heroic'", self.blocks["lfgdungeons_dbc"])
        self.assertIn("(304, 'Stratholme - Main Gate (Heroic)', 3395.09, -3380.25, 142.702, 0.1, 0)",
                      self.blocks["lfg_dungeon_template"])
        self.assertIn("(1006, 0, 639, 301, 'x - Heroic')", self.blocks["instance_encounters"])
        self.assertNotIn("_normal_lfg", "".join(self.blocks.values()))

    def test_the_blocks_pass_the_real_sql_codestyle_check(self):
        done = codestyle_sql("\n\n".join(self.blocks.values()))
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)

    def test_a_second_build_over_the_read_back_state_emits_nothing(self):
        for table, rendered in self.blocks.items():
            with self.subTest(table=table):
                spec = spec_for(table)
                live = read_back(rendered, table, spec.columns)
                self.assertEqual(len(live), len(self.dsl[spec.registry_key]))
                self.assertEqual(render(table, index_for(table, live), self.dsl[spec.registry_key]), "")

    def test_dropping_the_declarations_prunes_the_rows(self):
        for table in ("lfgdungeons_dbc", "lfg_dungeon_template"):
            with self.subTest(table=table), generated_file(self.blocks[table]):
                spec = spec_for(table)
                emitted = spell_tables.load_generated_table_rows(table, spec.key_columns)
                result = index_for(table, emitted, emitted=emitted).rows_to_prune(spec, [])
                self.assertEqual(len(result.keys), len(self.dsl[spec.registry_key]))
                self.assertFalse(result.breaker_tripped)


class ScopeTest(unittest.TestCase):
    def test_tables_and_spaces(self):
        self.assertEqual(scope.TABLE_IDS["lfgdungeons_dbc"], ("ID", "lfgdungeons"))
        self.assertEqual(scope.TABLE_IDS["lfg_dungeon_template"], ("dungeonId", "lfgdungeons"))
        self.assertEqual(scope.DBC_SPACES["LFGDungeons"], "lfgdungeons")
        self.assertEqual(scope.DBC_SPACES["LFGDungeonGroup"], "lfgdungeongroup")

    def test_a_scoped_final_boss_needs_its_finder_entry_live(self):
        own = scope.Ownership(frozenset({"deadmines"}))
        sql = ("INSERT INTO `instance_encounters` (`entry`, `creditType`, `creditEntry`, `lastEncounterDungeon`, "
               "`comment`) VALUES\n(1006, 0, 639, 301, 'Edwin VanCleef - Heroic');")
        errors = scope.reference_errors([], own, {}, sql, {"lfgdungeons": {301}})
        self.assertEqual(len(errors), 1)
        self.assertIn("instance_encounters 1006 needs lfgdungeons 301", errors[0])
        self.assertEqual(scope.reference_errors([], own, {}, sql, {}), [])  # live already: fine

    def test_full_run_inserts_are_seen(self):
        sql = ("INSERT INTO `lfgdungeons_dbc` (`ID`, `MapID`) VALUES\n(301, 36);")
        self.assertEqual(scope.inserted_ids(sql), {"lfgdungeons": {301}})


class WiringTest(unittest.TestCase):
    def test_generate_wiring(self):
        text = (TOOL_ROOT / "generate.py").read_text()
        self.assertIn("lfg_finder.expand(dsl_classes, lambda: lfg_finder.load_inputs(spell_table_index))", text)
        self.assertIn("dungeon_expansion.errors += lfg_expansion.errors", text)
        self.assertIn("dbcfmt.LFGDUNGEONS: lfg_finder.client_dungeon_rows(", text)
        self.assertIn("dbcfmt.LFGDUNGEONGROUP: lfg_finder.client_group_rows(", text)
        names = [spec.name for spec in spell_tables.SPELL_TABLES]
        self.assertIn("lfgdungeons_dbc", names)
        self.assertIn("lfg_dungeon_template", names)

    def test_the_heroic_encounter_rows_carry_the_normal_link(self):
        stock = {
            167: {"ID": 167, "MapID": 36, "Difficulty": 0, "OrderIndex": 6, "Bit": 6, "Name_Lang_enUS": "VanCleef"},
        }
        dsl = {key: [] for key in registry.MERGE_KEYS}
        dsl["dungeons"] = [{"id": 36, "map_id": 36, "name": "Deadmines", "heroic_entries": {},
                            "heroic": {"encounter_ids": (1006,), "spawn_mask": False, "event_spawns": False}}]
        out = dungeon_heroic.expand(dsl, lambda: dungeon_heroic.LiveWorld(
            creature_templates={}, stock_encounters=stock, instance_encounters={
                167: {"entry": 167, "creditType": 0, "creditEntry": 639, "lastEncounterDungeon": 6, "comment": "V"}},
        ))
        self.assertEqual(out.errors, [])
        (credit,) = dsl["instance_encounters"]
        self.assertEqual((credit["lastEncounterDungeon"], credit["_normal_lfg"]), (0, 6))


class RealSourceTest(unittest.TestCase):
    """source/world/lfg_classic_heroic.py and lfg_classic_sections.py with the real ids.yaml, over the stock files when
    they are extracted."""

    @classmethod
    def setUpClass(cls):
        cls.ids_cfg = source.load_ids(generate.SOURCE_DIR / "ids.yaml")
        # generate.py loads source/world/*.py in file order: the heroic file, then the Blackrock Depths sections
        regs = [registry.load_class_file(generate.SOURCE_DIR / "world" / name, ids_cfg=cls.ids_cfg)
                for name in ("lfg_classic_heroic.py", "lfg_classic_sections.py")]
        cls.dsl = {key: [row for reg in regs for row in getattr(reg, key)] for key in registry.MERGE_KEYS}

    def test_the_declarations(self):
        self.assertEqual([(d["id"], d["kind"], d.get("normal")) for d in self.dsl["lfg_dungeon_declarations"]], [
            (300, "random", None), (301, "heroic", 6), (302, "heroic", 8), (303, "heroic", 2), (304, "heroic", 40),
            (305, "heroic", 274), (44, "override", None), (306, "heroic", 32), (307, "heroic", 44),
            # Blackrock Depths: the four heroic entries (310-313), then the normal side (sections file)
            (310, "heroic", 30), (311, "heroic", 308), (312, "heroic", 309), (313, "heroic", 276),
            # Scarlet Monastery: the four heroic entries (314-317) of its four stock entries
            (314, "heroic", 18), (315, "heroic", 165), (316, "heroic", 163), (317, "heroic", 164),
            # Ragefire Chasm: the one heroic entry (318) of its stock entry 4
            (318, "heroic", 4),
            # Zul'Farrak: the one heroic entry (319) of its stock entry 24
            (319, "heroic", 24),
            # Gnomeregan: the two heroic entries (321 of the stock entry 14, 322 of the new 320)
            (321, "heroic", 14), (322, "heroic", 320),
            # Uldaman: the three heroic entries (325 of the stock entry 22, 326 of the new 323, 327 of the new 324)
            (325, "heroic", 22), (326, "heroic", 323), (327, "heroic", 324),
            # Stormwind Stockade: entry 12 opened to both factions, then its heroic entry (328)
            (12, "override", None), (328, "heroic", 12),
            # Dire Maul: the three heroic entries (329 of the stock entry 34, 330 of 36, 331 of 38)
            (329, "heroic", 34), (330, "heroic", 36), (331, "heroic", 38),
            # Wailing Caverns: the two heroic entries (333 of the stock entry 1, 334 of the new 332)
            (333, "heroic", 1), (334, "heroic", 332),
            # Razorfen Kraul: the one heroic entry (335) of its stock entry 16
            (335, "heroic", 16),
            # Blackfathom Deeps: the one heroic entry (336) of its stock entry 10
            (336, "heroic", 10),
            # Razorfen Downs: the one heroic entry (337) of its stock entry 20
            (337, "heroic", 20),
            # Maraudon: entry 272 now ends at Celebras the Cursed, then the three heroic entries (338-340) of the stock
            # entries 26, 272 and 273
            (272, "override", None), (338, "heroic", 26), (339, "heroic", 272), (340, "heroic", 273),
            # Sunken Temple: the two heroic entries (342 of the stock entry 28, 343 of the new 341)
            (342, "heroic", 28), (343, "heroic", 341),
            (30, "override", None), (308, "dungeon", None), (309, "dungeon", None), (276, "override", None),
            # Gnomeregan: entry 14 now ends at Electrocutioner, the new entry 320 at Thermaplugg
            (14, "override", None), (320, "dungeon", None),
            # Uldaman: entry 22 now ends at Ironaya, the new 323 at Grimlok and the new 324 at Archaedas
            (22, "override", None), (323, "dungeon", None), (324, "dungeon", None),
            # Dire Maul: West (36) now ends at Immol'thar (the heroic entries 329-331 are in the first block)
            (36, "override", None),
            # Wailing Caverns: entry 1 now ends at Lord Cobrahn, the new 332 (The Winding Chasm) at Verdan
            (1, "override", None), (332, "dungeon", None),
            # Sunken Temple: the stock entry 28 starts at the zone-in, the new ring entry 341 ends at Weaver
            (28, "override", None), (341, "dungeon", None),
        ])
        random = self.dsl["lfg_dungeon_declarations"][0]
        self.assertEqual((random["min_level"], random["max_level"], random["group"]), (60, 62, 12))

    def test_over_the_stock_files(self):
        dungeons_file = state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename
        groups_file = state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONGROUP.dbc_filename
        if not (dungeons_file.is_file() and groups_file.is_file()):
            self.skipTest("stock LFGDungeons.dbc / LFGDungeonGroup.dbc not in var/extractors/dbc/")
        dsl = {k: list(v) for k, v in self.dsl.items()}
        dsl["dungeons"] = [_heroic_dungeon(m, n) for m, n in ((36, "Deadmines"), (33, "Shadowfang Keep"),
                                                               (289, "Scholomance"), (329, "Stratholme"),
                                                               (229, "Blackrock Spire"),
                                                               (230, "Blackrock Depths"),
                                                               (189, "Scarlet Monastery"),
                                                               (389, "Ragefire Chasm"),
                                                               (209, "Zul'Farrak"),
                                                               (90, "Gnomeregan"),
                                                               (70, "Uldaman"),
                                                               (34, "Stormwind Stockade"),
                                                               (429, "Dire Maul"),
                                                               (43, "Wailing Caverns"),
                                                               (47, "Razorfen Kraul"),
                                                               (48, "Blackfathom Deeps"),
                                                               (129, "Razorfen Downs"),
                                                               (349, "Maraudon"),
                                                               (109, "Sunken Temple"))]
        dsl["instance_encounters"] = [_credit(1006, 6), _credit(1014, 8), _credit(1027, 2), _credit(1033, 40),
                                      _credit(1040, 274), _credit(1049, 32, 9568), _credit(1054, 44, 10363),
                                      *_brd_heroic_credits(), *_sm_heroic_credits(), *_rfc_heroic_credits(),
                                      *_zf_heroic_credits(), *_gn_heroic_credits(), *_ul_heroic_credits(),
                                      *_ss_heroic_credits(), *_dm_heroic_credits(),
                                      *_wc_heroic_credits(), *_rk_heroic_credits(),
                                      *_bfd_heroic_credits(), *_rfd_heroic_credits(), *_mara_heroic_credits(),
                                      *_st_heroic_credits()]
        out = lfg_dungeons.expand(dsl, lambda: lfg_dungeons.LfgInputs(
            stock_dungeons={int(r["ID"]): r for r in dbcfile.read_dbc(dungeons_file, dbcfmt.LFGDUNGEONS)},
            stock_groups={int(r["ID"]): r for r in dbcfile.read_dbc(groups_file, dbcfmt.LFGDUNGEONGROUP)},
            positions={**POSITIONS, **_sm_positions(), **_dm_positions(), **_mara_positions(), 14: GN_START_14,
                       22: UL_START_22,
                       32: {"dungeonId": 32, "name": "Lower Blackrock Spire", "position_x": 78.5083,
                                         "position_y": -225.044, "position_z": 49.839, "orientation": 5.1,
                                         "VerifiedBuild": 0},
                       30: {"dungeonId": 30, "name": "Blackrock Depths - Prison", "position_x": 458.32,
                            "position_y": 26.52, "position_z": -70.67, "orientation": 4.95, "VerifiedBuild": 0},
                       276: {"dungeonId": 276, "name": "Blackrock Depths - Upper City", "position_x": 458.32,
                             "position_y": 26.52, "position_z": -70.67, "orientation": 4.95, "VerifiedBuild": 0}},
            encounters={**_brd_encounters(), **{e: {"ID": e, "MapID": 189, "Difficulty": 0, "Name_Lang_enUS": n}
                                                for e, n in SM_ENCOUNTERS.items()},
                        **{e: {"ID": e, "MapID": 389, "Difficulty": 0, "Name_Lang_enUS": n}
                           for e, n in RFC_ENCOUNTERS.items()},
                        **{e: {"ID": e, "MapID": 209, "Difficulty": 0, "Name_Lang_enUS": n}
                           for e, n in ZF_ENCOUNTERS.items()},
                        **{e: {"ID": e, "MapID": 90, "Difficulty": 0, "Name_Lang_enUS": n}
                           for e, n in GN_ENCOUNTERS.items()},
                        **{e: {"ID": e, "MapID": 70, "Difficulty": 0, "Name_Lang_enUS": n}
                           for e, n in UL_ENCOUNTERS.items()},
                        **{e: {"ID": e, "MapID": 34, "Difficulty": 0, "Name_Lang_enUS": n}
                           for e, n in SS_ENCOUNTERS.items()},
                        **_dm_encounters(), **_wc_encounters(), **_rk_encounters(),
                        **_bfd_encounters(), **_rfd_encounters(), **_mara_encounters(),
                        **_st_encounters()},
            credits={**_brd_credits(), **_sm_normal_credits(), **_rfc_normal_credits(), **_zf_normal_credits(),
                     **_gn_normal_credits(), **_ul_normal_credits(), **_ss_normal_credits(),
                     **_dm_normal_credits(), **_wc_normal_credits(), **_rk_normal_credits(),
                     **_bfd_normal_credits(), **_rfd_normal_credits(), **_mara_normal_credits(),
                     **_st_normal_credits()},
            base_credits={**_brd_credits(), **_sm_normal_credits(), **_rfc_normal_credits(),
                          **_zf_normal_credits(), **_gn_normal_credits(), **_ul_normal_credits(),
                          **_ss_normal_credits(), **_dm_normal_credits(), **_wc_normal_credits(),
                          **_rk_normal_credits(), **_bfd_normal_credits(), **_rfd_normal_credits(),
                          **_mara_normal_credits(), **_st_normal_credits()},
        ))
        self.assertEqual(out.errors, [])
        self.assertEqual(out.warnings, [])
        names = {r["ID"]: (r["Name_Lang_enUS"], r["MapID"], r["TypeID"], r["Difficulty"], r["Group_Id"])
                 for r in dsl["lfg_dungeons"]}
        self.assertEqual(names, {
            300: ("Random Classic Heroic", 0, 6, 1, 12), 301: ("Deadmines", 36, 5, 1, 12),
            302: ("Shadowfang Keep", 33, 5, 1, 12), 303: ("Scholomance", 289, 5, 1, 12),
            304: ("Stratholme - Main Gate", 329, 5, 1, 12), 305: ("Stratholme - Service Entrance", 329, 5, 1, 12),
            306: ("Lower Blackrock Spire", 229, 5, 1, 12), 307: ("Upper Blackrock Spire", 229, 5, 1, 12),
            # the stock raid-type row 44, edited into a Classic dungeon entry (the Blackrock Spire build)
            44: ("Upper Blackrock Spire", 229, 1, 0, 1),
            # Blackrock Depths: two new normal sections and the four heroic entries (the Blackrock Depths build)
            308: ("Blackrock Depths - Shadowforge City", 230, 1, 0, 1),
            309: ("Blackrock Depths - Manufactory", 230, 1, 0, 1),
            310: ("Blackrock Depths - Prison", 230, 5, 1, 12),
            311: ("Blackrock Depths - Shadowforge City", 230, 5, 1, 12),
            312: ("Blackrock Depths - Manufactory", 230, 5, 1, 12),
            313: ("Blackrock Depths - Upper City", 230, 5, 1, 12),
            # Scarlet Monastery: the four heroic entries (the Scarlet Monastery build)
            314: ("Scarlet Monastery - Graveyard", 189, 5, 1, 12),
            315: ("Scarlet Monastery - Library", 189, 5, 1, 12),
            316: ("Scarlet Monastery - Armory", 189, 5, 1, 12),
            317: ("Scarlet Monastery - Cathedral", 189, 5, 1, 12),
            # Ragefire Chasm: the heroic entry of the stock entry 4 (the Ragefire Chasm build)
            318: ("Ragefire Chasm", 389, 5, 1, 12),
            # Zul'Farrak: the heroic entry of the stock entry 24 (the Zul'Farrak build)
            319: ("Zul'Farrak", 209, 5, 1, 12),
            # Gnomeregan: the new section 320 and the two heroic entries (the Gnomeregan build)
            320: ("Gnomeregan - The Workshop", 90, 1, 0, 1),
            321: ("Gnomeregan", 90, 5, 1, 12),
            322: ("Gnomeregan - The Workshop", 90, 5, 1, 12),
            # Uldaman: the two new sections and the three heroic entries (the Uldaman build)
            323: ("Uldaman - Stonevault", 70, 1, 0, 1),
            324: ("Uldaman - Temple of the Keepers", 70, 1, 0, 1),
            325: ("Uldaman", 70, 5, 1, 12),
            326: ("Uldaman - Stonevault", 70, 5, 1, 12),
            327: ("Uldaman - Temple of the Keepers", 70, 5, 1, 12),
            # Stormwind Stockade: the stock row 12 opened to both factions (a stock row edit) and its heroic entry
            12: ("Stormwind Stockade", 34, 1, 0, 1),
            328: ("Stormwind Stockade", 34, 5, 1, 12),
            # Dire Maul: the three heroic entries of the stock sections East, West and North (the Dire Maul build)
            329: ("Dire Maul - East", 429, 5, 1, 12),
            330: ("Dire Maul - West", 429, 5, 1, 12),
            331: ("Dire Maul - North", 429, 5, 1, 12),
            # Wailing Caverns: the new section 2 and the two heroic entries (the Wailing Caverns build); the heroic
            # entries copy the stock name of entry 1 and the new name of 332
            332: ("Wailing Caverns - The Winding Chasm", 43, 1, 0, 1),
            333: ("Wailing Caverns", 43, 5, 1, 12),
            334: ("Wailing Caverns - The Winding Chasm", 43, 5, 1, 12),
            # Razorfen Kraul: the one heroic entry of the stock entry 16 (the Razorfen Kraul build)
            335: ("Razorfen Kraul", 47, 5, 1, 12),
            # Blackfathom Deeps: the one heroic entry of the stock entry 10 (the Blackfathom Deeps build)
            336: ("Blackfathom Deeps", 48, 5, 1, 12),
            # Razorfen Downs: the one heroic entry of the stock entry 20 (the Razorfen Downs build)
            337: ("Razorfen Downs", 129, 5, 1, 12),
            # Maraudon: the three heroic entries of the stock entries 26, 272 and 273 (the Maraudon build)
            338: ("Maraudon - Orange Crystals", 349, 5, 1, 12),
            339: ("Maraudon - Purple Crystals", 349, 5, 1, 12),
            340: ("Maraudon - Pristine Waters", 349, 5, 1, 12),
            # Sunken Temple: the new ring section and the two heroic entries (the Sunken Temple build); the ring
            # copies the stock texture and expansion of entry 28
            341: ("Sunken Temple - The Ring", 109, 1, 0, 1),
            342: ("Sunken Temple", 109, 5, 1, 12),
            343: ("Sunken Temple - The Ring", 109, 5, 1, 12),
        })
        self.assertEqual([c["lastEncounterDungeon"] for c in dsl["instance_encounters"][:7]],
                         [301, 302, 303, 304, 305, 306, 307])
        # each heroic section completes on the heroic copy of its last boss (227 Gerstahn 0, 230 Ring 310, 235 Bael'Gar
        # 311, 237 Argelmach 312, 245 the Emperor 313); the normal links follow (227 -> 0, 230 -> 30, 235 -> 308,
        # 237 -> 309, 245 stays 276)
        self.assertEqual(_heroic_links(dsl), {227: 0, 230: 310, 234: 0, 235: 311, 237: 312, 245: 313})
        # Gnomeregan: entry 14 now ends at Electrocutioner (380), the new 320 at Thermaplugg (382)
        # Uldaman: entry 22 now ends at Ironaya (549), the new 323 at Grimlok (553), the new 324 at Archaedas (554)
        # Dire Maul: entry 36 now ends at Immol'thar (349), the Prince (361) gives the link up
        # Wailing Caverns: entry 1 now ends at Cobrahn (586), the new 332 at Verdan (591), Mutanus (592) gives 1 up
        # Maraudon: entry 272 now ends at Celebras the Cursed (425), Lord Vyletongue (424) gives the link up
        # Sunken Temple: the new ring entry 341 ends at Weaver (487); entry 28 keeps the Shade (493, stock)
        self.assertEqual(_links(dsl), {227: 0, 230: 30, 235: 308, 237: 309, 349: 36, 361: 0, 380: 14, 382: 320,
                                       424: 0, 425: 272, 487: 341, 549: 22, 553: 323, 554: 324, 586: 1, 591: 332,
                                       592: 0})
        # Scarlet Monastery: each heroic section completes on the heroic copy of its stock last boss (Thalnos 1084 ends
        # 314, Doan 1088 ends 315, Herod 1091 ends 316, Whitemane 1094 ends 317); the four normal rows are untouched
        self.assertEqual(_sm_heroic_links(dsl), {1084: 314, 1088: 315, 1091: 316, 1094: 317})
        # Ragefire Chasm: the heroic Taragaman (1098) completes the heroic entry 318; the normal row 431 is untouched
        self.assertEqual(_rfc_heroic_links(dsl), {1098: 318})
        self.assertNotIn(318, {t["dungeonId"] for t in dsl["lfg_dungeon_templates"]})  # entry 4 has no start row
        # Zul'Farrak: the heroic Ukorz (1104) completes the heroic entry 319; the normal row 600 is untouched
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in ZF_HEROIC}, {1104: 319})
        # Gnomeregan: the heroic Electrocutioner (1110) completes 321, the heroic Thermaplugg (1113) completes 322
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in GN_HEROIC}, {1110: 321, 1113: 322})
        # Uldaman: the heroic Ironaya (1118) completes 325, Grimlok (1122) 326, Archaedas (1124) 327
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in UL_HEROIC},
                         {1118: 325, 1122: 326, 1124: 327})
        # Stormwind Stockade: the heroic Bazil Thredd (1139) completes the heroic entry 328; the normal row 539 is
        # untouched. Row 12 is Alliance-only in the stock file: both it and its heroic copy list for both factions.
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in SS_HEROIC}, {1139: 328})
        # Dire Maul: the heroic Alzzin (1143) completes 329, the heroic Immol'thar (1147) 330 (the Prince's heroic copy
        # 1148 gives the West link up with its normal row 361) and the heroic King (1155) 331; the other thirteen end
        # nothing. The heroic entries copy the three stock starts (and only those: 34, 36 and 38 are not rewritten).
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in DM_HEROIC},
                         {h: DM_HEROIC_ENDS.get(h, 0) for h in DM_HEROIC})
        # Wailing Caverns: the heroic Cobrahn (1157) completes 333, the heroic Verdan (1162) 334; the heroic Mutanus
        # (1163) gives the stock link 1 up and the other five end nothing. 333 copies no start (entry 1 has no row),
        # 334 copies 332's.
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in WC_HEROIC},
                         {h: WC_HEROIC_ENDS.get(h, 0) for h in WC_HEROIC})
        # Razorfen Kraul: the heroic Charlga (1169) completes 335 and gives the stock link 16 of 443 up (entry 16 is
        # ended by the heroic copy, one link per entry); the other five end nothing. 335 copies no start (entry 16 has
        # no row).
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in RK_HEROIC},
                         {h: RK_HEROIC_ENDS.get(h, 0) for h in RK_HEROIC})
        self.assertNotIn(335, {t["dungeonId"] for t in dsl["lfg_dungeon_templates"]})  # entry 16 has no start row
        # Blackfathom Deeps: the heroic Aku'mai (1178) completes 336 and gives the stock link 10 of 226 up; the other
        # seven end nothing. 336 copies no start (entry 10 has no row).
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in BFD_HEROIC},
                         {h: BFD_HEROIC_ENDS.get(h, 0) for h in BFD_HEROIC})
        self.assertNotIn(336, {t["dungeonId"] for t in dsl["lfg_dungeon_templates"]})  # entry 10 has no start row
        # Razorfen Downs: the heroic Amnennar (1184) completes 337 and gives the stock link 20 of 437 up; the other
        # four (the Idol 1180 included) end nothing. 337 copies no start (entry 20 has no row).
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in RFD_HEROIC},
                         {h: RFD_HEROIC_ENDS.get(h, 0) for h in RFD_HEROIC})
        self.assertNotIn(337, {t["dungeonId"] for t in dsl["lfg_dungeon_templates"]})  # entry 20 has no start row
        # Maraudon: the heroic Razorlash (1186) completes 338, the heroic Celebras (1188) 339 (the Purple end moved from
        # Lord Vyletongue; his heroic copy 1187 ends nothing) and the heroic Theradras (1192) 340; the other five end
        # nothing. The three heroic entries copy the three stock starts, and only those (26, 272 and 273 stay as they
        # are).
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in MARA_HEROIC},
                         {h: MARA_HEROIC_ENDS.get(h, 0) for h in MARA_HEROIC})
        mara_starts = {t["dungeonId"]: (t["position_x"], t["position_y"], t["position_z"], t["orientation"])
                       for t in dsl["lfg_dungeon_templates"]}
        for heroic_id, normal_id in ((338, 26), (339, 272), (340, 273)):
            self.assertEqual(mara_starts[heroic_id], MARA_STARTS[normal_id], heroic_id)
        self.assertTrue({26, 272, 273}.isdisjoint(mara_starts))
        # Sunken Temple: the heroic Weaver (1196) completes 343, the heroic Shade (1199) 342; the other six (the wing's
        # Atal'alarion 1200 included) end nothing. Both normal entries and both heroic entries start at the zone-in
        # (entry 28 gets a start row from `lfg_override(28, position=...)`, 341 declares its own).
        self.assertEqual({r["entry"]: r["lastEncounterDungeon"] for r in dsl["instance_encounters"]
                          if lfg_dungeons.NORMAL_ENTRY_KEY in r and r["entry"] in ST_HEROIC},
                         {h: ST_HEROIC_ENDS.get(h, 0) for h in ST_HEROIC})
        sunk_starts = {t["dungeonId"]: (t["position_x"], t["position_y"], t["position_z"], t["orientation"])
                     for t in dsl["lfg_dungeon_templates"]}
        for dungeon_id in (28, 341, 342, 343):
            self.assertEqual(sunk_starts[dungeon_id], SUNK_START, dungeon_id)
        dm_starts = {t["dungeonId"]: (t["position_x"], t["position_y"], t["position_z"], t["orientation"])
                     for t in dsl["lfg_dungeon_templates"]}
        for heroic_id, normal_id in ((329, 34), (330, 36), (331, 38)):
            self.assertEqual(dm_starts[heroic_id], DM_STARTS[normal_id][1:], heroic_id)
        self.assertTrue({34, 36, 38}.isdisjoint(dm_starts))
        stock_rows = {int(r["ID"]): r for r in dbcfile.read_dbc(dungeons_file, dbcfmt.LFGDUNGEONS)}
        self.assertEqual(int(stock_rows[12]["Faction"]), 1)
        rows_by_id = {r["ID"]: r for r in dsl["lfg_dungeons"]}
        self.assertEqual((int(rows_by_id[12]["Faction"]), int(rows_by_id[328]["Faction"])), (-1, -1))
        for column in ("Name_Lang_enUS", "MapID", "TypeID", "Group_Id", "Flags", "MinLevel", "MaxLevel",
                       "TextureFilename"):
            self.assertEqual(rows_by_id[12][column], stock_rows[12][column], column)  # only the faction moves
        self.assertNotIn(328, {t["dungeonId"] for t in dsl["lfg_dungeon_templates"]})  # entry 12 has no start row
        # row 44: a dungeon entry (Flags 3, levels 55-65), the rest of the stock row kept; row 307 copies it
        edited = next(r for r in dsl["lfg_dungeons"] if r["ID"] == 44)
        stock_44 = next(r for r in dbcfile.read_dbc(dungeons_file, dbcfmt.LFGDUNGEONS) if r["ID"] == 44)
        self.assertEqual(
            (edited["TypeID"], edited["Group_Id"], edited["Flags"], edited["MinLevel"], edited["MaxLevel"]),
            (1, 1, 3, 55, 65),
        )
        for column in ("MapID", "Difficulty", "TextureFilename", "ExpansionLevel", "Target_Level", "Name_Lang_enUS"):
            self.assertEqual(edited[column], stock_44[column], column)
        heroic_307 = next(r for r in dsl["lfg_dungeons"] if r["ID"] == 307)
        self.assertEqual((heroic_307["Flags"], heroic_307["Difficulty"], heroic_307["TypeID"], heroic_307["MinLevel"],
                          heroic_307["MaxLevel"]), (3, 1, 5, 60, 62))
        # the start point: 44 gets the declared one (short of the Dragonspire Hall trigger); 306 and 307 copy theirs
        positions = {t["dungeonId"]: (t["position_x"], t["position_y"], t["position_z"], t["orientation"])
                     for t in dsl["lfg_dungeon_templates"]}
        self.assertEqual(positions[44], (98.25, -300.75, 63.1, 4.94))
        self.assertEqual(positions[307], positions[44])
        self.assertEqual(positions[306], (78.5083, -225.044, 49.839, 5.1))
        # the Blackrock Depths starts (handoff 3.8): the three moved or new ones, each copied by its heroic entry
        self.assertEqual(positions[308], (544.0, -181.3, -36.0, 5.18))
        self.assertEqual(positions[309], (607.2, -47.8, -59.8, 6.05))
        self.assertEqual(positions[276], (843.8, -167.8, -49.7, 4.64))
        self.assertEqual((positions[311], positions[312], positions[313]),
                         (positions[308], positions[309], positions[276]))
        self.assertEqual(positions[310], (458.32, 26.52, -70.67, 4.95))  # section 1 keeps the dungeon entrance
        # Gnomeregan: 320 starts at the Train Depot landing; 321 copies the stock start of 14, 322 copies 320's
        self.assertEqual(positions[320], (-736.51, 2.71, -249.99, 3.14))
        self.assertEqual(positions[321], (-332.22, -2.28, -150.86, 2.77))
        self.assertEqual(positions[322], positions[320])
        # Uldaman: 323 and 324 start at the back door and the West Temple Door; 325 copies the stock start of 22
        self.assertEqual(positions[323], (-214.02, 383.61, -38.77, 0.5))
        self.assertEqual(positions[324], (50.04, 247.25, -26.52, 0.2))
        self.assertEqual(positions[325], (-226.8, 49.09, -46.03, 1.39))
        self.assertEqual((positions[326], positions[327]), (positions[323], positions[324]))
        # Wailing Caverns: 332 starts at the Winding Chasm landing; entry 1 keeps the areatrigger fallback (no row)
        self.assertEqual(positions[332], (-118.1, -73.1, -68.1, 4.94))
        self.assertNotIn(1, {t["dungeonId"] for t in dsl["lfg_dungeon_templates"]})
        self.assertEqual(positions[334], positions[332])  # the heroic Winding Chasm copies its normal start
        self.assertNotIn(333, {t["dungeonId"] for t in dsl["lfg_dungeon_templates"]})  # entry 1 has no start row
        # Scarlet Monastery: each heroic entry copies the stock start of its normal entry
        for heroic, normal in ((314, 18), (315, 165), (316, 163), (317, 164)):
            self.assertEqual(positions[heroic], SM_STARTS[normal], heroic)
        self.assertGreater(((98.25 - 102.43) ** 2 + (-300.75 + 319.17) ** 2 + (63.1 - 65.4635) ** 2) ** 0.5, 10 + 5)
        # Random 260's shape: Difficulty 1, Flags 3; our window and expansion.
        random = next(r for r in dsl["lfg_dungeons"] if r["ID"] == 300)
        self.assertEqual((random["Flags"], random["ExpansionLevel"], random["MinLevel"], random["MaxLevel"]),
                         (3, 0, 60, 62))
        # The merged client files: Classic Heroic lists right above Classic Dungeons.
        base = dbcfile.read_dbc(groups_file, dbcfmt.LFGDUNGEONGROUP)
        merged = {r["ID"]: r for r in base}
        merged.update(lfg_dungeons.client_group_rows(dsl["lfg_groups"]))
        blob = dbcfile.pack_client_dbc(dbcfmt.LFGDUNGEONGROUP, list(merged.values()), base)
        order = [r["ID"] for r in scope.read_dbc_bytes(blob, dbcfmt.LFGDUNGEONGROUP)]
        self.assertEqual(order[:7], [5, 4, 3, 2, 12, 1, 9])
        base = dbcfile.read_dbc(dungeons_file, dbcfmt.LFGDUNGEONS)
        merged = {r["ID"]: r for r in base}
        merged.update(lfg_dungeons.client_dungeon_rows(dsl["lfg_dungeons"]))
        blob = dbcfile.pack_client_dbc(dbcfmt.LFGDUNGEONS, list(merged.values()), base)
        back = {r["ID"]: r for r in scope.read_dbc_bytes(blob, dbcfmt.LFGDUNGEONS)}
        self.assertEqual(back[301]["TextureFilename"], back[6]["TextureFilename"])
        self.assertEqual(back[300]["Name_Lang_enUS"], "Random Classic Heroic")
        # forty-four new ids (300-343); the edited stock rows 44 and 12 replace theirs (272's
        # `last_encounter` edit and 28's start edit write no LFGDungeons row)
        self.assertEqual(len(back), len(base) + 44)
        self.assertEqual(int(back[12]["Faction"]), -1)
        self.assertEqual((back[44]["TypeID"], back[44]["Group_Id"], back[44]["Flags"]), (1, 1, 3))


if __name__ == "__main__":
    unittest.main()
