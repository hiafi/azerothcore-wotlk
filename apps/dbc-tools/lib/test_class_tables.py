"""
The class tables of a new player class (Classless Hero HC1): lib/dsl/classes.py (new_chr_class, char_base_info,
skill_race_class_info, override_skill_race_class_info, char_start_outfit, gt_class_rows), lib/class_tables.py (client
rows and the stock-file checks), lib/gt_class_rows.py (the game table class slots and the patch-Y half) and the dbcfmt
layouts.

Most tests declare a FIXTURE class 10 in test source only. `HeroGtTemplateTest` loads the real Hero declaration
(`source/world/hero_class.py`, Classless Hero HC11 ruling 89C) and checks its game table rows. The tests that need
the stock files (var/extractors/dbc/, copied from the worldserver's DBC directory) are skipped when they are
missing; the rest run on fixture rows.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_class_tables.py
"""

from __future__ import annotations

import ast
import re
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import generate  # noqa: E402,F401  (the module generate.py wires the tables through must import)
import patch_gt_tables  # noqa: E402
from lib import (  # noqa: E402
    class_tables, dbcfile, dbcfmt, drop_guard, gt_class_rows, gt_dbc, replay_diff, scope, source, spell_tables, state,
)
from lib.dsl import registry  # noqa: E402
from lib.table_testkit import codestyle_sql, index_for, load_dsl, read_back, render, spec_for  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
DBC_DIR = state.BASE_DBC_DIR
HEAD = (
    "from lib.dsl.classes import (\n"
    "    new_chr_class, char_base_info, skill_race_class_info, override_skill_race_class_info, char_start_outfit,\n"
    "    gt_class_rows,\n"
    ")\n"
)


def _have(*tables: dbcfmt.DbcTable) -> bool:
    return all((DBC_DIR / t.dbc_filename).is_file() for t in tables)


# --- fixture stock data -------------------------------------------------------------------------------------------

def _chr_row(class_id: int, name: str, token: str, family: int, power: int = 0) -> dict:
    row = dbcfile.empty_row(dbcfmt.CHRCLASSES_CLIENT)
    row.update(ID=class_id, DisplayPower=power, PetNameToken="PET", Name_Lang_enUS=name, Name_Lang_Mask=16712191,
               Name_Female_Lang_Mask=16712172, Name_Male_Lang_Mask=16712172, Filename=token, SpellClassSet=family,
               Flags=2)
    return row


STOCK_CLASSES = {1: _chr_row(1, "Warrior", "WARRIOR", 4, 1), 2: _chr_row(2, "Paladin", "PALADIN", 10),
                 11: _chr_row(11, "Druid", "DRUID", 7)}


def _srci_row(row_id: int, skill: int, race_mask: int, class_mask: int, flags: int = 1040) -> dict:
    row = dbcfile.empty_row(dbcfmt.SKILLRACECLASSINFO)
    row.update(ID=row_id, SkillID=skill, RaceMask=race_mask, ClassMask=class_mask, Flags=flags)
    return row


# 57 and 876 are the real stock rows (read signed, so 0xFFFFFFFF is -1): 57 Frost for mages with the every-race mask,
# 876 a skill for every class; 107 is invented, an "any class" row (mask 0).
STOCK_SRCI = {57: _srci_row(57, 6, -1, 128), 876: _srci_row(876, 759, 1023, -1, 0), 107: _srci_row(107, 26, 0, 0)}


def _outfit_row(row_id: int, race: int, class_id: int, sex: int, items: list[tuple[int, int, int]]) -> dict:
    row = dbcfile.empty_row(dbcfmt.CHARSTARTOUTFIT)
    row.update(ID=row_id, RaceID=race, ClassID=class_id, SexID=sex)
    items = items + [(-1, -1, -1)] * (24 - len(items))
    for slot, (item, display, inventory) in enumerate(items, start=1):
        row[f"ItemID_{slot}"], row[f"DisplayItemID_{slot}"], row[f"InventoryType_{slot}"] = item, display, inventory
    return row


STOCK_OUTFITS = {
    300: _outfit_row(300, 1, 2, 0, [(45, 9891, 4), (2361, 9300, 13), (6948, 6418, 0)]),
    301: _outfit_row(301, 1, 2, 1, [(45, 9891, 4), (2361, 9300, 13)]),
}
STOCK_ITEMS = {45: {"DisplayInfoID": 9891, "InventoryType": 4}, 6948: {"DisplayInfoID": 6418, "InventoryType": 0}}
STOCK_BASE_INFO = {(1, 1): {"RaceID": 1, "ClassID": 1}, (1, 2): {"RaceID": 1, "ClassID": 2}}


def _gt_fixture() -> dict[str, dict[int, float]]:
    """Every store, classes 1-11: the value of class c at position p is c + p / 1000, class 10 a 0.5 placeholder."""
    out = {}
    for store in gt_class_rows.STORES:
        rows = {}
        for class_id in range(1, gt_class_rows.MAX_CLASS_SLOT + 1):
            for position in gt_class_rows.positions(store):
                value = 0.5 if class_id == 10 else round(class_id + position / 1000, 3)
                rows[gt_class_rows.row_id(store, class_id, position)] = value
        out[store.short] = rows
    return out


GT = _gt_fixture()


def _bundle(**overrides) -> dict:
    return spell_tables.dsl_live_data(
        {}, {}, chrclasses_rows=STOCK_CLASSES, skillraceclassinfo_rows=STOCK_SRCI, charstartoutfit_rows=STOCK_OUTFITS,
        item_dbc_rows=STOCK_ITEMS, gt_rows=GT, **overrides,
    )


def _load(text: str, bundle: dict | None = None) -> dict:
    return load_dsl(HEAD + text, ids_cfg=IDS, live_data=_bundle() if bundle is None else bundle)


HERO = (
    'new_chr_class(10, "Hero", "HERO", spell_class_set=16)\n'
    "char_base_info(range(1, 4), 10)\n"
    "skill_race_class_info(2000, skill=44, class_mask=512)\n"
    "override_skill_race_class_info(57, add_class=10)\n"
    "char_start_outfit(1000, race=1, class_id=10, sex=0, template=(1, 2, 0))\n"
    "char_start_outfit(1001, race=1, class_id=10, sex=1, items=[45, (90001, 70001, 17)])\n"
    "gt_class_rows(10, template=2, melee_crit_base=0.05, regen_mp_per_spt={60: 0.0066},\n"
    "              class_rating_scalar=1.0, spell_crit=lambda level, value: round(value * 2, 4))\n"
)


# --- layouts ------------------------------------------------------------------------------------------------------

