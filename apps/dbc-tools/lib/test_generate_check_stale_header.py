"""`generate.py --check`: a stale ItemSpellCopies.h must not stop the rest of the item block (item limits, sets,
FrameXML notes), yet the error is still reported and the exit code stays non-zero.

`_run` is the whole pipeline (minutes, live state), so this pins the two pieces: the helper that adds the error after
the block, and the order in `_run` (the error is held back where it is found and added after the block's last step).
"""

from __future__ import annotations

import inspect
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import generate  # noqa: E402


class DeferStaleHeaderTest(unittest.TestCase):
    def test_the_error_joins_the_item_errors(self):
        expansion = SimpleNamespace(errors=["items: earlier problem"])
        generate._defer_stale_header(expansion, "modules/x/ItemSpellCopies.h is stale - run generate.py")
        self.assertEqual(expansion.errors, ["items: earlier problem",
                                            "modules/x/ItemSpellCopies.h is stale - run generate.py"])

    def test_no_stale_header_adds_nothing(self):
        expansion = SimpleNamespace(errors=[])
        generate._defer_stale_header(expansion, None)
        generate._defer_stale_header(expansion, "")
        self.assertEqual(expansion.errors, [])


class RunOrderTest(unittest.TestCase):
    """The stale-header error must be appended after every item-block step that skips on a non-empty error list."""

    def setUp(self):
        self.src = inspect.getsource(generate._run)

    def test_no_early_append(self):
        self.assertNotIn("item_expansion.errors.append(header_problem)", self.src)
        self.assertNotIn("item_expansion.errors.append(stale_header_error)", self.src)

    def test_deferred_after_the_item_block_steps(self):
        deferred = self.src.index("_defer_stale_header(item_expansion, stale_header_error)")
        found = self.src.index("stale_header_error = item_spell_copies.header_problem(")
        self.assertLess(found, deferred)
        for step in ("item_limits.expand(", "item_labels.prepare(", "item_set_members.prepare(",
                     "item_emit.build(", "_item_set_expansion(", "_loot_blocks("):
            with self.subTest(step=step):
                self.assertLess(self.src.index(step), deferred)

    def test_only_items_and_write_runs_are_unchanged(self):
        # the lookup still needs --check and not --only items, as the old append did
        window = self.src[self.src.index("item_spell_expansion.apply("):self.src.index("_defer_stale_header(")]
        self.assertIn('"--check" in sys.argv and not only_items', window)


if __name__ == "__main__":
    unittest.main()
