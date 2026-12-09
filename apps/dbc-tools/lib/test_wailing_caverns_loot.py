"""
Wailing Caverns build, WP L: the declarations in source/items/wailing_caverns_loot.py (item keys from
wailing_caverns_pit.py, wailing_caverns_chasm.py and wailing_caverns_hard_mode.py, the gear stage) and the dungeon
file's own-loot flag.

The nine encounters (Lady Anacondra, Kresh, Lord Cobrahn, Lord Pythas, Skum, the Deviate Faerie Dragon, Lord Serpentis,
Verdan the Everliving, Mutanus the Devourer): each list at the Normal tier on the normal lootid and the Heroic tier on
the heroic body's own lootid, the lists the gear stage assigned (52 items, the Seedcloud Buckler cut), the Snakeskin Bag
an extra 10% row outside Lady Anacondra's group, the Gloves of the Fang off the Druid of the Fang, Mutanus's hard mode
list as a LootMode 2 group on his heroic lootid, the quest drops, cloth and the rare's world reference untouched. The
rows themselves (and their rules and rendering) are test_loot_tables.py's; the real plan (tiers, the live stock groups)
is `generate.py --check`'s.

`test_no_chest_lists_an_item_twice` is the BRD duplicate-item rule: a loot table keyed (Entry, Item) that reaches one
item through two groups could hand it out twice, and a duplicate key fails db-import partway. Wailing Caverns has no
chest or pool, so it checks every lootid's groups and every pending Wailing Caverns rev.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_loot.py
"""

from __future__ import annotations

import ast
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_wailing_caverns_chasm_items as chasm  # noqa: E402
from lib import test_wailing_caverns_pit_items as pit  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.heroic_templates import LOCK_PATH, parse_lock  # noqa: E402

DUNGEON = TOOL_ROOT / "source" / "world" / "dungeons" / "wailing_caverns.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "wailing_caverns_loot.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"

# normal lootid (the boss's entry) -> (the gear stage's boss constant, the stock group 1 rows the list replaces).
# Live creature_loot_template 2026-12-09: every group 1 holds only the boss's stock list items (and the two rows named
# in DROPPED below).
BOSSES = {
    3671: (pit.ANACONDRA, {5404, 10412, 6446}),
    3653: (pit.KRESH, {6447, 13245}),
    3669: (pit.COBRAHN, {6460, 6465, 10410}),
    3670: (chasm.PYTHAS, {6472, 6473}),
    3674: (chasm.SKUM, {6448, 6449}),
    5912: (chasm.RARE_DRAGON, {5243, 6632}),
    3673: (chasm.SERPENTIS, {5970, 6459, 6469, 10411}),
    5775: (chasm.VERDAN, {6629, 6630, 6631}),
    3654: (pit.MUTANUS, {6461, 6463, 6627}),
}
NAMES = {
    3671: "Lady Anacondra", 3653: "Kresh", 3669: "Lord Cobrahn", 3670: "Lord Pythas", 3674: "Skum",
    5912: "Deviate Faerie Dragon", 3673: "Lord Serpentis", 5775: "Verdan the Everliving", 3654: "Mutanus the Devourer",
}
SIZES = {3671: 5, 3653: 6, 3669: 6, 3670: 6, 3674: 6, 5912: 3, 3673: 6, 5775: 6, 3654: 8}
# The live groups of each normal lootid (the same SELECT): the list group 1, group 0 the cloth, food and quest rows,
# Verdan's herbs in group 2, the rare's world reference in group 5.
LIVE_GROUPS = {3671: {0, 1}, 3653: {0, 1}, 3669: {0, 1}, 3670: {0, 1}, 3674: {0, 1}, 5912: {0, 1, 5}, 3673: {0, 1},
               5775: {0, 1, 2}, 3654: {0, 1}}
