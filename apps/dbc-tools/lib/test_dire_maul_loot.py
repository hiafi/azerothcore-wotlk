"""
Dire Maul build, WP L: the declarations in source/items/dire_maul_loot.py (item keys from dire_maul_east.py,
dire_maul_west.py, dire_maul_north_1.py, dire_maul_north_2.py and dire_maul_hard_mode.py, the gear stage) and the
chest rows of data/sql/updates/pending_db_world/rev_loot_dire_maul.sql.

The fifteen encounters (Zevrim, Hydrospawn, Lethtendris, Alzzin, Tendris, Illyanna, Kalendris, the Prince, Immol'thar,
Mol'dar, Kreeg, Fengus, Slip'kik, Kromcrush and King Gordok with Cho'Rush's four): each list at the Normal tier on the
normal lootid and the Heroic tier on the heroic body's own lootid, the lists the gear stage assigned (116 items;
Pimgib's Collar is Pimgib's own 14% row on both tiers, user R4 A and R9 A), the stock reference lists and rows
cut, the quest drops,
keys, cloth and world reference groups untouched; the chest pools (`loot_pool()`) and the chest rows: the five yield
chests and their heroic entries, the three hard mode chests and the Gordok Tribute. The rows themselves (and their
rules and rendering) are test_loot_tables.py's; the real plan (tiers, the live stock groups) is `generate.py
--check`'s.

`test_no_chest_lists_an_item_twice` is the BRD duplicate-item rule: gameobject_loot_template is keyed (Entry, Item), and
a chest that reaches one item through two groups could hand it out twice.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_loot.py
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

from lib import test_dire_maul_east_items as east  # noqa: E402
from lib import test_dire_maul_north_1_items as north_1  # noqa: E402
from lib import test_dire_maul_north_2_items as north_2  # noqa: E402
from lib import test_dire_maul_west_items as west  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.heroic_templates import LOCK_PATH, parse_lock  # noqa: E402

DUNGEON = TOOL_ROOT / "source" / "world" / "dungeons" / "dire_maul.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "dire_maul_loot.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
LOOT_SQL = PENDING / "rev_loot_dire_maul.sql"
S0_SQL = PENDING / "rev_1796649619562447529.sql"

# boss lootid -> (gear stage boss constant, the list's group, the live group 1 rows an in-place list replaces or None).
# The group is the first one the live normal rows leave free above the generic Libram group, except where the live
# group 1 holds only declared items (SELECT of creature_loot_template 2026-12-07).
LISTS = {
    11490: (east.ZEVRIM, 1, {18306, 18308, 18313, 18319, 18323}),
    13280: (east.HYDROSPAWN, 1, {18305, 18307, 18317, 18322, 18324}),
    14327: (east.LETHTENDRIS, 1, {18301, 18302, 18311, 18325}),
    11492: (east.ALZZIN, 1, None),
    11489: (west.TENDRIS, 1, {18352, 18353, 18390, 18393}),
    11488: (west.ILLYANNA, 1, {18347, 18349, 18383, 18386}),
    11487: (west.KALENDRIS, 1, {18350, 18351, 18371, 18374, 18397}),
    11486: (west.PRINCE, 2, None),
    11496: (west.IMMOLTHAR, 2, None),
    14326: (north_1.MOLDAR, 2, None),
    14322: (north_1.KREEG, 2, None),
    14321: (north_1.FENGUS, 1, {18450, 18451, 18458, 18459, 18460, 18462, 18463, 18464}),
    14323: (north_2.SLIPKIK, 2, None),
    14325: (north_2.KROMCRUSH, 1, {18502, 18503, 18505, 18507}),
    11501: (north_2.GORDOK, 2, None),
}
# the live groups of each normal lootid (the same SELECT)
LIVE_GROUPS = {
    11490: {0, 1}, 13280: {0, 1, 2}, 14327: {0, 1}, 11492: {0}, 11489: {0, 1, 2}, 11488: {0, 1, 2}, 11487: {0, 1, 2},
    11486: {0, 1}, 11496: {0, 1}, 14326: {0, 1}, 14322: {0, 1}, 14321: {0, 1, 2}, 14323: {0, 1}, 14325: {0, 1, 2},
    11501: {0, 1},
}
SIZES = {
    11490: 6, 13280: 6, 14327: 4, 11492: 10, 11489: 5, 11488: 4, 11487: 5, 11486: 11, 11496: 10, 14326: 9, 14322: 6,
    14321: 9, 14323: 8, 14325: 8, 11501: 15,
}
GEAR = (east, west, north_1, north_2)
COLLAR = "dmaul_pimgibs_collar"
PIMGIB = 14349
PIMGIBS_COLLAR = 18354
LIVE_PIMGIB_GROUPS = {0, 2}  # live creature_loot_template groups of 14349 (SELECT 2026-12-07)
COLLAR_POOL = 1700974  # the one-item pool of the Collar's Heroic tier (the hand SQL row of heroic Pimgib)
GORDOK_MASTIFF = 13036
MASTIFF_MOVED_ITEMS = {18475, 18477, 18479, 18528, 18530, 18533}
FERRA = 14308
CHORUSH = 14324
PUSILLIN = 14354
CRESCENT_KEY = 18249
KREEGS_MUG = 18425

# The stock lists that were reference rows in group 0 (Chance 100) and the lootids that held them.
STOCK_LISTS = {11492: 35017, 11486: 35021, 11496: 35020, 11501: 35019, 14326: 35018, 14323: 35018}
# The 20 stock tribute chest items, by the list they moved to (hub ruling 120).
TRIBUTE_MOVED = {
    14326: {18495, 18499, 18529, 18531, 18537},   # five to Mol'dar
    14321: {18476, 18477, 18478, 18482, 18500},   # five to Fengus
    14325: {18480, 18481, 18530, 18533},          # four to Kromcrush
    14323: {18475, 18479, 18532},                 # three to Slip'kik
    14322: {18528},                               # one to Kreeg
    11501: {18534, 18538},                        # two to the King
}
# The rows that stay: quest drops (Lethtendris's Web 100% quest required, Ogre Warbeads 80%), the keys, the Libram
# groups and the other group 0 rows are never named by a declaration.
KEPT_ROWS = {18426, 21982, 18268, 18250, 18266, 14047, 8948, 10286, 22529, 24345, 18332, 18333, 18334, 18640, 4595}
KEPT_REFERENCES = {35016, 35029, 24016, 24018, 24020, 24033}

HENCHMEN = {  # chest index -> (lootid, Normal pool, Heroic pool, S0's Normal chest, the Heroic chest)
    "moldar": (14326, 1700960, 1700961, 301490, 301520),
    "kreeg": (14322, 1700962, 1700963, 301491, 301521),
    "fengus": (14321, 1700964, 1700965, 301492, 301522),
    "slipkik": (14323, 1700966, 1700967, 301493, 301523),
    "kromcrush": (14325, 1700968, 1700969, 301494, 301524),
}
KING_POOL = 1700970
HARD_MODE_CHESTS = {301495: (1700971, "alzzin"), 301496: (1700972, "immolthar"), 301497: (1700973, "king")}
TRIBUTE = 16577
POOL_RANGE = range(1700960, 1701000)


def _gear_lists() -> dict[str, set[str]]:
    out: dict[str, set[str]] = {}
    for module in GEAR:
        for key, (boss, _stock, _stats) in module.LIST.items():
            out.setdefault(boss, set()).add(key)
    return out


def _declarations() -> tuple[dict, list[L.LootDecl]]:
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine = [e["_decl"] for e in merged["loot_declarations"]
                if Path(registry.declared_in(e) or "").name == "dire_maul_loot.py"]
    finally:
        registry.stop_provenance()
    return merged, mine


def _parse_rows(text: str, table: str) -> list[list]:
    """The value tuples of every `INSERT INTO <table> ... VALUES ...;` statement: ints, floats and quoted strings."""
    rows: list[list] = []
    for statement in re.findall(rf"INSERT INTO `{table}`.*?;\n", text + "\n", re.S):
        body = statement.split("VALUES", 1)[1]
        body = body.split("ON DUPLICATE KEY UPDATE", 1)[0]
        pos = 0
        while True:
            start = body.find("(", pos)
            if start < 0:
                break
            row: list = []
            i = start + 1
            token = ""
            while True:
                ch = body[i]
                if ch == "'":
                    j = i + 1
                    value = ""
                    while True:
                        if body[j] == "'" and body[j + 1:j + 2] == "'":
                            value += "'"
                            j += 2
                        elif body[j] == "'":
                            break
                        else:
                            value += body[j]
                            j += 1
                    row.append(value)
                    i = j + 1
                    token = ""
                    continue
                if ch in ",)":
                    if token.strip():
                        row.append(float(token) if "." in token else int(token))
                    token = ""
                    if ch == ")":
                        break
                else:
                    token += ch
                i += 1
            rows.append(row)
            pos = i + 1
    return rows


class LootDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"].startswith("dmaul_")}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls if d.listing and not d.removal and d.chance is None}
        cls.group_removals = {(d.lootid, d.group): d for d in cls.decls if d.removal}
        cls.row_removals = {(d.lootid, d.group): d for d in cls.decls if d.row_removal}
        cls.pool_removals = {d.reference: d for d in cls.decls if d.pool_removal}
        cls.pools = {d.reference: d for d in cls.decls if d.pool_decl}
        cls.gear = _gear_lists()
        text = DUNGEON.read_text(encoding="utf-8")
        found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.M | re.S)
        cls.heroic_id = ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}

    def _list_of(self, lootid: int):
        return self.lists[(lootid, LISTS[lootid][1])]

    # --- the lists -------------------------------------------------------------------------------------------------

    def test_each_boss_list_is_the_gear_stages_list_at_both_difficulties(self):
        for normal, (boss, group, _rows) in LISTS.items():
            keys = set(self.gear[boss]) - {COLLAR}
            for lootid, tier in ((normal, "normal"), (self.heroic_id[normal], "heroic")):
                with self.subTest(boss=boss, lootid=lootid):
                    decl = self.lists[(lootid, group)]
                    self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode),
                                     (tier, 1, None, L.LOOT_MODE_DEFAULT))
                    self.assertEqual(set(decl.items), keys)
                    self.assertEqual(len(decl.items), len(keys))
                    self.assertTrue(keys <= set(self.items))

    def test_list_sizes_are_the_docs_boss_list_rows(self):
        sizes = {lootid: len(self._list_of(lootid).items) for lootid in LISTS}
        self.assertEqual(sizes, SIZES)
        self.assertEqual(sum(sizes.values()), 116)  # the gear stage's 117 list items less Pimgib's Collar
        # the hub's "Items per boss" counts; Lethtendris's 5 is her four plus Pimgib's Collar
        docs = {11501: 15, 14323: 8, 11496: 10, 11490: 6, 11492: 10, 11488: 4, 14325: 8, 13280: 6, 14327: 5 - 1,
                11487: 5, 14322: 6, 14321: 9, 11486: 11, 11489: 5, 14326: 9}
        self.assertEqual(sizes, docs)

    def test_the_two_difficulties_use_the_same_group(self):
        for normal, (_boss, group, _rows) in LISTS.items():
            self.assertIn((normal, group), self.lists)
            self.assertIn((self.heroic_id[normal], group), self.lists)

    def test_every_gear_list_item_is_dropped_by_exactly_one_list_or_is_pimgibs_collar(self):
        seen: dict[str, int] = {}
        for lootid in LISTS:
            for key in self._list_of(lootid).items:
                self.assertNotIn(key, seen, f"{key} on {lootid} and {seen.get(key)}")
                seen[key] = lootid
        everything = set().union(*self.gear.values())
        self.assertEqual(set(seen), everything - {COLLAR})
        self.assertEqual(len(everything), 117)
        self.assertNotIn(COLLAR, seen)

    def test_pimgibs_collar_is_his_own_fourteen_percent_row_on_both_tiers(self):
        # user R4 A (his loot stays stock, no list) and R9 A (heroic Pimgib drops the Heroic tier of the Collar): the
        # Collar is on no list; the stock group 0 row is cut and returns as a group 1 loot_chance() row of the Normal
        # tier at the stock 14%, the Heroic tier is a hand SQL row into a one-item pool (no minted entry is named:
        # `check_live` refuses a loot_chance() row whose item_template row does not exist yet)
        self.assertEqual(self.items[COLLAR].base, PIMGIBS_COLLAR)
        for decl in self.decls:
            self.assertNotIn(COLLAR, [i for i in decl.items if not decl.pool_decl], decl.where)
        heroic = self.heroic_id[PIMGIB]
        chance_rows = [d for d in self.decls if d.chance is not None and d.lootid in (PIMGIB, heroic)]
        self.assertEqual([(d.lootid, d.group, d.chance, d.loot_mode, d.item_entry, d.reference) for d in chance_rows],
                         [(PIMGIB, 1, 14.0, L.LOOT_MODE_DEFAULT, PIMGIBS_COLLAR, None)])
        # the stock row leaves group 0 of the normal lootid (and with it the heroic copy of group 0): only that row
        cut = [d for d in self.decls if d.row_removal and d.lootid == PIMGIB]
        self.assertEqual([(d.group, d.rows, d.ref_rows) for d in cut], [(0, (PIMGIBS_COLLAR,), ())])
        self.assertTrue(cut[0].why)
        # his other stock rows (Dried King Bolete, Runecloth, the world reference group) are never touched
        self.assertFalse({8948, 14047, 35029} & set(cut[0].rows + cut[0].ref_rows))
        # the heroic lootid takes the copies of his other rows and declares no list of its own
        self.assertEqual([(d.group, d.copy_only) for d in self.decls if d.lootid == heroic and not d.pool_decl],
                         [(0, True)])
        # the Heroic Collar: a pool of the one item at the Heroic tier
        pool = next(d for d in self.decls if d.pool_decl and d.reference == COLLAR_POOL)
        self.assertEqual((pool.items, pool.tier), ((COLLAR,), "heroic"))

    def test_heroic_pimgibs_collar_row_is_hand_sql_into_the_collar_pool(self):
        text = LOOT_SQL.read_text(encoding="utf-8")
        rows = _parse_rows(text, "creature_loot_template")
        heroic = self._heroic_pimgib()
        # (Entry, Item, Reference, Chance, QuestRequired, LootMode, GroupId, MinCount, MaxCount, Comment)
        self.assertEqual([r[:9] for r in rows], [[heroic, COLLAR_POOL, COLLAR_POOL, 14, 0, 1, 1, 1, 1]])
        self.assertIn(f"DELETE FROM `creature_loot_template` WHERE `Entry` = {heroic} AND `GroupId` = 1;", text)
        self.assertLess(text.index("DELETE FROM `creature_loot_template`"),
                        text.index("INSERT INTO `creature_loot_template`"))
        # group 1 is free on the heroic lootid: the generated copies are groups 0 and 2 (live groups of 14349: 0, 2)
        self.assertEqual(LIVE_PIMGIB_GROUPS, {0, 2})

    def _heroic_pimgib(self) -> int:
        return self.heroic_id[PIMGIB]

    def test_stock_items_keep_their_stock_entries_as_the_normal_tier(self):
        stock = {k: decl.base for k, decl in self.items.items() if decl.base}
        for lootid in LISTS:
            keys = self._list_of(lootid).items
            on_list = {stock[k] for k in keys if k in stock}
            want = {s for module in GEAR for k, (b, s, _st) in module.LIST.items()
                    if b == LISTS[lootid][0] and s is not None and k != COLLAR}
            self.assertEqual(on_list, want, lootid)

    def test_the_twenty_stock_tribute_items_are_on_the_henchmen_and_the_kings_lists(self):
        stock = {k: decl.base for k, decl in self.items.items() if decl.base}
        self.assertEqual(sum(len(v) for v in TRIBUTE_MOVED.values()), 20)
        for lootid, entries in TRIBUTE_MOVED.items():
            on_list = {stock[k] for k in self._list_of(lootid).items if k in stock}
            self.assertLessEqual(entries, on_list, lootid)
        # Cho'Rush's four join the King, the Guards' pool is split by guard
        king = {stock[k] for k in self._list_of(11501).items if k in stock}
        self.assertLessEqual({18483, 18484, 18485, 18490}, king)

    def test_a_list_takes_the_first_free_group_or_replaces_a_group_of_declared_items_in_place(self):
        stock = {decl.base for decl in self.items.values() if decl.base}
        for lootid, (_boss, group, rows) in LISTS.items():
            with self.subTest(lootid=lootid):
                if rows is None:
                    self.assertNotIn(group, LIVE_GROUPS[lootid])
                    self.assertEqual(group, max(LIVE_GROUPS[lootid]) + 1)
                else:
                    self.assertEqual(group, 1)
                    self.assertTrue(rows <= stock, "an in-place group may hold declared items only")
                    # the replaced rows are the boss's own or the Guards' shared pool; none is a kept row
                    self.assertFalse(rows & KEPT_ROWS)

    def test_groups_two_and_above_never_swallow_the_libram_group(self):
        # the Librams (18332-18334 at 2%) sit in group 1 of the Prince, Immol'thar, Mol'dar, Kreeg, Slip'kik and the
        # King, in group 2 of Fengus and Kromcrush: a list never takes those
        libram_group_one = {11486, 11496, 14326, 14322, 14323, 11501}
        for lootid in libram_group_one:
            self.assertNotEqual(LISTS[lootid][1], 1, lootid)
        for lootid in (14321, 14325):
            self.assertNotEqual(LISTS[lootid][1], 2, lootid)

    # --- the heroic lootids ----------------------------------------------------------------------------------------

    def test_only_the_fifteen_bosses_normal_and_heroic_lootids_hold_a_list(self):
        want = {x for normal in LISTS for x in (normal, self.heroic_id[normal])}
        self.assertEqual({lootid for (lootid, _g) in self.lists}, want)
        self.assertEqual(len(self.lists), 30)

    def test_only_pimgibs_collar_rows_name_pimgib_and_nothing_names_ferra_or_a_trash_lootid(self):
        named = {d.lootid for d in self.decls if d.lootid}
        self.assertFalse(named & {FERRA, self.heroic_id[FERRA]})
        # Pimgib (R9 A): his stock Collar row cut, the Normal Collar row of group 1, the heroic copies, nothing else
        pimgib = {PIMGIB, self.heroic_id[PIMGIB]}
        self.assertEqual(sorted((d.lootid, d.group, bool(d.row_removal), d.chance, bool(d.copy_only))
                                for d in self.decls if d.lootid in pimgib),
                         sorted([(PIMGIB, 0, True, None, False), (PIMGIB, 1, False, 14.0, False),
                                 (self.heroic_id[PIMGIB], 0, False, None, True)]))
        # Cho'Rush: only his group 1 goes, on the normal lootid (his heroic body reads it)
        self.assertEqual([k for k in {(d.lootid, d.group) for d in self.decls if d.lootid == CHORUSH}], [(CHORUSH, 1)])
        self.assertNotIn(self.heroic_id[CHORUSH], named)
        # the Gordok Mastiffs (R10 A): only the six cut rows, on the normal lootid (the heroic body reads it)
        self.assertEqual([(d.group, set(d.rows)) for d in self.decls if d.lootid == GORDOK_MASTIFF],
                         [(0, MASTIFF_MOVED_ITEMS)])
        self.assertNotIn(self.heroic_id[GORDOK_MASTIFF], named)


class StockRowTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.decls = _declarations()
        cls.row_removals = {(d.lootid, d.group): d for d in cls.decls if d.row_removal}
        cls.pool_removals = {d.reference: d for d in cls.decls if d.pool_removal}
        cls.group_removals = {(d.lootid, d.group): d for d in cls.decls if d.removal}

    def test_the_stock_reference_lists_come_out_of_group_zero_and_their_pools_go(self):
        for lootid, pool in STOCK_LISTS.items():
            decl = self.row_removals[(lootid, 0)]
            self.assertIn(pool, decl.ref_rows, lootid)
            self.assertEqual(decl.rows, ())
            self.assertTrue(decl.why)
        self.assertEqual(sorted(self.pool_removals), sorted(set(STOCK_LISTS.values())))
        for decl in self.pool_removals.values():
            self.assertTrue(decl.why)

    def test_the_removals_are_exactly_these(self):
        keys = sorted(self.row_removals)
        want = sorted({(lootid, 0) for lootid in STOCK_LISTS}
                      | {(14322, 0), (PUSILLIN, 0), (PIMGIB, 0), (GORDOK_MASTIFF, 0)})
        self.assertEqual(keys, want)
        self.assertEqual(sorted(self.group_removals), [(CHORUSH, 1)])
        self.assertTrue(self.group_removals[(CHORUSH, 1)].why)

    def test_kreegs_mug_leaves_his_group_zero_and_the_crescent_key_leaves_pusillin(self):
        self.assertEqual(self.row_removals[(14322, 0)].rows, (KREEGS_MUG,))
        self.assertEqual(self.row_removals[(PUSILLIN, 0)].rows, (CRESCENT_KEY,))
        self.assertEqual(self.row_removals[(PUSILLIN, 0)].ref_rows, ())

    def test_no_declaration_cuts_a_quest_row_a_key_cloth_a_libram_or_a_world_reference(self):
        for decl in self.decls:
            if decl.row_removal:
                self.assertFalse(set(decl.rows) & KEPT_ROWS, decl.where)
                self.assertFalse(set(decl.ref_rows) & KEPT_REFERENCES, decl.where)
            self.assertFalse(set(decl.replaces_items) & KEPT_ROWS, decl.where)
            self.assertEqual(decl.replaces_items, (), decl.where)
            self.assertEqual(decl.replaces_references, (), decl.where)

    def test_the_gordok_mastiffs_lose_the_six_moved_items_and_keep_every_other_row(self):
        # user R10 A: the six moved items (live: 0.02% rows of lootid 13036) are boss list items now
        decl = self.row_removals[(GORDOK_MASTIFF, 0)]
        self.assertEqual(set(decl.rows), MASTIFF_MOVED_ITEMS)
        self.assertEqual(len(decl.rows), 6)
        self.assertEqual(decl.ref_rows, ())
        self.assertTrue(decl.why)
        stock = {s for module in GEAR for k, (b, s, _st) in module.LIST.items() if s is not None}
        self.assertLessEqual(MASTIFF_MOVED_ITEMS, stock)
        # the six are among the 20 stock tribute items the henchmen's and the King's lists carry
        self.assertLessEqual(MASTIFF_MOVED_ITEMS, {e for entries in TRIBUTE_MOVED.values() for e in entries})

    def test_the_moved_stock_items_do_not_also_drop_from_the_group_zero_cuts(self):
        # the item rows cut: Kreeg's Mug, the Crescent Key, the Collar (it returns as a group 1 row) and the Mastiffs'
        # six; every other cut is a reference pool of its own boss
        cut_items = {i for d in self.decls if d.row_removal for i in d.rows}
        self.assertEqual(cut_items, {KREEGS_MUG, CRESCENT_KEY, PIMGIBS_COLLAR} | MASTIFF_MOVED_ITEMS)

    def test_no_hard_mode_or_token_group_sits_on_a_corpse(self):
        # handoff 7 #34 A: the hard mode items are in the hard mode chests; a second item on the corpse would be a
        # double
        for decl in self.decls:
            if decl.chance is not None:  # Pimgib's Collar rows (R9 A): default-mode explicit chances
                self.assertEqual(decl.loot_mode, L.LOOT_MODE_DEFAULT, decl.where)
            elif decl.listing and not decl.removal:
                self.assertEqual(decl.loot_mode, L.LOOT_MODE_DEFAULT, decl.where)
                self.assertEqual(decl.picks, 1, decl.where)
                self.assertIsNone(decl.reference, decl.where)
                self.assertIn(decl.tier, ("normal", "heroic"), decl.where)


class HeroicLootidTest(unittest.TestCase):
    """The heroic bodies' own lootids: the dungeon file's `_boss(...)` overrides, the lock's predictions, the flag."""

    @classmethod
    def setUpClass(cls):
        cls.text = DUNGEON.read_text(encoding="utf-8")
        found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", cls.text, re.M | re.S)
        cls.heroic_id = ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}
        found = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*\(([\d,\s]+)\)\s*$", cls.text, re.M)
        cls.own = {int(x) for x in found[1].split(",") if x.strip()} if found else set()

    def test_the_dungeon_file_flag_is_on(self):
        self.assertRegex(self.text, r"(?m)^_HEROIC_BOSS_OWN_LOOT\s*=\s*True\s*$")

    def test_the_dungeon_file_gives_the_fifteen_bosses_and_pimgib_their_own_lootid(self):
        self.assertEqual(self.own, set(LISTS) | {PIMGIB})

    def test_ferra_and_cho_rush_keep_the_normal_entrys_loot(self):
        self.assertFalse(self.own & {FERRA, CHORUSH})

    def test_heroic_pimgib_reads_his_own_lootid_and_the_gordok_mastiff_the_normal_one(self):
        # R9 A: the heroic body drops the Heroic tier of the Collar from its own lootid; R10 A touches the normal
        # Mastiff lootid only, so the heroic Mastiff must keep reading it
        self.assertIn(PIMGIB, self.own)
        self.assertNotIn(GORDOK_MASTIFF, self.own)

    def test_the_loot_file_reads_the_dungeon_files_heroic_table(self):
        text = LOOT_FILE.read_text(encoding="utf-8")
        self.assertIn("HEROIC_ID[_normal]", text)
        self.assertIn("_HEROIC_ID = ", text)
        self.assertEqual(sorted(n for n in LISTS if n not in self.heroic_id), [])

    def test_every_heroic_boss_with_its_own_lootid_is_declared(self):
        # lib/loot_tables.py `_check_creatures`: a heroic boss on its own lootid with no declaration drops nothing
        _, mine = _declarations()
        declared = {d.lootid for d in mine}
        for normal in (*LISTS, PIMGIB):
            self.assertIn(self.heroic_id[normal], declared, normal)

    def test_the_heroic_lootids_are_the_dungeon_files_predicted_mint(self):
        """The heroic lootids are PREDICTIONS (`_HEROIC_ID` of source/world/dungeons/dire_maul.py: the first write run
        mints the heroic entries in normal-entry order from 310655; test_dire_maul_heroic.py recomputes the table). The
        loot file reads that table, so a reconciled table moves the declarations with it; this test fails loudly BEFORE
        the write run if another branch appended lines to source/world/heroic_ids.lock first."""
        lock = parse_lock(LOCK_PATH.read_text(encoding="utf-8"))
        fix = ("The heroic ids are predictions and the mint has shifted. Fix: take the real heroic entry of each unit "
               "from source/world/heroic_ids.lock and update `_HEROIC_ID` in source/world/dungeons/dire_maul.py (this "
               "WP's lists and chests read it; the chest SQL names no heroic creature entry, but the heroic Pimgib row "
               "of rev_loot_dire_maul.sql names 310711, so move it too).")
        pairs = {normal: self.heroic_id[normal] for normal in (*LISTS, PIMGIB)}
        ours = {normal: lock.pairs[normal] for normal in pairs if normal in lock.pairs}
        if ours:  # after the write run: the lock is the truth
            for normal, heroic in pairs.items():
                if normal in ours:
                    self.assertEqual(ours[normal], heroic, f"creature {normal}: lock says {ours[normal]}. {fix}")
        else:  # before it: nothing of ours is in the lock and the first mint is 310655
            taken = sorted(h for h in lock.pairs.values() if h >= 310655)
            self.assertEqual(taken, [], f"the lock already holds ids from 310655 ({taken[:3]}...) but none of the "
                                        f"Dire Maul creatures. {fix}")


class PoolTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"].startswith("dmaul_")}
        cls.pools = {d.reference: d for d in cls.decls if d.pool_decl}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls if d.listing and not d.removal and d.chance is None}

    def test_fifteen_pools_in_the_dire_maul_block(self):
        # the fourteen chest pools and the Collar's Heroic pool (heroic Pimgib's hand SQL row)
        self.assertEqual(sorted(self.pools), list(range(1700960, 1700975)))
        self.assertTrue(all(ref in POOL_RANGE for ref in self.pools))
        # the block starts above the live maximum (1700959); an id declared twice would not register
        self.assertEqual(len([d for d in self.decls if d.pool_decl]), 15)

    def test_a_yield_pool_is_the_henchmans_list_at_the_chests_tier(self):
        for name, (lootid, normal, heroic, _go_n, _go_h) in HENCHMEN.items():
            keys = self.lists[(lootid, LISTS[lootid][1])].items
            with self.subTest(henchman=name):
                self.assertEqual((self.pools[normal].tier, self.pools[normal].items), ("normal", keys))
                self.assertEqual((self.pools[heroic].tier, self.pools[heroic].items), ("heroic", keys))
                self.assertEqual(heroic, normal + 1)

    def test_the_kings_pool_is_his_heroic_list(self):
        keys = self.lists[(11501, 2)].items
        self.assertEqual((self.pools[KING_POOL].tier, self.pools[KING_POOL].items), ("heroic", keys))
        self.assertEqual(len(keys), 15)

    def test_a_hard_mode_pool_is_that_hard_modes_three_items_at_the_hard_mode_tier(self):
        want = {
            "alzzin": ("dmaul_hm_fel_ripe_seed", "dmaul_hm_wildshapers_hide", "dmaul_hm_felvine_scythe"),
            "immolthar": ("dmaul_hm_link_of_the_binding_chain", "dmaul_hm_eye_of_immolthar",
                          "dmaul_hm_summoners_severed_cuffs"),
            "king": ("dmaul_hm_chorushs_gavel", "dmaul_hm_chain_of_da_court", "dmaul_hm_kingslayers_pauldrons"),
        }
        for _chest, (pool, name) in HARD_MODE_CHESTS.items():
            decl = self.pools[pool]
            self.assertEqual((decl.tier, decl.items), ("heroic_hm", want[name]), name)
            for key in decl.items:
                self.assertEqual(self.items[key].ladder.name, "vanilla_hard_mode", key)
        self.assertEqual(len({k for items in want.values() for k in items}), 9)

    def test_every_pool_item_is_on_the_dungeon_ladder_and_has_its_tier(self):
        for decl in self.pools.values():
            for key in decl.items:
                ladder = self.items[key].ladder
                self.assertIsNotNone(ladder.tier(decl.tier), (key, decl.tier))
                if decl.tier in ("normal", "heroic"):
                    self.assertEqual(ladder.name, "vanilla_dungeon", key)
            self.assertTrue(decl.why)


class ChestSqlTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = LOOT_SQL.read_text(encoding="utf-8")
        cls.merged, cls.decls = _declarations()
        cls.pools = {d.reference: d for d in cls.decls if d.pool_decl}
        cls.rows: dict[int, list[dict]] = {}
        for r in _parse_rows(cls.text, "gameobject_loot_template"):
            entry, item, ref, chance, quest, mode, group, mn, mx, comment = r
            cls.rows.setdefault(entry, []).append(dict(
                item=item, ref=ref, chance=chance, quest=quest, mode=mode, group=group, mn=mn, mx=mx, comment=comment))
        cls.gear = _gear_lists()
        cls.stock = {decl.base for e in cls.merged["item_declarations"] if e["id"].startswith("dmaul_")
                     for decl in (e["_decl"],) if decl.base}

    def _pools_of(self, entry: int) -> list[int]:
        return [r["ref"] for r in self.rows[entry] if r["ref"]]

    # --- one item, one row -----------------------------------------------------------------------------------------

    def test_no_chest_lists_an_item_twice(self):
        # gameobject_loot_template, item_loot_template and reference_loot_template are keyed (Entry, Item[, Reference,
        # GroupId]): a duplicate fails db-import partway (BRD LESSONS section 5).
        for entry, rows in self.rows.items():
            items = [r["item"] for r in rows]
            self.assertEqual(len(items), len(set(items)), entry)
        # the same rule over every pending Dire Maul rev, hand SQL and generated alike (a glob cannot see the generated
        # rev_<digits>.sql of the write run, which `generate.py --check` covers)
        row = re.compile(r"\(\s*(\d+)\s*,\s*(\d+)\s*,")
        for path in sorted(PENDING.glob("*dire_maul*.sql")):
            text = path.read_text(encoding="utf-8")
            for table in ("gameobject_loot_template", "item_loot_template", "reference_loot_template"):
                seen: set[tuple[str, str]] = set()
                for statement in re.findall(rf"INSERT INTO `{table}`[^;]*;", text, re.S):
                    values = statement.split("VALUES", 1)[-1]
                    for entry, item in row.findall(values):
                        self.assertNotIn((entry, item), seen, f"{path.name}: {table} ({entry}, {item}) twice")
                        seen.add((entry, item))
        # reaching one list item through two groups of one chest would hand it out twice: the items a chest can drop
        # (its pools' keys and its plain rows) never repeat
        for entry in self.rows:
            reached: list[str | int] = []
            for r in self.rows[entry]:
                if r["ref"]:
                    reached += [f"{k}@{self.pools[r['ref']].tier}" for k in self.pools[r["ref"]].items]
                else:
                    reached.append(r["item"])
            # a yield chest holds one difficulty's pool only, the tribute and the caches Heroic pools only
            keys = [x.split("@")[0] if isinstance(x, str) else x for x in reached]
            self.assertEqual(len(keys), len(set(keys)), f"chest {entry} can drop an item through two groups")

    def test_the_chests_hold_no_stock_gear_item_as_a_plain_row(self):
        plain = {r["item"] for rows in self.rows.values() for r in rows if not r["ref"]}
        self.assertFalse(plain & self.stock)
        self.assertEqual(plain, {18268, 18250, 8766, 8952, 13444, 13446, 18655})

    def test_every_pool_is_referenced_and_every_reference_is_a_declared_pool(self):
        used = {r["ref"] for rows in self.rows.values() for r in rows if r["ref"]}
        # the Collar's pool is read by heroic Pimgib's creature_loot_template row (ChestSqlTest covers chests only)
        self.assertEqual(used | {COLLAR_POOL}, set(self.pools))
        self.assertNotIn(COLLAR_POOL, used)
        for rows in self.rows.values():
            for r in rows:
                if r["ref"]:
                    self.assertEqual(r["item"], r["ref"])
                    self.assertEqual((r["chance"], r["quest"], r["mode"], r["mn"], r["mx"]), (0, 0, 1, 1, 1))
                    self.assertGreaterEqual(r["group"], 1)

    def test_the_rows_are_deleted_first_and_the_stock_per_bit_pool_goes(self):
        # codestyle: every INSERT is preceded by a DELETE of its table; the statements delete the chests they write
        entries = sorted(self.rows)
        self.assertEqual(entries, [TRIBUTE, 301490, 301491, 301492, 301493, 301494, 301495, 301496, 301497, 301520,
                                   301521, 301522, 301523, 301524])
        deleted: set[int] = set()
        for match in re.finditer(r"DELETE FROM `gameobject_loot_template` WHERE `Entry` ([^;]*);", self.text):
            clause = match[1]
            if clause.startswith("BETWEEN"):
                low, high = map(int, re.findall(r"\d+", clause))
                deleted |= set(range(low, high + 1))
            else:
                deleted |= set(map(int, re.findall(r"\d+", clause)))
        self.assertEqual(deleted, set(entries))
        self.assertIn("DELETE FROM `reference_loot_template` WHERE `Entry` = 12007;", self.text)
        for match in re.finditer(r"INSERT INTO `gameobject_loot_template`", self.text):
            before = self.text[:match.start()].rstrip().split("\n")
            statements = [ln for ln in before if ln.startswith(("DELETE", "INSERT", "INSERT INTO"))]
            self.assertTrue(statements and statements[-1].startswith("DELETE FROM `gameobject_loot_template`"))
        # the yields, the hard mode caches and the tribute: three statements, each after its DELETE
        self.assertEqual(self.text.count("INSERT INTO `gameobject_loot_template`"), 3)

    # --- the yield chests --------------------------------------------------------------------------------------------

    def test_each_yield_chest_holds_one_pool_of_its_tier_and_the_keys_his_corpse_holds(self):
        keys = {"moldar": {(18268, 100), (18250, 13)}, "kreeg": set(), "fengus": {(18250, 13)},
                "slipkik": {(18250, 13)}, "kromcrush": {(18250, 13)}}
        for name, (_lootid, normal, heroic, go_n, go_h) in HENCHMEN.items():
            for entry, pool, tier in ((go_n, normal, "normal"), (go_h, heroic, "heroic")):
                with self.subTest(henchman=name, chest=entry):
                    rows = self.rows[entry]
                    refs = [r for r in rows if r["ref"]]
                    self.assertEqual([(r["ref"], r["group"]) for r in refs], [(pool, 1)])
                    self.assertEqual(self.pools[pool].tier, tier)
                    plain = {(r["item"], r["chance"]) for r in rows if not r["ref"]}
                    self.assertEqual(plain, keys[name])
                    for r in rows:
                        if not r["ref"]:
                            self.assertEqual((r["group"], r["quest"], r["mode"], r["mn"], r["mx"]), (0, 0, 1, 1, 1))

    def test_the_henchmans_keys_are_what_his_corpse_drops(self):
        # live corpse rows 2026-12-07: Mol'dar the Inner Door Key 100% and the Shackle Key 13%, Fengus, Slip'kik and
        # Kromcrush the Shackle Key 13%, Kreeg neither (the Courtyard Key stays in Fengus's stock chest 179516)
        corpse = {14326: {18268, 18250}, 14321: {18250}, 14323: {18250}, 14325: {18250}, 14322: set()}
        for name, (lootid, _n, _h, go_n, _gh) in HENCHMEN.items():
            self.assertEqual({r["item"] for r in self.rows[go_n] if not r["ref"]}, corpse[lootid], name)
            self.assertNotIn(18266, {r["item"] for r in self.rows[go_n]})

    def test_the_heroic_yield_chests_mirror_the_normal_ones_one_tier_up(self):
        for name, (_lootid, normal, heroic, go_n, go_h) in HENCHMEN.items():
            self.assertEqual(go_h - go_n, 30, name)
            self.assertEqual(self.pools[heroic].items, self.pools[normal].items, name)
            plain_n = sorted((r["item"], r["chance"]) for r in self.rows[go_n] if not r["ref"])
            plain_h = sorted((r["item"], r["chance"]) for r in self.rows[go_h] if not r["ref"])
            self.assertEqual(plain_n, plain_h, name)

    def test_the_heroic_yield_chest_templates_copy_the_normal_ones(self):
        # row: entry, type, display, name, icon, caption, unk1, size, Data0..Data23 (index 8 to 31), AIName, ScriptName,
        # VerifiedBuild; Data0 is the lock (57) and Data1 the loot entry (its own id)
        mine = {r[0]: r for r in _parse_rows(self.text, "gameobject_template")}
        s0 = {r[0]: r for r in _parse_rows(S0_SQL.read_text(encoding="utf-8"), "gameobject_template")}
        self.assertEqual(sorted(mine), [301520, 301521, 301522, 301523, 301524])
        for name, (_lootid, _n, _h, go_n, go_h) in HENCHMEN.items():
            expected = list(s0[go_n])
            expected[0] = go_h
            expected[9] = go_h
            self.assertEqual(mine[go_h], expected, name)
            self.assertEqual((mine[go_h][1], mine[go_h][8]), (3, 57), name)  # a chest, lock 57
            self.assertEqual(len(mine[go_h]), 35, name)
        for entry in mine:
            self.assertIn(entry, range(301490, 301540), "inside the build's gameobject reservation")

    # --- the hard mode chests and the tribute ----------------------------------------------------------------------

    def test_a_hard_mode_chest_holds_one_of_its_bosss_three_hard_mode_items(self):
        for entry, (pool, _name) in HARD_MODE_CHESTS.items():
            rows = self.rows[entry]
            self.assertEqual([(r["ref"], r["group"]) for r in rows], [(pool, 1)], entry)
            self.assertEqual(self.pools[pool].tier, "heroic_hm")
            self.assertEqual(len(self.pools[pool].items), 3)

    def test_the_tribute_holds_two_list_items_and_the_stock_consumables(self):
        rows = self.rows[TRIBUTE]
        refs = {r["group"]: [] for r in rows if r["ref"]}
        for r in rows:
            if r["ref"]:
                refs[r["group"]].append(r["ref"])
        # R8 A: two list items (the King's, a henchman's), no hard mode item
        self.assertEqual(refs, {2: [KING_POOL], 3: [h for _l, _n, h, _g, _gh in HENCHMEN.values()]})
        self.assertEqual(self.pools[KING_POOL].tier, "heroic")
        self.assertEqual({self.pools[p].tier for p in refs[3]}, {"heroic"})
        # the stock consumables at the stock chances (live SELECT of loot 16577, 2026-12-07)
        plain = {r["item"]: (r["chance"], r["group"], r["mn"], r["mx"]) for r in rows if not r["ref"]}
        self.assertEqual(plain, {8766: (100, 0, 15, 20), 8952: (100, 0, 15, 20), 13444: (9.9, 1, 2, 5),
                                 13446: (8.2, 1, 2, 5), 18655: (3.5, 1, 1, 1)})
        self.assertLessEqual(sum(c for c, g, _a, _b in plain.values() if g == 1), 100)
        # every row passes the instance's every-bit loot mode and the plain LootMode 1
        self.assertEqual({r["mode"] for r in rows}, {1})

    def test_the_tribute_never_hands_out_a_list_item_twice(self):
        # the King's list and the five henchmen's lists are disjoint (one chest, two groups)
        groups = {2: self.pools[KING_POOL].items}
        henchmen: set[str] = set()
        for _lootid, _n, heroic, _g, _gh in HENCHMEN.values():
            self.assertFalse(henchmen & set(self.pools[heroic].items))
            henchmen |= set(self.pools[heroic].items)
        groups[3] = tuple(sorted(henchmen))
        self.assertEqual(len(groups[3]), 40)
        self.assertFalse(set(groups[2]) & set(groups[3]))

    def test_the_tribute_has_no_row_of_a_moved_stock_item_and_the_per_bit_pool_is_gone(self):
        plain = {r["item"] for r in self.rows[TRIBUTE] if not r["ref"]}
        self.assertFalse(plain & {e for entries in TRIBUTE_MOVED.values() for e in entries})
        self.assertNotIn(12007, {r["ref"] for r in self.rows[TRIBUTE]})

    def test_the_kings_hard_mode_item_drops_from_the_cache_of_da_court_only(self):
        # user R8 A (2026-12-07): the Cache (301497) holds one of the three; the Gordok Tribute holds none of them
        pool = HARD_MODE_CHESTS[301497][0]
        self.assertEqual(self._pools_of(301497), [pool])
        self.assertNotIn(pool, self._pools_of(TRIBUTE))
        hard_mode = set(self.pools[pool].items)
        self.assertEqual(len(hard_mode), 3)
        for r in self.rows[TRIBUTE]:
            if r["ref"]:
                self.assertFalse(hard_mode & set(self.pools[r["ref"]].items), r["ref"])
                self.assertNotEqual(self.pools[r["ref"]].tier, "heroic_hm", r["ref"])
        # no pool of the tribute is a hard mode pool, and no hard mode pool other than the Cache's is the King's
        self.assertEqual({self.pools[r["ref"]].tier for r in self.rows[TRIBUTE] if r["ref"]}, {"heroic"})
        # the six hard mode items of the other two bosses sit in their own caches, none in the tribute
        self.assertEqual(sum(1 for rows in self.rows.values() for r in rows if r["ref"] == pool), 1)

    def test_the_tribute_groups_are_consecutive_after_the_consumables(self):
        self.assertEqual(sorted({r["group"] for r in self.rows[TRIBUTE]}), [0, 1, 2, 3])


class FormatTest(unittest.TestCase):
    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in (LOOT_FILE, LOOT_SQL, Path(__file__)):
            text = path.read_text(encoding="utf-8")
            for number, line in enumerate(text.split("\n"), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number}")
            self.assertTrue(text.endswith("\n"), path.name)
            self.assertNotIn(chr(0x2014), text, f"{path.name}: no em dashes")
            self.assertNotIn("\t", text, path.name)


if __name__ == "__main__":
    unittest.main()
