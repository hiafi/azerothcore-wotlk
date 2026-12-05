"""
Zul'Gurub build, WP L-1: the declarations in source/items/zul_gurub_loot.py (item keys from zul_gurub.py,
zul_gurub_hard_mode.py and zul_gurub_tokens.py, the gear stage) and the five priests' `OnKill` loot calls.

Jeklik (14517), Venoxis (14507), Mar'li (14510), Thekal (14509) and Arlokk (14515): each priest's list is a
`reference_loot_template` pool per difficulty that the boss code reads (the raid frame's `AddLoot`, `max(1, floor(held
/ 5))` distinct items at the kill), the boss's T1 token one more equal-chance entry; the pool is linked from its
lootid by one row at a LootMode bit nobody sets so the boot logs no "isn't referenced" error and the engine never rolls
it. The heroic hard mode list is a LootMode 2 group of the heroic lootid. The stock shared list, the Primal Hakkari
tokens, Channeler's Head, the Swift Zulian Tiger and the Panther Hide Sack are cut; the side rolls and the Venom Sac
stay. The rows themselves (and their rules and rendering) are test_loot_tables.py's; the real plan (the live stock
rows, the tiers) is `generate.py --check`'s.

The heroic declarations are behind the dungeon file's `_HEROIC_BOSS_OWN_LOOT` switch (the shared-file request of the L-1
report): the tests follow the switch, so both states are pinned.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_loot.py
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

from lib import item_variants, loot_tables  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib import test_loot_tables as lt  # noqa: E402
from lib import test_zul_gurub_items as gear  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402

LOOT_FILE = TOOL_ROOT / "source" / "items" / "zul_gurub_loot.py"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "zul_gurub.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
ZG = MDB / "ZulGurub"
FRAME = MDB / "Kit" / "DungeonKitRaid.cpp"

JEKLIK, VENOXIS, MARLI, THEKAL, ARLOKK = gear.JEKLIK, gear.VENOXIS, gear.MARLI, gear.THEKAL, gear.ARLOKK
PRIESTS = (JEKLIK, VENOXIS, MARLI, THEKAL, ARLOKK)

LIST_GROUP = 1
HARD_MODE_GROUP = 2
NEVER_SET = 0x8000
# Every LootMode bit another system sets: the kit's hard mode (2), flex (4, 8), other lists (16), the Zul'Farrak quest
# drop (32).
USED_BITS = {1, 2, 4, 8, 16, 32}

# boss -> (lootid, normal pool, heroic pool, the boss file, the T1 token key, the two hard mode item keys, the
# hard mode item names of the spec's "Hard mode: ..." table)
PRIEST = {
    JEKLIK: (14517, 1700902, 1700903, "boss_jeklik_rework.cpp", "zg_token_wrist",
             ("zghm_hireeks_screech", "zghm_wings_of_vengeance")),
    VENOXIS: (14507, 1700904, 1700905, "boss_venoxis_rework.cpp", "zg_token_waist",
              ("zghm_hethiss_shed_fang", "zghm_censer_of_serenity")),
    MARLI: (14510, 1700906, 1700907, "boss_marli_rework.cpp", "zg_token_shoulders",
            ("zghm_shadras_spinneret", "zghm_broodmothers_silk_leggings")),
    THEKAL: (14509, 1700908, 1700909, "boss_thekal_rework.cpp", "zg_token_legs",
             ("zghm_shirvallahs_oath", "zghm_tigers_rend")),
    ARLOKK: (14515, 1700910, 1700911, "boss_arlokk_rework.cpp", "zg_token_neck",
             ("zghm_bethekks_shroud", "zghm_mark_of_arlokk")),
}
# WP L-2: boss -> (lootid, normal pool, heroic pool, the list's group, the boss file, the stock references the link or a
# cut drops, the item count of the spec's list)
MANDOKIR, JINDO, GAHZRANKA, EDGE, HAKKAR = gear.MANDOKIR, gear.JINDO, gear.GAHZRANKA, gear.EDGE, gear.HAKKAR
W2 = {
    MANDOKIR: (11382, 1700912, 1700913, 2, "boss_mandokir_rework.cpp", 12),
    GAHZRANKA: (15114, 1700914, 1700915, 1, "boss_gahzranka_rework.cpp", 10),
    EDGE: (15082, 1700916, 1700917, 1, "boss_edge_of_madness_rework.cpp", 12),
    JINDO: (11380, 1700918, 1700919, 1, "boss_jindo_rework.cpp", 12),
    HAKKAR: (14834, 1700920, 1700958, 1, "boss_hakkar_rework.cpp", 14),
}
HAKKAR_HARD_MODE_POOL = 1700959
HAKKAR_HARD_MODE = ("zghm_zinrokh_devourer_of_worlds", "zghm_heartspike_of_the_blood_god", "zghm_bloodletters_longbow",
                    "zghm_staff_of_the_blood_pledge", "zghm_bulwark_of_the_five_loa", "zghm_scepter_of_the_soulflayer")
EDGE_BODIES = {15082: 19939, 15083: 19942, 15084: 19940, 15085: 19941}  # lootid -> its quest token
ALL_TEN = {**{boss: (row[0], LIST_GROUP) for boss, row in PRIEST.items()},
           **{boss: (row[0], row[3]) for boss, row in W2.items()}}
HM_NAMES = {  # docs/dungeons/zul-gurub-rework.md ## Loot, the "Hard mode: ..." tables
    JEKLIK: {"Hir'eek's Screech", "Wings of Vengeance"},
    VENOXIS: {"Hethiss's Shed Fang", "Censer of Serenity"},
    MARLI: {"Shadra's Spinneret", "Broodmother's Silk Leggings"},
    THEKAL: {"Shirvallah's Oath", "Tiger's Rend"},
    ARLOKK: {"Bethekk's Shroud", "Mark of Arlokk"},
}
TOKEN_NAMES = {
    "zg_token_wrist": "Wristband of the Gurubashi", "zg_token_waist": "Waistcord of the Gurubashi",
    "zg_token_shoulders": "Mantle of the Gurubashi", "zg_token_legs": "Legwraps of the Gurubashi",
    "zg_token_neck": "Pendant of the Zandalar Tribe",
}
LOOTID_OF = {boss: row[0] for boss, row in PRIEST.items()}
NORMAL_POOLS = {boss: row[1] for boss, row in PRIEST.items()}
HEROIC_POOLS = {boss: row[2] for boss, row in PRIEST.items()}

# Live rows (SELECT 2026-12-04) that stay: no declaration may name them.
KEPT_ITEMS = {
    17010,  # Fiery Core (50%, 1-2)
    12804,  # Powerful Mojo (24%, 1-4)
    19943,  # Massive Mojo (9%)
    19767,  # Primal Bat Leather (Jeklik, 24%)
    19768,  # Primal Tiger Leather (Thekal, 24%)
    22216,  # Venoxis's Venom Sac (100%, quest 9023 required; Df-15 keeps it)
}
KEPT_REFERENCES = {1701001}  # the Molten recipe roll (20%)
SHARED_PRIEST_LIST, PRIMAL_HAKKARI_TOKENS = 30546, 34086
CUT_ITEMS = {boss: {19881} for boss in PRIESTS}
CUT_ITEMS[THEKAL] = {19881, 19902}  # Channeler's Head; + the Swift Zulian Tiger
REPLACED_GROUP_ONE = {ARLOKK: (19914,)}  # the Panther Hide Sack, the one stock group 1 row not on the list
# The pool 30546 held the ten items 22711 to 22722, one priest each now (the gear stage's `base=` entries)
SHARED_LIST_ITEMS = {22711, 22712, 22713, 22714, 22715, 22716, 22718, 22720, 22721, 22722}


def _read(path: Path) -> str:
    return path.read_text(encoding="utf-8") if path.is_file() else ""


def _dungeon_state() -> tuple[dict[int, int], bool]:
    text = _read(DUNGEON_FILE)
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    table = ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}
    flag = re.findall(r"^_HEROIC_BOSS_OWN_LOOT\s*=\s*(True|False)\s*$", text, re.MULTILINE) == ["True"]
    return table, flag


HEROIC_ID, HEROIC_ON = _dungeon_state()


def _declarations() -> tuple[dict, list[L.LootDecl], list[L.LootDecl]]:
    """(the merged registry, this file's declarations, every other source/items file's loot declarations)."""
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine, others = [], []
        for entry in merged["loot_declarations"]:
            name = Path(registry.declared_in(entry) or "").name
            (mine if name == "zul_gurub_loot.py" else others).append(entry["_decl"])
    finally:
        registry.stop_provenance()
    return merged, mine, others


def _boss_keys(boss: str) -> set[str]:
    return {key for key, (owner, _stock, _stats) in gear.LIST.items() if owner == boss}


class ListTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls, cls.others = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"]}
        cls.tokens = {e["id"][1]: e["_decl"] for e in cls.merged.get("item_set_declarations", [])
                      if e["id"][0] == "token"}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls if d.listing and not d.removal and d.chance is None}
        # the priests' removals: one per lootid (the other five bosses' are L2Test's)
        cls.row_removals = {d.lootid: d for d in cls.decls if d.row_removal and d.lootid in LOOTID_OF.values()}
        cls.pool_removals = {d.reference: d for d in cls.decls if d.pool_removal}
        cls.heroic_lootid = {boss: HEROIC_ID.get(normal) for boss, normal in LOOTID_OF.items()}

    # --- the normal pools ------------------------------------------------------------------------------------------

    def test_each_normal_pool_is_the_gear_stage_list_plus_the_bosss_token(self):
        for boss, (lootid, ref, _h, _cpp, token, _hm) in PRIEST.items():
            with self.subTest(boss=boss):
                decl = self.lists[(lootid, LIST_GROUP)]
                keys = _boss_keys(boss)
                self.assertEqual(set(decl.items), keys | {token})
                self.assertEqual(len(decl.items), len(keys) + 1)
                self.assertEqual(len(keys), gear.BOSS_COUNT[boss])
                self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode, decl.hard_mode_only),
                                 ("normal", 2, ref, NEVER_SET, True))

    def test_the_pool_sizes_are_the_docs_ten_or_eleven_and_a_token(self):
        sizes = {boss: len(self.lists[(LOOTID_OF[boss], LIST_GROUP)].items) for boss in PRIESTS}
        self.assertEqual(sizes, {JEKLIK: 12, VENOXIS: 11, MARLI: 11, THEKAL: 12, ARLOKK: 11})
        # 40 players ask for 8 distinct items (floor(40 / 5)); every pool holds at least that many
        for boss, size in sizes.items():
            self.assertGreaterEqual(size, 40 // 5, boss)

    def test_every_priest_item_of_the_gear_stage_is_on_exactly_one_pool(self):
        listed = [key for boss in PRIESTS for key in self.lists[(LOOTID_OF[boss], LIST_GROUP)].items
                  if key.startswith("zg_") and not key.startswith("zg_token_")]
        self.assertEqual(len(listed), 52)
        self.assertEqual(len(set(listed)), 52)
        self.assertEqual(set(listed), {k for k, (b, _s, _t) in gear.LIST.items() if b in PRIESTS})
        self.assertTrue(set(listed) <= set(self.items))

    def test_the_stock_entries_are_the_normal_tier_so_the_pool_holds_the_stock_ids(self):
        bases = {self.items[k].base for boss in PRIESTS for k in self.lists[(LOOTID_OF[boss], LIST_GROUP)].items
                 if k in self.items and self.items[k].base}
        self.assertEqual(len(bases), 41)
        self.assertEqual(bases, {s for _k, (b, s, _t) in gear.LIST.items() if b in PRIESTS and s is not None})
        self.assertTrue(SHARED_LIST_ITEMS <= bases)  # the shared list's ten are all on a pool

    def test_the_pool_ids_are_in_the_zul_gurub_slice_free_and_unique(self):
        block = id_blocks.BLOCKS["loot_reference"]
        refs = [ref for ref in (*NORMAL_POOLS.values(), *HEROIC_POOLS.values())]
        self.assertEqual(len(set(refs)), 10)
        for ref in refs:
            self.assertTrue(block["start"] <= ref <= block["end"], ref)
            # the L-1 / L-2 slice of the zul_gurub reservation, below Hakkar's ladder pools 1700958 and 1700959 (D10H)
            self.assertTrue(1700902 <= ref <= 1700957, ref)
        for decl in self.others:
            self.assertNotIn(decl.reference, refs, decl.where)
        for path in sorted(PENDING.glob("*.sql")):
            text = _read(path)
            if text.startswith("-- Generated by apps/dbc-tools/generate.py"):
                continue
            if "reference_loot_template" in text:
                for ref in refs:
                    self.assertNotRegex(text, rf"\(\s*{ref}\s*,", f"{path.name} already uses {ref}")

    # --- the link bit ----------------------------------------------------------------------------------------------

    def test_the_link_bit_is_one_no_priest_or_other_system_sets(self):
        self.assertEqual(NEVER_SET & L.LOOT_MODE_DEFAULT, 0)
        self.assertFalse(NEVER_SET & sum(USED_BITS))
        self.assertEqual(bin(NEVER_SET).count("1"), 1)
        self.assertLessEqual(NEVER_SET, 0xFFFF)  # LootMode is a smallint unsigned
        for boss, row in PRIEST.items():
            text = _read(ZG / row[3])
            self.assertNotRegex(text, r"\b(Add|Set)LootMode\b", row[3])
        frame = _read(FRAME)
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

    def test_each_priest_carries_one_t1_token_slot_each_slot_once(self):
        tokens = [PRIEST[boss][4] for boss in PRIESTS]
        self.assertEqual(len(set(tokens)), 5)
        self.assertEqual(set(tokens), set(TOKEN_NAMES))
        self.assertEqual({k for k in self.tokens if k.startswith("zg_token_")}, set(TOKEN_NAMES))
        # ruling 157 / 161: Jeklik wrist, Venoxis waist, Mar'li shoulder, Thekal legs, Arlokk the Zandalar neck token
        self.assertEqual([PRIEST[b][4] for b in PRIESTS],
                         ["zg_token_wrist", "zg_token_waist", "zg_token_shoulders", "zg_token_legs", "zg_token_neck"])
        for key, name in TOKEN_NAMES.items():
            self.assertEqual(self.tokens[key].name, name)

    def test_the_token_is_the_tiers_own(self):
        for boss, (lootid, _n, _h, _c, token, _hm) in PRIEST.items():
            self.assertEqual(self.lists[(lootid, LIST_GROUP)].tier, "normal")
            ladder = self.tokens[token].ladder
            self.assertEqual(ladder.name, "raid_t1_set")
            self.assertEqual([t.name for t in ladder.tiers], ["normal", "heroic", "heroic_hm"])
            entries = dict(self.tokens[token].entries)
            self.assertEqual(set(entries), {"normal", "heroic", "heroic_hm"})
            self.assertEqual(len(set(entries.values())), 3)

    # --- what goes -------------------------------------------------------------------------------------------------

    def test_each_priest_loses_its_shared_list_and_token_references_and_the_cut_rows(self):
        for boss, lootid in LOOTID_OF.items():
            with self.subTest(boss=boss):
                decl = self.row_removals[lootid]
                self.assertEqual(decl.group, 0)
                self.assertEqual(set(decl.rows), CUT_ITEMS[boss])
                self.assertEqual(set(decl.ref_rows), {SHARED_PRIEST_LIST, PRIMAL_HAKKARI_TOKENS})
                self.assertTrue(decl.why)
        self.assertEqual(sorted(self.row_removals), sorted(LOOTID_OF.values()))

    def test_the_two_stock_pools_are_removed_and_nothing_else_uses_them(self):
        self.assertTrue({SHARED_PRIEST_LIST, PRIMAL_HAKKARI_TOKENS} <= set(self.pool_removals))  # + L-2's five
        for decl in self.pool_removals.values():
            self.assertTrue(decl.why)
        # no other declaration of any source/items file drops the pools (the removal is refused while a row uses one)
        for decl in self.others:
            self.assertNotIn(decl.reference, (SHARED_PRIEST_LIST, PRIMAL_HAKKARI_TOKENS), decl.where)
            self.assertFalse({SHARED_PRIEST_LIST, PRIMAL_HAKKARI_TOKENS} & set(decl.ref_rows), decl.where)

    def test_the_one_stock_group_one_row_left_off_the_list_is_named(self):
        for boss, lootid in LOOTID_OF.items():
            decl = self.lists[(lootid, LIST_GROUP)]
            self.assertEqual(decl.replaces_items, REPLACED_GROUP_ONE.get(boss, ()), boss)
            self.assertEqual(decl.replaces_references, (), boss)

    def test_no_declaration_names_a_kept_row(self):
        for decl in self.decls:
            self.assertFalse(set(decl.rows) & KEPT_ITEMS, decl.where)
            self.assertFalse(set(decl.replaces_items) & KEPT_ITEMS, decl.where)
            self.assertFalse(set(decl.ref_rows) & KEPT_REFERENCES, decl.where)
            self.assertFalse(set(decl.replaces_references) & KEPT_REFERENCES, decl.where)
            if decl.pool_removal:
                self.assertNotIn(decl.reference, KEPT_REFERENCES, decl.where)

    def test_the_venom_sac_the_mojos_the_fiery_core_and_the_recipe_roll_stay(self):
        self.assertIn(22216, KEPT_ITEMS)
        for decl in self.decls:
            self.assertNotIn(22216, decl.rows, decl.where)  # Df-15: the Perfect Poison 9023 is kept
        for lootid in LOOTID_OF.values():  # the removals are group 0 only: the side rolls are group 0 rows
            self.assertEqual(self.row_removals[lootid].group, 0)
            self.assertFalse(set(self.row_removals[lootid].rows) & KEPT_ITEMS)

    def test_the_cut_rows_are_the_channelers_head_the_tiger_and_nothing_a_priest_keeps(self):
        self.assertTrue(all(19881 in rows for rows in CUT_ITEMS.values()))
        self.assertEqual(CUT_ITEMS[THEKAL] - {19881}, {19902})  # the mount is Hakkar's ladder's (ruling 146)
        self.assertEqual({b for b, rows in CUT_ITEMS.items() if 19902 in rows}, {THEKAL})

    # --- one item, one row -----------------------------------------------------------------------------------------

    def test_no_chest_lists_an_item_twice(self):
        # reference_loot_template (the pools) is keyed (Entry, Item, Reference, GroupId): the same item twice in one
        # pool would be picked twice by a kit that reads rows, and a duplicate key fails db-import partway (BRD
        # LESSONS section 5). No pool lists an item twice, and no item is on two bosses' pools.
        seen: dict[str, int] = {}
        for boss, (lootid, group) in ALL_TEN.items():
            keys = list(self.lists[(lootid, group)].items)
            self.assertEqual(len(keys), len(set(keys)), boss)
            bases = [self.items[k].base for k in keys if k in self.items and self.items[k].base]
            self.assertEqual(len(bases), len(set(bases)), boss)
            for key in keys:
                self.assertNotIn(key, seen, f"{key} on {boss} and {seen.get(key)}")
                seen[key] = lootid
        # the stock entries the ten lists keep are one item on one boss: no entry is on two bosses' lists
        every_base = [self.items[k].base for k in seen if k in self.items and self.items[k].base]
        self.assertEqual(len(every_base), len(set(every_base)))
        # Hakkar's heroic list and his hard mode list are two pools of different items
        if HEROIC_ON:
            hm_keys = list(self.lists[(HEROIC_ID[W2[HAKKAR][0]], HARD_MODE_GROUP)].items)
            self.assertEqual(len(hm_keys), len(set(hm_keys)))
            self.assertFalse(set(hm_keys) & set(seen))
        # every pending rev of this build, hand SQL and generated alike
        row = re.compile(r"\(\s*(\d+)\s*,\s*(\d+)\s*,")
        for path in sorted(PENDING.glob("*zul_gurub*.sql")):
            text = _read(path)
            for table in ("reference_loot_template", "gameobject_loot_template", "creature_loot_template",
                          "item_loot_template"):
                found: set[tuple[str, str]] = set()
                for statement in re.findall(rf"INSERT INTO `{table}`[^;]*;", text, re.S):
                    for entry, item in row.findall(statement.split("VALUES", 1)[-1]):
                        self.assertNotIn((entry, item), found, f"{path.name}: {table} ({entry}, {item}) twice")
                        found.add((entry, item))

    def test_no_item_of_the_pools_drops_from_a_second_declaration(self):
        keys = {k for boss in PRIESTS for k in self.lists[(LOOTID_OF[boss], LIST_GROUP)].items}
        for decl in self.others:
            self.assertFalse(keys & set(decl.items), decl.where)

    def test_the_declared_groups_are_the_two_the_priests_live_groups_leave_free(self):
        # live groups of every priest lootid: 0 (side rolls, the references) and 1 (the stock list)
        priest_lootids = set(LOOTID_OF.values()) | {HEROIC_ID[l] for l in LOOTID_OF.values()}
        self.assertEqual({d.group for d in self.decls if d.listing and not d.removal and d.lootid in priest_lootids},
                         {LIST_GROUP, HARD_MODE_GROUP} if HEROIC_ON else {LIST_GROUP})
        self.assertNotIn(HARD_MODE_GROUP, (0, 1))


class HeroicTest(unittest.TestCase):
    """The heroic pools and the hard mode groups: behind the dungeon file's `_HEROIC_BOSS_OWN_LOOT` switch."""

    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls, cls.others = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"]}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls if d.listing and not d.removal and d.chance is None}

    def test_the_dungeon_file_predicts_a_heroic_entry_for_each_priest(self):
        for boss, lootid in LOOTID_OF.items():
            self.assertIn(lootid, HEROIC_ID, boss)
        self.assertEqual(len({HEROIC_ID[l] for l in LOOTID_OF.values()}), 5)

    def test_the_heroic_declarations_follow_the_switch(self):
        heroic = {HEROIC_ID[l] for l in LOOTID_OF.values()}
        declared = {d.lootid for d in self.decls if d.lootid in heroic}
        self.assertEqual(declared, heroic if HEROIC_ON else set())

    def test_the_switch_state_is_consistent_with_the_dungeon_file(self):
        text = _read(DUNGEON_FILE)
        if HEROIC_ON:
            # the heroic bodies of the priests must carry their own lootid, or generate.py stops on the declaration
            found = re.search(r"^_HEROIC_LOOTID = \(([\d, ]+)\)", text, re.MULTILINE)
            self.assertIsNotNone(found, "_HEROIC_LOOTID")
            carriers = {int(x) for x in found[1].split(",")}
            self.assertTrue(set(LOOTID_OF.values()) <= carriers)
        else:
            self.assertNotRegex(text, r"(?m)^_HEROIC_BOSS_OWN_LOOT\s*=\s*True")

    @unittest.skipUnless(HEROIC_ON, "the heroic lootids are not wired into the dungeon file yet")
    def test_each_heroic_pool_is_the_normal_list_at_the_heroic_tier_with_its_own_pool(self):
        for boss, (lootid, _n, ref, _c, token, _hm) in PRIEST.items():
            with self.subTest(boss=boss):
                heroic = self.lists[(HEROIC_ID[lootid], LIST_GROUP)]
                normal = self.lists[(lootid, LIST_GROUP)]
                self.assertEqual(set(heroic.items), set(normal.items))
                self.assertIn(token, heroic.items)
                self.assertEqual((heroic.tier, heroic.picks, heroic.reference, heroic.loot_mode, heroic.hard_mode_only),
                                 ("heroic", 2, ref, NEVER_SET, True))
                self.assertNotEqual(heroic.reference, normal.reference)

    @unittest.skipUnless(HEROIC_ON, "the heroic lootids are not wired into the dungeon file yet")
    def test_each_hard_mode_list_is_group_two_of_the_heroic_lootid_at_loot_mode_2(self):
        for boss, (lootid, _n, _h, _c, token, hm) in PRIEST.items():
            with self.subTest(boss=boss):
                decl = self.lists[(HEROIC_ID[lootid], HARD_MODE_GROUP)]
                self.assertEqual(set(decl.items), {*hm, token})
                self.assertEqual(len(decl.items), 3)
                self.assertEqual((decl.loot_mode, decl.tier, decl.picks, decl.reference, decl.hard_mode_only),
                                 (L.LOOT_MODE_HARD_MODE_1, "heroic_hm", 1, None, True))
                self.assertNotIn((lootid, HARD_MODE_GROUP), self.lists)  # heroic only: the normal lootid gets none

    @unittest.skipUnless(HEROIC_ON, "the heroic lootids are not wired into the dungeon file yet")
    def test_only_the_five_hard_mode_groups_roll_at_loot_mode_2(self):
        modes = sorted(k for k, d in self.lists.items() if d.loot_mode & L.LOOT_MODE_HARD_MODE_1)
        self.assertEqual(modes, sorted((HEROIC_ID[l], HARD_MODE_GROUP) for l in LOOTID_OF.values()))

    def test_the_hard_mode_items_are_the_specs_two_per_priest_on_the_hard_mode_ladder(self):
        for boss, (_l, _n, _h, _c, _token, hm) in PRIEST.items():
            self.assertEqual({self.items[k].name for k in hm}, HM_NAMES[boss], boss)
            for key in hm:
                self.assertEqual(self.items[key].ladder.name, "raid_t1_hard_mode", key)
                self.assertIsNotNone(self.items[key].ladder.tier("heroic_hm"), key)

    def test_the_hard_mode_loot_bit_is_the_frames_and_set_at_the_pull(self):
        self.assertEqual(L.LOOT_MODE_HARD_MODE_1, 2)
        frame = _read(FRAME)
        if frame:
            self.assertRegex(frame, r"if \(_spec\.hardModeLoot && _hardMode\)\s*\n\s*SetHardModeLoot\(me, true\);")
        kit = _read(MDB / "Kit" / "DungeonKit.cpp")
        if kit:
            self.assertIn("AddLootMode(LOOT_MODE_HARD_MODE_1)", kit)
        for boss, row in PRIEST.items():
            self.assertNotRegex(_read(ZG / row[3]), r"hardModeLoot\s*=\s*false", row[3])  # the default (true) holds

    def test_the_unit_that_dies_last_is_the_priests_own_body_with_a_lootid(self):
        # D3H: the Avatar (301427) and D4's zealots (11347, 11348) carry lootid 0, D5H: Bethekk is Arlokk's body
        marli_hm = _read(TOOL_ROOT / "source" / "npcs" / "zul_gurub" / "marli_hard_mode.py")
        self.assertRegex(marli_hm, r"'lootid': 0")
        thekal = _read(TOOL_ROOT / "source" / "npcs" / "zul_gurub" / "thekal.py")
        self.assertIn("No loot (lootid 0, stock)", thekal)


