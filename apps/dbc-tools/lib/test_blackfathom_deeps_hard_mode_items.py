"""
The Blackfathom Deeps hard mode items (the Blackfathom Deeps gear stage, BFDG-HM: Aku'mai's three, The Void):
source/items/blackfathom_deeps_hard_mode.py, their effects in source/items/blackfathom_deeps_hard_mode_effects.py and
the scripts in modules/mod-dungeon-bosses (src/BlackfathomDeeps/blackfathom_deeps_hard_mode_items.cpp,
BlackfathomDeepsHardModeItemsLogic.h, the shared BlackfathomDeepsItemsCommon.h). No creature (the pool is a ground
look; 301371 stays spare).

Checks:
  - the list: the dungeon doc's hard mode rows (docs/dungeons/blackfathom-deeps-rework.md ## Loot, "Hard mode: Aku'mai,
    The Void"; copied below because docs/ is not in every checkout: set BLACKFATHOM_DEEPS_GEAR_DOCS_DIR to a docs/
    checkout to compare them from a worktree; the test appends dungeons/ itself), the tracker
    (docs/dungeons/dungeon-loot-vanilla.md "### Blackfathom Deeps") agrees, all new on the hard mode ladder, Bind on
    Pickup, unique-equipped, the doc's primary (the Vial's Spirit, G3 A) and secondaries, the names free in
    item_template (our own minted entries excepted), the sockets (G15 A: red +4 Haste on the Fang, blue +4 Dodge on the
    Cloak, none on the Vial), the declared multiplier, and every shape stat on every materialized tier;
  - the look donors: a stock item of the doc's type and slot, never another declaration's base or look (the list files
    included), a quest reward alter, one of this list's 15 stock entries, or an item an unbuilt design's doc names
    (Razorfen Downs, Maraudon, the T1 raids and sets; skipped without docs/);
  - the effect spells sit in the `blackfathom_deeps_items` reservation's hard mode slice, the C++ header names the same
    ids, every scripted_by() name is a script blackfathom_deeps_hard_mode_items.cpp registers (`spell_bfd_item_`);
  - each item carries its spell with the right trigger; the Cloak and the Vial scaled ("budget"), the Fang one spell
    for every tier;
  - heals and absorbs come from potency (the heal on spell power, the absorb on base potency, rebase exempt), every
    triggered spell has a range, every tooltip placeholder is expanded, EquippedItemClass -1, payouts never proc, every
    proc aura has an explicit spell_proc row that passes the spell_proc lint (generate's spell lints do not run under
    --only items), the Fang reads "your damaging spells" as the Razorfen Kraul Jawbone does (U12 A), the Cloak's TAKEN
    row has no phase mask;
  - the Vial's Use is a positive spell with an APPLY_AURA effect, so bots press it (G14 A);
  - the numbers (G11, G12, G13, G16 A) and the scripts' rules (filters before the one roll, the item-cast check, the
    lockout before the absorb, the tier's absorb, the pool's ally and sight rule, the one wash);
  - the tier copies: the absorb and the heal grow on the primary ratio; durations, ticks, radii and the lockout stay;
  - the sizing (the Zul'Gurub G-1 C method): each effect worth HARD_MODE_EFFECT_BUDGET (1.5) times the stat budget its
    0.7 discount removed, within 10%.

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
name check leaves out the entries item_ids.lock mints for these keys.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_hard_mode_items.py
"""

from __future__ import annotations

