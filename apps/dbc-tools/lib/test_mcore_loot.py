"""
Molten Core build, WP L: the declarations in source/items/mcore_loot.py (item keys from molten_core_list_a.py, _b.py and
_c.py, molten_core_hard_mode.py and molten_core_tokens.py, the gear stage), the hand rev
data/sql/updates/pending_db_world/rev_loot_molten_core.sql and the C++ that reads the lists.

The ten bosses' lists are `reference_loot_template` pools the boss code reads (`AddLoot(BossListRef(slot, Heroic()))`:
`max(1, floor(held / 5))` distinct items at the kill), the boss's T1 token one more equal-chance entry; each pool is
linked from its lootid by one row at a LootMode bit nobody sets so the boot logs no "isn't referenced" error and the
engine never rolls it. Majordomo's two lists are `loot_pool()`s the hand rev links from the Cache of the Firelord.
The stock gear lists, the 72 stock T1 pieces and Ragnaros's old-world rolls are cut; the mats, the recipe rolls, the
quest items and the legendary rolls stay. The rows themselves (and their rules and rendering) are
test_loot_tables.py's; the real plan (the live stock rows, the tiers) is `generate.py --check`'s.

The heroic declarations are behind the dungeon file's `_HEROIC_BOSS_OWN_LOOT` switch (the shared-file request of the L
report): the tests follow the switch, and a synthetic heroic table runs the heroic declarations through
`loot_tables.build` either way.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_loot.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import loot_tables  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib import test_loot_tables as lt  # noqa: E402
from lib import test_molten_core_hard_mode_items as hard_mode  # noqa: E402
from lib import test_molten_core_list_a_items as gear_a  # noqa: E402
from lib import test_molten_core_list_b_items as gear_b  # noqa: E402
from lib import test_molten_core_list_c_items as gear_c  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.dsl import sets as S  # noqa: E402
from source.items import ladders, mcore_loot  # noqa: E402

LOOT_FILE = TOOL_ROOT / "source" / "items" / "mcore_loot.py"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "molten_core.py"
REV_FILE = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_loot_molten_core.sql"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
MC = MDB / "MoltenCore"

LIST_GROUP = 1
HARD_MODE_GROUP = 2
NEVER_SET = 0x8000
# Every LootMode bit another system sets: the kit's hard mode (2), flex (4, 8), other lists (16), the Zul'Farrak quest
# drop (32).
USED_BITS = {1, 2, 4, 8, 16, 32}

LUCIFRON, MAGMADAR, GEHENNAS, GARR, SHAZZRAH = gear_a.LUCIFRON, gear_a.MAGMADAR, gear_a.GEHENNAS, gear_a.GARR, \
    gear_b.SHAZZRAH
GEDDON, SULFURON, GOLEMAGG = gear_b.GEDDON, gear_b.SULFURON, gear_b.GOLEMAGG
MAJORDOMO, RAGNAROS = gear_c.MAJORDOMO, gear_c.RAGNAROS

# boss -> (slot, normal lootid, the stock references cut from it, the T1 token key or None, the boss file)
BOSS = {
    LUCIFRON: (0, 12118, (30357, 30488), None, "boss_lucifron_rework.cpp"),
    MAGMADAR: (1, 11982, (30338, 30339, 30340), None, "boss_magmadar_rework.cpp"),
    GEHENNAS: (2, 12259, (30365, 30366), "mc_token_hands", "boss_gehennas_rework.cpp"),
    GARR: (3, 12057, (30352, 30353, 30354), "mc_token_head", "boss_garr_rework.cpp"),
    SHAZZRAH: (4, 12264, (30367, 30368), "mc_token_feet", "boss_shazzrah_rework.cpp"),
    GEDDON: (5, 12056, (30349, 30350), None, "boss_baron_geddon_rework.cpp"),
    SULFURON: (6, 12098, (30355, 30356), None, "boss_sulfuron_rework.cpp"),
    GOLEMAGG: (7, 11988, (30343, 30344, 30345), "mc_token_chest", "boss_golemagg_rework.cpp"),
    RAGNAROS: (9, 11502, (30171, 30484, 30485, 30547, 30549, 30550), None, "boss_ragnaros_rework.cpp"),
}
KILLABLE = tuple(BOSS)
COUNTS = {LUCIFRON: 8, MAGMADAR: 8, GEHENNAS: 8, GARR: 8, SHAZZRAH: 8, GEDDON: 8, SULFURON: 8, GOLEMAGG: 8,
          RAGNAROS: 12}
MAJORDOMO_SLOT, MAJORDOMO_LISTS = 8, (1702018, 1702028)
HARD_MODE_LIST = 1702030
TRASH_LOOTIDS = (11658, 11659, 11661, 11662, 11665, 11666, 11667, 11668, 11673, 12076, 12100, 12101, 12119)
GUARD_LOOTIDS = (11663, 11664)
BELT_BRACER_POOL = 1409000
OLD_WORLD_POOL = 30171
ALL_REMOVED_POOLS = {ref for row in BOSS.values() for ref in row[2] if ref != OLD_WORLD_POOL} | {BELT_BRACER_POOL}

# Live rows (SELECT 2026-12-23) that stay: no declaration may name them.
KEPT_ITEMS = {
    17010,  # Fiery Core (50%, 1-2)
    7068, 7075, 7076, 7077, 7078, 4787, 8150, 17011,  # the elemental mats, the Lava Core
    20951,  # Narain's Scrying Goggles (quest required, 1%)
    17329, 17330, 17331, 17332,  # the four Hands for Hydraxis (quest required)
    19017,  # Essence of the Firelord (Ragnaros, quest required)
    21110,  # Draconic for Dummies (100%, with a condition)
    17204,  # Eye of Sulfuras (3%)
    17203,  # Sulfuron Ingot (20%, Golemagg)
    18563, 18564,  # Bindings of the Windseeker (3%, Geddon and Garr)
}
KEPT_REFERENCES = {1701001, 30001}  # the Molten recipe roll (20%) and the recipe pool (10%)
T1_BELTS_AND_BRACERS = {
    16799, 16802, 16804, 16806, 16817, 16819, 16825, 16827, 16828, 16830, 16838, 16840, 16850, 16851, 16857, 16858,
    16861, 16864,
}

HEROIC_TABLE = {  # the shape of molten_core.py's `_HEROIC_ID` (the numbers are the synthetic test's own)
    12118: 320001, 11982: 320002, 12259: 320003, 12057: 320004, 12264: 320005, 12056: 320006, 12098: 320007,
    11988: 320008, 11502: 320009,
}


def _read(path: Path) -> str:
    return path.read_text(encoding="utf-8") if path.is_file() else ""


def _statements(path: Path) -> str:
    """The SQL of a file without its `--` comment lines."""
    return "\n".join(line for line in _read(path).splitlines() if not line.lstrip().startswith("--"))


GEAR = {**gear_a.LIST, **gear_b.LIST, **gear_c.LIST}
HEROIC_ID, HEROIC_ON = mcore_loot.HEROIC_ID, mcore_loot.HEROIC_OWN_LOOT


def _boss_keys(boss: str) -> tuple[str, ...]:
    return tuple(key for key, (owner, _stock, _stats) in GEAR.items() if owner == boss and key != "mc_thunderstrike")


def _declarations() -> tuple[dict, list[L.LootDecl], list[L.LootDecl]]:
    """(the merged registry, this file's declarations, every other source/items file's loot declarations)."""
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine, others = [], []
        for entry in merged["loot_declarations"]:
            name = Path(registry.declared_in(entry) or "").name
            (mine if name == "mcore_loot.py" else others).append(entry["_decl"])
    finally:
        registry.stop_provenance()
    return merged, mine, others


class ListTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls, cls.others = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"]}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls if d.listing and not d.removal and d.chance is None}
        cls.row_removals = {d.lootid: d for d in cls.decls if d.row_removal}
        cls.pool_removals = {d.reference: d for d in cls.decls if d.pool_removal}
        cls.pools = {d.reference: d for d in cls.decls if d.pool_decl}

    # --- the normal lists ------------------------------------------------------------------------------------------

    def test_each_normal_list_is_the_gear_stage_list_plus_the_bosss_token(self):
        for boss, (slot, lootid, _refs, token, _cpp) in BOSS.items():
            with self.subTest(boss=boss):
                decl = self.lists[(lootid, LIST_GROUP)]
                keys = _boss_keys(boss)
                self.assertEqual(len(keys), COUNTS[boss])
                self.assertEqual(set(decl.items), set(keys) | ({token} if token else set()))
                self.assertEqual(len(decl.items), len(keys) + (1 if token else 0))
                self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode, decl.hard_mode_only),
                                 ("normal", 2, 1702010 + slot, NEVER_SET, True))
        self.assertEqual(len([k for k, d in self.lists.items() if k[1] == LIST_GROUP and d.tier == "normal"]), 9)

    def test_the_list_sizes_cover_forty_players_eight_distinct_items(self):
        for boss, (_slot, lootid, _r, _t, _c) in BOSS.items():
            # 40 players ask for 8 distinct items (floor(40 / 5)); every list holds at least that many
            self.assertGreaterEqual(len(self.lists[(lootid, LIST_GROUP)].items), 40 // 5, boss)
        self.assertEqual(sum(COUNTS.values()) + 10, 86)  # 8 x 8 + Ragnaros 12 + the Cache's 10

    def test_every_gear_stage_list_item_is_on_exactly_one_list_and_thunderstrike_on_none(self):
        listed = [key for boss in KILLABLE for key in self.lists[(BOSS[boss][1], LIST_GROUP)].items
                  if key.startswith("mc_") and not key.startswith("mc_token_")]
        listed += [key for key in self.pools[MAJORDOMO_LISTS[0]].items if key.startswith("mc_")]
        wanted = {k for k in GEAR if k != "mc_thunderstrike"}
        self.assertEqual(len(wanted), 86)
        self.assertEqual(len(listed), 86)
        self.assertEqual(set(listed), wanted)
        for decl in self.decls:
            self.assertNotIn("mc_thunderstrike", decl.items, decl.where)
        for decl in self.others:
            self.assertNotIn("mc_thunderstrike", decl.items, decl.where)
        self.assertTrue(set(listed) <= set(self.items))

    def test_the_stock_entries_are_the_normal_tier_so_the_lists_hold_the_stock_ids(self):
        bases = {self.items[k].base for decl in (*(self.lists[(BOSS[b][1], LIST_GROUP)] for b in KILLABLE),
                                                 self.pools[MAJORDOMO_LISTS[0]])
                 for k in decl.items if k in self.items and self.items[k].base}
        stock = {s for _k, (b, s, _t) in GEAR.items() if s is not None and _k != "mc_thunderstrike"}
        self.assertEqual(bases, stock)

    def test_the_list_ids_are_inside_the_loot_reference_block_free_and_unique(self):
        block = id_blocks.BLOCKS["loot_reference"]
        ranges = [(block["start"], block["end"]), *((r["start"], r["end"]) for r in block.get("more", ()))]
        refs = [d.reference for d in (*self.lists.values(), *self.pools.values()) if d.reference]
        self.assertEqual(len(refs), len(set(refs)))
        want = {*range(1702010, 1702020), MAJORDOMO_LISTS[1]}
        if HEROIC_ON:
            want |= {*range(1702020, 1702030), HARD_MODE_LIST}
        self.assertEqual(set(refs), want)
        for ref in refs:
            self.assertTrue(any(lo <= ref <= hi for lo, hi in ranges), ref)
        for decl in self.others:
            self.assertNotIn(decl.reference, refs, decl.where)
        for path in sorted(PENDING.glob("*.sql")):
            text = _read(path)
            if path == REV_FILE or text.startswith("-- Generated by apps/dbc-tools/generate.py"):
                continue
            if "reference_loot_template" in text:
                for ref in refs:
                    self.assertNotRegex(text, rf"\(\s*{ref}\s*,", f"{path.name} already uses {ref}")

    def test_the_ids_are_the_cpp_constants(self):
        header = _read(MC / "MoltenCoreRework.h")
        if not header:
            self.skipTest("modules/mod-dungeon-bosses is not in this checkout")
        self.assertEqual(int(re.search(r"kListRefNormalFirst\s*=\s*(\d+)", header)[1]), 1702010)
        self.assertEqual(int(re.search(r"kListRefHeroicFirst\s*=\s*(\d+)", header)[1]), 1702020)
        self.assertEqual(int(re.search(r"kListRefHardMode\s*=\s*(\d+)", header)[1]), HARD_MODE_LIST)
        self.assertEqual(int(re.search(r"kHardModeLootPerK\s*=\s*(\d+)", header)[1]), 10)
        for name, slot in (("LUCIFRON", 0), ("MAGMADAR", 1), ("GEHENNAS", 2), ("GARR", 3), ("SHAZZRAH", 4),
                           ("GEDDON", 5), ("SULFURON", 6), ("GOLEMAGG", 7), ("MAJORDOMO", 8), ("RAGNAROS", 9)):
            self.assertRegex(header, rf"SLOT_{name}\s*=\s*{slot},")
        self.assertRegex(
            header, r"slot < kBossCount \? \(heroic \? kListRefHeroicFirst : kListRefNormalFirst\) \+ slot")
        self.assertEqual(sorted(slot for slot, *_ in BOSS.values()), [0, 1, 2, 3, 4, 5, 6, 7, 9])

    # --- the link bit ----------------------------------------------------------------------------------------------

    def test_the_link_bit_is_one_no_boss_or_other_system_sets(self):
        self.assertEqual(NEVER_SET & L.LOOT_MODE_DEFAULT, 0)
        self.assertFalse(NEVER_SET & sum(USED_BITS))
        self.assertEqual(bin(NEVER_SET).count("1"), 1)
        self.assertLessEqual(NEVER_SET, 0xFFFF)  # LootMode is a smallint unsigned
        for _boss, row in BOSS.items():
            self.assertNotRegex(_read(MC / row[4]), r"\b(Add|Set)LootMode\b", row[4])
        frame = _read(MDB / "Kit" / "DungeonKitRaid.cpp")
        if frame:
            self.assertIn("_spec.hardModeLoot && _hardMode", frame)  # the frame's bit at the pull: 2, never 0x8000
            self.assertNotIn("0x8000", frame)

    def test_the_rows_the_kit_reads_do_not_depend_on_the_bit(self):
        kit = _read(MDB / "Kit" / "DungeonKitLoot.cpp")
        if kit:
            self.assertIn("reference_loot_template", kit)
            query = re.search(r'Query\("(SELECT[^;]*?)",', kit, re.S)
            self.assertIsNotNone(query)
            sql = re.sub(r'"\s*"', "", query.group(1))
            self.assertRegex(sql, r"FROM reference_loot_template WHERE Entry = \{\} AND Reference = 0")
            self.assertNotIn("LootMode", sql)

    # --- tokens ----------------------------------------------------------------------------------------------------

    def test_four_bosses_carry_one_t1_token_each_slot_once_and_never_in_their_own_slot(self):
        tokens = {boss: row[3] for boss, row in BOSS.items() if row[3]}
        self.assertEqual(tokens, {GEHENNAS: "mc_token_hands", GARR: "mc_token_head", SHAZZRAH: "mc_token_feet",
                                  GOLEMAGG: "mc_token_chest"})
        self.assertEqual(len(set(tokens.values())), 4)

    def test_the_token_is_the_tiers_own(self):
        for boss, (_slot, lootid, _refs, token, _cpp) in BOSS.items():
            if token:
                self.assertEqual(self.lists[(lootid, LIST_GROUP)].tier, "normal")
                self.assertIn(token, self.lists[(lootid, LIST_GROUP)].items)

    # --- the Cache's two lists --------------------------------------------------------------------------------------

    def test_majordomos_two_lists_are_the_ten_items_as_loot_pools(self):
        keys = _boss_keys(MAJORDOMO)
        self.assertEqual(len(keys), 10)
        normal, heroic = self.pools[MAJORDOMO_LISTS[0]], self.pools[MAJORDOMO_LISTS[1]]
        self.assertEqual((set(normal.items), normal.tier), (set(keys), "normal"))
        self.assertEqual((set(heroic.items), heroic.tier), (set(keys), "heroic"))
        self.assertEqual(len(normal.items), 10)
        self.assertEqual(sorted(self.pools), list(MAJORDOMO_LISTS))
        for ref in MAJORDOMO_LISTS:
            self.assertEqual(self.pools[ref].reference, ref)
        self.assertEqual(MAJORDOMO_LISTS, (1702010 + MAJORDOMO_SLOT, 1702020 + MAJORDOMO_SLOT))

    def test_the_rev_links_the_cache_to_both_pools_and_cuts_the_stock_reference(self):
        text = _read(REV_FILE)
        self.assertTrue(text, "the hand rev exists")
        self.assertIn("DELETE FROM `gameobject_loot_template` WHERE `Entry` = 16719 AND `Item` IN (12000, 1702018, "
                      "1702028);", text)
        for ref in MAJORDOMO_LISTS:
            self.assertRegex(text, rf"\(16719, {ref}, {ref}, 0, 0, 32768, 2, 1, 1, '")
        self.assertIn("DELETE FROM `reference_loot_template` WHERE `Entry` = 12000;", text)
        # the link bit is the one this file declares, and the rows are in a group the stock Cache leaves free (0, 1)
        self.assertEqual(32768, NEVER_SET)
        for stay in (17010, 20951, 1701001):
            self.assertNotRegex(text, rf"WHERE[^;]*\b{stay}\b")

    def test_the_rev_opens_only_the_three_bundle_rows_the_ruling_names(self):
        text = _statements(REV_FILE)
        found = re.search(r"DELETE FROM `content_gate_bundle_disable`\s*WHERE `bundle` = 'blackwing_lair' AND "
                          r"`sourceType` = 10 AND `entry` IN \(([\d, ]+)\);", text)
        self.assertIsNotNone(found)
        self.assertEqual(sorted(int(x) for x in found[1].split(",")), [18563, 18564, 18646])
        for stay in (18665, 18705, 18987):
            self.assertNotIn(str(stay), text.replace(found[0], ""))

    def test_the_rev_is_not_a_generated_file_and_writes_no_item_id(self):
        text = _statements(REV_FILE)
        self.assertFalse(_read(REV_FILE).startswith("-- Generated by apps/dbc-tools/generate.py"))
        self.assertNotRegex(text, r"\b(7[0-9]{4}|3[0-9]{5})\b")  # no minted item or creature id
        self.assertNotRegex(text, r"(?i)\bUPDATE\b|\bTRUNCATE\b|\bDROP\b")

    # --- what goes --------------------------------------------------------------------------------------------------

    def test_each_boss_loses_its_stock_gear_references_and_nothing_else(self):
        for boss, (_slot, lootid, refs, _token, _cpp) in BOSS.items():
            with self.subTest(boss=boss):
                decl = self.row_removals[lootid]
                self.assertEqual(decl.group, 0)
                self.assertEqual(decl.rows, ())
                self.assertEqual(set(decl.ref_rows), set(refs))
                self.assertEqual(len(decl.ref_rows), len(refs))
                self.assertTrue(decl.why)

    def test_the_stock_pools_are_removed_and_nothing_else_uses_them(self):
        stock = {ref for row in BOSS.values() for ref in row[2]} - {OLD_WORLD_POOL}
        self.assertEqual(len(stock), 24)
        self.assertEqual(set(self.pool_removals), ALL_REMOVED_POOLS)
        for decl in self.pool_removals.values():
            self.assertTrue(decl.why)
        removed_refs = set()
        for lootid, decl in self.row_removals.items():
            removed_refs |= set(decl.ref_rows)
        # every removed pool's users are all cut by a declaration of this file; the old-world pool and 30001 stay
        self.assertEqual(removed_refs - {OLD_WORLD_POOL}, ALL_REMOVED_POOLS)
        for decl in self.others:
            self.assertFalse(ALL_REMOVED_POOLS & {decl.reference, *decl.ref_rows}, decl.where)

    def test_the_old_world_pool_stays_for_nefarian_and_reference_30330(self):
        self.assertNotIn(OLD_WORLD_POOL, self.pool_removals)
        self.assertIn(OLD_WORLD_POOL, self.row_removals[BOSS[RAGNAROS][1]].ref_rows)

    def test_the_trash_roll_and_the_guards_belts_and_bracers_go(self):
        for lootid in TRASH_LOOTIDS:
            decl = self.row_removals[lootid]
            self.assertEqual((decl.group, decl.rows, decl.ref_rows), (0, (), (BELT_BRACER_POOL,)), lootid)
        self.assertEqual(len(TRASH_LOOTIDS), 13)
        for lootid in GUARD_LOOTIDS:
            decl = self.row_removals[lootid]
            self.assertEqual((decl.group, set(decl.rows), decl.ref_rows), (0, T1_BELTS_AND_BRACERS, ()), lootid)
            self.assertEqual(len(decl.rows), 18)
        self.assertEqual(len(self.row_removals), len(KILLABLE) + 13 + 2)
        self.assertFalse(set(TRASH_LOOTIDS) & set(GUARD_LOOTIDS))
        self.assertFalse((set(TRASH_LOOTIDS) | set(GUARD_LOOTIDS)) & {row[1] for row in BOSS.values()})

    def test_no_declaration_names_a_kept_row(self):
        for decl in self.decls:
            self.assertFalse(set(decl.rows) & KEPT_ITEMS, decl.where)
            self.assertFalse(set(decl.replaces_items) & KEPT_ITEMS, decl.where)
            self.assertFalse(set(decl.ref_rows) & KEPT_REFERENCES, decl.where)
            self.assertFalse(set(decl.replaces_references) & KEPT_REFERENCES, decl.where)
            if decl.pool_removal:
                self.assertNotIn(decl.reference, KEPT_REFERENCES, decl.where)
        for lootid, decl in self.row_removals.items():
            self.assertEqual(decl.group, 0, lootid)  # the kept rows are all group 0 of the normal lootid

    def test_the_cut_rows_are_not_the_ones_the_lists_hold(self):
        # the removals name references and the guards' belt rows only; no list item of the gear stage is a row cut
        for decl in self.row_removals.values():
            for item in decl.rows:
                self.assertIn(item, T1_BELTS_AND_BRACERS)

    # --- one item, one row ------------------------------------------------------------------------------------------

    def test_no_list_holds_an_item_twice_and_no_item_is_on_two_lists(self):
        seen: dict[str, str] = {}
        bases: dict[int, str] = {}
        lists = {boss: self.lists[(row[1], LIST_GROUP)] for boss, row in BOSS.items()}
        lists[MAJORDOMO] = self.pools[MAJORDOMO_LISTS[0]]
        for boss, decl in lists.items():
            keys = list(decl.items)
            self.assertEqual(len(keys), len(set(keys)), boss)
            for key in keys:
                self.assertNotIn(key, seen, f"{key}: {seen.get(key)} and {boss}")
                seen[key] = boss
                base = self.items[key].base if key in self.items else None
                if base:
                    self.assertNotIn(base, bases, f"{key} reuses the stock entry of {bases.get(base)}")
                    bases[base] = key

    def test_no_item_of_the_lists_drops_from_a_second_declaration(self):
        listed = {key for decl in (*self.lists.values(), *self.pools.values()) for key in decl.items}
        for decl in self.others:
            self.assertFalse(listed & set(decl.items), decl.where)

    def test_the_declared_groups_are_the_ones_the_stock_lootids_leave_free(self):
        # live groups of every boss lootid: 0 only (the gear is group 0 reference rows, the side rolls group 0)
        normal = {row[1] for row in BOSS.values()}
        self.assertEqual({d.group for d in self.decls if d.listing and not d.removal and d.lootid in normal},
                         {LIST_GROUP})
        self.assertNotIn(LIST_GROUP, (0,))
        self.assertNotIn(HARD_MODE_GROUP, (0, LIST_GROUP))


class HeroicTest(unittest.TestCase):
    """The heroic lists and the hard mode list: behind the dungeon file's `_HEROIC_BOSS_OWN_LOOT` switch."""

    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls, cls.others = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"]}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls if d.listing and not d.removal and d.chance is None}

    def test_the_dungeon_file_predicts_a_heroic_entry_for_each_boss(self):
        if not HEROIC_ID:
            self.skipTest("molten_core.py has no _HEROIC_ID yet")
        for boss, row in BOSS.items():
            self.assertIn(row[1], HEROIC_ID, boss)
        self.assertEqual(len({HEROIC_ID[row[1]] for row in BOSS.values()}), 9)

    def test_the_heroic_declarations_follow_the_switch(self):
        heroic = {HEROIC_ID[row[1]] for row in BOSS.values() if row[1] in HEROIC_ID}
        declared = {d.lootid for d in self.decls if d.lootid in heroic}
        self.assertEqual(declared, heroic if HEROIC_ON else set())
        self.assertEqual(bool(declared), HEROIC_ON)

    def test_the_switch_state_is_consistent_with_the_dungeon_file(self):
        text = _read(DUNGEON_FILE)
        if HEROIC_ON:
            found = re.search(r"^_HEROIC_LOOTID = \(([\d, ]+)\)", text, re.MULTILINE)
            self.assertIsNotNone(found, "_HEROIC_LOOTID")
            carriers = {int(x) for x in found[1].split(",")}
            self.assertTrue({row[1] for row in BOSS.values()} <= carriers)
            self.assertNotIn(12018, carriers)  # Majordomo has lootid 0: his Cache is no creature loot
        else:
            self.assertNotRegex(text, r"(?m)^_HEROIC_BOSS_OWN_LOOT\s*=\s*True")

    @unittest.skipUnless(HEROIC_ON, "the heroic lootids are not wired into the dungeon file yet")
    def test_each_heroic_list_is_the_normal_list_at_the_heroic_tier_with_its_own_reference(self):
        for boss, (slot, lootid, _refs, token, _cpp) in BOSS.items():
            with self.subTest(boss=boss):
                heroic = self.lists[(HEROIC_ID[lootid], LIST_GROUP)]
                normal = self.lists[(lootid, LIST_GROUP)]
                self.assertEqual(set(heroic.items), set(normal.items))
                self.assertEqual((heroic.tier, heroic.picks, heroic.reference, heroic.loot_mode, heroic.hard_mode_only),
                                 ("heroic", 2, 1702020 + slot, NEVER_SET, True))
                self.assertNotEqual(heroic.reference, normal.reference)

    @unittest.skipUnless(HEROIC_ON, "the heroic lootids are not wired into the dungeon file yet")
    def test_ragnaross_hard_mode_list_is_group_two_of_his_heroic_lootid(self):
        decl = self.lists[(HEROIC_ID[11502], HARD_MODE_GROUP)]
        self.assertEqual(set(decl.items), set(hard_mode.RAGNAROS))
        self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode, decl.hard_mode_only),
                         ("heroic_hm", 2, HARD_MODE_LIST, NEVER_SET, True))
        for lootid, group in self.lists:
            if group == HARD_MODE_GROUP:
                self.assertEqual(lootid, HEROIC_ID[11502])

    def test_the_hard_mode_items_are_the_five_trinkets_of_the_hard_mode_ladder(self):
        mod = mcore_loot
        self.assertEqual(mod.RAGNAROS_HARD_MODE, hard_mode.RAGNAROS)
        self.assertEqual(len(mod.RAGNAROS_HARD_MODE), 5)
        for key in mod.RAGNAROS_HARD_MODE:
            self.assertEqual(self.items[key].ladder.name, "raid_t1_hard_mode", key)
            self.assertIsNotNone(self.items[key].ladder.tier("heroic_hm"), key)

    def test_the_other_hard_mode_items_are_the_vendors_not_a_list(self):
        listed = {key for decl in self.decls for key in decl.items}
        for key in hard_mode.LIST if hasattr(hard_mode, "LIST") else ():
            if key not in hard_mode.RAGNAROS:
                self.assertNotIn(key, listed, key)
        for key in ("mchm_mantle_of_the_seven_brands", "mchm_purging_flame_signet", "mchm_tidecarver"):
            self.assertNotIn(key, listed, key)

    def test_a_heroic_table_without_a_boss_is_a_loud_error(self):
        mod = mcore_loot
        reg = registry.Registry()
        registry._active = reg
        try:
            with self.assertRaises(KeyError):
                mod.declare_heroic({12118: 320001})
        finally:
            registry._active = None


