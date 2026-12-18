"""
Maraudon build, WP L: the declarations in source/items/maraudon_loot.py (item keys from maraudon_list_a.py,
maraudon_list_b.py, maraudon_list_c.py and maraudon_hard_mode.py, the gear stage's, merged #234) and the dungeon file's
own-loot flag.

The nine bodies (Noxxion, Razorlash, Lord Vyletongue, Meshlok the Harvester, Celebras the Cursed, Rotgrip, Landslide,
Tinkerer Gizlock, Princess Theradras): each list at the Normal tier on the normal lootid and the Heroic tier on the
heroic body's own lootid, the lists the gear stage assigned (44 items), every list in the live group 1 it replaces in
place (nothing cut but Theradras's reference 35009 and the stock Blade 17780 in it), Theradras's two picks as a
reference pool, and her hard mode list as a LootMode 2 group on her heroic lootid. The rows themselves (and their rules
and rendering) are test_loot_tables.py's; the real plan (tiers, the live stock groups) is `generate.py --check`'s.

`test_no_chest_lists_an_item_twice` is the BRD duplicate-item rule: a loot table keyed (Entry, Item) that reaches one
item through two groups could hand it out twice, and a duplicate key fails db-import partway. Maraudon has no chest or
pool of its own beyond Theradras's two picks pools, so it checks every lootid's groups, the stock rows (pinned from the
live SELECT) and every pending Maraudon rev.

Every check passes before and after the write run (RB-109): the heroic lootids are the dungeon file's predicted mint
and the lock, when it holds ours, is the truth. No test probe id is minted here.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_loot.py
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

from lib import test_maraudon_hard_mode_items as hard_mode  # noqa: E402
from lib import test_maraudon_list_a_items as list_a  # noqa: E402
from lib import test_maraudon_list_b_items as list_b  # noqa: E402
from lib import test_maraudon_list_c_items as list_c  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.heroic_templates import LOCK_PATH, parse_lock  # noqa: E402

DUNGEON = TOOL_ROOT / "source" / "world" / "dungeons" / "maraudon.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "maraudon_loot.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
GEAR_FILES = {"maraudon_list_a.py", "maraudon_list_b.py", "maraudon_list_c.py", "maraudon_hard_mode.py"}

NOXXION, RAZORLASH, VYLETONGUE, MESHLOK = 13282, 12258, 12236, 12237
CELEBRAS, ROTGRIP, LANDSLIDE, GIZLOCK, THERADRAS = 12225, 13596, 12203, 13601, 12201

# normal lootid (the body's entry) -> (the gear tests' boss constant, the stock rows of its live group 1 (the list
# items the list replaces in place)).
# Live creature_loot_template 2026-12-17: every group 1 holds only the body's stock list items (Noxious Shooter and
# Gatorbite Axe at 20%, the rest at 0), except Theradras's, which is one reference row (35009, MinCount = MaxCount =
# 2) into her seven stock items and the Blade of Eternal Darkness.
BOSSES = {
    NOXXION: (list_a.NOXXION, {17744, 17745, 17746}),
    RAZORLASH: (list_a.RAZORLASH, {17748, 17749, 17750, 17751}),
    VYLETONGUE: (list_a.VYLETONGUE, {17752, 17754, 17755}),
    MESHLOK: (list_a.MESHLOK, {17741, 17742, 17767}),
    CELEBRAS: (list_b.CELEBRAS, {17738, 17739, 17740}),
    ROTGRIP: (list_b.ROTGRIP, {17728, 17730, 17732}),
    LANDSLIDE: (list_b.LANDSLIDE, {17734, 17736, 17737, 17943}),
    GIZLOCK: (list_c.GIZLOCK, {17717, 17718, 17719}),
    THERADRAS: (list_c.THERADRAS, set()),  # her stock items are inside the reference pool 35009
}
NAMES = {
    NOXXION: "Noxxion", RAZORLASH: "Razorlash", VYLETONGUE: "Lord Vyletongue", MESHLOK: "Meshlok the Harvester",
    CELEBRAS: "Celebras the Cursed", ROTGRIP: "Rotgrip", LANDSLIDE: "Landslide", GIZLOCK: "Tinkerer Gizlock",
    THERADRAS: "Princess Theradras",
}
SIZES = {NOXXION: 4, RAZORLASH: 5, VYLETONGUE: 4, MESHLOK: 3, CELEBRAS: 5, ROTGRIP: 4, LANDSLIDE: 5, GIZLOCK: 5,
         THERADRAS: 9}
# The live groups of each normal lootid (the same SELECT): group 5 on Meshlok is the world loot reference 1000246 and
# group 0 the cloth, food, quest items and stock drops that stay.
LIVE_GROUPS = {NOXXION: {0, 1}, RAZORLASH: {0, 1}, VYLETONGUE: {0, 1}, MESHLOK: {0, 1, 5}, CELEBRAS: {0, 1},
               ROTGRIP: {0, 1}, LANDSLIDE: {0, 1}, GIZLOCK: {0, 1}, THERADRAS: {0, 1}}
# The stock rows Theradras's group 1 held and her list drops: one reference row into 35009, which holds her seven
# stock list items and the Blade of Eternal Darkness (17780, 0.3%).
THERADRAS_STOCK_POOL = 35009
THERADRAS_STOCK_ITEMS = {17707, 17710, 17711, 17713, 17714, 17715, 17766}
STOCK_BLADE = 17780
# A stock list item that sits in a live group other than the list's: none (live scan of every loot table for the 33
# stock list items and the Blade, SELECT 2026-12-17: each drops only from its own body's group 1 or, Theradras's, from
# reference 35009; no other reference, gameobject, item loot, skinning, pickpocketing or vendor row lists them).
STOCK_ELSEWHERE: dict[tuple[int, int], int] = {}

# Rows and references that must never be cut: the Theradric Crystal Carving (17684, 80% quest required, group 0 of
# every boss), the Celebrian Rod (17702) and Diamond (17703), and the generic reference 1000246 (Meshlok's group 5).
QUEST_DROPS = {17684, 17702, 17703}
KEPT_REFERENCES = {1000246}

# The five Khans' live group 1 (SELECT 2026-12-17): reference rows into upstream Outland pools only, cut by F-1d.
KHAN_TBC_REFERENCES = {
    13738: (24025, 24036, 24043, 24044, 24045),
    13739: (24036, 24041, 24042, 24043, 24044, 24045, 24082),
    13740: (24036, 24037, 24039, 24040, 24041, 24043),
    13741: (24036, 24037, 24039, 24041),
    13742: (24036, 24037, 24038, 24039, 24040, 24041, 24042, 24043),
}

LIST_GROUP = 1
HARD_MODE_GROUP = 2
PICKS = 2
POOL_NORMAL, POOL_HEROIC = 1702000, 1702001
HARD_MODE_KEYS = {
    "mara_hm_chain_of_the_first_khans", "mara_hm_bond_of_stone", "mara_hm_zaetars_last_breath",
    "mara_hm_mothers_grief", "mara_hm_blade_of_eternal_darkness",
}
STOCK_ENTRIES = set().union(*(rows for rows in (v[1] for v in BOSSES.values()))) | THERADRAS_STOCK_ITEMS
# The 44 list items the gear stage declared: A 16 + B 14 + C 14.
GEAR_ITEMS = 44
FIRST_HEROIC_ID = 310877  # the lock ended at 310876 (Razorfen Downs' Flaming Skeleton) when this build started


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
                if Path(registry.declared_in(e) or "").name == "maraudon_loot.py"]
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
        cls.pool_removals = [d for d in cls.decls if d.pool_removal]
        cls.gear = _gear_lists()
        cls.heroic_id = _heroic_table(DUNGEON.read_text(encoding="utf-8"))

    def _list_of(self, lootid: int) -> L.LootDecl:
        return self.lists[(lootid, LIST_GROUP)]

    def _heroic_list_of(self, normal: int) -> L.LootDecl:
        return self.lists[(self.heroic_id[normal], LIST_GROUP)]

    # --- the lists -------------------------------------------------------------------------------------------------

    def test_each_boss_list_is_the_gear_stages_list_at_both_difficulties(self):
        for normal, (boss, _rows) in BOSSES.items():
            keys = set(self.gear[boss])
            for lootid, tier in ((normal, "normal"), (self.heroic_id[normal], "heroic")):
                with self.subTest(boss=NAMES[normal], lootid=lootid):
                    decl = self.lists[(lootid, LIST_GROUP)]
                    picks, reference = ((PICKS, POOL_NORMAL if tier == "normal" else POOL_HEROIC)
                                        if normal == THERADRAS else (1, None))
                    self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode),
                                     (tier, picks, reference, L.LOOT_MODE_DEFAULT))
                    self.assertEqual(set(decl.items), keys)
                    self.assertEqual(len(decl.items), len(keys))
                    self.assertTrue(keys <= set(self.items))
                    self.assertEqual(decl.replaces_items, (), "no stock list item is cut: every live row is declared")
                    refs = (THERADRAS_STOCK_POOL,) if normal == THERADRAS and tier == "normal" else ()
                    self.assertEqual(decl.replaces_references, refs)

    def test_list_sizes_are_the_docs_boss_list_rows(self):
        sizes = {lootid: len(self._list_of(lootid).items) for lootid in BOSSES}
        self.assertEqual(sizes, SIZES)
        self.assertEqual(sum(sizes.values()), GEAR_ITEMS)  # the approved list: 33 alters + 11 adds

    def test_every_gear_list_item_is_dropped_by_exactly_one_list(self):
        seen: dict[str, int] = {}
        for lootid in BOSSES:
            for key in self._list_of(lootid).items:
                self.assertNotIn(key, seen, f"{key} on {lootid} and {seen.get(key)}")
                seen[key] = lootid
        everything = set().union(*self.gear.values())
        self.assertEqual(set(seen), everything)
        self.assertEqual(len(everything), GEAR_ITEMS)
        # every declared gear item (everything but the five hard mode ones) is on a list
        self.assertEqual({k for k in self.items if not k.startswith("mara_hm_")}, everything)

    def test_the_two_difficulties_use_the_same_group(self):
        for normal in BOSSES:
            self.assertIn((normal, LIST_GROUP), self.lists)
            self.assertIn((self.heroic_id[normal], LIST_GROUP), self.lists)

    def test_the_heroic_lists_are_the_normal_lists(self):
        for normal in BOSSES:
            self.assertEqual(self._list_of(normal).items, self._heroic_list_of(normal).items)

    def test_the_list_replaces_the_live_group_one_in_place(self):
        """Every live group 1 held only the body's declared stock items: the list takes group 1, and no live group
        above or beside it is a generic pool the list could displace (Meshlok's reference sits in group 5)."""
        for normal, (_boss, rows) in BOSSES.items():
            if normal == THERADRAS:
                continue
            with self.subTest(lootid=normal):
                self.assertIn(LIST_GROUP, LIVE_GROUPS[normal])
                declared = {self.items[k].base for k in self._list_of(normal).items if self.items[k].base}
                self.assertEqual(rows, declared, "the live group 1 rows are the list's stock items")

    def test_the_generic_pools_stay_in_their_own_groups(self):
        """Meshlok's world loot reference 1000246 (group 5) and every group 0 roll on top: no list takes group 0 or 5
        and nothing but Theradras's stock reference is cut."""
        for decl in self.decls:
            if not decl.pool_removal:  # the pool removal has no group (0): it deletes a reference Entry
                self.assertNotIn(decl.group, (0, 5), decl.where)
        self.assertEqual([d for d in self.decls if d.row_removal], [])
        # The only group removals are the five Khans' group 1 (their upstream Outland pools, R-1-LOOT M1).
        self.assertEqual(sorted((d.lootid, d.group) for d in self.decls if d.removal),
                         [(khan, LIST_GROUP) for khan in sorted(KHAN_TBC_REFERENCES)])
        self.assertFalse(KEPT_REFERENCES & {d.reference for d in self.decls if d.reference})
        self.assertFalse(KEPT_REFERENCES & {r for d in self.decls for r in d.replaces_references})

    def test_stock_items_keep_their_stock_entries_as_the_normal_tier(self):
        """33 of the 44 are stock items (`base=`: the stock entry is the Normal tier), the other 11 are new."""
        keys = {k for lootid in BOSSES for k in self._list_of(lootid).items}
        stock = {k for k in keys if self.items[k].base}
        self.assertEqual((len(stock), len(keys - stock)), (33, 11))
        self.assertEqual({self.items[k].base for k in stock}, STOCK_ENTRIES)

    def test_meshloks_list_is_the_rares_and_it_has_a_heroic_copy(self):
        self.assertEqual(set(self._list_of(MESHLOK).items), self.gear[list_a.MESHLOK])
        self.assertEqual(len(self._list_of(MESHLOK).items), 3)
        self.assertIn(MESHLOK, self.heroic_id)
        self.assertIn((self.heroic_id[MESHLOK], LIST_GROUP), self.lists)

    def test_no_token_and_no_set_item_is_declared(self):
        for decl in self.decls:
            for key in decl.items:
                self.assertTrue(key.startswith("mara_"), key)
        tiers = ("normal", "heroic", "heroic_hm")
        self.assertFalse([d for d in self.decls if not (d.pool_removal or d.removal) and d.tier not in tiers])
        # tokens ride heroic lootids only: Maraudon has no set, so there is none anywhere
        self.assertEqual([k for d in self.decls for k in d.items if "token" in k], [])

    # --- Theradras: two picks, the stock reference and the stock Blade ----------------------------------------------

    def test_theradras_rolls_two_distinct_items_through_a_pool_at_each_difficulty(self):
        for lootid, tier, ref in ((THERADRAS, "normal", POOL_NORMAL),
                                  (self.heroic_id[THERADRAS], "heroic", POOL_HEROIC)):
            with self.subTest(lootid=lootid):
                decl = self.lists[(lootid, LIST_GROUP)]
                self.assertEqual((decl.picks, decl.reference, decl.tier), (PICKS, ref, tier))
                self.assertEqual(len(decl.items), 9)
                self.assertLessEqual(PICKS, len(decl.items), "two distinct picks need at least two items")

    def test_the_two_pools_are_in_the_loot_reference_more_range_and_are_distinct(self):
        self.assertNotEqual(POOL_NORMAL, POOL_HEROIC)
        used = sorted(d.reference for d in self.decls if d.reference and d.picks > 1)
        self.assertEqual(used, [POOL_NORMAL, POOL_HEROIC])
        for ref in used:
            self.assertTrue(1702000 <= ref <= 1702999, ref)

    def test_the_stock_pool_35009_is_replaced_and_deleted_and_nothing_else_is(self):
        decl = self._list_of(THERADRAS)
        self.assertEqual(decl.replaces_references, (THERADRAS_STOCK_POOL,))
        self.assertEqual([d.reference for d in self.pool_removals], [THERADRAS_STOCK_POOL])
        self.assertNotIn(THERADRAS_STOCK_POOL, {d.reference for d in self.decls if d.pool_decl or d.picks > 1})
        self.assertEqual(self._heroic_list_of(THERADRAS).replaces_references, ())

    def test_the_stock_blade_is_on_no_declared_list_and_the_hard_mode_blade_is_a_new_item(self):
        stock_blade = [k for k, d in self.items.items() if d.base == STOCK_BLADE]
        self.assertEqual(stock_blade, [], "no declared key takes the stock Blade 17780 as its Normal tier")
        hard_mode_blade = self.items["mara_hm_blade_of_eternal_darkness"]
        self.assertNotEqual(getattr(hard_mode_blade, "base", None), STOCK_BLADE)
        listed = {k for d in self.decls for k in d.items if d.loot_mode == L.LOOT_MODE_DEFAULT}
        self.assertNotIn("mara_hm_blade_of_eternal_darkness", listed)
        self.assertEqual({d.item_entry for d in self.chance_rows}, set(), "no loot_chance() row rolls the stock Blade")

    # --- the hard mode ----------------------------------------------------------------------------------------------

    def test_the_hard_mode_is_a_loot_mode_two_group_on_theradras_heroic_lootid_only(self):
        hard = [d for d in self.decls if d.loot_mode != L.LOOT_MODE_DEFAULT]
        self.assertEqual(len(hard), 1)
        decl = hard[0]
        self.assertEqual((decl.lootid, decl.group, decl.tier, decl.loot_mode, decl.picks, decl.reference,
                          decl.hard_mode_only),
                         (self.heroic_id[THERADRAS], HARD_MODE_GROUP, "heroic_hm", L.LOOT_MODE_HARD_MODE_1, 1, None,
                          False))
        self.assertEqual(set(decl.items), HARD_MODE_KEYS)
        self.assertEqual(len(decl.items), 5)
        # her heroic default list is still there, the hard mode item drops on top of it
        self.assertIn((self.heroic_id[THERADRAS], LIST_GROUP), self.lists)
        # the normal lootid has no hard mode group (heroic only)
        self.assertEqual([d for d in self.decls if d.lootid == THERADRAS and d.loot_mode != L.LOOT_MODE_DEFAULT], [])
        # nobody else: she is the one carrier, the unit that dies last (HANDOFF 3.7, D9H: the five Khans fall first)
        self.assertEqual({d.lootid for d in hard}, {self.heroic_id[THERADRAS]})

    def test_the_hard_mode_items_are_the_gear_stages_five(self):
        keys = {e["id"] for e in self.merged["item_declarations"] if e["id"].startswith("mara_hm_")}
        self.assertEqual(keys, HARD_MODE_KEYS)
        self.assertEqual(keys, set(hard_mode.DOC_LIST))
        self.assertTrue(HARD_MODE_KEYS <= set(self.items))
        self.assertTrue(all(self.gear_keys[k] == "maraudon_hard_mode.py" for k in HARD_MODE_KEYS))

    def test_the_hard_mode_group_does_not_collide_with_a_live_group_of_theradras(self):
        self.assertNotIn(HARD_MODE_GROUP, LIVE_GROUPS[THERADRAS])
        self.assertNotEqual(HARD_MODE_GROUP, LIST_GROUP)

    def test_the_hard_mode_items_are_on_no_list(self):
        listed = {k for lootid in BOSSES for k in self._list_of(lootid).items}
        self.assertFalse(listed & HARD_MODE_KEYS)

    # --- the only lootids that are declared -------------------------------------------------------------------------

    def test_only_the_nine_bodies_and_their_heroic_lootids_are_named(self):
        named = {d.lootid for d in self.decls if d.lootid and not d.removal}
        want = set(BOSSES) | {self.heroic_id[b] for b in BOSSES}
        self.assertEqual(named, want)

    def test_the_quest_drops_and_the_khans_gems_are_not_declared(self):
        """The Theradric Crystal Carving (every boss, 80% quest required), the Celebrian Rod (Noxxion) and Diamond
        (Vyletongue) stay as they are on their normal lootids (HANDOFF 2.6): no declaration lists, adds or cuts one
        (the heroic copy derives them). The five Khans (13738-13742) carry the hard mode trigger's gems in group 0:
        only their group 1 (the upstream Outland pools, R-1-LOOT M1) is cut, by a removal that lists nothing, and
        the spirits (12239-12243) are never touched."""
        for decl in self.decls:
            self.assertFalse(set(decl.rows) & QUEST_DROPS, decl.where)
            self.assertFalse(set(decl.replaces_items) & QUEST_DROPS, decl.where)
            if decl.chance is not None:
                self.assertNotIn(decl.item_entry, QUEST_DROPS)
        khans = {13738, 13739, 13740, 13741, 13742}
        spirits = {12239, 12240, 12241, 12242, 12243}
        self.assertFalse(spirits & {d.lootid for d in self.decls})
        for decl in self.decls:
            if decl.lootid in khans:
                self.assertTrue(decl.removal, decl.where)
                self.assertEqual(decl.group, LIST_GROUP, decl.where)    # never group 0 (the gem, the Carving)
                self.assertEqual(decl.replaces_items, (), decl.where)
                self.assertEqual(set(decl.replaces_references), set(KHAN_TBC_REFERENCES[decl.lootid]), decl.where)
                self.assertFalse(KEPT_REFERENCES & set(decl.replaces_references))
        self.assertEqual({d.lootid for d in self.decls if d.lootid in khans}, khans)
        for entry in (khans | spirits) & set(self.heroic_id):
            self.assertNotIn(self.heroic_id[entry], {d.lootid for d in self.decls})
        # Every cut pool is an upstream Outland one (24000-24100), never a Maraudon item or pool.
        self.assertTrue(all(24000 <= r <= 24100 for refs in KHAN_TBC_REFERENCES.values() for r in refs))

    def test_no_loot_chance_row_and_no_kit_unit_carries_loot(self):
        self.assertEqual(self.chance_rows, [])
        kit = {entry for entry in self.heroic_id if entry >= 300000}
        self.assertTrue(kit, "the kit units are in the heroic table")
        self.assertFalse(kit & {d.lootid for d in self.decls})

    def test_no_declaration_names_a_quest_reward(self):
        for decl in self.decls:
            for key in decl.items:
                self.assertFalse(key.startswith("maraq_"), key)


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
        self.assertIn("_HEROIC_ID", text)
        self.assertEqual(sorted(n for n in BOSSES if n not in self.heroic_id), [])

    def test_the_heroic_lootids_are_the_dungeon_files_predicted_mint(self):
        """The heroic lootids are PREDICTIONS (`_HEROIC_ID` of source/world/dungeons/maraudon.py: the first write run
        mints the heroic entries in normal-entry order from 310877, the kit units after the stock set;
        test_mara_heroic.py recomputes the table). All nine bodies are STOCK entries, so their ids are the certain half
        of the mint. The loot file reads that table, so a reconciled table moves the declarations with it; this test
        fails loudly BEFORE the write run if another branch appended lines to source/world/heroic_ids.lock first, and
        AFTER it if the mint disagrees with the table."""
        lock = parse_lock(LOCK_PATH.read_text(encoding="utf-8"))
        fix = ("The heroic ids are predictions and the mint has shifted. Fix: take the real heroic entry of each unit "
               "from source/world/heroic_ids.lock and update `_HEROIC_ID` in source/world/dungeons/maraudon.py"
               " and HEROIC_PREDICTED in source/npcs/maraudon/_common.py (this WP's lists read the first).")
        pairs = {normal: self.heroic_id[normal] for normal in BOSSES}
        ours = {normal: lock.pairs[normal] for normal in pairs if normal in lock.pairs}
        if ours:  # after the write run: the lock is the truth
            for normal, heroic in pairs.items():
                if normal in ours:
                    self.assertEqual(ours[normal], heroic, f"creature {normal}: lock says {ours[normal]}. {fix}")
        else:  # before it: nothing of ours is in the lock and the first mint is 310877
            taken = sorted(h for h in lock.pairs.values() if h >= FIRST_HEROIC_ID)
            self.assertEqual(taken, [], f"the lock already holds ids from {FIRST_HEROIC_ID} ({taken[:3]}...) but none "
                                        f"of the Maraudon creatures. {fix}")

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
        # Maraudon has no chest; the rule still holds for what it has.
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
        # no hand-declared pool (loot_pool): the two picks pools are boss_loot()'s; no chest or pool row of ours in a
        # pending rev
        self.assertEqual([d for d in self.decls if d.pool_decl], [])
        row = re.compile(r"\(\s*(\d+)\s*,\s*(\d+)\s*,")
        for path in sorted(PENDING.glob("*maraudon*.sql")):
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