LIST_GROUP = 1
ANACONDRA, MUTANUS = 3671, 3654
SNAKESKIN_BAG = 6446
SEEDCLOUD_BUCKLER = 6630
DROPPED = {3671: (SNAKESKIN_BAG,), 5775: (SEEDCLOUD_BUCKLER,)}
SNAKESKIN_GROUP = 2
HARD_MODE_GROUP = 2
HARD_MODE_KEYS = {"wc_hm_fragment_of_nightmare", "wc_hm_the_devourers_maw", "wc_hm_waking_light"}
DRUID_OF_THE_FANG = 3840
GLOVES = "wc_gloves_of_the_fang"
GLOVES_ENTRY = 10413
# The rows that stay: the quest drops (the four Gems 100% quest required, the Deviate Hide 80%, the Glowing Shard),
# cloth, food, Verdan's herbs and the rare's world reference are never named by a declaration.
KEPT_ROWS = {9738, 9739, 9740, 9741, 6443, 10441, 2589, 2592, 1179, 4537, 765, 785, 2447, 2449, 2450, 2452, 2453}
KEPT_REFERENCES = {1000219}


def _gear_lists() -> dict[str, set[str]]:
    out: dict[str, set[str]] = {}
    for module in (pit, chasm):
        for key, (boss, _stock, _stats) in module.LIST.items():
            out.setdefault(boss, set()).add(key)
    return out


def _declarations() -> tuple[dict, list[L.LootDecl]]:
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine = [e["_decl"] for e in merged["loot_declarations"]
                if Path(registry.declared_in(e) or "").name == "wailing_caverns_loot.py"]
    finally:
        registry.stop_provenance()
    return merged, mine


def _heroic_table(text: str) -> dict[int, int]:
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.M | re.S)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


class LootDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"].startswith("wc_")}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls
                     if d.listing and not d.removal and d.chance is None}
        cls.chance_rows = [d for d in cls.decls if d.chance is not None]
        cls.row_removals = [d for d in cls.decls if d.row_removal]
        cls.gear = _gear_lists()
        cls.heroic_id = _heroic_table(DUNGEON.read_text(encoding="utf-8"))

    def _list_of(self, lootid: int) -> L.LootDecl:
        return self.lists[(lootid, LIST_GROUP)]

    # --- the lists -------------------------------------------------------------------------------------------------

    def test_each_boss_list_is_the_gear_stages_list_at_both_difficulties(self):
        for normal, (boss, _rows) in BOSSES.items():
            keys = set(self.gear[boss])
            for lootid, tier in ((normal, "normal"), (self.heroic_id[normal], "heroic")):
                with self.subTest(boss=boss, lootid=lootid):
                    decl = self.lists[(lootid, LIST_GROUP)]
                    self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode),
                                     (tier, 1, None, L.LOOT_MODE_DEFAULT))
                    self.assertEqual(set(decl.items), keys)
                    self.assertEqual(len(decl.items), len(keys))
                    self.assertTrue(keys <= set(self.items))
                    self.assertEqual(set(decl.replaces_items), set(DROPPED.get(normal, ())))
                    self.assertEqual(decl.replaces_references, ())

    def test_list_sizes_are_the_docs_boss_list_rows(self):
        sizes = {lootid: len(self._list_of(lootid).items) for lootid in BOSSES}
        self.assertEqual(sizes, SIZES)
        self.assertEqual(sum(sizes.values()), 52)  # the approved list: 21 alters + 30 adds + the moved Gloves

    def test_every_gear_list_item_is_dropped_by_exactly_one_list(self):
        seen: dict[str, int] = {}
        for lootid in BOSSES:
            for key in self._list_of(lootid).items:
                self.assertNotIn(key, seen, f"{key} on {lootid} and {seen.get(key)}")
                seen[key] = lootid
        everything = set().union(*self.gear.values())
        self.assertEqual(set(seen), everything)
        self.assertEqual(len(everything), 52)

    def test_the_two_difficulties_use_the_same_group(self):
        for normal in BOSSES:
            self.assertIn((normal, LIST_GROUP), self.lists)
            self.assertIn((self.heroic_id[normal], LIST_GROUP), self.lists)

    def test_the_list_replaces_the_live_group_one_in_place(self):
        """Every live group 1 held only the boss's declared stock items (plus the bag and the buckler, named in
        `replaces_items`): the list takes group 1, and no live group above or beside it is a generic pool."""
        for normal, (_boss, rows) in BOSSES.items():
            with self.subTest(lootid=normal):
                declared = {self.items[k].base for k in self._list_of(normal).items if self.items[k].base}
                declared -= {GLOVES_ENTRY}  # the Gloves come from the Druid of the Fang's group 0, not from a group 1
                self.assertEqual(rows, declared | set(DROPPED.get(normal, ())), "the live group 1 rows")
                self.assertIn(LIST_GROUP, LIVE_GROUPS[normal])

    def test_stock_items_keep_their_stock_entries_as_the_normal_tier(self):
        """23 of the 52 are stock items (`base=`: the stock entry is the Normal tier; the docs say 21 alters and 30
        adds, a miscount: the gear stage's item tests pin 11 + 12 stock and 14 + 15 new), the other 29 are new."""
        keys = {k for lootid in BOSSES for k in self._list_of(lootid).items}
        stock = {k for k in keys if self.items[k].base}
        self.assertEqual((len(stock), len(keys - stock)), (23, 29))
        bases = {self.items[k].base for k in stock}
        self.assertEqual(len(bases), 23)
        self.assertNotIn(SEEDCLOUD_BUCKLER, bases)
        self.assertNotIn(SNAKESKIN_BAG, bases)

    def test_the_seedcloud_buckler_is_cut_and_the_stock_rows_named_in_replaces_exist_nowhere_as_items(self):
        declared_bases = {d.base for d in self.items.values() if d.base}
        self.assertNotIn(SEEDCLOUD_BUCKLER, declared_bases)
        self.assertNotIn(SNAKESKIN_BAG, declared_bases)
        self.assertEqual(self._list_of(5775).replaces_items, (SEEDCLOUD_BUCKLER,))

    # --- the Snakeskin Bag ------------------------------------------------------------------------------------------

    def test_the_snakeskin_bag_is_an_extra_ten_percent_row_outside_the_list_on_both_difficulties(self):
        got = sorted((d.lootid, d.group, d.chance, d.loot_mode, d.item_entry, d.reference) for d in self.chance_rows)
        want = sorted((lootid, SNAKESKIN_GROUP, 10.0, L.LOOT_MODE_DEFAULT, SNAKESKIN_BAG, None)
                      for lootid in (ANACONDRA, self.heroic_id[ANACONDRA]))
        self.assertEqual(got, want)
        for decl in self.chance_rows:
            self.assertNotEqual(decl.group, LIST_GROUP)
            self.assertNotIn(decl.group, LIVE_GROUPS[ANACONDRA])
            self.assertEqual(decl.replaces_items, ())

    # --- the Gloves of the Fang -------------------------------------------------------------------------------------

    def test_the_gloves_of_the_fang_are_cobrahns_and_leave_the_druid_of_the_fang(self):
        self.assertIn(GLOVES, self._list_of(3669).items)
        self.assertIn(GLOVES, self._list_of(self.heroic_id[3669]).items)
        self.assertEqual(self.items[GLOVES].base, GLOVES_ENTRY)
        self.assertEqual([(d.lootid, d.group, d.rows, d.ref_rows) for d in self.row_removals],
                         [(DRUID_OF_THE_FANG, 0, (GLOVES_ENTRY,), ())])
        # the heroic Druid reads the normal lootid (one removal covers both): no declaration names its heroic entry
        self.assertNotIn(DRUID_OF_THE_FANG, self.heroic_id.values())
        self.assertNotIn(self.heroic_id[DRUID_OF_THE_FANG], {d.lootid for d in self.decls})
        # no other boss's list carries the Gloves
        self.assertEqual([k for k, d in self.lists.items() if GLOVES in d.items],
                         [(3669, LIST_GROUP), (self.heroic_id[3669], LIST_GROUP)])

    # --- the hard mode ----------------------------------------------------------------------------------------------

    def test_the_hard_mode_is_a_loot_mode_two_group_on_mutanus_heroic_lootid_only(self):
        hard = [d for d in self.decls if d.loot_mode != L.LOOT_MODE_DEFAULT]
        self.assertEqual(len(hard), 1)
        decl = hard[0]
        self.assertEqual((decl.lootid, decl.group, decl.tier, decl.loot_mode, decl.picks, decl.reference,
                          decl.hard_mode_only),
                         (self.heroic_id[MUTANUS], HARD_MODE_GROUP, "heroic_hm", L.LOOT_MODE_HARD_MODE_1, 1, None,
                          False))
        self.assertEqual(set(decl.items), HARD_MODE_KEYS)
        self.assertEqual(len(decl.items), 3)
        self.assertTrue(set(decl.items) <= set(self.items) | {e["id"] for e in self.merged["item_declarations"]})
        # his heroic default list is still there, the hard mode item drops on top of it
        self.assertIn((self.heroic_id[MUTANUS], LIST_GROUP), self.lists)
        # the normal lootid has no hard mode group (heroic only)
        self.assertEqual([d for d in self.decls if d.lootid == MUTANUS and d.loot_mode != L.LOOT_MODE_DEFAULT], [])

    def test_the_hard_mode_items_are_the_gear_stages_three(self):
        keys = {e["id"] for e in self.merged["item_declarations"] if e["id"].startswith("wc_hm_")}
        self.assertEqual(keys, HARD_MODE_KEYS)

    def test_the_hard_mode_group_does_not_collide_with_a_live_group_of_mutanus(self):
        self.assertNotIn(HARD_MODE_GROUP, LIVE_GROUPS[MUTANUS])

    # --- the only lootids that are declared ---------------------------------------------------------------------------

    def test_only_the_nine_bosses_the_druid_and_their_heroic_lootids_are_named(self):
        named = {d.lootid for d in self.decls if d.lootid}
        want = set(BOSSES) | {self.heroic_id[b] for b in BOSSES} | {DRUID_OF_THE_FANG}
        self.assertEqual(named, want)

    def test_no_declaration_cuts_a_quest_row_cloth_or_the_world_reference(self):
        cut = {item for d in self.decls if d.row_removal for item in d.rows}
        cut |= {item for d in self.decls for item in d.replaces_items}
        self.assertEqual(cut, {GLOVES_ENTRY, SNAKESKIN_BAG, SEEDCLOUD_BUCKLER})
        self.assertFalse(cut & KEPT_ROWS)
        self.assertFalse({d.reference for d in self.decls if d.reference} & KEPT_REFERENCES)
        self.assertFalse([d for d in self.decls if d.removal or d.pool_removal or d.pool_decl or d.copy_only])
        self.assertFalse([d for d in self.decls if d.replaces_references])

    def test_no_pool_is_declared_and_the_ectoplasm_and_kit_units_carry_nothing(self):
        self.assertEqual([d for d in self.decls if d.pool_decl or d.reference], [])
        kit = {5763, 301770, 301790, 301791, 301792, 301754, 301812}
        self.assertFalse(kit & {d.lootid for d in self.decls})

    def test_no_declaration_names_a_set_token(self):
        for decl in self.decls:
            for key in decl.items:
                self.assertTrue(key.startswith("wc_"), key)

    def test_the_heroic_lists_are_the_normal_lists(self):
        for normal in BOSSES:
            self.assertEqual(self._list_of(normal).items, self._list_of(self.heroic_id[normal]).items)


class HeroicLootidTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = DUNGEON.read_text(encoding="utf-8")
        cls.heroic_id = _heroic_table(cls.text)
        found = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*\(([\d,\s]+)\)\s*$", cls.text, re.M)
        cls.own = {int(x) for x in found[1].split(",") if x.strip()} if found else set()

    def test_the_dungeon_file_flag_is_on(self):
        self.assertRegex(self.text, r"(?m)^_HEROIC_BOSS_OWN_LOOT\s*=\s*True\s*$")

    def test_the_dungeon_file_gives_the_nine_bosses_their_own_lootid_and_nothing_else(self):
        self.assertEqual(self.own, set(BOSSES))

    def test_the_loot_file_reads_the_dungeon_files_heroic_table(self):
        text = LOOT_FILE.read_text(encoding="utf-8")
        self.assertIn("HEROIC_ID[_normal]", text)
        self.assertIn("_HEROIC_ID = ", text)
        self.assertEqual(sorted(n for n in BOSSES if n not in self.heroic_id), [])

    def test_the_heroic_lootids_are_the_dungeon_files_predicted_mint(self):
        """The heroic lootids are PREDICTIONS (`_HEROIC_ID` of source/world/dungeons/wailing_caverns.py: the first write
        run mints the heroic entries in normal-entry order from 310728; test_wailing_caverns_heroic.py recomputes the
        table). The loot file reads that table, so a reconciled table moves the declarations with it; this test fails
        loudly BEFORE the write run if another branch appended lines to source/world/heroic_ids.lock first."""
        lock = parse_lock(LOCK_PATH.read_text(encoding="utf-8"))
        fix = ("The heroic ids are predictions and the mint has shifted. Fix: take the real heroic entry of each unit "
               "from source/world/heroic_ids.lock and update `_HEROIC_ID` in source/world/dungeons/wailing_caverns.py "
               "(this WP's lists read it).")
        pairs = {normal: self.heroic_id[normal] for normal in BOSSES}
        ours = {normal: lock.pairs[normal] for normal in pairs if normal in lock.pairs}
        if ours:  # after the write run: the lock is the truth
            for normal, heroic in pairs.items():
                if normal in ours:
                    self.assertEqual(ours[normal], heroic, f"creature {normal}: lock says {ours[normal]}. {fix}")
        else:  # before it: nothing of ours is in the lock and the first mint is 310728
            taken = sorted(h for h in lock.pairs.values() if h >= 310728)
            self.assertEqual(taken, [], f"the lock already holds ids from 310728 ({taken[:3]}...) but none of the "
                                        f"Wailing Caverns creatures. {fix}")

    def test_the_predicted_lootids_are_the_stock_set_in_entry_order(self):
        stock = sorted(n for n in self.heroic_id if n < 300000)
        self.assertEqual([self.heroic_id[n] for n in stock], list(range(310728, 310728 + len(stock))))


class DuplicateItemTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"].startswith("wc_")}

    def test_no_chest_lists_an_item_twice(self):
        # Wailing Caverns has no chest and no pool; the rule still holds for what it has. creature_loot_template is
        # keyed (Entry, Item, Reference, GroupId) and the engine skips a duplicate only inside one group, so an item
        # reachable through two groups of one lootid could drop twice, and a duplicate key fails db-import partway
        # (the BRD / Dire Maul LESSONS): every lootid's groups name an item once.
        by_lootid: dict[int, list[tuple[int, str]]] = {}
        for decl in self.decls:
            if decl.chance is not None:
                by_lootid.setdefault(decl.lootid, []).append((decl.group, f"entry {decl.item_entry}"))
            elif decl.listing and not decl.removal:
                for key in decl.items:
                    stock = self.items[key].base if key in self.items else None
                    by_lootid.setdefault(decl.lootid, []).append((decl.group, f"entry {stock}" if stock else key))
        for lootid, reached in by_lootid.items():
            names = [name for _group, name in reached]
            self.assertEqual(len(names), len(set(names)), f"lootid {lootid} can drop an item through two groups")
        # no declared pool, and no chest or pool row of ours in a pending rev
        self.assertEqual([d for d in self.decls if d.pool_decl], [])
        row = re.compile(r"\(\s*(\d+)\s*,\s*(\d+)\s*,")
        for path in sorted(PENDING.glob("*wailing*.sql")):
            text = path.read_text(encoding="utf-8")
            for table in ("gameobject_loot_template", "item_loot_template", "reference_loot_template",
                          "creature_loot_template"):
                seen: set[tuple[str, str]] = set()
                for statement in re.findall(rf"INSERT INTO `{table}`[^;]*;", text, re.S):
                    values = statement.split("VALUES", 1)[-1]
                    for entry, item in row.findall(values):
                        self.assertNotIn((entry, item), seen, f"{path.name}: {table} ({entry}, {item}) twice")
                        seen.add((entry, item))

    def test_a_list_item_is_on_no_other_group_of_its_lootid(self):
        for decl in self.decls:
            if decl.chance is None and decl.listing and not decl.removal:
                rivals = [d for d in self.decls if d.lootid == decl.lootid and d.group != decl.group
                          and set(d.items) & set(decl.items)]
                self.assertEqual(rivals, [], decl.where)

    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in (LOOT_FILE, Path(__file__)):
            text = path.read_text(encoding="utf-8")
            for number, line in enumerate(text.split("\n"), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number}")
            self.assertTrue(text.endswith("\n"), path.name)
            self.assertNotIn(chr(0x2014), text, f"{path.name}: no em dashes")
            self.assertNotIn("\t", text, path.name)


if __name__ == "__main__":
    unittest.main()
