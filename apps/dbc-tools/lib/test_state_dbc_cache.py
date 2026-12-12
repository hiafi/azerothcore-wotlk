"""`state.read_dbc_cached` keeps one entry per decode shape: two tables that share a name and a file but decode it
differently (CHRCLASSES and CHRCLASSES_CLIENT) must not get each other's rows."""
from __future__ import annotations

import sys
import unittest
from pathlib import Path
from unittest import mock

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, sqlcorpus, state  # noqa: E402


class ReadDbcCachedTest(unittest.TestCase):
    def setUp(self):
        state._dbc_cache.clear()
        self.addCleanup(state._dbc_cache.clear)

    def test_tables_sharing_a_name_read_their_own_rows(self):
        a, b = dbcfmt.CHRCLASSES, dbcfmt.CHRCLASSES_CLIENT
        self.assertEqual(a.name, b.name)
        self.assertNotEqual((a.fmt, tuple(a.columns), a.read_as_string), (b.fmt, tuple(b.columns), b.read_as_string))
        path = Path("/nonexistent/ChrClasses.dbc")
        with mock.patch.object(sqlcorpus, "active", return_value=object()), \
                mock.patch.object(state.dbcfile, "read_dbc", side_effect=lambda p, t: [{"shape": id(t)}]) as read:
            first = state.read_dbc_cached(path, a)
            second = state.read_dbc_cached(path, b)
            again = state.read_dbc_cached(path, a)
        self.assertEqual(first, [{"shape": id(a)}])
        self.assertEqual(second, [{"shape": id(b)}])
        self.assertIs(again, first)
        self.assertEqual(read.call_count, 2)


if __name__ == "__main__":
    unittest.main()
