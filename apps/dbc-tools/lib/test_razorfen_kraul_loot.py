"""
Razorfen Kraul build, WP L: the declarations in source/items/razorfen_kraul_loot.py (item keys from
razorfen_kraul_trunk.py, razorfen_kraul_warrens.py and razorfen_kraul_hard_mode.py, the gear stage), the hand rev
data/sql/updates/pending_db_world/rev_loot_razorfen_kraul.sql and the dungeon file's own-loot flag.

The nine encounters (Roogug, Death Speaker Jargba, Aggem Thorncurse, Overlord Ramtusk, Earthcaller Halmgar, Agathelos
the Raging, the Blind Hunter, Charlga Razorflank, The Tainted Blood): each list at the Normal tier on the normal lootid
and the Heroic tier on the heroic body's own lootid, the lists the gear stage assigned (44 items, nothing cut), Roogug's
list in a group of its own beside his generic references, Thornspike off Aggem's group 0, Charlga's hard mode list as a
LootMode 2 group on her heroic lootid, the trigger vial a 100% row on The Tainted Blood's heroic lootid, Kraul Guano a
quest row on the Blind Hunter. The rows themselves (and their rules and rendering) are test_loot_tables.py's; the real
plan (tiers, the live stock groups) is `generate.py --check`'s.

`test_no_chest_lists_an_item_twice` is the BRD duplicate-item rule: a loot table keyed (Entry, Item) that reaches one
item through two groups could hand it out twice, and a duplicate key fails db-import partway. Razorfen Kraul has no
chest or pool, so it checks every lootid's groups, the stock rows (pinned from the live SELECT: Thornspike sat in
Aggem's group 0) and every pending Razorfen Kraul rev.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_loot.py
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

from lib import test_razorfen_kraul_trunk_items as trunk  # noqa: E402
from lib import test_razorfen_kraul_warrens_items as warrens  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import loot as L  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.heroic_templates import LOCK_PATH, parse_lock  # noqa: E402

DUNGEON = TOOL_ROOT / "source" / "world" / "dungeons" / "razorfen_kraul.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "razorfen_kraul_loot.py"
TRIGGER_FILE = TOOL_ROOT / "source" / "items" / "razorfen_kraul_x_hard_mode_trigger.py"
TAINTED_BLOOD_FILE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul" / "the_tainted_blood.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
LOOT_REV = PENDING / "rev_loot_razorfen_kraul.sql"

ROOGUG, JARGBA, AGGEM, RAMTUSK = 6168, 4428, 4424, 4420
HALMGAR, AGATHELOS, BLIND_HUNTER, CHARLGA, TAINTED_BLOOD = 4842, 4422, 4425, 4421, 301898

# normal lootid (the boss's entry) -> (the gear stage's boss constant, the stock rows of its live group 1 (the list
# items the list replaces in place; Roogug's four generic references stay), the list's group).
# Live creature_loot_template 2026-12-10: every group 1 holds only the boss's stock list items (Aggem has none, his
# Thornspike is a 100% group 0 row; Roogug's four rows are references 24058, 24064, 24066 and 24068; The Tainted Blood
# has no stock loot).
BOSSES = {
    ROOGUG: (trunk.ROOGUG, set(), 2),
    JARGBA: (trunk.JARGBA, {2816, 6682, 6685}, 1),
    AGGEM: (trunk.AGGEM, set(), 1),
    RAMTUSK: (trunk.RAMTUSK, {6686, 6687}, 1),
    HALMGAR: (warrens.HALMGAR, {6688, 6689}, 1),
    AGATHELOS: (warrens.AGATHELOS, {6690, 6691}, 1),
    BLIND_HUNTER: (warrens.HUNTER, {6695, 6696, 6697}, 1),
    CHARLGA: (warrens.CHARLGA, {6692, 6693, 6694}, 1),
    TAINTED_BLOOD: (warrens.TAINTED, set(), 1),
}
NAMES = {
    ROOGUG: "Roogug", JARGBA: "Death Speaker Jargba", AGGEM: "Aggem Thorncurse", RAMTUSK: "Overlord Ramtusk",
    HALMGAR: "Earthcaller Halmgar", AGATHELOS: "Agathelos the Raging", BLIND_HUNTER: "Blind Hunter",
    CHARLGA: "Charlga Razorflank", TAINTED_BLOOD: "The Tainted Blood",
}
SIZES = {ROOGUG: 5, JARGBA: 5, AGGEM: 5, RAMTUSK: 6, HALMGAR: 2, AGATHELOS: 6, BLIND_HUNTER: 3, CHARLGA: 8,
         TAINTED_BLOOD: 4}
# The live groups of each normal lootid (the same SELECT). The Tainted Blood has none.
LIVE_GROUPS = {ROOGUG: {0, 1}, JARGBA: {0, 1}, AGGEM: {0}, RAMTUSK: {0, 1}, HALMGAR: {0, 1, 5}, AGATHELOS: {0, 1},
               BLIND_HUNTER: {0, 1, 5}, CHARLGA: {0, 1}, TAINTED_BLOOD: set()}
# A stock list item that sits in a live group other than the list's: (lootid, live group) -> its entry. Only
# Thornspike, a 100% row of Aggem's group 0: the live scan of every loot table for the 16 stock list items found no
# other row (the creature_loot_template rows of 4420, 4421, 4422, 4425, 4428 and 4842 are all group 1; no trash,
# reference, chest or other table holds one).
STOCK_ELSEWHERE = {(AGGEM, 0): 6681}
# The rows that stay: quest drops, cloth, food, Treshala's Pendant, Charlga's Heart (5793), Medallion (5792) and the
# Small Scroll (17008), the Vial of Phlogiston (6841), the rares' and Roogug's generic references.
KEPT_ROWS = {5825, 5792, 5793, 17008, 6841, 1205, 2592, 4306, 4538, 5635, 5637, 11391, 11392, 11393, 11394}
KEPT_REFERENCES = {1000227, 1000327, 1047000, 24058, 24064, 24066, 24068}

LIST_GROUP = 1
HARD_MODE_GROUP = 2
VIAL_GROUP = 2
THORNSPIKE = 6681
TRIGGER_VIAL = 70920
KRAUL_GUANO = 5801
HARD_MODE_KEYS = {"rfk_hm_jawbone_of_the_risen_crone", "rfk_hm_bulwark_of_the_boar_god",
                  "rfk_hm_vial_of_tainted_blood"}
# The 44 list items the gear stage declared and the 9 lootids' heroic copies' sizes: trunk 21 + warrens 23.
GEAR_ITEMS = 44
KIT_ENTRIES = set(range(301870, 301920)) - {TAINTED_BLOOD}


def _gear_lists() -> dict[str, set[str]]:
    out: dict[str, set[str]] = {}
    for module in (trunk, warrens):
        for key, (boss, _stock, _stats) in module.LIST.items():
            out.setdefault(boss, set()).add(key)
    return out


def _declarations() -> tuple[dict, list[L.LootDecl]]:
    registry.record_provenance()
    try:
        merged = D.load_items_dir(TOOL_ROOT / "source" / "items")
        mine = [e["_decl"] for e in merged["loot_declarations"]
                if Path(registry.declared_in(e) or "").name == "razorfen_kraul_loot.py"]
    finally:
        registry.stop_provenance()
    return merged, mine


def _heroic_table(text: str) -> dict[int, int]:
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.M | re.S)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


class LootDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"].startswith("rfk_")}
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
        self.assertEqual(sum(sizes.values()), GEAR_ITEMS)  # the approved list: 16 alters + 28 adds

    def test_every_gear_list_item_is_dropped_by_exactly_one_list(self):
        seen: dict[str, int] = {}
        for lootid in BOSSES:
            for key in self._list_of(lootid).items:
                self.assertNotIn(key, seen, f"{key} on {lootid} and {seen.get(key)}")
                seen[key] = lootid
        everything = set().union(*self.gear.values())
        self.assertEqual(set(seen), everything)
        self.assertEqual(len(everything), GEAR_ITEMS)
        # every declared list item (everything but the three hard mode ones) is on a list
        self.assertEqual({k for k in self.items if not k.startswith("rfk_hm_")}, everything)

    def test_the_two_difficulties_use_the_same_group(self):
        for normal, (_boss, _rows, group) in BOSSES.items():
            self.assertIn((normal, group), self.lists)
            self.assertIn((self.heroic_id[normal], group), self.lists)

    def test_the_heroic_lists_are_the_normal_lists(self):
        for normal in BOSSES:
            self.assertEqual(self._list_of(normal).items, self._heroic_list_of(normal).items)

    def test_the_list_replaces_the_live_group_one_in_place(self):
        """Every live group 1 held only the boss's declared stock items: the list takes group 1 (Aggem has none, The
        Tainted Blood no live loot), and no live group above or beside it is a generic pool the list could displace."""
        for normal, (_boss, rows, group) in BOSSES.items():
            if group != LIST_GROUP:
                continue
            with self.subTest(lootid=normal):
                declared = {self.items[k].base for k in self._list_of(normal).items if self.items[k].base}
                moved = {item for (lootid, _g), item in STOCK_ELSEWHERE.items() if lootid == normal}
                self.assertEqual(rows | moved, declared, "the live group 1 rows plus the one moved from group 0")
                if normal in LIVE_GROUPS and LIVE_GROUPS[normal]:
                    self.assertTrue(rows or normal == AGGEM)

    def test_roogugs_list_sits_beside_his_generic_references(self):
        """His live group 1 is four generic world references (chances 5, 1, 0.5, 1): they keep rolling, so his list is
        the next free group, never group 1."""
        decl = self._list_of(ROOGUG)
        self.assertEqual(decl.group, 2)
        self.assertNotIn(decl.group, LIVE_GROUPS[ROOGUG])
        self.assertEqual(self._heroic_list_of(ROOGUG).group, 2)
        self.assertEqual([k for k in decl.items if self.items[k].base], [], "Roogug has no stock item")

    def test_stock_items_keep_their_stock_entries_as_the_normal_tier(self):
        """16 of the 44 are stock items (`base=`: the stock entry is the Normal tier), the other 28 are new."""
        keys = {k for lootid in BOSSES for k in self._list_of(lootid).items}
        stock = {k for k in keys if self.items[k].base}
        self.assertEqual((len(stock), len(keys - stock)), (16, 28))
        bases = {self.items[k].base for k in stock}
        self.assertEqual(len(bases), 16)
        self.assertEqual(bases, {2816, 6682, 6685, 6681, 6686, 6687, 6688, 6689, 6690, 6691, 6695, 6696, 6697, 6692,
                                 6693, 6694})

    # --- Thornspike -------------------------------------------------------------------------------------------------

    def test_thornspike_leaves_aggems_group_zero(self):
        self.assertEqual([(d.lootid, d.group, d.rows, d.ref_rows) for d in self.row_removals],
                         [(AGGEM, 0, (THORNSPIKE,), ())])
        self.assertEqual(self.items["rfk_thornspike"].base, THORNSPIKE)
        self.assertIn("rfk_thornspike", self._list_of(AGGEM).items)
        self.assertIn("rfk_thornspike", self._heroic_list_of(AGGEM).items)
        # the heroic body's group 0 is derived from the normal one without the removed row: nothing names it twice
        self.assertEqual([d for d in self.row_removals if d.lootid == self.heroic_id[AGGEM]], [])

    # --- the hard mode ----------------------------------------------------------------------------------------------

    def test_the_hard_mode_is_a_loot_mode_two_group_on_charlgas_heroic_lootid_only(self):
        hard = [d for d in self.decls if d.loot_mode != L.LOOT_MODE_DEFAULT]
        self.assertEqual(len(hard), 1)
        decl = hard[0]
        self.assertEqual((decl.lootid, decl.group, decl.tier, decl.loot_mode, decl.picks, decl.reference,
                          decl.hard_mode_only),
                         (self.heroic_id[CHARLGA], HARD_MODE_GROUP, "heroic_hm", L.LOOT_MODE_HARD_MODE_1, 1, None,
                          False))
        self.assertEqual(set(decl.items), HARD_MODE_KEYS)
        self.assertEqual(len(decl.items), 3)
        # her heroic default list is still there, the hard mode item drops on top of it
        self.assertIn((self.heroic_id[CHARLGA], LIST_GROUP), self.lists)
        # the normal lootid has no hard mode group (heroic only)
        self.assertEqual([d for d in self.decls if d.lootid == CHARLGA and d.loot_mode != L.LOOT_MODE_DEFAULT], [])
        # nobody else (the risen crone is her own body, one carrier: s7 #7 A, #36 A)
        self.assertEqual({d.lootid for d in hard}, {self.heroic_id[CHARLGA]})

    def test_the_hard_mode_items_are_the_gear_stages_three(self):
        keys = {e["id"] for e in self.merged["item_declarations"] if e["id"].startswith("rfk_hm_")}
        self.assertEqual(keys, HARD_MODE_KEYS)
        self.assertTrue(HARD_MODE_KEYS <= set(self.items))

    def test_the_hard_mode_group_does_not_collide_with_a_live_group_of_charlga(self):
        self.assertNotIn(HARD_MODE_GROUP, LIVE_GROUPS[CHARLGA])
        self.assertNotEqual(HARD_MODE_GROUP, LIST_GROUP)

    # --- the trigger vial -------------------------------------------------------------------------------------------

    def test_the_trigger_vial_is_a_hundred_percent_heroic_only_row_of_its_own_group(self):
        got = [(d.lootid, d.group, d.chance, d.loot_mode, d.item_entry, d.reference) for d in self.chance_rows]
        self.assertEqual(got, [(self.heroic_id[TAINTED_BLOOD], VIAL_GROUP, 100.0, L.LOOT_MODE_DEFAULT, TRIGGER_VIAL,
                                None)])
        decl = self.chance_rows[0]
        self.assertNotEqual(decl.group, LIST_GROUP)
        self.assertEqual((decl.replaces_items, decl.replaces_references), ((), ()))
        # one per kill: a group of one row at 100% yields it once; the normal lootid has no vial
        self.assertEqual([d for d in self.chance_rows if d.lootid == TAINTED_BLOOD], [])
        # the build's own non-equippable trigger item, never the gear stage's hard mode trinket of the same name
        self.assertNotIn("rfk_hm_vial_of_tainted_blood", {k for d in self.chance_rows for k in d.items})
        self.assertNotIn(TRIGGER_VIAL, {self.items[k].base for k in self.items if self.items[k].base})

    def test_the_trigger_vial_entry_is_d8hs(self):
        """The contract: D8H's file source/items/razorfen_kraul_x_hard_mode_trigger.py names the entry (its key is
        rfkt_vial_of_tainted_blood and CharlgaHardModeLogic.h ITEM_TRIGGER_VIAL is the same number)."""
        header = (REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul" / "CharlgaHardModeLogic.h")
        if header.is_file():
            found = re.search(r"ITEM_TRIGGER_VIAL\s*=\s*(\d+)", header.read_text(encoding="utf-8"))
            self.assertTrue(found, "ITEM_TRIGGER_VIAL")
            self.assertEqual(int(found[1]), TRIGGER_VIAL)
        if not TRIGGER_FILE.is_file():
            self.skipTest("D8H's trigger file does not exist yet: the entry is the contract (STAGE-L-REPORT)")
        text = TRIGGER_FILE.read_text(encoding="utf-8")
        self.assertIn("rfkt_vial_of_tainted_blood", text)
        found = re.search(r"'entry':\s*(\d+)", text)
        self.assertTrue(found, "D8H's TRIGGER_VIAL table has an 'entry'")
        self.assertEqual(int(found[1]), TRIGGER_VIAL)

    # --- The Tainted Blood ------------------------------------------------------------------------------------------

    def test_the_tainted_blood_drops_its_four_items_on_every_difficulty(self):
        for lootid, tier in ((TAINTED_BLOOD, "normal"), (self.heroic_id[TAINTED_BLOOD], "heroic")):
            decl = self.lists[(lootid, LIST_GROUP)]
            self.assertEqual(decl.tier, tier)
            self.assertEqual(len(decl.items), 4)
        self.assertEqual(set(self._list_of(TAINTED_BLOOD).items), set(self.gear[warrens.TAINTED]))

    def test_the_tainted_bloods_normal_row_points_at_its_list(self):
        """The shared-file request of STAGE-L-REPORT: the template row's `lootid` is 301898 once the orchestrator
        applies it (it is 0 while D9's row and S0's pin stand); until then the normal list has no creature."""
        text = TAINTED_BLOOD_FILE.read_text(encoding="utf-8")
        found = re.findall(r"'rank': 1, 'unit_class': 1, 'DamageModifier': 1\.7, 'lootid': (\d+)", text)
        self.assertEqual(len(found), 1, "the boss row's lootid column")
        if int(found[0]) == 0:
            self.skipTest("shared-file request 1 (STAGE-L-REPORT): The Tainted Blood's row still has lootid 0")
        self.assertEqual(int(found[0]), TAINTED_BLOOD)

    # --- the Kraul Guano rev ----------------------------------------------------------------------------------------

    def test_kraul_guano_is_one_quest_row_on_the_blind_hunter_in_the_hand_rev(self):
        text = LOOT_REV.read_text(encoding="utf-8")
        statements = re.findall(r"INSERT INTO `(\w+)`[^;]*VALUES\s*(.*?);", text, re.S)
        self.assertEqual([table for table, _ in statements], ["creature_loot_template"])
        rows = re.findall(r"\(([^()]*(?:'[^']*'[^()]*)*)\)", statements[0][1])
        self.assertEqual(len(rows), 1)
        values = [v.strip() for v in rows[0].split(",", 9)]
        # Entry, Item, Reference, Chance, QuestRequired, LootMode, GroupId, MinCount, MaxCount, Comment
        self.assertEqual([int(v) for v in values[:9]], [BLIND_HUNTER, KRAUL_GUANO, 0, 100, 1, 1, 0, 1, 1])
        self.assertIn(f"DELETE FROM `creature_loot_template` WHERE `Entry` = {BLIND_HUNTER} AND `Item` = "
                      f"{KRAUL_GUANO};", text)
        # nothing on the heroic lootid: the write run copies group 0 whole
        self.assertNotRegex(text, r"\b3107\d\d\b")
        # group 0 is no declared group of the Blind Hunter (the quest row is not the list's)
        self.assertNotIn((BLIND_HUNTER, 0), self.lists)

    # --- the only lootids that are declared -------------------------------------------------------------------------

    def test_only_the_nine_bosses_and_their_heroic_lootids_are_named(self):
        named = {d.lootid for d in self.decls if d.lootid}
        want = set(BOSSES) | {self.heroic_id[b] for b in BOSSES}
        self.assertEqual(named, want)

    def test_no_declaration_cuts_a_quest_row_cloth_or_a_world_reference(self):
        cut = {item for d in self.decls if d.row_removal for item in d.rows}
        cut |= {item for d in self.decls for item in d.replaces_items}
        self.assertEqual(cut, {THORNSPIKE})
        self.assertFalse(cut & KEPT_ROWS)
        self.assertFalse({d.reference for d in self.decls if d.reference} & KEPT_REFERENCES)
        self.assertFalse([d for d in self.decls if d.removal or d.pool_removal or d.pool_decl or d.copy_only])
        self.assertFalse([d for d in self.decls if d.replaces_references])

    def test_no_pool_is_declared_and_the_kit_units_carry_nothing(self):
        self.assertEqual([d for d in self.decls if d.pool_decl or d.reference], [])
        self.assertFalse(KIT_ENTRIES & {d.lootid for d in self.decls})
        # nor Willix, Heralath, the two goblins, the Spearhide or the Boar Spirit
        self.assertFalse({4508, 4510, 301875, 301876, 4438, 6021} & {d.lootid for d in self.decls})

    def test_no_declaration_names_a_set_token(self):
        for decl in self.decls:
            for key in decl.items:
                self.assertTrue(key.startswith("rfk_"), key)

    def test_the_vial_group_is_the_only_chance_group(self):
        self.assertEqual(len(self.chance_rows), 1)
        self.assertEqual(self.chance_rows[0].lootid, self.heroic_id[TAINTED_BLOOD])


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
        self.assertIn("_HEROIC_ID = ", text)
        self.assertEqual(sorted(n for n in BOSSES if n not in self.heroic_id), [])

    def test_the_heroic_lootids_are_the_dungeon_files_predicted_mint(self):
        """The heroic lootids are PREDICTIONS (`_HEROIC_ID` of source/world/dungeons/razorfen_kraul.py: the first write
        run mints the heroic entries in normal-entry order from 310756, the kit units after the stock set;
        test_razorfen_kraul_heroic.py recomputes the table). The loot file reads that table, so a reconciled table
        moves the declarations with it; this test fails loudly BEFORE the write run if another branch appended lines to
        source/world/heroic_ids.lock first, and AFTER it if the mint disagrees with the table."""
        lock = parse_lock(LOCK_PATH.read_text(encoding="utf-8"))
        fix = ("The heroic ids are predictions and the mint has shifted. Fix: take the real heroic entry of each unit "
               "from source/world/heroic_ids.lock and update `_HEROIC_ID` in source/world/dungeons/razorfen_kraul.py "
               "and HEROIC_PREDICTED in source/npcs/razorfen_kraul/_common.py (this WP's lists read the first).")
        pairs = {normal: self.heroic_id[normal] for normal in BOSSES}
        ours = {normal: lock.pairs[normal] for normal in pairs if normal in lock.pairs}
        if ours:  # after the write run: the lock is the truth
            for normal, heroic in pairs.items():
                if normal in ours:
                    self.assertEqual(ours[normal], heroic, f"creature {normal}: lock says {ours[normal]}. {fix}")
        else:  # before it: nothing of ours is in the lock and the first mint is 310756
            taken = sorted(h for h in lock.pairs.values() if h >= 310756)
            self.assertEqual(taken, [], f"the lock already holds ids from 310756 ({taken[:3]}...) but none of the "
                                        f"Razorfen Kraul creatures. {fix}")

    def test_the_predicted_stock_lootids_are_the_stock_set_in_entry_order(self):
        stock = sorted(n for n in self.heroic_id if n < 300000)
        self.assertEqual([self.heroic_id[n] for n in stock], list(range(310756, 310756 + len(stock))))
        self.assertEqual(self.heroic_id[TAINTED_BLOOD], 310756 + len(stock) + 2)  # after the Rumbler and the totem


class DuplicateItemTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.merged, cls.decls = _declarations()
        cls.items = {e["id"]: e["_decl"] for e in cls.merged["item_declarations"] if e["id"].startswith("rfk_")}

    def test_no_chest_lists_an_item_twice(self):
        # Razorfen Kraul has no chest and no pool; the rule still holds for what it has. creature_loot_template is
        # keyed (Entry, Item, Reference, GroupId) and the engine skips a duplicate only inside one group, so an item
        # reachable through two groups of one lootid could drop twice, and a duplicate key fails db-import partway
        # (the BRD / Dire Maul LESSONS): every lootid's groups name an item once, the stock rows included.
        by_lootid: dict[int, list[tuple[int, str]]] = {}
        for decl in self.decls:
            if decl.chance is not None:
                by_lootid.setdefault(decl.lootid, []).append((decl.group, f"entry {decl.item_entry}"))
            elif decl.listing and not decl.removal:
                for key in decl.items:
                    stock = self.items[key].base if key in self.items else None
                    by_lootid.setdefault(decl.lootid, []).append((decl.group, f"entry {stock}" if stock else key))
        # the live stock rows that stay in a group of their own beside a list (Thornspike is cut: its removal is below)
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
        for path in sorted(PENDING.glob("*razorfen*.sql")) + [LOOT_REV]:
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
        for path in (LOOT_FILE, Path(__file__), LOOT_REV):
            text = path.read_text(encoding="utf-8")
            for number, line in enumerate(text.split("\n"), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number}")
            self.assertTrue(text.endswith("\n"), path.name)
            self.assertNotIn(chr(0x2014), text, f"{path.name}: no em dashes")
            self.assertNotIn("\t", text, path.name)


if __name__ == "__main__":
    unittest.main()
