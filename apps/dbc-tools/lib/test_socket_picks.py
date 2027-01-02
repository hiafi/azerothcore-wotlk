"""
Socket picks (lib/socket_picks.py): the lock format, what each tier carries, the rows `item_variants.expand` and
`item_emit.build` make of a pick, and the committed lock against the `source/items` declarations.
"""

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import item_emit, socket_picks as S, source, test_item_variants as V  # noqa: E402
from lib.dsl import items as D  # noqa: E402

CRIT_4, CRIT_2 = S.BONUS["crit"][1], S.LEVELING_BONUS[S.BONUS["crit"][1]]
LADDER = D.ladder(
    "vanilla_dungeon",
    normal=D.tier(step=0, label="Normal", sockets=False),
    heroic=D.tier(step=1, ilvl=66, quality=D.Quality.EPIC, required_level=60, heroic_flag=True, label="Heroic"),
)


class LockTest(unittest.TestCase):
    def test_parse(self):
        picks = S.parse_lock("# header\nab RY crit 1  # note\n\ncd = = 2\n")
        self.assertEqual(picks["ab"], S.SocketPick("ab", (2, 4), CRIT_4, 1))
        self.assertEqual(picks["cd"], S.SocketPick("cd", None, None, 2))

    def test_bad_lines(self):
        for line in ("ab R crit", "ab M crit 0", "ab RRRR crit 0", "ab R stamina 0", "ab R crit 2", "ab R crit x",
                     "ab = crit 1", "ab R = 1", "ab R crit 1\nab R crit 1"):
            with self.subTest(line=line), self.assertRaises(S.SocketPickError):
                S.parse_lock(line)

    def test_every_bonus_has_a_leveling_one(self):
        self.assertEqual(len(set(S.LEVELING_BONUS.values())), len(S.BONUS))


class RowsTest(unittest.TestCase):
    def _rows(self, text, **kwargs):
        decl = V.girdle(ladder=LADDER, **kwargs)
        expansion = V.run([decl], socket_picks_text=text.format(key=decl.key))
        self.assertEqual(expansion.errors, [])
        emission = item_emit.build(expansion, columns=V.COLUMNS, defaults={})
        self.assertEqual(emission.errors, [])
        return emission.tiers

    def _sockets(self, rows):
        return tuple(rows.row.get(f"socketColor_{n}") or 0 for n in (1, 2, 3)), rows.row.get("socketBonus") or 0

    def test_a_pick_reaches_the_normal_tier(self):
        normal, heroic = self._rows("{key} RY crit 1")
        self.assertEqual(self._sockets(normal), ((2, 0, 0), CRIT_2))
        self.assertEqual(self._sockets(heroic), ((2, 4, 0), CRIT_4))
        self.assertEqual((normal.breakdown["socket_count"], heroic.breakdown["socket_count"]), (1, 2))

    def test_a_pick_without_a_normal_socket(self):
        normal, heroic = self._rows("{key} B crit 0")
        self.assertEqual(self._sockets(normal), ((0, 0, 0), 0))
        self.assertEqual(self._sockets(heroic), ((8, 0, 0), CRIT_4))

    def test_declared_sockets_open_on_normal(self):
        normal, heroic = self._rows("{key} = = 1", sockets=(D.Socket.RED,), socket_bonus=CRIT_4)
        self.assertEqual(self._sockets(normal), ((2, 0, 0), CRIT_2))
        self.assertEqual(self._sockets(heroic), ((2, 0, 0), CRIT_4))

    def test_no_pick_changes_nothing(self):
        normal, heroic = self._rows("")
        self.assertEqual((self._sockets(normal), self._sockets(heroic)), (((0, 0, 0), 0), ((0, 0, 0), 0)))

    def test_a_removed_pick_clears_the_live_sockets(self):
        rows = V.live_rows()
        rows[5187].update(socketColor_1=2, socketBonus=CRIT_2)  # an earlier run's pick
        emission = item_emit.build(V.run([V.hammer(ladder=LADDER)], rows=rows), columns=V.COLUMNS, defaults={})
        for tier in emission.tiers:
            self.assertEqual(self._sockets(tier), ((0, 0, 0), 0))
        self.assertIn("socketColor_1", emission.by_entry()[5187].owned)

    def test_a_pick_that_does_not_fit_its_declaration(self):
        for text, kwargs in (("{key} R crit 1", {"sockets": (D.Socket.RED,), "socket_bonus": CRIT_4}),
                             ("{key} = = 1", {}),
                             ("{key} = = 2", {"sockets": (D.Socket.RED,), "socket_bonus": CRIT_4})):
            decl = V.girdle(ladder=LADDER, **kwargs)
            expansion = V.run([decl], socket_picks_text=text.format(key=decl.key))
            self.assertTrue(any("socket" in error for error in expansion.errors), expansion.errors)


class SocketCostTest(unittest.TestCase):
    def test_a_rare_gem_and_the_bonus_repay_a_socket(self):
        """An all-secondary piece is the worst case: each budget point is worth secondary_budget / budget points."""
        from lib import item_variants

        tables, _catalog = item_variants.load_itemization_tables()
        for ilvl in (60, 66, *range(76, 102)):
            curve = tables["item_budget_curve"][(ilvl,)]
            cost = tables["item_gem_value_curve"][(ilvl,)]["gem_budget"]
            self.assertLessEqual(cost * curve["secondary_budget"] / curve["budget"], 12.001, ilvl)


class CommittedLockTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.picks = S.parse_lock(S.LOCK_PATH.read_text(encoding="utf-8"))
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items",
                                  ids_cfg=source.load_ids(TOOL_ROOT / "source" / "ids.yaml"))
        cls.decls = {entry["id"]: entry["_decl"] for entry in merged["item_declarations"]}
        cls.in_set = {key for entry in merged["item_set_declarations"] if entry["id"][0] == "set"
                      for key in entry["_decl"].items}

    def test_every_line_names_a_declaration_it_fits(self):
        # Quest rewards (qr_) need the live rows to load, so quest_rewards.lock stands in for their declarations.
        from lib import quest_rewards

        rewards = {f"qr_{entry}" for entry in quest_rewards.parse_lock(
            quest_rewards.LOCK_PATH.read_text(encoding="utf-8"))}
        for key, pick in self.picks.items():
            if key in rewards:
                continue
            self.assertIn(key, self.decls)
            self.assertIsNone(S.problem(pick, self.decls[key]), key)

    def test_sets_and_hard_mode_items_stay_as_declared(self):
        for key in self.picks:
            self.assertNotIn(key, self.in_set)
            if key in self.decls:
                self.assertNotIn("hard_mode", self.decls[key].ladder.name, key)


if __name__ == "__main__":
    unittest.main()
