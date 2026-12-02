"""
Uldaman build, WP L-1: the declarations in source/items/uldaman_loot.py (item keys from uldaman.py and
uldaman_hard_mode.py, the gear stage merged as #165) and the hand rev data/sql/updates/pending_db_world/
rev_loot_uldaman.sql.

Revelosh, the Lost Dwarves (one list, on Baelog), Ironaya, the Obsidian Sentinel, the Ancient Stone Keeper, Galgann
Firehammer, Grimlok and Archaedas: each list at the Normal tier on the normal lootid and the Heroic tier on the heroic
body's own lootid, the stock items kept in place (`item(base=)`), Eric's and Olaf's stock group 1 removed (they keep
only consumables), the quest drops and every other row untouched, and Archaedas's three hard mode items at LootMode 2.
The Stone Keepers' five drop from a chest (gameobject 301400 normal / 301401 heroic, hand SQL) with the BRD
duplicate-item rule (`test_no_chest_lists_an_item_twice`: a loot table that lists an item twice fails db-import). The
rows themselves (and their rules and rendering) are test_loot_tables.py's; the real plan (tiers, the live stock
groups) is `generate.py --check`'s.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_loot.py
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

from lib import test_uldaman_items as gear  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.heroic_templates import LOCK_PATH, parse_lock  # noqa: E402

ULD_DUNGEON = TOOL_ROOT / "source" / "world" / "dungeons" / "uldaman.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "uldaman_loot.py"
ITEM_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
NPCS = TOOL_ROOT / "source" / "npcs" / "uldaman"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
REV = PENDING / "rev_loot_uldaman.sql"
D8_REV = PENDING / "rev_stone_keepers_uldaman.sql"
HEADER = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Uldaman" / "UldamanRework.h"
INSTANCE = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Uldaman" / "instance_uldaman_rework.cpp"

REVELOSH, DWARVES, IRONAYA, SENTINEL, KEEPER, GALGANN, GRIMLOK, KEEPERS, ARCHAEDAS = (
    gear.REVELOSH, gear.DWARVES, gear.IRONAYA, gear.SENTINEL, gear.KEEPER, gear.GALGANN, gear.GRIMLOK, gear.KEEPERS,
    gear.ARCHAEDAS)

LIST_GROUP = 1
HARD_MODE_GROUP = 2

# boss -> (normal lootid, heroic lootid). The Lost Dwarves' list sits on Baelog; the Keepers' on the chest.
LOOTIDS = {
    REVELOSH: (6910, 310603), DWARVES: (6906, 310600), IRONAYA: (7228, 310613), SENTINEL: (7023, 310607),
    KEEPER: (7206, 310611), GALGANN: (7291, 310615), GRIMLOK: (4854, 310594), ARCHAEDAS: (2748, 310585),
}
ARCHAEDAS_HEROIC = LOOTIDS[ARCHAEDAS][1]
SIZES = {REVELOSH: 5, DWARVES: 6, IRONAYA: 5, SENTINEL: 5, KEEPER: 5, GALGANN: 6, GRIMLOK: 6, ARCHAEDAS: 6}
CHESTS = {"normal": 301400, "heroic": 301401}
HARD_MODE = {"uldaman_waking_stone", "uldaman_lightbound_choker", "uldaman_fragment_of_the_disks"}

ERIC, OLAF = 6907, 6908
KEEPERS_BODY = 4857
BASILISK = 301244
# Live rows (SELECT 2026-11-27) that stay: no declaration may name them. Quest drops at 100%, Baelog's arrow, the
# dwarves' consumables and the stone rows.
KEPT_ROWS = {
    7741,  # the Shaft of Tsol (Revelosh, not quest required)
    8053,  # the Obsidian Power Source (the Sentinel, mage quest 1956)
    7670,  # the Shattered Necklace Sapphire (Grimlok)
    7672,  # the Shattered Necklace Power Source (Archaedas)
    9399,  # Baelog's Precision Arrow
    2459, 1177,  # Eric's Swiftness Potion, Olaf's Oil of Olaf
    2304, 2313, 4265, 8173,  # Olaf's armor kits (group 2)
    7912, 4552, 8150, 4554, 4553,  # the stones and chips
    4338, 4306, 4599, 1645, 4601, 1708, 3771,  # cloth and food
    9384, 9393, 9397, 9406, 9420, 9423, 9429, 9430, 9431, 9428, 9396,  # the shared trash rares
}
# The stock bosses' lootids that no declaration may add a list to.
NO_LIST = {ERIC: "Eric", OLAF: "Olaf", KEEPERS_BODY: "the Keepers", BASILISK: "Grimlok's basilisk"}
RETAINED_GROUPS = {6907: {0}, 6908: {0, 2}}  # what Eric and Olaf keep of the normal rows


def _lock_entries() -> dict[tuple[str, str], int]:
    entries = {}
    for line in ITEM_LOCK.read_text(encoding="utf-8").splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[0].isdigit() and "retired" not in parts:
            entries[(parts[1], parts[2])] = int(parts[0])
    return entries


def _declarations() -> tuple[dict, list[L.LootDecl]]:
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine = [e["_decl"] for e in merged["loot_declarations"]
                if Path(registry.declared_in(e) or "").name == "uldaman_loot.py"]
    finally:
        registry.stop_provenance()
    return merged, mine


def _boss_keys(boss: str) -> set[str]:
    return {key for key, (owner, _stock, _stats) in gear.LIST.items() if owner == boss}


def _statements(text: str, table: str) -> list[str]:
    return re.findall(rf"INSERT INTO `{table}`[^;]*;", text, re.S)


_ROW = re.compile(r"^\((\d+), (\d+), (\d+), ([\d.]+), (\d+), (\d+), (\d+), (\d+), (\d+), '(.*)'\)[,;]$", re.M)


def _loot_rows(text: str, table: str) -> dict[int, list[dict]]:
    """The value rows of every `INSERT INTO <loot table>` of the rev, by Entry."""
    rows: dict[int, list[dict]] = {}
    for statement in _statements(text, table):
        for m in _ROW.finditer(statement):
            rows.setdefault(int(m[1]), []).append(dict(
                item=int(m[2]), ref=int(m[3]), chance=float(m[4]), quest=int(m[5]), mode=int(m[6]), group=int(m[7]),
                min=int(m[8]), max=int(m[9]), comment=m[10]))
    return rows


class LootDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"].startswith("uldaman_")}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls if d.listing and not d.removal and d.chance is None}
        cls.group_removals = {(d.lootid, d.group): d for d in cls.decls if d.removal}
        cls.row_removals = [d for d in cls.decls if d.row_removal]
        cls.chances = [d for d in cls.decls if d.chance is not None]
        cls.pool_removals = [d for d in cls.decls if d.pool_removal]
        cls.copies = [d for d in cls.decls if d.copy_only]
        cls.lock = _lock_entries()

    # --- the lists -------------------------------------------------------------------------------------------------

    def test_each_boss_list_is_the_approved_one_at_both_difficulties(self):
        for boss, (normal, heroic) in LOOTIDS.items():
            keys = _boss_keys(boss)
            for lootid, tier in ((normal, "normal"), (heroic, "heroic")):
                with self.subTest(boss=boss, lootid=lootid):
                    decl = self.lists[(lootid, LIST_GROUP)]
                    self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode),
                                     (tier, 1, None, L.LOOT_MODE_DEFAULT))
                    self.assertEqual(set(decl.items), keys)
                    self.assertEqual(len(decl.items), len(keys))
                    self.assertTrue(keys <= set(self.items))

    def test_list_sizes_are_the_docs_boss_list_rows(self):
        sizes = {boss: len(self.lists[(normal, LIST_GROUP)].items) for boss, (normal, _h) in LOOTIDS.items()}
        self.assertEqual(sizes, SIZES)
        self.assertEqual(sum(sizes.values()), 44)  # plus the Keepers' 5 in the chest: the 49 of the doc
        for boss, size in sizes.items():
            self.assertEqual(gear.BOSS_COUNT[boss], size, boss)
        self.assertEqual(gear.BOSS_COUNT[KEEPERS], 5)
        self.assertEqual(sum(gear.BOSS_COUNT.values()), 49)

    def test_only_group_one_and_the_hard_mode_group_are_declared(self):
        self.assertEqual({group for _lootid, group in self.lists}, {LIST_GROUP, HARD_MODE_GROUP})
        for lootid in [x for pair in LOOTIDS.values() for x in pair]:
            self.assertIn((lootid, LIST_GROUP), self.lists)
        self.assertEqual(len(self.lists), 8 * 2 + 1)

    def test_stock_items_keep_their_stock_entries_as_the_normal_tier(self):
        bases = {decl.base for decl in self.items.values() if decl.base}
        self.assertEqual(bases, {stock for _k, (_b, stock, _s) in gear.LIST.items() if stock is not None})
        self.assertEqual(len(bases), 25)
        for boss, (normal, _heroic) in LOOTIDS.items():
            on_list = {self.items[k].base for k in self.lists[(normal, LIST_GROUP)].items if self.items[k].base}
            self.assertEqual(on_list, {s for _k, (b, s, _st) in gear.LIST.items() if b == boss and s is not None},
                             boss)

    def test_no_declaration_names_a_kept_row(self):
        for decl in self.decls:
            self.assertFalse(set(decl.rows) & KEPT_ROWS, decl.where)
            self.assertFalse(set(decl.replaces_items) & KEPT_ROWS, decl.where)

    def test_no_carrier_without_a_list_gets_one(self):
        for decl in self.decls:
            self.assertNotIn(decl.lootid, (KEEPERS_BODY, BASILISK), decl.where)
            if decl.lootid in (ERIC, OLAF):
                self.assertTrue(decl.removal, decl.where)  # the only thing declared on a dwarf is a removal
        for lootid in (ERIC, OLAF):
            self.assertNotIn((lootid, LIST_GROUP), self.lists)

    # --- Eric and Olaf ---------------------------------------------------------------------------------------------

    def test_eric_and_olafs_stock_group_one_is_removed_outright(self):
        self.assertEqual(set(self.group_removals), {(ERIC, LIST_GROUP), (OLAF, LIST_GROUP)})
        for decl in self.group_removals.values():
            self.assertTrue(decl.why, decl.where)
            self.assertEqual((decl.replaces_items, decl.replaces_references), ((), ()))

    def test_their_four_stock_items_are_on_baelogs_list(self):
        baelog = {self.items[k].base for k in self.lists[(LOOTIDS[DWARVES][0], LIST_GROUP)].items}
        self.assertTrue({9394, 9398, 9403, 9404} <= baelog)
        self.assertTrue({9400, 9401} <= baelog)  # Baelog's own two stay as well

    def test_no_cut_row_no_pool_no_copy_no_chance_row(self):
        # the 25 stock items drop from exactly the 25 stock group rows (live SELECT of every loot table 2026-11-27)
        self.assertEqual((self.row_removals, self.pool_removals, self.copies, self.chances), ([], [], [], []))

    # --- the hard mode list ----------------------------------------------------------------------------------------

    def test_the_hard_mode_list_is_group_two_of_archaedass_heroic_lootid_at_loot_mode_2(self):
        decl = self.lists[(ARCHAEDAS_HEROIC, HARD_MODE_GROUP)]
        self.assertEqual((decl.loot_mode, decl.tier, decl.picks, set(decl.items), decl.hard_mode_only),
                         (L.LOOT_MODE_HARD_MODE_1, "heroic_hm", 1, HARD_MODE, False))
        self.assertEqual(len(decl.items), 3)
        names = sorted(self.items[k].name for k in HARD_MODE)
        self.assertEqual(names, ["Fragment of the Disks", "Lightbound Choker", "Waking Stone"])
        # the heroic list stays: a lit kill adds one of the three on top of it
        self.assertIn((ARCHAEDAS_HEROIC, LIST_GROUP), self.lists)
        # the normal lootid gets none (heroic only)
        self.assertNotIn((LOOTIDS[ARCHAEDAS][0], HARD_MODE_GROUP), self.lists)

    def test_only_that_one_group_rolls_at_loot_mode_2(self):
        modes = sorted(k for k, d in self.lists.items() if d.loot_mode & L.LOOT_MODE_HARD_MODE_1)
        self.assertEqual(modes, [(ARCHAEDAS_HEROIC, HARD_MODE_GROUP)])

    def test_the_hard_mode_group_does_not_collide_with_a_stock_group_of_archaedas(self):
        # live groups of 2748: 0 (the quest row, stones, cloth, food) and 1 (the list); the copy takes 0
        self.assertNotIn(HARD_MODE_GROUP, (0, 1))

    def test_the_hard_mode_items_are_on_the_hard_mode_ladder(self):
        for key in HARD_MODE:
            self.assertEqual(self.items[key].ladder.name, "vanilla_hard_mode", key)
            self.assertIn((key, "heroic_hm"), self.lock)

    def test_the_hard_mode_loot_bit_is_the_one_the_instance_sets(self):
        self.assertEqual(L.LOOT_MODE_HARD_MODE_1, 2)
        if INSTANCE.is_file():
            text = INSTANCE.read_text(encoding="utf-8")
            self.assertIn("DungeonKit::SetHardModeLoot(archaedas, HardModeLootLit(", text)
        kit = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Kit" / "DungeonKit.cpp"
        if kit.is_file():
            self.assertIn("AddLootMode(LOOT_MODE_HARD_MODE_1)", kit.read_text(encoding="utf-8"))

    # --- groups and counts -----------------------------------------------------------------------------------------

    def test_no_flex_groups_no_tokens_no_picks(self):
        self.assertTrue(all(d.picks == 1 and d.reference is None for d in self.decls if d.listing))
        self.assertFalse([d for d in self.decls if d.loot_mode & 0x8])

    def test_declaration_counts(self):
        # 8 bosses x 2 lootids + the hard mode group + the two dwarf removals
        self.assertEqual(len(self.decls), 8 * 2 + 1 + 2)

    # --- one item, one row -----------------------------------------------------------------------------------------

    def test_no_loot_table_lists_an_item_twice(self):
        # creature_loot_template is keyed (Entry, Item, Reference, GroupId) and the engine's group roll skips an
        # equippable the loot already holds: a duplicate item in one lootid fails db-import partway (BRD LESSONS)
        by_lootid: dict[int, list] = {}
        for (lootid, _group), decl in self.lists.items():
            by_lootid.setdefault(lootid, []).extend(decl.items)
        for lootid, keys in by_lootid.items():
            with self.subTest(lootid=lootid):
                self.assertEqual(len(keys), len(set(keys)), keys)
                bases = [self.items[k].base for k in keys if k in self.items and self.items[k].base]
                self.assertEqual(len(bases), len(set(bases)), bases)

    def test_no_item_drops_from_two_places(self):
        seen: dict[str, str] = {}
        for boss, (normal, _h) in LOOTIDS.items():
            for key in self.lists[(normal, LIST_GROUP)].items:
                self.assertNotIn(key, seen, f"{key} on {boss} and {seen.get(key)}")
                seen[key] = boss
        for key in _boss_keys(KEEPERS):  # the chest
            self.assertNotIn(key, seen, key)
            seen[key] = KEEPERS
        self.assertFalse(set(seen) & HARD_MODE)

    def test_every_gear_stage_item_is_dropped_by_someone(self):
        listed = set().union(*(self.lists[(n, LIST_GROUP)].items for n, _h in LOOTIDS.values()))
        listed |= _boss_keys(KEEPERS)
        self.assertEqual(len(listed), 49)
        self.assertEqual(listed | HARD_MODE, set(self.items),
                         "an uldaman_ item() that no boss drops, or a list key without an item()")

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


class RevTest(unittest.TestCase):
    """rev_loot_uldaman.sql: the Keepers' chest."""

    @classmethod
    def setUpClass(cls):
        cls.text = REV.read_text(encoding="utf-8")
        cls.lock = _lock_entries()
        cls.chest = _loot_rows(cls.text, "gameobject_loot_template")

    def test_the_two_chests_are_the_headers_ids_and_d8s_templates(self):
        self.assertEqual(sorted(self.chest), sorted(CHESTS.values()))
        if HEADER.is_file():
            header = HEADER.read_text(encoding="utf-8")
            self.assertRegex(header, r"GO_KEEPERS_CHEST\s*=\s*301400")
            self.assertRegex(header, r"GO_KEEPERS_CHEST_HEROIC\s*=\s*301401")
        d8 = D8_REV.read_text(encoding="utf-8")
        # type 3 (CHEST), Data1 (the loot entry) is the GO's own id
        self.assertRegex(d8, r"\(301400, 3, \d+, '[^']+', '', '', '', [\d.]+, \d+, 301400,")
        self.assertRegex(d8, r"\(301401, 3, \d+, '[^']+', '', '', '', [\d.]+, \d+, 301401,")

    def test_each_chest_list_is_the_keepers_list_at_its_tier(self):
        keys = _boss_keys(KEEPERS)
        self.assertEqual(len(keys), 5)
        for tier, chest in CHESTS.items():
            with self.subTest(chest=chest):
                listed = [r["item"] for r in self.chest[chest]]
                self.assertEqual(sorted(listed), sorted(self.lock[(key, tier)] for key in keys))
                self.assertEqual(len(listed), 5)

    def test_the_list_is_one_equal_chance_group_and_no_stock_row_rides_along(self):
        for chest, rows in self.chest.items():
            self.assertEqual({r["group"] for r in rows}, {LIST_GROUP}, chest)  # the bodies keep the stones
            for r in rows:
                self.assertEqual((r["ref"], r["chance"], r["quest"], r["mode"], r["min"], r["max"]),
                                 (0, 0, 0, 1, 1, 1), (chest, r))

    def test_the_two_chests_share_no_item(self):
        normal = {r["item"] for r in self.chest[CHESTS["normal"]]}
        heroic = {r["item"] for r in self.chest[CHESTS["heroic"]]}
        self.assertFalse(normal & heroic)

    def test_no_chest_lists_an_item_twice(self):
        # gameobject_loot_template is keyed (Entry, Item): a duplicate fails db-import partway (BRD LESSONS section 5).
        # Every pending rev of this dungeon is read, hand SQL and generated alike; no declaration names a reference.
        for entry, rows in self.chest.items():
            items = [row["item"] for row in rows]
            self.assertEqual(len(items), len(set(items)), entry)
        row = re.compile(r"\(\s*(\d+)\s*,\s*(\d+)\s*,")
        for path in sorted(PENDING.glob("*uldaman*.sql")):
            text = path.read_text(encoding="utf-8")
            for table in ("gameobject_loot_template", "item_loot_template", "reference_loot_template"):
                seen: set[tuple[str, str]] = set()
                for statement in re.findall(rf"INSERT INTO `{table}`[^;]*;", text, re.S):
                    values = statement.split("VALUES", 1)[-1]
                    for entry, item in row.findall(values):
                        self.assertNotIn((entry, item), seen, f"{path.name}: {table} ({entry}, {item}) twice")
                        seen.add((entry, item))

    def test_the_chest_holds_no_item_of_a_creature_list(self):
        chest_items = {r["item"] for rows in self.chest.values() for r in rows}
        _, decls = _declarations()
        for decl in decls:
            if decl.listing and not decl.removal and decl.chance is None:
                for key in decl.items:
                    for tier in ("normal", "heroic", "heroic_hm"):
                        if (key, tier) in self.lock:
                            self.assertNotIn(self.lock[(key, tier)], chest_items, key)

    def test_the_chest_rows_are_deleted_first(self):
        self.assertIn("DELETE FROM `gameobject_loot_template` WHERE `Entry` IN (301400, 301401);", self.text)
        self.assertLess(self.text.index("DELETE FROM `gameobject_loot_template`"),
                        self.text.index("INSERT INTO `gameobject_loot_template`"))

    def test_the_rev_touches_nothing_else(self):
        code = re.sub(r"--[^\n]*", "", self.text)
        statements = [s.strip() for s in code.split(";") if s.strip()]
        self.assertEqual(len(statements), 2)  # one DELETE, one INSERT
        for statement in statements:
            self.assertIn("gameobject_loot_template", statement)
        self.assertNotIn("creature_template", code)  # nothing is emptied: every carrier keeps rows (RB-28)

    def test_the_chest_has_no_gold(self):
        d8 = D8_REV.read_text(encoding="utf-8")
        self.assertIn("(301400, 0, 0, 0, 0, 0, 0, 0, 0)", d8)  # gameobject_template_addon: no gold
        self.assertIn("(301401, 0, 0, 0, 0, 0, 0, 0, 0)", d8)