class BuildTest(unittest.TestCase):
    """The declarations through `loot_tables.build` with synthetic items on the real raid ladders: the tier rules, the
    reference rows and the lint hold for the normal and the heroic lists."""

    @classmethod
    def setUpClass(cls):
        mod = mcore_loot
        cls.mod = mod
        cls.items = []
        for boss, row in BOSS.items():
            for key in _boss_keys(boss):
                cls.items.append(lt._item(key, ladder=ladders.RAID_T1, inventory_type=13))
        for key in _boss_keys(MAJORDOMO):
            cls.items.append(lt._item(key, ladder=ladders.RAID_T1, inventory_type=13))
        for key in mod.RAGNAROS_HARD_MODE:
            cls.items.append(lt._item(key, ladder=ladders.RAID_T1_HARD_MODE, inventory_type=12))
        cls.tokens = {}
        for number, key in enumerate(("mc_token_head", "mc_token_chest", "mc_token_hands", "mc_token_feet")):
            cls.tokens[key] = S.set_token(
                key, name=f"Token {number}", slots=(1,), ladder=ladders.RAID_T1_SET, like=22356, ilvl=66,
                quality=D.Quality.EPIC, required_level=0,
                entries={"normal": 91000 + 3 * number, "heroic": 91001 + 3 * number, "heroic_hm": 91002 + 3 * number},
                costs={"normal": 3000 + 3 * number, "heroic": 3001 + 3 * number, "heroic_hm": 3002 + 3 * number},
            )

    def _decls(self, heroic: bool):
        reg = registry.Registry()
        registry._active = reg
        try:
            self.mod.declare_normal()
            if heroic:
                self.mod.declare_heroic(HEROIC_TABLE)
        finally:
            registry._active = None
        return reg.loot_declarations

    def _creatures(self):
        rows = {}
        for _boss, row in BOSS.items():
            rows[row[1]] = {"entry": row[1], "name": _boss, "lootid": row[1]}
            rows[HEROIC_TABLE[row[1]]] = {"entry": HEROIC_TABLE[row[1]], "name": _boss,
                                          "lootid": HEROIC_TABLE[row[1]]}
        for lootid in (*TRASH_LOOTIDS, *GUARD_LOOTIDS):
            rows[lootid] = {"entry": lootid, "name": f"Trash {lootid}", "lootid": lootid}
        return rows

    def _ids_cfg(self):
        return {"loot_reference": {"start": 1700000, "end": 1700999, "more": [{"start": 1702000, "end": 1702999}]}}

    def _plan(self, heroic: bool):
        return loot_tables.build(
            self._decls(heroic), lt._expansion(*self.items), ids_cfg=self._ids_cfg(),
            heroic_pairs=HEROIC_TABLE if heroic else {}, creature_rows=self._creatures(), tokens=self.tokens,
            require_heroic_lists=False,
        )

    def test_the_normal_lists_build_without_an_error(self):
        plan = self._plan(False)
        self.assertEqual(plan.errors, [])
        for boss, (slot, lootid, _refs, token, _cpp) in BOSS.items():
            rows = plan.groups[(lootid, LIST_GROUP)]
            self.assertEqual(len(rows), 1, boss)  # the link row: one grouped reference row
            self.assertEqual((rows[0]["Item"], rows[0]["Reference"], rows[0]["Chance"], rows[0]["LootMode"]),
                             (1702010 + slot,) * 2 + (0, NEVER_SET), boss)
            pool = plan.references[1702010 + slot]
            self.assertEqual(len(pool), COUNTS[boss] + (1 if token else 0), boss)
            self.assertEqual(len({r["Item"] for r in pool}), len(pool), boss)

    def test_the_heroic_lists_build_on_the_heroic_lootids_with_the_heroic_tier(self):
        plan = self._plan(True)
        self.assertEqual(plan.errors, [])
        for boss, (slot, lootid, _refs, token, _cpp) in BOSS.items():
            heroic = HEROIC_TABLE[lootid]
            rows = plan.groups[(heroic, LIST_GROUP)]
            self.assertEqual(len(rows), 1, boss)
            self.assertEqual((rows[0]["Item"], rows[0]["LootMode"]), (1702020 + slot, NEVER_SET), boss)
            pool = plan.references[1702020 + slot]
            normal = plan.references[1702010 + slot]
            self.assertEqual(len(pool), len(normal), boss)
            self.assertFalse({r["Item"] for r in pool} & {r["Item"] for r in normal}, boss)  # different tier, new ids
        hard_mode = plan.references[HARD_MODE_LIST]
        self.assertEqual(len(hard_mode), 5)
        self.assertEqual([r["GroupId"] for r in plan.groups[(HEROIC_TABLE[11502], HARD_MODE_GROUP)]], [HARD_MODE_GROUP])

    def test_tokens_land_on_the_right_difficulty(self):
        plan = self._plan(True)
        for boss, (slot, _lootid, _refs, token, _cpp) in BOSS.items():
            if not token:
                continue
            normal = {r["Item"] for r in plan.references[1702010 + slot]}
            heroic = {r["Item"] for r in plan.references[1702020 + slot]}
            entries = dict(self.tokens[token].entries)
            self.assertIn(entries["normal"], normal, boss)
            self.assertNotIn(entries["heroic"], normal, boss)
            self.assertIn(entries["heroic"], heroic, boss)
            self.assertNotIn(entries["normal"], heroic, boss)
            self.assertNotIn(entries["heroic_hm"], normal | heroic, boss)

    def test_the_removals_are_in_the_plan(self):
        plan = self._plan(False)
        self.assertTrue(ALL_REMOVED_POOLS <= set(plan.pool_removals))

    def test_a_boss_without_a_heroic_entry_stops_the_build(self):
        with self.assertRaises(KeyError):
            reg = registry.Registry()
            registry._active = reg
            try:
                self.mod.declare_heroic({12118: 320001})
            finally:
                registry._active = None


