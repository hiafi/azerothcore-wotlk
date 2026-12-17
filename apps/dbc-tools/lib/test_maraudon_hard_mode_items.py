"""
The Maraudon hard mode items (the Maraudon gear stage, MARG-HM: Princess Theradras, Mother of the Centaur's five):
source/items/maraudon_hard_mode.py, their effects in source/items/maraudon_hard_mode_effects.py, the two look-only
helpers in source/npcs/maraudon/hard_mode_items.py and the scripts in modules/mod-dungeon-bosses
(src/Maraudon/maraudon_hard_mode_items.cpp, MaraudonHardModeItemsLogic.h, MARG-FX's MaraudonItemsCommon.h and
MaraudonItemsEngine.h).

Checks:
  - the list: the hub's hard mode table (docs/dungeons/maraudon-rework.md "### Hard mode list"; copied below because
    docs/ is not in every checkout: set MARAUDON_GEAR_DOCS_DIR to a docs/ root to compare them from a worktree; the
    test appends dungeons/ itself), the tracker (docs/dungeons/dungeon-loot-vanilla.md "### Maraudon") agrees, all new
    keys on the hard mode ladder (the Blade too, G2 A), Bind on Pickup, the doc's stats, the names free in
    item_template (our own minted entries excepted; the Blade's name only on the stock 17780 and our own entries),
    the sockets (G21 A), the declared multipliers, and every shape stat on every materialized tier;
  - the look donors: a stock item of the doc's type (the slot too, but for Mother's Grief's InventoryType 13), never
    another declaration's base or look (the Blade's own 17780 excepted, G2 A), a quest reward alter, one of this
    stage's 34 stock entries or the stock twin 17733, the two BWL ids on the T2 donor checklist, or an item an unbuilt
    design's doc names (skipped without docs/);
  - the effect spells and the two helpers sit in the `maraudon_items` reservation's hard mode slice, the C++ header
    names the same ids, every scripted_by() name is a script maraudon_hard_mode_items.cpp registers;
  - each item carries its spell with the right trigger, scaled ("budget");
  - damage from base potency only (rebase exempt, a flat amount per item level, G8 A), the bloom's heal on spell power
    potency (heal kind), every triggered spell has a range, every tooltip placeholder is expanded, EquippedItemClass
    -1, payouts never proc, every proc aura has an explicit spell_proc row that passes the spell_proc lint (generate's
    spell lints do not run under --only items);
  - Bond of Stone's Use is positive with an APPLY_AURA effect (tank bots press it), off the GCD, its TAKEN row has no
    phase mask (HANDOFF 4.3);
  - the scripts' rules (filters before the one roll, the deferred burst and charge, one bloom per wearer);
  - the tier copies: the potencies, the Blade's mana and Grief's rating grow; the cap, the cut, the radii and the
    durations stay;
  - the sizing (the Zul'Gurub G-1 C method): each effect worth HARD_MODE_EFFECT_BUDGET (1.5) times the stat budget its
    0.7 discount removed, within 10%.

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
name check leaves out the entries item_ids.lock mints for these keys.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_maraudon_hard_mode_items.py
"""

from __future__ import annotations