class LayoutTest(unittest.TestCase):
    def test_the_fmts_are_dbcfmt_h(self):
        text = (TOOL_ROOT.parents[1] / "src" / "server" / "shared" / "DataStores" / "DBCfmt.h").read_text()
        # the server's leading 'd' is its sort field (our index 'n'); 'X' is an unused byte (our 'b')
        server = {"CharStartOutfitEntryfmt": dbcfmt.CHARSTARTOUTFIT, "SkillRaceClassInfofmt": dbcfmt.SKILLRACECLASSINFO}
        for name, table in server.items():
            fmt = re.search(rf'{name}\[\] = "([^"]+)"', text).group(1)
            self.assertEqual(fmt.replace("d", "n", 1).replace("X", "b"), table.fmt, name)
        self.assertNotIn("CharBaseInfo", text)  # the server never loads it

    def test_the_columns_are_the_base_create_table(self):
        for table in (dbcfmt.CHARSTARTOUTFIT, dbcfmt.SKILLRACECLASSINFO):
            created = spell_tables.sql_dump.parse_create_table_columns(
                spell_tables.trainer_state.BASE_SQL_DIR / f"{table.sql_table}.sql", table.sql_table,
            )
            self.assertEqual(tuple(created), table.columns, table.name)

    def test_the_record_sizes_are_the_files(self):
        self.assertEqual(dbcfile.record_size(dbcfmt.CHARSTARTOUTFIT), 296)
        self.assertEqual(len(dbcfmt.CHARSTARTOUTFIT.fmt), 77)
        self.assertEqual(dbcfile.record_size(dbcfmt.SKILLRACECLASSINFO), 32)
        self.assertEqual(dbcfile.record_size(dbcfmt.CHARBASEINFO), 2)
        self.assertEqual(len(dbcfmt.CHARBASEINFO.fmt), 2)

    def test_char_base_info_is_keyed_by_the_pair_and_has_no_index(self):
        table = dbcfmt.CHARBASEINFO
        self.assertFalse(table.has_index)
        self.assertEqual(table.row_key({"RaceID": 3, "ClassID": 10}), (3, 10))
        with self.assertRaises(ValueError):
            table.index_column  # noqa: B018
        with self.assertRaises(ValueError):
            dbcfmt.DbcTable("X", "X.dbc", "x", "bb", ("a", "b"))  # no 'n' and no key_columns
        self.assertEqual(dbcfmt.CHARSTARTOUTFIT.row_key({"ID": 7}), 7)

    def test_a_row_round_trips_through_each_table(self):
        samples = {
            dbcfmt.CHARBASEINFO: [{"RaceID": 1, "ClassID": 10}, {"RaceID": 2, "ClassID": 10}],
            dbcfmt.CHARSTARTOUTFIT: [STOCK_OUTFITS[300]],
            dbcfmt.SKILLRACECLASSINFO: list(STOCK_SRCI.values()),
        }
        for table, rows in samples.items():
            with self.subTest(table=table.name), tempfile.TemporaryDirectory() as d:
                path = Path(d) / table.dbc_filename
                path.write_bytes(dbcfile.pack_client_dbc(table, rows, rows))
                back = dbcfile.read_dbc(path, table)
                self.assertEqual(sorted(back, key=table.row_key) if table.name == "CharBaseInfo" else back, rows
                                 if table.name != "SkillRaceClassInfo" else rows)

    def test_the_signed_outfit_columns_round_trip_minus_one(self):
        row = STOCK_OUTFITS[301]
        self.assertEqual(row["ItemID_24"], -1)
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "CharStartOutfit.dbc"
            path.write_bytes(dbcfile.pack_client_dbc(dbcfmt.CHARSTARTOUTFIT, [row], [row]))
            (back,) = dbcfile.read_dbc(path, dbcfmt.CHARSTARTOUTFIT)
        self.assertEqual((back["ItemID_24"], back["DisplayItemID_24"], back["InventoryType_24"]), (-1, -1, -1))


@unittest.skipUnless(
    _have(dbcfmt.CHARBASEINFO, dbcfmt.CHARSTARTOUTFIT, dbcfmt.SKILLRACECLASSINFO, dbcfmt.CHRCLASSES),
    "the stock class tables are not extracted into var/extractors/dbc/",
)
class StockFileTest(unittest.TestCase):
    def test_each_new_table_repacks_its_stock_file_byte_identical(self):
        for table in (dbcfmt.CHARBASEINFO, dbcfmt.CHARSTARTOUTFIT, dbcfmt.SKILLRACECLASSINFO, dbcfmt.CHRCLASSES_CLIENT):
            with self.subTest(table=table.name):
                path = DBC_DIR / table.dbc_filename
                rows = dbcfile.read_dbc(path, table)
                self.assertEqual(dbcfile.pack_client_dbc(table, rows, rows), path.read_bytes())

    def test_the_server_chrclasses_layout_would_corrupt_the_file(self):
        # PetNameToken is a string offset in the client file: read as an int the repack drops "PET" and "DEMON"
        path = DBC_DIR / "ChrClasses.dbc"
        rows = dbcfile.read_dbc(path, dbcfmt.CHRCLASSES)
        self.assertNotEqual(dbcfile.pack_client_dbc(dbcfmt.CHRCLASSES, rows, rows), path.read_bytes())
        tokens = {r["ID"]: r["PetNameToken"] for r in dbcfile.read_dbc(path, dbcfmt.CHRCLASSES_CLIENT)}
        self.assertEqual((tokens[1], tokens[9]), ("PET", "DEMON"))

    def test_the_stock_masks_read_signed_and_the_overrides_keep_them(self):
        stock = {r["ID"]: r for r in dbcfile.read_dbc(DBC_DIR / "SkillRaceClassInfo.dbc", dbcfmt.SKILLRACECLASSINFO)}
        self.assertEqual((stock[57]["SkillID"], stock[57]["RaceMask"], stock[57]["ClassMask"]), (6, -1, 128))
        self.assertEqual(stock[876]["ClassMask"], -1)
        bundle = spell_tables.dsl_live_data({}, {}, skillraceclassinfo_rows=stock)
        dsl = _load("override_skill_race_class_info(57, add_class=10)\n"
                    "override_skill_race_class_info(876, add_class=10)\n", bundle)
        over57, over876 = dsl["skill_race_class_infos"]
        self.assertEqual({k: over57[k] for k in ("SkillID", "RaceMask", "ClassMask")}, {"SkillID": 6, "RaceMask": -1,
                                                                                        "ClassMask": 128 | 512})
        self.assertEqual((over876["RaceMask"], over876["ClassMask"]), (1023, -1))  # already every class
        # the client half carries the same row, and both survive the SQL overlay and the file
        client = class_tables.skill_race_class_client_rows(dsl["skill_race_class_infos"])
        self.assertEqual(client[57]["RaceMask"], -1)
        table = dbcfmt.SKILLRACECLASSINFO
        stock_rows = dbcfile.read_dbc(DBC_DIR / table.dbc_filename, table)
        packed = dbcfile.pack_client_dbc(table, dbcfile.merge_client_rows(table, stock_rows, client), stock_rows)
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / table.dbc_filename
            path.write_bytes(packed)
            back = {r["ID"]: r for r in dbcfile.read_dbc(path, table)}
        self.assertEqual((back[57]["RaceMask"], back[57]["ClassMask"]), (-1, 128 | 512))
        self.assertEqual(back[876], stock[876])
        sql = render("skillraceclassinfo_dbc", index_for("skillraceclassinfo_dbc", []), dsl["skill_race_class_infos"])
        self.assertIn("(57, 6, -1, 640,", sql)

    def test_a_declared_class_gets_its_pet_token_in_the_patched_file(self):
        table = dbcfmt.CHRCLASSES_CLIENT
        stock = dbcfile.read_dbc(DBC_DIR / table.dbc_filename, table)
        for token, expected in (("DEMON", "DEMON"), ("", ""), ("PET", "PET")):
            dsl = _load(f'new_chr_class(10, "Hero", "HERO", spell_class_set=16, pet_name_token="{token}")\n')
            declared = class_tables.chr_class_client_rows(dsl["chr_classes"])
            packed = dbcfile.pack_client_dbc(table, dbcfile.merge_client_rows(table, stock, declared), stock)
            with tempfile.TemporaryDirectory() as d:
                path = Path(d) / table.dbc_filename
                path.write_bytes(packed)
                back = {r["ID"]: r for r in dbcfile.read_dbc(path, table)}
            self.assertEqual(back[10]["PetNameToken"], expected)
            self.assertEqual(back[10]["Filename"], "HERO")
            for row in stock:  # every stock class keeps its token and its other strings
                self.assertEqual(back[row["ID"]], row)

    def test_the_stock_facts_the_blocks_rely_on(self):
        outfits = dbcfile.read_dbc(DBC_DIR / "CharStartOutfit.dbc", dbcfmt.CHARSTARTOUTFIT)
        self.assertLess(max(r["ID"] for r in outfits), IDS["charstartoutfit"]["start"])
        self.assertEqual({r["ClassID"] for r in outfits}, {1, 2, 3, 4, 5, 6, 7, 8, 9, 11})  # no class 10
        skills = dbcfile.read_dbc(DBC_DIR / "SkillRaceClassInfo.dbc", dbcfmt.SKILLRACECLASSINFO)
        self.assertLess(max(r["ID"] for r in skills), IDS["skillraceclassinfo"]["start"])
        classes = {r["ID"] for r in dbcfile.read_dbc(DBC_DIR / "ChrClasses.dbc", dbcfmt.CHRCLASSES)}
        self.assertEqual(classes, {1, 2, 3, 4, 5, 6, 7, 8, 9, 11})
        self.assertEqual((IDS["chrclass"]["start"], IDS["chrclass"]["end"]), (10, 10))
        base = dbcfile.read_dbc(DBC_DIR / "CharBaseInfo.dbc", dbcfmt.CHARBASEINFO)
        self.assertNotIn(10, {r["ClassID"] for r in base})

    def test_a_declared_row_is_appended_and_a_stock_row_keeps_its_place(self):
        table = dbcfmt.SKILLRACECLASSINFO
        stock = dbcfile.read_dbc(DBC_DIR / table.dbc_filename, table)
        override = dict(stock[5], ClassMask=stock[5]["ClassMask"] | 512)
        new = _srci_row(2000, 43, 0, 512)
        merged = dbcfile.merge_client_rows(table, stock, {2000: new, override["ID"]: override})
        packed = dbcfile.pack_client_dbc(table, merged, stock)
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / table.dbc_filename
            path.write_bytes(packed)
            back = dbcfile.read_dbc(path, table)
        self.assertEqual([r["ID"] for r in back], [r["ID"] for r in stock] + [2000])
        self.assertEqual(back[5], override)
        self.assertEqual(back[:5] + back[6:-1], stock[:5] + stock[6:])