class BossCodeTest(unittest.TestCase):
    """The bosses' `OnKill` loot calls: `AddLoot(BossListRef(kSlot, Heroic()))` and nothing else."""

    WRITTEN = (LUCIFRON, MAGMADAR, GEHENNAS, SHAZZRAH, GEDDON, SULFURON, GOLEMAGG, RAGNAROS)
    NOT_YET = (GARR,)  # his `OnKill` is not written yet (the L report names it)

    def _on_kill(self, name: str) -> tuple[str, str]:
        text = _read(MC / name)
        found = re.search(r"\n( +)void OnKill\(Unit\* /\*killer\*/\) override\n\1\{\n(.*?)\n\1\}\n", text, re.S)
        self.assertIsNotNone(found, f"{name}: OnKill")
        return text, found[2]

    def test_each_written_boss_adds_its_slots_list_once_from_onkill(self):
        if not _read(MC / "boss_lucifron_rework.cpp"):
            self.skipTest("modules/mod-dungeon-bosses is not in this checkout")
        for boss in self.WRITTEN:
            name = BOSS[boss][4]
            with self.subTest(boss=boss):
                text, body = self._on_kill(name)
                self.assertEqual(len(re.findall(r"BossListRef\(", text)), 1, name)
                self.assertIn("AddLoot(BossListRef(kSlot, Heroic()));", body)
                slot_header = {LUCIFRON: "LucifronLogic.h", MAGMADAR: "MagmadarLogic.h",
                               GEHENNAS: "GehennasLogic.h", SHAZZRAH: "ShazzrahLogic.h",
                               GEDDON: "GeddonLogic.h", SULFURON: "SulfuronLogic.h", GOLEMAGG: "GolemaggLogic.h",
                               RAGNAROS: "RagnarosLogic.h"}[boss]
                slot_names = {0: "LUCIFRON", 1: "MAGMADAR", 2: "GEHENNAS", 4: "SHAZZRAH", 5: "GEDDON", 6: "SULFURON",
                              7: "GOLEMAGG", 9: "RAGNAROS"}
                self.assertRegex(_read(MC / slot_header), rf"kSlot = SLOT_{slot_names[BOSS[boss][0]]};")

    def test_only_garr_has_no_draw_yet(self):
        if not _read(MC / "boss_lucifron_rework.cpp"):
            self.skipTest("modules/mod-dungeon-bosses is not in this checkout")
        for boss in KILLABLE:
            if boss not in self.NOT_YET:
                self.assertIn("AddLoot(", _read(MC / BOSS[boss][4]), boss)

    def test_ragnaros_adds_the_hard_mode_list_one_per_ten_players_on_top(self):
        text = _read(MC / "boss_ragnaros_rework.cpp")
        if not text:
            self.skipTest("modules/mod-dungeon-bosses is not in this checkout")
        self.assertRegex(text, r"if \(HardMode\(\) && _package\)\s*\n\s*AddLoot\(kListRefHardMode, "
                               r"DungeonKit::Draw::Distinct, std::max<uint32>\(1, Held\(\) / kHardModeLootPerK\)\);")
        self.assertNotRegex(text, r"\b(AddLootItems|AddLootMode|SetHardModeLoot)\(")

    def test_no_boss_file_rolls_a_loot_mode_or_loots_in_a_death_hook(self):
        for _boss, row in BOSS.items():
            text = _read(MC / row[4])
            self.assertNotRegex(text, r"\b(AddLootMode|SetLootMode)\(", row[4])
            hooks = re.finditer(r"void (JustDied|OnFightEnd)\([^)]*\) override\n    \{\n(.*?)\n    \}\n", text, re.S)
            for hook in hooks:
                self.assertNotIn("AddLoot", hook[2], f"{row[4]} {hook[1]}")

    def test_the_count_is_the_frames_held_loot_count_and_the_draw_is_distinct(self):
        frame = _read(MDB / "Kit" / "DungeonKitRaid.cpp")
        if frame:
            self.assertIn("count ? count : LootCount()", frame)
        logic = _read(MDB / "Kit" / "DungeonKitRaidCount.h")
        if logic:
            self.assertRegex(logic, r"Loot\(\)")
        kit_h = _read(MDB / "Kit" / "DungeonKitLoot.h")
        if kit_h:
            self.assertRegex(kit_h, r"Distinct")

    def test_the_brand_chest_reads_the_heroic_lists_of_slots_one_to_seven(self):
        header = _read(MC / "MoltenCoreRework.h")
        if not header:
            self.skipTest("modules/mod-dungeon-bosses is not in this checkout")
        self.assertIn("refs.push_back(BossListRef(r.slot, true));", header)
        shared = _read(MC / "MoltenCoreShared.cpp")
        self.assertIn("reference_loot_template", shared)
        self.assertIn("Reference = 0", shared)