import os
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import RANGE_SELF, registry  # noqa: E402
from lib.dsl.items import Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = MODULE_DIR / "MaraudonHardModeItemsLogic.h"
COMMON = MODULE_DIR / "MaraudonItemsCommon.h"
SCRIPT = MODULE_DIR / "maraudon_hard_mode_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "maraudon_hard_mode_items_test.cpp"
CREATURES_FILE = TOOL_ROOT / "source" / "npcs" / "maraudon" / "hard_mode_items.py"
DOCS_DIR = Path(os.environ.get("MARAUDON_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "maraudon-rework.md"
TRACKER = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
# the unbuilt designs whose named items no look may borrow (HANDOFF section 3.4, rule b)
UNBUILT_DOCS = tuple(DOCS_DIR / "dungeons" / name for name in (
    "sunken-temple-rework.md", "molten-core-rework.md", "molten-core-lucifron-rework.md",
    "molten-core-magmadar-rework.md", "raid-loot-t1.md", "raid-sets-t1.md"))
BWL_T2_DONORS = {19339, 19342}      # the T2 donor checklist's two BWL ids (rule b)
EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "maraudon_hard_mode_effects.py"
ITEM_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
QUEST_REWARDS_LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
# G-1 C: the one sizing constant, read from the effects module's source (importing it outside a registry load would
# declare its spells twice).
HARD_MODE_EFFECT_BUDGET = float(re.search(r"^HARD_MODE_EFFECT_BUDGET = ([0-9.]+)$", EFFECTS_FILE.read_text(),
                                          re.M).group(1))

(BLADE, SHADOWS, SHADOWS_MANA, CHAIN, CALL, CHARGE, BOND, BURST, ZAETAR, KEEPER, BLOOM, GRIEF_EQUIP,
 GRIEF) = range(218970, 218983)
DECLARED = range(BLADE, GRIEF + 1)
HM_SLICE = range(218970, 218990)
FX_SLICE = range(218940, 218970)
RESERVATION = range(218940, 219000)
KHAN, FLOWER = 301381, 301382
STOCK_BLADE = 17780

APPLY_AURA = 6
DUMMY_EFFECT = 3
SCHOOL_DAMAGE = 2
HEAL = 10
ENERGIZE = 30
AURA_DUMMY = 4
PERIODIC_DUMMY = 226
PROC_TRIGGER_SPELL = 42
PROC_TRIGGER_SPELL_WITH_VALUE = 231
MOD_DAMAGE_PERCENT_TAKEN = 87
MOD_RATING = 189
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_SRC_CASTER = 22
TARGET_UNIT_SRC_AREA_ENEMY = 15
TARGET_UNIT_DEST_AREA_ALLY = 31
TARGET_DEST_DEST = 87
PASSIVE = 0x40
ALLOW_CAST_WHILE_DEAD = 0x00800000
AURA_IS_DEBUFF = 0x04000000
NO_REFLECTION = 0x00000080
IGNORE_LINE_OF_SIGHT = 0x00000004
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000
DEFENSE_MAGIC, DEFENSE_MELEE = 1, 2

HM_TITLE = "### Hard mode list"
TRACKER_TITLE = "**Hard mode: Princess Theradras, Mother of the Centaur**"
# maraudon-rework.md "### Hard mode list", copied: key -> (name, item_template class, subclass, InventoryType, the doc's
# primary (None on the neck and the trinket), the doc's secondaries (Stamina left out)).
DOC_LIST = {
    "mara_hm_chain_of_the_first_khans": ("Chain of the First Khans", 4, 0, 2, None, ("Crit", "Haste")),
    "mara_hm_bond_of_stone": ("Bond of Stone", 4, 0, 12, None, ("Parry", "Versatility")),
    "mara_hm_zaetars_last_breath": ("Zaetar's Last Breath", 2, 10, 17, "Intellect", ("Haste",)),
    "mara_hm_mothers_grief": ("Mother's Grief", 2, 13, 13, "Agility", ("Haste",)),
    "mara_hm_blade_of_eternal_darkness": ("Blade of Eternal Darkness", 2, 15, 13, "Intellect", ("Crit",)),
}
# key -> (sockets, bonus): G21 A, one red socket on all but the trinket; +4 Crit on the Chain and the Blade (their
# first secondary), +4 Haste on the staff and the fist
SOCKETS = {
    "mara_hm_chain_of_the_first_khans": ((Socket.RED,), 2874),
    "mara_hm_zaetars_last_breath": ((Socket.RED,), 3267),
    "mara_hm_mothers_grief": ((Socket.RED,), 3267),
    "mara_hm_blade_of_eternal_darkness": ((Socket.RED,), 2874),
}
# key -> (budget_mult, extra_dps): HM_CASTER_TWO_HAND_MULT on the staff, HM_SOCKETED_THIN_MULT on the one-handers
MULTIPLIERS = {
    "mara_hm_zaetars_last_breath": (0.5537, None),
    "mara_hm_mothers_grief": (0.6, None),
    "mara_hm_blade_of_eternal_darkness": (0.6, None),
}
# key -> the look donor (verified live by test_type_and_slot_follow_the_look)
DONORS = {
    "mara_hm_chain_of_the_first_khans": 23125,          # Chains of the Lich (Balzaphon)
    "mara_hm_bond_of_stone": 30696,                     # Scourgebane (a quest reward, unaltered)
    "mara_hm_zaetars_last_breath": 812,                 # Glowing Brightwood Staff (an epic world drop)
    "mara_hm_mothers_grief": 11603,                     # Vilerend Slicer (BRD; a main hand fist)
    "mara_hm_blade_of_eternal_darkness": STOCK_BLADE,   # the stock Blade itself (G2 A)
}
# key -> the InventoryType the declaration sets over the donor's (the Dire Maul Distracting Dagger precedent)
SLOT_OVERRIDES = {"mara_hm_mothers_grief": 13}
STOCK_TWIN = 17733          # the stock duplicate "Fist of Stone" (HANDOFF 3.4 (d))
# key -> (spell, trigger, scale)
ITEM_SPELLS = {
    "mara_hm_chain_of_the_first_khans": (CHAIN, SpellTrigger.ON_EQUIP, "budget"),
    "mara_hm_bond_of_stone": (BOND, SpellTrigger.USE, "budget"),
    "mara_hm_zaetars_last_breath": (ZAETAR, SpellTrigger.ON_EQUIP, "budget"),
    "mara_hm_mothers_grief": (GRIEF_EQUIP, SpellTrigger.ON_EQUIP, "budget"),
    "mara_hm_blade_of_eternal_darkness": (BLADE, SpellTrigger.ON_EQUIP, "budget"),
}
SCRIPTS = {
    (BLADE, "spell_mara_item_blade_of_eternal_darkness"), (CHAIN, "spell_mara_item_chain_of_the_first_khans"),
    (CALL, "spell_mara_item_call_of_the_first_khans"), (BOND, "spell_mara_item_bond_of_stone"),
    (BURST, "spell_mara_item_shattered_bond"), (ZAETAR, "spell_mara_item_zaetars_last_breath"),
    (KEEPER, "spell_mara_item_zaetars_bloom"), (BLOOM, "spell_mara_item_zaetars_bloom_heal"),
    (GRIEF_EQUIP, "spell_mara_item_mothers_grief"),
}
# The payouts: spells cast by a proc, a Use or a script on others (or the mana on the wearer).
PAYOUTS = (SHADOWS, SHADOWS_MANA, CALL, CHARGE, BURST, BLOOM)

# The sizing method (the Zul'Gurub STAGE-ZGG-FX1 report, G-1 C; the Razorfen Downs and Dire Maul hard mode tests'
# constants): 0.3 x the 71 Epic item's full stat points (84 at 81 over the hard mode ladder's primary ratio 1.0545:
# 79.66) x the slot multiplier x 0.1% of output per point x the reference output, times HARD_MODE_EFFECT_BUDGET; heals
# valued at 1,160 spell power, level 60.
SIZING_SP = 1160.0
FULL_POINTS_71 = 84 / 1.0545
MINOR = 0.5625                      # the one-handers, the neck and the trinket
STAFF = 1.0                         # a two-hander
DPS = 2700.0
HPS = 4000.0
TANK_INCOMING = 1250.0              # a tank's damage taken a second
TANK_DPS = 750.0
SIZING_TOLERANCE = 0.10
SPELL_ATTEMPTS = 2 / 3              # damaging spells a second (the Zul'Gurub rate)
MELEE_ATTEMPTS = 1.3                # landed melee hits a second
HELPFUL_ATTEMPTS = 0.65             # landed helpful spells a second (the healer trinket pass)
SIZED_ENEMIES = 3                   # the AoE rule: sized for 3
SIZED_ALLIES = 3
BOND_HITS = 8                       # hits a tank on a boss takes in the bond's 8 sec (the cap is 10)
RATING_PER_PCT = 10.0               # level 60 rating per 1% (0.1% of output per point)


def _budget_share(slot: float) -> float:
    """The G-1 C budget as a share of output (0.020 on a minor slot, 0.036 on the staff)."""
    return HARD_MODE_EFFECT_BUDGET * 0.3 * FULL_POINTS_71 * slot * 0.001


def _shape_words(name: str | None) -> tuple:
    return () if name is None else tuple(name.replace(" (Solo)", "").replace(" (Any)", "").split("/"))


def _table_rows(text: str, title: str) -> dict:
    """{item name: (type, slot, stats)} of the first table after `title` in `text` (bold or plain names; a trailing
    "(entry)" dropped)."""
    lines = text.split(title, 1)[1].splitlines()
    start = next(i for i, line in enumerate(lines) if line.startswith("|"))
    rows = {}
    for line in lines[start:]:
        if not line.startswith("|"):
            break
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 5 or cells[0] in ("Item", "---"):
            continue
        name = re.sub(r"\s*\(\d+\)$", "", cells[0].strip("*"))
        rows[name] = (cells[1], cells[2], tuple(s.strip() for s in cells[3].split(",")))
    return rows


def _own_minted_entries() -> set:
    """The entries item_ids.lock holds for DOC_LIST's keys (none before the write run)."""
    return {int(f[0]) for f in (line.split() for line in ITEM_LOCK.read_text().splitlines())
            if len(f) > 1 and f[0].isdigit() and f[1] in DOC_LIST}


def _quest_reward_alters() -> set:
    return {int(line.split()[0]) for line in QUEST_REWARDS_LOCK.read_text().splitlines()
            if line[:1].isdigit()}


class MaraudonHardModeItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in HM_SLICE}
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in DOC_LIST}
        cls.others = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] not in DOC_LIST}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs if int(r["SpellId"]) in HM_SLICE}
        cls.creatures = registry.load_class_file(
            CREATURES_FILE, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
            existing_creature_rows=id_blocks._AnyRows(),
            creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id)["Description_Lang_enUS"]

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    def _effect(self, spell_id: int, index: int = 1) -> dict:
        return self.spells[spell_id][f"effect{index}"]

    def _amount(self, spell_id: int, index: int = 1) -> int:
        return self._effect(spell_id, index)["base_points"] + 1

    def _decl_effect(self, spell_id: int, n: int = 1):
        return self.spells[spell_id]["_spell"].effects[n - 1]

    def _effects(self, spell_id: int) -> list:
        return [e for e in self.spells[spell_id]["_spell"].effects if e is not None]

    # --- the list ------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(DOC_LIST))
        all_hm = {e["id"] for e in self.reg.item_declarations if e["id"].startswith("mara_hm_")}
        self.assertEqual(all_hm, set(DOC_LIST))                 # exactly the five
        for key, decl in self.decls.items():
            self.assertEqual(decl.name, DOC_LIST[key][0], key)
            self.assertEqual(decl.ladder.name, "vanilla_hard_mode", key)
            self.assertIsNone(decl.base, key)                   # all new, the Blade too (G2 A)
            self.assertEqual(decl.like, DONORS[key], key)       # a stock look
            self.assertIsNot(decl.unique_equip, False, key)     # unique-equipped (automatic for an effect item)
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # Bind on Pickup
            self.assertNotIn("Flags", dict(decl.columns), key)  # HM-Q4: the stock Blade's Flags 64 not copied

    def test_doc_stats(self):
        for key, (*_, primary, secondaries) in DOC_LIST.items():
            decl = self.decls[key]
            self.assertEqual(_shape_words(decl.primary), () if primary is None else (primary,), key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(secondaries), key)
            if primary is None:
                self.assertEqual(decl.primary_share, 0, key)

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set MARAUDON_GEAR_DOCS_DIR)")
    def test_the_doc_table(self):
        """The copied table above equals the hub's hard mode rows (names and stats)."""
        rows = _table_rows(DOC.read_text(), HM_TITLE)
        want = {name: tuple(([primary] if primary else []) + list(secondaries))
                for name, _, _, _, primary, secondaries in DOC_LIST.values()}
        self.assertEqual({name: row[2] for name, row in rows.items()}, want)

    @unittest.skipUnless(TRACKER.is_file(), "docs/ is not in this checkout (set MARAUDON_GEAR_DOCS_DIR)")
    def test_the_tracker_agrees(self):
        """dungeon-loot-vanilla.md's Maraudon hard mode table names the hub's five with the same type, slot and
        stats (the effect texts differ in wording)."""
        rows = _table_rows(TRACKER.read_text().split("### Maraudon", 1)[1], TRACKER_TITLE)
        self.assertEqual(set(rows), {name for name, *_ in DOC_LIST.values()})
        if DOC.is_file():
            self.assertEqual(rows, _table_rows(DOC.read_text(), HM_TITLE))

    def test_type_and_slot_follow_the_look(self):
        # like= copies class, subclass and InventoryType: every look donor is of the doc's type and slot, but for the
        # declared slot override (Mother's Grief: a main hand fist worn as a one-hand).
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for key, (_, item_class, subclass, inventory_type, _, _) in DOC_LIST.items():
            donor = rows[self.decls[key].like]
            self.assertEqual((int(donor["class"]), int(donor["subclass"])), (item_class, subclass), key)
            slot = dict(self.decls[key].columns).get("InventoryType", int(donor["InventoryType"]))
            self.assertEqual(slot, inventory_type, key)
            if key in SLOT_OVERRIDES:
                self.assertNotEqual(int(donor["InventoryType"]), SLOT_OVERRIDES[key], key)   # a real override
        self.assertEqual(str(rows[STOCK_BLADE]["name"]), "Blade of Eternal Darkness")

    def test_look_donors_are_free(self):
        """HANDOFF section 3.4: one look per item; never another declaration's base or look (every file of
        source/items; the Blade's own 17780 excepted, G2 A: the Stockade's Blade Left in the Dark wears it too, a look
        twin G20 keeps), a quest reward alter, one of this stage's 34 stock entries or the stock twin 17733, or one of
        the two BWL ids on the T2 donor checklist."""
        donors = set(DONORS.values())
        self.assertEqual(len(donors), len(DONORS))
        free = donors - {STOCK_BLADE}
        taken = {entry for d in self.others.values() for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(free & taken, "a donor another declaration looks like or owns")
        self.assertNotIn(STOCK_BLADE, {d.base for d in self.others.values()}, "the stock Blade is no alter (G2 A)")
        self.assertFalse(donors & _quest_reward_alters(), "a donor a quest reward alters")
        stage_stock = {d.base for key, d in self.others.items() if key.startswith("mara_") and d.base is not None}
        self.assertFalse(free & (stage_stock | {STOCK_BLADE, STOCK_TWIN}), "a donor of the stage's stock entries")
        self.assertFalse(donors & BWL_T2_DONORS, "a BWL id on the T2 donor checklist")

    @unittest.skipUnless(all(p.is_file() for p in UNBUILT_DOCS),
                         "docs/ is not in this checkout (set MARAUDON_GEAR_DOCS_DIR)")
    def test_look_donors_are_no_unbuilt_designs_item(self):
        """HANDOFF section 3.4 rule b: no donor is an item an unbuilt design keeps or uses as a donor (by name or
        entry)."""
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for path in UNBUILT_DOCS:
            text = path.read_text()
            for key, donor in DONORS.items():
                self.assertNotIn(str(rows[donor]["name"]), text, f"{key}: {path.name}")
                self.assertNotRegex(text, rf"\b{donor}\b", f"{key}: {path.name}")

    def test_names_are_free(self):
        """No other item carries the four new names; the Blade's name only the stock 17780 (G2 A). After the write run
        the pending SQL holds our own rows: the entries the lock mints for DOC_LIST are left out."""
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        own = _own_minted_entries()
        carriers = {}
        for entry, row in rows.items():
            if int(entry) not in own:
                carriers.setdefault(str(row.get("name", "")), set()).add(int(entry))
        for key, (name, *_) in DOC_LIST.items():
            want = {STOCK_BLADE} if key == "mara_hm_blade_of_eternal_darkness" else set()
            self.assertEqual(carriers.get(name, set()), want, name)

    def test_declared_multipliers_and_sockets(self):
        declared = {k: (d.budget_mult, d.extra_dps) for k, d in self.decls.items()
                    if d.budget_mult is not None or d.extra_dps is not None}
        self.assertEqual(declared, MULTIPLIERS)
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows: every doc stat has at least one point on every tier."""
        assert_shape_stats_on_every_tier(self, self.decls)

    # --- the effects ---------------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservation(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("maraudon_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(RESERVATION))
        self.assertFalse(set(DECLARED) & set(FX_SLICE))
        self.assertEqual([int(c["entry"]) for c in self.creatures.creature_templates], [KHAN, FLOWER])
        self.assertEqual(self.creatures.spells, [])
        self.assertEqual(id_blocks.out_of_reservation("maraudon_items", {"creature": {KHAN, FLOWER}}), [])

    def test_the_helpers_are_looks(self):
        """301381 and 301382: looks only (the Stratholme helper's columns), no script, no loot, no damage."""
        rows = {int(c["entry"]): c for c in self.creatures.creature_templates}
        self.assertEqual((rows[KHAN]["name"], rows[KHAN]["type"]), ("Spectral Khan", 7))
        self.assertEqual((rows[FLOWER]["name"], rows[FLOWER]["type"]), ("Zaetar's Bloom", 10))
        for entry, row in rows.items():
            self.assertEqual((row["lootid"], row["ScriptName"], row["AIName"], row["DamageModifier"]), (0, "", "", 0.0),
                             entry)
            self.assertTrue(int(row["unit_flags"]) & 0x2, entry)            # NON_ATTACKABLE
            self.assertTrue(int(row["unit_flags"]) & 0x02000000, entry)     # NOT_SELECTABLE
        models = {int(m["CreatureID"]): int(m["CreatureDisplayID"]) for m in self.creatures.creature_template_models}
        self.assertEqual(models, {KHAN: 12371, FLOWER: 24890})

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_BLADE_OF_ETERNAL_DARKNESS": BLADE, "SPELL_ENGULFING_SHADOWS": SHADOWS,
            "SPELL_ENGULFING_SHADOWS_MANA": SHADOWS_MANA, "SPELL_CHAIN_OF_THE_FIRST_KHANS": CHAIN,
            "SPELL_CALL_OF_THE_FIRST_KHANS": CALL, "SPELL_CHARGE_OF_THE_FIRST_KHAN": CHARGE,
            "SPELL_BOND_OF_STONE": BOND, "SPELL_SHATTERED_BOND": BURST, "SPELL_ZAETARS_LAST_BREATH": ZAETAR,
            "SPELL_ZAETARS_BLOOM": KEEPER, "SPELL_ZAETARS_BLOOM_HEAL": BLOOM, "SPELL_MOTHERS_GRIEF": GRIEF_EQUIP,
            "SPELL_GRIEF": GRIEF, "NPC_SPECTRAL_KHAN": KHAN, "NPC_ZAETARS_BLOOM": FLOWER,
        })
        self.assertIn(f"kSpellsHardModeDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        common = COMMON.read_text()
        self.assertIn(f"kSpellsMaraudonItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", common)
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", common)
        self.assertIn(f"kCreaturesHardModeEffects{{ {KHAN}, {FLOWER} }}", common)
        self.assertIn('#include "MaraudonItemsCommon.h"', self.header)     # the shared rules, not a copy
        for copied in ("struct CastStamp", "constexpr bool TakeRoll(", "struct PayoutTarget", "struct AllyTarget",
                       "struct HelpfulCast"):
            self.assertNotIn(copied, self.header, copied)
        # the one engine glue header: no file-static copies of its helpers
        self.assertIn('#include "MaraudonItemsEngine.h"', self.source)
        for glue in ("static PayoutTarget StateOf(", "static AllyTarget AllyOf(", "static ProcCast CastOf(",
                     "static CastStamp StampOf(", "static uint64 NowMs("):
            self.assertNotIn(glue, self.source, glue)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            BLADE: "Blade of Eternal Darkness", SHADOWS: "Engulfing Shadows", SHADOWS_MANA: "Engulfing Shadows",
            CHAIN: "Chain of the First Khans", CALL: "Call of the First Khans", CHARGE: "Charge of the First Khan",
            BOND: "Bond of Stone", BURST: "Shattered Bond", ZAETAR: "Zaetar's Last Breath", KEEPER: "Zaetar's Bloom",
            BLOOM: "Zaetar's Bloom", GRIEF_EQUIP: "Mother's Grief", GRIEF: "Grief",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in HM_SLICE}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_mara_item_") for name in registered))
        self.assertIn("void AddSC_maraudon_hard_mode_items()", self.source)
        # no FX script name is reused here
        fx_names = {r["ScriptName"] for r in self.reg.spell_script_names if int(r["spell_id"]) in FX_SLICE}
        self.assertFalse(fx_names & registered)

    def test_items_carry_their_spell(self):
        for key, (spell_id, trigger, scale) in ITEM_SPELLS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            item_spell = decl.spells[0]
            self.assertEqual((item_spell.spell_id, item_spell.trigger, item_spell.scale), (spell_id, trigger, scale),
                             key)
            self.assertEqual(item_spell.cooldown, -1, key)  # the spell's own cooldown

    def test_damage_and_heal_come_from_potency(self):
        """G8 A: the strike, the charge and the burst a flat amount per item level (base potency only, rebase exempt,
        no spell power or attack power); the bloom's heal on spell power potency (heal kind)."""
        for spell_id, potency in ((SHADOWS, 455.0), (CHARGE, 295.0), (BURST, 10.0)):
            effect = self._decl_effect(spell_id)
            self.assertEqual((effect.potency_kind, effect.base_potency, effect.sp_potency or 0, effect.ap_potency or 0),
                             ("direct", potency, 0, 0), spell_id)
            self.assertTrue(effect.rebase_exempt, spell_id)
            self.assertTrue(self._effect(spell_id).get("_potency"), spell_id)
        heal = self._decl_effect(BLOOM)
        self.assertEqual((heal.potency_kind, heal.sp_potency, heal.ap_potency or 0, heal.base_potency or 0,
                          heal.time_basis_ms), ("heal", 6.0, 0, 0, 2000))
        # no other damage or heal
        for spell_id in DECLARED:
            if spell_id not in (SHADOWS, CHARGE, BURST, BLOOM):
                for effect in self._effects(spell_id):
                    self.assertNotIn(int(effect.type), (SCHOOL_DAMAGE, HEAL), spell_id)
        # the schools and the defense types: Shadow and Nature magic, the Khan's a melee class hit (HM-Q6)
        self.assertEqual({spell_id: int(self._raw(spell_id)["DefenseType"]) for spell_id in (SHADOWS, CHARGE, BURST)},
                         {SHADOWS: DEFENSE_MAGIC, CHARGE: DEFENSE_MELEE, BURST: DEFENSE_MAGIC})

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in (SHADOWS, CALL, CHARGE, BURST):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & ALWAYS_HIT, spell_id)
        # no proc row takes triggered spells (a triggered hit or heal rolls nothing)
        for spell_id, row in self.procs.items():
            self.assertFalse(int(row["AttributesMask"]) & 0x2, spell_id)

    def test_triggered_spells_have_a_range(self):
        for spell_id in (SHADOWS, SHADOWS_MANA, CALL, CHARGE, BLOOM):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)   # at another unit or spot
        for spell_id in (BLADE, CHAIN, BOND, BURST, ZAETAR, KEEPER, GRIEF_EQUIP, GRIEF):
            self.assertEqual(self.spells[spell_id]["range_yards"], RANGE_SELF, spell_id)   # on or around the wearer

    def test_tooltips(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw.get("Description_Lang_enUS", ""), spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
        self.assertIn("Your damaging spells have a chance to strike the target for", self._description(BLADE))
        self.assertIn("Shadow damage and restore $s2 mana to you.", self._description(BLADE))
        self.assertIn("Your attacks and damaging spells have a chance to call a spectral Khan who charges the target",
                      self._description(CHAIN))
        self.assertTrue(self._description(BOND).startswith("Reduces damage taken by $s1% for $d. Each hit you take "
                                                           "meanwhile, up to $s2, adds"))
        self.assertIn("within $218977a1 yd when the bond ends", self._description(BOND))
        self.assertIn("Your helpful spells have a chance to leave a bloom at the target", self._description(ZAETAR))
        self.assertIn("every $218979t1 sec for $218979d", self._description(ZAETAR))
        self.assertIn("increasing your haste rating by $218982s1, up to 5 stacks", self._description(GRIEF_EQUIP))
        self.assertIn("when you stop attacking for $218982d", self._description(GRIEF_EQUIP))
        self.assertEqual(self._raw(GRIEF)["AuraDescription_Lang_enUS"], "Haste rating increased by $s1.")
        # typed numbers never, except the caps (a MaxTargets or CumulativeAura column has no token)
        for spell_id in DECLARED:
            self.assertNotRegex(self._raw(spell_id).get("Description_Lang_enUS", ""), r"(?<![$\w.])\d+(?: sec| yd|%)",
                                spell_id)

    def test_proc_rows(self):
        self.assertEqual(set(self.procs), {BLADE, CHAIN, BOND, ZAETAR, GRIEF_EQUIP})
        want = {
            BLADE: (0x11000, 0x1, 0x2, 0x3, 15.0, 15000),           # landed harmful spells with damage (U12)
            CHAIN: (0x11154, 0x1, 0x2, 0x3, 20.0, 10000),           # landed attacks and harmful spells
            BOND: (0x222A8, 0x1, 0x0, 0x3, 100.0, 0),               # TAKEN hits, no phase mask (HANDOFF 4.3)
            ZAETAR: (0x4400, 0x6, 0x2, 0x3, 20.0, 10000),           # landed helpful spells (G5 A)
            GRIEF_EQUIP: (0x14, 0x1, 0x2, 0x3, 100.0, 0),           # landed melee swings and abilities (G17 A)
        }
        for spell_id, row in self.procs.items():
            got = (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["Chance"],
                   row["Cooldown"])
            self.assertEqual(got, want[spell_id], spell_id)
            self.assertEqual((row["SpellFamilyName"], row["Charges"], row["ProcsPerMinute"]), (0, 0, 0.0), spell_id)
            # the Spell.dbc columns say the same
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (want[spell_id][0], int(want[spell_id][4])), spell_id)

    def test_proc_rows_pass_the_spell_proc_lint(self):
        # generate's spell lints run only on the full path (not under --only items).
        from lib import lint  # noqa: PLC0415
        mine = [r for r in self.reg.spell_procs if int(r["SpellId"]) in HM_SLICE]
        self.assertEqual(len(mine), 5)
        self.assertEqual(lint.check_spell_proc_rows(mine, {}, allow={}), [])

    # --- the items -----------------------------------------------------------------------------------------------

    def test_blade_of_eternal_darkness(self):
        """G2 A: Engulfing Shadows rebuilt. One proc, two effects: the strike on the enemy and the mana (the Equip's
        effect 2 amount) on the wearer; the filters first, then the cast's one roll."""
        self.assertTrue(int(self.spells[BLADE]["attributes"]) & PASSIVE)
        strike, mana = self._effect(BLADE, 1), self._effect(BLADE, 2)
        self.assertEqual((strike["apply_aura"], strike["trigger_spell"]), (PROC_TRIGGER_SPELL, SHADOWS))
        self.assertEqual((mana["apply_aura"], mana["trigger_spell"], self._amount(BLADE, 2)),
                         (PROC_TRIGGER_SPELL_WITH_VALUE, SHADOWS_MANA, 200))
        self.assertEqual((self._effect(SHADOWS)["type"], self._effect(SHADOWS)["implicit_target_a"]),
                         (SCHOOL_DAMAGE, TARGET_UNIT_TARGET_ENEMY))
        energize = self._effect(SHADOWS_MANA)
        self.assertEqual((energize["type"], energize["misc_value"], energize["implicit_target_a"]),
                         (ENERGIZE, 0, TARGET_UNIT_CASTER))
        check = self._script("spell_mara_item_blade_of_eternal_darkness")
        for rule in ("EnemyHitRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),",
                     "StateOf(wearer, eventInfo.GetActionTarget())", "DoCheckProc"):
            self.assertIn(rule, check)
        rule = self.header.split("constexpr bool EnemyHitRolls(", 1)[1].split("\n    }\n", 1)[0]
        for part in ("WearersOwnCast(cast)", "PayoutReaches(victim)", "TakeRoll(rolled, now)"):
            self.assertIn(part, rule)
        self.assertLess(rule.index("PayoutReaches"), rule.index("TakeRoll"))   # filters first (RKG-R m2)

    def test_chain_of_the_first_khans(self):
        """G6 A: the call on the enemy; the Khan (a look) runs a path and the hit lands from the wearer's event queue
        on arrival (at once with no full path), rechecked then (build LESSONS K1)."""
        self.assertTrue(int(self.spells[CHAIN]["attributes"]) & PASSIVE)
        trigger = self._effect(CHAIN)
        self.assertEqual((trigger["apply_aura"], trigger["trigger_spell"]), (PROC_TRIGGER_SPELL, CALL))
        self.assertEqual((self._effect(CALL)["type"], self._effect(CALL)["implicit_target_a"]),
                         (DUMMY_EFFECT, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual((self._effect(CHARGE)["type"], self._effect(CHARGE)["implicit_target_a"]),
                         (SCHOOL_DAMAGE, TARGET_UNIT_TARGET_ENEMY))
        self.assertIn("EnemyHitRolls(_rolled,", self._script("spell_mara_item_chain_of_the_first_khans"))
        call = self._script("spell_mara_item_call_of_the_first_khans")
        for rule in ("SummonCreature(NPC_SPECTRAL_KHAN,", "TEMPSUMMON_TIMED_DESPAWN", "PathGenerator path(khan)",
                     "KhanHasPath(built, path.GetPathType())", "MoveCharge(path, kKhanSpeed)",
                     "KhanArrivalMs(length, kKhanSpeed, hasPath, kKhanMaxTravelMs)",
                     "wearer->m_Events.AddEventAtOffset(",
                     "ObjectAccessor::GetUnit(*wearer, enemyGuid)", "KhanLands(StillThere(wearer, place),",
                     "TierSpell(GetSpellInfo(), SPELL_CHARGE_OF_THE_FIRST_KHAN)"):
            self.assertIn(rule, call)

    def test_bond_of_stone_use_is_positive_and_bots_press_it(self):
        """HANDOFF 4.3: a self Use, off the GCD, positive with an APPLY_AURA effect (SpellInfo::_IsPositiveEffect: no
        AURA_IS_DEBUFF; MOD_DAMAGE_PERCENT_TAKEN is positive with a negative amount; the DUMMY aura is positive), so
        UseTrinketAction presses it; 2 min, 8 sec, -20% from every school, the cap 10 (G24 A) the same on every tier."""
        bond = self.spells[BOND]
        self.assertFalse(int(bond.get("attributes") or 0) & (AURA_IS_DEBUFF | PASSIVE))
        cut, cap = self._effect(BOND, 1), self._effect(BOND, 2)
        self.assertEqual((cut["type"], cut["apply_aura"], self._amount(BOND, 1), cut["misc_value"],
                          cut["implicit_target_a"]),
                         (APPLY_AURA, MOD_DAMAGE_PERCENT_TAKEN, -20, 127, TARGET_UNIT_CASTER))
        self.assertEqual((cap["type"], cap["apply_aura"], self._amount(BOND, 2), cap["implicit_target_a"]),
                         (APPLY_AURA, AURA_DUMMY, 10, TARGET_UNIT_CASTER))
        self.assertEqual(len(self._effects(BOND)), 2)
        raw = self._raw(BOND)
        self.assertEqual((raw["StartRecoveryTime"], raw["StartRecoveryCategory"], bond["cooldown_ms"],
                          bond["duration_ms"]), (0, 0, 120000, 8000))
        self.assertFalse(int(raw.get("DispelType") or bond.get("dispel") or 0))   # an enemy cannot purge it
        script = self._script("spell_mara_item_bond_of_stone")
        for rule in ("BondCountsHit(GetTarget()->IsAlive(), eventInfo.GetHitMask())",
                     "NextBondCount(_hits, aurEff->GetAmount())", "EFFECT_1, SPELL_AURA_DUMMY", "AfterEffectRemove",
                     "wearer->m_Events.AddEventAtOffset(", "BurstFires(hits, StillThere(wearer, place))",
                     "CastCustomSpell(wearer, burstId, nullptr, &hits, nullptr, true)",
                     "TierSpell(GetSpellInfo(), SPELL_SHATTERED_BOND)"):
            self.assertIn(rule, script)
        # the burst is never cast inside the removal (build LESSONS K1): only from the event queue
        remove = script.split("void HandleRemove", 1)[1].split("void Register", 1)[0]
        self.assertEqual(remove.count("CastCustomSpell"), 1)
        self.assertLess(remove.index("AddEventAtOffset"), remove.index("CastCustomSpell"))

    def test_shattered_bond(self):
        """The burst: Nature, up to 5 enemies within 8 yd of the wearer, a hit's damage times the count its effect 2
        carries; it fires after a death too (ALLOW_CAST_WHILE_DEAD)."""
        burst = self.spells[BURST]
        self.assertTrue(int(burst["attributes"]) & ALLOW_CAST_WHILE_DEAD)
        hit, count = self._effect(BURST, 1), self._effect(BURST, 2)
        self.assertEqual((hit["type"], hit["implicit_target_a"], hit["implicit_target_b"]),
                         (SCHOOL_DAMAGE, TARGET_SRC_CASTER, TARGET_UNIT_SRC_AREA_ENEMY))
        self.assertEqual(self._decl_effect(BURST, 1).radius_yards, 8.0)
        self.assertEqual(int(self._raw(BURST)["MaxTargets"]), 5)
        self.assertEqual((count["type"], count["implicit_target_a"]), (DUMMY_EFFECT, TARGET_UNIT_CASTER))
        script = self._script("spell_mara_item_shattered_bond")
        for rule in ("PayoutReaches(StateOf(wearer, unit))", "KeepNearest(targets, *wearer,",
                     "EFFECT_0, TARGET_UNIT_SRC_AREA_ENEMY", "OnEffectLaunch", "EFFECT_1, SPELL_EFFECT_DUMMY",
                     "SetHitDamage(BurstDamage(GetHitDamage(), _hits))"):
            self.assertIn(rule, script)
        self.assertNotIn("EFFECT_1, TARGET_UNIT_SRC_AREA_ENEMY", script)   # effect 2 is on the wearer

    def test_zaetars_last_breath(self):
        """G5 A: "your helpful spells"; the keeper on the wearer holds one bloom (a new proc moves it); each tick the
        wearer casts the heal at the spot: up to 5 allies within 6 yd in sight of the spot."""
        self.assertTrue(int(self.spells[ZAETAR]["attributes"]) & PASSIVE)
        trigger = self._effect(ZAETAR)
        self.assertEqual((trigger["apply_aura"], trigger["trigger_spell"]), (PROC_TRIGGER_SPELL, KEEPER))
        keeper = self._effect(KEEPER)
        self.assertEqual((self.spells[KEEPER]["duration_ms"], keeper["apply_aura"], keeper["amplitude"],
                          keeper["implicit_target_a"]), (6000, PERIODIC_DUMMY, 2000, TARGET_UNIT_CASTER))
        heal = self._effect(BLOOM)
        self.assertEqual((heal["type"], heal["implicit_target_a"], heal["implicit_target_b"]),
                         (HEAL, TARGET_DEST_DEST, TARGET_UNIT_DEST_AREA_ALLY))
        self.assertEqual(self._decl_effect(BLOOM).radius_yards, 6.0)
        self.assertEqual(int(self._raw(BLOOM)["MaxTargets"]), 5)
        self.assertTrue(int(self._raw(BLOOM)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT)   # the script checks the spot
        check = self._script("spell_mara_item_zaetars_last_breath")
        for rule in ("BloomRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),",
                     "AllyOf(wearer, eventInfo.GetActionTarget())", "PreventDefaultAction()",
                     "GetScript<spell_mara_item_zaetars_bloom>(kBloomScript)", "script->Plant(ally)"):
            self.assertIn(rule, check)
        rule = self.header.split("constexpr bool BloomRolls(", 1)[1].split("\n    }\n", 1)[0]
        for part in ("IsHelpfulCast(helpful)", "AllyReaches(ally)", "TakeRoll(rolled, now)"):
            self.assertIn(part, rule)
        self.assertLess(rule.index("AllyReaches"), rule.index("TakeRoll"))
        bloom = self._script("spell_mara_item_zaetars_bloom")
        for rule in ("DespawnOrUnsummon()", "PlantBloom(_plot, PlaceOf(wearer))",
                     "SummonCreature(NPC_ZAETARS_BLOOM,", "BloomTicks(_plot, wearer->IsInWorld(), PlaceOf(wearer))",
                     "TierSpell(GetSpellInfo(), SPELL_ZAETARS_BLOOM_HEAL)"):
            self.assertIn(rule, bloom)
        tick = self._script("spell_mara_item_zaetars_bloom_heal")
        for rule in ("BloomHealHolds(AllyOf(wearer, unit),", "unit->IsWithinLOS(spot->GetPositionX(),",
                     "KeepNearest(targets, *spot, GetSpellInfo()->MaxAffectedTargets)",
                     "EFFECT_0, TARGET_UNIT_DEST_AREA_ALLY"):
            self.assertIn(rule, tick)

    def test_mothers_grief(self):
        """G17 A: every landed melee hit, one stack per cast, up to 5, each refreshing the 4 sec."""
        self.assertTrue(int(self.spells[GRIEF_EQUIP]["attributes"]) & PASSIVE)
        trigger = self._effect(GRIEF_EQUIP)
        self.assertEqual((trigger["apply_aura"], trigger["trigger_spell"]), (PROC_TRIGGER_SPELL, GRIEF))
        grief = self.spells[GRIEF]
        haste = self._effect(GRIEF)
        self.assertEqual((grief["duration_ms"], haste["apply_aura"], self._amount(GRIEF), haste["implicit_target_a"]),
                         (4000, MOD_RATING, 4, TARGET_UNIT_CASTER))
        self.assertEqual(int(self._raw(GRIEF)["CumulativeAura"]), 5)
        self.assertFalse(int(grief.get("attributes") or 0) & (AURA_IS_DEBUFF | PASSIVE))   # a visible buff
        self.assertIn("GriefRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(GetTarget(), eventInfo))",
                      self._script("spell_mara_item_mothers_grief"))

    def test_the_haunting_mark_skip(self):
        """HM-Q6: the Khan's charge is a direct melee class hit; IsItemSpell names it (and every tier copy) for INT's
        skip in haunted_set_bonuses.cpp."""
        rule = self.header.split("constexpr bool IsItemSpell(", 1)[1].split("\n    }\n", 1)[0]
        for part in ("IsDeclared(spellId)", "ItemSpellCopies::kCopies", "IsDeclared(copy.base)"):
            self.assertIn(part, rule)

    # --- the tiers -----------------------------------------------------------------------------------------------

    def test_scaled_tiers(self):
        """The five families: the potencies grow on the primary ratio, the Blade's mana too (scale_amount), Grief's
        rating on the secondary curve; Bond's cut and cap, the radii, the durations and the cooldowns stay."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        families = {BLADE: [BLADE, SHADOWS, SHADOWS_MANA], CHAIN: [CHAIN, CALL, CHARGE], BOND: [BOND, BURST],
                    ZAETAR: [ZAETAR, KEEPER, BLOOM], GRIEF_EQUIP: [GRIEF_EQUIP, GRIEF]}
        for root, family in families.items():
            self.assertEqual(index.family(root), family, root)
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self.assertTrue(item_spell_copies.is_secondary_curve_rating(self._decl_effect(GRIEF)))
        # the hard mode ladder's ratios (the Dire Maul and Razorfen Downs tests', from the replayed itemization
        # tables), with Grief's rating a stack on each tier
        tiers = ((1.0545, 1.3667, 5, 211), (1.1091, 1.8444, 7, 222), (1.2545, 2.5111, 10, 251))
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, 1)}
        for ratio, rating_ratio, rating, mana in tiers:
            copies = {}
            for family in families.values():
                copies.update(item_spell_copies.build_copies(index, family, remap, ratio, "test", rating_ratio))
            self.assertAlmostEqual(copies[SHADOWS].effects[0].base_potency, 455.0 * ratio)
            self.assertEqual(copies[BLADE].effects[1].base_points + 1, mana, ratio)
            self.assertEqual(copies[BLADE].effects[0].trigger_spell, remap[SHADOWS])     # each tier its own strike
            self.assertEqual(copies[BLADE].effects[1].trigger_spell, remap[SHADOWS_MANA])
            self.assertAlmostEqual(copies[CHARGE].effects[0].base_potency, 295.0 * ratio)
            self.assertEqual(copies[CHAIN].effects[0].trigger_spell, remap[CALL])
            self.assertAlmostEqual(copies[BURST].effects[0].base_potency, 10.0 * ratio)
            self.assertEqual(copies[BURST].effects[0].radius_yards, 8.0, ratio)
            self.assertEqual([e.base_points + 1 for e in copies[BOND].effects if e], [-20, 10], ratio)
            self.assertEqual((copies[BOND].duration_ms, copies[BOND].cooldown_ms), (8000, 120000), ratio)
            self.assertAlmostEqual(copies[BLOOM].effects[0].sp_potency, 6.0 * ratio)
            self.assertEqual(copies[BLOOM].effects[0].radius_yards, 6.0, ratio)
            self.assertEqual(copies[KEEPER].duration_ms, 6000, ratio)
            self.assertEqual(copies[ZAETAR].effects[0].trigger_spell, remap[KEEPER])
            self.assertEqual(copies[GRIEF].effects[0].base_points + 1, rating, ratio)
            self.assertEqual(copies[GRIEF].duration_ms, 4000, ratio)
            self.assertEqual(copies[GRIEF_EQUIP].effects[0].trigger_spell, remap[GRIEF])

    # --- the sizing ----------------------------------------------------------------------------------------------

    def _value(self, spell_id: int) -> float:
        """The level 60 value of the spell's first effect (a heal at SIZING_SP spell power)."""
        from lib import potency  # noqa: PLC0415

        effect = self._decl_effect(spell_id)
        resolved = potency.resolve(potency.PotencyEffect(
            sp_potency=effect.sp_potency or 0, ap_potency=effect.ap_potency or 0, kind=effect.potency_kind,
            t_ms=effect.time_basis_ms or 1500, base_potency=effect.base_potency,
            rebase_exempt=bool(effect.rebase_exempt)), 60)
        return resolved.level60_value + resolved.sp_coefficient * SIZING_SP

    def _every(self, spell_id: int, attempts: float) -> float:
        row = self.procs[spell_id]
        return row["Cooldown"] / 1000 + 1 / (row["Chance"] / 100 * attempts)

    def test_hard_mode_sizing(self):
        """G-1 C: each effect worth HARD_MODE_EFFECT_BUDGET times the stat budget its 0.7 discount removed, within
        10% (module docstring, Sizing)."""
        self.assertEqual(HARD_MODE_EFFECT_BUDGET, 1.5)
        minor, staff = _budget_share(MINOR), _budget_share(STAFF)
        # the Blade: the strike plus the mana (a mana point worth a point of damage, HM-Q3) a proc
        blade = (self._value(SHADOWS) + self._amount(BLADE, 2)) / self._every(BLADE, SPELL_ATTEMPTS) / DPS
        # the Chain: the charge at the melee rate (HM-Q2; a caster's 2/3 casts a second give 0.79 of it)
        chain = self._value(CHARGE) / self._every(CHAIN, MELEE_ATTEMPTS) / DPS
        # Bond of Stone: the cut's share of a tank's damage taken plus the burst's share of its damage
        use_s = self.spells[BOND]["cooldown_ms"] / 1000
        cut = -self._amount(BOND, 1) / 100 * (self.spells[BOND]["duration_ms"] / 1000) / use_s
        burst = BOND_HITS * SIZED_ENEMIES * self._value(BURST) / use_s / TANK_DPS
        self.assertLessEqual(BOND_HITS, self._amount(BOND, 2))
        # Zaetar's Last Breath: 3 ticks on 3 allies a bloom
        ticks = self.spells[KEEPER]["duration_ms"] // self._effect(KEEPER)["amplitude"]
        self.assertEqual(ticks, 3)
        zaetar = ticks * SIZED_ALLIES * self._value(BLOOM) / self._every(ZAETAR, HELPFUL_ATTEMPTS) / HPS
        # Mother's Grief: 5 stacks held while the wearer hits (1.3 landed hits a second refresh the 4 sec)
        grief = int(self._raw(GRIEF)["CumulativeAura"]) * self._amount(GRIEF) / RATING_PER_PCT * 0.01
        for name, got, share in (("Blade of Eternal Darkness", blade, minor),
                                 ("Chain of the First Khans", chain, minor),
                                 ("Bond of Stone (the cut and the burst)", cut + burst, minor),
                                 ("Zaetar's Last Breath (3 ticks on 3)", zaetar, staff),
                                 ("Mother's Grief (5 stacks)", grief, minor)):
            self.assertLessEqual(abs(got / share - 1.0), SIZING_TOLERANCE, f"{name}: {got:.4f} against {share:.4f}")

    def test_round_visible_numbers(self):
        """Chances in multiples of 5, the cut a multiple of 5, the mana a multiple of 50; no potency below 3."""
        for row in self.procs.values():
            self.assertEqual(row["Chance"] % 5, 0, row["SpellId"])
        self.assertEqual(self._amount(BOND, 1) % 5, 0)
        self.assertEqual(self._amount(BLADE, 2) % 50, 0)
        for spell_id in DECLARED:
            for effect in self._effects(spell_id):
                for value in (effect.ap_potency, effect.sp_potency, effect.base_potency):
                    if value:
                        self.assertGreaterEqual(value, 3.0, spell_id)

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestIsItemSpell", "TestEnemyHitRolls", "TestKhanTravel", "TestBondOfStone",
                     "TestBloomRolls", "TestOneBloomPerWearer", "TestBloomHealHolds", "TestGriefRolls"):
            self.assertIn(f"    {name}();", text, name)


if __name__ == "__main__":
    unittest.main()