# --- the DSL ------------------------------------------------------------------------------------------------------

class NewChrClassTest(unittest.TestCase):
    def test_the_row_is_a_full_row_flagged_for_the_client(self):
        (row,) = _load('new_chr_class(10, "Hero", "HERO", spell_class_set=16)\n')["chr_classes"]
        self.assertEqual(tuple(c for c in row if not c.startswith("_") and c != "id"), dbcfmt.CHRCLASSES.columns)
        self.assertEqual((row["ID"], row["Name_Lang_enUS"], row["Filename"]), (10, "Hero", "HERO"))
        self.assertEqual((row["DisplayPower"], row["SpellClassSet"], row["CinematicSequenceID"]), (0, 16, 0))
        self.assertEqual((row["Required_Expansion"], row["Flags"], row["PetNameToken"]), (0, 2, 0))  # server column: 0
        self.assertEqual(row["_pet_name_token"], "PET")  # the client's string
        self.assertEqual(row["Name_Lang_Mask"], 16712191)
        self.assertTrue(row["_client"])
        client = class_tables.chr_class_client_rows([row])[10]
        self.assertEqual(client["PetNameToken"], "PET")
        self.assertEqual(list(client), list(dbcfmt.CHRCLASSES_CLIENT.columns))

    def test_the_columns_can_be_set(self):
        text = ('new_chr_class(10, "Hero", "HERO", power_type=1, spell_class_set=16, flags=58, cinematic=165,\n'
                '              required_expansion=2, pet_name_token="DEMON", field01=9)\n')
        (row,) = _load(text)["chr_classes"]
        self.assertEqual((row["DisplayPower"], row["Flags"], row["CinematicSequenceID"], row["Required_Expansion"],
                          row["PetNameToken"], row["_pet_name_token"], row["Field01"]), (1, 58, 165, 2, 0, "DEMON", 9))

    def test_a_chr_class_override_stays_server_only(self):
        dsl = _load("from lib.dsl.registry import chr_class\nchr_class(1, CinematicSequenceID=0)\n")
        self.assertEqual(class_tables.chr_class_client_rows(dsl["chr_classes"]), {})
        dsl = _load('chr_class_ = None\nnew_chr_class(10, "Hero", "HERO", spell_class_set=16)\n')
        self.assertEqual(list(class_tables.chr_class_client_rows(dsl["chr_classes"])), [10])

    def test_errors(self):
        for text, error in (
            ('new_chr_class(12, "Hero", "HERO", spell_class_set=16)\n', "outside source/ids.yaml's chrclass"),
            ('new_chr_class(11, "Hero", "HERO", spell_class_set=16)\n', "outside source/ids.yaml's chrclass"),
            ('new_chr_class(10, "Hero", "hero", spell_class_set=16)\n', "upper case token"),
            ('new_chr_class(10, "", "HERO", spell_class_set=16)\n', "one-line string"),
            ('new_chr_class(10, "Hero", "HERO", spell_class_set=-1)\n', "spell_class_set"),
            ('new_chr_class(10, "Hero", "HERO", spell_class_set=16)\n'
             'new_chr_class(10, "Hero2", "HEROTWO", spell_class_set=16)\n', "declared twice"),
        ):
            with self.subTest(text=text), self.assertRaisesRegex(Exception, error):
                _load(text)

    def test_a_block_is_required(self):
        with self.assertRaisesRegex(ValueError, "needs source/ids.yaml's `chrclass` block"):
            load_dsl(HEAD + 'new_chr_class(10, "Hero", "HERO", spell_class_set=16)\n', ids_cfg={})

    def test_a_bare_call_outside_a_load_raises(self):
        from lib.dsl import classes  # noqa: PLC0415

        with self.assertRaises(RuntimeError):
            classes.new_chr_class(10, "Hero", "HERO", spell_class_set=16)


class CharBaseInfoTest(unittest.TestCase):
    def test_rows_per_race(self):
        rows = _load("char_base_info([1, 3], 10)\nchar_base_info(8, 10)\n")["char_base_infos"]
        self.assertEqual([(r["RaceID"], r["ClassID"]) for r in rows], [(1, 10), (3, 10), (8, 10)])
        self.assertEqual({r["id"] for r in rows}, {"1:10", "3:10", "8:10"})
        self.assertEqual(set(class_tables.char_base_info_client_rows(rows)), {(1, 10), (3, 10), (8, 10)})

    def test_errors(self):
        for text, error in (
            ("char_base_info([], 10)\n", "no race given"),
            ("char_base_info(0, 10)\n", "race 0 must be an int"),
            ("char_base_info(1, 32)\n", "class 32 must be an int"),
            ("char_base_info(1.5, 10)\n", "race"),
            ("char_base_info(1, 10)\nchar_base_info(1, 10)\n", "declared twice"),
        ):
            with self.subTest(text=text), self.assertRaisesRegex(Exception, error):
                _load(text)


