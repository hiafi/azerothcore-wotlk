"""
char_title() (Zul'Gurub DT-T, lib/dsl/chartitles.py): the CharTitles.dbc format, the `chartitles_dbc` SPELL_TABLES entry,
the patch-Z client rows and merge (lib/char_titles.py), the scope and drop-guard knowledge of the table, and the real
Godslayer declaration (source/world/zul_gurub/titles.py). Declarations in the declaration tests are fixtures.

The tests that need the stock client file (var/extractors/dbc/CharTitles.dbc, copied from the worldserver's DBC
directory) are skipped when it is missing; the rest run on fixture rows.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_char_titles.py
"""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import generate  # noqa: E402,F401  (the module generate.py wires the table through must import)
from lib import char_titles, dbcfile, dbcfmt, drop_guard, replay_diff, scope, source, spell_tables, state  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.table_testkit import (  # noqa: E402
    codestyle_sql, generated_file, index_for, load_dsl, read_back, render, spec_for,
)

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
TABLE = dbcfmt.CHARTITLES
SQL_TABLE = "chartitles_dbc"
HEAD = "from lib.dsl.chartitles import char_title\n"
FIXTURE = HEAD + (
    "char_title(178, \"Godslayer %s\", bit=143)\n"
    "char_title(179, \"%s the Lorekeeper's Heir\", \"%s the Lorekeeper's Heiress\", bit=144)\n"
)
STOCK_PRESENT = (state.BASE_DBC_DIR / TABLE.dbc_filename).is_file()


def _load(text: str) -> dict:
    return load_dsl(text, ids_cfg=IDS)


def _stock_row(title_id: int, bit: int, name: str = "Stock %s") -> dict:
    row = dbcfile.empty_row(TABLE)
    row.update(ID=title_id, Name_Lang_enUS=name, Name_Lang_Mask=16712190, Name1_Lang_enUS=name,
               Name1_Lang_Mask=16712190, Mask_ID=bit)
    return row


class FormatTest(unittest.TestCase):
    def test_the_fmt_is_dbcfmt_h(self):
        self.assertEqual(TABLE.fmt, "nxssssssssssssssssxssssssssssssssssxi")  # CharTitlesEntryfmt

    def test_the_columns_are_the_base_create_table(self):
        created = spell_tables.sql_dump.parse_create_table_columns(
            spell_tables.trainer_state.BASE_SQL_DIR / f"{SQL_TABLE}.sql", SQL_TABLE,
        )
        self.assertEqual(tuple(created), TABLE.columns)

    def test_the_fmt_matches_the_cpp_loader(self):
        text = (TOOL_ROOT.parents[1] / "src" / "server" / "shared" / "DataStores" / "DBCfmt.h").read_text()
        self.assertIn(f'CharTitlesEntryfmt[] = "{TABLE.fmt}"', text)

    def test_the_index_and_bit_columns(self):
        self.assertEqual(TABLE.index_column, "ID")
        self.assertEqual(TABLE.columns[-1], "Mask_ID")
        self.assertEqual(len(TABLE.columns), 37)

    def test_a_row_round_trips(self):
        row = _stock_row(178, 143, "Godslayer %s")
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / TABLE.dbc_filename
            path.write_bytes(dbcfile.pack_client_dbc(TABLE, [row], []))
            self.assertEqual(dbcfile.read_dbc(path, TABLE), [row])

    def test_the_table_is_registered_everywhere_the_enchant_tables_are(self):
        self.assertIn("char_titles", registry.MERGE_KEYS)
        self.assertIn(SQL_TABLE, spell_tables._PRUNE_WHY)
        self.assertIn(SQL_TABLE, replay_diff.REPLAYED_TABLES)
        self.assertEqual(spec_for(SQL_TABLE).key_columns, ("ID",))
        self.assertTrue(spec_for(SQL_TABLE).prune_when_empty)
        self.assertEqual(scope.TABLE_IDS[SQL_TABLE], ("ID", "chartitles"))
        self.assertEqual(scope.DBC_SPACES["CharTitles"], "chartitles")
        self.assertEqual(drop_guard.CLIENT_TABLES["CharTitles.dbc"], (SQL_TABLE, ("chartitles",)))
        self.assertEqual(drop_guard.GUARDED_TABLES[SQL_TABLE], ("ID", ("chartitles",)))