class StyleTest(unittest.TestCase):
    FILES = (LOOT_FILE, Path(__file__), REV_FILE)

    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in self.FILES:
            text = path.read_text(encoding="utf-8")
            for number, line in enumerate(text.splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
            self.assertTrue(text.endswith("\n"), path.name)
            self.assertNotIn("\r", text, path.name)

    def test_us_spelling_no_em_dashes_no_tabs_no_other_dungeons(self):
        bad = re.compile(r"\b(gr" + r"e(y|yed)|cance" + r"l(l?ed|ling)?|colo" + r"ur)\b", re.IGNORECASE)
        other_dungeons = re.compile(r"Zul['" + chr(0x2019) + r"]?Gurub|Sunken Temple|Blackrock|Deadmines",
                                    re.IGNORECASE)
        for path in self.FILES:
            text = path.read_text(encoding="utf-8")
            self.assertIsNone(bad.search(text), path.name)
            self.assertNotIn(chr(0x2014), text, path.name)
            self.assertNotIn("\t", text, path.name)
            if path != Path(__file__):
                self.assertIsNone(other_dungeons.search(text), path.name)

    def test_the_rev_touches_only_the_two_loot_tables_and_the_gate_bundle(self):
        text = _read(REV_FILE)
        tables = set(re.findall(r"(?:DELETE FROM|INSERT INTO)\s+`(\w+)`", text))
        self.assertEqual(tables, {"gameobject_loot_template", "reference_loot_template",
                                  "content_gate_bundle_disable"})


if __name__ == "__main__":
    unittest.main()