class SkillRaceClassInfoTest(unittest.TestCase):
    def test_a_new_row(self):
        (row,) = _load("skill_race_class_info(2000, skill=44, class_mask=512, tier=3, flags=1040)\n")[
            "skill_race_class_infos"]
        self.assertEqual(tuple(c for c in row if not c.startswith("_") and c != "id"),
                         dbcfmt.SKILLRACECLASSINFO.columns)
        self.assertEqual((row["ID"], row["SkillID"], row["ClassMask"], row["RaceMask"], row["SkillTierID"],
                          row["Flags"]), (2000, 44, 512, 0, 3, 1040))
        self.assertNotIn("_override", row)

    def test_an_override_adds_the_class_bit_and_keeps_the_rest(self):
        dsl = _load("override_skill_race_class_info(57, add_class=10)\n"
                    "override_skill_race_class_info(107, add_class=10)\n"
                    "override_skill_race_class_info(876, add_class=10)\n")
        merged, anyclass, every = dsl["skill_race_class_infos"]
        self.assertEqual(merged["ClassMask"], 128 | 512)
        self.assertEqual({k: v for k, v in merged.items() if k not in ("ClassMask", "id", "_override")},
                         {k: v for k, v in STOCK_SRCI[57].items() if k != "ClassMask"})
        self.assertEqual(merged["RaceMask"], -1)  # the stock mask, 0xFFFFFFFF, stays on both halves
        self.assertEqual(anyclass["ClassMask"], 0)  # "any class" already includes class 10
        self.assertEqual(every["ClassMask"], -1)  # so does every bit
        self.assertTrue(merged["_override"])

    def test_an_override_can_change_the_named_columns(self):
        (row,) = _load("override_skill_race_class_info(57, race_mask=0, min_level=5)\n")["skill_race_class_infos"]
        self.assertEqual((row["RaceMask"], row["MinLevel"], row["ClassMask"]), (0, 5, 128))

    def test_a_mask_of_every_bit_is_stored_as_minus_one(self):
        rows = _load("skill_race_class_info(2000, skill=44, class_mask=512, race_mask=0xFFFFFFFF)\n"
                     "skill_race_class_info(2001, skill=44, class_mask=-1, race_mask=-1)\n")["skill_race_class_infos"]
        self.assertEqual([(r["RaceMask"], r["ClassMask"]) for r in rows], [(-1, 512), (-1, -1)])

    def test_errors(self):
        for text, error in (
            ("skill_race_class_info(2000, skill=44, class_mask=512, race_mask=1 << 32)\n", "32-bit mask"),
            ("skill_race_class_info(2000, skill=44, class_mask=-(1 << 31) - 1)\n", "32-bit mask"),
            ("skill_race_class_info(57, skill=44, class_mask=512)\n", "outside source/ids.yaml's skillraceclassinfo"),
            ("skill_race_class_info(2000, skill=0, class_mask=512)\n", "positive SkillLine id"),
            ("skill_race_class_info(2000, skill=44, class_mask=1.5)\n", "ClassMask"),
            ("skill_race_class_info(2000, skill=44, class_mask=512)\n"
             "skill_race_class_info(2000, skill=45, class_mask=512)\n", "declared twice"),
            ("override_skill_race_class_info(58, add_class=10)\n", "no stock SkillRaceClassInfo row 58"),
            ("override_skill_race_class_info(57, Skill=1)\n", "no such column"),
            ("override_skill_race_class_info(57, add_class=40)\n", "add_class"),
        ):
            with self.subTest(text=text), self.assertRaisesRegex(Exception, error):
                _load(text)

    def test_a_missing_stock_index_stops_with_the_error_generate_prints(self):
        bundle = spell_tables.dsl_live_data({}, {}, skillraceclassinfo_rows={})
        with self.assertRaisesRegex(registry.MissingStockFileError, "SkillRaceClassInfo.dbc is missing"):
            _load("override_skill_race_class_info(57, add_class=10)\n", bundle)
        with self.assertRaisesRegex(RuntimeError, "needs the live skillraceclassinfo rows"):
            _load("override_skill_race_class_info(57, add_class=10)\n", spell_tables.dsl_live_data({}, {}))


class CharStartOutfitTest(unittest.TestCase):
    def test_a_template_copy_keeps_the_items_and_the_unused_minus_ones(self):
        (row,) = _load("char_start_outfit(1000, race=2, class_id=10, sex=0, template=(1, 2, 0))\n")[
            "char_start_outfits"]
        self.assertEqual(tuple(c for c in row if c != "id"), dbcfmt.CHARSTARTOUTFIT.columns)
        self.assertEqual((row["ID"], row["RaceID"], row["ClassID"], row["SexID"], row["OutfitID"]), (1000, 2, 10, 0, 0))
        self.assertEqual([row[f"ItemID_{i}"] for i in (1, 2, 3, 4)], [45, 2361, 6948, -1])
        self.assertEqual([row[f"DisplayItemID_{i}"] for i in (1, 2, 3)], [9891, 9300, 6418])
        self.assertEqual([row[f"InventoryType_{i}"] for i in (1, 2, 3, 4)], [4, 13, 0, -1])
        self.assertEqual(row["ItemID_24"], -1)

    def test_bare_ids_resolve_from_the_stock_item_table_and_triples_are_taken_as_given(self):
        (row,) = _load("char_start_outfit(1001, race=1, class_id=10, sex=1, items=[45, (90001, 70001, 17)])\n")[
            "char_start_outfits"]
        self.assertEqual([row[f"ItemID_{i}"] for i in (1, 2, 3)], [45, 90001, -1])
        self.assertEqual([row[f"DisplayItemID_{i}"] for i in (1, 2, 3)], [9891, 70001, -1])
        self.assertEqual([row[f"InventoryType_{i}"] for i in (1, 2, 3)], [4, 17, -1])

    def test_items_replace_the_template_list(self):
        (row,) = _load("char_start_outfit(1000, race=1, class_id=10, sex=0, template=(1, 2, 0), items=[6948])\n")[
            "char_start_outfits"]
        self.assertEqual([row[f"ItemID_{i}"] for i in (1, 2)], [6948, -1])

    def test_errors(self):
        for text, error in (
            ("char_start_outfit(1000, race=1, class_id=10, sex=0)\n", "give template"),
            ("char_start_outfit(1000, race=1, class_id=10, sex=2, items=[45])\n", "sex 2 must be 0"),
            ("char_start_outfit(300, race=1, class_id=10, sex=0, items=[45])\n",
             "outside source/ids.yaml's charstartoutfit"),
            ("char_start_outfit(1000, race=1, class_id=10, sex=0, template=(9, 9, 0))\n", "no stock outfit"),
            ("char_start_outfit(1000, race=1, class_id=10, sex=0, items=[99999])\n", "not in the stock Item.dbc"),
            ("char_start_outfit(1000, race=1, class_id=10, sex=0, items=[(1, 2)])\n", "must be an item id or"),
            ("char_start_outfit(1000, race=1, class_id=10, sex=0, items=[(1, 2, 3)] * 25)\n", "at most 24"),
            ("char_start_outfit(1000, race=1, class_id=10, sex=0, items=[45])\n"
             "char_start_outfit(1001, race=1, class_id=10, sex=0, items=[45])\n", "already covers"),
            ("char_start_outfit(1000, race=1, class_id=10, sex=0, items=[45])\n"
             "char_start_outfit(1000, race=2, class_id=10, sex=0, items=[45])\n", "declared twice"),
        ):
            with self.subTest(text=text), self.assertRaisesRegex(Exception, error):
                _load(text)

    def test_a_missing_stock_index_stops_with_the_error_generate_prints(self):
        bundle = spell_tables.dsl_live_data({}, {}, charstartoutfit_rows={})
        with self.assertRaisesRegex(registry.MissingStockFileError, "CharStartOutfit.dbc is missing"):
            _load("char_start_outfit(1000, race=1, class_id=10, sex=0, template=(1, 2, 0))\n", bundle)


