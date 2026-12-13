"""
Razorfen Downs build, WP L: the declarations in source/items/razorfen_downs_loot.py (item keys from
razorfen_downs_south.py, razorfen_downs_west.py and razorfen_downs_hard_mode.py, the gear stage) and the dungeon file's
own-loot flag.

The six bodies (Plaguemaw the Rotting for The Idol, Tuten'kash, Mordresh Fire Eye, Glutton, Ragglesnout, Amnennar the
Coldbringer): each list at the Normal tier on the normal lootid and the Heroic tier on the heroic body's own lootid,
the lists the gear stage assigned (31 items, nothing cut), every list in the live group 1 it replaces in place,
Amnennar's hard mode list as a LootMode 2 group on his heroic lootid. The rows themselves (and their rules and
rendering) are test_loot_tables.py's; the real plan (tiers, the live stock groups) is `generate.py --check`'s.

`test_no_chest_lists_an_item_twice` is the BRD duplicate-item rule: a loot table keyed (Entry, Item) that reaches one
item through two groups could hand it out twice, and a duplicate key fails db-import partway. Razorfen Downs has no
chest or pool of its own, so it checks every lootid's groups, the stock rows (pinned from the live SELECT) and every
pending Razorfen Downs rev.

Every check passes before and after the write run (RB-109): the heroic lootids are the dungeon file's predicted mint
and the lock, when it holds ours, is the truth.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_loot.py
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

from lib import test_razorfen_downs_south_items as south  # noqa: E402
from lib import test_razorfen_downs_west_items as west  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.heroic_templates import LOCK_PATH, parse_lock  # noqa: E402

DUNGEON = TOOL_ROOT / "source" / "world" / "dungeons" / "razorfen_downs.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "razorfen_downs_loot.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
GEAR_FILES = {"razorfen_downs_south.py", "razorfen_downs_west.py", "razorfen_downs_hard_mode.py"}

TUTENKASH, PLAGUEMAW, MORDRESH, AMNENNAR, GLUTTON, RAGGLESNOUT = 7355, 7356, 7357, 7358, 8567, 7354
MALCIN = 12865

# normal lootid (the body's entry) -> (the gear stage's boss constant, the stock rows of its live group 1 (the list
# items the list replaces in place), the list's group).
# Live creature_loot_template 2026-12-13: every group 1 holds only the body's stock list items (Plaguemaw's at chances
# 60 and 40, Ragglesnout's X'caliboar at 20, the rest at 0), and no generic reference sits in a group 1.
BOSSES = {
    PLAGUEMAW: (south.IDOL, {10760, 10766}, 1),
    TUTENKASH: (south.TUTENKASH, {10775, 10776, 10777}, 1),
    MORDRESH: (south.MORDRESH, {10769, 10770, 10771}, 1),
    GLUTTON: (west.GLUTTON, {10772, 10774}, 1),
    RAGGLESNOUT: (west.RAGGLESNOUT, {10758, 10767, 10768}, 1),
    AMNENNAR: (west.AMNENNAR, {10761, 10762, 10763, 10764, 10765}, 1),
}
NAMES = {
    PLAGUEMAW: "Plaguemaw the Rotting", TUTENKASH: "Tuten'kash", MORDRESH: "Mordresh Fire Eye", GLUTTON: "Glutton",
    RAGGLESNOUT: "Ragglesnout", AMNENNAR: "Amnennar the Coldbringer",
}
SIZES = {PLAGUEMAW: 6, TUTENKASH: 5, MORDRESH: 5, GLUTTON: 5, RAGGLESNOUT: 3, AMNENNAR: 7}
# The live groups of each normal lootid (the same SELECT): group 5 is the shared green pool 1000337, group 0 the stock
# drops (and the generic reference 1129000) that stay.
LIVE_GROUPS = {PLAGUEMAW: {0, 1}, TUTENKASH: {0, 1}, MORDRESH: {0, 1, 5}, GLUTTON: {0, 1}, RAGGLESNOUT: {0, 1, 5},
               AMNENNAR: {0, 1, 5}}
# A stock list item that sits in a live group other than the list's: none (live scan of every loot table for the 18
# stock list items, STAGE-RFDG-LIST-S / LIST-W and this WP's SELECT 2026-12-13: each drops only from its own body's
# group 1; no reference, gameobject, item loot or vendor lists them).
STOCK_ELSEWHERE: dict[tuple[int, int], int] = {}

# Rows and references that must never be cut: Amnennar's Skull of the Coldbringer (quest, 100%), Malcin's Head, the
# generic references (the zone blue pool 1129000 and the shared green pool 1000337) and the cloth of every body.
QUEST_DROPS = {10420, 17009}
KEPT_REFERENCES = {1129000, 1000337}

LIST_GROUP = 1
HARD_MODE_GROUP = 2
HARD_MODE_KEYS = {
    "rfd_hm_longclimb_greaves", "rfd_hm_rimeblade_of_the_coldbringer", "rfd_hm_shroud_of_the_frost_spectre",
}
STOCK_ENTRIES = {10760, 10766, 10775, 10776, 10777, 10769, 10770, 10771, 10772, 10774, 10758, 10767, 10768, 10761,
                 10762, 10763, 10764, 10765}
# The 31 list items the gear stage declared: south 16 + west 15.
GEAR_ITEMS = 31
FIRST_HEROIC_ID = 310844  # the lock ended at 310843 (Blackfathom Deeps' Corrosive Globule) when this build started


def _gear_lists() -> dict[str, set[str]]:
    out: dict[str, set[str]] = {}
    for module in (south, west):
        for key, (boss, _stock, _stats) in module.LIST.items():
            out.setdefault(boss, set()).add(key)
    return out


def _declarations() -> tuple[dict, list[L.LootDecl], dict[str, str]]:
    """The merged registry, this file's loot declarations and the gear files' item keys (key -> declaring file)."""
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine = [e["_decl"] for e in merged["loot_declarations"]
                if Path(registry.declared_in(e) or "").name == "razorfen_downs_loot.py"]
        gear = {e["id"]: Path(registry.declared_in(e) or "").name for e in merged["item_declarations"]
                if Path(registry.declared_in(e) or "").name in GEAR_FILES}
    finally:
        registry.stop_provenance()
    return merged, mine, gear


def _heroic_table(text: str) -> dict[int, int]:
    found = re.search(r"^_HEROIC_ID(?:: [^=]+)? = (\{.*?\n\})", text, re.M | re.S)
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
        self.assertEqual(sum(sizes.values()), GEAR_ITEMS)  # the approved list: 18 alters + 13 adds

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
        self.assertEqual({k for k in self.items if not k.startswith("rfd_hm_")}, everything)

    def test_the_two_difficulties_use_the_same_group(self):
        for normal, (_boss, _rows, group) in BOSSES.items():
            self.assertIn((normal, group), self.lists)
            self.assertIn((self.heroic_id[normal], group), self.lists)

    def test_the_heroic_lists_are_the_normal_lists(self):
        for normal in BOSSES:
            self.assertEqual(self._list_of(normal).items, self._heroic_list_of(normal).items)

    def test_the_list_replaces_the_live_group_one_in_place(self):
        """Every live group 1 held only the body's declared stock items: the list takes group 1, and no live group
        above or beside it is a generic pool the list could displace (the references sit in groups 0 and 5)."""
        for normal, (_boss, rows, group) in BOSSES.items():
            with self.subTest(lootid=normal):
                self.assertEqual(group, LIST_GROUP)
                self.assertIn(LIST_GROUP, LIVE_GROUPS[normal])
                declared = {self.items[k].base for k in self._list_of(normal).items if self.items[k].base}
                self.assertEqual(rows, declared, "the live group 1 rows are the list's stock items")

    def test_the_generic_pools_stay_in_their_own_groups(self):
        """1129000 (group 0, Ragglesnout, Mordresh, Amnennar) and 1000337 (group 5, the same three) roll on top: no
        list takes group 0 or 5 and nothing is cut."""
        for normal in BOSSES:
            self.assertEqual(self._list_of(normal).group, LIST_GROUP)
        for decl in self.decls:
            self.assertNotIn(decl.group, (0, 5), decl.where)
        self.assertEqual([d for d in self.decls if d.removal or d.row_removal or d.pool_removal], [])
        self.assertFalse(KEPT_REFERENCES & {d.reference for d in self.decls if d.reference})

    def test_stock_items_keep_their_stock_entries_as_the_normal_tier(self):
        """18 of the 31 are stock items (`base=`: the stock entry is the Normal tier), the other 13 are new."""
        keys = {k for lootid in BOSSES for k in self._list_of(lootid).items}
        stock = {k for k in keys if self.items[k].base}
        self.assertEqual((len(stock), len(keys - stock)), (18, 13))
        self.assertEqual({self.items[k].base for k in stock}, STOCK_ENTRIES)

    def test_plaguemaws_list_is_the_idols_and_ragglesnouts_is_the_rares(self):
        """The Idol's list rides the event's last unit (7356), Ragglesnout's his own template (7354); both have a
        heroic copy (HANDOFF 2.6)."""
        self.assertEqual(set(self._list_of(PLAGUEMAW).items), self.gear[south.IDOL])
        self.assertEqual(set(self._list_of(RAGGLESNOUT).items), self.gear[west.RAGGLESNOUT])
        for entry in (PLAGUEMAW, RAGGLESNOUT):
            self.assertIn(entry, self.heroic_id)
            self.assertIn((self.heroic_id[entry], LIST_GROUP), self.lists)

    def test_no_token_and_no_set_item_is_declared(self):
        for decl in self.decls:
            for key in decl.items:
                self.assertTrue(key.startswith("rfd_"), key)
        self.assertFalse([d for d in self.decls if d.tier not in ("normal", "heroic", "heroic_hm")])

    # --- the hard mode ----------------------------------------------------------------------------------------------

    def test_the_hard_mode_is_a_loot_mode_two_group_on_amnennars_heroic_lootid_only(self):
        hard = [d for d in self.decls if d.loot_mode != L.LOOT_MODE_DEFAULT]
        self.assertEqual(len(hard), 1)
        decl = hard[0]
        self.assertEqual((decl.lootid, decl.group, decl.tier, decl.loot_mode, decl.picks, decl.reference,
                          decl.hard_mode_only),
                         (self.heroic_id[AMNENNAR], HARD_MODE_GROUP, "heroic_hm", L.LOOT_MODE_HARD_MODE_1, 1, None,
                          False))
        self.assertEqual(set(decl.items), HARD_MODE_KEYS)
        self.assertEqual(len(decl.items), 3)
        # his heroic default list is still there, the hard mode item drops on top of it
        self.assertIn((self.heroic_id[AMNENNAR], LIST_GROUP), self.lists)
        # the normal lootid has no hard mode group (heroic only)
        self.assertEqual([d for d in self.decls if d.lootid == AMNENNAR and d.loot_mode != L.LOOT_MODE_DEFAULT], [])
        # nobody else: he is the one carrier, the unit that dies last (HANDOFF 3.7)
        self.assertEqual({d.lootid for d in hard}, {self.heroic_id[AMNENNAR]})

    def test_the_hard_mode_items_are_the_gear_stages_three(self):
        keys = {e["id"] for e in self.merged["item_declarations"] if e["id"].startswith("rfd_hm_")}
        self.assertEqual(keys, HARD_MODE_KEYS)
        self.assertTrue(HARD_MODE_KEYS <= set(self.items))
        self.assertTrue(all(self.gear_keys[k] == "razorfen_downs_hard_mode.py" for k in HARD_MODE_KEYS))

    def test_the_hard_mode_group_does_not_collide_with_a_live_group_of_amnennar(self):
        self.assertNotIn(HARD_MODE_GROUP, LIVE_GROUPS[AMNENNAR])
        self.assertNotEqual(HARD_MODE_GROUP, LIST_GROUP)

    def test_the_hard_mode_items_are_on_no_list(self):
        listed = {k for lootid in BOSSES for k in self._list_of(lootid).items}
        self.assertFalse(listed & HARD_MODE_KEYS)

    # --- the only lootids that are declared -------------------------------------------------------------------------

    def test_only_the_six_bodies_and_their_heroic_lootids_are_named(self):
        named = {d.lootid for d in self.decls if d.lootid}
        want = set(BOSSES) | {self.heroic_id[b] for b in BOSSES}
        self.assertEqual(named, want)

    def test_the_quest_drops_are_not_declared(self):
        """The Skull of the Coldbringer (Amnennar's 100% quest row) and Malcin's Head stay as they are on their
        normal lootids (HANDOFF 2.6): no declaration lists, adds or cuts one (the heroic copy derives the Skull);
        Malcin has no declaration at all."""
        for decl in self.decls:
            self.assertFalse(set(decl.rows) & QUEST_DROPS, decl.where)
            self.assertFalse(set(decl.replaces_items) & QUEST_DROPS, decl.where)
            if decl.chance is not None:
                self.assertNotIn(decl.item_entry, QUEST_DROPS)
        self.assertNotIn(MALCIN, {d.lootid for d in self.decls})
        self.assertNotIn(MALCIN, self.heroic_id, "Malcin is normal only: no heroic body, no heroic lootid")

    def test_no_pool_is_declared_and_the_kit_units_carry_nothing(self):
        self.assertEqual([d for d in self.decls if d.pool_decl or d.reference or d.chance is not None], [])
        kit = {entry for entry in self.heroic_id if entry >= 300000}
        self.assertTrue(kit, "the kit units are in the heroic table")
        self.assertFalse(kit & {d.lootid for d in self.decls})
        # the wave units, the helpers and the Idol Room Spawner carry nothing either
        self.assertFalse({8611, 301996, 301997} & {d.lootid for d in self.decls})

    def test_no_declaration_names_a_quest_reward(self):
        for decl in self.decls:
            for key in decl.items:
                self.assertFalse(key.startswith("rfdq_"), key)


class HeroicLootidTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = DUNGEON.read_text(encoding="utf-8")
        cls.heroic_id = _heroic_table(cls.text)
        found = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*\(([\d,\s]+)\)\s*$", cls.text, re.M)
        cls.own = {int(x) for x in found[1].split(",") if x.strip()} if found else set()

    def test_the_dungeon_file_flag_is_on(self):
        self.assertRegex(self.text, r"(?m)^_HEROIC_BOSS_OWN_LOOT\s*=\s*True\s*$")

    def test_the_dungeon_file_gives_the_six_bodies_their_own_lootid_and_nothing_else(self):
        self.assertEqual(self.own, set(BOSSES))

    def test_the_loot_file_reads_the_dungeon_files_heroic_table(self):
        text = LOOT_FILE.read_text(encoding="utf-8")
        self.assertIn("HEROIC_ID[_normal]", text)
        self.assertIn("_HEROIC_ID", text)
        self.assertEqual(sorted(n for n in BOSSES if n not in self.heroic_id), [])

    def test_the_heroic_lootids_are_the_dungeon_files_predicted_mint(self):
        """The heroic lootids are PREDICTIONS (`_HEROIC_ID` of source/world/dungeons/razorfen_downs.py: the first write
        run mints the heroic entries in normal-entry order from 310844, the kit units after the stock set;
        test_razorfen_downs_heroic.py recomputes the table). All six bodies are STOCK entries, so their ids are the
        certain half of the mint. The loot file reads that table, so a reconciled table moves the declarations with
        it; this test fails loudly BEFORE the write run if another branch appended lines to
        source/world/heroic_ids.lock first, and AFTER it if the mint disagrees with the table."""
        lock = parse_lock(LOCK_PATH.read_text(encoding="utf-8"))
        fix = ("The heroic ids are predictions and the mint has shifted. Fix: take the real heroic entry of each unit "
               "from source/world/heroic_ids.lock and update `_HEROIC_ID` in source/world/dungeons/razorfen_downs.py"
               " and HEROIC_PREDICTED in source/npcs/razorfen_downs/_common.py (this WP's lists read the first).")
        pairs = {normal: self.heroic_id[normal] for normal in BOSSES}
        ours = {normal: lock.pairs[normal] for normal in pairs if normal in lock.pairs}
        if ours:  # after the write run: the lock is the truth
            for normal, heroic in pairs.items():
                if normal in ours:
                    self.assertEqual(ours[normal], heroic, f"creature {normal}: lock says {ours[normal]}. {fix}")
        else:  # before it: nothing of ours is in the lock and the first mint is 310844
            taken = sorted(h for h in lock.pairs.values() if h >= FIRST_HEROIC_ID)
            self.assertEqual(taken, [], f"the lock already holds ids from {FIRST_HEROIC_ID} ({taken[:3]}...) but none "
                                        f"of the Razorfen Downs creatures. {fix}")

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
        # Razorfen Downs has no chest and no pool of its own; the rule still holds for what it has.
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
        for path in sorted(PENDING.glob("*razorfen_downs*.sql")):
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
