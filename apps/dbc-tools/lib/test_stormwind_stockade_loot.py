"""
Stormwind Stockade build, WP L-1: the declarations in source/items/stormwind_stockade_loot.py (item keys from
stormwind_stockade.py and stormwind_stockade_hard_mode.py, the gear stage committed in e7b192e8a).

Targorr, Bruegal (the rare), Dextren, Kam, Hamhock and Bazil: each list at the Normal tier on the normal lootid and the
Heroic tier on the heroic body's own lootid, the four stock items kept in place (`item(base=)`), Kam's stock 1% row cut,
the quest drops, cloth, food and the world reference groups untouched, and Bazil's three hard mode items at LootMode 2.
Nothing here drops from a chest, so the BRD duplicate-item rule (`test_no_chest_lists_an_item_twice`) is checked over
the declarations and every pending Stockade rev. The rows themselves (and their rules and rendering) are
test_loot_tables.py's; the real plan (tiers, the live stock groups) is `generate.py --check`'s.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_loot.py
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

from lib import test_stormwind_stockade_items as gear  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.heroic_templates import LOCK_PATH, parse_lock  # noqa: E402

DUNGEON = TOOL_ROOT / "source" / "world" / "dungeons" / "stormwind_stockade.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "stormwind_stockade_loot.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"

TARGORR, BRUEGAL, DEXTREN, KAM, HAMHOCK, BAZIL = (
    gear.TARGORR, gear.BRUEGAL, gear.DEXTREN, gear.KAM, gear.HAMHOCK, gear.BAZIL)

# boss -> (normal lootid, heroic lootid, the list's group). The heroic lootid is the heroic body's own entry, a
# PREDICTION until the write run (the first mint of heroic_ids.lock from 310640, in normal-entry order). The group is
# the first one the live normal rows leave free, except Bruegal's stock group 1 (exactly his three items), which the
# list replaces in place.
LOOTIDS = {
    TARGORR: (1696, 310642, 4), BRUEGAL: (1720, 310650, 1), DEXTREN: (1663, 310640, 3), KAM: (1666, 310641, 5),
    HAMHOCK: (1717, 310649, 2), BAZIL: (1716, 310648, 2),
}
SIZES = {TARGORR: 6, BRUEGAL: 3, DEXTREN: 6, KAM: 6, HAMHOCK: 6, BAZIL: 7}
BAZIL_HEROIC = LOOTIDS[BAZIL][1]
HARD_MODE_GROUP = 3
HARD_MODE = {
    "stockade_hm_stockade_guards_lantern", "stockade_hm_riot_leaders_whistle", "stockade_hm_blade_left_in_the_dark",
}

# The live creature_loot_template groups of each boss's normal lootid (SELECT 2026-12-06): a list never takes one of
# these (it would swallow a world reference pool, which rolls in a group of its own), except Bruegal's group 1, which
# holds only the three stock items.
LIVE_GROUPS = {
    1696: {0, 1, 2, 3}, 1720: {0, 1, 5}, 1663: {0, 1, 2}, 1666: {0, 1, 2, 3, 4}, 1717: {0, 1}, 1716: {0, 1},
}
# The bosses' companions and the trash: stock loot, no declaration may name their lootids.
COMPANIONS = {1715: "Defias Insurgent", 1711: "Defias Convict"}
TRASH_LOOTIDS = {1706, 1707, 1708, 1711, 1715}
# The live rows that stay: the heads and the hand (100%, quest required), the Red Wool Bandana, the cloth.
KEPT_ROWS = {3630, 3628, 3640, 2926, 2909, 2592, 2589, 4306}
KAM_STICK = 2280


def _declarations() -> tuple[dict, list[L.LootDecl]]:
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine = [e["_decl"] for e in merged["loot_declarations"]
                if Path(registry.declared_in(e) or "").name == "stormwind_stockade_loot.py"]
    finally:
        registry.stop_provenance()
    return merged, mine


def _boss_keys(boss: str) -> set[str]:
    return {key for key, (owner, _stock, _stats) in gear.LIST.items() if owner == boss}


class LootDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"].startswith("stockade_")}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls if d.listing and not d.removal and d.chance is None}
        cls.group_removals = {(d.lootid, d.group): d for d in cls.decls if d.removal}
        cls.row_removals = {(d.lootid, d.group): d for d in cls.decls if d.row_removal}
        cls.chances = [d for d in cls.decls if d.chance is not None]
        cls.pool_removals = [d for d in cls.decls if d.pool_removal]
        cls.copies = [d for d in cls.decls if d.copy_only]

    # --- the lists -------------------------------------------------------------------------------------------------

    def test_each_boss_list_is_the_approved_one_at_both_difficulties(self):
        for boss, (normal, heroic, group) in LOOTIDS.items():
            keys = _boss_keys(boss)
            for lootid, tier in ((normal, "normal"), (heroic, "heroic")):
                with self.subTest(boss=boss, lootid=lootid):
                    decl = self.lists[(lootid, group)]
                    self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode),
                                     (tier, 1, None, L.LOOT_MODE_DEFAULT))
                    self.assertEqual(set(decl.items), keys)
                    self.assertEqual(len(decl.items), len(keys))
                    self.assertTrue(keys <= set(self.items))

    def test_list_sizes_are_the_docs_boss_list_rows(self):
        sizes = {boss: len(self.lists[(normal, group)].items) for boss, (normal, _h, group) in LOOTIDS.items()}
        self.assertEqual(sizes, SIZES)
        self.assertEqual(sum(sizes.values()), 34)
        for boss, size in sizes.items():
            self.assertEqual(gear.BOSS_COUNT[boss], size, boss)

    def test_a_list_never_takes_a_live_group_that_holds_a_world_reference_pool(self):
        # Targorr's group 1 holds 24059 / 24106 / 24722, Dextren's and Kam's 24059 / 24722, Hamhock's and Bazil's
        # their stock lists: a declared group would drop them ("a generic pool rolls in a group of its own").
        for boss, (normal, _heroic, group) in LOOTIDS.items():
            if boss == BRUEGAL:
                self.assertEqual(group, 1)  # exactly his three stock items, replaced in place
                continue
            with self.subTest(boss=boss):
                self.assertNotIn(group, LIVE_GROUPS[normal])
                self.assertEqual(group, max(LIVE_GROUPS[normal]) + 1, "the first free group above the live ones")

    def test_the_two_difficulties_use_the_same_group(self):
        for boss, (normal, heroic, group) in LOOTIDS.items():
            self.assertIn((normal, group), self.lists, boss)
            self.assertIn((heroic, group), self.lists, boss)

    def test_stock_items_keep_their_stock_entries_as_the_normal_tier(self):
        bases = {decl.base for decl in self.items.values() if decl.base}
        self.assertEqual(bases, gear.STOCK_ENTRIES)
        for boss, (normal, _heroic, group) in LOOTIDS.items():
            on_list = {self.items[k].base for k in self.lists[(normal, group)].items if self.items[k].base}
            self.assertEqual(on_list, {s for _k, (b, s, _st) in gear.LIST.items() if b == boss and s is not None},
                             boss)

    def test_bruegals_three_are_one_guaranteed_drop_at_equal_thirds(self):
        # the stock group 1 (60 / 20 / 20, 100% so one drops) becomes an equal-chance list (handoff 7 #31 A)
        for lootid in LOOTIDS[BRUEGAL][:2]:
            decl = self.lists[(lootid, 1)]
            self.assertEqual(len(decl.items), 3)
            self.assertEqual(decl.picks, 1)
        self.assertEqual({self.items[k].base for k in self.lists[(1720, 1)].items}, {3228, 2941, 2942})

    # --- the stock row the gear stage replaces and the rows that stay ----------------------------------------------

    def test_kams_stock_row_is_cut_from_his_group_one_and_nothing_else_is(self):
        self.assertEqual(sorted(self.row_removals), [(1666, 1)])
        decl = self.row_removals[(1666, 1)]
        self.assertEqual((decl.rows, decl.ref_rows), ((KAM_STICK,), ()))
        self.assertTrue(decl.why)
        # the stick is on his list at the Normal tier, so the cut row is not a loss
        self.assertEqual(self.items["stockade_kams_walking_stick"].base, KAM_STICK)
        self.assertIn("stockade_kams_walking_stick", self.lists[(1666, 5)].items)
        self.assertFalse(self.group_removals)
        self.assertFalse(self.pool_removals)
        self.assertFalse(self.copies)
        self.assertFalse(self.chances)

    def test_no_declaration_names_a_quest_row_cloth_a_companion_or_a_trash_lootid(self):
        for decl in self.decls:
            self.assertNotIn(decl.lootid, TRASH_LOOTIDS, decl.where)
            self.assertFalse(set(decl.rows) & KEPT_ROWS, decl.where)
            self.assertFalse(set(decl.replaces_items) & KEPT_ROWS, decl.where)
            self.assertEqual(decl.replaces_items, (), decl.where)
            self.assertEqual(decl.replaces_references, (), decl.where)  # every world reference pool stays
        self.assertFalse(set(COMPANIONS) & {d.lootid for d in self.decls})

    def test_only_the_six_bosses_normal_and_heroic_lootids_are_declared(self):
        lootids = {lootid for (lootid, _group) in self.lists}
        want = {x for normal, heroic, _g in LOOTIDS.values() for x in (normal, heroic)}
        self.assertEqual(lootids, want)

    # --- the hard mode list ----------------------------------------------------------------------------------------

    def test_the_hard_mode_list_is_group_three_of_bazils_heroic_lootid_at_loot_mode_2(self):
        decl = self.lists[(BAZIL_HEROIC, HARD_MODE_GROUP)]
        self.assertEqual((decl.loot_mode, decl.tier, decl.picks, set(decl.items), decl.hard_mode_only),
                         (L.LOOT_MODE_HARD_MODE_1, "heroic_hm", 1, HARD_MODE, False))
        self.assertEqual(len(decl.items), 3)
        names = sorted(self.items[k].name for k in HARD_MODE)
        self.assertEqual(names, ["Blade Left in the Dark", "Riot Leader's Whistle", "Stockade Guard's Lantern"])
        # his heroic list stays: a lit kill adds one of the three on top of it
        self.assertIn((BAZIL_HEROIC, LOOTIDS[BAZIL][2]), self.lists)
        self.assertNotEqual(HARD_MODE_GROUP, LOOTIDS[BAZIL][2])
        self.assertNotIn(HARD_MODE_GROUP, LIVE_GROUPS[1716])
        # the normal lootid gets none (heroic only: the Test is offered on heroic)
        self.assertNotIn((LOOTIDS[BAZIL][0], HARD_MODE_GROUP), self.lists)

    def test_the_hard_mode_list_is_on_the_unit_that_dies_last(self):
        # Bazil Thredd (1716) is the unit that dies last in Storm the Room (Marzon escapes at his death)
        self.assertEqual(LOOTIDS[BAZIL][0], 1716)
        self.assertEqual({d.lootid for d in self.lists.values() if d.loot_mode & L.LOOT_MODE_HARD_MODE_1},
                         {BAZIL_HEROIC})

    def test_only_that_one_group_rolls_at_loot_mode_2(self):
        modes = sorted(k for k, d in self.lists.items() if d.loot_mode & L.LOOT_MODE_HARD_MODE_1)
        self.assertEqual(modes, [(BAZIL_HEROIC, HARD_MODE_GROUP)])
        for decl in self.lists.values():
            if decl.loot_mode != L.LOOT_MODE_HARD_MODE_1:
                self.assertEqual(decl.loot_mode, L.LOOT_MODE_DEFAULT, decl.where)

    def test_the_hard_mode_items_are_on_the_hard_mode_ladder(self):
        for key in HARD_MODE:
            self.assertEqual(self.items[key].ladder.name, "vanilla_hard_mode", key)

    def test_the_hard_mode_loot_bit_is_the_one_the_instance_sets(self):
        self.assertEqual(L.LOOT_MODE_HARD_MODE_1, 2)
        kit = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Kit" / "DungeonKit.cpp"
        if kit.is_file():
            self.assertIn("AddLootMode(LOOT_MODE_HARD_MODE_1)", kit.read_text(encoding="utf-8"))

    # --- groups and counts -----------------------------------------------------------------------------------------

    def test_no_flex_groups_no_tokens_no_picks_and_no_reference_pool(self):
        # no kill drops two list items (the lit hard mode kill adds one in a group of its own), so the
        # loot_reference block 1700960-1700999 is unused here
        self.assertTrue(all(d.picks == 1 and d.reference is None for d in self.decls if d.listing))
        self.assertFalse([d for d in self.decls if d.loot_mode & 0x8])
        self.assertEqual({group for _lootid, group in self.lists}, {1, 2, 3, 4, 5})
        for decl in self.decls:
            for key in decl.items:
                self.assertIn(key, self.items, "a set_token() key or a missing item()")

    def test_declaration_counts(self):
        # 6 bosses x 2 lootids (the lists) + the hard mode group; Kam's one row cut
        self.assertEqual(len(self.lists), 6 * 2 + 1)
        self.assertEqual(len(self.row_removals), 1)
        self.assertEqual(len(self.decls), 13 + 1)

    # --- one item, one row -----------------------------------------------------------------------------------------

    def test_no_chest_lists_an_item_twice(self):
        # creature_loot_template, gameobject_loot_template, item_loot_template and reference_loot_template are keyed
        # (Entry, Item[, Reference, GroupId]): a duplicate item in one table fails db-import partway (BRD LESSONS
        # section 5; the Stockade has no chest of its own, the stock chests share loot 4074 and are not touched). The
        # declarations: no lootid lists an item twice in its groups (the boss lists, the hard mode group included).
        by_lootid: dict[int, list] = {}
        for (lootid, _group), decl in self.lists.items():
            by_lootid.setdefault(lootid, []).extend(decl.items)
        for lootid, keys in by_lootid.items():
            with self.subTest(lootid=lootid):
                self.assertEqual(len(keys), len(set(keys)), keys)
                bases = [self.items[k].base for k in keys if self.items[k].base]
                self.assertEqual(len(bases), len(set(bases)), bases)
        # every pending Stockade rev, hand SQL and generated alike (a glob cannot see the generated rev_<digits>.sql
        # of the write run, which `generate.py --check` covers)
        row = re.compile(r"\(\s*(\d+)\s*,\s*(\d+)\s*,")
        for path in sorted(PENDING.glob("*stockade*.sql")):
            text = path.read_text(encoding="utf-8")
            for table in ("gameobject_loot_template", "item_loot_template", "reference_loot_template"):
                seen: set[tuple[str, str]] = set()
                for statement in re.findall(rf"INSERT INTO `{table}`[^;]*;", text, re.S):
                    values = statement.split("VALUES", 1)[-1]
                    for entry, item in row.findall(values):
                        self.assertNotIn((entry, item), seen, f"{path.name}: {table} ({entry}, {item}) twice")
                        seen.add((entry, item))

    def test_no_item_drops_from_two_places(self):
        seen: dict[str, str] = {}
        for boss, (normal, _h, group) in LOOTIDS.items():
            for key in self.lists[(normal, group)].items:
                self.assertNotIn(key, seen, f"{key} on {boss} and {seen.get(key)}")
                seen[key] = boss
        self.assertFalse(set(seen) & HARD_MODE)

    def test_every_gear_stage_item_is_dropped_by_someone(self):
        listed = set().union(*(self.lists[(n, g)].items for _b, (n, _h, g) in LOOTIDS.items()))
        self.assertEqual(len(listed), 34)
        self.assertEqual(listed | HARD_MODE, set(self.items),
                         "a stockade_ item() that no boss drops, or a list key without an item()")

    # --- the items the lists name ----------------------------------------------------------------------------------

    def test_list_items_are_on_the_dungeon_ladder_and_every_declared_tier_exists(self):
        for decl in self.decls:
            if not decl.listing or decl.removal or decl.chance is not None or decl.row_removal:
                continue
            for key in decl.items:
                ladder = self.items[key].ladder
                self.assertIsNotNone(ladder.tier(decl.tier), (key, decl.tier))
                if decl.tier in ("normal", "heroic"):
                    self.assertEqual(ladder.name, "vanilla_dungeon", key)


class HeroicLootidTest(unittest.TestCase):
    """The heroic bodies' own lootids: the dungeon file's `_boss(...)` overrides, the lock's predictions, the flag."""

    @classmethod
    def setUpClass(cls):
        cls.text = DUNGEON.read_text(encoding="utf-8")
        found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", cls.text, re.M | re.S)
        cls.heroic_id = ast.literal_eval(found[1].replace("\n", " ")) if found else {}

    def test_the_dungeon_file_flag_is_on(self):
        self.assertRegex(self.text, r"(?m)^_HEROIC_BOSS_OWN_LOOT\s*=\s*True\s*$")

    def test_every_bosss_heroic_lootid_is_its_own_predicted_heroic_entry(self):
        for boss, (normal, heroic, _group) in LOOTIDS.items():
            self.assertEqual(self.heroic_id.get(normal), heroic, boss)

    def test_the_dungeon_file_gives_the_six_bosses_their_own_lootid(self):
        found = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*\(([\d, ]+)\)\s*$", self.text, re.M)
        self.assertIsNotNone(found, "_HEROIC_LOOTID")
        self.assertEqual({int(x) for x in found[1].split(",") if x.strip()}, {n for n, _h, _g in LOOTIDS.values()})

    def test_the_companions_and_the_trash_keep_the_normal_entrys_loot(self):
        found = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*\(([\d, ]+)\)\s*$", self.text, re.M)
        own = {int(x) for x in found[1].split(",") if x.strip()}
        self.assertFalse(own & TRASH_LOOTIDS)

    def test_every_heroic_boss_with_its_own_lootid_is_declared(self):
        # lib/loot_tables.py `_check_creatures`: a heroic boss on its own lootid with no declaration drops nothing
        _, mine = _declarations()
        declared = {d.lootid for d in mine}
        for _normal, heroic, _group in LOOTIDS.values():
            self.assertIn(heroic, declared, heroic)

    def test_the_predicted_heroic_lootids_still_hold(self):
        """The heroic lootids are PREDICTIONS (source/world/dungeons/stormwind_stockade.py `_HEROIC_ID`, BOSS_LISTS in
        source/items/stormwind_stockade_loot.py, LOOTIDS above): the first write run mints the heroic entries in
        normal-entry order from 310640 (test_stormwind_stockade_heroic.py recomputes the table). If another branch
        appended lines to source/world/heroic_ids.lock first, the mint shifts and every heroic lootid points at
        another creature's heroic entry: this test fails loudly BEFORE the write run."""
        lock = parse_lock(LOCK_PATH.read_text(encoding="utf-8"))
        fix = ("The heroic lootids are hard-coded predictions and the mint has shifted. Fix: take the real heroic "
               "entry of each unit from source/world/heroic_ids.lock and update ALL THREE places: `_HEROIC_ID` in "
               "source/world/dungeons/stormwind_stockade.py, BOSS_LISTS (and BAZIL_HEROIC) in "
               "source/items/stormwind_stockade_loot.py and LOOTIDS in this test.")
        pairs = {n: h for n, h, _g in LOOTIDS.values()}
        ours = {normal: lock.pairs[normal] for normal in pairs if normal in lock.pairs}
        if ours:  # after the write run: the lock is the truth
            for normal, heroic in pairs.items():
                if normal in ours:
                    self.assertEqual(ours[normal], heroic, f"creature {normal}: lock says {ours[normal]}. {fix}")
        else:  # before it: nothing of ours is in the lock and the first mint is 310640
            taken = sorted(h for h in lock.pairs.values() if h >= 310640)
            self.assertEqual(taken, [], f"the lock already holds ids from 310640 ({taken[:3]}...) but none of the "
                                        f"Stockade creatures. {fix}")

    def test_the_loot_file_matches_this_tests_lootids(self):
        _, mine = _declarations()
        declared = {(d.lootid, d.group) for d in mine if d.listing and not d.removal and d.chance is None}
        want = {(n, g) for n, _h, g in LOOTIDS.values()} | {(h, g) for _n, h, g in LOOTIDS.values()}
        self.assertEqual(declared - {(BAZIL_HEROIC, HARD_MODE_GROUP)}, want)


class FormatTest(unittest.TestCase):
    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in (LOOT_FILE, Path(__file__)):
            text = path.read_text(encoding="utf-8")
            for number, line in enumerate(text.split("\n"), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number}")
            self.assertTrue(text.endswith("\n"))
            self.assertNotIn(chr(0x2014), text, "no em dashes")


if __name__ == "__main__":
    unittest.main()