class GtClassRowsTest(unittest.TestCase):
    def _declared(self, text: str) -> dict:
        return _load(text)

    def test_a_pure_copy_declares_every_row_of_every_store(self):
        dsl = self._declared("gt_class_rows(10, template=2)\n")
        for store in gt_class_rows.STORES:
            rows = dsl[store.registry_key]
            expected = {gt_class_rows.row_id(store, 10, p): GT[store.short][gt_class_rows.row_id(store, 2, p)]
                        for p in gt_class_rows.positions(store)}
            self.assertEqual({r["ID"]: r["Data"] for r in rows}, expected, store.short)
            self.assertEqual({r["id"] for r in rows}, set(expected))
        counts = {s.short: len(dsl[s.registry_key]) for s in gt_class_rows.STORES}
        self.assertEqual(counts, {"melee_crit": 100, "melee_crit_base": 1, "spell_crit": 100, "spell_crit_base": 1,
                                  "regen_hp_per_spt": 100, "oct_regen_hp": 100, "regen_mp_per_spt": 100,
                                  "oct_regen_mp": 100, "class_rating_scalar": 32})
        self.assertEqual(dsl["gt_class_slots"], [{"id": 10, "ID": 10}])

    def test_the_row_ids_follow_the_servers_indexing(self):
        by = gt_class_rows.STORES_BY_SHORT
        self.assertEqual(gt_class_rows.row_id(by["melee_crit"], 10, 1), 900)  # (10 - 1) * 100 + 1 - 1
        self.assertEqual(gt_class_rows.row_id(by["melee_crit"], 10, 60), 959)  # the plan's row 959
        self.assertEqual(gt_class_rows.row_id(by["spell_crit_base"], 10), 9)  # class - 1
        self.assertEqual(gt_class_rows.row_id(by["class_rating_scalar"], 10, 0), 289)  # (10 - 1) * 32 + 0 + 1
        self.assertEqual(gt_class_rows.row_id(by["class_rating_scalar"], 10, 31), 320)
        self.assertEqual(gt_dbc.class_level_index(11, 100), 1099)

    def test_overrides_a_number_a_dict_a_callable(self):
        dsl = self._declared(
            "gt_class_rows(10, template=2, melee_crit_base=0.05, regen_mp_per_spt={60: 0.0066, 80: 0.0033},\n"
            "              spell_crit=lambda level, value: round(value + level, 3), class_rating_scalar=1.0)\n")
        self.assertEqual([r["Data"] for r in dsl["gt_melee_crit_base"]], [0.05])
        mp = {r["ID"]: r["Data"] for r in dsl["gt_regen_mp_per_spt"]}
        self.assertEqual((mp[959], mp[979], mp[900]), (0.0066, 0.0033, GT["regen_mp_per_spt"][100 + 0]))
        crit = {r["ID"]: r["Data"] for r in dsl["gt_spell_crit"]}
        self.assertEqual(crit[900], round(GT["spell_crit"][100] + 1, 3))
        self.assertEqual({r["Data"] for r in dsl["gt_class_rating_scalar"]}, {1.0})

    def test_template_per_store_stores_subset_and_the_class_slot_bookkeeping(self):
        dsl = self._declared("gt_class_rows(10, template={'default': 2, 'spell_crit': 8}, stores=['spell_crit', "
                             "'melee_crit'])\n")
        self.assertEqual(dsl["gt_spell_crit"][0]["Data"], GT["spell_crit"][700])
        self.assertEqual(dsl["gt_melee_crit"][0]["Data"], GT["melee_crit"][100])
        self.assertEqual(dsl["gt_regen_mp_per_spt"], [])

    def test_errors(self):
        for text, error in (
            ("gt_class_rows(10, template=2, melee_crit_base='x')\n", "not a number"),
            ("gt_class_rows(10, template=2, nonsense=1)\n", "no such store"),
            ("gt_class_rows(10, template=2, stores=['spell_crit'], melee_crit=1)\n", "outside stores="),
            ("gt_class_rows(10, template=2, melee_crit={101: 1})\n", "no position"),
            ("gt_class_rows(10, template=2, class_rating_scalar={32: 1})\n", "no position"),
            ("gt_class_rows(12, template=2)\n", "class slots 1-11"),
            ("gt_class_rows(10, template=12)\n", "outside the stock slots"),
            ("gt_class_rows(10, template={'spell_crit': 2})\n", "has no 'default'"),
            ("gt_class_rows(10, template=2)\ngt_class_rows(10, template=3)\n", "declared twice"),
            ("gt_class_rows(10, template=10, spell_crit=lambda p, v: v * 2)\n", "is the class itself"),
            ("gt_class_rows(10, template={'default': 2, 'spell_crit': 10})\n", "is the class itself"),
            ("gt_class_rows(10, template=2, stores=['spell_crit', 'spell_crit'])\n", "more than once"),
        ):
            with self.subTest(text=text), self.assertRaisesRegex(Exception, error):
                self._declared(text)

    def test_a_missing_stock_file_stops_with_the_error_generate_prints(self):
        bundle = spell_tables.dsl_live_data({}, {}, gt_rows={"melee_crit": GT["melee_crit"]})
        with self.assertRaisesRegex(registry.MissingStockFileError, "GtChanceToMeleeCritBase.dbc"):
            _load("gt_class_rows(10, template=2)\n", bundle)

    def test_float32_values_read_from_a_client_file_get_their_short_decimal(self):
        self.assertEqual(gt_class_rows.float32_short(struct.unpack("<f", struct.pack("<f", 0.002587))[0]), 0.002587)
        self.assertEqual(gt_class_rows.float32_short(0.0), 0.0)
        self.assertEqual(gt_class_rows.float32_short(1.0), 1.0)

    def test_the_server_stores_match_the_loaders(self):
        text = (TOOL_ROOT.parents[1] / "src" / "server" / "game" / "DataStores" / "DBCStores.cpp").read_text()
        for store in gt_class_rows.STORES:
            loaded = f'"{store.sql_table}"' in text
            commented = re.search(rf"^\s*//.*\"{store.sql_table}\"", text, re.M) is not None
            self.assertEqual(store.server, loaded and not commented, store.short)
        files = {store.dbc_file.lower() for store in gt_class_rows.STORES}
        for name in re.findall(r'"(gt\w+\.dbc)"', text):
            if not any(f'"{name}"' in line and line.lstrip().startswith("//") for line in text.splitlines()):
                self.assertIn(name.lower(), files | {"gtcombatratings.dbc", "gtnpcmanacostscaler.dbc",
                                                      "gtbarbershopcostbase.dbc"}, name)


# --- server SQL and client rows: the fixture class 10 dry run -----------------------------------------------------

LIVE_SLOT_10 = {store.short: [
    {"ID": gt_class_rows.row_id(store, 10, p), "Data": 0.5} for p in gt_class_rows.positions(store)
] for store in gt_class_rows.SERVER_STORES}


def _hero_gt_declaration() -> str:
    """The real `gt_class_rows(...)` call of source/world/hero_class.py, with the top-level assignments of the names
    it uses, as a fixture source (the rest of the file needs the stock DBCs)."""
    tree = ast.parse((TOOL_ROOT / "source" / "world" / "hero_class.py").read_text())
    calls = [node for node in tree.body if isinstance(node, ast.Expr) and isinstance(node.value, ast.Call)
             and getattr(node.value.func, "id", None) == "gt_class_rows"]
    assert len(calls) == 1, "hero_class.py must declare gt_class_rows once"
    used = {n.id for n in ast.walk(calls[0]) if isinstance(n, ast.Name)}
    assigns = [node for node in tree.body if isinstance(node, ast.Assign)
               and {n.id for t in node.targets for n in ast.walk(t) if isinstance(n, ast.Name)} & used]
    return "\n".join(ast.unparse(node) for node in assigns + calls) + "\n"


