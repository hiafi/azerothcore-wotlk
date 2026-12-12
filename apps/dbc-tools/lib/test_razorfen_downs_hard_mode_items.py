"""
The Razorfen Downs hard mode items (the Razorfen Downs gear stage, RFDG-HM: Amnennar's three, The Long Cold):
source/items/razorfen_downs_hard_mode.py, their effects in source/items/razorfen_downs_hard_mode_effects.py and the
scripts in modules/mod-dungeon-bosses (src/RazorfenDowns/razorfen_downs_hard_mode_items.cpp,
RazorfenDownsHardModeItemsLogic.h, the shared RazorfenDownsItemsCommon.h and RazorfenDownsItemsEngine.h). No creature
(301376 stays spare).

Checks:
  - the list: the dungeon doc's hard mode rows (docs/dungeons/razorfen-downs-rework.md ## Loot, "Hard mode: Amnennar
    the Coldbringer, The Long Cold"; copied below because docs/ is not in every checkout: set
    RAZORFEN_DOWNS_GEAR_DOCS_DIR to a docs/ checkout to compare them from a worktree; the test appends dungeons/
    itself), the tracker (docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Downs") agrees, all new on the hard mode
    ladder, Bind on Pickup, unique-equipped, the doc's primary and secondaries, the names free in item_template (our
    own minted entries excepted), the sockets (G15 A: red +4 Haste on the Greaves and the Rimeblade, red +4 Crit on the
    Shroud), the declared multiplier, and every shape stat on every materialized tier;
  - the look donors: a stock item of the doc's type and slot, never another declaration's base or look (the list files
    included), a quest reward alter, one of the list's 18 stock entries, the two BWL ids on the T2 donor checklist, or
    an item an unbuilt design's doc names (Maraudon, the T1 raids and sets; skipped without docs/);
  - the effect spells sit in the `razorfen_downs_items` reservation's hard mode slice, the C++ header names the same
    ids, every scripted_by() name is a script razorfen_downs_hard_mode_items.cpp registers (`spell_rfd_item_`);
  - each item carries its spell with the right trigger; the Rimeblade and the Shroud scaled ("budget"), the Greaves one
    spell for every tier (a percent, G16 A);
  - damage from base potency only (rebase exempt, a flat amount per item level, G8 A), the coat from spell power
    potency (absorb kind) with its script adding the spell power part, every triggered spell has a range, every tooltip
    placeholder is expanded, EquippedItemClass -1, payouts never proc, every proc aura has an explicit spell_proc row
    that passes the spell_proc lint (generate's spell lints do not run under --only items), the Rimeblade reads "your
    damaging spells" as the Razorfen Kraul Jawbone does (U12 A) with crits only;
  - the Greaves (G2 A): the cut, its tick, the unit hook that holds the cut through stacks, the restore outside the
    aura removal, shared slows left alone;
  - the numbers (G4, G12, G13, G16 A) and the scripts' rules (filters before the one check or roll, the item-cast
    check, the splash and ally filters);
  - the tier copies: the nova's two potencies and the coat grow on the primary ratio; the radius, the cap, the
    cooldowns and the coat's length stay;
  - the sizing (the Zul'Gurub G-1 C method): each damage or absorb effect worth HARD_MODE_EFFECT_BUDGET (1.5) times
    the stat budget its 0.7 discount removed, within 10%.

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
name check leaves out the entries item_ids.lock mints for these keys.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_hard_mode_items.py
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
from lib.dsl import RANGE_SELF  # noqa: E402
from lib.dsl.items import Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
HEADER = MODULE_DIR / "RazorfenDownsHardModeItemsLogic.h"
COMMON = MODULE_DIR / "RazorfenDownsItemsCommon.h"
SCRIPT = MODULE_DIR / "razorfen_downs_hard_mode_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "razorfen_downs_hard_mode_items_test.cpp"
NPCS = TOOL_ROOT / "source" / "npcs" / "razorfen_downs"
DOCS_DIR = Path(os.environ.get("RAZORFEN_DOWNS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "razorfen-downs-rework.md"
TRACKER = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
# unbuilt designs whose named items no look may borrow (HANDOFF section 3.3, rule b)
UNBUILT_DOCS = tuple(DOCS_DIR / "dungeons" / name for name in (
    "maraudon-rework.md", "raid-loot-t1.md", "raid-sets-t1.md"))
BWL_T2_DONORS = {19339, 19342}      # the T2 donor checklist's two BWL ids (HANDOFF section 3.3, rule b)
EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "razorfen_downs_hard_mode_effects.py"
ITEM_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
QUEST_REWARDS_LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
# G-1 C: the one sizing constant, read from the effects module's source (importing it outside a registry load would
# declare its spells twice).
HARD_MODE_EFFECT_BUDGET = float(re.search(r"^HARD_MODE_EFFECT_BUDGET = ([0-9.]+)$", EFFECTS_FILE.read_text(),
                                          re.M).group(1))

(GREAVES, RIMEBLADE, NOVA, SHROUD, COAT) = range(218890, 218895)
DECLARED = range(GREAVES, COAT + 1)
HM_SLICE = range(218890, 218915)
FX_SLICE = range(218860, 218890)
RESERVATION = range(218860, 218940)
JAWBONE = 218690   # the Razorfen Kraul hard mode Jawbone of the Risen Crone: "your damaging spells" (U12 A)
GEYSER_STONE = 218760   # the Blackfathom Deeps Geyser Stone: "your helpful spells" (G4 A)

APPLY_AURA = 6
SCHOOL_DAMAGE = 2
PROC_TRIGGER_SPELL = 42
PERIODIC_DUMMY = 226
SCHOOL_ABSORB = 69
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_UNIT_TARGET_ALLY = 21
TARGET_DEST_TARGET_ENEMY = 53
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
NO_REFLECTION = 0x00000080
IGNORE_LINE_OF_SIGHT = 0x00000004
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000

HM_TITLE = "**Hard mode: Amnennar the Coldbringer, The Long Cold**"
# razorfen-downs-rework.md ## Loot, the hard mode table, copied: key -> (name, item_template class, subclass,
# InventoryType, the doc's stats in order (Stamina left out)).
DOC_LIST = {
    "rfd_hm_longclimb_greaves": ("Longclimb Greaves", 4, 4, 8, ("Strength", "Mastery", "Versatility")),
    "rfd_hm_rimeblade_of_the_coldbringer": ("Rimeblade of the Coldbringer", 2, 7, 13, ("Intellect", "Haste")),
    "rfd_hm_shroud_of_the_frost_spectre": ("Shroud of the Frost Spectre", 4, 1, 16, ("Spirit", "Crit", "Mastery")),
}
# key -> (sockets, bonus): G15 A, one red socket each; +4 Haste on the Greaves (Mastery takes Haste) and the Rimeblade,
# +4 Crit on the Shroud
SOCKETS = {
    "rfd_hm_longclimb_greaves": ((Socket.RED,), 3267),
    "rfd_hm_rimeblade_of_the_coldbringer": ((Socket.RED,), 3267),
    "rfd_hm_shroud_of_the_frost_spectre": ((Socket.RED,), 2874),
}
# key -> (budget_mult, extra_dps): HM_SOCKETED_THIN_MULT on the socketed one-hander with an effect
MULTIPLIERS = {
    "rfd_hm_rimeblade_of_the_coldbringer": (0.6, None),
}
# key -> the look donor (verified live by test_type_and_slot_follow_the_look)
DONORS = {
    "rfd_hm_longclimb_greaves": 13070,              # Sapphiron's Scale Boots
    "rfd_hm_rimeblade_of_the_coldbringer": 19110,   # Cold Forged Blade
    "rfd_hm_shroud_of_the_frost_spectre": 20361,    # 63 Green Frost Shroud (a placeholder item: look only)
}
# the list's 18 stock entries (HANDOFF section 1.3): no look borrows one (rule d)
LIST_STOCK_ENTRIES = {10760, 10766, 10775, 10776, 10777, 10769, 10770, 10771, 10772, 10774, 10758, 10767, 10768,
                      10761, 10762, 10763, 10764, 10765}
# key -> (spell, trigger, scale)
ITEM_SPELLS = {
    "rfd_hm_longclimb_greaves": (GREAVES, SpellTrigger.ON_EQUIP, None),
    "rfd_hm_rimeblade_of_the_coldbringer": (RIMEBLADE, SpellTrigger.ON_EQUIP, "budget"),
    "rfd_hm_shroud_of_the_frost_spectre": (SHROUD, SpellTrigger.ON_EQUIP, "budget"),
}
SCRIPTS = {
    (GREAVES, "spell_rfd_item_longclimb_greaves"), (RIMEBLADE, "spell_rfd_item_rimeblade_of_the_coldbringer"),
    (NOVA, "spell_rfd_item_rimeblade_nova"), (SHROUD, "spell_rfd_item_shroud_of_the_frost_spectre"),
    (COAT, "spell_rfd_item_rime_coat"),
}
# The payouts: spells cast by a proc on others.
PAYOUTS = (NOVA, COAT)

# The sizing method (the Zul'Gurub STAGE-ZGG-FX1 report, G-1 C; the Blackfathom Deeps, Razorfen Kraul, Dire Maul and
# Wailing Caverns hard mode tests' constants): 0.3 x the 71 Epic item's full stat points (84 at 81 over the hard mode
# ladder's primary ratio 1.0545: 79.66) x the slot multiplier x 0.1% of output per point x the reference output, times
# HARD_MODE_EFFECT_BUDGET; heals and absorbs valued at 1,160 spell power, level 60.
SIZING_SP = 1160.0
FULL_POINTS_71 = 84 / 1.0545
MINOR = 0.5625                      # the one-hander and the cloak
DPS = 2700.0
HPS = 4000.0
SIZING_TOLERANCE = 0.10
SPELL_ATTEMPTS = 2 / 3              # damaging spells a second (the Zul'Gurub rate)
SPELL_CRIT = 0.20                   # the reference spell crit chance (module docstring, Sizing)
HELPFUL_ATTEMPTS = 0.65             # landed helpful spells a second (the healer trinket pass)
SIZED_OTHERS = 2                    # the AoE rule: sized for 3 enemies, the struck one and 2 others


def _budget_share(slot: float) -> float:
    """The G-1 C budget as a share of output (0.020 on a minor slot)."""
    return HARD_MODE_EFFECT_BUDGET * 0.3 * FULL_POINTS_71 * slot * 0.001


def _shape_words(name: str | None) -> tuple:
    return () if name is None else tuple(name.replace(" (Solo)", "").split("/"))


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


class RazorfenDownsHardModeItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in HM_SLICE}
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
        all_hm = {e["id"] for e in self.reg.item_declarations if e["id"].startswith("rfd_hm_")}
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
            self.assertEqual(_shape_words(decl.primary), stats[:1], key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(stats[1:]), key)

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set RAZORFEN_DOWNS_GEAR_DOCS_DIR)")
    def test_the_doc_table(self):
        """The copied table above equals the dungeon doc's hard mode rows (names and stats, in order)."""
        rows = _hard_mode_rows(DOC.read_text())
        self.assertEqual({name: row[2] for name, row in rows.items()},
                         {name: stats for name, _, _, _, stats in DOC_LIST.values()})

    @unittest.skipUnless(TRACKER.is_file(), "docs/ is not in this checkout (set RAZORFEN_DOWNS_GEAR_DOCS_DIR)")
    def test_the_tracker_agrees(self):
        """dungeon-loot-vanilla.md's Razorfen Downs hard mode table equals the hub's, row for row."""
        section = TRACKER.read_text().split("### Razorfen Downs", 1)[1]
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
        source/items, the two list files included), a quest reward alter (quest_rewards.lock), one of the list's 18
        stock entries, or one of the two BWL ids on the T2 donor checklist."""
        self.assertEqual(len(set(DONORS.values())), len(DONORS))
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & _quest_reward_alters(), "a donor a quest reward alters")
        self.assertFalse(set(DONORS.values()) & LIST_STOCK_ENTRIES, "a donor of the list's stock entries")
        self.assertFalse(set(DONORS.values()) & BWL_T2_DONORS, "a BWL id on the T2 donor checklist")

    @unittest.skipUnless(all(p.is_file() for p in UNBUILT_DOCS),
                         "docs/ is not in this checkout (set RAZORFEN_DOWNS_GEAR_DOCS_DIR)")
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

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows: every doc stat has at least one point on every tier."""
        assert_shape_stats_on_every_tier(self, self.decls)

    # --- the effects ---------------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservation(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_downs_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(RESERVATION))
        self.assertFalse(set(DECLARED) & set(FX_SLICE))
        # no creature: 301376 stays spare, and this WP writes no npcs file
        self.assertFalse((NPCS / "hard_mode_items.py").exists())
        self.assertNotIn("NPC_", self.header)

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_LONGCLIMB_GREAVES": GREAVES, "SPELL_RIMEBLADE_OF_THE_COLDBRINGER": RIMEBLADE,
            "SPELL_RIMEBLADE_FROST_NOVA": NOVA, "SPELL_SHROUD_OF_THE_FROST_SPECTRE": SHROUD, "SPELL_RIME_COAT": COAT,
        })
        self.assertIn(f"kSpellsHardModeDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        common = COMMON.read_text()
        self.assertIn(f"kSpellsRazorfenDownsItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", common)
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", common)
        self.assertIn('#include "RazorfenDownsItemsCommon.h"', self.header)    # the shared rules, not a copy
        for copied in ("struct CastStamp", "constexpr bool TakeRoll(", "struct PayoutTarget", "struct AllyTarget",
                       "struct HelpfulCast"):
            self.assertNotIn(copied, self.header, copied)
        # the one engine glue header (BFDG-R N3): no file-static copies of its helpers
        self.assertIn('#include "RazorfenDownsItemsEngine.h"', self.source)
        for glue in ("static PayoutTarget StateOf(", "static AllyTarget AllyOf(", "static ProcCast CastOf(",
                     "static CastStamp StampOf(", "static uint64 NowMs("):
            self.assertNotIn(glue, self.source, glue)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            GREAVES: "Longclimb Greaves", RIMEBLADE: "Rimeblade of the Coldbringer", NOVA: "Frost Nova",
            SHROUD: "Shroud of the Frost Spectre", COAT: "Rime Coat",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in HM_SLICE}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_rfd_item_") for name in registered))
        self.assertIn("void AddSC_razorfen_downs_hard_mode_items()", self.source)
        self.assertIn("new RazorfenDownsLongclimbHook();", self.source)   # the Greaves's unit hook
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

    def test_damage_and_absorb_come_from_potency(self):
        """G8 A: the nova a flat amount per item level (base potency only, rebase exempt, no spell power or attack
        power), the coat on spell power potency (absorb kind); the coat's spell power is added by its script (an
        absorb gets none from the engine)."""
        for n, potency in ((1, 145.0), (2, 72.5)):
            effect = self._decl_effect(NOVA, n)
            self.assertEqual((effect.potency_kind, effect.base_potency, effect.sp_potency or 0, effect.ap_potency or 0),
                             ("direct", potency, 0, 0), n)
            self.assertTrue(effect.rebase_exempt, n)
            self.assertTrue(self._effect(NOVA, n).get("_potency"), n)
        self.assertEqual(self._decl_effect(NOVA, 2).base_potency * 2, self._decl_effect(NOVA, 1).base_potency)  # half
        coat = self._decl_effect(COAT)
        self.assertEqual((coat.potency_kind, coat.sp_potency, coat.ap_potency or 0, coat.base_potency),
                         ("absorb", 36.0, 0, None))
        self.assertEqual(self._effect(COAT)["misc_value"], 127)        # every school
        coat_script = self._script("spell_rfd_item_rime_coat")
        for rule in ("Effects[aurEff->GetEffIndex()].BonusMultiplier",
                     "wearer->SpellBaseHealingBonusDone(spellInfo->GetSchoolMask())", "CoatAbsorb(amount,",
                     "canBeRecalculated = false", "DoEffectCalcAmount"):
            self.assertIn(rule, coat_script)
        # no heal, no other damage
        for spell_id in (GREAVES, RIMEBLADE, SHROUD, COAT):
            for effect in self._effects(spell_id):
                self.assertNotEqual(int(effect.type), SCHOOL_DAMAGE, spell_id)

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        self.assertTrue(int(self._raw(NOVA)["AttributesEx"]) & NO_REFLECTION)
        self.assertTrue(int(self._raw(NOVA)["AttributesEx3"]) & ALWAYS_HIT)
        # neither proc row takes triggered spells (a triggered hit or heal rolls nothing)
        for spell_id in (RIMEBLADE, SHROUD):
            self.assertFalse(int(self.procs[spell_id]["AttributesMask"]) & 0x2, spell_id)

    def test_triggered_spells_have_a_range(self):
        for spell_id in (NOVA, COAT):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)   # at another unit
        for spell_id in (GREAVES, RIMEBLADE, SHROUD):
            self.assertEqual(self.spells[spell_id]["range_yards"], RANGE_SELF, spell_id)   # on the wearer

    def test_tooltips(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
        self.assertEqual(self._description(GREAVES), "Movement slowing effects on you are $s1% weaker.")
        self.assertIn("Your critical strikes with damaging spells set off a Frost Nova on the target",
                      self._description(RIMEBLADE))
        self.assertIn("other enemies in combat within $218892a2 yd", self._description(RIMEBLADE))
        self.assertIn("Your helpful spells have a chance to coat the target in rime", self._description(SHROUD))
        self.assertIn("damage for $218894d", self._description(SHROUD))
        self.assertNotIn("Frozen", self._description(SHROUD) + self.spells[COAT]["name"])   # Amnennar's root's name
        # typed numbers never, except the cap (a MaxTargets column has no token)
        for spell_id in DECLARED:
            self.assertNotRegex(self._description(spell_id), r"(?<![$\w.])\d+(?: sec| yd|%)", spell_id)

    def test_proc_rows(self):
        self.assertEqual(set(self.procs), {RIMEBLADE, SHROUD})
        want = {
            RIMEBLADE: (0x11000, 0x1, 0x2, 0x2, 100.0, 6000),     # landed harmful spells, crits only (U12 A, G12 A)
            SHROUD: (0x4400, 0x6, 0x2, 0x3, 25.0, 10000),         # landed helpful spells (G4 A)
        }
        for spell_id, row in self.procs.items():
            got = (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["Chance"],
                   row["Cooldown"])
            self.assertEqual(got, want[spell_id], spell_id)
            self.assertEqual((row["SpellFamilyName"], row["Charges"], row["ProcsPerMinute"]), (0, 0, 0.0), spell_id)
            # the Spell.dbc columns say the same
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (want[spell_id][0], int(want[spell_id][4])), spell_id)
        # the Greaves: no proc (a periodic aura)
        self.assertNotIn("ProcTypeMask", self._raw(GREAVES))

    def test_proc_rows_pass_the_spell_proc_lint(self):
        # generate's spell lints run only on the full path (not under --only items).
        from lib import lint  # noqa: PLC0415
        mine = [r for r in self.reg.spell_procs if int(r["SpellId"]) in HM_SLICE]
        self.assertEqual(len(mine), 2)
        self.assertEqual(lint.check_spell_proc_rows(mine, {}, allow={}), [])

    def test_damaging_and_helpful_spells_read_as_their_precedents(self):
        """U12 A: the Rimeblade reads "your damaging spells" as the Razorfen Kraul Jawbone of the Risen Crone does
        (flags, type and phase; its hit mask is crits only). G4 A: the Shroud reads "your helpful spells" as the
        Blackfathom Deeps Geyser Stone does (flags, type, phase and hit mask)."""
        jawbone = [r for r in self.reg.spell_procs if int(r["SpellId"]) == JAWBONE]
        self.assertEqual(len(jawbone), 1)
        for column in ("ProcFlags", "SpellTypeMask", "SpellPhaseMask"):
            self.assertEqual(self.procs[RIMEBLADE][column], jawbone[0][column], column)
        geyser = [r for r in self.reg.spell_procs if int(r["SpellId"]) == GEYSER_STONE]
        self.assertEqual(len(geyser), 1)
        for column in ("ProcFlags", "SpellTypeMask", "SpellPhaseMask", "HitMask"):
            self.assertEqual(self.procs[SHROUD][column], geyser[0][column], column)

    # --- the numbers and the scripts ---------------------------------------------------------------------------------

    def test_longclimb_greaves(self):
        """G2 A (user 2026-12-12): every slow 30% weaker, an MDB hook; the same percent on every tier (G16 A)."""
        greaves = self.spells[GREAVES]
        self.assertTrue(int(greaves["attributes"]) & PASSIVE)
        cut = self._effect(GREAVES)
        self.assertEqual((cut["type"], cut["apply_aura"], self._amount(GREAVES), cut["amplitude"],
                          cut["implicit_target_a"]), (APPLY_AURA, PERIODIC_DUMMY, 30, 500, TARGET_UNIT_CASTER))
        self.assertEqual(greaves["duration_ms"], -1)
        self.assertIsNone(self.decls["rfd_hm_longclimb_greaves"].spells[0].scale)    # a percent: no copies
        script = self._script("spell_rfd_item_longclimb_greaves")
        for rule in ("SPELL_AURA_MOD_DECREASE_SPEED", "GreavesCut(SlowOf(wearer, effect))",
                     "CutSlowAmount(amount, CutPct())", "effect->ChangeAmount(cut, false)", "ReadSlow(",
                     "AuraEffectPeriodicFn(spell_rfd_item_longclimb_greaves::HandleTick, EFFECT_0,",
                     "SPELL_AURA_PERIODIC_DUMMY", "AfterEffectRemove", "wearer->m_Events.AddEventAtOffset("):
            self.assertIn(rule, script)
        # the sweep copies the list before ChangeAmount re-registers effects in it
        tick = script.split("void HandleTick", 1)[1].split("void HandleRemove", 1)[0]
        self.assertIn("std::vector<AuraEffect*> const effects(slows.begin(), slows.end());", tick)
        # the restore never runs inside the aura removal (build LESSONS K1): only from the event queue
        remove = script.split("void HandleRemove", 1)[1].split("void Register", 1)[0]
        self.assertNotIn("ChangeAmount", remove)
        self.assertIn("RestoreCuts(wearer, entries)", remove)
        # mark = false: the slow keeps the engine's recalculation flag (SetAmount would clear it)
        for call in re.findall(r"ChangeAmount\(([^;]*)\);", self.source):
            self.assertTrue(call.rstrip(")").endswith("false"), call)
        # the unit hook: after every aura apply, stack and refresh, on a Greaves wearer only
        hook = self.source.split("class RazorfenDownsLongclimbHook", 1)[1].split("\n};\n", 1)[0]
        for rule in ("UNITHOOK_ON_AURA_APPLY", "unit->IsPlayer()", "HasAura(SPELL_AURA_MOD_DECREASE_SPEED)",
                     "unit->GetAura(SPELL_LONGCLIMB_GREAVES)", "script->HoldAura(aura)"):
            self.assertIn(rule, hook)
        # shared slows are left alone: the owner, the aura type and the area rule
        slow_of = self.source.split("SlowEffect SlowOf(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("aura->GetType() == UNIT_AURA_TYPE", "aura->GetOwner() == wearer", "aura->IsArea()"):
            self.assertIn(rule, slow_of)
        cut_rule = self.header.split("constexpr bool GreavesCut(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("slow.decreaseSpeed", "slow.amount < 0", "slow.unitAura", "slow.ownedByWearer", "!slow.area"):
            self.assertIn(rule, cut_rule)

    def test_rimeblade_of_the_coldbringer(self):
        """G12 A: a passive proc on crits of landed damaging spells, a 6 sec internal cooldown, the nova on the struck
        enemy and half to up to 5 others in combat within 8 yd, no root."""
        self.assertTrue(int(self.spells[RIMEBLADE]["attributes"]) & PASSIVE)
        trigger = self._effect(RIMEBLADE)
        self.assertEqual((trigger["apply_aura"], trigger["trigger_spell"]), (PROC_TRIGGER_SPELL, NOVA))
        nova = self.spells[NOVA]
        first, splash = self._effect(NOVA, 1), self._effect(NOVA, 2)
        self.assertEqual((first["type"], first["implicit_target_a"]), (SCHOOL_DAMAGE, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual((splash["type"], splash["implicit_target_a"], splash["implicit_target_b"]),
                         (SCHOOL_DAMAGE, TARGET_DEST_TARGET_ENEMY, TARGET_UNIT_DEST_AREA_ENEMY))
        self.assertEqual(self._decl_effect(NOVA, 2).radius_yards, 8.0)          # the doc: "within 8 yd"
        self.assertEqual(int(self._raw(NOVA)["MaxTargets"]), 5)                 # at most 5, sized for 3
        self.assertTrue(int(self._raw(NOVA)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT)  # the struck enemy's sight
        self.assertEqual(len(self._effects(NOVA)), 2)                           # no root (G12 A)
        self.assertEqual(nova["duration_ms"], 0)
        check = self._script("spell_rfd_item_rimeblade_of_the_coldbringer")
        for rule in ("RimebladeSetsOff(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo), "
                     "critical,", "StateOf(wearer, eventInfo.GetActionTarget())",
                     "eventInfo.GetHitMask() & PROC_HIT_CRITICAL", "DoCheckProc"):
            self.assertIn(rule, check)
        rule = self.header.split("constexpr bool RimebladeSetsOff(", 1)[1].split("\n    }\n", 1)[0]
        for part in ("WearersOwnCast(cast)", "critical", "PayoutReaches(victim)", "TakeRoll(rolled, now)"):
            self.assertIn(part, rule)
        self.assertLess(rule.index("PayoutReaches"), rule.index("TakeRoll"))   # filters first (RKG-R m2)
        splash_script = self._script("spell_rfd_item_rimeblade_nova")
        for part in ("GetExplTargetUnit()", "NovaSplashHolds(StateOf(wearer, unit), unit == struck, "
                     "unit->IsWithinLOSInMap(struck))", "CappedCount(targets.size(), "
                     "GetSpellInfo()->MaxAffectedTargets)", "EFFECT_1, TARGET_UNIT_DEST_AREA_ENEMY"):
            self.assertIn(part, splash_script)

    def test_shroud_of_the_frost_spectre(self):
        """G4 A, G13 A: a passive proc on landed helpful spells, 25% with a 10 sec internal cooldown, the coat on the
        ally for 8 sec, one per wearer and target (a new proc refreshes it)."""
        self.assertTrue(int(self.spells[SHROUD]["attributes"]) & PASSIVE)
        trigger = self._effect(SHROUD)
        self.assertEqual((trigger["apply_aura"], trigger["trigger_spell"]), (PROC_TRIGGER_SPELL, COAT))
        coat = self.spells[COAT]
        absorb = self._effect(COAT)
        self.assertEqual((coat["duration_ms"], absorb["apply_aura"], absorb["implicit_target_a"]),
                         (8000, SCHOOL_ABSORB, TARGET_UNIT_TARGET_ALLY))
        self.assertFalse(int(coat.get("attributes") or 0) & (PASSIVE | AURA_IS_DEBUFF))
        self.assertEqual(int(coat["_spell"].dispel), 0)                 # an enemy cannot purge it
        self.assertEqual(int(self._raw(COAT).get("CumulativeAura", 0) or 0), 0)    # one coat, refreshed (G13 A)
        check = self._script("spell_rfd_item_shroud_of_the_frost_spectre")
        for rule in ("ShroudRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),",
                     "AllyOf(wearer, eventInfo.GetActionTarget())", "DoCheckProc"):
            self.assertIn(rule, check)
        rule = self.header.split("constexpr bool ShroudRolls(", 1)[1].split("\n    }\n", 1)[0]
        for part in ("IsHelpfulCast(helpful)", "AllyReaches(ally)", "TakeRoll(rolled, now)"):
            self.assertIn(part, rule)
        self.assertLess(rule.index("AllyReaches"), rule.index("TakeRoll"))

    # --- the tiers ---------------------------------------------------------------------------------------------------

    def test_scaled_tiers(self):
        """The Rimeblade's family (the Equip and the nova) and the Shroud's (the Equip and the coat): the potencies
        grow on the primary ratio; the radius, the cap, the internal cooldowns and the coat's length stay. The Greaves
        are no family: one spell for every tier."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        self.assertEqual(index.family(RIMEBLADE), [RIMEBLADE, NOVA])
        self.assertEqual(index.family(SHROUD), [SHROUD, COAT])
        for root in (RIMEBLADE, SHROUD):
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        # the hard mode ladder's ratios (the Blackfathom Deeps, Uldaman, Dire Maul, Wailing Caverns and Razorfen Kraul
        # tests', from the replayed itemization tables)
        tiers = ((1.0545, 1.3667), (1.1091, 1.8444), (1.2545, 2.5111))
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, 1)}
        for ratio, rating_ratio in tiers:
            blade = item_spell_copies.build_copies(index, [RIMEBLADE, NOVA], remap, ratio, "test", rating_ratio)
            self.assertAlmostEqual(blade[NOVA].effects[0].base_potency, 145.0 * ratio)
            self.assertAlmostEqual(blade[NOVA].effects[1].base_potency, 72.5 * ratio)
            self.assertEqual(blade[NOVA].effects[1].radius_yards, 8.0, ratio)
            self.assertEqual(blade[RIMEBLADE].effects[0].trigger_spell, remap[NOVA])   # each tier its own nova
            shroud = item_spell_copies.build_copies(index, [SHROUD, COAT], remap, ratio, "test", rating_ratio)
            self.assertAlmostEqual(shroud[COAT].effects[0].sp_potency, 36.0 * ratio)
            self.assertEqual(shroud[COAT].duration_ms, 8000, ratio)
            self.assertEqual(shroud[SHROUD].effects[0].trigger_spell, remap[COAT])

    # --- the sizing --------------------------------------------------------------------------------------------------

    def _resolved(self, spell_id: int, n: int = 1):
        from lib import potency  # noqa: PLC0415

        effect = self._decl_effect(spell_id, n)
        return potency.resolve(potency.PotencyEffect(
            sp_potency=effect.sp_potency or 0, ap_potency=effect.ap_potency or 0, kind=effect.potency_kind,
            t_ms=effect.time_basis_ms or 1500, base_potency=effect.base_potency,
            rebase_exempt=bool(effect.rebase_exempt)), 60)

    def test_hard_mode_sizing(self):
        """G-1 C: each effect worth HARD_MODE_EFFECT_BUDGET times the stat budget its 0.7 discount removed, within
        10%: the nova at SIZED_OTHERS + 1 enemies over its gap (the internal cooldown plus the wait for a crit), the
        coat once a gap (the internal cooldown plus the wait for the 25%) if it is spent."""
        self.assertEqual(HARD_MODE_EFFECT_BUDGET, 1.5)
        share = _budget_share(MINOR)
        first, splash = self._resolved(NOVA, 1), self._resolved(NOVA, 2)
        self.assertEqual((first.sp_coefficient, splash.sp_coefficient), (0.0, 0.0))   # no spell power on the nova
        nova = first.level60_value + SIZED_OTHERS * splash.level60_value
        nova_gap = self.procs[RIMEBLADE]["Cooldown"] / 1000 + 1 / (SPELL_CRIT * SPELL_ATTEMPTS)
        rimeblade = nova / nova_gap / DPS
        coat = self._resolved(COAT)
        absorb = coat.level60_value + coat.sp_coefficient * SIZING_SP
        coat_gap = self.procs[SHROUD]["Cooldown"] / 1000 + 1 / (self.procs[SHROUD]["Chance"] / 100 * HELPFUL_ATTEMPTS)
        shroud = absorb / coat_gap / HPS
        for name, got in (("Rimeblade of the Coldbringer (the nova at 3)", rimeblade),
                          ("Shroud of the Frost Spectre (the coat)", shroud)):
            self.assertLessEqual(abs(got / share - 1.0), SIZING_TOLERANCE, f"{name}: {got:.4f} against {share:.4f}")

    def test_no_tiny_visible_numbers(self):
        """G-1 C: no hard mode potency below 3; the Greaves's cut a multiple of 5 (mem round visible numbers)."""
        for spell_id in DECLARED:
            for effect in self._effects(spell_id):
                for value in (effect.ap_potency, effect.sp_potency, effect.base_potency):
                    if value:
                        self.assertGreaterEqual(value, 3.0, spell_id)
        self.assertEqual(self._amount(GREAVES) % 5, 0)

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestGreavesWhichSlows", "TestGreavesCutAmount", "TestGreavesThroughStacks",
                     "TestGreavesCasterlessRescale", "TestGreavesRestore", "TestRimebladeSetsOff", "TestNovaSplash",
                     "TestShroudRolls", "TestCoatAbsorb"):
            self.assertIn(f"    {name}();", text, name)


if __name__ == "__main__":
    unittest.main()
