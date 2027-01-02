"""
The second set of Scarlet Monastery dungeon quests ("Dungeon quests" in docs/dungeons/scarlet-monastery-rework.md,
approved 2027-01-02): rev_dungeon_quests_scarlet_monastery_2.sql, x_dungeon_quests_sm2_scarlet_monastery.py and the
four quest items' client rows.

Run from apps/dbc-tools:

    python3 -m pytest -q lib/test_scarlet_monastery_quests_2.py
"""

from __future__ import annotations

import csv
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib.test_hard_mode_item_effects import _load_items_registry, materialized_tier_stats  # noqa: E402

SQL = TOOL_ROOT.parents[1] / "data/sql/updates/pending_db_world/rev_dungeon_quests_scarlet_monastery_2.sql"
ID_LOCK = TOOL_ROOT / "source/items/item_ids.lock"
PREFIX = "smq2_"
FIRST_ID = 77647
GREEN, BLUE = 2, 3

# quest: (agent, item level, quality, number of choices), in mint order
QUESTS = {
    90132: (300923, 38, GREEN, 3),
    90133: (300923, 38, BLUE, 3),
    90134: (300925, 43, GREEN, 3),
    90135: (300925, 43, GREEN, 3),
    90136: (300925, 43, BLUE, 5),
    90137: (300926, 45, GREEN, 3),
    90138: (300926, 45, GREEN, 3),
}
# quest item: (the boss that drops it, its quest); 5538 is the stock Vorrel's Wedding Ring
DROPS = {70940: (300940, 90134), 70941: (300942, 90135), 70942: (300946, 90137), 70943: (4542, 90138),
         5538: (3983, 1051)}


def _choices() -> dict[int, list[int]]:
    """quest: the item ids its choice should hold, in slot order."""
    out, next_id = {}, FIRST_ID
    for quest, (_agent, _ilvl, _quality, count) in QUESTS.items():
        out[quest] = list(range(next_id, next_id + count))
        next_id += count
    return out


class TestSql(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        text = SQL.read_text(encoding="utf-8")
        cls.code = "\n".join(line for line in text.splitlines() if not line.startswith("--"))

    def test_the_choices(self):
        rows = dict(re.findall(r"^\((901\d\d), 2, ([\d, ]+),$", self.code, re.M))
        self.assertEqual({int(q) for q in rows}, set(QUESTS))
        for quest, ids in _choices().items():
            values = [int(v) for v in rows[str(quest)].split(", ")]
            slots = values[7:17]   # after QuestLevel, MinLevel, sort, info, XP, money, flags
            want = [v for i in ids for v in (i, 1)]
            self.assertEqual(slots, want + [0] * (10 - len(want)), quest)
            self.assertEqual(values[17:], [0], "AllowableRaces")
            self.assertEqual(values[0] + 5, QUESTS[quest][1], "item level = quest level + 5")

    def test_every_choice_has_a_name_guard(self):
        names = {decl.name for key, decl in _declarations() if key.startswith(PREFIX)}
        guards = re.findall(r"`entry` = (\d+) AND `name` = '((?:[^']|'')*)'", self.code)
        self.assertEqual([int(i) for i, _ in guards], [i for ids in _choices().values() for i in ids])
        self.assertEqual({n.replace("''", "'") for _, n in guards}, names)

    def test_the_drops(self):
        rows = re.findall(r"^\((\d+), (\d+), 0, 100, 1, 1, 0, 1, 1, '", self.code, re.M)
        self.assertEqual({int(item): int(boss) for boss, item in rows}, {i: boss for i, (boss, _q) in DROPS.items()})

    def test_the_agents(self):
        want = sorted([(300923, 1051), *((agent, quest) for quest, (agent, *_rest) in QUESTS.items())])
        for table in ("creature_queststarter", "creature_questender"):
            insert = re.search(rf"INSERT INTO `{table}` \(`id`, `quest`\) VALUES\n(.*?);", self.code, re.S).group(1)
            self.assertEqual(sorted((int(a), int(q)) for a, q in re.findall(r"\((\d+), (\d+)\)", insert)), want)
            self.assertIn(f"DELETE FROM `{table}` WHERE `id` = 300925 AND `quest` = 1048;", self.code)

    def test_the_text_has_no_dashes(self):
        self.assertNotRegex(SQL.read_text(encoding="utf-8"), "[\u2013\u2014]")


def _declarations():
    return [(e["id"], e["_decl"]) for e in _load_items_registry().item_declarations]


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.all = _declarations()
        cls.mine = [(key, decl) for key, decl in cls.all if key.startswith(PREFIX)]

    def test_level_and_quality(self):
        want = [(ilvl, quality) for _a, ilvl, quality, count in QUESTS.values() for _ in range(count)]
        self.assertEqual([(d.ilvl, d.quality) for _k, d in self.mine], want)

    def test_stats(self):
        """Greens one secondary, blues two; a ring, neck or caster piece has no tank stat; every stat is a point."""
        stats = materialized_tier_stats(dict(self.mine))
        for key, decl in self.mine:
            with self.subTest(key=key):
                self.assertEqual(decl.primary_share, 0 if decl.primary is None else 8000 if decl.quality == GREEN
                                 else 6000)
                if decl.primary in (None, "Intellect (Solo)", "Spirit (Solo)"):
                    self.assertNotRegex(decl.secondary, "Dodge|Parry|Block")
                for got in stats[key].values():
                    self.assertGreaterEqual(min(got.values()), 1, got)
                    self.assertEqual(len(got), (1 if decl.quality == GREEN else 2) + (decl.primary is not None), got)

    def test_names_and_looks_are_unique(self):
        names = [d.name for _k, d in self.all if d.name]
        likes = [d.like for _k, d in self.all]
        for key, decl in self.mine:
            self.assertEqual((names.count(decl.name), likes.count(decl.like)), (1, 1), key)

    def test_the_minted_ids(self):
        minted = re.findall(rf"^(\d+) ({PREFIX}\w+) normal\b", ID_LOCK.read_text(encoding="utf-8"), re.M)
        self.assertEqual([(int(i), key) for i, key in minted],
                         [(FIRST_ID + n, key) for n, (key, _d) in enumerate(self.mine)])

    def test_the_quest_items_client_rows_match_the_sql(self):
        with open(TOOL_ROOT / "source/items.csv", encoding="utf-8", newline="") as f:
            client = {int(r["id"]): r for r in csv.DictReader(f)}
        sql = SQL.read_text(encoding="utf-8")
        for item in (i for i in DROPS if i != 5538):
            display = re.search(rf"^\({item}, 12, 0, -1, '(?:[^']|'')*', (\d+), 1, 2048,", sql, re.M).group(1)
            self.assertEqual((client[item]["class_id"], client[item]["display_info_id"]), ("12", display), item)


if __name__ == "__main__":
    unittest.main()