class HeroGtTemplateTest(unittest.TestCase):
    """The Hero's gt template (source/world/hero_class.py) over the fixture rows: HC11 ruling 89C puts the Rogue's
    melee crit rows in class 10's slot; spell crit, regen and the rating scalar stay as HC2 built them."""

    MANA_CLASSES = (2, 3, 5, 7, 8, 9, 11)

    @classmethod
    def setUpClass(cls):
        cls.dsl = _load(_hero_gt_declaration())
        cls.mana_mean = _load(f"gt_class_rows(10, template={cls.MANA_CLASSES})\n")

    def _rows(self, dsl: dict, short: str) -> dict[int, float]:
        return {r["ID"]: r["Data"] for r in dsl[gt_class_rows.STORES_BY_SHORT[short].registry_key]}

    def _class_rows(self, short: str, class_id: int) -> dict[int, float]:
        store = gt_class_rows.STORES_BY_SHORT[short]
        return {gt_class_rows.row_id(store, 10, p): GT[short][gt_class_rows.row_id(store, class_id, p)]
                for p in gt_class_rows.positions(store)}

    def test_melee_crit_and_its_base_are_the_rogues(self):
        self.assertEqual(self._rows(self.dsl, "melee_crit"), self._class_rows("melee_crit", 4))
        self.assertEqual(self._rows(self.dsl, "melee_crit_base"), self._class_rows("melee_crit_base", 4))

    def test_spell_crit_and_regen_stay_the_mana_class_mean_and_the_mages(self):
        for short in ("spell_crit", "spell_crit_base", "regen_hp_per_spt", "oct_regen_hp"):
            self.assertEqual(self._rows(self.dsl, short), self._rows(self.mana_mean, short), short)
        for short in ("regen_mp_per_spt", "oct_regen_mp"):
            self.assertEqual(self._rows(self.dsl, short), self._class_rows(short, 8), short)

    def test_the_rating_scalar_is_one_with_melee_haste_1_3_and_armor_penetration_1_1(self):
        store = gt_class_rows.STORES_BY_SHORT["class_rating_scalar"]
        expected = {gt_class_rows.row_id(store, 10, rating): {17: 1.3, 24: 1.1}.get(rating, 1.0)
                    for rating in gt_class_rows.positions(store)}
        self.assertEqual(self._rows(self.dsl, "class_rating_scalar"), expected)


class DryRunTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dsl = _load(HERO)
        cls.blocks = {}
        for table, key in (("chrclasses_dbc", "chr_classes"), ("skillraceclassinfo_dbc", "skill_race_class_infos"),
                           ("charstartoutfit_dbc", "char_start_outfits")):
            cls.blocks[table] = render(table, index_for(table, []), cls.dsl[key])
        for store in gt_class_rows.SERVER_STORES:
            cls.blocks[store.sql_table] = render(
                store.sql_table, index_for(store.sql_table, LIVE_SLOT_10[store.short]), cls.dsl[store.registry_key])

    def test_the_server_rows_are_written_for_every_table(self):
        self.assertIn("DELETE FROM `chrclasses_dbc` WHERE (`ID`) IN ((10));", self.blocks["chrclasses_dbc"])
        self.assertIn("'HERO'", self.blocks["chrclasses_dbc"])
        srci = self.blocks["skillraceclassinfo_dbc"]
        self.assertIn("(`ID`) IN ((57), (2000))", srci)
        self.assertEqual(len(re.findall(r"^\(\d+,", srci, re.M)), 2)
        outfit = self.blocks["charstartoutfit_dbc"]
        self.assertIn("(`ID`) IN ((1000), (1001))", outfit)
        self.assertEqual(len(re.findall(r"^\(\d+,", outfit, re.M)), 2)
        self.assertIn("-1", outfit)
        crit = self.blocks["gtchancetomeleecrit_dbc"]  # all 100 rows of the class differ from the 0.5 placeholder
        self.assertEqual(len(re.findall(r"^\(\d+,", crit, re.M)), 100)
        self.assertEqual(len(re.findall(r"^\(\d+,", self.blocks["gtchancetomeleecritbase_dbc"], re.M)), 1)
        self.assertEqual(len(re.findall(r"^\(\d+,", self.blocks["gtoctclasscombatratingscalar_dbc"], re.M)), 32)
        self.assertNotIn("gtoctregenmp_dbc", "".join(self.blocks))  # client-only: no SQL

    def test_the_declared_values_are_in_the_rows(self):
        mp = self.blocks["gtregenmpperspt_dbc"]
        self.assertIn("(959, 0.0066)", mp)
        self.assertIn("(9, 0.05)", self.blocks["gtchancetomeleecritbase_dbc"])
        self.assertIn("(289, 1.0)", self.blocks["gtoctclasscombatratingscalar_dbc"])

    def test_every_block_passes_the_real_sql_codestyle_check(self):
        done = codestyle_sql("\n\n".join(self.blocks.values()))
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertNotIn("❌", done.stdout)

    def test_a_rerun_over_the_read_back_rows_emits_nothing(self):
        for table, key in (("chrclasses_dbc", "chr_classes"), ("skillraceclassinfo_dbc", "skill_race_class_infos"),
                           ("charstartoutfit_dbc", "char_start_outfits")):
            with self.subTest(table=table):
                live = read_back(self.blocks[table], table, spec_for(table).columns)
                self.assertEqual(render(table, index_for(table, live), self.dsl[key]), "")
        for store in gt_class_rows.SERVER_STORES:
            with self.subTest(table=store.sql_table):
                live = read_back(self.blocks[store.sql_table], store.sql_table, gt_class_rows.SQL_COLUMNS)
                index = index_for(store.sql_table, live)
                self.assertEqual(render(store.sql_table, index, self.dsl[store.registry_key]), "")

    def test_a_dropped_declaration_is_pruned_but_a_base_row_is_left(self):
        from lib.table_testkit import generated_file  # noqa: PLC0415

        with generated_file(self.blocks["charstartoutfit_dbc"]):
            emitted = spell_tables.load_generated_table_rows("charstartoutfit_dbc", ("ID",))
        result = index_for("charstartoutfit_dbc", emitted, emitted=emitted).rows_to_prune(
            spec_for("charstartoutfit_dbc"), [])
        self.assertEqual(sorted(result.keys), [(1000.0,), (1001.0,)])
        self.assertFalse(result.breaker_tripped)
        # a gt row the base dump also holds (the stock slot) is never deleted: it is restored to the stock value
        table = "gtregenmpperspt_dbc"
        with generated_file(self.blocks[table]):
            emitted = spell_tables.load_generated_table_rows(table, ("ID",))
        base = [{"ID": r["ID"], "Data": 0.25} for r in emitted]
        index = index_for(table, emitted, emitted=emitted, base=base)
        result = index.rows_to_prune(spec_for(table), [])
        self.assertEqual(result.keys, [])
        self.assertEqual(len(result.base_blocked), 100)
        restored = index.rows_to_restore(spec_for(table), result.base_blocked)
        self.assertEqual({r["Data"] for r in restored}, {0.25})
        self.assertEqual(len(restored), 100)

    def test_a_dropped_gt_declaration_restores_the_stock_rows_with_one_line_and_then_goes_quiet(self):
        from lib.table_testkit import generated_file  # noqa: PLC0415

        table = "gtregenmpperspt_dbc"
        spec = spec_for(table)
        with generated_file(self.blocks[table]):
            emitted = spell_tables.load_generated_table_rows(table, ("ID",))
        base = [{"ID": r["ID"], "Data": 0.25} for r in emitted]
        index = spell_tables.SpellTableIndex({table: emitted}, emitted={table: emitted}, base={table: base},
                                             tables=(spec,))
        with mock.patch.object(spell_tables, "SPELL_TABLES", (spec,)):
            blocks, report = spell_tables.render_prune_blocks(index, {})
            self.assertEqual(len(report), 1, report)
            self.assertIn("prune: restoring 100 gtregenmpperspt_dbc row(s) to the stock dump", report[0])
            (block,) = blocks
            self.assertEqual(len(re.findall(r"^\(\d+, 0\.25\)", block, re.M)), 100)
            self.assertIn("DELETE FROM `gtregenmpperspt_dbc`", block)
            self.assertNotIn("NOT removing", "\n".join(report))
            # after the restore is live (and the old rows are gone) the next run says nothing
            restored = read_back(block, table, gt_class_rows.SQL_COLUMNS)
            quiet = spell_tables.SpellTableIndex({table: restored}, emitted={table: emitted}, base={table: base},
                                                 tables=(spec,))
            self.assertEqual(spell_tables.render_prune_blocks(quiet, {}), ([], []))

    def test_the_client_rows_of_every_table(self):
        rows = class_tables.client_rows(self.dsl)
        self.assertEqual(set(rows[dbcfmt.CHRCLASSES_CLIENT]), {10})
        self.assertEqual(list(rows[dbcfmt.CHRCLASSES_CLIENT][10]), list(dbcfmt.CHRCLASSES_CLIENT.columns))
        self.assertEqual(set(rows[dbcfmt.CHARBASEINFO]), {(1, 10), (2, 10), (3, 10)})
        self.assertEqual(set(rows[dbcfmt.SKILLRACECLASSINFO]), {57, 2000})
        self.assertEqual(set(rows[dbcfmt.CHARSTARTOUTFIT]), {1000, 1001})
        self.assertEqual(list(rows[dbcfmt.SKILLRACECLASSINFO][57]), list(dbcfmt.SKILLRACECLASSINFO.columns))

    def test_the_client_files_are_the_stock_rows_plus_the_declared_ones(self):
        stock = {
            dbcfmt.CHRCLASSES_CLIENT: list(STOCK_CLASSES.values()), dbcfmt.CHARBASEINFO: list(STOCK_BASE_INFO.values()),
            dbcfmt.SKILLRACECLASSINFO: list(STOCK_SRCI.values()), dbcfmt.CHARSTARTOUTFIT: list(STOCK_OUTFITS.values()),
        }
        declared = class_tables.client_rows(self.dsl)
        for table, base in stock.items():
            with self.subTest(table=table.name), tempfile.TemporaryDirectory() as d:
                merged = dbcfile.merge_client_rows(table, base, declared[table])
                path = Path(d) / table.dbc_filename
                path.write_bytes(dbcfile.pack_client_dbc(table, merged, base))
                back = {table.row_key(r): r for r in dbcfile.read_dbc(path, table)}
                for row in base:  # a stock row survives unless it was overridden
                    key = table.row_key(row)
                    self.assertEqual(back[key], declared[table].get(key, row))
                self.assertEqual(set(back), {table.row_key(r) for r in base} | set(declared[table]))
        # the class row the client reads: the server layout's 0 never reaches it, the token string does
        self.assertEqual(declared[dbcfmt.CHRCLASSES_CLIENT][10]["PetNameToken"], "PET")

    def test_the_class_rows_file_and_the_patch_y_half(self):
        with tempfile.TemporaryDirectory() as d:
            directory = Path(d)
            tsv = directory / "class-rows.tsv"
            self.assertIn("wrote 634 class row(s)", gt_class_rows.write_client_rows(self.dsl, tsv))
            self.assertEqual(gt_class_rows.write_client_rows(self.dsl, tsv), "")  # unchanged: nothing to do
            read = gt_class_rows.read_client_rows(tsv)
            self.assertEqual(set(read), {s.sql_table for s in gt_class_rows.STORES})
            self.assertEqual(read["gtregenmpperspt_dbc"][959], 0.0066)
            clients = directory / "client"
            clients.mkdir()
            for store in gt_class_rows.STORES:
                (clients / store.dbc_file).write_bytes(_gt_file(store))
            patched: dict[str, bytes] = {}
            lines = patch_gt_tables.apply_class_rows(patched, tsv, clients)
            self.assertEqual(len(lines), 9)
            self.assertEqual(set(patched), {s.dbc_file for s in gt_class_rows.STORES})
            for store in gt_class_rows.STORES:
                data = patched[store.dbc_file]
                header = gt_dbc.read_header(data)
                index_map = gt_dbc.build_index_map(data, header)
                for row in self.dsl[store.registry_key]:
                    got = gt_dbc.get_float(data, header, index_map[row["ID"]])
                    self.assertAlmostEqual(got, row["Data"], places=6, msg=store.short)
                other = gt_class_rows.row_id(store, 2, 1)  # a row of another class is the file's own
                self.assertAlmostEqual(gt_dbc.get_float(data, header, index_map[other]), GT[store.short][other],
                                       places=6)
            # a file with the ratings already patched keeps those changes
            scalar = "GtOCTClassCombatRatingScalar.dbc"
            earlier = {scalar: gt_dbc.patch_values(_gt_file(gt_class_rows.STORES_BY_SHORT["class_rating_scalar"]),
                                                   {1: 9.0}, [1])[0]}
            patch_gt_tables.apply_class_rows(earlier, tsv, clients)
            data = earlier[scalar]
            header = gt_dbc.read_header(data)
            self.assertEqual(gt_dbc.get_float(data, header, gt_dbc.build_index_map(data, header)[1]), 9.0)

    def test_no_class_rows_means_no_file_and_a_stale_one_is_removed(self):
        with tempfile.TemporaryDirectory() as d:
            tsv = Path(d) / "class-rows.tsv"
            self.assertEqual(gt_class_rows.write_client_rows({}, tsv), "")
            self.assertFalse(tsv.exists())
            tsv.write_text("gtregenmpperspt_dbc\t959\t0.5\n")
            self.assertIn("removed", gt_class_rows.write_client_rows({}, tsv))
            self.assertFalse(tsv.exists())
            self.assertEqual(patch_gt_tables.apply_class_rows({}, tsv, Path(d)), [])

    def test_a_bad_class_rows_line_is_refused(self):
        with tempfile.TemporaryDirectory() as d:
            tsv = Path(d) / "class-rows.tsv"
            tsv.write_text("gtcombatratings_dbc\t1\t0.5\n")
            with self.assertRaisesRegex(ValueError, "expected `<gt store table>"):
                gt_class_rows.read_client_rows(tsv)