@unittest.skipUnless(STOCK_PRESENT, "var/extractors/dbc/CharTitles.dbc is not extracted")
class StockFileTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = dbcfile.read_dbc(state.BASE_DBC_DIR / TABLE.dbc_filename, TABLE)

    def test_the_stock_file_repacks_byte_identical(self):
        raw = (state.BASE_DBC_DIR / TABLE.dbc_filename).read_bytes()
        self.assertEqual(dbcfile.pack_client_dbc(TABLE, self.rows, self.rows), raw)

    def test_the_known_stock_facts_the_block_and_the_bit_rely_on(self):
        self.assertEqual(len(self.rows), 142)
        self.assertEqual(max(r["ID"] for r in self.rows), 177)
        self.assertEqual(max(r["Mask_ID"] for r in self.rows), 142)  # lib/dsl/chartitles.py STOCK_MAX_TITLE_BIT
        self.assertEqual(len({r["Mask_ID"] for r in self.rows}), len(self.rows))  # one stock row per bit

    def test_every_stock_name_has_one_placeholder_and_the_enus_mask(self):
        for row in self.rows:
            with self.subTest(id=row["ID"]):
                self.assertEqual(row["Name_Lang_enUS"].count("%s"), 1)
                self.assertEqual(row["Name1_Lang_enUS"].count("%s"), 1)
                self.assertEqual(row["Name_Lang_Mask"], 16712190)
                self.assertEqual(row["Name1_Lang_Mask"], 16712190)

    def test_the_stock_prefix_title_the_godslayer_row_follows(self):
        gladiator = next(r for r in self.rows if r["ID"] == 42)
        self.assertEqual(gladiator["Name_Lang_enUS"], "Gladiator %s")
        self.assertEqual(gladiator["Name_Lang_enGB"], "")  # only enUS is filled

    def test_the_blocks_are_clear_of_the_stock_ids_and_bits(self):
        block = IDS["chartitles"]
        self.assertEqual((block["start"], block["end"]), (178, 199))
        self.assertTrue(all(not block["start"] <= r["ID"] <= block["end"] for r in self.rows))
        self.assertLess(max(r["Mask_ID"] for r in self.rows), 143)

    def test_the_stock_loader_reads_it(self):
        stock = char_titles.stock_loader()()
        self.assertEqual(len(stock), 142)
        self.assertEqual(stock[42]["Name_Lang_enUS"], "Gladiator %s")
        self.assertEqual({i: r["Mask_ID"] for i, r in stock.items()}, {r["ID"]: r["Mask_ID"] for r in self.rows})


