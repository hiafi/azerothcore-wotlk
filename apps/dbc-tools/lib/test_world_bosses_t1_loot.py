"""
T1 world bosses build, WP L: the declarations in source/items/world_bosses_t1_loot.py (item keys from
world_bosses_t1.py, the gear stage).

Azuregos (6109) and Lord Kazzak (12397): each boss's approved list is a `reference_loot_template` pool the boss code
reads (the kit's `AddDistinctLoot(me, listRef, count)`, one SELECT per kill), linked from the boss's lootid by one row
at a LootMode bit no world boss sets, so the boot logs no "isn't referenced" error and the engine never rolls the list.
The stock epic rows, the generic pools and Kazzak's generic world references are cut, every other row stays. The rows
themselves (and their rules and rendering) are test_loot_tables.py's; the real plan (the live stock rows, the tiers)
is `generate.py --check`'s.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_world_bosses_t1_loot.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib import test_world_bosses_t1_items as gear  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

LOOT_FILE = TOOL_ROOT / "source" / "items" / "world_bosses_t1_loot.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
WORLD_BOSSES = MDB / "WorldBosses"
KIT_LOOT = MDB / "Kit" / "DungeonKitLoot.cpp"

AZUREGOS, KAZZAK = gear.AZUREGOS, gear.KAZZAK
LOOTIDS = {AZUREGOS: 6109, KAZZAK: 12397}
REFS = {AZUREGOS: 1700900, KAZZAK: 1700901}
LINK_GROUP = 2
NEVER_SET = 0x8000

# Live rows (SELECT 2026-12-02) that stay: no declaration may name them.
KEPT_ROWS = {
    17010,  # Fiery Core (both bosses)
    18704,  # Mature Blue Dragon Sinew (Azuregos, 60%)
    18665,  # The Eye of Shadow (Kazzak, 40.96%; not one of the 22 items, not a quest item)
    12662,  # Demonic Rune
    14256,  # Felcloth
    17962, 17963, 17964, 17965, 17969,  # Kazzak's five Sacks of Gems
}
KEPT_REFERENCES = {
    34010,  # Azuregos's two Sacks of Gems
    1701001,  # the Molten recipe roll (both bosses)
}
STOCK_POOLS = (34002, 34003, 34004)  # Azuregos's blue, green and epic rolls
KAZZAK_EPICS = {17111, 17112, 17113, 18204, 18543, 18544, 18546, 19133, 19134, 19135}
KAZZAK_GENERIC = {24016, 24017, 24018, 24019, 24020, 24026, 24028, 24029, 24030, 24032, 24034, 24040, 24042, 24053}
# Every LootMode bit another system sets: the kit's hard mode (2) and flex (4, 8), other lists (16), the Zul'Farrak
# quest drop (32).
USED_BITS = {1, 2, 4, 8, 16, 32}


def _declarations() -> tuple[dict, list[L.LootDecl], list[L.LootDecl]]:
    """(the merged registry, this file's declarations, every other source/items file's loot declarations)."""
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine = [e["_decl"] for e in merged["loot_declarations"]
                if Path(registry.declared_in(e) or "").name == "world_bosses_t1_loot.py"]
        others = [e["_decl"] for e in merged["loot_declarations"]
                  if Path(registry.declared_in(e) or "").name != "world_bosses_t1_loot.py"]
    finally:
        registry.stop_provenance()
    return merged, mine, others


def _boss_keys(boss: str) -> set[str]:
    return {key for key, (owner, _stock, _stats) in gear.LIST.items() if owner == boss}


class ListTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls, cls.others = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"].startswith("wbt1_")}
        cls.lists = {d.lootid: d for d in cls.decls if d.listing and not d.removal and d.chance is None}
        cls.group_removals = [d for d in cls.decls if d.removal]
        cls.row_removals = [d for d in cls.decls if d.row_removal]
        cls.pool_removals = [d for d in cls.decls if d.pool_removal]

    def test_each_boss_list_is_the_approved_one_as_a_pool_at_the_normal_tier(self):
        for boss, lootid in LOOTIDS.items():
            with self.subTest(boss=boss):
                decl = self.lists[lootid]
                keys = _boss_keys(boss)
                self.assertEqual(set(decl.items), keys)
                self.assertEqual(len(decl.items), len(keys))
                self.assertEqual(len(decl.items), gear.BOSS_COUNT[boss])
                self.assertEqual((decl.tier, decl.reference, decl.group), ("normal", REFS[boss], LINK_GROUP))

    def test_list_sizes_are_the_docs_ten_and_twelve(self):
        self.assertEqual({b: len(self.lists[l].items) for b, l in LOOTIDS.items()}, {AZUREGOS: 10, KAZZAK: 12})
        # 40 players ask for 8 distinct items (floor(40 / 5)); both pools hold at least that many
        for boss, lootid in LOOTIDS.items():
            self.assertGreaterEqual(len(self.lists[lootid].items), 40 // 5, boss)

    def test_every_gear_stage_item_is_on_exactly_one_list(self):
        listed = [key for lootid in LOOTIDS.values() for key in self.lists[lootid].items]
        self.assertEqual(len(listed), 22)
        self.assertEqual(len(set(listed)), 22)
        self.assertEqual(set(listed), set(gear.LIST))
        self.assertEqual(set(listed), set(self.items), "a wbt1_ item() no list drops, or a list key without an item()")

    def test_only_the_two_pool_links_exist_and_nothing_rolls(self):
        self.assertEqual(sorted(d.lootid for d in self.decls if d.listing and not d.removal),
                         sorted(LOOTIDS.values()))
        for decl in self.lists.values():
            self.assertEqual((decl.picks, decl.loot_mode, decl.hard_mode_only), (2, NEVER_SET, True), decl.where)

    # --- the link's loot mode bit ----------------------------------------------------------------------------------

    def test_the_link_bit_is_one_no_world_boss_or_other_system_sets(self):
        self.assertEqual(NEVER_SET & L.LOOT_MODE_DEFAULT, 0)
        self.assertFalse(NEVER_SET & sum(USED_BITS))
        self.assertEqual(bin(NEVER_SET).count("1"), 1)
        self.assertLessEqual(NEVER_SET, 0xFFFF)  # LootMode is a smallint unsigned
        for path in sorted(WORLD_BOSSES.glob("*")):
            if path.suffix in (".cpp", ".h"):
                text = path.read_text(encoding="utf-8")
                self.assertNotRegex(text, r"\b(Add|Set)LootMode\b", path.name)  # the world bosses run mode 1

    def test_the_rows_the_kit_reads_do_not_depend_on_the_bit(self):
        if KIT_LOOT.is_file():
            text = KIT_LOOT.read_text(encoding="utf-8")
            self.assertIn("reference_loot_template", text)
            query = re.search(r'Query\("(SELECT[^;]*?)",', text, re.S)
            self.assertIsNotNone(query)
            sql = re.sub(r'"\s*"', "", query.group(1))
            self.assertRegex(sql, r"FROM reference_loot_template WHERE Entry = \{\} AND Reference = 0")
            self.assertNotIn("LootMode", sql)

    # --- the pool ids ----------------------------------------------------------------------------------------------

    def test_pool_ids_are_in_the_loot_reference_block_and_free(self):
        block = id_blocks.BLOCKS["loot_reference"]
        for boss, ref in REFS.items():
            self.assertTrue(block["start"] <= ref <= block["end"], boss)
        self.assertEqual(len(set(REFS.values())), 2)
        # no other declaration (any source/items file) owns either id
        self.assertTrue(self.others)  # the provenance split found the other files' declarations
        for decl in self.others:
            self.assertNotIn(decl.reference, REFS.values(), decl.where)
        # ... nor any pending hand-written SQL (rev files of other builds); a generate.py write-run rev carries this
        # build's own pools once the write run has run, so it is skipped
        for path in sorted(PENDING.glob("*.sql")):
            text = path.read_text(encoding="utf-8")
            if text.startswith("-- Generated by apps/dbc-tools/generate.py"):
                continue
            if "reference_loot_template" in text and "world_bosses" not in path.name:
                for ref in REFS.values():
                    self.assertNotRegex(text, rf"\(\s*{ref}\s*,", f"{path.name} already uses {ref}")

    def test_the_boss_code_names_the_pool_or_has_not_been_wired_yet(self):
        # WorldBosses/boss_*_rework.cpp `spec.lootListRef`: 0 until the orchestrator applies this WP's shared-file
        # request, then exactly the pool id (a stale or mistyped id would make the kit read an empty pool)
        for boss, name in ((AZUREGOS, "boss_azuregos_rework.cpp"), (KAZZAK, "boss_lord_kazzak_rework.cpp")):
            path = WORLD_BOSSES / name
            if not path.is_file():
                continue
            found = re.findall(r"lootListRef\s*=\s*(\w+)\s*;", path.read_text(encoding="utf-8"))
            self.assertEqual(len(found), 1, name)
            value = found[0]
            self.assertTrue(value == "0" or value == str(REFS[boss]) or re.fullmatch(r"k\w+", value), (name, value))

    # --- what goes -------------------------------------------------------------------------------------------------

    def test_azuregos_loses_his_three_stock_pool_rows_and_the_epic_pool_itself(self):
        removals = {(d.lootid, d.group): d for d in self.row_removals}
        decl = removals[(LOOTIDS[AZUREGOS], 0)]
        self.assertEqual(tuple(sorted(decl.ref_rows)), STOCK_POOLS)
        self.assertEqual(decl.rows, ())
        self.assertEqual([d.reference for d in self.pool_removals], [34004])  # 34002 / 34003 have other users

    def test_kazzak_loses_his_ten_epics_and_the_generic_group(self):
        removals = {(d.lootid, d.group): d for d in self.row_removals}
        decl = removals[(LOOTIDS[KAZZAK], 0)]
        self.assertEqual(set(decl.rows), KAZZAK_EPICS)
        self.assertEqual(len(decl.rows), 10)
        self.assertEqual(decl.ref_rows, ())
        group = self.group_removals
        self.assertEqual([(d.lootid, d.group) for d in group], [(LOOTIDS[KAZZAK], 1)])
        self.assertEqual(set(group[0].replaces_references), KAZZAK_GENERIC)
        self.assertEqual(len(group[0].replaces_references), 14)
        self.assertEqual(group[0].replaces_items, ())

    def test_the_kazzak_epics_are_exactly_the_stock_entries_of_his_list(self):
        stock = {self.items[k].base for k in self.lists[LOOTIDS[KAZZAK]].items if self.items[k].base}
        self.assertEqual(stock, KAZZAK_EPICS)

    def test_the_link_group_does_not_collide_with_a_stock_group(self):
        # live groups: Azuregos 0 only; Kazzak 0 (rows) and 1 (the generic references, removed)
        self.assertNotIn(LINK_GROUP, (0, 1))
        self.assertEqual({d.group for d in self.lists.values()}, {LINK_GROUP})

    def test_one_declaration_per_thing(self):
        self.assertEqual(len(self.decls), 2 + 2 + 1 + 1)  # two links, two row removals, one pool, one group

    # --- what stays ------------------------------------------------------------------------------------------------

    def test_no_declaration_names_a_kept_row(self):
        for decl in self.decls:
            self.assertFalse(set(decl.rows) & KEPT_ROWS, decl.where)
            self.assertFalse(set(decl.replaces_items) & KEPT_ROWS, decl.where)
            self.assertFalse(set(decl.ref_rows) & KEPT_REFERENCES, decl.where)
            self.assertFalse(set(decl.replaces_references) & KEPT_REFERENCES, decl.where)
            if decl.pool_removal:
                self.assertNotIn(decl.reference, KEPT_REFERENCES, decl.where)
        # the shared pools stay: 34002 / 34003 and the 14 generic pools have other users
        removed_pools = {d.reference for d in self.pool_removals}
        self.assertFalse(removed_pools & (KAZZAK_GENERIC | {34002, 34003}))

    def test_the_quest_item_and_the_eye_are_not_list_items(self):
        # The Eye of Shadow 18665 stays on its own 40.96% roll; it is not one of the 22 (gear docstring)
        bases = {decl.base for decl in self.items.values() if decl.base}
        self.assertNotIn(18665, bases)
        self.assertNotIn(18704, bases)

    def test_the_list_items_are_the_gear_stage_items_on_the_normal_tier(self):
        for decl in self.lists.values():
            for key in decl.items:
                ladder = self.items[key].ladder
                self.assertEqual(ladder.name, "world_boss_t1", key)
                self.assertIsNotNone(ladder.tier(decl.tier), key)

    def test_stock_entries_are_the_normal_tier_so_the_pool_holds_the_stock_ids(self):
        bases = {decl.base for decl in self.items.values() if decl.base}
        self.assertEqual(len(bases), 20)
        self.assertEqual(bases, {stock for _k, (_b, stock, _s) in gear.LIST.items() if stock is not None})

    # --- one item, one row -----------------------------------------------------------------------------------------

    def test_no_chest_lists_an_item_twice(self):
        # reference_loot_template (the pools) is keyed (Entry, Item, Reference, GroupId): the same item twice in one
        # pool would be picked twice by a kit that reads rows, and a duplicate key fails db-import partway (BRD
        # LESSONS section 5). No pool lists an item twice, and no item is on both bosses' pools.
        seen: dict[str, int] = {}
        for boss, lootid in LOOTIDS.items():
            keys = list(self.lists[lootid].items)
            self.assertEqual(len(keys), len(set(keys)), boss)
            bases = [self.items[k].base for k in keys if self.items[k].base]
            self.assertEqual(len(bases), len(set(bases)), boss)
            for key in keys:
                self.assertNotIn(key, seen, f"{key} on {boss} and {seen.get(key)}")
                seen[key] = lootid
        # every pending rev of this build, hand SQL and generated alike
        row = re.compile(r"\(\s*(\d+)\s*,\s*(\d+)\s*,")
        for path in sorted(PENDING.glob("*world_bosses*.sql")):
            text = path.read_text(encoding="utf-8")
            for table in ("reference_loot_template", "gameobject_loot_template", "creature_loot_template"):
                found: set[tuple[str, str]] = set()
                for statement in re.findall(rf"INSERT INTO `{table}`[^;]*;", text, re.S):
                    for entry, item in row.findall(statement.split("VALUES", 1)[-1]):
                        self.assertNotIn((entry, item), found, f"{path.name}: {table} ({entry}, {item}) twice")
                        found.add((entry, item))

    def test_no_item_of_the_lists_drops_from_a_second_declaration(self):
        # no other loot declaration of any source/items file lists a world boss item
        keys = set(self.items)
        for decl in self.others:
            self.assertFalse(keys & set(decl.items), decl.where)


class StyleTest(unittest.TestCase):
    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in (LOOT_FILE, Path(__file__)):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
            self.assertTrue(path.read_text(encoding="utf-8").endswith("\n"))

    def test_us_spelling_no_em_dashes_no_tabs(self):
        bad = re.compile(r"\b(gr" + r"e(y|yed)|cance" + r"lled)\b", re.IGNORECASE)
        for path in (LOOT_FILE, Path(__file__)):
            text = path.read_text(encoding="utf-8")
            self.assertIsNone(bad.search(text), path.name)
            self.assertNotIn(chr(0x2014), text, path.name)
            self.assertNotIn("\t", text, path.name)


if __name__ == "__main__":
    unittest.main()