def _gt_file(store: gt_class_rows.GtStore) -> bytes:
    """A stock-shaped client file of `store`: 11 class slots filled from the fixture (one float per record, or the
    index-and-float records of the scalar store)."""
    rows = GT[store.short]
    if store.kind == gt_class_rows.CLASS_RATING:
        body = b"".join(struct.pack("<If", idx, rows[idx]) for idx in sorted(rows))
        return struct.pack("<4sIIII", b"WDBC", len(rows), 2, 8, 1) + body + b"\x00"
    body = b"".join(struct.pack("<f", rows[idx]) for idx in sorted(rows))
    return struct.pack("<4sIIII", b"WDBC", len(rows), 1, 4, 1) + body + b"\x00"


# --- the whole-run checks -----------------------------------------------------------------------------------------

def _stock(table: dbcfmt.DbcTable):
    return {
        "ChrClasses": STOCK_CLASSES, "SkillRaceClassInfo": STOCK_SRCI, "CharStartOutfit": STOCK_OUTFITS,
        "CharBaseInfo": {k: v for k, v in STOCK_BASE_INFO.items()},
    }[table.name]


class CheckTest(unittest.TestCase):
    def _errors(self, text: str, *, stock=_stock, gt_dir=None) -> list[str]:
        dsl = _load(text)
        with tempfile.TemporaryDirectory() as d:
            directory = Path(gt_dir) if gt_dir else Path(d)
            if gt_dir is None:
                for store in gt_class_rows.STORES:
                    (directory / store.dbc_file).write_bytes(_gt_file(store))
            return class_tables.check(dsl, load_stock=stock, stock_directory=directory)

    def test_the_fixture_class_is_clean(self):
        self.assertEqual(self._errors(HERO), [])

    def test_a_run_that_declares_nothing_reads_nothing(self):
        def boom(table):
            raise AssertionError(f"read {table.name}")

        self.assertEqual(class_tables.check({"chr_classes": [], "char_titles": []}, load_stock=boom), [])
        self.assertEqual(class_tables.check(_load("from lib.dsl.registry import chr_class\nchr_class(1, Flags=1)\n"),
                                            load_stock=boom), [])

    def test_a_stock_class_id_is_refused(self):
        dsl = _load('new_chr_class(10, "Hero", "HERO", spell_class_set=16)\n')
        dsl["chr_classes"][0]["ID"] = 2
        errors = class_tables.check(dsl, load_stock=_stock, stock_directory=Path("/nonexistent"))
        self.assertTrue(any("2 is a stock ChrClasses id" in e for e in errors), errors)

    def test_an_unknown_class_is_refused_everywhere_it_is_named(self):
        text = ("skill_race_class_info(2000, skill=44, class_mask=512)\nchar_base_info(1, 10)\n"
                "char_start_outfit(1000, race=1, class_id=10, sex=0, items=[45])\ngt_class_rows(10, template=2)\n")
        errors = self._errors(text)
        self.assertEqual(len([e for e in errors if "neither a stock ChrClasses row nor declared" in e]), 4, errors)

    def test_a_stock_class_may_not_declare_gt_rows(self):
        dsl = _load("gt_class_rows(10, template=2)\n")
        dsl["gt_class_slots"][0].update(id=2, ID=2)
        errors = class_tables.check(dsl, load_stock=_stock, stock_directory=Path("/nonexistent"))
        self.assertTrue(any("gt_class_rows(2): 2 is a stock class" in e for e in errors), errors)

    def test_a_missing_stock_file_error_names_the_absolute_directory(self):
        errors = self._errors(HERO, stock=lambda table: None)
        self.assertTrue(any(f"{state.BASE_DBC_DIR}/" in e and e.startswith("CharBaseInfo.dbc") for e in errors), errors)

    def test_a_stock_skill_row_id_an_outfit_that_shadows_stock_and_a_stock_pair_are_refused(self):
        dsl = _load(HERO)
        dsl["skill_race_class_infos"][0]["ID"] = 57  # the new row now claims a stock id
        dsl["skill_race_class_infos"][0].pop("_override", None)
        dsl["char_start_outfits"][0].update(RaceID=1, ClassID=2, SexID=0)  # stock outfit 300's key
        dsl["char_start_outfits"][1]["ID"] = 300
        dsl["char_base_infos"][0].update(RaceID=1, ClassID=1)
        errors = class_tables.check(dsl, load_stock=_stock, stock_directory=Path("/nonexistent"))
        joined = "\n".join(errors)
        self.assertIn("57 is a stock SkillRaceClassInfo id", joined)
        self.assertIn("stock outfit 300 already covers race 1, class 2, sex 0", joined)
        self.assertIn("300 is a stock CharStartOutfit id", joined)
        self.assertIn("the stock CharBaseInfo.dbc already has this pair", joined)

    def test_a_missing_stock_file_is_one_error_naming_the_copy_command(self):
        errors = self._errors(HERO, stock=lambda table: None)
        self.assertEqual(len([e for e in errors if "is missing from var/extractors/dbc/" in e]), 4, errors)
        self.assertTrue(any("docker cp ac-worldserver:/azerothcore/env/dist/data/dbc/CharBaseInfo.dbc" in e
                            for e in errors))

    def test_a_missing_gt_file_and_a_missing_row_are_errors(self):
        with tempfile.TemporaryDirectory() as d:
            errors = self._errors(HERO, gt_dir=d)
            self.assertEqual(len([e for e in errors if "GtOCTRegenMP.dbc is missing" in e]), 1, errors)
            (Path(d) / "GtChanceToMeleeCritBase.dbc").write_bytes(struct.pack("<4sIIII", b"WDBC", 3, 1, 4, 1)
                                                                  + struct.pack("<3f", 0, 0, 0) + b"\x00")
            errors = self._errors(HERO, gt_dir=d)
            self.assertTrue(any("GtChanceToMeleeCritBase.dbc has no row(s) [9]" in e for e in errors), errors)