class CarrierTest(unittest.TestCase):
    """RB-28: every creature a list leaves behind still has rows, and the ones with none carry no lootid."""

    def test_the_basilisk_carries_nothing(self):
        text = (NPCS / "grimlok.py").read_text(encoding="utf-8")
        found = re.search(r"'detection_range': 12\.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': STOCK_BASILISK, "
                          r"'mingold': 0,\s*'maxgold': 0", text)
        self.assertIsNotNone(found, "301244's row names lootid 0 and no gold")

    def test_eric_and_olaf_keep_a_consumable_so_they_keep_their_lootid_and_gold(self):
        # normal rows after the removal: Eric 2459 (group 0), Olaf 1177 (group 0) and four armor kits (group 2)
        self.assertEqual(RETAINED_GROUPS, {6907: {0}, 6908: {0, 2}})
        self.assertTrue({2459, 1177, 2304, 2313, 4265, 8173} <= KEPT_ROWS)


class HeroicLootidTest(unittest.TestCase):
    """The heroic bodies' own lootids: the dungeon file's `_boss(...)` overrides, the lock's predictions, the flag."""

    @classmethod
    def setUpClass(cls):
        cls.text = ULD_DUNGEON.read_text(encoding="utf-8")
        found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", cls.text, re.M | re.S)
        cls.heroic_id = ast.literal_eval(found[1].replace("\n", " ")) if found else {}

    def test_the_dungeon_file_flag_is_on(self):
        self.assertRegex(self.text, r"(?m)^_HEROIC_BOSS_OWN_LOOT\s*=\s*True\s*$")

    def test_every_bosss_heroic_lootid_is_its_own_predicted_heroic_entry(self):
        for boss, (normal, heroic) in LOOTIDS.items():
            self.assertEqual(self.heroic_id.get(normal), heroic, boss)

    def test_the_dungeon_file_gives_the_eight_carriers_their_own_lootid(self):
        found = re.search(r"^_HEROIC_LOOTID = \(([\d, ]+)\)", self.text, re.M)
        self.assertIsNotNone(found, "_HEROIC_LOOTID")
        carriers = {int(x) for x in found[1].split(",")}
        self.assertEqual(carriers, {n for n, _h in LOOTIDS.values()})
        self.assertFalse(carriers & set(NO_LIST))  # Eric, Olaf, the Keepers and the basilisk keep the normal lootid

    def test_every_heroic_boss_with_its_own_lootid_is_declared(self):
        # lib/loot_tables.py `_check_creatures`: a heroic boss on its own lootid with no declaration drops nothing
        _, mine = _declarations()
        declared = {d.lootid for d in mine}
        for heroic in [h for _n, h in LOOTIDS.values()]:
            self.assertIn(heroic, declared, heroic)

    def test_the_predicted_heroic_lootids_still_hold(self):
        """The heroic lootids are PREDICTIONS (source/world/dungeons/uldaman.py `_HEROIC_ID`, BOSS_LISTS in
        source/items/uldaman_loot.py, LOOTIDS in this test): the first write run mints the heroic entries in
        normal-entry order from 310585 (test_uldaman_heroic.py recomputes the table). If another branch appended
        lines to source/world/heroic_ids.lock first, the mint shifts and every heroic lootid points at another
        creature's heroic entry: this test fails loudly BEFORE the write run."""
        lock = parse_lock(LOCK_PATH.read_text(encoding="utf-8"))
        fix = ("The heroic lootids are hard-coded predictions and the mint has shifted. Fix: take the real heroic "
               "entry of each unit from source/world/heroic_ids.lock and update ALL THREE places: `_HEROIC_ID` in "
               "source/world/dungeons/uldaman.py, BOSS_LISTS and ARCHAEDAS_HEROIC in "
               "source/items/uldaman_loot.py and LOOTIDS in this test.")
        pairs = {n: h for n, h in LOOTIDS.values()}
        ours = {normal: lock.pairs[normal] for normal in pairs if normal in lock.pairs}
        if ours:  # after the write run: the lock is the truth
            for normal, heroic in pairs.items():
                if normal in ours:
                    self.assertEqual(ours[normal], heroic, f"creature {normal}: lock says {ours[normal]}. {fix}")
        else:  # before it: nothing of ours is in the lock and the first mint is 310585
            taken = sorted(h for h in lock.pairs.values() if h >= 310585)
            self.assertEqual(taken, [], f"the lock already holds ids from 310585 ({taken[:3]}...) but none of the "
                                        f"Uldaman creatures. {fix}")