class L2Test(unittest.TestCase):
    """WP L-2: Mandokir, Gahz'ranka, the Edge, Jin'do and Hakkar (the same mechanism as the priests, no token)."""

    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls, cls.others = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"]}
        cls.lists = {(d.lootid, d.group): d for d in cls.decls if d.listing and not d.removal and d.chance is None}
        cls.removals = [d for d in cls.decls if d.row_removal]
        cls.group_removals = {(d.lootid, d.group): d for d in cls.decls if d.removal and not d.row_removal}
        cls.pool_removals = {d.reference for d in cls.decls if d.pool_removal}

    def _removed(self, lootid: int, group: int):
        return [d for d in self.removals if d.lootid == lootid and d.group == group]

    def test_each_pool_is_exactly_the_gear_stages_list_and_has_no_token(self):
        total = 0
        for boss, (lootid, normal, _heroic, group, _cpp, count) in W2.items():
            with self.subTest(boss=boss):
                decl = self.lists[(lootid, group)]
                keys = _boss_keys(boss)
                self.assertEqual(set(decl.items), keys)
                self.assertEqual((len(decl.items), len(keys)), (count, gear.BOSS_COUNT[boss]))
                self.assertFalse([k for k in decl.items if "token" in k])
                self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode, decl.hard_mode_only),
                                 ("normal", 2, normal, NEVER_SET, True))
                self.assertGreaterEqual(len(decl.items), 40 // 5)  # 8 distinct items at 40 players
                total += len(decl.items)
        self.assertEqual(total, 60)

    def test_the_ten_lists_hold_every_item_of_the_gear_stage_once(self):
        listed = [k for boss, (lootid, group) in ALL_TEN.items() for k in self.lists[(lootid, group)].items
                  if k.startswith("zg_") and not k.startswith("zg_token_")]
        self.assertEqual(len(listed), 112)
        self.assertEqual(set(listed), set(gear.LIST))
        self.assertEqual(len(set(listed)), 112)

    def test_the_pool_ids_follow_the_priests_and_leave_the_ladders_two(self):
        normal = [row[1] for row in W2.values()]
        heroic = [row[2] for row in W2.values()]
        priests = [*NORMAL_POOLS.values(), *HEROIC_POOLS.values()]
        self.assertEqual(len(set(normal + heroic + priests)), 20)
        block = id_blocks.BLOCKS["loot_reference"]
        for ref in (*normal, *heroic, HAKKAR_HARD_MODE_POOL):
            self.assertTrue(block["start"] <= ref <= block["end"], ref)
            self.assertTrue(1700912 <= ref <= 1700959, ref)
        self.assertEqual(sorted(normal + heroic)[:-1], list(range(1700912, 1700921)))
        for decl in self.others:
            self.assertNotIn(decl.reference, (*normal, *heroic, HAKKAR_HARD_MODE_POOL), decl.where)

    def test_hakkars_heroic_pool_is_the_ladders_list_and_the_hard_mode_pool_is_the_ladders_too(self):
        logic = _read(ZG / "HakkarHardModeLogic.h")
        py = _read(TOOL_ROOT / "source" / "npcs" / "zul_gurub" / "hakkar_hard_mode.py")
        self.assertRegex(logic, rf"kLadderHeroicListRef = {W2[HAKKAR][2]};")
        self.assertRegex(logic, rf"kLadderHardModeListRef = {HAKKAR_HARD_MODE_POOL};")
        self.assertRegex(py, rf"LADDER_HEROIC_LIST_REF = {W2[HAKKAR][2]}\b")
        self.assertRegex(py, rf"LADDER_HARD_MODE_LIST_REF = {HAKKAR_HARD_MODE_POOL}\b")

    @unittest.skipUnless(HEROIC_ON, "the heroic lootids are not wired into the dungeon file yet")
    def test_each_heroic_pool_is_the_normal_list_at_the_heroic_tier(self):
        for boss, (lootid, _n, heroic_ref, group, _cpp, _c) in W2.items():
            with self.subTest(boss=boss):
                heroic = self.lists[(HEROIC_ID[lootid], group if boss != MANDOKIR else 2)]
                self.assertEqual(set(heroic.items), set(self.lists[(lootid, group)].items))
                self.assertEqual((heroic.tier, heroic.picks, heroic.reference, heroic.loot_mode,
                                  heroic.hard_mode_only), ("heroic", 2, heroic_ref, NEVER_SET, True))

    @unittest.skipUnless(HEROIC_ON, "the heroic lootids are not wired into the dungeon file yet")
    def test_hakkars_hard_mode_pool_is_group_two_of_his_heroic_lootid_at_the_never_set_bit(self):
        heroic = HEROIC_ID[W2[HAKKAR][0]]
        decl = self.lists[(heroic, HARD_MODE_GROUP)]
        self.assertEqual(set(decl.items), set(HAKKAR_HARD_MODE))
        self.assertEqual((decl.tier, decl.picks, decl.reference, decl.loot_mode, decl.hard_mode_only),
                         ("heroic_hm", 2, HAKKAR_HARD_MODE_POOL, NEVER_SET, True))
        for key in decl.items:  # the one-tier hard mode ladder: the same six as the six zghm_ items of the gear stage
            self.assertEqual(self.items[key].ladder.name, "raid_t1_hard_mode", key)
        # no bit 2 anywhere on Hakkar (his hard mode sets no loot bit): none of his groups rolls at LootMode 2
        for (lootid, _group), d in self.lists.items():
            if lootid in (W2[HAKKAR][0], heroic):
                self.assertFalse(d.loot_mode & L.LOOT_MODE_HARD_MODE_1, d.where)
        self.assertNotRegex(_read(ZG / W2[HAKKAR][4]), r"\b(Add|Set)LootMode\b")

    @unittest.skipUnless(HEROIC_ON, "the heroic lootids are not wired into the dungeon file yet")
    def test_the_heroic_loot_carriers_are_the_ten_bodies(self):
        text = _read(DUNGEON_FILE)
        found = re.search(r"^_HEROIC_LOOTID = \(([\d, ]+)\)", text, re.MULTILINE)
        self.assertIsNotNone(found)
        carriers = {int(x) for x in found[1].split(",")}
        self.assertEqual(carriers, {row[0] for row in PRIEST.values()} | {row[0] for row in W2.values()})
        self.assertEqual(len(carriers), 10)
        for lootid in carriers:
            self.assertIn(lootid, HEROIC_ID)

    def test_the_stock_lists_tokens_and_mounts_are_cut(self):
        mandokir = W2[MANDOKIR][0]
        tokens = self._removed(mandokir, 1)
        self.assertEqual([(set(d.ref_rows), d.rows) for d in tokens], [({34087}, ())])
        self.assertEqual([set(d.rows) for d in self._removed(mandokir, 0)], [{19872}])  # Swift Razzashi Raptor
        self.assertEqual(self.lists[(mandokir, 2)].replaces_references, (34088,))
        jindo = self._removed(W2[JINDO][0], 0)
        self.assertEqual([set(d.ref_rows) for d in jindo], [{34087, 34089}])
        hakkar = self._removed(W2[HAKKAR][0], 0)
        self.assertEqual([set(d.ref_rows) for d in hakkar], [{30398}])
        self.assertEqual(self.lists[(W2[HAKKAR][0], 1)].replaces_references, (34090,))
        gahz = self._removed(W2[GAHZRANKA][0], 0)
        self.assertEqual([set(d.ref_rows) for d in gahz], [{34003}])

    def test_the_edge_bodies_lose_their_tokens_and_the_three_others_their_weapons(self):
        for body, token in EDGE_BODIES.items():
            for group in (2, 3, 4):
                found = self._removed(body, group)
                self.assertEqual([set(d.rows) for d in found], [{token}], (body, group))
            if body == W2[EDGE][0]:
                self.assertIn((body, 1), self.lists)
                self.assertNotIn((body, 1), self.group_removals)
            else:
                self.assertIn((body, 1), self.group_removals, body)
                self.assertNotIn((body, 1), self.lists, body)

    def test_the_gone_pools_have_no_other_declared_user_and_gahzrankas_world_pool_stays(self):
        self.assertEqual(self.pool_removals & {34087, 34088, 34089, 34090, 30398}, {34087, 34088, 34089, 34090, 30398})
        self.assertNotIn(34003, self.pool_removals)  # the Dragons of Nightmare (14887-14890) roll it
        gone = {34087, 34088, 34089, 34090, 30398}
        for decl in self.others:
            self.assertFalse(gone & set(decl.ref_rows), decl.where)
            self.assertNotIn(decl.reference, gone, decl.where)

    def test_the_idol_the_heart_the_side_rolls_and_the_junk_are_never_named(self):
        kept = KEPT_ITEMS | {22637, 19802, 22739, 6299, 6458, 4874, 13874, 17057, 17058}  # Idol, Heart, Tome, junk
        for decl in self.decls:
            if decl.lootid in {row[0] for row in W2.values()} | set(EDGE_BODIES):
                self.assertFalse(set(decl.rows) & kept, decl.where)
                self.assertFalse(set(decl.replaces_items) & kept, decl.where)
                self.assertFalse(set(decl.ref_rows) & KEPT_REFERENCES, decl.where)
                self.assertFalse(set(decl.replaces_references) & KEPT_REFERENCES, decl.where)

    def test_the_paragons_of_power_quests_are_disabled_and_the_idol_and_heart_quests_are_not(self):
        text = _read(PENDING / "rev_paragons_of_power_zul_gurub.sql")
        self.assertTrue(text)
        rows = re.findall(r"^\(1, (\d+), 0, '', '', '", text, re.M)
        self.assertEqual([int(r) for r in rows], list(range(8053, 8080)))
        self.assertEqual(len(rows), 27)
        self.assertEqual(text.count("INSERT INTO `disables`"), 1)
        self.assertEqual(text.count("DELETE FROM `disables`"), 1)
        statements = "\n".join(line for line in text.splitlines() if not line.startswith("--"))
        for quest in range(8183, 8193):  # the Heart (8183) and Zanza's Idol quests keep their stock rewards
            self.assertNotRegex(statements, rf"\b{quest}\b")

    def test_the_hakkar_ladder_chest_has_no_loot_table_of_its_own(self):
        text = _read(PENDING / "rev_hakkar_hard_mode_zul_gurub.sql")
        self.assertRegex(text, r"\(301426, 3, 1387, 'Spoils of the Soulflayer'")
        for path in sorted(PENDING.glob("*zul_gurub*.sql")):
            self.assertNotRegex(_read(path), r"INSERT INTO `gameobject_loot_template`[^;]*\(\s*301426\b", path.name)

    def test_the_gear_stage_names_the_reservation_slice_for_the_ten_pools(self):
        text = _read(TOOL_ROOT / "source" / "ids.yaml")
        self.assertIn("loot_reference 1700902-1700959", text)


class BossCodeTest(unittest.TestCase):
    """The priests' `OnKill` loot calls: one `AddLoot` each, in `OnKill` (rule 1), naming the pools above."""

    def _on_kill(self, name: str) -> tuple[str, str]:
        text = _read(ZG / name)
        found = re.search(r"    void OnKill\(Unit\* /\*killer\*/\) override\n    \{\n(.*?)\n    \}\n", text, re.S)
        self.assertIsNotNone(found, f"{name}: OnKill")
        return text, found[1]

    def test_each_boss_calls_addloot_once_from_onkill_with_its_two_pools(self):
        for boss, (_l, normal, heroic, name, _t, _hm) in PRIEST.items():
            with self.subTest(boss=boss):
                text, body = self._on_kill(name)
                self.assertEqual(len(re.findall(r"\bAddLoot\(", text)), 1, name)
                self.assertEqual(len(re.findall(r"\bAddLoot\(", body)), 1, name)
                self.assertIn("AddLoot(Heroic() ? kLootListHeroic : kLootListNormal);", body)
                self.assertEqual(int(re.search(r"uint32 constexpr kLootListNormal = (\d+);", text)[1]), normal)
                self.assertEqual(int(re.search(r"uint32 constexpr kLootListHeroic = (\d+);", text)[1]), heroic)

    def test_no_other_loot_call_in_any_priest_file(self):
        for _boss, row in PRIEST.items():
            text = _read(ZG / row[3])
            for call in ("AddLootItems", "LootChest", "AddDistinctLoot", "AddLootMode", "SetHardModeLoot"):
                self.assertNotRegex(text, rf"\b{call}\(", f"{row[3]} {call}")

    def test_no_loot_in_a_death_hook_other_than_onkill(self):
        for _boss, row in PRIEST.items():
            text = _read(ZG / row[3])
            hooks = re.finditer(r"void (JustDied|OnFightEnd)\([^)]*\) override\n    \{\n(.*?)\n    \}\n", text, re.S)
            for hook in hooks:
                self.assertNotIn("AddLoot", hook[2], f"{row[3]} {hook[1]}")

    def _w2_on_kill(self, name: str) -> tuple[str, str]:
        text = _read(ZG / name)
        found = re.search(r"    void OnKill\(Unit\* /\*killer\*/\) override\n    \{\n(.*?)\n    \}\n", text, re.S)
        self.assertIsNotNone(found, f"{name}: OnKill")
        return text, found[1]

    def test_each_w2_boss_calls_addloot_once_from_onkill_with_its_two_pools(self):
        for boss, (_l, normal, heroic, _g, name, _c) in W2.items():
            with self.subTest(boss=boss):
                text, body = self._w2_on_kill(name)
                self.assertEqual(len(re.findall(r"\bAddLoot\(", text)), 1, name)
                self.assertEqual(len(re.findall(r"\bAddLoot\(", body)), 1, name)
                self.assertIn("AddLoot(RaidBossAI::Heroic() ? kLootListHeroic : kLootListNormal);", body)
                self.assertEqual(int(re.search(r"uint32 constexpr kLootListNormal = (\d+);", text)[1]), normal)
                self.assertEqual(int(re.search(r"uint32 constexpr kLootListHeroic = (\d+);", text)[1]), heroic)
                for call in ("AddLootItems", "AddDistinctLoot", "AddLootMode", "SetHardModeLoot"):
                    self.assertNotRegex(text, rf"\b{call}\(", f"{name} {call}")

    def test_the_only_chest_loot_call_is_hakkars_hard_mode_ladder(self):
        for boss, row in W2.items():
            self.assertNotRegex(_read(ZG / row[4]), r"\bLootChest\(", row[4])
        self.assertRegex(_read(ZG / "hakkar_hard_mode.cpp"), r"\bLootChest\(")

    def test_no_loot_in_a_w2_death_hook_other_than_onkill(self):
        for _boss, row in W2.items():
            text = _read(ZG / row[4])
            hooks = re.finditer(r"void (JustDied|OnFightEnd)\([^)]*\) override\n    \{\n(.*?)\n    \}\n", text, re.S)
            for hook in hooks:
                self.assertNotIn("AddLoot", hook[2], f"{row[4]} {hook[1]}")

    def test_the_count_is_the_frames_held_loot_count(self):
        # AddLoot(listRef) with count 0 = LootCount() = max(1, floor(held / 5)), the unclamped held count
        frame = _read(MDB / "Kit" / "DungeonKitRaid.cpp")
        if frame:
            self.assertIn("count ? count : LootCount()", frame)
        logic = _read(MDB / "Kit" / "DungeonKitRaidCount.h")
        if logic:
            self.assertRegex(logic, r"Loot\(\)")


class TierRuleTest(unittest.TestCase):
    """lib/loot_tables.py's one change of this WP: a hard mode group on a heroic lootid may drop `heroic_hm` of a
    three-tier ladder (the T1 set tokens); nothing else about the tier rule moves."""

    THREE = D.ladder(
        "three_tier",
        normal=D.tier(step=0, label="Normal"),
        heroic=D.tier(step=1, ilvl=76, quality=D.Quality.EPIC, required_level=60, heroic_flag=True, label="Heroic"),
        heroic_hm=D.tier(step=2, ilvl=81, quality=D.Quality.EPIC, required_level=60, label="Hard Mode"),
    )

    def _plan(self, tier: str, lootid: int, loot_mode: int, hard_mode_only: bool = True):
        item = lt._item("tok", base=71001, ladder=self.THREE)
        decls = lt._declare((L.boss_loot, (lootid, ("tok",)), dict(
            tier=tier, group=2, loot_mode=loot_mode, hard_mode_only=hard_mode_only)))
        return loot_tables.build(
            decls, lt._expansion(item), ids_cfg=lt.IDS_CFG, heroic_pairs={644: 310008},
            creature_rows={644: {"entry": 644, "name": "A", "lootid": 644},
                           310008: {"entry": 310008, "name": "A", "lootid": 310008}},
            require_heroic_lists=False)

    def test_a_hard_mode_group_on_a_heroic_lootid_may_drop_the_hard_mode_tier(self):
        plan = self._plan("heroic_hm", 310008, L.LOOT_MODE_HARD_MODE_1)
        self.assertEqual(plan.errors, [])
        self.assertEqual(len(plan.groups[(310008, 2)]), 1)

    def test_the_heroic_tier_is_still_what_a_default_group_on_a_heroic_lootid_drops(self):
        self.assertEqual(self._plan("heroic", 310008, L.LOOT_MODE_DEFAULT, hard_mode_only=False).errors, [])
        errors = self._plan("heroic_hm", 310008, L.LOOT_MODE_DEFAULT, hard_mode_only=False).errors
        self.assertTrue(any("drops tier 'heroic_hm'" in e for e in errors), errors)

    def test_a_normal_lootid_never_drops_the_hard_mode_tier(self):
        errors = self._plan("heroic_hm", 644, L.LOOT_MODE_HARD_MODE_1).errors
        self.assertTrue(any("drops tier 'heroic_hm'" in e for e in errors), errors)

    def test_a_link_bit_group_does_not_get_the_exception(self):
        errors = self._plan("heroic_hm", 310008, 0x8000).errors
        self.assertTrue(any("drops tier 'heroic_hm'" in e for e in errors), errors)


class NeverRolledPoolTest(unittest.TestCase):
    """lib/loot_tables.py's second change: the duplicate skip needs equippable items only in a pool the engine rolls."""

    def _plan(self, loot_mode: int):
        blade = lt._item("dm_blade", base=71010, inventory_type=13)
        token = lt._item("dm_token", inventory_type=0)
        decls = lt._declare((L.boss_loot, (643, ("dm_blade", "dm_token")), dict(
            tier="normal", picks=2, reference=1700000, loot_mode=loot_mode, hard_mode_only=loot_mode != 1)))
        return lt._build(decls, lt._expansion(blade, token))

    def test_a_pool_at_a_bit_no_kill_sets_may_hold_a_token(self):
        self.assertEqual(self._plan(NEVER_SET).errors, [])

    def test_a_pool_the_engine_rolls_still_needs_equippable_items(self):
        for mode in (L.LOOT_MODE_DEFAULT, L.LOOT_MODE_HARD_MODE_1):
            errors = self._plan(mode).errors
            self.assertTrue(any("need equippable items" in e for e in errors), (mode, errors))


class StyleTest(unittest.TestCase):
    FILES = (LOOT_FILE, Path(__file__))

    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in self.FILES:
            text = path.read_text(encoding="utf-8")
            for number, line in enumerate(text.splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
            self.assertTrue(text.endswith("\n"), path.name)
        # the lines this WP added to files it shares: the loot switch in the loader and the boss files' loot lines
        for path in (TOOL_ROOT / "lib" / "loot_tables.py", *(ZG / row[3] for row in PRIEST.values()),
                     *(ZG / row[4] for row in W2.values())):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                if "kLootList" in line or "AddLoot(" in line or "hard_mode_tier" in line or "Zul'Gurub L-1" in line:
                    self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                    self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")

    def test_us_spelling_no_em_dashes_no_tabs(self):
        bad = re.compile(r"\b(gr" + r"e(y|yed)|cance" + r"lled|colo" + r"ur)\b", re.IGNORECASE)
        for path in self.FILES:
            text = path.read_text(encoding="utf-8")
            self.assertIsNone(bad.search(text), path.name)
            self.assertNotIn(chr(0x2014), text, path.name)
            self.assertNotIn("\t", text, path.name)

    def test_the_docstring_says_who_sets_the_hard_mode_bit(self):
        doc = LOOT_FILE.read_text(encoding="utf-8")
        self.assertIn("RaidBossSpec::hardModeLoot", doc)
        self.assertNotIn("AddLootMode", doc)


if __name__ == "__main__":
    unittest.main()