# --- wiring -------------------------------------------------------------------------------------------------------

class WiringTest(unittest.TestCase):
    def test_every_list_is_a_registry_field_and_merged(self):
        fields = set(registry.Registry.__dataclass_fields__)
        for key in (*class_tables.KEYS, *(s.registry_key for s in gt_class_rows.STORES)):
            self.assertIn(key, fields)
            self.assertIn(key, registry.MERGE_KEYS)

    def test_the_server_tables_are_spell_tables_entries(self):
        tables = ("skillraceclassinfo_dbc", "charstartoutfit_dbc", *(s.sql_table for s in gt_class_rows.SERVER_STORES))
        for table in tables:
            spec = spec_for(table)
            self.assertEqual(spec.key_columns, ("ID",))
            self.assertTrue(spec.prune_when_empty)
            self.assertIn(table, spell_tables._PRUNE_WHY)
            self.assertIn(table, replay_diff.REPLAYED_TABLES)
        self.assertEqual(spec_for("skillraceclassinfo_dbc").columns, dbcfmt.SKILLRACECLASSINFO.columns)
        self.assertEqual(spec_for("charstartoutfit_dbc").columns, dbcfmt.CHARSTARTOUTFIT.columns)
        self.assertEqual(spec_for("gtregenmpperspt_dbc").columns, ("ID", "Data"))
        names = {spec.name for spec in spell_tables.SPELL_TABLES}
        self.assertNotIn("gtoctregenmp_dbc", names)  # client-only
        self.assertNotIn("charbaseinfo", names)

    def test_every_server_gt_table_has_a_base_dump_with_the_class_slot(self):
        for store in gt_class_rows.SERVER_STORES:
            path = spell_tables.trainer_state.BASE_SQL_DIR / f"{store.sql_table}.sql"
            self.assertEqual(
                tuple(spell_tables.sql_dump.parse_create_table_columns(path, store.sql_table)),
                gt_class_rows.SQL_COLUMNS, store.sql_table,
            )
            rows = spell_tables.load_base_table_rows(store.sql_table, ("ID",))
            ids = {int(r["ID"]) for r in rows}
            wanted = {gt_class_rows.row_id(store, 10, p) for p in gt_class_rows.positions(store)}
            self.assertLessEqual(wanted, ids, store.short)

    def test_the_drop_guard_knows_the_new_tables(self):
        self.assertEqual(drop_guard.GUARDED_TABLES["chrclasses_dbc"], ("ID", ("chrclass",)))
        self.assertEqual(drop_guard.GUARDED_TABLES["skillraceclassinfo_dbc"], ("ID", (drop_guard.ALL_IDS,)))
        self.assertEqual(drop_guard.CLIENT_TABLES["CharStartOutfit.dbc"], ("charstartoutfit_dbc", ("charstartoutfit",)))
        self.assertEqual(drop_guard.CLIENT_TABLES["SkillRaceClassInfo.dbc"],
                         ("skillraceclassinfo_dbc", ("skillraceclassinfo",)))
        self.assertEqual(drop_guard.CLIENT_TABLES["ChrClasses.dbc"], ("chrclasses_dbc", ("chrclass",)))
        self.assertNotIn("CharBaseInfo.dbc", drop_guard.CLIENT_TABLES)  # no id column to read

    def test_a_scoped_client_build_leaves_a_pair_keyed_table_to_the_full_run(self):
        table = dbcfmt.CHARBASEINFO
        blob = dbcfile.pack_client_dbc(table, [{"RaceID": 1, "ClassID": 10}], [])
        result = scope.scoped_client_files(
            {}, {table.dbc_filename: blob}, {table.dbc_filename: table}, None, {}, {}, {})
        self.assertEqual(result.replacements, {})
        self.assertEqual(result.errors, [])

    def test_the_new_helpers_are_not_in_the_client_roundtrip_set_by_accident(self):
        # ChrClasses is in the byte-identical stock repack (StockFileTest), in its client layout
        self.assertEqual(dbcfile.KEEP_STOCK_ORDER, {"SkillRaceClassInfo", "CharStartOutfit"})

    def test_only_the_hero_file_declares_class_tables(self):
        pattern = re.compile(r"\b(new_chr_class|char_base_info|skill_race_class_info|override_skill_race_class_info|"
                             r"char_start_outfit|gt_class_rows)\(")
        declaring = {path.relative_to(TOOL_ROOT / "source").as_posix()
                     for path in (TOOL_ROOT / "source").rglob("*.py") if pattern.search(path.read_text())}
        self.assertEqual(declaring, {"world/hero_class.py"})


if __name__ == "__main__":
    unittest.main()