class StyleTest(unittest.TestCase):
    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in (LOOT_FILE, Path(__file__), REV):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
        text = REV.read_text(encoding="utf-8")
        self.assertTrue(text.endswith("\n"))
        self.assertNotIn("\n\n\n", text)
        self.assertNotIn(";;", text)

    def test_us_spelling(self):
        # gray / canceled, never the UK forms (the pattern is split so this file stays clean).
        bad = re.compile(r"\b(gr" + r"e(y|yed)|cance" + r"lled)\b", re.IGNORECASE)
        for path in (LOOT_FILE, Path(__file__), REV):
            self.assertIsNone(bad.search(path.read_text(encoding="utf-8")), path.name)

    def test_the_docstring_names_the_instance_as_the_one_who_sets_the_hard_mode_loot_bit(self):
        doc = LOOT_FILE.read_text(encoding="utf-8")
        self.assertIn("ApplyHardModeLoot", doc)
        self.assertNotIn("AddLootMode", doc)

    def test_no_em_dashes_and_no_tabs(self):
        for path in (LOOT_FILE, Path(__file__), REV):
            text = path.read_text(encoding="utf-8")
            self.assertNotIn(chr(0x2014), text, path.name)
            self.assertNotIn("\t", text, path.name)


if __name__ == "__main__":
    unittest.main()