class DeclarationTest(unittest.TestCase):
    def test_the_fixture_builds_full_rows(self):
        dsl = _load(FIXTURE)
        godslayer, heir = dsl["char_titles"]
        self.assertEqual(tuple(c for c in godslayer if c != "id"), TABLE.columns)
        self.assertEqual(godslayer["ID"], 178)
        self.assertEqual(godslayer["Mask_ID"], 143)
        self.assertEqual(godslayer["Name_Lang_enUS"], "Godslayer %s")
        self.assertEqual(godslayer["Name1_Lang_enUS"], "Godslayer %s")  # the female text defaults to the male one
        self.assertEqual(godslayer["Name_Lang_Mask"], 16712190)
        self.assertEqual(godslayer["Name1_Lang_Mask"], 16712190)
        self.assertEqual(godslayer["Condition_ID"], 0)
        self.assertEqual(godslayer["Name_Lang_enGB"], "")
        self.assertEqual(heir["Name_Lang_enUS"], "%s the Lorekeeper's Heir")
        self.assertEqual(heir["Name1_Lang_enUS"], "%s the Lorekeeper's Heiress")

    def test_the_female_text_may_be_positional_or_keyword_free(self):
        (row,) = _load(HEAD + "char_title(180, 'Mr %s', 'Ms %s', bit=150)\n")["char_titles"]
        self.assertEqual((row["Name_Lang_enUS"], row["Name1_Lang_enUS"]), ("Mr %s", "Ms %s"))

    def assertRefused(self, body: str, *needles: str, error=ValueError):
        with self.assertRaises(error) as caught:
            _load(HEAD + body)
        for needle in needles:
            self.assertIn(needle, str(caught.exception))

    def test_errors(self):
        self.assertRefused("char_title(177, 'X %s', bit=143)\n", "outside source/ids.yaml's chartitles")  # a stock id
        self.assertRefused("char_title(200, 'X %s', bit=143)\n", "outside")  # past the block
        self.assertRefused("char_title(178, 'X %s')\n", error=TypeError)  # the bit is required
        self.assertRefused("char_title(178, 'X %s', bit=142)\n", "bit 142", "143-191")  # a stock bit
        self.assertRefused("char_title(178, 'X %s', bit=192)\n", "143-191")  # past the 192-bit field
        self.assertRefused("char_title(178, 'X %s', bit=-1)\n", "143-191")
        self.assertRefused("char_title(178, 'X %s', bit=True)\n", "143-191")
        self.assertRefused("char_title(178, 'X %s', bit='143')\n", "143-191")
        self.assertRefused("char_title(178, 'No placeholder', bit=143)\n", "exactly one '%s'")
        self.assertRefused("char_title(178, '%s and %s', bit=143)\n", "exactly one '%s'")
        self.assertRefused("char_title(178, 'X %s', 'Y', bit=143)\n", "name_female", "exactly one")
        self.assertRefused("char_title(178, '', bit=143)\n", "non-empty")
        self.assertRefused("char_title(178, 'A\\nB %s', bit=143)\n", "one-line")
        self.assertRefused("char_title(178, 'X' * 100 + ' %s', bit=143)\n", "at most 100")
        self.assertRefused("char_title(178.5, 'X %s', bit=143)\n", "outside")
        self.assertRefused("char_title('178', 'X %s', bit=143)\n", "outside")
        self.assertRefused("char_title(178, 'X %s', bit=143)\nchar_title(179, 'Y %s', bit=143)\n",
                           "bit 143 is already title 178's")
        self.assertRefused("char_title(178, 'X %s', bit=143)\nchar_title(178, 'Y %s', bit=144)\n",
                           "declared twice", error=registry.DuplicateIdError)

    def test_a_missing_block_in_ids_raises(self):
        with self.assertRaises(ValueError) as caught:
            load_dsl(FIXTURE, ids_cfg={"gemproperties": {"start": 1, "end": 2}})
        self.assertIn("needs source/ids.yaml's `chartitles` block", str(caught.exception))

    def test_outside_a_load_the_helper_raises(self):
        from lib.dsl.chartitles import char_title  # noqa: PLC0415

        with self.assertRaises(Exception):
            char_title(178, "X %s", bit=143)

    def test_the_same_id_in_two_files_is_a_duplicate(self):
        with tempfile.TemporaryDirectory() as d:
            for name in ("a.py", "b.py"):
                (Path(d) / name).write_text(HEAD + "char_title(178, 'X %s', bit=143)\n")
            with self.assertRaises(registry.DuplicateIdError):
                registry.load_classes_dir(Path(d), ids_cfg=IDS)


