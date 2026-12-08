"""
Dire Maul build F-1d (West): every hand INSERT in the five West SQL revs gives each row exactly as many values as its
column list names (STAGE-R-1-W B1: the trap and pylon gameobject_template rows had 33 values for 35 columns, and
db-import stops at the first such row).

Checks:
  - each INSERT row in rev_tendris_warpwood, rev_illyanna_ravenoak, rev_magister_kalendris, rev_prince_tortheldrin and
    rev_immolthar (all *_dire_maul.sql in pending_db_world) has one value per named column;
  - every gameobject_template INSERT names all 24 Data columns (live gameobject_template has 35 columns, read
    2026-12-07).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_west_sql.py
"""

from __future__ import annotations

import re
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
WEST_REVS = ("tendris_warpwood", "illyanna_ravenoak", "magister_kalendris", "prince_tortheldrin", "immolthar")
GAMEOBJECT_TEMPLATE_COLUMNS = 35

_INSERT = re.compile(r"INSERT\s+(?:IGNORE\s+)?INTO\s+`?(\w+)`?\s*\((.*?)\)\s*VALUES(.*?)(?:ON\s+DUPLICATE\s+KEY.*)?$",
                     re.S | re.I)


def _statements(sql: str) -> list[str]:
    """Split on ';' outside quotes, dropping '--' comments outside quotes."""
    out, cur, quoted, i = [], [], False, 0
    while i < len(sql):
        c = sql[i]
        if quoted:
            cur.append(c)
            if c == "'":
                if sql[i + 1:i + 2] == "'":
                    cur.append("'")
                    i += 1
                else:
                    quoted = False
        elif c == "'":
            quoted = True
            cur.append(c)
        elif sql.startswith("--", i):
            end = sql.find("\n", i)
            i = len(sql) if end < 0 else end
            continue
        elif c == ";":
            out.append("".join(cur))
            cur = []
        else:
            cur.append(c)
        i += 1
    if "".join(cur).strip():
        out.append("".join(cur))
    return out


def _row_value_counts(values: str) -> list[int]:
    """The value count of each top-level parenthesized row."""
    counts, depth, quoted, n, i = [], 0, False, 0, 0
    while i < len(values):
        c = values[i]
        if quoted:
            if c == "'":
                if values[i + 1:i + 2] == "'":
                    i += 1
                else:
                    quoted = False
        elif c == "'":
            quoted = True
        elif c == "(":
            depth += 1
            if depth == 1:
                n = 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                counts.append(n)
        elif c == "," and depth == 1:
            n += 1
        i += 1
    return counts


def insert_mismatches(sql: str) -> list[str]:
    """One line per INSERT row whose value count differs from its column list."""
    bad = []
    for statement in _statements(sql):
        match = _INSERT.search(statement)
        if not match:
            continue
        table = match.group(1)
        columns = len([c for c in match.group(2).split(",") if c.strip()])
        if table == "gameobject_template" and columns != GAMEOBJECT_TEMPLATE_COLUMNS:
            bad.append(f"{table}: {columns} columns named, live has {GAMEOBJECT_TEMPLATE_COLUMNS}")
        for row, count in enumerate(_row_value_counts(match.group(3))):
            if count != columns:
                bad.append(f"{table} row {row}: {count} values for {columns} columns")
    return bad


class WestSqlValueCountTest(unittest.TestCase):
    def test_every_insert_row_matches_its_columns(self):
        for name in WEST_REVS:
            path = PENDING / f"rev_{name}_dire_maul.sql"
            with self.subTest(rev=path.name):
                self.assertTrue(path.is_file(), path)
                self.assertEqual(insert_mismatches(path.read_text(encoding="utf-8")), [])

    def test_the_counter_catches_a_short_row(self):
        short = ("INSERT INTO `t` (`a`, `b`, `c`) VALUES (1, 'x, y', 3), (4, 'it''s', 6),\n"
                 "-- a comment; with a semicolon\n(7, 8);")
        self.assertEqual(insert_mismatches(short), ["t row 2: 2 values for 3 columns"])


if __name__ == "__main__":
    unittest.main()