import math
import os
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import RANGE_SELF, School  # noqa: E402
from lib.dsl.items import Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
HEADER = MODULE_DIR / "BlackfathomDeepsHardModeItemsLogic.h"
COMMON = MODULE_DIR / "BlackfathomDeepsItemsCommon.h"
SCRIPT = MODULE_DIR / "blackfathom_deeps_hard_mode_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "blackfathom_deeps_hard_mode_items_test.cpp"
NPCS = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps"
DOCS_DIR = Path(os.environ.get("BLACKFATHOM_DEEPS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "blackfathom-deeps-rework.md"
TRACKER = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
# unbuilt designs whose named items no look may borrow (HANDOFF section 3.3, rule b)
UNBUILT_DOCS = tuple(DOCS_DIR / "dungeons" / name for name in (
    "razorfen-downs-rework.md", "maraudon-rework.md", "raid-loot-t1.md", "raid-sets-t1.md"))
EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "blackfathom_deeps_hard_mode_effects.py"
ITEM_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
QUEST_REWARDS_LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
# G-1 C: the one sizing constant, read from the effects module's source (importing it outside a registry load would
# declare its spells twice).
HARD_MODE_EFFECT_BUDGET = float(re.search(r"^HARD_MODE_EFFECT_BUDGET = ([0-9.]+)$", EFFECTS_FILE.read_text(),
                                          re.M).group(1))

(FANG, SEEP, CLOAK, DARK_PROTECTION, SPENT, CLEAN_WATER, POOL, TICK) = range(218800, 218808)
DECLARED = range(FANG, TICK + 1)
HM_SLICE = range(218800, 218830)
FX_SLICE = range(218760, 218800)
RESERVATION = range(218760, 218860)
JAWBONE = 218690   # the Razorfen Kraul hard mode Jawbone of the Risen Crone: "your damaging spells" (U12 A)

APPLY_AURA = 6
HEAL = 10
PERSISTENT_AREA_AURA = 27
TRIGGER_SPELL = 64
SCRIPT_EFFECT = 77
DUMMY_AURA = 4
PERIODIC_TRIGGER_SPELL = 23
SCHOOL_ABSORB = 69
MOD_DAMAGE_PERCENT_TAKEN = 87
MOD_DAMAGE_FROM_CASTER = 271
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_DEST_CASTER = 18
TARGET_UNIT_TARGET_ALLY = 21
TARGET_DEST_DYNOBJ_ALLY = 29
# SpellInfo::_IsPositiveTarget's negative list
NEGATIVE_TARGETS = {2, 6, 15, 16, 24, 54, 104, 28, 53}
PASSIVE = 0x40
ALLOW_CAST_WHILE_DEAD = 0x00800000
AURA_IS_DEBUFF = 0x04000000
NO_IMMUNITIES = 0x20000000
NO_AURA_CANCEL = 0x80000000
NO_REFLECTION = 0x00000080
IGNORE_LINE_OF_SIGHT = 0x00000004
SUPPRESS_CASTER_PROCS = 0x00010000
SUPPRESS_TARGET_PROCS = 0x00020000

HM_TITLE = "**Hard mode: Aku'mai, The Void**"
# blackfathom-deeps-rework.md ## Loot, the hard mode table, copied: key -> (name, item_template class, subclass,
# InventoryType, the doc's stats in order (Stamina left out)).
DOC_LIST = {
    "bfd_hm_void_touched_fang": ("Void-touched Fang", 2, 15, 13, ("Intellect", "Haste")),
    "bfd_hm_cloak_of_dark_protection": ("Cloak of Dark Protection", 4, 1, 16, ("Strength", "Dodge", "Parry")),
    "bfd_hm_vial_of_clean_water": ("Vial of Clean Water", 4, 0, 12, ("Spirit", "Cooldown Haste")),
}
# the doc's words -> the shape names' words
SHAPE_WORDS = {"Proc Chance": "Proc", "Cooldown Haste": "CDH"}
# key -> (sockets, bonus): G15 A, red +4 Haste on the Fang, blue +4 Dodge on the Cloak, none on the Vial
SOCKETS = {
    "bfd_hm_void_touched_fang": ((Socket.RED,), 3267),
    "bfd_hm_cloak_of_dark_protection": ((Socket.BLUE,), 2871),
}
# key -> (budget_mult, extra_dps): HM_SOCKETED_THIN_MULT on the socketed one-hander with an effect
MULTIPLIERS = {
    "bfd_hm_void_touched_fang": (0.6, None),
}
# key -> the look donor (verified live by test_type_and_slot_follow_the_look)
DONORS = {
    "bfd_hm_void_touched_fang": 2163,           # Shadowblade
    "bfd_hm_cloak_of_dark_protection": 13122,   # Dark Phantom Cape
    "bfd_hm_vial_of_clean_water": 2478,         # Deprecated Replenishing Font (a small blue vial)
}
# the list's 15 stock entries (HANDOFF section 3): no look borrows one (rule d)
LIST_STOCK_ENTRIES = {6907, 6908, 888, 3078, 11121, 6905, 6906, 1155, 6903, 6901, 6902, 6904, 6909, 6910, 6911}
# key -> (spell, trigger, scale)
ITEM_SPELLS = {
    "bfd_hm_void_touched_fang": (FANG, SpellTrigger.ON_EQUIP, None),
    "bfd_hm_cloak_of_dark_protection": (CLOAK, SpellTrigger.ON_EQUIP, "budget"),
    "bfd_hm_vial_of_clean_water": (CLEAN_WATER, SpellTrigger.USE, "budget"),
}
SCRIPTS = {
    (FANG, "spell_bfd_item_void_touched_fang"), (CLOAK, "spell_bfd_item_cloak_of_dark_protection"),
    (POOL, "spell_bfd_item_cleansing_pool"), (TICK, "spell_bfd_item_cleansing_pool_wash"),
}
# The payouts: spells cast by a proc, a script or a trigger, at others or on the wearer, and the Use itself.
PAYOUTS = (SEEP, DARK_PROTECTION, SPENT, CLEAN_WATER, TICK)

# The sizing method (the Zul'Gurub STAGE-ZGG-FX1 report, G-1 C; the Razorfen Kraul, Dire Maul and Wailing Caverns hard
# mode tests' constants): 0.3 x the 71 Epic item's full stat points (84 at 81 over the hard mode ladder's primary ratio
# 1.0545: 79.66) x the slot multiplier x 0.1% of output per point x the reference output, times
# HARD_MODE_EFFECT_BUDGET; heals valued at 1,160 spell power, level 60.
SIZING_SP = 1160.0
FULL_POINTS_71 = 84 / 1.0545
MINOR = 0.5625                      # the one-hander, the cloak, the trinket
HPS = 4000.0
TANK_INCOMING = 1250.0              # the tank sim boss: 2,250 to 2,750 every 2.0 sec, before armor (the tank trinkets)
SIZING_TOLERANCE = 0.10
SPELL_ATTEMPTS = 2 / 3              # damaging spells a second (the Zul'Gurub rate)
POOL_ALLIES = 3                     # allies in an 8 yd pool in a 5 player group (module docstring, Sizing)


def _budget_share(slot: float) -> float:
    """The G-1 C budget as a share of output (0.020 on a minor slot)."""
    return HARD_MODE_EFFECT_BUDGET * 0.3 * FULL_POINTS_71 * slot * 0.001


def _shape_words(name: str | None) -> tuple:
    return () if name is None else tuple(name.replace(" (Solo)", "").split("/"))


def _doc_words(stats: tuple) -> tuple:
    return tuple(SHAPE_WORDS.get(s, s) for s in stats)


def _hard_mode_rows(text: str) -> dict:
    """{item name: (type, slot, stats, effect)} of the hard mode table under HM_TITLE in `text`."""
    section = text.split(HM_TITLE, 1)[1].split("\n\n", 2)[1]
    rows = {}
    for line in section.splitlines():
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) >= 5 and cells[0].startswith("**"):
            rows[cells[0].strip("*")] = (cells[1], cells[2], tuple(s.strip() for s in cells[3].split(",")), cells[4])
    return rows


def _own_minted_entries() -> set:
    """The entries item_ids.lock holds for DOC_LIST's keys (none before the write run)."""
    return {int(f[0]) for f in (line.split() for line in ITEM_LOCK.read_text().splitlines())
            if len(f) > 1 and f[0].isdigit() and f[1] in DOC_LIST}


def _quest_reward_alters() -> set:
    return {int(line.split()[0]) for line in QUEST_REWARDS_LOCK.read_text().splitlines()
            if line[:1].isdigit()}


def seep_average_stacks(chance_pct: float, icd_s: float, duration_s: float, cap: int, attempts: float) -> float:
    """Shadow Seep's average stacks on one target at a steady cast rate (casts a Poisson stream at `attempts` a sec).
    The gap between procs is the internal cooldown plus an exponential wait (rate chance x attempts); a gap no longer
    than the duration adds a stack (to the cap), a longer one lets it fall off, so the next proc starts at 1. The stack
    after a proc is a Markov chain: P(1) = 1 - q, P(k) = q x P(k-1) below the cap, the rest at the cap, q = P(gap <=
    duration). Average = E[stack after a proc] x E[min(gap, duration)] / E[gap]."""
    rate = chance_pct / 100 * attempts
    q = 1 - math.exp(-rate * max(0.0, duration_s - icd_s)) if duration_s > icd_s else 0.0
    shares = []
    for k in range(1, cap):
        share = (1 - q) if k == 1 else shares[-1] * q
        shares.append(share)
    shares.append(1 - sum(shares))
    stack = sum(k * share for k, share in enumerate(shares, 1))
    covered = min(icd_s, duration_s) + (1 - math.exp(-rate * max(0.0, duration_s - icd_s))) / rate
    return stack * covered / (icd_s + 1 / rate)


class BlackfathomDeepsHardModeItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in HM_SLICE}
        cls.all_spells = {int(e["id"]): e for e in cls.reg.spells}
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in DOC_LIST}
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in DOC_LIST]
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs if int(r["SpellId"]) in HM_SLICE}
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
        all_hm = {e["id"] for e in self.reg.item_declarations if e["id"].startswith("bfd_hm_")}
        self.assertEqual(all_hm, set(DOC_LIST))                 # exactly the three
        for key, decl in self.decls.items():
            self.assertEqual(decl.name, DOC_LIST[key][0], key)
            self.assertEqual(decl.ladder.name, "vanilla_hard_mode", key)
            self.assertIsNone(decl.base, key)                   # all new
            self.assertEqual(decl.like, DONORS[key], key)       # a stock look
            self.assertIsNot(decl.unique_equip, False, key)     # unique-equipped (automatic for an effect item)
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # Bind on Pickup

    def test_doc_stats(self):
        for key, (_, _, _, _, stats) in DOC_LIST.items():
            decl = self.decls[key]
            words = _doc_words(stats)
            self.assertEqual(_shape_words(decl.primary), words[:1], key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(words[1:]), key)
        # G3 A (user 2026-12-11): the Vial stays Spirit, as listed
        self.assertEqual(self.decls["bfd_hm_vial_of_clean_water"].primary, "Spirit (Solo)")

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set BLACKFATHOM_DEEPS_GEAR_DOCS_DIR)")
    def test_the_doc_table(self):
        """The copied table above equals the dungeon doc's hard mode rows (names and stats, in order)."""
        rows = _hard_mode_rows(DOC.read_text())
        self.assertEqual({name: row[2] for name, row in rows.items()},
                         {name: stats for name, _, _, _, stats in DOC_LIST.values()})

    @unittest.skipUnless(TRACKER.is_file(), "docs/ is not in this checkout (set BLACKFATHOM_DEEPS_GEAR_DOCS_DIR)")
    def test_the_tracker_agrees(self):
        """dungeon-loot-vanilla.md's Blackfathom Deeps hard mode table equals the hub's, row for row."""
        section = TRACKER.read_text().split("### Blackfathom Deeps", 1)[1]
        rows = _hard_mode_rows(section)
        if DOC.is_file():
            self.assertEqual(rows, _hard_mode_rows(DOC.read_text()))
        self.assertEqual(set(rows), {name for name, *_ in DOC_LIST.values()})

    def test_type_and_slot_follow_the_look(self):
        # like= copies class, subclass and InventoryType: every look donor is of the doc's type and slot.
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for key, (_, item_class, subclass, inventory_type, _) in DOC_LIST.items():
            donor = rows[self.decls[key].like]
            got = (int(donor["class"]), int(donor["subclass"]), int(donor["InventoryType"]))
            self.assertEqual(got, (item_class, subclass, inventory_type), key)

    def test_look_donors_are_free(self):
        """HANDOFF section 3.3: one look per item; never another declaration's base or look (every file of
        source/items, the two list files included), a quest reward alter (quest_rewards.lock), or one of this list's
        15 stock entries."""
        self.assertEqual(len(set(DONORS.values())), len(DONORS))
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & _quest_reward_alters(), "a donor a quest reward alters")
        self.assertFalse(set(DONORS.values()) & LIST_STOCK_ENTRIES, "a donor of this list's stock entries")

    @unittest.skipUnless(all(p.is_file() for p in UNBUILT_DOCS),
                         "docs/ is not in this checkout (set BLACKFATHOM_DEEPS_GEAR_DOCS_DIR)")
    def test_look_donors_are_no_unbuilt_designs_item(self):
        """HANDOFF section 3.3 rule b: no donor is an item an unbuilt design keeps or uses as a donor (by name or
        entry)."""
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for path in UNBUILT_DOCS:
            text = path.read_text()
            for key, donor in DONORS.items():
                self.assertNotIn(str(rows[donor]["name"]), text, f"{key}: {path.name}")
                self.assertNotRegex(text, rf"\b{donor}\b", f"{key}: {path.name}")

    def test_names_are_free(self):
        """No other item carries the three names. After the write run the pending SQL holds our own rows: the entries
        the lock mints for DOC_LIST are left out."""
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        own = _own_minted_entries()
        taken = {str(r.get("name", "")) for entry, r in rows.items() if int(entry) not in own}
        for name, *_ in DOC_LIST.values():
            self.assertNotIn(name, taken, name)

    def test_declared_multipliers_and_sockets(self):
        declared = {k: (d.budget_mult, d.extra_dps) for k, d in self.decls.items()
                    if d.budget_mult is not None or d.extra_dps is not None}
        self.assertEqual(declared, MULTIPLIERS)
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        vial = self.decls["bfd_hm_vial_of_clean_water"]
        self.assertIsNone(vial.sockets)                         # trinkets never
        self.assertIsNone(vial.socket_bonus)

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows: every doc stat has at least one point on every tier."""
        assert_shape_stats_on_every_tier(self, self.decls)

    # --- the effects ---------------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservation(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("blackfathom_deeps_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(RESERVATION))
        self.assertFalse(set(DECLARED) & set(FX_SLICE))
        # no creature: 301371 stays spare, and this WP writes no npcs file
        self.assertFalse((NPCS / "hard_mode_items.py").exists())
        self.assertNotIn("NPC_", self.header)

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_VOID_TOUCHED_FANG": FANG, "SPELL_SHADOW_SEEP": SEEP, "SPELL_CLOAK_OF_DARK_PROTECTION": CLOAK,
            "SPELL_DARK_PROTECTION": DARK_PROTECTION, "SPELL_DARKNESS_SPENT": SPENT, "SPELL_CLEAN_WATER": CLEAN_WATER,
            "SPELL_CLEANSING_POOL": POOL, "SPELL_CLEANSING_POOL_TICK": TICK,
        })
        self.assertIn(f"kSpellsHardModeDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        common = COMMON.read_text()
        self.assertIn(f"kSpellsBlackfathomDeepsItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", common)
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", common)
        self.assertIn('#include "BlackfathomDeepsItemsCommon.h"', self.header)   # the shared rules, not a copy
        for copied in ("struct CastStamp", "constexpr bool TakeRoll(", "struct PayoutTarget", "struct AllyTarget"):
            self.assertNotIn(copied, self.header, copied)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            FANG: "Void-touched Fang", SEEP: "Shadow Seep", CLOAK: "Cloak of Dark Protection",
            DARK_PROTECTION: "Dark Protection", SPENT: "Darkness Spent", CLEAN_WATER: "Clean Water",
            POOL: "Cleansing Pool", TICK: "Cleansing Pool",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in HM_SLICE}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_bfd_item_") for name in registered))
        self.assertIn("void AddSC_blackfathom_deeps_hard_mode_items()", self.source)
        # the spells with no script: the Seep, the absorb, the lockout and the Use (pure data)
        self.assertEqual(set(DECLARED) - {spell_id for spell_id, _ in bound},
                         {SEEP, DARK_PROTECTION, SPENT, CLEAN_WATER})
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

    def test_heals_and_absorbs_come_from_potency(self):
        heal = self._decl_effect(TICK)
        self.assertEqual((heal.potency_kind, heal.sp_potency, heal.ap_potency or 0, heal.time_basis_ms),
                         ("heal", 13.0, 0, 2000))
        self.assertTrue(self._effect(TICK).get("_potency"))
        self.assertEqual(int(self._raw(TICK)["DefenseType"]), 1)       # magic: the coefficient applies
        absorb = self._decl_effect(DARK_PROTECTION)
        self.assertEqual((absorb.potency_kind, absorb.base_potency, absorb.sp_potency or 0, absorb.ap_potency or 0),
                         ("absorb", 285.0, 0, 0))
        self.assertTrue(absorb.rebase_exempt)                           # the tank trinket shape
        self.assertEqual(self._effect(DARK_PROTECTION)["misc_value"], 127)  # every school
        # no damage payout in this list
        for spell_id in DECLARED:
            for effect in self._effects(spell_id):
                self.assertNotEqual(int(effect.type), 2, spell_id)          # SCHOOL_DAMAGE

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        self.assertTrue(int(self._raw(SEEP)["AttributesEx3"]) & SUPPRESS_TARGET_PROCS)
        self.assertTrue(int(self._raw(SEEP)["AttributesEx"]) & NO_REFLECTION)
        # the Fang's row: no TRIGGERED_CAN_PROC (a triggered hit rolls nothing); the Cloak's takes a boss's triggered
        # spell (the Ringside Bell's row)
        self.assertFalse(int(self.procs[FANG]["AttributesMask"]) & 0x2)
        self.assertTrue(int(self.procs[CLOAK]["AttributesMask"]) & 0x2)

    def test_triggered_spells_have_a_range(self):
        for spell_id in (SEEP, TICK):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)   # at another unit
        for spell_id in (DARK_PROTECTION, SPENT, CLEAN_WATER, POOL):
            self.assertEqual(self.spells[spell_id]["range_yards"], RANGE_SELF, spell_id)  # a range row, on the wearer

    def test_tooltips(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
        self.assertIn("Your damaging spells have a chance to leave Shadow Seep", self._description(FANG))
        self.assertIn("by $218801s1% for $218801d, stacking up to 3 times", self._description(FANG))
        self.assertIn("below $s1% health", self._description(CLOAK))
        self.assertIn("damage for $218803d", self._description(CLOAK))
        self.assertIn("once every 2 min", self._description(CLOAK))
        self.assertIn("Pour a Cleansing Pool at your feet for $218806d. Every $218806t1 sec", self._description(
            CLEAN_WATER))
        self.assertIn("within $218806a1 yd", self._description(CLEAN_WATER))
        self.assertIn("lose one harmful Magic, Poison or Disease effect", self._description(CLEAN_WATER))
        # typed numbers never: every amount is a token
        for spell_id in DECLARED:
            self.assertNotRegex(self._description(spell_id), r"(?<![$\w.])\d+(?: sec| yd|%)", spell_id)

    def test_proc_rows(self):
        self.assertEqual(set(self.procs), {FANG, CLOAK})
        want = {
            FANG: (0x11000, 0x1, 0x2, 0x3, 30.0, 2000),       # landed harmful spells, no periodic tick (U12 A)
            CLOAK: (0x100000, 0x0, 0x0, 0x0, 100.0, 0),       # any damage taken; no phase mask (Dire Maul R m1)
        }
        for spell_id, row in self.procs.items():
            got = (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["Chance"],
                   row["Cooldown"])
            self.assertEqual(got, want[spell_id], spell_id)
            self.assertEqual((row["SpellFamilyName"], row["Charges"], row["ProcsPerMinute"]), (0, 0, 0.0), spell_id)
            # the Spell.dbc columns say the same
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (want[spell_id][0], int(want[spell_id][4])), spell_id)
        # the Fang's cooldown is short against the Seep's 10 sec: stacks can build
        self.assertLess(self.procs[FANG]["Cooldown"] * 3, self.spells[SEEP]["duration_ms"])

    def test_proc_rows_pass_the_spell_proc_lint(self):
        # generate's spell lints run only on the full path (not under --only items): a phase mask on TAKEN flags logs
        # "won't be used" at boot (Dire Maul R m1). The Fang's row is DONE with the hit phase, the Cloak's TAKEN with
        # none.
        from lib import lint  # noqa: PLC0415
        mine = [r for r in self.reg.spell_procs if int(r["SpellId"]) in HM_SLICE]
        self.assertEqual(len(mine), 2)
        self.assertEqual(lint.check_spell_proc_rows(mine, {}, allow={}), [])

    def test_damaging_spells_read_as_the_jawbone(self):
        """U12 A: "your damaging spells" means hits that deal damage, on the Fang and on the Razorfen Kraul Jawbone of
        the Risen Crone: both proc rows carry the same flags, type and phase masks (the damage type at the hit
        phase)."""
        rows = [r for r in self.reg.spell_procs if int(r["SpellId"]) == JAWBONE]
        self.assertEqual(len(rows), 1)
        fang = self.procs[FANG]
        for column in ("ProcFlags", "SpellTypeMask", "SpellPhaseMask", "HitMask"):
            self.assertEqual(fang[column], rows[0][column], column)

    # --- the numbers -------------------------------------------------------------------------------------------------

    def test_void_touched_fang(self):
        self.assertTrue(int(self.spells[FANG]["attributes"]) & PASSIVE)
        self.assertEqual(self._effect(FANG)["apply_aura"], DUMMY_AURA)
        seep = self.spells[SEEP]
        debuff = self._effect(SEEP)
        self.assertEqual((seep["duration_ms"], debuff["type"], debuff["apply_aura"], self._amount(SEEP),
                          debuff["implicit_target_a"]),
                         (10000, APPLY_AURA, MOD_DAMAGE_FROM_CASTER, 1, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual(int(self._raw(SEEP)["CumulativeAura"]), 3)        # the doc: "stacking 3 times"
        self.assertEqual(int(self._raw(SEEP)["SpellClassSet"]), 0)         # family 0: every spell of the caster
        self.assertFalse(any(debuff.get(f"spell_class_mask_{n}") for n in range(3)))
        self.assertTrue(int(seep["attributes"]) & AURA_IS_DEBUFF)
        self.assertEqual(int(seep["_spell"].dispel), 0)
        fang = self._script("spell_bfd_item_void_touched_fang")
        check = fang.split("bool CheckProc", 1)[1].split("void HandleProc", 1)[0]
        self.assertIn("FangRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),", check)
        self.assertIn("StateOf(wearer, eventInfo.GetActionTarget())", check)
        # the filters run first (RKG-R m2), the item-cast check among them (RKG-R nit 10); the host test's
        # TestFangRollsOnce proves it on the pure rule
        rolls = self.header.split("constexpr bool FangRolls(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("WearersOwnCast(cast)", "PayoutReaches(victim)", "TakeRoll(rolled, now)"):
            self.assertIn(rule, rolls)
        self.assertLess(rolls.index("WearersOwnCast"), rolls.index("TakeRoll"))
        self.assertLess(rolls.index("PayoutReaches"), rolls.index("TakeRoll"))
        handle = fang.split("void HandleProc", 1)[1]
        self.assertIn("wearer->CastSpell(victim, SPELL_SHADOW_SEEP, true, nullptr, aurEff)", handle)
        state = self.source.split("static PayoutTarget StateOf(", 1)[1].split("\n}\n", 1)[0]
        for rule in ("victim->IsInCombat()", "HasBreakableByDamageCrowdControlAura(wearer)", "PlayerSide(victim)",
                     "wearer->IsValidAttackTarget(victim)", "victim->IsAlive()"):
            self.assertIn(rule, state)
        self.assertIn("cast.fromItem = spell && spell->m_CastItem", self.source)

    def test_cloak_of_dark_protection(self):
        self.assertTrue(int(self.spells[CLOAK]["attributes"]) & PASSIVE)
        threshold = self._effect(CLOAK)
        self.assertEqual((threshold["apply_aura"], self._amount(CLOAK)), (DUMMY_AURA, 35))   # the doc: below 35%
        shield = self._effect(DARK_PROTECTION)
        self.assertEqual((self.spells[DARK_PROTECTION]["duration_ms"], shield["apply_aura"],
                          shield["implicit_target_a"]), (8000, SCHOOL_ABSORB, TARGET_UNIT_CASTER))
        self.assertFalse(int(self.spells[DARK_PROTECTION].get("attributes") or 0) & (PASSIVE | AURA_IS_DEBUFF))
        self.assertEqual(int(self.spells[DARK_PROTECTION]["_spell"].dispel), 0)  # an enemy cannot purge it
        # the lockout: a visible debuff nobody removes, 2 min
        spent = self.spells[SPENT]
        self.assertEqual(spent["duration_ms"], 120000)                       # the doc: "Once every 2 min"
        attributes = int(spent["attributes"])
        self.assertEqual(attributes & (AURA_IS_DEBUFF | NO_IMMUNITIES | NO_AURA_CANCEL | PASSIVE),
                         AURA_IS_DEBUFF | NO_IMMUNITIES | NO_AURA_CANCEL)
        self.assertEqual(int(spent["_spell"].dispel), 0)
        cloak = self._script("spell_bfd_item_cloak_of_dark_protection")
        check = cloak.split("bool CheckProc", 1)[1].split("void HandleProc", 1)[0]
        for rule in ("GetEffect(EFFECT_0)", "HealthUnderPct(wearer->GetHealth(), wearer->GetMaxHealth(), "
                     "threshold->GetAmount())", "wearer->HasAura(SPELL_DARKNESS_SPENT)", "CloakWraps(state)",
                     "state.wearerAlive = wearer->IsAlive()"):
            self.assertIn(rule, check)
        handle = cloak.split("void HandleProc", 1)[1]
        self.assertIn("ItemSpellCopies::Resolve(GetSpellInfo()->Id, SPELL_DARK_PROTECTION)", handle)
        # the lockout lands before the absorb, so no second hit inside the cast can wrap twice
        self.assertLess(handle.index("SPELL_DARKNESS_SPENT"), handle.index("SPELL_DARK_PROTECTION"))

    def test_vial_of_clean_water(self):
        use, raw = self.spells[CLEAN_WATER], self._raw(CLEAN_WATER)
        self.assertEqual((use["cooldown_ms"], use["duration_ms"], raw["StartRecoveryTime"],
                          raw["StartRecoveryCategory"]), (120000, 10000, 0, 0))   # 2 min, off the GCD
        marker, trigger = self._effect(CLEAN_WATER, 1), self._effect(CLEAN_WATER, 2)
        self.assertEqual((marker["type"], marker["apply_aura"], marker["implicit_target_a"]),
                         (APPLY_AURA, DUMMY_AURA, TARGET_UNIT_CASTER))
        self.assertEqual((trigger["type"], trigger["trigger_spell"], trigger["implicit_target_a"]),
                         (TRIGGER_SPELL, POOL, TARGET_UNIT_CASTER))
        pool, area = self.spells[POOL], self._effect(POOL)
        self.assertEqual((pool["duration_ms"], area["type"], area["apply_aura"], area["amplitude"],
                          area["trigger_spell"], area["implicit_target_a"], area["implicit_target_b"]),
                         (10000, PERSISTENT_AREA_AURA, PERIODIC_TRIGGER_SPELL, 2000, TICK, TARGET_DEST_CASTER,
                          TARGET_DEST_DYNOBJ_ALLY))
        self.assertEqual(self._decl_effect(POOL).radius_yards, 8.0)          # G13 A: 8 yd
        self.assertEqual(pool["duration_ms"], use["duration_ms"])            # the marker lasts as long as the pool
        heal, wash = self._effect(TICK, 1), self._effect(TICK, 2)
        self.assertEqual((heal["type"], heal["implicit_target_a"]), (HEAL, TARGET_UNIT_TARGET_ALLY))
        self.assertEqual((wash["type"], wash["implicit_target_a"]), (SCRIPT_EFFECT, TARGET_UNIT_TARGET_ALLY))
        tick = int(self.spells[TICK]["attributes"])
        self.assertTrue(tick & ALLOW_CAST_WHILE_DEAD)
        self.assertTrue(int(self._raw(TICK)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT)   # the pool's sight decides
        pool_script = self._script("spell_bfd_item_cleansing_pool")
        for rule in ("GetDynobjOwner()", "AreaAllyHolds(AllyOf(wearer, target), pool->IsWithinLOSInMap(target))",
                     "DoCheckAreaTarget"):
            self.assertIn(rule, pool_script)
        ally = self.source.split("static AllyTarget AllyOf(", 1)[1].split("\n}\n", 1)[0]
        for rule in ("IsInSameRaidWith(player)", "wearer->IsHostileTo(unit)", "unit->IsCharmed()", "unit->IsAlive()"):
            self.assertIn(rule, ally)
        wash_script = self._script("spell_bfd_item_cleansing_pool_wash")
        for rule in ("ally->GetVisibleAuras()", "!application->IsPositive()", "PickWash(candidates.data(), "
                     "candidates.size(), urand(0, washable - 1))", "RemoveAurasDueToSpellByDispel(washedId, "
                     "GetSpellInfo()->Id, washed->GetCasterGUID(), wearer, 1)", "EFFECT_1,\n            "
                     "SPELL_EFFECT_SCRIPT_EFFECT"):
            self.assertIn(rule, wash_script)
        washable = self.header.split("constexpr bool Washable(", 1)[1].split("\n    }\n", 1)[0]
        for dispel in ("kDispelMagic", "kDispelPoison", "kDispelDisease"):
            self.assertIn(dispel, washable)
        self.assertNotIn("kDispelCurse", washable)                            # the curse stays

    def test_the_vials_use_is_positive_and_bots_press_it(self):
        """G14 A. SpellInfo::_IsPositiveEffect: no AURA_IS_DEBUFF attribute, no effect aimed at an enemy, the
        triggered pool positive (its own effects aimed at the caster's spot and the ally dynobject; its tick a heal
        on an ally). UseTrinketAction::UseTrinket presses a positive Use with an APPLY_AURA effect; a tank skips one
        with a damage taken increase, and this one has none."""
        use = self.spells[CLEAN_WATER]
        self.assertFalse(int(use.get("attributes") or 0) & (AURA_IS_DEBUFF | PASSIVE))
        effects = [self._effect(CLEAN_WATER, n) for n in range(1, len(self._effects(CLEAN_WATER)) + 1)]
        self.assertIn(APPLY_AURA, [e["type"] for e in effects])
        for spell_id in (CLEAN_WATER, POOL, TICK):
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & AURA_IS_DEBUFF, spell_id)
            for n in range(1, len(self._effects(spell_id)) + 1):
                entry = self._effect(spell_id, n)
                self.assertNotIn(entry["implicit_target_a"], NEGATIVE_TARGETS, (spell_id, n))
                self.assertNotIn(entry.get("implicit_target_b") or 0, NEGATIVE_TARGETS, (spell_id, n))
                self.assertNotEqual(entry["apply_aura"], MOD_DAMAGE_PERCENT_TAKEN, (spell_id, n))

    # --- the tiers ---------------------------------------------------------------------------------------------------

    def test_scaled_tiers(self):
        """The Cloak's family (the Equip and the absorb) and the Vial's (the Use, the pool, the tick): the absorb and
        the heal grow on the primary ratio; durations, ticks, radii, the threshold and the lockout stay. The Fang is
        no family: one spell for every tier."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        self.assertEqual(index.family(CLOAK), [CLOAK, DARK_PROTECTION])
        self.assertEqual(index.family(CLEAN_WATER), [CLEAN_WATER, POOL, TICK])
        for root in (CLOAK, CLEAN_WATER):
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self.assertIsNone(self.decls["bfd_hm_void_touched_fang"].spells[0].scale)
        # the hard mode ladder's ratios (the Uldaman, Dire Maul, Wailing Caverns and Razorfen Kraul tests', from the
        # replayed itemization tables)
        tiers = ((1.0545, 1.3667), (1.1091, 1.8444), (1.2545, 2.5111))
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, 1)}
        for ratio, rating_ratio in tiers:
            cloak = item_spell_copies.build_copies(index, [CLOAK, DARK_PROTECTION], remap, ratio, "test", rating_ratio)
            self.assertAlmostEqual(cloak[DARK_PROTECTION].effects[0].base_potency, 285.0 * ratio)
            self.assertEqual(cloak[DARK_PROTECTION].duration_ms, 8000, ratio)
            self.assertEqual(cloak[CLOAK].effects[0].base_points, 34, ratio)  # the threshold stays 35%
            vial = item_spell_copies.build_copies(index, [CLEAN_WATER, POOL, TICK], remap, ratio, "test",
                                                  rating_ratio)
            self.assertAlmostEqual(vial[TICK].effects[0].sp_potency, 13.0 * ratio)
            self.assertEqual((vial[CLEAN_WATER].cooldown_ms, vial[POOL].duration_ms, vial[POOL].effects[0].amplitude,
                              vial[POOL].effects[0].radius_yards), (120000, 10000, 2000, 8.0), ratio)
            self.assertEqual(vial[POOL].effects[0].trigger_spell, remap[TICK])   # each tier's pool, its own tick
            self.assertEqual(vial[CLEAN_WATER].effects[1].trigger_spell, remap[POOL])

    # --- the sizing --------------------------------------------------------------------------------------------------

    def _resolved(self, spell_id: int):
        from lib import potency  # noqa: PLC0415

        effect = self._decl_effect(spell_id)
        return potency.resolve(potency.PotencyEffect(
            sp_potency=effect.sp_potency or 0, ap_potency=effect.ap_potency or 0, kind=effect.potency_kind,
            t_ms=effect.time_basis_ms or 1500, base_potency=effect.base_potency,
            rebase_exempt=bool(effect.rebase_exempt)), 60)

    def test_hard_mode_sizing(self):
        """G-1 C: each effect worth HARD_MODE_EFFECT_BUDGET times the stat budget its 0.7 discount removed, within
        10%: the Seep's average share of spell damage, the absorb once a lockout against the tank's incoming damage,
        the pool's heal on POOL_ALLIES allies."""
        self.assertEqual(HARD_MODE_EFFECT_BUDGET, 1.5)
        share = _budget_share(MINOR)
        stacks = seep_average_stacks(self.procs[FANG]["Chance"], self.procs[FANG]["Cooldown"] / 1000,
                                     self.spells[SEEP]["duration_ms"] / 1000, int(self._raw(SEEP)["CumulativeAura"]),
                                     SPELL_ATTEMPTS)
        seep = stacks * self._amount(SEEP) / 100
        absorb = self._resolved(DARK_PROTECTION)
        self.assertEqual(absorb.sp_coefficient, 0.0)                           # no spell power on the absorb
        cloak = absorb.level60_value / (self.spells[SPENT]["duration_ms"] / 1000) / TANK_INCOMING
        heal = self._resolved(TICK)
        per_tick = heal.level60_value + heal.sp_coefficient * SIZING_SP
        ticks = self.spells[POOL]["duration_ms"] // self._effect(POOL)["amplitude"]
        vial = per_tick * ticks * POOL_ALLIES / (self.spells[CLEAN_WATER]["cooldown_ms"] / 1000) / HPS
        for name, got in (("Void-touched Fang (Shadow Seep)", seep), ("Cloak of Dark Protection", cloak),
                          ("Vial of Clean Water (the heal)", vial)):
            self.assertLessEqual(abs(got / share - 1.0), SIZING_TOLERANCE, f"{name}: {got:.4f} against {share:.4f}")

    def test_seep_stacks_model(self):
        """The Markov model against its limits: a proc on every cast with no cooldown holds the cap; a chance so low a
        stack never meets the next proc averages under 1 stack."""
        self.assertAlmostEqual(seep_average_stacks(100.0, 0.0, 10.0, 3, 10.0), 3.0, places=2)
        self.assertLess(seep_average_stacks(0.1, 0.0, 10.0, 3, 2 / 3), 0.1)
        self.assertGreater(seep_average_stacks(30.0, 2.0, 10.0, 3, 2 / 3), 2.0)

    def test_no_tiny_visible_numbers(self):
        """G-1 C: no hard mode potency below 3; the Seep's percent a rank series (1 / 2 / 3%: mem round visible
        numbers), the threshold a multiple of 5."""
        for spell_id in DECLARED:
            for effect in self._effects(spell_id):
                for value in (effect.ap_potency, effect.sp_potency, effect.base_potency):
                    if value:
                        self.assertGreaterEqual(value, 3.0, spell_id)
        self.assertEqual(self._amount(CLOAK) % 5, 0)
        self.assertEqual(self._amount(SEEP) * int(self._raw(SEEP)["CumulativeAura"]), 3)

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestTierIds", "TestFangRollsOnce", "TestSeep", "TestCloak", "TestPoolFilter",
                     "TestWash", "TestVialUse"):
            self.assertIn(f"    {name}();", text, name)


if __name__ == "__main__":
    unittest.main()
