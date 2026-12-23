"""
The Molten Core hard mode items (the Molten Core gear stage, HM; HANDOFF sections 20 and 22: Ragnaros's five
trinkets and the Hydraxian Waterlords' ten): source/items/molten_core_hard_mode.py, their effects in
source/items/molten_core_hard_mode_effects.py and the scripts in modules/mod-dungeon-bosses (src/MoltenCore/
hard_mode_items.cpp, MoltenCoreHardModeItemsLogic.h, FX's MoltenCoreItemsCommon.h and MoltenCoreItemsEngine.h).

Checks:
  - the list: the design's two hard mode tables (docs/dungeons/molten-core-rework.md; copied below because docs/ is
    not in every checkout: set MOLTEN_CORE_GEAR_DOCS_DIR to a docs/ root to compare them from a worktree; the test
    appends dungeons/ itself), all fifteen keys on the one-tier raid hard mode ladder, Bind on Pickup, not
    unique-equipped (G22), the doc's stats, the names free in item_template (our own minted entries excepted), the
    sockets, every shape stat on the tier;
  - the look donors: a stock item of the doc's type and slot, never another declaration's base or look, a quest reward
    alter, a crafted set's look, the two BWL ids on the T2 donor checklist, or an item an unbuilt design's doc names
    (skipped without docs/);
  - the effect spells sit in the `molten_core_items` reservation's hard mode slice, the C++ header names the same ids,
    every scripted_by() name is a script hard_mode_items.cpp registers, no file-static copy of FX's glue;
  - each item carries its one spell with the right trigger and no scale (one tier);
  - damage from base potency only (rebase exempt, G7), the tank's absorbs on base potency (rebase exempt), the heals
    and the healer's shield on spell power potency (not rebase exempt), every triggered spell has a range, every
    tooltip placeholder is expanded and no number is typed, payouts never proc, every proc aura has an explicit
    spell_proc row that passes the spell_proc lint (generate's spell lints do not run under --only items);
  - the three Uses are positive with an APPLY_AURA effect on the wearer (bots press them), off the GCD, 2 min;
  - the area payouts: around the enemy hit, the doc's radius, a cap, line of sight left to the script;
  - the sizing (the Zul'Gurub G-1 C method, HANDOFF section 22): each effect worth HARD_MODE_EFFECT_BUDGET (1.5) times
    the stat budget its 0.7 discount removed, within 10%.

Every check passes before and after the write run (RB-109): nothing reads a minted id or a lock's tail; the name check
leaves out the entries item_ids.lock mints for these keys.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_molten_core_hard_mode_items.py
"""

from __future__ import annotations