class RenderTest(unittest.TestCase):
    def setUp(self):
        self.dsl = _load(FIXTURE)

    def block(self) -> str:
        return render(SQL_TABLE, index_for(SQL_TABLE, []), self.dsl["char_titles"])

    def test_it_renders_the_full_row_in_column_order(self):
        block = self.block()
        cols = ", ".join(f"`{c}`" for c in TABLE.columns)
        self.assertTrue(block.startswith(f"DELETE FROM `{SQL_TABLE}` WHERE (`ID`) IN ((178), (179));"), block[:120])
        self.assertIn(f"INSERT INTO `{SQL_TABLE}` ({cols}) VALUES", block)
        self.assertIn("Godslayer %s", block)

    def test_the_apostrophe_is_escaped(self):
        self.assertIn("Lorekeeper''s Heir", self.block().replace("\\'", "''"))

    def test_the_block_passes_the_real_sql_codestyle_check(self):
        done = codestyle_sql(self.block())
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)

    def test_a_rerun_over_the_read_back_rows_emits_nothing(self):
        live = read_back(self.block(), SQL_TABLE, TABLE.columns)
        self.assertEqual(len(live), 2)
        self.assertEqual(render(SQL_TABLE, index_for(SQL_TABLE, live), self.dsl["char_titles"]), "")

    def test_a_changed_declaration_re_emits_only_that_row(self):
        live = read_back(self.block(), SQL_TABLE, TABLE.columns)
        changed = _load(FIXTURE.replace("Godslayer %s", "Godkiller %s"))
        again = render(SQL_TABLE, index_for(SQL_TABLE, live), changed["char_titles"])
        self.assertTrue(again.startswith(f"DELETE FROM `{SQL_TABLE}` WHERE (`ID`) IN ((178));"), again)
        self.assertIn("Godkiller %s", again)

    def test_a_dropped_declaration_is_pruned_and_the_last_one_too(self):
        with generated_file(self.block()):
            emitted = spell_tables.load_generated_table_rows(SQL_TABLE, spec_for(SQL_TABLE).key_columns)
            self.assertEqual(sorted(int(r["ID"]) for r in emitted), [178, 179])
            result = index_for(SQL_TABLE, emitted, emitted=emitted).rows_to_prune(spec_for(SQL_TABLE), [])
            self.assertEqual(sorted(k[0] for k in result.keys), [178.0, 179.0])
            self.assertFalse(result.breaker_tripped)

    def test_declaring_nothing_emits_nothing(self):
        empty = _load("x = 1\n")
        self.assertEqual(empty["char_titles"], [])
        self.assertEqual(render(SQL_TABLE, index_for(SQL_TABLE, []), empty["char_titles"]), "")


class ClientRowsTest(unittest.TestCase):
    def setUp(self):
        self.dsl = _load(FIXTURE)

    def test_the_client_rows_are_the_dbc_shape(self):
        rows = char_titles.client_rows(self.dsl["char_titles"])
        self.assertEqual(set(rows), {178, 179})
        for row in rows.values():
            self.assertEqual(tuple(row), TABLE.columns)  # no bookkeeping key ("id") leaks in

    def test_generate_ships_the_table(self):
        text = (TOOL_ROOT / "generate.py").read_text()
        self.assertIn('dbcfmt.CHARTITLES: char_titles.client_rows(dsl_classes["char_titles"])', text)
        self.assertIn("char_titles.check(dsl_classes", text)

    @unittest.skipUnless(STOCK_PRESENT, "var/extractors/dbc/CharTitles.dbc is not extracted")
    def test_the_merged_file_keeps_every_stock_row_and_adds_ours(self):
        base_rows = dbcfile.read_dbc(state.BASE_DBC_DIR / TABLE.dbc_filename, TABLE)
        merged = {row["ID"]: row for row in base_rows}
        new = char_titles.client_rows(self.dsl["char_titles"])
        merged.update(new)
        packed = dbcfile.pack_client_dbc(TABLE, list(merged.values()), base_rows)
        with tempfile.TemporaryDirectory() as d:
            copy = Path(d) / TABLE.dbc_filename
            copy.write_bytes(packed)
            back = dbcfile.read_dbc(copy, TABLE)
        self.assertEqual([r["ID"] for r in back], sorted(merged))  # ID order, like the stock file
        self.assertEqual(len(back), len(base_rows) + 2)
        by_id = {r["ID"]: r for r in back}
        for row_id, row in new.items():
            self.assertEqual(by_id[row_id], row)
        for row in base_rows:
            self.assertEqual(by_id[row["ID"]], row)


