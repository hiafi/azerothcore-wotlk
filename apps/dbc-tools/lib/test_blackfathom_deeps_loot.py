"""
Blackfathom Deeps build, WP L: the declarations in source/items/blackfathom_deeps_loot.py (item keys from
blackfathom_deeps_shallows.py, blackfathom_deeps_depths.py and blackfathom_deeps_hard_mode.py, the gear stage) and the
dungeon file's own-loot flag.

The eight encounters (Baron Aquanis, Ghamoo-ra, Lady Sarevess, Gelihast, Lorgus Jett, Twilight Lord Kelris, Old
Serra'kis, Aku'mai): each list at the Normal tier on the normal lootid and the Heroic tier on the heroic body's own
lootid, the lists the gear stage assigned (46 items, nothing cut), Baron's list in a group of its own beside his
generic references, his nine and Lorgus's 19 live extras off group 0, Aku'mai's hard mode list as a LootMode 2 group
on her heroic lootid. The rows themselves (and their rules and rendering) are test_loot_tables.py's; the real plan
(tiers, the live stock groups) is `generate.py --check`'s.

`test_no_chest_lists_an_item_twice` is the BRD duplicate-item rule: a loot table keyed (Entry, Item) that reaches one
item through two groups could hand it out twice, and a duplicate key fails db-import partway. Blackfathom Deeps has no
chest or pool of its own (the Pitted Iron Chest holds the quest's Lorgalis Manuscript only), so it checks every
lootid's groups, the stock rows (pinned from the live SELECT) and every pending Blackfathom Deeps rev.

Every check passes before and after the write run (RB-109): the heroic lootids are the dungeon file's predicted mint
and the lock, when it holds ours, is the truth.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_loot.py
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

from lib import test_blackfathom_deeps_depths_items as depths  # noqa: E402
from lib import test_blackfathom_deeps_shallows_items as shallows  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.heroic_templates import LOCK_PATH, parse_lock  # noqa: E402

DUNGEON = TOOL_ROOT / "source" / "world" / "dungeons" / "blackfathom_deeps.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "blackfathom_deeps_loot.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
GEAR_FILES = {"blackfathom_deeps_shallows.py", "blackfathom_deeps_depths.py", "blackfathom_deeps_hard_mode.py"}

BARON, GHAMOORA, SAREVESS, GELIHAST = 12876, 4887, 4831, 6243
LORGUS, KELRIS, SERAKIS, AKUMAI = 12902, 4832, 4830, 4829

# normal lootid (the boss's entry) -> (the gear stage's boss constant, the stock rows of its live group 1 (the list
# items the list replaces in place), the list's group).
# Live creature_loot_template 2026-12-11: every group 1 holds only the boss's stock list items, except Baron's, which is
# three generic world references (24064, 24066, 24068: chances 1, 0.5, 1) that keep rolling, and Lorgus Jett has no
# group 1 (his groups are 0, 27 rows: eight world rares and 19 unnamed extras, and 5).
BOSSES = {
    BARON: (shallows.BARON, set(), 2),
    GHAMOORA: (shallows.GHAMOORA, {6907, 6908}, 1),
    SAREVESS: (shallows.SAREVESS, {888, 3078, 11121}, 1),
    GELIHAST: (shallows.GELIHAST, {6905, 6906}, 1),
    LORGUS: (depths.LORGUS, set(), 1),
    KELRIS: (depths.KELRIS, {1155, 6903}, 1),
    SERAKIS: (depths.SERAKIS, {6901, 6902, 6904}, 1),
    AKUMAI: (depths.AKUMAI, {6909, 6910, 6911}, 1),
}
NAMES = {
    BARON: "Baron Aquanis", GHAMOORA: "Ghamoo-ra", SAREVESS: "Lady Sarevess", GELIHAST: "Gelihast",
    LORGUS: "Lorgus Jett", KELRIS: "Twilight Lord Kelris", SERAKIS: "Old Serra'kis", AKUMAI: "Aku'mai",
}
SIZES = {BARON: 4, GHAMOORA: 5, SAREVESS: 6, GELIHAST: 6, LORGUS: 5, KELRIS: 6, SERAKIS: 6, AKUMAI: 8}
# The live groups of each normal lootid (the same SELECT).
LIVE_GROUPS = {BARON: {0, 1}, GHAMOORA: {0, 1}, SAREVESS: {0, 1}, GELIHAST: {0, 1}, LORGUS: {0, 5}, KELRIS: {0, 1},
               SERAKIS: {0, 1}, AKUMAI: {0, 1}}
# A stock list item that sits in a live group other than the list's: none (live scan of every loot table for the 15
# stock list items, STAGE-LIST-S / LIST-D: each drops only from its own boss's group 1).
STOCK_ELSEWHERE: dict[tuple[int, int], int] = {}

# Baron's live group 0 rows that stay: the globe (a 100% quest item) and the six world rares.
GLOBE = 16782
BARON_RARES = {1454, 1481, 1491, 2271, 3414, 3416}
# ... and the nine that go (Bubbling Water, Elemental Water, Moss Agate, Lesser Moonstone, Jade, two sacks, a lockbox,
# an enchant formula).
BARON_EXTRAS = {857, 1206, 1529, 1705, 4633, 5575, 7070, 9451, 11098}
BARON_REFERENCES = {24064, 24066, 24068}
# Lorgus Jett's live group 0 (27 rows, SELECT 2026-12-11): the eight world rares the spec names stay, the 19 unnamed
# extras go (user ruling 2026-12-11, R-1-LOOT M2 option A): Silk, Wool, Dwarven Mild, Melon Juice, Linen, six herbs,
# four stones and gems, four foods.
LORGUS_RARES = {1454, 1486, 2271, 3413, 3414, 3415, 3416, 3417}
LORGUS_EXTRAS = {4306, 2592, 422, 1205, 2589, 2449, 2450, 2452, 2453, 3355, 3356, 2835, 2836, 5498, 5500, 3770, 4538,
                 4542, 4606}
# Rows and references of the other bosses that must never be cut: Sarevess's Brain Stem (5952), Kelris's Head (5881),
# Serra'kis's reference 24070, Lorgus's rares and his reference 1000324, the stock loot of everyone's group 0.
KEPT_ROWS = {GLOBE, 5952, 5881, 5359, 5879, 16762} | BARON_RARES | LORGUS_RARES
KEPT_REFERENCES = BARON_REFERENCES | {24070, 1000324}

LIST_GROUP = 1
BARON_GROUP = 2
HARD_MODE_GROUP = 2
HARD_MODE_KEYS = {"bfd_hm_void_touched_fang", "bfd_hm_cloak_of_dark_protection", "bfd_hm_vial_of_clean_water"}
STOCK_ENTRIES = {6907, 6908, 888, 3078, 11121, 6905, 6906, 1155, 6903, 6901, 6902, 6904, 6909, 6910, 6911}
# The 46 list items the gear stage declared: shallows 21 + depths 25.
GEAR_ITEMS = 46
# The kit helpers and adds (301920 and 301921, the Fires wave copies, keep their stock lootids 4825 and 4823 by design,
# so they are left out: nothing declares them either way).
KIT_ENTRIES = set(range(301922, 301970))
FIRST_HEROIC_ID = 310803  # the lock ended at 310802 (Razorfen Kraul's Clot) when this build started


def _gear_lists() -> dict[str, set[str]]:
    out: dict[str, set[str]] = {}
    for module in (shallows, depths):
        for key, (boss, _stock, _stats) in module.LIST.items():
            out.setdefault(boss, set()).add(key)
    return out


def _declarations() -> tuple[dict, list[L.LootDecl], dict[str, str]]:
    """The merged registry, this file's loot declarations and the gear files' item keys (key -> declaring file)."""
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine = [e["_decl"] for e in merged["loot_declarations"]
                if Path(registry.declared_in(e) or "").name == "blackfathom_deeps_loot.py"]
        gear = {e["id"]: Path(registry.declared_in(e) or "").name for e in merged["item_declarations"]
                if Path(registry.declared_in(e) or "").name in GEAR_FILES}
    finally:
        registry.stop_provenance()
    return merged, mine, gear


def _heroic_table(text: str) -> dict[int, int]:
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.M | re.S)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


class LootDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls, cls.gear_keys = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"] in cls.gear_keys}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls
                     if d.listing and not d.removal and d.chance is None}
        cls.chance_rows = [d for d in cls.decls if d.chance is not None]
        cls.row_removals = [d for d in cls.decls if d.row_removal]
        cls.gear = _gear_lists()
        cls.heroic_id = _heroic_table(DUNGEON.read_text(encoding="utf-8"))

    def _list_of(self, lootid: int) -> L.LootDecl:
        return self.lists[(lootid, BOSSES[lootid][2])]

    def _heroic_list_of(self, normal: int) -> L.LootDecl:
        return self.lists[(self.heroic_id[normal], BOSSES[normal][2])]

    # --- the lists -------------------------------------------------------------------------------------------------

    def test_each_boss_list_is_the_gear_stages_list_at_both_difficulties(self):
        for normal, (boss, _rows, group) in BOSSES.items():
            keys = set(self.gear[boss])
            for lootid, tier in ((normal, "normal"), (self.heroic_id[normal], "heroic")):
                with self.subTest(boss=NAMES[normal], lootid=lootid):
                    decl = self.lists[(lootid, group)]
                    self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode),
                                     (tier, 1, None, L.LOOT_MODE_DEFAULT))
                    self.assertEqual(set(decl.items), keys)
                    self.assertEqual(len(decl.items), len(keys))
                    self.assertTrue(keys <= set(self.items))
                    self.assertEqual(decl.replaces_items, (), "no stock row is cut: every live row is a list item")
                    self.assertEqual(decl.replaces_references, ())

    def test_list_sizes_are_the_docs_boss_list_rows(self):
        sizes = {lootid: len(self._list_of(lootid).items) for lootid in BOSSES}
        self.assertEqual(sizes, SIZES)
        self.assertEqual(sum(sizes.values()), GEAR_ITEMS)  # the approved list: 15 alters + 31 adds

    def test_every_gear_list_item_is_dropped_by_exactly_one_list(self):
        seen: dict[str, int] = {}
        for lootid in BOSSES:
            for key in self._list_of(lootid).items:
                self.assertNotIn(key, seen, f"{key} on {lootid} and {seen.get(key)}")
                seen[key] = lootid
        everything = set().union(*self.gear.values())
        self.assertEqual(set(seen), everything)
        self.assertEqual(len(everything), GEAR_ITEMS)
        # every declared gear item (everything but the three hard mode ones) is on a list
        self.assertEqual({k for k in self.items if not k.startswith("bfd_hm_")}, everything)

    def test_the_two_difficulties_use_the_same_group(self):
        for normal, (_boss, _rows, group) in BOSSES.items():
            self.assertIn((normal, group), self.lists)
            self.assertIn((self.heroic_id[normal], group), self.lists)

    def test_the_heroic_lists_are_the_normal_lists(self):
        for normal in BOSSES:
            self.assertEqual(self._list_of(normal).items, self._heroic_list_of(normal).items)

    def test_the_list_replaces_the_live_group_one_in_place(self):
        """Every live group 1 held only the boss's declared stock items: the list takes group 1, and no live group
        above or beside it is a generic pool the list could displace. Baron's group 1 is the exception (below)."""
        for normal, (_boss, rows, group) in BOSSES.items():
            if group != LIST_GROUP:
                continue
            with self.subTest(lootid=normal):
                declared = {self.items[k].base for k in self._list_of(normal).items if self.items[k].base}
                self.assertEqual(rows, declared, "the live group 1 rows are the list's stock items")
                if normal == LORGUS:
                    self.assertNotIn(LIST_GROUP, LIVE_GROUPS[LORGUS], "Lorgus Jett's list takes a free group")

    def test_barons_list_sits_beside_his_generic_references(self):
        """His live group 1 is three generic world references (chances 1, 0.5, 1): they keep rolling, so his list is
        the next free group, never group 1."""
        decl = self._list_of(BARON)
        self.assertEqual(decl.group, BARON_GROUP)
        self.assertNotIn(decl.group, LIVE_GROUPS[BARON])
        self.assertEqual(self._heroic_list_of(BARON).group, BARON_GROUP)
        self.assertEqual([k for k in decl.items if self.items[k].base], [], "Baron has no stock item")
        self.assertFalse(any(d.reference for d in self.decls if d.lootid in (BARON, self.heroic_id[BARON])))

    def test_stock_items_keep_their_stock_entries_as_the_normal_tier(self):
        """15 of the 46 are stock items (`base=`: the stock entry is the Normal tier), the other 31 are new."""
        keys = {k for lootid in BOSSES for k in self._list_of(lootid).items}
        stock = {k for k in keys if self.items[k].base}
        self.assertEqual((len(stock), len(keys - stock)), (15, 31))
        self.assertEqual({self.items[k].base for k in stock}, STOCK_ENTRIES)

    # --- Baron's extras ---------------------------------------------------------------------------------------------

    def test_the_live_extras_of_baron_and_lorgus_leave_group_zero_and_nothing_else_does(self):
        self.assertEqual(sorted((d.lootid, d.group, tuple(sorted(d.rows)), d.ref_rows) for d in self.row_removals),
                         sorted([(BARON, 0, tuple(sorted(BARON_EXTRAS)), ()),
                                 (LORGUS, 0, tuple(sorted(LORGUS_EXTRAS)), ())]))
        by_lootid = {d.lootid: d for d in self.row_removals}
        self.assertEqual(len(by_lootid[BARON].rows), 9)
        self.assertEqual(len(by_lootid[LORGUS].rows), 19)
        # the globe, the six world rares and the three generic references stay
        self.assertFalse(BARON_EXTRAS & (KEPT_ROWS | BARON_RARES | {GLOBE}))
        self.assertFalse(set(by_lootid[BARON].ref_rows) & KEPT_REFERENCES)
        # Lorgus's eight world rares stay (the spec names them), and so does his generic reference 1000324
        self.assertFalse(LORGUS_EXTRAS & (KEPT_ROWS | LORGUS_RARES))
        self.assertEqual(len(LORGUS_RARES), 8)
        self.assertFalse(set(by_lootid[LORGUS].ref_rows) & KEPT_REFERENCES)
        # the heroic bodies' group 0 is derived from the normal one without the removed rows: nothing names it twice
        for boss in (BARON, LORGUS):
            self.assertEqual([d for d in self.row_removals if d.lootid == self.heroic_id[boss]], [])

    def test_no_declaration_cuts_a_quest_row_a_world_rare_or_a_world_reference(self):
        cut = {item for d in self.decls if d.row_removal for item in d.rows}
        cut |= {item for d in self.decls for item in d.replaces_items}
        self.assertEqual(cut, BARON_EXTRAS | LORGUS_EXTRAS)
        self.assertFalse(cut & KEPT_ROWS)
        self.assertFalse({d.reference for d in self.decls if d.reference} & KEPT_REFERENCES)
        self.assertFalse([d for d in self.decls if d.removal or d.pool_removal or d.pool_decl or d.copy_only])
        self.assertFalse([d for d in self.decls if d.replaces_references])

    # --- the hard mode ----------------------------------------------------------------------------------------------

    def test_the_hard_mode_is_a_loot_mode_two_group_on_akumais_heroic_lootid_only(self):
        hard = [d for d in self.decls if d.loot_mode != L.LOOT_MODE_DEFAULT]
        self.assertEqual(len(hard), 1)
        decl = hard[0]
        self.assertEqual((decl.lootid, decl.group, decl.tier, decl.loot_mode, decl.picks, decl.reference,
                          decl.hard_mode_only),
                         (self.heroic_id[AKUMAI], HARD_MODE_GROUP, "heroic_hm", L.LOOT_MODE_HARD_MODE_1, 1, None,
                          False))
        self.assertEqual(set(decl.items), HARD_MODE_KEYS)
        self.assertEqual(len(decl.items), 3)
        # her heroic default list is still there, the hard mode item drops on top of it
        self.assertIn((self.heroic_id[AKUMAI], LIST_GROUP), self.lists)
        # the normal lootid has no hard mode group (heroic only)
        self.assertEqual([d for d in self.decls if d.lootid == AKUMAI and d.loot_mode != L.LOOT_MODE_DEFAULT], [])
        # nobody else: the Void's units carry no loot, she is the one carrier (HANDOFF 3.7)
        self.assertEqual({d.lootid for d in hard}, {self.heroic_id[AKUMAI]})

    def test_the_hard_mode_items_are_the_gear_stages_three(self):
        keys = {e["id"] for e in self.merged["item_declarations"] if e["id"].startswith("bfd_hm_")}
        self.assertEqual(keys, HARD_MODE_KEYS)
        self.assertTrue(HARD_MODE_KEYS <= set(self.items))
        self.assertTrue(all(self.gear_keys[k] == "blackfathom_deeps_hard_mode.py" for k in HARD_MODE_KEYS))

    def test_the_hard_mode_group_does_not_collide_with_a_live_group_of_akumai(self):
        self.assertNotIn(HARD_MODE_GROUP, LIVE_GROUPS[AKUMAI])
        self.assertNotEqual(HARD_MODE_GROUP, LIST_GROUP)

    def test_the_hard_mode_items_are_on_no_list(self):
        listed = {k for lootid in BOSSES for k in self._list_of(lootid).items}
        self.assertFalse(listed & HARD_MODE_KEYS)

    # --- the only lootids that are declared -------------------------------------------------------------------------

    def test_only_the_eight_bosses_and_their_heroic_lootids_are_named(self):
        named = {d.lootid for d in self.decls if d.lootid}
        want = set(BOSSES) | {self.heroic_id[b] for b in BOSSES}
        self.assertEqual(named, want)

    def test_the_quest_drops_are_not_declared(self):
        """The globe, the Lorgalis Manuscript, the Twilight Pendants, the Brain Stems, the Head of Kelris and the
        Fathom Core stay as they are on their normal lootids (rule 54, HANDOFF 2.6): no declaration lists, adds or
        cuts one (the heroic copy derives them)."""
        quest = {16782, 5359, 5879, 5952, 5881, 16762}
        for decl in self.decls:
            self.assertFalse(set(decl.rows) & quest, decl.where)
            self.assertFalse(set(decl.replaces_items) & quest, decl.where)
            if decl.chance is not None:
                self.assertNotIn(decl.item_entry, quest)

    def test_no_pool_is_declared_and_the_kit_units_carry_nothing(self):
        self.assertEqual([d for d in self.decls if d.pool_decl or d.reference or d.chance is not None], [])
        self.assertFalse(KIT_ENTRIES & {d.lootid for d in self.decls})
        # the quest NPCs and the helpers carry nothing either
        self.assertFalse({4787, 6729, 301957} & {d.lootid for d in self.decls})

    def test_no_declaration_names_a_set_token_or_a_quest_reward(self):
        for decl in self.decls:
            for key in decl.items:
                self.assertTrue(key.startswith("bfd_"), key)
                self.assertFalse(key.startswith("bfdq_"), key)


class HeroicLootidTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = DUNGEON.read_text(encoding="utf-8")
        cls.heroic_id = _heroic_table(cls.text)
        found = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*\(([\d,\s]+)\)\s*$", cls.text, re.M)
        cls.own = {int(x) for x in found[1].split(",") if x.strip()} if found else set()

    def test_the_dungeon_file_flag_is_on(self):
        self.assertRegex(self.text, r"(?m)^_HEROIC_BOSS_OWN_LOOT\s*=\s*True\s*$")

    def test_the_dungeon_file_gives_the_eight_bosses_their_own_lootid_and_nothing_else(self):
        self.assertEqual(self.own, set(BOSSES))

    def test_the_loot_file_reads_the_dungeon_files_heroic_table(self):
        text = LOOT_FILE.read_text(encoding="utf-8")
        self.assertIn("HEROIC_ID[_normal]", text)
        self.assertIn("_HEROIC_ID = ", text)
        self.assertEqual(sorted(n for n in BOSSES if n not in self.heroic_id), [])

    def test_the_heroic_lootids_are_the_dungeon_files_predicted_mint(self):
        """The heroic lootids are PREDICTIONS (`_HEROIC_ID` of source/world/dungeons/blackfathom_deeps.py: the first
        write run mints the heroic entries in normal-entry order from 310803, the kit units after the stock set;
        test_blackfathom_deeps_heroic.py recomputes the table). All eight bosses are STOCK entries, so their ids are the
        certain half of the mint. The loot file reads that table, so a reconciled table moves the declarations with it;
        this test fails loudly BEFORE the write run if another branch appended lines to source/world/heroic_ids.lock
        first, and AFTER it if the mint disagrees with the table."""
        lock = parse_lock(LOCK_PATH.read_text(encoding="utf-8"))
        fix = ("The heroic ids are predictions and the mint has shifted. Fix: take the real heroic entry of each unit "
               "from source/world/heroic_ids.lock and update `_HEROIC_ID` in source/world/dungeons/blackfathom_deeps.py"
               " and HEROIC_PREDICTED in source/npcs/blackfathom_deeps/_common.py (this WP's lists read the first).")
        pairs = {normal: self.heroic_id[normal] for normal in BOSSES}
        ours = {normal: lock.pairs[normal] for normal in pairs if normal in lock.pairs}
        if ours:  # after the write run: the lock is the truth
            for normal, heroic in pairs.items():
                if normal in ours:
                    self.assertEqual(ours[normal], heroic, f"creature {normal}: lock says {ours[normal]}. {fix}")
        else:  # before it: nothing of ours is in the lock and the first mint is 310803
            taken = sorted(h for h in lock.pairs.values() if h >= FIRST_HEROIC_ID)
            self.assertEqual(taken, [], f"the lock already holds ids from {FIRST_HEROIC_ID} ({taken[:3]}...) but none "
                                        f"of the Blackfathom Deeps creatures. {fix}")

    def test_the_predicted_stock_lootids_are_the_stock_set_in_entry_order(self):
        stock = sorted(n for n in self.heroic_id if n < 300000)
        self.assertEqual([self.heroic_id[n] for n in stock], list(range(FIRST_HEROIC_ID, FIRST_HEROIC_ID + len(stock))))
        for normal in BOSSES:
            self.assertIn(normal, stock, f"{NAMES[normal]} is a stock entry, so its heroic id is the certain half")


class DuplicateItemTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls, cls.gear_keys = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"] in cls.gear_keys}

    def test_no_chest_lists_an_item_twice(self):
        # Blackfathom Deeps has no chest and no pool of its own; the rule still holds for what it has.
        # creature_loot_template is keyed (Entry, Item, Reference, GroupId) and the engine skips a duplicate only inside
        # one group, so an item reachable through two groups of one lootid could drop twice, and a duplicate key fails
        # db-import partway (the BRD / Dire Maul LESSONS): every lootid's groups name an item once, the stock rows
        # included.
        by_lootid: dict[int, list[tuple[int, str]]] = {}
        for decl in self.decls:
            if decl.chance is not None:
                by_lootid.setdefault(decl.lootid, []).append((decl.group, f"entry {decl.item_entry}"))
            elif decl.listing and not decl.removal:
                for key in decl.items:
                    stock = self.items[key].base if key in self.items else None
                    by_lootid.setdefault(decl.lootid, []).append((decl.group, f"entry {stock}" if stock else key))
        # the live stock rows that stay in a group of their own beside a list (none here)
        removed = {(d.lootid, d.group): set(d.rows) for d in self.decls if d.row_removal}
        for (lootid, group), item in STOCK_ELSEWHERE.items():
            if item not in removed.get((lootid, group), set()):
                by_lootid.setdefault(lootid, []).append((group, f"entry {item}"))
        for lootid, reached in by_lootid.items():
            names = [name for _group, name in reached]
            self.assertEqual(len(names), len(set(names)), f"lootid {lootid} can drop an item through two groups")
        # no declared pool, and no chest or pool row of ours in a pending rev
        self.assertEqual([d for d in self.decls if d.pool_decl], [])
        row = re.compile(r"\(\s*(\d+)\s*,\s*(\d+)\s*,")
        for path in sorted(PENDING.glob("*blackfathom*.sql")):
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

    def test_a_removed_extra_is_never_a_list_item(self):
        stock = {self.items[k].base for k in self.items if self.items[k].base}
        for decl in self.decls:
            if decl.row_removal:
                self.assertFalse(set(decl.rows) & stock, decl.where)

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
