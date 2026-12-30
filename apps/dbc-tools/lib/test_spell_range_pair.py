"""
SpellRange rows whose enemy and ally maxima differ (classless enchants W10, Crusader's Justice).

`Spell(range_yards=(5.0, 30.0))` is a row with `RangeMax_1 5` (hostile targets) and `RangeMax_2 30` (all others). Checks:
find-or-mint through `ReuseContext.range_index` and `build_spell_row`, the one-number call that still finds the old rows,
and the minted row on both sides: rendered to the server's SQL and read back (a rerun mints nothing), and written to and
read from the client's SpellRange.dbc.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_spell_range_pair.py
"""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import build, dbcfile, dbcfmt, resolve, sql_dump, sql_out  # noqa: E402
from lib.dsl import model  # noqa: E402
from lib.dsl.constants import RANGE_SELF, RANGE_SELF_INDEX  # noqa: E402
from lib.reuse import ReuseContext  # noqa: E402

TABLE = dbcfmt.SPELLRANGE
BLOCK = {"start": 30200, "end": 30299}
SECONDARY = ("spellcasttimes", "spellduration", "spellrange", "spellradius")


def _row(row_id: int, enemy: float, ally: float) -> dict:
    row = dbcfile.empty_row(TABLE)
    row.update(ID=row_id, RangeMax_1=enemy, RangeMax_2=ally)
    return row


FIVE, THIRTY = _row(30208, 5.0, 5.0), _row(30202, 30.0, 30.0)
# Stock row 162: 20 yd on an enemy, 30 yd on an ally.
STOCK_PAIR = _row(162, 20.0, 30.0)


def _reuse(rows: list[dict]) -> ReuseContext:
    tables = {name: [] for name in SECONDARY}
    tables["spellrange"] = [dict(row) for row in rows]
    other = {"start": 30000, "end": 30099}
    return ReuseContext(tables, {name: dict(BLOCK if name == "spellrange" else other) for name in SECONDARY})


class RangePairTest(unittest.TestCase):
    def test_a_pair_mints_one_row_enemy_first(self):
        reuse = _reuse([FIVE, THIRTY, STOCK_PAIR])
        index = reuse.range_index((5.0, 30.0))
        self.assertEqual(reuse.range_index((5, 30)), index)
        self.assertEqual(reuse.minted["spellrange"], [_row(index, 5.0, 30.0)])
        self.assertNotIn(index, (30208, 30202, 162))

    def test_the_order_matters(self):
        reuse = _reuse([])
        self.assertNotEqual(reuse.range_index((5.0, 30.0)), reuse.range_index((30.0, 5.0)))

    def test_an_existing_pair_is_reused(self):
        reuse = _reuse([FIVE, THIRTY, STOCK_PAIR])
        self.assertEqual(reuse.range_index((20.0, 30.0)), 162)
        self.assertEqual(reuse.minted, {})

    def test_one_number_and_an_equal_pair_are_the_plain_row(self):
        # The pair row stands first: neither number may land on it.
        reuse = _reuse([_row(30219, 5.0, 30.0), FIVE, THIRTY])
        self.assertEqual((reuse.range_index(5.0), reuse.range_index(30.0)), (30208, 30202))
        self.assertEqual(reuse.range_index((5.0, 5.0)), 30208)
        self.assertEqual((reuse.range_index(None), reuse.range_index(0.0)), (0, 0))
        self.assertEqual(reuse.range_index(RANGE_SELF), RANGE_SELF_INDEX)
        self.assertEqual(reuse.minted, {})

    def test_a_pair_without_a_range_is_refused(self):
        for pair in ((0.0, 30.0), (5.0, 0.0)):
            with self.assertRaises(ValueError):
                _reuse([]).range_index(pair)

    def test_a_spell_points_at_the_row(self):
        reuse = _reuse([])
        entry = model.Spell(id=228222, name="Test Spell", range_yards=(5.0, 30.0)).to_entry()
        row = build.build_spell_row(entry, reuse)
        self.assertEqual(reuse.minted["spellrange"], [_row(row["RangeIndex"], 5.0, 30.0)])

    def test_the_server_row_reads_back_and_a_rerun_changes_nothing(self):
        first = _reuse([])
        index = first.range_index((5.0, 30.0))
        live: dict[int, dict] = {}
        sql_dump.apply_statements(live, TABLE, sql_out._table_block(TABLE, BLOCK, first.reserved_rows["spellrange"], []))
        self.assertEqual((live[index]["RangeMax_1"], live[index]["RangeMax_2"], live[index]["Flags"]), (5.0, 30.0, 0))

        second = _reuse(list(live.values()))
        self.assertEqual(second.range_index((5.0, 30.0)), index)
        self.assertEqual(second.minted, {})
        self.assertFalse(resolve.reserved_range_changed(second.reserved_rows["spellrange"], "ID", BLOCK, [], live))

    def test_the_client_row_round_trips_through_the_dbc(self):
        reuse = _reuse([])
        index = reuse.range_index((5.0, 30.0))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / TABLE.dbc_filename
            dbcfile.write_dbc(path, TABLE, reuse.reserved_rows["spellrange"])
            (back,) = dbcfile.read_dbc(path, TABLE)
        self.assertEqual((back["ID"], back["RangeMax_1"], back["RangeMax_2"], back["Flags"]), (index, 5.0, 30.0, 0))


if __name__ == "__main__":
    unittest.main()