class CheckTest(unittest.TestCase):
    STOCK = {1: _stock_row(1, 1), 177: _stock_row(177, 142)}

    def dsl(self, text: str = FIXTURE) -> dict:
        return _load(text)

    def test_a_clean_declaration_passes(self):
        self.assertEqual(char_titles.check(self.dsl(), load_stock=lambda: self.STOCK), [])

    def test_nothing_declared_never_reads_the_stock_file(self):
        def boom():
            raise AssertionError("the stock file was read")

        self.assertEqual(char_titles.check(self.dsl("x = 1\n"), load_stock=boom), [])

    def test_a_missing_stock_file_is_an_error_naming_the_file_and_the_copy_command(self):
        (error,) = char_titles.check(self.dsl(), load_stock=lambda: None)
        self.assertIn("CharTitles.dbc is missing from var/extractors/dbc/", error)
        self.assertIn("docker cp ac-worldserver:/azerothcore/env/dist/data/dbc/CharTitles.dbc", error)

    def test_a_declared_bit_that_a_stock_title_uses_is_an_error(self):
        stock = {**self.STOCK, 100: _stock_row(100, 143)}
        (error,) = char_titles.check(self.dsl(), load_stock=lambda: stock)
        self.assertIn("char_title(178): bit 143 is stock title 100's", error)

    def test_a_declared_id_that_is_a_stock_id_is_an_error(self):
        stock = {**self.STOCK, 178: _stock_row(178, 90)}
        (error,) = char_titles.check(self.dsl(), load_stock=lambda: stock)
        self.assertIn("178 is a stock CharTitles id", error)

    def test_the_real_stock_loader_returns_none_for_an_absent_file(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertIsNone(char_titles.stock_loader(Path(d))())


class GodslayerTest(unittest.TestCase):
    """The real declaration, loaded the way generate.py loads source/world/."""

    @classmethod
    def setUpClass(cls):
        path = TOOL_ROOT / "source" / "world" / "zul_gurub" / "titles.py"
        reg = registry.load_class_file(path, ids_cfg=IDS)
        cls.rows = list(reg.char_titles)

    def test_one_row_id_178_bit_143(self):
        (row,) = self.rows
        self.assertEqual(row["ID"], 178)
        self.assertEqual(row["Mask_ID"], 143)  # ids.yaml / handoff s3.3
        self.assertEqual(row["Name_Lang_enUS"], "Godslayer %s")  # spec ruling 12: "Godslayer <Name>", both genders
        self.assertEqual(row["Name1_Lang_enUS"], "Godslayer %s")
        self.assertEqual(row["Condition_ID"], 0)

    def test_it_is_inside_the_reserved_block_and_clear_of_stock(self):
        (row,) = self.rows
        block = IDS["chartitles"]
        self.assertTrue(block["start"] <= row["ID"] <= block["end"])
        if STOCK_PRESENT:
            self.assertEqual(char_titles.check({"char_titles": self.rows}, load_stock=char_titles.stock_loader()), [])

    def test_the_zul_gurub_scope_owns_the_file(self):
        scopes = scope.load_scopes(ids_cfg=IDS)
        self.assertEqual(scopes.source_scope("world/zul_gurub/titles.py"), "zul_gurub")

    def test_the_constants_the_script_names_match(self):
        import importlib.util  # noqa: PLC0415

        text = (TOOL_ROOT / "source" / "world" / "zul_gurub" / "titles.py").read_text()
        self.assertIn("GODSLAYER_TITLE_ID = 178", text)
        self.assertIn("GODSLAYER_TITLE_BIT = 143", text)
        self.assertIsNotNone(importlib.util.find_spec("lib.dsl.chartitles"))


if __name__ == "__main__":
    unittest.main()
