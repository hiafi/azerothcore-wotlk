"""
Sunken Temple build, WP L: the declarations in source/items/sunken_temple_loot.py (item keys from
sunken_temple_list_a.py, sunken_temple_list_b.py, sunken_temple_list_c.py and sunken_temple_hard_mode.py, the gear
stage's, merged #242), the hand SQL row of rev_loot_sunken_temple.sql and the dungeon file's own-loot flag.

The fights (HANDOFF 2.6, 7 #25 A and #26 A): Dreamscythe, the Weaver, Hazzas (the pair's list; Morphaz keeps his quest
items only) and Atal'alarion one equal-chance item a kill; Jammal'an and Ogom (on BOTH lootids: either body may die
second), the Avatar and the Shade two distinct picks through a reference pool; the six Defenders the shared eight at
the stock 36% as chance rows; the Spawn of Hakkar its two items at the stock rates; the Shade's three and
Atal'alarion's four hard mode items as LootMode 2 groups on their heroic lootids. The rows themselves (and their
rules and rendering) are test_loot_tables.py's; the real plan (tiers, the live stock groups) is
`generate.py --check`'s.

`test_no_chest_lists_an_item_twice` is the BRD duplicate-item rule: a loot table keyed (Entry, Item) that reaches one
item through two groups could hand it out twice, and a duplicate key fails db-import partway. Sunken Temple has no chest
or pool of its own beyond the three picks pools, so it checks every lootid's groups and the hand SQL rev.

Every check passes before and after the write run (RB-109): the heroic lootids are the dungeon file's predicted mint and
the lock, when it holds ours, is the truth. No test probe id is minted here.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_loot.py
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

from lib import test_sunken_temple_hard_mode_items as hard_mode  # noqa: E402
from lib import test_sunken_temple_list_a_items as list_a  # noqa: E402
from lib import test_sunken_temple_list_b_items as list_b  # noqa: E402
from lib import test_sunken_temple_list_c_items as list_c  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.heroic_templates import LOCK_PATH, parse_lock  # noqa: E402

DUNGEON = TOOL_ROOT / "source" / "world" / "dungeons" / "sunken_temple.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "sunken_temple_loot.py"
ITEM_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
HAND_SQL = PENDING / "rev_loot_sunken_temple.sql"
GEAR_FILES = {"sunken_temple_list_a.py", "sunken_temple_list_b.py", "sunken_temple_list_c.py",
              "sunken_temple_hard_mode.py"}

DREAMSCYTHE, WEAVER, MORPHAZ, HAZZAS = 5721, 5720, 5719, 5722
JAMMALAN, OGOM, AVATAR, SHADE, ATALALARION, SPAWN = 5710, 5711, 8443, 5709, 8580, 5708
DEFENDERS = (5712, 5713, 5714, 5715, 5716, 5717)
BOSS_BODIES = (SHADE, JAMMALAN, OGOM, *DEFENDERS, MORPHAZ, WEAVER, DREAMSCYTHE, HAZZAS, AVATAR, ATALALARION)
NAMES = {
    DREAMSCYTHE: "Dreamscythe", WEAVER: "Weaver", MORPHAZ: "Morphaz", HAZZAS: "Hazzas", JAMMALAN: "Jammal'an",
    OGOM: "Ogom", AVATAR: "Avatar of Hakkar", SHADE: "Shade of Eranikus", ATALALARION: "Atal'alarion",
    SPAWN: "Spawn of Hakkar", 5712: "Zolo", 5713: "Gasher", 5714: "Loro", 5715: "Hukku", 5716: "Zul'Lor",
    5717: "Mijan",
}

# The gear stage's fights (the gear tests' boss constants).
GEAR_FIGHT = {
    DREAMSCYTHE: list_a.DREAMSCYTHE, WEAVER: list_a.WEAVER, HAZZAS: list_a.MORPHAZ_HAZZAS,
    ATALALARION: list_a.ATALALARION, JAMMALAN: list_b.JAMMALAN_OGOM, OGOM: list_b.JAMMALAN_OGOM,
    AVATAR: list_b.AVATAR, SHADE: list_c.SHADE, SPAWN: list_c.SPAWN,
}
for _defender in DEFENDERS:
    GEAR_FIGHT[_defender] = list_c.DEFENDERS
SIZES = {DREAMSCYTHE: 4, WEAVER: 5, HAZZAS: 4, ATALALARION: 3, JAMMALAN: 7, OGOM: 7, AVATAR: 10, SHADE: 8, SPAWN: 2,
         **{d: 8 for d in DEFENDERS}}
# one equal-chance item a kill (group 1, a list of items), the live stock row it replaces
ONE_ITEM = (DREAMSCYTHE, WEAVER, HAZZAS, ATALALARION)
PICKS = {JAMMALAN: (1702002, 1702004), OGOM: (1702003, 1702005), AVATAR: (1702006, 1702007), SHADE: (1702008, 1702009)}
LIST_GROUP, HARD_MODE_GROUP = 1, 2
# The stock reference pools the lists replace and delete: 35010 the Defenders' (chance rows now), 35011 the dragons',
# 35012 the Avatar's, 35013 the Shade's (live SELECT 2026-12-19: only the boss rows named below roll them; no other
# loot table of any kind names one).
STOCK_POOLS = {35010: set(DEFENDERS), 35011: {DREAMSCYTHE, WEAVER, MORPHAZ, HAZZAS}, 35012: {AVATAR}, 35013: {SHADE}}
# the live groups of each normal lootid (the same SELECT): group 0 the cloth, food, quest items and stock drops that
# stay; the Spawn's group 5 is the world loot reference 1000249.
LIVE_GROUPS = {
    DREAMSCYTHE: {0, 1}, WEAVER: {0, 1}, MORPHAZ: {0, 1}, HAZZAS: {0, 1}, JAMMALAN: {0, 1}, OGOM: {0, 1},
    AVATAR: {0, 1}, SHADE: {0, 1}, ATALALARION: {0, 1}, SPAWN: {0, 5}, **{d: {0, 1} for d in DEFENDERS},
}
# The stock Normal tier entries of the lists' alters, per body (live group 1 / pool contents, SELECT 2026-12-19).
STOCK_LIVE = {
    JAMMALAN: {10806, 10807, 10808}, OGOM: {10803, 10804, 10805}, ATALALARION: {10798, 10799, 10800},
    SPAWN: {10801, 10802},
}
STOCK_POOL_ITEMS = {
    35010: {10783, 10784, 10785, 10786, 10787, 10788},
    35011: {10795, 10796, 10797, 12243, 12463, 12464, 12465, 12466},
    35012: {10838, 10842, 10843, 10844, 10845, 10846, 12462},
    35013: {10828, 10829, 10833, 10835, 10836, 10837, 10847},
}
DEFENDER_CHANCE = 4.5
SPAWN_CHANCES = {"sunk_slitherscale_boots": (47.4333, 1), "sunk_wingveil_cloak": (26.078, 2)}
# Quest and key rows that must never be declared, cut or listed: the Head of Jammal'an (6212) and the Fetish of Hakkar
# (6181), Morphaz's class items (20019, 20022, 20025, 20085), the Essence of Eranikus (10454) and of Hakkar (10663),
# the Defenders' feathers (20606, 20607, 20608), Atal'alarion's Putrid Vine (22444).
QUEST_DROPS = {6212, 6181, 20019, 20022, 20025, 20085, 10454, 10663, 20606, 20607, 20608, 22444}
KEPT_REFERENCES = {1000249, 1109000}
HARD_MODE_KEYS = {
    SHADE: {"sunk_hm_the_dreamers_lid", "sunk_hm_waking_nightmare", "sunk_hm_shroud_of_the_green_flight"},
    ATALALARION: {"sunk_hm_seal_of_the_first_chain", "sunk_hm_band_of_the_banished", "sunk_hm_jailers_torc",
                  "sunk_hm_bloodletters_fetish"},
}
GEAR_ITEMS = 51
FIRST_HEROIC_ID = 310927  # the lock ended at 310926 (Maraudon's Spirit of Magra) when this build started


def _lock_entries() -> dict[tuple[str, str], int]:
    entries = {}
    for line in ITEM_LOCK.read_text(encoding="utf-8").splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[0].isdigit() and "retired" not in parts:
            entries[(parts[1], parts[2])] = int(parts[0])
    return entries


def _gear_lists() -> dict[str, set[str]]:
    out: dict[str, set[str]] = {}
    for module in (list_a, list_b, list_c):
        for key, (boss, _stock, _stats) in module.LIST.items():
            out.setdefault(boss, set()).add(key)
    return out


def _declarations() -> tuple[dict, list[L.LootDecl], dict[str, str]]:
    """The merged registry, this file's loot declarations and the gear files' item keys (key -> declaring file)."""
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine = [e["_decl"] for e in merged["loot_declarations"]
                if Path(registry.declared_in(e) or "").name == "sunken_temple_loot.py"]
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
        cls.chances = [d for d in cls.decls if d.chance is not None]
        cls.group_removals = [d for d in cls.decls if d.removal]
        cls.row_removals = [d for d in cls.decls if d.row_removal]
        cls.pool_removals = [d for d in cls.decls if d.pool_removal]
        cls.copies = [d for d in cls.decls if d.copy_only]
        cls.gear = _gear_lists()
        cls.heroic_id = _heroic_table(DUNGEON.read_text(encoding="utf-8"))
        cls.lock = _lock_entries()

    def _heroic(self, normal: int) -> int:
        return self.heroic_id[normal]

    def _chances_of(self, lootid: int) -> list[L.LootDecl]:
        return sorted((d for d in self.chances if d.lootid == lootid), key=lambda d: (d.group, d.item_entry))

    # --- the lists -------------------------------------------------------------------------------------------------

    def test_each_one_item_list_is_the_gear_stages_list_at_both_difficulties(self):
        for normal in ONE_ITEM:
            keys = self.gear[GEAR_FIGHT[normal]]
            for lootid, tier in ((normal, "normal"), (self._heroic(normal), "heroic")):
                with self.subTest(boss=NAMES[normal], lootid=lootid):
                    decl = self.lists[(lootid, LIST_GROUP)]
                    self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode),
                                     (tier, 1, None, L.LOOT_MODE_DEFAULT))
                    self.assertEqual(set(decl.items), keys)
                    self.assertEqual(len(decl.items), SIZES[normal])
                    self.assertTrue(keys <= set(self.items))
                    self.assertEqual(decl.replaces_items, (), "no stock list item is cut: every live row is declared")

    def test_the_pair_avatar_and_shade_drop_two_distinct_picks_through_a_pool(self):
        for normal, (pool_normal, pool_heroic) in PICKS.items():
            keys = self.gear[GEAR_FIGHT[normal]]
            for lootid, tier, ref in ((normal, "normal", pool_normal), (self._heroic(normal), "heroic", pool_heroic)):
                with self.subTest(boss=NAMES[normal], lootid=lootid):
                    decl = self.lists[(lootid, LIST_GROUP)]
                    self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode),
                                     (tier, 2, ref, L.LOOT_MODE_DEFAULT))
                    self.assertEqual(set(decl.items), keys)
                    self.assertEqual(len(decl.items), SIZES[normal])
                    self.assertLessEqual(decl.picks, len(decl.items), "two distinct picks need at least two items")
                    self.assertEqual(decl.replaces_items, ())

    def test_jammalan_and_ogom_carry_the_same_list_on_both_bodies(self):
        """The second death carries the kill (STAGE-D4): either body may be it, so each has the whole list."""
        self.assertEqual(self.lists[(JAMMALAN, LIST_GROUP)].items, self.lists[(OGOM, LIST_GROUP)].items)
        self.assertEqual(self.lists[(self._heroic(JAMMALAN), LIST_GROUP)].items,
                         self.lists[(self._heroic(OGOM), LIST_GROUP)].items)
        self.assertEqual(len(self.lists[(JAMMALAN, LIST_GROUP)].items), 7)
        self.assertEqual({JAMMALAN, OGOM, self._heroic(JAMMALAN), self._heroic(OGOM)},
                         {d.lootid for d in self.lists.values() if d.picks == 2 and len(d.items) == 7})

    def test_the_four_pools_pairs_are_in_the_loot_reference_more_range_and_distinct(self):
        used = sorted(d.reference for d in self.decls if d.reference and d.picks > 1)
        self.assertEqual(used, sorted(ref for pair in PICKS.values() for ref in pair))
        self.assertEqual(len(set(used)), len(used))
        for ref in used:
            self.assertTrue(1702002 <= ref <= 1702999, ref)  # 1702000-1702001 are Maraudon's

    def test_the_defenders_roll_the_shared_eight_once_at_36_percent(self):
        keys = self.gear[list_c.DEFENDERS]
        stock = {key: list_c.LIST[key][1] for key in keys}
        for normal in DEFENDERS:
            for lootid, tier in ((normal, "normal"), (self._heroic(normal), "heroic")):
                with self.subTest(defender=NAMES[normal], lootid=lootid):
                    rows = self._chances_of(lootid)
                    want = sorted(
                        (self.lock[(key, tier)], DEFENDER_CHANCE, LIST_GROUP, L.LOOT_MODE_DEFAULT, None)
                        for key in keys)
                    self.assertEqual(sorted((d.item_entry, d.chance, d.group, d.loot_mode, d.reference)
                                            for d in rows), want)
                    self.assertAlmostEqual(sum(d.chance for d in rows), 36.0)
                    self.assertEqual(len(rows), 8)
                    self.assertNotIn((lootid, LIST_GROUP), self.lists, "a group is chance rows or one list")
        for key in keys:  # a stock alter is its own Normal tier, a new item a minted line; Heroic is always minted
            if stock[key]:
                self.assertEqual(self.lock[(key, "normal")], stock[key])
            self.assertNotEqual(self.lock[(key, "normal")], self.lock[(key, "heroic")])
        self.assertEqual(len([k for k in keys if stock[k]]), 6)

    def test_the_defenders_chance_rows_name_the_stock_pool_they_replace_once_each(self):
        for normal in DEFENDERS:
            replaced = [r for d in self._chances_of(normal) for r in d.replaces_references]
            self.assertEqual(replaced, [35010], NAMES[normal])
            self.assertEqual([r for d in self._chances_of(self._heroic(normal)) for r in d.replaces_references], [])

    def test_the_spawn_keeps_its_two_items_at_their_stock_rates_in_groups_of_their_own(self):
        for lootid, tier in ((SPAWN, "normal"), (self._heroic(SPAWN), "heroic")):
            with self.subTest(lootid=lootid):
                rows = self._chances_of(lootid)
                want = sorted((self.lock[(key, tier)], chance, group)
                              for key, (chance, group) in SPAWN_CHANCES.items())
                self.assertEqual(sorted((d.item_entry, d.chance, d.group) for d in rows), want)
                self.assertEqual({d.loot_mode for d in rows}, {L.LOOT_MODE_DEFAULT})
        self.assertEqual({self.lock[(k, "normal")] for k in SPAWN_CHANCES}, STOCK_LIVE[SPAWN])
        removal = [d for d in self.row_removals if d.lootid == SPAWN]
        self.assertEqual([(d.group, set(d.rows)) for d in removal], [(0, STOCK_LIVE[SPAWN])])
        self.assertEqual({k for k in SPAWN_CHANCES}, self.gear[list_c.SPAWN])

    def test_every_gear_list_item_is_dropped_by_exactly_one_fight(self):
        fight_of: dict[str, str] = {}
        by_fight = {
            "Dreamscythe": self.lists[(DREAMSCYTHE, 1)].items, "Weaver": self.lists[(WEAVER, 1)].items,
            "Hazzas": self.lists[(HAZZAS, 1)].items, "Atal'alarion": self.lists[(ATALALARION, 1)].items,
            "Jammal'an and Ogom": self.lists[(JAMMALAN, 1)].items, "Avatar": self.lists[(AVATAR, 1)].items,
            "Shade": self.lists[(SHADE, 1)].items,
            "Defenders": tuple(self.gear[list_c.DEFENDERS]), "Spawn": tuple(SPAWN_CHANCES),
        }
        for fight, keys in by_fight.items():
            for key in keys:
                self.assertNotIn(key, fight_of, f"{key}: {fight} and {fight_of.get(key)}")
                fight_of[key] = fight
        everything = set().union(*self.gear.values())
        self.assertEqual(set(fight_of), everything)
        self.assertEqual(len(everything), GEAR_ITEMS)
        # every declared gear item (everything but the seven hard mode ones) is on a fight
        self.assertEqual({k for k in self.items if not k.startswith("sunk_hm_")}, everything)

    def test_list_sizes_are_the_docs_boss_list_rows(self):
        self.assertEqual(sum(len(v) for v in self.gear.values()), GEAR_ITEMS)
        for normal in (*ONE_ITEM, AVATAR, SHADE):
            self.assertEqual(len(self.lists[(normal, LIST_GROUP)].items), SIZES[normal], NAMES[normal])
        self.assertEqual(len(self.lists[(JAMMALAN, LIST_GROUP)].items), SIZES[JAMMALAN])

    def test_the_two_difficulties_use_the_same_group_and_the_same_items(self):
        for normal in (*ONE_ITEM, JAMMALAN, OGOM, AVATAR, SHADE):
            self.assertIn((normal, LIST_GROUP), self.lists)
            self.assertIn((self._heroic(normal), LIST_GROUP), self.lists)
            self.assertEqual(self.lists[(normal, LIST_GROUP)].items,
                             self.lists[(self._heroic(normal), LIST_GROUP)].items)

    def test_the_stock_rows_the_lists_replace_are_all_declared_items_or_named_pools(self):
        """Every stock list item of the live groups (and of the stock pools) is a declared alter's Normal tier, so the
        lists replace them in place and nothing is cut: no `replaces_items` anywhere."""
        declared = {self.items[k].base for k in self.items if getattr(self.items[k], "base", None)}
        for normal, rows in STOCK_LIVE.items():
            self.assertTrue(rows <= declared, NAMES[normal])
        for pool, items in STOCK_POOL_ITEMS.items():
            self.assertTrue(items <= declared, pool)
        self.assertEqual([d for d in self.decls if d.replaces_items], [])

    def test_the_generic_pools_stay_in_their_own_groups(self):
        """The Spawn's world loot reference (group 5) and every group 0 roll on top: no list takes group 0 or 5 and
        the only cuts are the stock pools, Morphaz's group and the Spawn's two group 0 rows."""
        for decl in self.decls:
            if decl.listing:
                self.assertNotIn(decl.group, (0, 5), decl.where)
        self.assertEqual([(d.lootid, d.group) for d in self.group_removals], [(MORPHAZ, LIST_GROUP)])
        self.assertEqual([(d.lootid, d.group) for d in self.row_removals], [(SPAWN, 0)])
        self.assertFalse(KEPT_REFERENCES & {d.reference for d in self.decls if d.reference})
        self.assertFalse(KEPT_REFERENCES & {r for d in self.decls for r in d.replaces_references})

    def test_stock_items_keep_their_stock_entries_as_the_normal_tier(self):
        """The alters (`base=`: the stock entry is the Normal tier) and the new items of the 51."""
        keys = set().union(*self.gear.values())
        stock = {k for k in keys if self.items[k].base}
        self.assertEqual((len(stock), len(keys - stock)), (39, 12))

    def test_no_token_and_no_set_item_is_declared(self):
        for decl in self.decls:
            for key in decl.items:
                self.assertTrue(key.startswith("sunk_"), key)
        tiers = ("normal", "heroic", "heroic_hm")
        self.assertFalse([d for d in self.decls if d.listing and not d.removal and d.chance is None
                                  and d.tier not in tiers])
        self.assertEqual([k for d in self.decls for k in d.items if "token" in k], [])

    # --- the stock pools -------------------------------------------------------------------------------------------

    def test_the_four_stock_pools_are_replaced_and_deleted_and_nothing_else_is(self):
        self.assertEqual(sorted(d.reference for d in self.pool_removals), sorted(STOCK_POOLS))
        replaced: dict[int, set[int]] = {}
        for decl in self.decls:
            for ref in decl.replaces_references:
                replaced.setdefault(ref, set()).add(decl.lootid)
        self.assertEqual(replaced, STOCK_POOLS)
        # a removed pool is never one of this file's own
        own = {d.reference for d in self.decls if d.reference and not d.pool_removal}
        self.assertFalse(own & set(STOCK_POOLS))

    def test_morphaz_drops_no_list_and_keeps_his_quest_items(self):
        removal = [d for d in self.group_removals if d.lootid == MORPHAZ]
        self.assertEqual(len(removal), 1)
        self.assertEqual((removal[0].group, removal[0].replaces_references), (LIST_GROUP, (35011,)))
        self.assertEqual([d.lootid for d in self.copies], [self._heroic(MORPHAZ)])
        self.assertNotIn((MORPHAZ, LIST_GROUP), self.lists)
        self.assertNotIn((self._heroic(MORPHAZ), LIST_GROUP), self.lists)
        # the pair's list is Hazzas's (the unit D3 leaves the loot on)
        self.assertEqual(set(self.lists[(HAZZAS, LIST_GROUP)].items), self.gear[list_a.MORPHAZ_HAZZAS])

    # --- the hard modes ---------------------------------------------------------------------------------------------

    def test_the_hard_modes_are_loot_mode_two_groups_on_the_heroic_lootids_only(self):
        hard = [d for d in self.decls if d.listing and not d.removal and d.loot_mode != L.LOOT_MODE_DEFAULT]
        self.assertEqual(sorted(d.lootid for d in hard), sorted([self._heroic(SHADE), self._heroic(ATALALARION)]))
        for decl in hard:
            carrier = SHADE if decl.lootid == self._heroic(SHADE) else ATALALARION
            with self.subTest(boss=NAMES[carrier]):
                self.assertEqual((decl.group, decl.tier, decl.loot_mode, decl.picks, decl.reference,
                                  decl.hard_mode_only),
                                 (HARD_MODE_GROUP, "heroic_hm", L.LOOT_MODE_HARD_MODE_1, 1, None, False))
                self.assertEqual(set(decl.items), HARD_MODE_KEYS[carrier])
                # the heroic default list is still there: the hard mode item drops on top of it
                self.assertIn((decl.lootid, LIST_GROUP), self.lists)
        # the normal lootids carry no hard mode group (heroic only)
        self.assertEqual([d for d in hard if d.lootid in (SHADE, ATALALARION)], [])

    def test_the_hard_mode_items_are_the_gear_stages_seven(self):
        keys = {e["id"] for e in self.merged["item_declarations"] if e["id"].startswith("sunk_hm_")}
        self.assertEqual(keys, set(hard_mode.DOC_LIST))
        self.assertEqual(keys, HARD_MODE_KEYS[SHADE] | HARD_MODE_KEYS[ATALALARION])
        self.assertEqual((len(HARD_MODE_KEYS[SHADE]), len(HARD_MODE_KEYS[ATALALARION])), (3, 4))
        self.assertTrue(all(self.gear_keys[k] == "sunken_temple_hard_mode.py" for k in keys))

    def test_the_hard_mode_group_does_not_collide_with_a_live_group_of_its_carrier(self):
        for carrier in (SHADE, ATALALARION):
            self.assertNotIn(HARD_MODE_GROUP, LIVE_GROUPS[carrier])
        self.assertNotEqual(HARD_MODE_GROUP, LIST_GROUP)

    def test_the_hard_mode_items_are_on_no_list(self):
        listed = {k for d in self.lists.values() if d.loot_mode == L.LOOT_MODE_DEFAULT for k in d.items}
        listed |= {k for k in SPAWN_CHANCES}
        self.assertFalse(listed & (HARD_MODE_KEYS[SHADE] | HARD_MODE_KEYS[ATALALARION]))

    # --- the only lootids that are declared ---------------------------------------------------------------------------

    def test_only_the_boss_bodies_and_the_spawn_with_their_heroic_lootids_are_named(self):
        named = {d.lootid for d in self.decls if d.lootid}
        want = set(BOSS_BODIES) | {self.heroic_id[b] for b in BOSS_BODIES} | {SPAWN, self._heroic(SPAWN)}
        self.assertEqual(named, want)

    def test_the_quest_drops_are_not_declared(self):
        """The Head and the Fetish, Morphaz's class items, both Essences, the Defenders' feathers and the Putrid Vine
        stay as they are on their normal lootids (HANDOFF 2.6): no declaration lists, adds or cuts one (the heroic copy
        derives them)."""
        for decl in self.decls:
            self.assertFalse(set(decl.rows) & QUEST_DROPS, decl.where)
            self.assertFalse(set(decl.replaces_items) & QUEST_DROPS, decl.where)
            if decl.chance is not None:
                self.assertNotIn(decl.item_entry, QUEST_DROPS)

    def test_no_kit_unit_carries_loot(self):
        kit = {entry for entry in self.heroic_id if entry >= 300000}
        self.assertTrue(kit, "the kit units are in the heroic table")
        self.assertFalse(kit & {d.lootid for d in self.decls})
        self.assertFalse({self.heroic_id[e] for e in kit} & {d.lootid for d in self.decls})

    def test_no_declaration_names_a_quest_reward(self):
        for decl in self.decls:
            for key in decl.items:
                self.assertFalse(key.startswith("sunkq_"), key)

    def test_the_chance_entries_are_the_locks_tier_lines(self):
        """A `loot_chance()` row names an item_template entry: each is the lock's Normal or Heroic line of a gear key
        (a stock alter's Normal tier is its stock id, `base`)."""
        by_entry = {entry: key for (key, tier), entry in self.lock.items() if tier in ("normal", "heroic")}
        heroic_ids = set(self.heroic_id.values())
        for decl in self.chances:
            with self.subTest(where=decl.where):
                self.assertIn(decl.item_entry, by_entry)
                key = by_entry[decl.item_entry]
                self.assertTrue(key.startswith("sunk_") and not key.startswith("sunk_hm_"), key)
                tier = "heroic" if decl.lootid in heroic_ids else "normal"
                self.assertEqual(self.lock[(key, tier)], decl.item_entry)


class HandSqlTest(unittest.TestCase):
    def test_ogom_carries_the_head_of_jammalan_like_jammalan(self):
        text = HAND_SQL.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_loot_template` WHERE `Entry` = 5711 AND `Item` = 6212;", text)
        rows = re.findall(r"^\(([\d, ]+), '((?:[^']|'')*)'\)", text, re.M)
        self.assertEqual(rows, [("5711, 6212, 0, 100, 1, 1, 0, 1, 1", "Ogom the Wretched - Head of Jammal''an")])

    def test_the_hand_sql_is_one_insert_into_creature_loot_template(self):
        text = HAND_SQL.read_text(encoding="utf-8")
        statements = [line for line in text.split("\n") if re.match(r"(INSERT|DELETE|UPDATE|REPLACE)\b", line)]
        self.assertEqual(len(statements), 2)  # the DELETE and the INSERT, both on creature_loot_template
        for statement in re.findall(r"(?:INSERT INTO|DELETE FROM) `(\w+)`", text):
            self.assertEqual(statement, "creature_loot_template")


class HeroicLootidTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = DUNGEON.read_text(encoding="utf-8")
        cls.heroic_id = _heroic_table(cls.text)
        found = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*\(([\d,\s]+)\)\s*$", cls.text, re.M)
        cls.own = {int(x) for x in found[1].split(",") if x.strip()} if found else set()

    def test_the_dungeon_file_flag_is_on(self):
        self.assertRegex(self.text, r"(?m)^_HEROIC_BOSS_OWN_LOOT\s*=\s*True\s*$")

    def test_the_dungeon_file_gives_the_fifteen_boss_bodies_and_the_spawn_their_own_lootid(self):
        self.assertEqual(self.own, {*BOSS_BODIES, SPAWN})
        self.assertEqual(len(self.own), 16)

    def test_the_spawn_takes_only_its_lootid_as_an_override(self):
        self.assertRegex(self.text, r"(?m)^\s+5708: dict\(columns=_own_loot\(5708\)\),")

    def test_the_loot_file_reads_the_dungeon_files_heroic_table(self):
        text = LOOT_FILE.read_text(encoding="utf-8")
        self.assertIn("HEROIC_ID[_normal]", text)
        self.assertIn("_HEROIC_ID", text)
        self.assertEqual(sorted(n for n in (*BOSS_BODIES, SPAWN) if n not in self.heroic_id), [])

    def test_the_heroic_lootids_are_the_dungeon_files_predicted_mint(self):
        """The heroic lootids are PREDICTIONS (`_HEROIC_ID` of source/world/dungeons/sunken_temple.py: the first write
        run mints the heroic entries in normal-entry order from 310927, the kit units after the stock set;
        test_sunk_heroic.py recomputes the table). All 16 bodies are STOCK entries, so their ids are the certain half of
        the mint. The loot file reads that table, so a reconciled table moves the declarations with it; this test fails
        loudly BEFORE the write run if another branch appended lines to source/world/heroic_ids.lock first, and AFTER
        it if the mint disagrees with the table."""
        lock = parse_lock(LOCK_PATH.read_text(encoding="utf-8"))
        fix = ("The heroic ids are predictions and the mint has shifted. Fix: take the real heroic entry of each unit "
               "from source/world/heroic_ids.lock and update `_HEROIC_ID` in source/world/dungeons/sunken_temple.py "
               "and HEROIC_PREDICTED in source/npcs/sunken_temple/_common.py (the lists read the first).")
        pairs = {normal: self.heroic_id[normal] for normal in (*BOSS_BODIES, SPAWN)}
        ours = {normal: lock.pairs[normal] for normal in pairs if normal in lock.pairs}
        if ours:  # after the write run: the lock is the truth
            for normal, heroic in pairs.items():
                if normal in ours:
                    self.assertEqual(ours[normal], heroic, f"creature {normal}: lock says {ours[normal]}. {fix}")
        else:  # before it: nothing of ours is in the lock and the first mint is 310927
            taken = sorted(h for h in lock.pairs.values() if h >= FIRST_HEROIC_ID)
            self.assertEqual(taken, [], f"the lock already holds ids from {FIRST_HEROIC_ID} ({taken[:3]}...) but none "
                                        f"of the Sunken Temple creatures. {fix}")

    def test_the_predicted_stock_lootids_are_the_stock_set_in_entry_order(self):
        stock = sorted(n for n in self.heroic_id if n < 300000)
        self.assertEqual([self.heroic_id[n] for n in stock],
                         list(range(FIRST_HEROIC_ID, FIRST_HEROIC_ID + len(stock))))
        for normal in (*BOSS_BODIES, SPAWN):
            self.assertIn(normal, stock, f"{NAMES[normal]} is a stock entry, so its heroic id is the certain half")


class DuplicateItemTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls, cls.gear_keys = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"] in cls.gear_keys}

    def test_no_chest_lists_an_item_twice(self):
        # Sunken Temple has no chest; the rule still holds for what it has.
        # creature_loot_template is keyed (Entry, Item, Reference, GroupId) and the engine skips a duplicate only inside
        # one group, so an item reachable through two groups of one lootid could drop twice, and a duplicate key fails
        # db-import partway (the BRD / Dire Maul LESSONS): every lootid's groups name an item once, the stock rows
        # included (the chance rows by entry, the lists by key and by the stock entry they replace).
        by_lootid: dict[int, list[tuple[int, str]]] = {}
        for decl in self.decls:
            if decl.chance is not None:
                by_lootid.setdefault(decl.lootid, []).append((decl.group, f"entry {decl.item_entry}"))
            elif decl.listing and not decl.removal:
                for key in decl.items:
                    stock = self.items[key].base if key in self.items else None
                    by_lootid.setdefault(decl.lootid, []).append((decl.group, f"entry {stock}" if stock else key))
        # no stock row stays in a group of its own beside a list or chance row: the live group 1 / 0 rows are all
        # replaced (the Spawn's two group 0 rows are removed in the same declaration set)
        for lootid, reached in by_lootid.items():
            names = [name for _group, name in reached]
            self.assertEqual(len(names), len(set(names)), f"lootid {lootid} can drop an item through two groups")
        # no hand-declared pool (loot_pool): the three picks pools are boss_loot()'s; no chest or pool row of ours in
        # the hand SQL rev (one creature_loot_template row)
        self.assertEqual([d for d in self.decls if d.pool_decl], [])
        row = re.compile(r"\(\s*(\d+)\s*,\s*(\d+)\s*,")
        text = HAND_SQL.read_text(encoding="utf-8")
        for table in ("gameobject_loot_template", "item_loot_template", "reference_loot_template",
                      "creature_loot_template"):
            seen: set[tuple[str, str]] = set()
            for statement in re.findall(rf"INSERT INTO `{table}`[^;]*;", text, re.S):
                values = statement.split("VALUES", 1)[-1]
                for entry, item in row.findall(values):
                    self.assertNotIn((entry, item), seen, f"{HAND_SQL.name}: {table} ({entry}, {item}) twice")
                    seen.add((entry, item))

    def test_a_list_item_is_on_no_other_group_of_its_lootid(self):
        for decl in self.decls:
            if decl.chance is None and decl.listing and not decl.removal:
                rivals = [d for d in self.decls if d.lootid == decl.lootid and d.group != decl.group
                          and set(d.items) & set(decl.items)]
                self.assertEqual(rivals, [], decl.where)

    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in (LOOT_FILE, Path(__file__), HAND_SQL):
            text = path.read_text(encoding="utf-8")
            for number, line in enumerate(text.split("\n"), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number}")
            self.assertTrue(text.endswith("\n"), path.name)
            self.assertNotIn(chr(0x2014), text, f"{path.name}: no em dashes")
            self.assertNotIn("\t", text, path.name)


if __name__ == "__main__":
    unittest.main()