import glob
import os
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import RANGE_SELF  # noqa: E402
from lib.dsl.items import Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
HEADER = MODULE_DIR / "MoltenCoreHardModeItemsLogic.h"
COMMON = MODULE_DIR / "MoltenCoreItemsCommon.h"
SCRIPT = MODULE_DIR / "hard_mode_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "molten_core_hard_mode_items_test.cpp"
DOCS_DIR = Path(os.environ.get("MOLTEN_CORE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DUNGEONS_DIR = DOCS_DIR / "dungeons"
DOC = DUNGEONS_DIR / "molten-core-rework.md"
# the unbuilt designs whose named items no look may borrow (the list tests' set)
UNBUILT_DESIGN_GLOBS = ("molten-core-*.md", "raid-loot-t1.md", "raid-sets-t1.md", "t2-dragons-rework.md")
BWL_T2_DONORS = {19339, 19342}      # the T2 donor checklist's two BWL ids
EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "molten_core_hard_mode_effects.py"
ITEM_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
QUEST_REWARDS_LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
CRAFTED_SETS = TOOL_ROOT / "lib" / "crafting_sets_data.py"
# G-1 C: the one sizing constant, read from the effects module's source (importing it outside a registry load would
# declare its spells twice).
HARD_MODE_EFFECT_BUDGET = float(re.search(r"^HARD_MODE_EFFECT_BUDGET = ([0-9.]+)$", EFFECTS_FILE.read_text(),
                                          re.M).group(1))

(SPLIT, SPLIT_STRIKE, METEOR, METEOR_IMPACT, BRAND, RUNE, HEART, FLAME, MAGMA, LAVA_SHIELD, LAVA_BURN, BRANDS, SEARING,
 SIGNET, PURGING, TIDECARVER, CARVING_TIDE, SPLASH, EMBER, EMBER_SHARD, SCEPTER, WATER_BOLT, RISING, RISING_TIDE,
 PEARL, QUENCHED, BRACERS, SEVEN_EMBERS, EMBERS_SPENT, WRATH, WRATH_BURST, CAUTERIZING, CAUTERIZE) = range(224680,
                                                                                                         224713)
DECLARED = range(SPLIT, CAUTERIZE + 1)
HM_SLICE = range(224680, 224760)
LIST_SLICE = range(224600, 224680)
RESERVATION = range(224600, 224800)

APPLY_AURA = 6
TRIGGER_SPELL = 64
SCHOOL_DAMAGE = 2
HEAL = 10
AURA_DUMMY = 4
AURA_PERIODIC_DAMAGE = 3
AURA_PERIODIC_HEAL = 8
AURA_MOD_STAT = 29
AURA_PROC_TRIGGER_SPELL = 42
AURA_SCHOOL_ABSORB = 69
AURA_MOD_RATING = 189
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_UNIT_TARGET_ALLY = 21
TARGET_DEST_TARGET_ENEMY = 53
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
NO_AURA_CANCEL = 0x80000000
NO_REFLECTION = 0x00000080
IGNORE_LINE_OF_SIGHT = 0x00000004
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000
DEFENSE_MAGIC = 1
SCHOOL_MASK_ALL, SCHOOL_MASK_FIRE = 127, 4
CR_DODGE_MASK, CR_PROC_CHANCE_MASK = 1 << 2, 1 << 11

DOC_TITLES = ("**Hard mode: Ragnaros**", "**Hard mode: Hydraxian Waterlords**")
DOC_WORDS = {"CDH": "Cooldown Haste", "Proc": "Proc Chance"}
# molten-core-rework.md's two hard mode tables, copied: key -> (name, item_template class, subclass, InventoryType,
# the doc's primary (None on the Magma Heart, the ring and the neck), the doc's secondaries (Stamina left out)).
DOC_LIST = {
    "mchm_splitting_blow": ("Splitting Blow", 4, 0, 12, "Strength", ("Proc Chance",)),
    "mchm_living_meteor": ("Living Meteor", 4, 0, 12, "Agility", ("Mastery",)),
    "mchm_brand_of_the_seven_runes": ("Brand of the Seven Runes", 4, 0, 12, "Intellect",
                                      ("Cooldown Haste", "Proc Chance")),
    "mchm_heart_of_the_living_flame": ("Heart of the Living Flame", 4, 0, 12, "Intellect",
                                       ("Mastery", "Cooldown Haste")),
    "mchm_cooled_magma_heart": ("Cooled Magma Heart", 4, 0, 12, None, ("Parry", "Versatility")),
    "mchm_mantle_of_the_seven_brands": ("Mantle of the Seven Brands", 4, 1, 3, "Intellect",
                                        ("Cooldown Haste", "Proc Chance")),
    "mchm_purging_flame_signet": ("Purging Flame Signet", 4, 0, 11, None, ("Haste", "Cooldown Haste", "Proc Chance")),
    "mchm_tidecarver": ("Tidecarver", 2, 0, 13, "Strength", ("Dodge", "Versatility")),
    "mchm_frozen_ember": ("Frozen Ember", 2, 16, 25, "Agility", ("Cooldown Haste",)),
    "mchm_waterlords_scepter": ("Waterlord's Scepter", 2, 4, 21, "Intellect", ("Crit", "Proc Chance")),
    "mchm_mantle_of_the_rising_tide": ("Mantle of the Rising Tide", 4, 1, 16, "Intellect",
                                       ("Mastery", "Cooldown Haste")),
    "mchm_pearl_of_quenched_embers": ("Pearl of Quenched Embers", 4, 0, 2, None, ("Haste", "Proc Chance")),
    "mchm_bracers_of_the_seven_embers": ("Bracers of the Seven Embers", 4, 2, 9, "Agility", ("Dodge", "Mastery")),
    "mchm_wrath_of_the_firelord": ("Wrath of the Firelord", 4, 0, 12, "Intellect", ("Crit", "Versatility")),
    "mchm_cauterizing_ember": ("Cauterizing Ember", 4, 0, 12, "Spirit", ("Versatility",)),
}
RAGNAROS = ("mchm_splitting_blow", "mchm_living_meteor", "mchm_brand_of_the_seven_runes",
            "mchm_heart_of_the_living_flame", "mchm_cooled_magma_heart")
# key -> (sockets, bonus): the shoulders, the scepter (red) and the tank pieces (blue)
SOCKETS = {
    "mchm_mantle_of_the_seven_brands": ((Socket.RED,), 3267),        # +4 Haste
    "mchm_tidecarver": ((Socket.BLUE,), 2871),                       # +4 Dodge
    "mchm_waterlords_scepter": ((Socket.RED,), 2874),                # +4 Crit
    "mchm_mantle_of_the_rising_tide": ((Socket.RED,), 3267),         # +4 Haste
    "mchm_bracers_of_the_seven_embers": ((Socket.BLUE,), 2871),      # +4 Dodge
}
# key -> the look donor (verified live by test_type_and_slot_follow_the_look)
DONORS = {
    "mchm_splitting_blow": 19344,
    "mchm_living_meteor": 21891,
    "mchm_brand_of_the_seven_runes": 19340,
    "mchm_heart_of_the_living_flame": 19341,
    "mchm_cooled_magma_heart": 19345,
    "mchm_mantle_of_the_seven_brands": 25718,
    "mchm_purging_flame_signet": 22961,
    "mchm_tidecarver": 21392,
    "mchm_frozen_ember": 28258,
    "mchm_waterlords_scepter": 21398,
    "mchm_mantle_of_the_rising_tide": 21470,
    "mchm_pearl_of_quenched_embers": 22935,
    "mchm_bracers_of_the_seven_embers": 19113,
    "mchm_wrath_of_the_firelord": 20636,
    "mchm_cauterizing_ember": 19395,
}
# key -> (spell, trigger)
ITEM_SPELLS = {
    "mchm_splitting_blow": (SPLIT, SpellTrigger.ON_EQUIP),
    "mchm_living_meteor": (METEOR, SpellTrigger.ON_EQUIP),
    "mchm_brand_of_the_seven_runes": (BRAND, SpellTrigger.USE),
    "mchm_heart_of_the_living_flame": (HEART, SpellTrigger.USE),
    "mchm_cooled_magma_heart": (MAGMA, SpellTrigger.USE),
    "mchm_mantle_of_the_seven_brands": (BRANDS, SpellTrigger.ON_EQUIP),
    "mchm_purging_flame_signet": (SIGNET, SpellTrigger.ON_EQUIP),
    "mchm_tidecarver": (TIDECARVER, SpellTrigger.ON_EQUIP),
    "mchm_frozen_ember": (EMBER, SpellTrigger.ON_EQUIP),
    "mchm_waterlords_scepter": (SCEPTER, SpellTrigger.ON_EQUIP),
    "mchm_mantle_of_the_rising_tide": (RISING, SpellTrigger.ON_EQUIP),
    "mchm_pearl_of_quenched_embers": (PEARL, SpellTrigger.ON_EQUIP),
    "mchm_bracers_of_the_seven_embers": (BRACERS, SpellTrigger.ON_EQUIP),
    "mchm_wrath_of_the_firelord": (WRATH, SpellTrigger.ON_EQUIP),
    "mchm_cauterizing_ember": (CAUTERIZING, SpellTrigger.ON_EQUIP),
}
SCRIPTS = {
    (SPLIT, "spell_mc_item_hm_enemy_hit"), (METEOR, "spell_mc_item_hm_enemy_hit"),
    (WRATH, "spell_mc_item_hm_enemy_hit"), (SPLIT_STRIKE, "spell_mc_item_hm_area_payout"),
    (METEOR_IMPACT, "spell_mc_item_hm_area_payout"), (WRATH_BURST, "spell_mc_item_hm_area_payout"),
    (BRAND, "spell_mc_item_brand_of_the_seven_runes"), (HEART, "spell_mc_item_heart_of_the_living_flame"),
    (SIGNET, "spell_mc_item_purging_flame_signet"), (RISING, "spell_mc_item_mantle_of_the_rising_tide"),
    (QUENCHED, "spell_mc_item_one_hit_shield"), (BRACERS, "spell_mc_item_bracers_of_the_seven_embers"),
    (CAUTERIZING, "spell_mc_item_cauterizing_ember"), (CAUTERIZE, "spell_mc_item_cauterize"),
}
# The payouts: spells a proc, a Use or a script casts.
PAYOUTS = (SPLIT_STRIKE, METEOR_IMPACT, RUNE, FLAME, LAVA_SHIELD, LAVA_BURN, SEARING, PURGING, CARVING_TIDE, SPLASH,
           EMBER_SHARD, WATER_BOLT, RISING_TIDE, QUENCHED, SEVEN_EMBERS, EMBERS_SPENT, WRATH_BURST, CAUTERIZE)
# The damage payouts (the kit's payout_raw: never reflected, never miss) -> base potency.
DAMAGE = {SPLIT_STRIKE: 215.0, METEOR_IMPACT: 258.0, LAVA_BURN: 72.0, SEARING: 104.0, SPLASH: 66.0,
          EMBER_SHARD: 265.0, WATER_BOLT: 435.0, WRATH_BURST: 435.0}
# The area payouts: (radius, MaxTargets)
AREAS = {SPLIT_STRIKE: (8.0, 3), METEOR_IMPACT: (8.0, 5), WRATH_BURST: (6.0, 5)}
USES = (BRAND, HEART, MAGMA)

# The sizing (HANDOFF section 22): 0.3 x the item's full stat points at 81 Epic x 0.1% of output a point, times
# HARD_MODE_EFFECT_BUDGET; heals and absorbs valued at 1,160 spell power, level 60.
SIZING_SP = 1160.0
POINTS_MINOR = 48.0                 # the trinkets, the cloak, the wrist, the one-handers, the thrown (0.5625)
POINTS_SHOULDER = 63.0              # 0.75
POINTS_JEWELRY = 69.0               # the ring and the neck
DPS = 2700.0
TANK_DPS = DPS * 0.75               # Q19 A: a tank's damage
HPS = 4000.0
SIZING_TOLERANCE = 0.10
SPELL_ATTEMPTS = 2 / 3              # casts a second (damaging spells, heals)
MELEE_ATTEMPTS = 1.3                # landed melee or ranged attacks a second
CRIT_CHANCE = 0.25                  # Frozen Ember
LOW_ALLY_SHARE = 0.2                # heals on an ally below 35% (Cauterizing Ember)
TIDE_SWING_S = 1.0                  # Tidecarver: the next swing after the arming


def _effect_points(points: float) -> float:
    """The G-1 C budget in stat points: what the 0.7 discount removed, times 1.5."""
    return HARD_MODE_EFFECT_BUDGET * 0.3 * points


def _shape_words(name: str | None) -> tuple:
    if name is None:
        return ()
    return tuple(DOC_WORDS.get(word, word) for word in name.replace(" (Solo)", "").replace(" (Any)", "").split("/"))


def _table_rows(text: str, title: str) -> dict:
    """{item name: (type, slot, stats)} of the first table after `title` in `text` (bold or plain names)."""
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


class MoltenCoreHardModeItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in HM_SLICE}
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in DOC_LIST}
        cls.others = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] not in DOC_LIST}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs if int(r["SpellId"]) in HM_SLICE}
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id)["Description_Lang_enUS"]

    def _effect(self, spell_id: int, index: int = 1) -> dict:
        return self.spells[spell_id][f"effect{index}"]

    def _amount(self, spell_id: int, index: int = 1) -> int:
        return self._effect(spell_id, index)["base_points"] + 1

    def _decl_effect(self, spell_id: int, n: int = 1):
        return self.spells[spell_id]["_spell"].effects[n - 1]

    def _effects(self, spell_id: int) -> list:
        return [e for e in self.spells[spell_id]["_spell"].effects if e is not None]

    def _attributes(self, spell_id: int) -> int:
        return int(self.spells[spell_id].get("attributes") or 0)

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    # --- the list ------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(DOC_LIST))
        all_hm = {e["id"] for e in self.reg.item_declarations if e["id"].startswith("mchm_")}
        self.assertEqual(all_hm, set(DOC_LIST))                 # exactly the fifteen
        self.assertEqual(len([k for k in DOC_LIST if k in RAGNAROS]), 5)
        self.assertEqual(len([k for k in DOC_LIST if k not in RAGNAROS]), 10)
        for key, decl in self.decls.items():
            self.assertEqual(decl.name, DOC_LIST[key][0], key)
            self.assertEqual(decl.ladder.name, "raid_t1_hard_mode", key)
            self.assertIsNone(decl.base, key)                   # all new
            self.assertEqual(decl.like, DONORS[key], key)       # a stock look
            self.assertIs(decl.unique_equip, False, key)        # G22: no limit category
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # Bind on Pickup
            self.assertNotIn("InventoryType", dict(decl.columns), key)   # the donor's slot

    def test_doc_stats(self):
        for key, (*_, primary, secondaries) in DOC_LIST.items():
            decl = self.decls[key]
            self.assertEqual(_shape_words(decl.primary), () if primary is None else (primary,), key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(secondaries), key)
            if primary is None:
                self.assertEqual(decl.primary_share, 0, key)

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set MOLTEN_CORE_GEAR_DOCS_DIR)")
    def test_the_doc_tables(self):
        """The copied list above equals the design's two hard mode tables (names and stats)."""
        text = DOC.read_text()
        rows = {}
        for title in DOC_TITLES:
            rows.update(_table_rows(text, title))
        want = {name: tuple(([primary] if primary else []) + list(secondaries))
                for name, _, _, _, primary, secondaries in DOC_LIST.values()}
        self.assertEqual({name: row[2] for name, row in rows.items()}, want)
        ragnaros = _table_rows(text, DOC_TITLES[0])
        self.assertEqual(set(ragnaros), {DOC_LIST[key][0] for key in RAGNAROS})

    def test_type_and_slot_follow_the_look(self):
        # like= copies class, subclass and InventoryType: every look donor is of the doc's type and slot.
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for key, (_, item_class, subclass, inventory_type, _, _) in DOC_LIST.items():
            donor = rows[self.decls[key].like]
            self.assertEqual((int(donor["class"]), int(donor["subclass"]), int(donor["InventoryType"])),
                             (item_class, subclass, inventory_type), key)

    def test_look_donors_are_free(self):
        """One look per item; never another declaration's base or look (every file of source/items: the lists and
        the tokens included), a quest reward alter, a crafted set's look, or one of the two BWL ids on the T2 donor
        checklist."""
        donors = set(DONORS.values())
        self.assertEqual(len(donors), len(DONORS))
        taken = {entry for d in self.others.values() for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(donors & taken, "a donor another declaration looks like or owns")
        self.assertFalse(donors & _quest_reward_alters(), "a donor a quest reward alters")
        self.assertFalse(donors & BWL_T2_DONORS, "a BWL id on the T2 donor checklist")
        crafted = CRAFTED_SETS.read_text(encoding="utf-8")
        for donor in donors:
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)

    def test_look_donors_are_no_unbuilt_designs_item(self):
        """No donor is an item an unbuilt design keeps or uses as a donor (by name or entry); skipped without
        docs/."""
        docs = [Path(p) for pattern in UNBUILT_DESIGN_GLOBS for p in glob.glob(str(DUNGEONS_DIR / pattern))]
        if len(docs) < len(UNBUILT_DESIGN_GLOBS):
            self.skipTest("docs/ is not in this checkout (set MOLTEN_CORE_GEAR_DOCS_DIR)")
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for path in docs:
            text = path.read_text(encoding="utf-8")
            for key, donor in DONORS.items():
                self.assertNotIn(str(rows[donor]["name"]).lower(), text.lower(), f"{key}: {path.name}")
                self.assertNotRegex(text, rf"\b{donor}\b", f"{key}: {path.name}")

    def test_names_are_free(self):
        """No other item carries the fifteen names. After the write run the pending SQL holds our own rows: the
        entries the lock mints for DOC_LIST are left out."""
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        own = _own_minted_entries()
        carriers = {}
        for entry, row in rows.items():
            if int(entry) not in own:
                carriers.setdefault(str(row.get("name", "")), set()).add(int(entry))
        for name, *_ in DOC_LIST.values():
            self.assertEqual(carriers.get(name, set()), set(), name)

    def test_no_multipliers_and_the_sockets(self):
        declared = {k: (d.budget_mult, d.extra_dps) for k, d in self.decls.items()
                    if d.budget_mult is not None or d.extra_dps is not None}
        self.assertEqual(declared, {
            "mchm_frozen_ember": (None, 0.0),           # the thrown keeps the baseline DPS
            "mchm_tidecarver": (0.6, None),             # HM_SOCKETED_THIN_MULT: a socketed one-hander with an effect
            "mchm_waterlords_scepter": (0.6, None),
        })
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows: every doc stat has at least one point on the tier."""
        assert_shape_stats_on_every_tier(self, self.decls)

    # --- the effects ---------------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservation(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("molten_core_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(RESERVATION))
        self.assertFalse(set(DECLARED) & set(LIST_SLICE))

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_SPLITTING_BLOW": SPLIT, "SPELL_SPLITTING_BLOW_STRIKE": SPLIT_STRIKE,
            "SPELL_LIVING_METEOR": METEOR, "SPELL_LIVING_METEOR_IMPACT": METEOR_IMPACT,
            "SPELL_BRAND_OF_THE_SEVEN_RUNES": BRAND, "SPELL_BURNING_RUNE": RUNE,
            "SPELL_HEART_OF_THE_LIVING_FLAME": HEART, "SPELL_LIVING_FLAME": FLAME,
            "SPELL_COOLED_MAGMA_HEART": MAGMA, "SPELL_LAVA_SHIELD": LAVA_SHIELD, "SPELL_LAVA_BURN": LAVA_BURN,
            "SPELL_MANTLE_OF_THE_SEVEN_BRANDS": BRANDS, "SPELL_SEARING_BRAND": SEARING,
            "SPELL_PURGING_FLAME_SIGNET": SIGNET, "SPELL_PURGING_FLAME": PURGING, "SPELL_TIDECARVER": TIDECARVER,
            "SPELL_CARVING_TIDE": CARVING_TIDE, "SPELL_TIDESPLASH": SPLASH, "SPELL_FROZEN_EMBER": EMBER,
            "SPELL_FROZEN_EMBER_SHARD": EMBER_SHARD, "SPELL_WATERLORDS_SCEPTER": SCEPTER,
            "SPELL_WATER_BOLT": WATER_BOLT, "SPELL_MANTLE_OF_THE_RISING_TIDE": RISING,
            "SPELL_RISING_TIDE": RISING_TIDE, "SPELL_PEARL_OF_QUENCHED_EMBERS": PEARL,
            "SPELL_QUENCHED_EMBER": QUENCHED, "SPELL_BRACERS_OF_THE_SEVEN_EMBERS": BRACERS,
            "SPELL_SEVEN_EMBERS": SEVEN_EMBERS, "SPELL_EMBERS_SPENT": EMBERS_SPENT,
            "SPELL_WRATH_OF_THE_FIRELORD": WRATH, "SPELL_WRATH_OF_RAGNAROS": WRATH_BURST,
            "SPELL_CAUTERIZING_EMBER": CAUTERIZING, "SPELL_CAUTERIZE": CAUTERIZE,
        })
        self.assertIn(f"kSpellsHardModeDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        common = COMMON.read_text()
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", common)
        self.assertIn('#include "MoltenCoreItemsCommon.h"', self.header)     # the shared rules, not a copy
        self.assertNotIn("ItemSpellCopies", self.header)                       # one tier: no copies
        for copied in ("struct CastStamp", "constexpr bool TakeRoll(", "struct PayoutTarget", "struct AllyTarget",
                       "struct HelpfulCast", "struct Place", "PickArea("):
            self.assertNotIn(copied, self.header, copied)
        # the one engine glue header (FX's): no file-static copies of its helpers
        self.assertIn('#include "MoltenCoreItemsEngine.h"', self.source)
        for glue in ("StateOf(", "AllyOf(", "CastOf(", "StampOf(", "NowMs(", "TierSpell(", "PlaceOf(", "StillThere(",
                     "HelpfulOf(", "FilterArea(", "EnemiesNear("):
            self.assertNotRegex(self.source, rf"\n(static |inline )?\w[\w:<>]* {re.escape(glue)}", glue)

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        registered |= set(re.findall(r'RegisterSpellScriptWithArgs\(\w+, "(\w+)"', self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in HM_SLICE}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_mc_item_") for name in registered))
        self.assertIn("void AddSC_molten_core_hard_mode_items()", self.source)
        self.assertIn('RegisterSpellScriptWithArgs(spell_mc_item_one_hit_shield, "spell_mc_item_one_hit_shield", '
                      'false);', self.source)
        self.assertIn('RegisterSpellScriptWithArgs(spell_mc_item_one_hit_shield, "spell_mc_item_cauterize", true);',
                      self.source)
        # no list effect script name is reused here
        fx_names = {r["ScriptName"] for r in self.reg.spell_script_names if int(r["spell_id"]) in LIST_SLICE}
        self.assertFalse(fx_names & registered)

    def test_items_carry_their_spell(self):
        for key, (spell_id, trigger) in ITEM_SPELLS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            item_spell = decl.spells[0]
            self.assertEqual((item_spell.spell_id, item_spell.trigger, item_spell.scale), (spell_id, trigger, None),
                             key)
            self.assertEqual(item_spell.cooldown, -1, key)  # the spell's own cooldown

    def test_numbers_come_from_potency(self):
        """G7: damage a flat amount per item level (base potency only, rebase exempt); the tank's absorbs on base
        potency (rebase exempt); the heals and the healer's shield on spell power potency (not rebase exempt)."""
        for spell_id, potency in DAMAGE.items():
            effect = self._decl_effect(spell_id)
            kind = "periodic" if spell_id == SEARING else "direct"
            self.assertEqual((effect.potency_kind, effect.base_potency, effect.sp_potency or 0, effect.ap_potency or 0),
                             (kind, potency, 0, 0), spell_id)
            self.assertTrue(effect.rebase_exempt, spell_id)
            self.assertTrue(self._effect(spell_id).get("_potency"), spell_id)
        for spell_id, potency in ((LAVA_SHIELD, 314.0), (QUENCHED, 235.0)):
            effect = self._decl_effect(spell_id)
            self.assertEqual((effect.potency_kind, effect.base_potency, effect.sp_potency or 0), ("absorb", potency, 0))
            self.assertTrue(effect.rebase_exempt, spell_id)
        for spell_id, kind, potency in ((FLAME, "heal_periodic", 14.3), (RISING_TIDE, "heal", 21.5),
                                        (CAUTERIZE, "absorb", 83.5)):
            effect = self._decl_effect(spell_id)
            self.assertEqual((effect.potency_kind, effect.sp_potency, effect.base_potency or 0, effect.ap_potency or 0),
                             (kind, potency, 0, 0), spell_id)
            self.assertFalse(effect.rebase_exempt, spell_id)
            self.assertGreater(self._effect(spell_id)["_potency"]["sp_coefficient"], 0, spell_id)
        scaled = set(DAMAGE) | {LAVA_SHIELD, QUENCHED, FLAME, RISING_TIDE, CAUTERIZE}
        for spell_id in DECLARED:
            if spell_id not in scaled:
                for effect in self._effects(spell_id):
                    self.assertNotIn(int(effect.type), (SCHOOL_DAMAGE, HEAL), spell_id)
                    self.assertNotIn(int(effect.apply_aura or 0),
                                     (AURA_PERIODIC_DAMAGE, AURA_PERIODIC_HEAL, AURA_SCHOOL_ABSORB), spell_id)
        for spell_id in DAMAGE:
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), DEFENSE_MAGIC, spell_id)
        for spell_id in (FLAME, RISING_TIDE):     # a DmgClass NONE heal gets no spell power
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), DEFENSE_MAGIC, spell_id)

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS + USES:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in DAMAGE:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & ALWAYS_HIT, spell_id)
        # the done rows take no triggered spells; the two TAKEN_DAMAGE rows take a boss's triggered hits
        for spell_id, row in self.procs.items():
            want = 0x2 if spell_id in (PEARL, BRACERS) else 0
            self.assertEqual(int(row["AttributesMask"]), want, spell_id)

    def test_triggered_spells_have_a_range(self):
        for spell_id in (SPLIT_STRIKE, METEOR_IMPACT, FLAME, LAVA_BURN, SEARING, SPLASH, EMBER_SHARD, WATER_BOLT,
                         RISING_TIDE, WRATH_BURST, CAUTERIZE):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)   # at another unit
        for spell_id in (RUNE, LAVA_SHIELD, PURGING, CARVING_TIDE, QUENCHED, SEVEN_EMBERS, EMBERS_SPENT) + USES:
            self.assertEqual(self.spells[spell_id]["range_yards"], RANGE_SELF, spell_id)   # on the wearer
        # the self buffs a taken proc casts land on the wearer (a taken proc casts at the attacker otherwise)
        for spell_id in (CARVING_TIDE, QUENCHED):
            self.assertEqual(self._effect(spell_id)["implicit_target_a"], TARGET_UNIT_CASTER, spell_id)
        for spell_id in (FLAME, RISING_TIDE, CAUTERIZE):
            self.assertEqual(self._effect(spell_id)["implicit_target_a"], TARGET_UNIT_TARGET_ALLY, spell_id)

    def test_the_area_payouts(self):
        """Around the enemy hit (53 / 16), the doc's radius, a cap; the engine's sight check from the wearer is off
        (the script checks the sight from the spot)."""
        for spell_id, (radius, cap) in AREAS.items():
            effect = self._effect(spell_id)
            self.assertEqual((effect["implicit_target_a"], effect["implicit_target_b"]),
                             (TARGET_DEST_TARGET_ENEMY, TARGET_UNIT_DEST_AREA_ENEMY), spell_id)
            self.assertEqual(self._decl_effect(spell_id).radius_yards, radius, spell_id)
            self.assertEqual(int(self._raw(spell_id)["MaxTargets"]), cap, spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT, spell_id)
        for spell_id in set(DAMAGE) - set(AREAS):
            self.assertEqual(self._effect(spell_id)["implicit_target_a"], TARGET_UNIT_TARGET_ENEMY, spell_id)
        self.assertIn("FilterArea(wearer, enemyHit, targets, enemyHit, GetSpellInfo()->MaxAffectedTargets);",
                      self._script("spell_mc_item_hm_area_payout"))

    def test_tooltips(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw.get("Description_Lang_enUS", ""), spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
        # typed numbers never, except the Pearl's and the Bracers' lockouts (no 3.3.5 token holds an internal cooldown)
        allowed = {PEARL: ("30 sec",), BRACERS: ("1 min",)}
        for spell_id in DECLARED:
            text = self._raw(spell_id).get("Description_Lang_enUS", "")
            for typed in allowed.get(spell_id, ()):
                text = text.replace(typed, "")
            self.assertNotRegex(text, r"(?<![$\w.])\d+(?: sec| min| yd|%)", spell_id)
        self.assertIn("Stacks up to $224685u times.", self._description(BRAND))
        self.assertIn("a cooldown of $s1 sec or longer", self._description(SIGNET))
        # HM-Q1 C: the 60 sec internal cooldown is stated with the same $s1 (the threshold amount), never typed
        self.assertIn("This cannot occur more than once every $s1 sec.", self._description(SIGNET))
        self.assertIn("below $s1% health", self._description(BRACERS))
        # the tide's reach is the heal's own radius token (R NIT 3), the same 10 yd as the script's search
        self.assertIn("lowest injured ally within $224703a1 yd of it", self._description(RISING))
        self.assertEqual(self._decl_effect(RISING_TIDE).radius_yards, 10.0)
        self.assertIn("float constexpr kRisingTideRadius = 10.0f;", self.header)
        self.assertIn("below $s2% health", self._description(CAUTERIZING))

    def test_proc_rows(self):
        self.assertEqual(set(self.procs), {SPLIT, METEOR, BRAND, HEART, MAGMA, BRANDS, SIGNET, TIDECARVER,
                                           CARVING_TIDE, EMBER, SCEPTER, RISING, PEARL, BRACERS, WRATH, CAUTERIZING})
        want = {    # flags, spell type, phase, hit mask, chance, cooldown, charges, school
            SPLIT: (0x154, 0x1, 0x2, 0x3, 20.0, 6000, 0, 0),
            METEOR: (0x154, 0x1, 0x2, 0x3, 20.0, 8000, 0, 0),
            BRAND: (0x15510, 0x7, 0x1, 0x0, 100.0, 0, 0, 0),            # every own cast, at the cast phase
            HEART: (0x4400, 0x2, 0x2, 0x3, 100.0, 0, 0, 0),             # landed heals
            MAGMA: (0x2A8, 0x0, 0x0, 0x0, 100.0, 1000, 0, 0),           # struck (TAKEN: no phase mask)
            BRANDS: (0x11000, 0x1, 0x2, 0x3, 15.0, 7000, 0, 0),
            SIGNET: (0x15510, 0x7, 0x1, 0x0, 100.0, 60000, 0, 0),       # every own cast; HM-Q1 C: 60 sec ICD
            TIDECARVER: (0x28, 0x0, 0x0, 0x30, 100.0, 3000, 0, 0),      # dodged or parried
            CARVING_TIDE: (0x14, 0x1, 0x2, 0x3, 100.0, 0, 1, 0),        # the next melee hit, one charge
            EMBER: (0x154, 0x1, 0x2, 0x2, 50.0, 6000, 0, 0),            # critical hits only
            SCEPTER: (0x11000, 0x1, 0x2, 0x3, 15.0, 10000, 0, 0),
            RISING: (0x4400, 0x2, 0x2, 0x3, 15.0, 8000, 0, 0),
            PEARL: (0x100000, 0x0, 0x0, 0x0, 100.0, 30000, 0, SCHOOL_MASK_FIRE),
            BRACERS: (0x100000, 0x0, 0x0, 0x0, 100.0, 0, 0, 0),
            WRATH: (0x11000, 0x1, 0x2, 0x3, 15.0, 10000, 0, 0),
            CAUTERIZING: (0x4400, 0x2, 0x2, 0x3, 50.0, 20000, 0, 0),
        }
        for spell_id, row in self.procs.items():
            got = (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["Chance"],
                   row["Cooldown"], row["Charges"], row["SchoolMask"])
            self.assertEqual(got, want[spell_id], spell_id)
            self.assertEqual((row["SpellFamilyName"], row["ProcsPerMinute"]), (0, 0.0), spell_id)   # never PPM
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (want[spell_id][0], int(want[spell_id][4])), spell_id)

    def test_proc_rows_pass_the_spell_proc_lint(self):
        # generate's spell lints run only on the full path (not under --only items).
        from lib import lint  # noqa: PLC0415
        mine = [r for r in self.reg.spell_procs if int(r["SpellId"]) in HM_SLICE]
        self.assertEqual(len(mine), 16)
        self.assertEqual(lint.check_spell_proc_rows(mine, {}, allow={}), [])

    # --- the items -----------------------------------------------------------------------------------------------

    def test_the_uses_are_positive_and_bots_press_them(self):
        """Self Uses, off the GCD, 2 min, positive with an APPLY_AURA effect on the wearer (no AURA_IS_DEBUFF, not
        passive), so UseTrinketAction considers them on a generic boost; no dispel type, no mechanic."""
        for spell_id in USES:
            spell = self.spells[spell_id]
            self.assertFalse(self._attributes(spell_id) & (AURA_IS_DEBUFF | PASSIVE), spell_id)
            self.assertEqual((int(self._effect(spell_id)["type"]), self._effect(spell_id)["implicit_target_a"]),
                             (APPLY_AURA, TARGET_UNIT_CASTER), spell_id)
            raw = self._raw(spell_id)
            self.assertEqual((raw["StartRecoveryTime"], raw["StartRecoveryCategory"], spell["cooldown_ms"]),
                             (0, 0, 120000), spell_id)
            self.assertEqual(int(spell.get("dispel") or 0), 0, spell_id)
            self.assertEqual(int(spell.get("mechanic") or 0), 0, spell_id)
        self.assertEqual({spell_id: self.spells[spell_id]["duration_ms"] for spell_id in USES},
                         {BRAND: 20000, HEART: 15000, MAGMA: 10000})

    def test_brand_of_the_seven_runes(self):
        self.assertEqual(self._effect(BRAND)["apply_aura"], AURA_DUMMY)
        rune = self._effect(RUNE)
        self.assertEqual((rune["apply_aura"], rune["misc_value"], self._amount(RUNE)), (AURA_MOD_STAT, 3, 25))
        self.assertEqual(int(self._raw(RUNE)["CumulativeAura"]), 7)
        self.assertEqual(self.spells[RUNE]["duration_ms"], self.spells[BRAND]["duration_ms"])
        script = self._script("spell_mc_item_brand_of_the_seven_runes")
        for rule in ("RuneLights(_lit, StampOf(eventInfo.GetProcSpell()), CastOf(GetTarget(), eventInfo))",
                     "wearer->CastSpell(wearer, SPELL_BURNING_RUNE, true, nullptr, aurEff);",
                     "rune->SetDuration(GetAura()->GetDuration());"):
            self.assertIn(rule, script)

    def test_heart_and_the_flame(self):
        self.assertEqual((self._effect(HEART)["apply_aura"], self._effect(HEART)["trigger_spell"]),
                         (AURA_PROC_TRIGGER_SPELL, FLAME))
        flame = self._effect(FLAME)
        self.assertEqual((flame["apply_aura"], flame["amplitude"], self.spells[FLAME]["duration_ms"]),
                         (AURA_PERIODIC_HEAL, 3000, 3000))      # one tick, after 3 sec
        self.assertIn("HealRolls(", self._script("spell_mc_item_heart_of_the_living_flame"))

    def test_cooled_magma_heart(self):
        """One Use: the burn proc on the Use's aura, the shield its own aura (a spent shield never ends the burns)."""
        burn, shield = self._effect(MAGMA, 1), self._effect(MAGMA, 2)
        self.assertEqual((burn["apply_aura"], burn["trigger_spell"]), (AURA_PROC_TRIGGER_SPELL, LAVA_BURN))
        self.assertEqual((int(shield["type"]), shield["trigger_spell"]), (TRIGGER_SPELL, LAVA_SHIELD))
        self.assertEqual((self._effect(LAVA_SHIELD)["apply_aura"], self._effect(LAVA_SHIELD)["misc_value"]),
                         (AURA_SCHOOL_ABSORB, SCHOOL_MASK_ALL))
        self.assertEqual(self.spells[LAVA_SHIELD]["duration_ms"], self.spells[MAGMA]["duration_ms"])

    def test_the_raises(self):
        """The Signet's Proc Chance and the Bracers' Dodge: MOD_RATING on the wearer, 10 sec; the Bracers' lockout a
        visible debuff no one can cancel."""
        for spell_id, mask, amount in ((PURGING, CR_PROC_CHANCE_MASK, 185), (SEVEN_EMBERS, CR_DODGE_MASK, 130)):
            effect = self._effect(spell_id)
            self.assertEqual((effect["apply_aura"], effect["misc_value"], self._amount(spell_id)),
                             (AURA_MOD_RATING, mask, amount), spell_id)
            self.assertEqual(self.spells[spell_id]["duration_ms"], 10000, spell_id)
        self.assertEqual(self._amount(SIGNET), 60)          # the threshold in sec
        # HM-Q1 C: the tooltip shows the internal cooldown with $s1 too, so the two must be the same number
        self.assertEqual(self.procs[SIGNET]["Cooldown"], self._amount(SIGNET) * 1000)
        self.assertEqual(self._amount(BRACERS), 35)         # the threshold in percent
        self.assertEqual(self._amount(CAUTERIZING, 2), 35)
        self.assertEqual(self.spells[EMBERS_SPENT]["duration_ms"], 60000)
        self.assertTrue(self._attributes(EMBERS_SPENT) & AURA_IS_DEBUFF)
        self.assertTrue(self._attributes(EMBERS_SPENT) & NO_AURA_CANCEL)
        signet = self._script("spell_mc_item_purging_flame_signet")
        self.assertIn("cast->RecoveryTime, cast->CategoryRecoveryTime, threshold->GetAmount()", signet)
        bracers = self._script("spell_mc_item_bracers_of_the_seven_embers")
        self.assertLess(bracers.index("SPELL_EMBERS_SPENT, true)"), bracers.index("SPELL_SEVEN_EMBERS, true"))

    def test_the_shields(self):
        """The Pearl's shield: Fire only, on the wearer; the Cauterize: every school, on the healed ally, its spell
        power part from the script; both end on the first hit they soak."""
        self.assertEqual(self._effect(QUENCHED)["misc_value"], SCHOOL_MASK_FIRE)
        self.assertEqual(self._effect(CAUTERIZE)["misc_value"], SCHOOL_MASK_ALL)
        script = self._script("spell_mc_item_one_hit_shield")
        self.assertIn("aurEff->SetAmount(static_cast<int32>(absorbAmount));", script)
        self.assertIn("AfterEffectAbsorb", script)
        self.assertIn("WardAbsorb(amount, spellInfo->Effects[aurEff->GetEffIndex()].BonusMultiplier,", script)
        ember = self._script("spell_mc_item_cauterizing_ember")
        self.assertIn("HealthBeforeHeal(healed->GetHealth(), heal->GetEffectiveHeal())", ember)
        self.assertIn("GetEffect(EFFECT_1)", ember)

    def test_tidecarver_and_the_rising_tide(self):
        self.assertEqual((self._effect(CARVING_TIDE)["apply_aura"], self._effect(CARVING_TIDE)["trigger_spell"]),
                         (AURA_PROC_TRIGGER_SPELL, SPLASH))
        self.assertEqual(int(self._raw(CARVING_TIDE)["ProcCharges"]), 1)
        tide = self._script("spell_mc_item_mantle_of_the_rising_tide")
        for rule in ("HealRolls(", "PickTide(candidates.data(), candidates.size())",
                     "healed->IsWithinDist(unit, kRisingTideRadius)", "healed->IsWithinLOSInMap(unit)",
                     "AfterEffectProc"):
            self.assertIn(rule, tide)
        self.assertIn("float constexpr kRisingTideRadius = 10.0f;", self.header)

    # --- the sizing ----------------------------------------------------------------------------------------------

    def _value(self, spell_id: int) -> float:
        """The level 60 average of the spell's first effect (a heal or an absorb at SIZING_SP spell power)."""
        resolved = self._effect(spell_id)["_potency"]
        return (resolved["level60_value"] * (1 + resolved["variance_pct"] / 200)
                + resolved["sp_coefficient"] * SIZING_SP)

    def _every(self, spell_id: int, attempts: float) -> float:
        row = self.procs[spell_id]
        return row["Cooldown"] / 1000 + 1 / (row["Chance"] / 100 * attempts)

    def test_hard_mode_sizing(self):
        """G-1 C: each effect worth HARD_MODE_EFFECT_BUDGET times the stat budget its 0.7 discount removed, within
        10% (the effects module docstring, Sizing). (name, got, want) in output a second or stat points."""
        self.assertEqual(HARD_MODE_EFFECT_BUDGET, 1.5)
        minor, shoulder, jewelry = (_effect_points(p) for p in (POINTS_MINOR, POINTS_SHOULDER, POINTS_JEWELRY))
        use_s = self.spells[BRAND]["cooldown_ms"] / 1000
        # the Brand: casts in the middle of each cast time, a rune each up to the cap, held to the Use's end
        brand_s = self.spells[BRAND]["duration_ms"] / 1000
        cap = int(self._raw(RUNE)["CumulativeAura"])
        gap = 1 / SPELL_ATTEMPTS
        held = sum(min(n, cap) * gap for n in range(1, cap)) + cap * (brand_s - (cap - 0.5) * gap)
        brand = self._amount(RUNE) * held / use_s
        heart = (self.spells[HEART]["duration_ms"] / 1000 * SPELL_ATTEMPTS) * self._value(FLAME) / use_s
        burns = self.spells[MAGMA]["duration_ms"] // self.procs[MAGMA]["Cooldown"]
        magma = (self._value(LAVA_SHIELD) + burns * self._value(LAVA_BURN)) / use_s
        ticks = self.spells[SEARING]["duration_ms"] // self._effect(SEARING)["amplitude"]
        self.assertEqual(ticks, 7)
        brands = ticks * self._value(SEARING) / self._every(BRANDS, SPELL_ATTEMPTS)
        # HM-Q1 C: at most one raise a minute (the proc row's internal cooldown), so the cycle is the cooldown itself
        signet = self._amount(PURGING) * self.spells[PURGING]["duration_ms"] / self.procs[SIGNET]["Cooldown"]
        tidecarver = self._value(SPLASH) / (self.procs[TIDECARVER]["Cooldown"] / 1000 + TIDE_SWING_S)
        rising = 2 * self._value(RISING_TIDE) / self._every(RISING, SPELL_ATTEMPTS)
        pearl = self._value(QUENCHED) / (self.procs[PEARL]["Cooldown"] / 1000)
        bracers = self._amount(SEVEN_EMBERS) * (self.spells[SEVEN_EMBERS]["duration_ms"]
                                                / self.spells[EMBERS_SPENT]["duration_ms"])
        cauterize = self._value(CAUTERIZE) / self._every(CAUTERIZING, SPELL_ATTEMPTS * LOW_ALLY_SHARE)
        cases = (
            ("Splitting Blow (the target)", self._value(SPLIT_STRIKE) / self._every(SPLIT, MELEE_ATTEMPTS),
             minor * 0.001 * DPS),
            ("Living Meteor (one target)", self._value(METEOR_IMPACT) / self._every(METEOR, MELEE_ATTEMPTS),
             minor * 0.001 * DPS),
            ("Brand of the Seven Runes (Intellect)", brand, minor),
            ("Heart of the Living Flame", heart, minor * 0.001 * HPS),
            ("Cooled Magma Heart (shield and burns)", magma, minor * 0.001 * TANK_DPS),
            ("Mantle of the Seven Brands", brands, shoulder * 0.001 * DPS),
            ("Purging Flame Signet (rating)", signet, jewelry),
            ("Tidecarver", tidecarver, minor * 0.001 * TANK_DPS),
            ("Frozen Ember", self._value(EMBER_SHARD) / self._every(EMBER, MELEE_ATTEMPTS * CRIT_CHANCE),
             minor * 0.001 * DPS),
            ("Waterlord's Scepter", self._value(WATER_BOLT) / self._every(SCEPTER, SPELL_ATTEMPTS),
             minor * 0.001 * DPS),
            ("Mantle of the Rising Tide (two heals)", rising, minor * 0.001 * HPS),
            ("Pearl of Quenched Embers (spent)", pearl, jewelry * 0.001 * DPS),
            ("Bracers of the Seven Embers (rating)", bracers, minor),
            ("Wrath of the Firelord (one target)", self._value(WRATH_BURST) / self._every(WRATH, SPELL_ATTEMPTS),
             minor * 0.001 * DPS),
            ("Cauterizing Ember (spent)", cauterize, minor * 0.001 * HPS),
        )
        for name, got, want in cases:
            self.assertLessEqual(abs(got / want - 1.0), SIZING_TOLERANCE, f"{name}: {got:.2f} against {want:.2f}")

    def test_round_visible_numbers(self):
        """Chances and thresholds in multiples of 5; no potency below 3."""
        for row in self.procs.values():
            self.assertEqual(row["Chance"] % 5, 0, row["SpellId"])
        for spell_id, index in ((PURGING, 1), (SEVEN_EMBERS, 1), (RUNE, 1), (SIGNET, 1), (BRACERS, 1),
                                (CAUTERIZING, 2)):
            self.assertEqual(self._amount(spell_id, index) % 5, 0, spell_id)
        for spell_id in DECLARED:
            for effect in self._effects(spell_id):
                for value in (effect.ap_potency, effect.sp_potency, effect.base_potency):
                    if value:
                        self.assertGreaterEqual(value, 3.0, spell_id)

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestEnemyHit", "TestRune", "TestHeal", "TestSignet", "TestEmbers", "TestCauterize",
                     "TestWard", "TestTide"):
            self.assertIn(f"    {name}();", text, name)


if __name__ == "__main__":
    unittest.main()
