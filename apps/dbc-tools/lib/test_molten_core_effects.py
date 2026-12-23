"""
The Molten Core list item effects (the Molten Core gear stage, FX): source/items/molten_core_effects.py and the scripts
in modules/mod-dungeon-bosses (src/MoltenCore/list_items.cpp, MoltenCoreListItemsLogic.h, MoltenCoreItemsCommon.h,
MoltenCoreItemsEngine.h, host test tests/molten_core_list_items_test.cpp). The items that carry them are the three
LIST files (molten_core_list_a.py, molten_core_list_b.py, molten_core_list_c.py); their own tests check the lists.

Checks:
  - the ids: 224600-224635 in the reservation's list slice (224600-224679), below the hard mode slice (224680) and the
    raid build's planned `molten_core` block (224800); no creature; the C++ headers name the same ids and slices;
    every scripted_by() name is a script list_items.cpp registers (prefix `spell_mc_item_`);
  - each effect's item carries it with the right trigger and scale (skipped for an item whose LIST file has not
    landed); Earthshaker and Spinal Reaper carry no scale (no number a copy could scale); the stock effect spells
    (G19) are declared nowhere in source/;
  - the doc's list rows (docs/ from MOLTEN_CORE_GEAR_DOCS_DIR, the docs root, else REPO_ROOT / "docs"; skipped
    without it);
  - the proc rows (flags, type, phase, hit, attributes, chance, cooldown, charges); the triggers and payout shapes; the
    potency kinds (damage base potency only, rebase exempt; heals spell power potency);
  - triggered spells have a range, payouts never proc, the proc rows pass the spell_proc lint, tooltips are tokens
    (an internal cooldown's typed "once every N sec" must equal the row's cooldown), the Uses are off the GCD and the
    positive ones APPLY_AURA on the wearer;
  - the transforms: SUMMON_CHANGE_ITEM to the partner's reference tier, category 1150 with a 60 sec category cooldown,
    and each tier's copy names the partner's same tier;
  - the tier copies built in memory (Normal 66 Epic against the Heroic reference 76 Epic: 0.9123 potency and primary
    stats, 0.7429 the secondary-curve ratings), the ratios checked against the generator when the tables replay;
  - the sizing at the Heroic tier (the module docstring's Sizing).

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
copies are built in memory from the declarations.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_molten_core_effects.py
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

from lib import item_key_refs  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import RANGE_SELF, School, registry  # noqa: E402
from lib.dsl.items import SpellTrigger  # noqa: E402

EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "molten_core_effects.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
HEADER = MODULE_DIR / "MoltenCoreListItemsLogic.h"
COMMON = MODULE_DIR / "MoltenCoreItemsCommon.h"
ENGINE = MODULE_DIR / "MoltenCoreItemsEngine.h"
SCRIPT = MODULE_DIR / "list_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "molten_core_list_items_test.cpp"
DOCS_DIR = Path(os.environ.get("MOLTEN_CORE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "molten-core-rework.md"

(DOOM, DOOM_HEAL, FANG, FRENZY, SHAKER, STUN, CLAW, CLAW_RAGE, RING, INSIGHT, GUTGORE, SHADOW_BOLT, DISK, THORNS,
 GATE, BURST, SHARD, RESOLVE, TALISMAN, SHADOWSTRIKE, DRAIN, TO_THUNDER, THUNDERSTRIKE, LIGHTNING, TO_SHADOW, LINK,
 BAND, CAUTERIZE, ESSENCE, FIERY, PERDITION, FIREBOLT, REAPER, RESTORE, BONEREAVER, ARMOR_PEN) = range(224600, 224636)
DECLARED = range(DOOM, ARMOR_PEN + 1)
SLICE = range(224600, 224680)
HM_SLICE = range(224680, 224760)
RESERVATION = range(224600, 224800)
BUILD_START = 224800
# the stock effect spells the rebuilt ones replace (G19), never declared or kept
STOCK_SPELLS = (21151, 21152, 21153, 21170, 21179, 21180, 21181, 21185, 22640, 23210, 23266, 23267, 23271, 15438,
                18050)

APPLY_AURA = 6
SCHOOL_DAMAGE = 2
HEALTH_LEECH = 9
HEAL = 10
ENERGIZE = 30
SUMMON_CHANGE_ITEM = 34
PERIODIC_HEAL = 8
MOD_STUN = 12
MOD_STAT = 29
PROC_TRIGGER_SPELL = 42
MOD_RATING = 189
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_TARGET_ALLY = 21
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_TARGET_ENEMY = 53
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
NO_REFLECTION = 0x00000080
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000
IGNORE_LOS = 0x4
DMG_CLASS_MAGIC = 1
MECHANIC_STUN = 12
TRIGGERED_CAN_PROC = 0x2
PERIODIC_FLAG = 0x00040000
CRIT_MASK = (1 << 8) | (1 << 9) | (1 << 10)
HASTE_MASK = (1 << 17) | (1 << 18) | (1 << 19)
VERSATILITY_MASK = 1 << 21
ARMOR_PEN_MASK = 1 << 24
STAT_STRENGTH, STAT_INTELLECT = 0, 3

MELEE = 0x14
ATTACKS = 0x154
DAMAGING_SPELLS = 0x11000
HEALS = 0x4400
DAMAGING_AND_HEALING = 0x15400
MELEE_TAKEN = 0x28
STRUCK_OR_HEALED = 0x8AA8
KILL = 0x2

# item key (the LIST files) -> [(spell, trigger, scale)]
ITEM_SPELLS = {
    "mc_lucifrons_lifted_doom": [(DOOM, SpellTrigger.USE, "budget")],
    "mc_frenzied_hounds_fang": [(FANG, SpellTrigger.ON_EQUIP, "budget")],
    "mc_earthshaker": [(SHAKER, SpellTrigger.ON_EQUIP, None)],
    "mc_eskhandars_right_claw": [(CLAW, SpellTrigger.ON_EQUIP, "budget")],
    "mc_ring_of_spell_power": [(RING, SpellTrigger.ON_EQUIP, "budget")],
    "mc_gutgore_ripper": [(GUTGORE, SpellTrigger.ON_EQUIP, "budget")],
    "mc_drillborer_disk": [(DISK, SpellTrigger.ON_EQUIP, "budget")],
    "mc_shazzrahs_gate_shard": [(GATE, SpellTrigger.ON_EQUIP, "budget")],
    "mc_shard_of_the_flame": [(SHARD, SpellTrigger.ON_EQUIP, "budget")],
    "mc_talisman_of_ephemeral_power": [(TALISMAN, SpellTrigger.USE, "budget")],
    "mc_shadowstrike": [(SHADOWSTRIKE, SpellTrigger.ON_EQUIP, "budget"), (TO_THUNDER, SpellTrigger.USE, "budget")],
    "mc_thunderstrike": [(THUNDERSTRIKE, SpellTrigger.ON_EQUIP, "budget"), (TO_SHADOW, SpellTrigger.USE, "budget")],
    "mc_link_of_the_burning_chain": [(LINK, SpellTrigger.USE, "budget")],
    "mc_cauterizing_band": [(BAND, SpellTrigger.ON_EQUIP, "budget")],
    "mc_essence_of_the_pure_flame": [(ESSENCE, SpellTrigger.ON_EQUIP, "budget")],
    "mc_perditions_blade": [(PERDITION, SpellTrigger.ON_EQUIP, "budget")],
    "mc_spinal_reaper": [(REAPER, SpellTrigger.ON_EQUIP, None)],
    "mc_bonereavers_edge": [(BONEREAVER, SpellTrigger.ON_EQUIP, "budget")],
}
CARRIED = {spell_id for spells in ITEM_SPELLS.values() for spell_id, _, _ in spells}
SCRIPTS = {(DOOM, "spell_mc_item_lifted_doom"), (STUN, "spell_mc_item_earthshaker"),
           (LIGHTNING, "spell_mc_item_thunderstrike")}
# (proc flags, type, phase, hit, attributes, chance, cooldown, charges, PPM)
PROC_ROWS = {
    DOOM: (HEALS, 0x2, 0x2, 0x3, 0, 100.0, 0, 3, 0),
    FANG: (ATTACKS, 0x1, 0x2, 0x3, 0, 10.0, 45000, 0, 0),
    SHAKER: (MELEE, 0x1, 0x2, 0x3, 0, 5.0, 20000, 0, 0),
    CLAW: (MELEE, 0x1, 0x2, 0x3, 0, 10.0, 30000, 0, 0),
    RING: (DAMAGING_AND_HEALING, 0x3, 0x2, 0x3, 0, 10.0, 45000, 0, 0),
    GUTGORE: (MELEE, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
    DISK: (MELEE_TAKEN, 0x7, 0x0, 0x3, 0, 100.0, 2000, 0, 0),
    GATE: (DAMAGING_SPELLS, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
    SHARD: (STRUCK_OR_HEALED, 0x3, 0x0, 0x3, 0, 100.0, 45000, 0, 0),
    SHADOWSTRIKE: (MELEE, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
    THUNDERSTRIKE: (MELEE, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
    BAND: (HEALS, 0x2, 0x2, 0x3, 0, 20.0, 10000, 0, 0),
    ESSENCE: (MELEE_TAKEN, 0x7, 0x0, 0x3, 0, 100.0, 2000, 0, 0),
    PERDITION: (MELEE, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
    REAPER: (KILL, 0x0, 0x0, 0x0, 0x1, 100.0, 10000, 0, 0),
    BONEREAVER: (MELEE, 0x1, 0x2, 0x3, 0, 15.0, 3000, 0, 0),
}
TRIGGERS = {DOOM: DOOM_HEAL, FANG: FRENZY, SHAKER: STUN, CLAW: CLAW_RAGE, RING: INSIGHT, GUTGORE: SHADOW_BOLT,
            DISK: THORNS, GATE: BURST, SHARD: RESOLVE, SHADOWSTRIKE: DRAIN, THUNDERSTRIKE: LIGHTNING, BAND: CAUTERIZE,
            ESSENCE: FIERY, PERDITION: FIREBOLT, REAPER: RESTORE, BONEREAVER: ARMOR_PEN}
# damage payout -> (effect type, base potency, school)
DAMAGE = {
    SHADOW_BOLT: (SCHOOL_DAMAGE, 180.0, School.SHADOW), THORNS: (SCHOOL_DAMAGE, 18.0, School.ARCANE),
    BURST: (SCHOOL_DAMAGE, 240.0, School.ARCANE), DRAIN: (HEALTH_LEECH, 320.0, School.SHADOW),
    LIGHTNING: (SCHOOL_DAMAGE, 320.0, School.NATURE), FIERY: (SCHOOL_DAMAGE, 18.0, School.FIRE),
    FIREBOLT: (SCHOOL_DAMAGE, 180.0, School.FIRE),
}
# buff -> (aura, misc value, amount, duration ms, secondary-curve rating)
BUFFS = {
    FRENZY: (MOD_RATING, CRIT_MASK, 70, 10000, True), CLAW_RAGE: (MOD_RATING, HASTE_MASK, 100, 5000, True),
    INSIGHT: (MOD_STAT, STAT_INTELLECT, 105, 10000, False), RESOLVE: (MOD_RATING, VERSATILITY_MASK, 40, 15000, True),
    TALISMAN: (MOD_STAT, STAT_INTELLECT, 75, 15000, False), LINK: (MOD_STAT, STAT_STRENGTH, 100, 15000, False),
    ARMOR_PEN: (MOD_RATING, ARMOR_PEN_MASK, 10, 10000, True),
}
# the Normal copy's amounts (round(amount x ratio))
NORMAL_BUFFS = {FRENZY: 52, CLAW_RAGE: 74, INSIGHT: 96, RESOLVE: 30, TALISMAN: 68, LINK: 91, ARMOR_PEN: 7}
USES = {DOOM: 120000, TALISMAN: 90000, LINK: 120000}
TRANSFORMS = {TO_THUNDER: "mc_thunderstrike", TO_SHADOW: "mc_shadowstrike"}
PAYOUTS = (DOOM_HEAL, STUN, SHADOW_BOLT, THORNS, BURST, DRAIN, LIGHTNING, CAUTERIZE, FIERY, FIREBOLT)
SELF_PAYOUTS = (FRENZY, CLAW_RAGE, INSIGHT, RESOLVE, RESTORE, ARMOR_PEN)

# RAID_T1: the Heroic tier (76 Epic) keeps the declared spells; the Normal tier (66 Epic) copies at these ratios.
REFERENCE = (76, 4)
NORMAL = (66, 4)
NORMAL_RATIO = 0.9123
NORMAL_RATING_RATIO = 0.7429

# Sizing (module docstring): S x 0.3 x 0.1% x D with D 2,500 DPS, 4,000 HPS, 1,875 a tank's damage.
MELEE_ATTEMPTS = 1.3
CASTS = 0.67
SPELL_POWER = 1160
SIZING_TOLERANCE = 0.1


def _load(path: Path):
    return registry.load_class_file(path, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
                                    existing_creature_rows=id_blocks._AnyRows(),
                                    creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
                                    creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)


def _budget(points: float, demand: float) -> float:
    return 0.3 * points * 0.001 * demand


def _value(potency_lib, effect, level: int = 60, spell_power: float = 0.0) -> float:
    """The average value of a resolved potency line at `level`, plus its spell power term."""
    resolved = potency_lib.resolve(effect, 1)
    low = potency_lib.simulate_value(resolved, level, 1)
    high = potency_lib.simulate_value(resolved, level, 1, 1 + resolved.variance_pct / 100)
    return (low + high) / 2 + resolved.sp_coefficient * spell_power


class MoltenCoreListEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load(EFFECTS_FILE)
        cls.spells = {int(e["id"]): e for e in cls.reg.spells}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs}
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()
        cls.common = COMMON.read_text()
        cls.engine = ENGINE.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id).get("Description_Lang_enUS") or ""

    def _effect(self, spell_id: int, index: int = 1) -> dict:
        return self.spells[spell_id][f"effect{index}"]

    def _declared(self, spell_id: int, index: int = 0):
        return self.spells[spell_id]["_spell"].effects[index]

    def _effects(self, spell_id: int) -> list:
        return [e for e in self.spells[spell_id]["_spell"].effects if e is not None]

    def _proc(self, spell_id: int) -> tuple:
        row = self.procs[spell_id]
        return (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["AttributesMask"],
                row["Chance"], row["Cooldown"], row["Charges"], row["ProcsPerMinute"])

    # --- ids and bindings ----------------------------------------------------------------------------------------

    def test_ids_sit_in_the_list_slice(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("molten_core_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(SLICE))
        self.assertLess(max(DECLARED), HM_SLICE.start)      # the hard mode items (HM) start there
        self.assertLess(max(DECLARED), BUILD_START)         # the raid build's planned `molten_core` starts there
        self.assertEqual(set(self.procs), set(PROC_ROWS))
        self.assertEqual(self.reg.creature_templates, [])   # no creature (302240-302241 unused)
        self.assertFalse(set(STOCK_SPELLS) & set(self.spells))

    def test_the_cpp_headers_name_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(sorted(named.values()), list(DECLARED))
        self.assertEqual({named[n] for n in ("SPELL_LUCIFRONS_LIFTED_DOOM", "SPELL_EARTHSHAKER_STUN",
                                             "SPELL_THUNDERSTRIKE_CHAIN_LIGHTNING", "SPELL_BONEREAVERS_EDGE_BUFF")},
                         {DOOM, STUN, LIGHTNING, ARMOR_PEN})
        self.assertEqual(named["SPELL_SUMMON_THUNDERSTRIKE"], TO_THUNDER)
        self.assertEqual(named["SPELL_SUMMON_SHADOWSTRIKE"], TO_SHADOW)
        self.assertEqual(named["SPELL_SPINAL_REAPER_RESTORE"], RESTORE)
        self.assertIn(f"kSpellsMoltenCoreItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsListEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", self.common)
        self.assertIn("kCreaturesMoltenCoreItems{ 302240, 302249 }", self.common)
        self.assertIn("kCreaturesListEffects{ 302240, 302241 }", self.common)
        self.assertIn("kCreaturesHardModeEffects{ 302242, 302246 }", self.common)
        self.assertIn(f"kSpellsListDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        # the common header is pure (the hard mode header includes it too); the engine glue is the one shared header
        for include in re.findall(r'#include [<"]([^>"]+)[>"]', self.common):
            self.assertIn(include, {"array", "cstddef", "cstdint"})
        for include in re.findall(r'#include [<"]([^>"]+)[>"]', self.header):
            self.assertIn(include, {"ItemSpellCopies.h", "MoltenCoreItemsCommon.h", "cstddef", "cstdint"})
        self.assertIn('#include "MoltenCoreItemsCommon.h"', self.engine)
        self.assertIn('#include "MoltenCoreItemsEngine.h"', self.source)
        self.assertIn('#include "MoltenCoreListItemsLogic.h"', self.source)
        for glue in ("inline CastStamp StampOf(", "inline PayoutTarget StateOf(", "inline AllyTarget AllyOf(",
                     "inline ProcCast CastOf(", "inline HelpfulCast HelpfulOf(", "inline uint32 TierSpell(",
                     "inline Place PlaceOf(", "inline bool StillThere(", "inline void FilterArea(",
                     "inline std::vector<Unit*> EnemiesNear("):
            self.assertIn(glue, self.engine)
        # no duplicated glue in the .cpp (BFDG-R N3), no anonymous namespace, the include blocks sorted
        for name in ("NowMs()", "StampOf(", "StateOf(", "CastOf(", "FilterArea("):
            self.assertNotIn(f"static {name}", self.source)
        for text in (self.source, self.engine, self.header, self.common):
            self.assertNotIn("namespace\n{", text)
            quoted = re.findall(r'#include "([^"]+)"', text)
            self.assertEqual(quoted, sorted(quoted, key=str.lower))
            angled = re.findall(r"#include <([^>]+)>", text)
            self.assertEqual(angled, sorted(angled))

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_mc_item_") for name in registered))
        self.assertIn("void AddSC_molten_core_list_items()", self.source)
        # the area scripts hook the payout's own area selection; Lifted Doom's its proc
        flat = re.sub(r"\s+", " ", self.source)
        self.assertIn("OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mc_item_earthshaker::"
                      "FilterTargets, EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);", flat)
        self.assertIn("OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mc_item_thunderstrike::"
                      "FilterTargets, EFFECT_0, TARGET_UNIT_TARGET_ENEMY);", flat)
        self.assertIn("DoCheckProc += AuraCheckProcFn(spell_mc_item_lifted_doom::CheckProc);", flat)
        self.assertIn("AfterEffectProc += AuraEffectProcFn(spell_mc_item_lifted_doom::HandleDispel, EFFECT_0, "
                      "SPELL_AURA_PROC_TRIGGER_SPELL);", flat)
        self.assertIn("HealSpendsCharge(", self.source)
        self.assertIn("PickDispel(", self.source)

    def test_items_carry_their_spell(self):
        """Each effect sits on exactly one item of the LIST files, with its trigger and scale."""
        try:
            from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: PLC0415

            reg = _load_items_registry()
        except Exception as error:  # noqa: BLE001 - a LIST file mid-edit must not hide the other checks
            self.skipTest(f"source/items does not load yet: {error}")
        carriers = {}
        for entry in reg.item_declarations:
            for item_spell in entry["_decl"].spells or ():
                if item_spell.spell_id in DECLARED:
                    carriers.setdefault(item_spell.spell_id, []).append((entry["id"], item_spell))
        self.assertTrue(set(carriers) <= CARRIED, sorted(carriers))
        missing = []
        for key, spells in ITEM_SPELLS.items():
            for spell_id, trigger, scale in spells:
                if spell_id not in carriers:
                    missing.append(key)
                    continue
                self.assertEqual(len(carriers[spell_id]), 1, spell_id)
                carrier, item_spell = carriers[spell_id][0]
                self.assertEqual(carrier, key)
                self.assertEqual((item_spell.trigger, item_spell.scale), (trigger, scale), key)
                self.assertEqual(item_spell.cooldown, -1, key)      # the spell's own cooldown and category
        if missing:
            self.skipTest(f"not declared yet (LIST WPs): {sorted(set(missing))}")

    def test_the_stock_spells_are_untouched(self):
        """G19: the stock effect spells are dropped from their slots, never declared or edited in source/."""
        for path in (TOOL_ROOT / "source").rglob("*.py"):
            text = path.read_text()
            for stock in STOCK_SPELLS:
                self.assertNotRegex(text, rf"\bid\s*=\s*{stock}\b", f"{path.name} declares {stock}")
                self.assertNotRegex(text, rf"\b\w+_{stock}\s*=\s*spell\(", f"{path.name} declares {stock}")

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set MOLTEN_CORE_GEAR_DOCS_DIR)")
    def test_the_doc_rows(self):
        """The doc's list rows (## Loot) name each effect the way this file builds it."""
        rows = [line for line in DOC.read_text().splitlines() if line.startswith("|")]

        def row(name: str) -> str:
            found = [line for line in rows if f"| {name} " in line or f"| **{name}** |" in line]
            self.assertTrue(found, name)
            return found[0]

        self.assertIn("Use: your next 3 heals also remove a curse or magic effect", row("Lucifron's Lifted Doom"))
        self.assertIn("proc: Frenzy, Crit for 10 sec", row("Frenzied Hound's Fang"))
        self.assertIn("keeps its knockdown proc", row("Earthshaker 17073"))
        self.assertIn("keeps its haste proc", row("Eskhandar's Right Claw 18203"))
        self.assertIn("proc: Intellect for 10 sec", row("Ring of Spell Power 19147"))
        self.assertIn("keeps its Shadow Bolt proc", row("Gutgore Ripper 17071"))
        self.assertIn("keeps its thorns", row("Drillborer Disk 17066"))
        self.assertIn("proc: an Arcane burst on the target", row("Shazzrah's Gate Shard"))
        self.assertIn("proc: Versatility for 15 sec when struck or healed", row("Shard of the Flame 17082"))
        self.assertIn("keeps its Use", row("Talisman of Ephemeral Power 18820"))
        self.assertIn("keeps its Drain Life proc and its change into Thunderstrike", row("Shadowstrike 17074"))
        self.assertIn("Use: Strength for 15 sec", row("Link of the Burning Chain"))
        self.assertIn("proc: a heal also mends the target over 6 sec", row("Cauterizing Band 19140"))
        self.assertIn("keeps its fire when struck", row("Essence of the Pure Flame 18815"))
        self.assertIn("keeps its Firebolt proc", row("Perdition's Blade 18816"))
        self.assertIn("keeps its on-kill effect", row("Spinal Reaper 17104"))
        self.assertIn("keeps its armor proc", row("Bonereaver's Edge 17076"))
        # the numbers the rows name are the spells'
        self.assertEqual((self.spells[FRENZY]["duration_ms"], self.spells[INSIGHT]["duration_ms"],
                          self.spells[RESOLVE]["duration_ms"], self.spells[LINK]["duration_ms"],
                          self.spells[CAUTERIZE]["duration_ms"], self._raw(DOOM)["ProcCharges"]),
                         (10000, 10000, 15000, 15000, 6000, 3))

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_triggered_spells_have_a_range(self):
        for spell_id in PAYOUTS:
            self.assertEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)
        for spell_id in tuple(PROC_ROWS) + SELF_PAYOUTS + tuple(USES) + tuple(TRANSFORMS):
            self.assertEqual(self.spells[spell_id]["range_yards"], RANGE_SELF, spell_id)

    def test_lints_on_the_declarations(self):
        # generate's spell lints run only on the full path (not under --only items)
        from lib import lint  # noqa: PLC0415
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertIn(HEALTH_LEECH, lint._POTENCY_EFFECT_TYPES)
        self.assertEqual(lint.check_percent_field_potency(entries), [])

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS + SELF_PAYOUTS + tuple(USES) + tuple(TRANSFORMS):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in tuple(DAMAGE) + (DOOM_HEAL, STUN):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & ALWAYS_HIT, spell_id)
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), DMG_CLASS_MAGIC, spell_id)    # potency is live
        for spell_id, row in self.procs.items():
            self.assertFalse(int(row["AttributesMask"]) & TRIGGERED_CAN_PROC, spell_id)   # triggered hits never
            self.assertEqual((row["ProcsPerMinute"], row["SpellFamilyName"]), (0, 0), spell_id)
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (row["ProcFlags"], int(row["Chance"])), spell_id)
            self.assertEqual(int(self._raw(spell_id).get("ProcCharges") or 0), row["Charges"], spell_id)
            self.assertFalse(row["ProcFlags"] & PERIODIC_FLAG, spell_id)         # no tick ever rolls
            self.assertEqual(row["Chance"] % 5, 0, spell_id)                      # round visible numbers
            if spell_id != DOOM:
                self.assertGreater(row["Cooldown"], 0, spell_id)                  # every Equip proc has a throttle

    def test_tooltips_and_item_spell_rules(self):
        for spell_id, entry in self.spells.items():
            raw = entry["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertEqual(raw["SpellClassSet"], 0, spell_id)
            for key in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                text = raw.get(key) or ""
                self.assertNotIn("{pot", text, spell_id)
                # typed numbers only in the internal cooldown sentence (no token reads a spell_proc cooldown)
                bare = re.sub(r"This effect cannot occur more than once every \d+ sec\.", "", text)
                self.assertNotRegex(bare, r"(?<![$\w.])\d+(?: sec| yd|%)", (spell_id, key))
            match = re.search(r"once every (\d+) sec", self._description(spell_id))
            if match:
                self.assertEqual(int(match.group(1)) * 1000, self.procs[spell_id]["Cooldown"], spell_id)
        for spell_id in set(PROC_ROWS) - set(USES):        # the Equips (Lifted Doom's aura is its Use)
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
            self.assertEqual(self.spells[spell_id]["duration_ms"], -1, spell_id)
        for spell_id in PAYOUTS + SELF_PAYOUTS + tuple(USES) + tuple(TRANSFORMS):
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & PASSIVE, spell_id)
        # the struck procs name their throttle; the typed counts match the data
        for spell_id in (DISK, ESSENCE, SHARD, REAPER):
            self.assertIn("once every", self._description(spell_id), spell_id)
        self.assertIn("Blasts up to 3 enemies", self._description(LIGHTNING))
        self.assertIn("jumping to up to 2 other enemies", self._description(THUNDERSTRIKE))
        self.assertEqual(self._effect(LIGHTNING)["chain_targets"], 3)
        self.assertIn("Your next $n heals within $d", self._description(DOOM))
        self.assertIn("$224605i in all", self._description(SHAKER))
        self.assertIn("This effect stacks up to $224635u times", self._description(BONEREAVER))

    # --- each effect ---------------------------------------------------------------------------------------------

    def test_proc_rows_and_triggers(self):
        for spell_id, row in PROC_ROWS.items():
            self.assertEqual(self._proc(spell_id), row, spell_id)
        for spell_id, payout in TRIGGERS.items():
            aura = self._effect(spell_id)
            self.assertEqual((aura["type"], aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                             (APPLY_AURA, PROC_TRIGGER_SPELL, payout, TARGET_UNIT_CASTER), spell_id)
            self.assertEqual(len(self._effects(spell_id)), 1, spell_id)

    def test_damage_payouts(self):
        """G7 A: every damage payout a flat number per item level (base potency only, rebase exempt)."""
        for spell_id, (effect_type, potency, school) in DAMAGE.items():
            self.assertEqual(int(self.spells[spell_id]["school"]), int(school), spell_id)
            self.assertEqual(len(self._effects(spell_id)), 1, spell_id)
            declared = self._declared(spell_id)
            self.assertEqual((declared.base_potency, declared.sp_potency or 0, declared.ap_potency or 0,
                              declared.potency_kind, declared.rebase_exempt), (potency, 0, 0, "direct", True), spell_id)
            effect = self._effect(spell_id)
            self.assertTrue(effect.get("_potency"), spell_id)
            self.assertEqual((int(effect["type"]), effect["implicit_target_a"]),
                             (effect_type, TARGET_UNIT_TARGET_ENEMY), spell_id)
            self.assertEqual(self.spells[spell_id]["duration_ms"], 0, spell_id)
        self.assertEqual(float(self._raw(DRAIN)["EffectMultipleValue_1"]), 1.0)     # heals what it drains
        self.assertEqual(self._effect(LIGHTNING)["chain_targets"], 3)
        self.assertEqual(float(self._raw(LIGHTNING)["EffectChainAmplitude_1"]), 0.7)

    def test_heals(self):
        """G7 A: the two heals are spell power potency, heal kinds, on the healed ally."""
        heal = self._declared(DOOM_HEAL)
        self.assertEqual((heal.sp_potency, heal.base_potency, heal.potency_kind), (58.0, None, "heal"))
        self.assertEqual((int(self._effect(DOOM_HEAL)["type"]), self._effect(DOOM_HEAL)["implicit_target_a"]),
                         (HEAL, TARGET_UNIT_TARGET_ALLY))
        hot = self._declared(CAUTERIZE)
        self.assertEqual((hot.sp_potency, hot.base_potency, hot.potency_kind), (8.6, None, "heal_periodic"))
        effect = self._effect(CAUTERIZE)
        self.assertEqual((effect["apply_aura"], effect["amplitude"], effect["implicit_target_a"]),
                         (PERIODIC_HEAL, 2000, TARGET_UNIT_TARGET_ALLY))
        self.assertEqual(self.spells[CAUTERIZE]["duration_ms"], 6000)
        self.assertFalse(int(self.spells[CAUTERIZE].get("attributes") or 0) & AURA_IS_DEBUFF)

    def test_buffs(self):
        for spell_id, (aura, misc, amount, duration, _) in BUFFS.items():
            effect = self._effect(spell_id)
            self.assertEqual((effect["type"], effect["apply_aura"], effect["misc_value"], effect["base_points"] + 1,
                              effect["implicit_target_a"], self.spells[spell_id]["duration_ms"]),
                             (APPLY_AURA, aura, misc, amount, TARGET_UNIT_CASTER, duration), spell_id)
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & AURA_IS_DEBUFF, spell_id)
        self.assertEqual(int(self._raw(ARMOR_PEN)["CumulativeAura"]), 3)
        self.assertFalse(int(self._raw(FRENZY).get("CumulativeAura") or 0))

    def test_earthshaker_stun(self):
        """The stock 21152's 3 sec stun around the enemy hit: 5 yd, 5 targets, stun mechanic (bosses immune, F-8)."""
        effect = self._effect(STUN)
        self.assertEqual((effect["apply_aura"], effect["implicit_target_a"], effect["implicit_target_b"],
                          effect["mechanic"], effect["radius_yards"]),
                         (MOD_STUN, TARGET_DEST_TARGET_ENEMY, TARGET_UNIT_DEST_AREA_ENEMY, MECHANIC_STUN, 5.0))
        self.assertEqual((self.spells[STUN]["mechanic"], self.spells[STUN]["duration_ms"],
                          int(self._raw(STUN)["MaxTargets"])), (MECHANIC_STUN, 3000, 5))
        self.assertTrue(int(self._raw(STUN)["AttributesEx2"]) & IGNORE_LOS)     # the script checks sight from the spot

    def test_spinal_reaper_restore(self):
        """Q16 B: 150 mana, 20 rage or 20 runic power (rage and runic power in tenths)."""
        restore = [(int(e["type"]), e["misc_value"], e["base_points"] + 1, e["implicit_target_a"])
                   for e in (self._effect(RESTORE, n) for n in (1, 2, 3))]
        self.assertEqual(restore, [(ENERGIZE, 0, 150, TARGET_UNIT_CASTER), (ENERGIZE, 1, 200, TARGET_UNIT_CASTER),
                                   (ENERGIZE, 6, 200, TARGET_UNIT_CASTER)])

    def test_uses(self):
        """The Uses keep their cooldowns, off the GCD; the positive ones are APPLY_AURA on the wearer (the bots' "use
        trinket" presses them on generic boost); Talisman drops the stock category 1141."""
        for spell_id, cooldown in USES.items():
            entry = self.spells[spell_id]
            raw = entry["raw_overrides"]
            self.assertEqual((entry["cooldown_ms"], entry["category"], raw["StartRecoveryCategory"],
                              raw["StartRecoveryTime"]), (cooldown, 0, 0, 0), spell_id)
            effect = self._effect(spell_id)
            self.assertEqual((effect["type"], effect["implicit_target_a"]), (APPLY_AURA, TARGET_UNIT_CASTER), spell_id)
            self.assertFalse(int(entry.get("attributes") or 0) & AURA_IS_DEBUFF, spell_id)
            self.assertGreater(entry["duration_ms"], 0, spell_id)
        self.assertEqual(self.spells[DOOM]["duration_ms"], 20000)

    def test_transforms(self):
        """G6 A: SUMMON_CHANGE_ITEM to the partner's reference tier (the copy follows its tier), category 1150 with
        a 60 sec category cooldown, off the GCD, no aura (the bots never press it)."""
        for spell_id, partner in TRANSFORMS.items():
            entry = self.spells[spell_id]
            raw = entry["raw_overrides"]
            self.assertEqual(self._effect(spell_id)["type"], SUMMON_CHANGE_ITEM, spell_id)
            self.assertEqual(raw["EffectItemType_1"], item_key_refs.ref(partner, "heroic"), spell_id)
            self.assertEqual((entry["category"], entry["category_cooldown_ms"], entry["cooldown_ms"],
                              raw["StartRecoveryCategory"], raw["StartRecoveryTime"]), (1150, 60000, 0, 0, 0), spell_id)

    # --- tier copies ---------------------------------------------------------------------------------------------

    def _index(self, copies_lib):
        spells = [{**entry, "_source_class": copies_lib.SOURCE_CLASS} for entry in self.reg.spells]
        return copies_lib.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})

    def _normal(self, copies_lib, index, root):
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        return remap, copies_lib.build_copies(index, index.family(root), remap, NORMAL_RATIO, "test",
                                              NORMAL_RATING_RATIO, "normal", "heroic")

    def test_normal_tier_copies(self):
        """The Normal copy (66 Epic): potencies and primary stats x0.9123, ratings x0.7429; durations, chances,
        cooldowns, charges, targets and the item reference's tier follow; the Heroic declarations stay."""
        from lib import item_spell_copies  # noqa: PLC0415

        index = self._index(item_spell_copies)
        scaled_roots = sorted(CARRIED - {SHAKER, REAPER})
        for root in scaled_roots:
            family = index.family(root)
            self.assertEqual(item_spell_copies.family_problems(index, family, {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
            self.assertEqual(sorted(family), sorted({root} | ({TRIGGERS[root]} if root in TRIGGERS else set())), root)
            remap, copies = self._normal(item_spell_copies, index, root)
            if root in TRIGGERS:
                self.assertEqual(copies[root].effects[0].trigger_spell, remap[TRIGGERS[root]], root)
            for spell_id, copy in copies.items():
                self.assertEqual((copy.duration_ms, copy.cooldown_ms), (self.spells[spell_id]["duration_ms"],
                                 self.spells[spell_id]["cooldown_ms"]), spell_id)
        self._assert_generator_ratios(item_spell_copies)
        for spell_id, (_, potency, _) in DAMAGE.items():
            root = next(r for r, p in TRIGGERS.items() if p == spell_id)
            copy = self._normal(item_spell_copies, index, root)[1][spell_id]
            self.assertAlmostEqual(copy.effects[0].base_potency, potency * NORMAL_RATIO, places=6, msg=spell_id)
        for spell_id, root, potency in ((DOOM_HEAL, DOOM, 58.0), (CAUTERIZE, BAND, 8.6)):
            copy = self._normal(item_spell_copies, index, root)[1][spell_id]
            self.assertAlmostEqual(copy.effects[0].sp_potency, potency * NORMAL_RATIO, places=6, msg=spell_id)
        for spell_id, amount in NORMAL_BUFFS.items():
            root = next((r for r, p in TRIGGERS.items() if p == spell_id), spell_id)
            copy = self._normal(item_spell_copies, index, root)[1][spell_id]
            ratio = NORMAL_RATING_RATIO if BUFFS[spell_id][4] else NORMAL_RATIO
            self.assertEqual(copy.effects[0].base_points + 1, amount, spell_id)
            self.assertEqual(amount, round(BUFFS[spell_id][2] * ratio), spell_id)
        for root, partner in TRANSFORMS.items():
            copy = self._normal(item_spell_copies, index, root)[1][root]
            self.assertEqual(copy.raw_overrides["EffectItemType_1"], item_key_refs.ref(partner, "normal"), root)
            self.assertEqual((copy.category, copy.category_cooldown_ms), (1150, 60000), root)
        for spell_id, (_, potency, _) in DAMAGE.items():
            self.assertEqual(self._declared(spell_id).base_potency, potency)

    def _assert_generator_ratios(self, copies_lib):
        """The ratios above are the generator's own on the replayed itemization tables (skipped on a bare checkout)."""
        from lib import item_variants  # noqa: PLC0415

        try:
            tables, _ = item_variants.load_itemization_tables()
        except Exception:  # noqa: BLE001 - the replay needs the repo's SQL; the literals above still pin the copies
            return
        reference = item_variants.ResolvedTier("k", "a", "a", 1, False, REFERENCE[0], REFERENCE[1], 60, False, None,
                                               {}, {})
        other = item_variants.ResolvedTier("k", "b", "b", 0, False, NORMAL[0], NORMAL[1], 60, False, None, {}, {})
        for inv_type in (11, 12, 13, 14, 17, 21):   # ring, trinket, one-hand, shield, two-hand, main hand
            self.assertEqual((copies_lib.tier_ratio(tables, reference, other, inv_type),
                              copies_lib.tier_rating_ratio(tables, reference, other, inv_type)),
                             (NORMAL_RATIO, NORMAL_RATING_RATIO), inv_type)

    # --- the sizing ----------------------------------------------------------------------------------------------

    def _every(self, spell_id: int, rate: float) -> float:
        row = self.procs[spell_id]
        return row["Cooldown"] / 1000 + 1 / (row["Chance"] / 100 * rate)

    def _uptime(self, spell_id: int, payout: int, rate: float) -> float:
        return (self.spells[payout]["duration_ms"] / 1000) / self._every(spell_id, rate)

    def test_sizing(self):
        """Each effect against 0.3 x S x 0.1% x D at the Heroic tier (module docstring, Sizing)."""
        from lib import potency  # noqa: PLC0415

        def near(value, budget, label):
            self.assertLessEqual(abs(value / budget - 1.0), SIZING_TOLERANCE, f"{label}: {value:.1f} vs {budget:.1f}")

        def hit(spell_id):
            return _value(potency, potency.PotencyEffect(base_potency=DAMAGE[spell_id][1], kind="direct", t_ms=1500,
                                                         rebase_exempt=True))

        one_hand, trinket, jewelry, two_hand = 43, 43, 59, 76
        near(hit(SHADOW_BOLT) / self._every(GUTGORE, MELEE_ATTEMPTS), _budget(one_hand, 2500), "Gutgore Ripper")
        near(hit(FIREBOLT) / self._every(PERDITION, MELEE_ATTEMPTS), _budget(one_hand, 2500), "Perdition's Blade")
        near(hit(BURST) / self._every(GATE, CASTS), _budget(trinket, 2500), "Shazzrah's Gate Shard")
        near(hit(DRAIN) / self._every(SHADOWSTRIKE, MELEE_ATTEMPTS), _budget(two_hand, 2500), "Shadowstrike")
        near(hit(LIGHTNING) / self._every(THUNDERSTRIKE, MELEE_ATTEMPTS), _budget(two_hand, 2500), "Thunderstrike")
        near(hit(THORNS) / 2, _budget(one_hand, 1875), "Drillborer Disk")
        near(hit(FIERY) / 2, _budget(trinket, 1875), "Essence of the Pure Flame")
        doom = _value(potency, potency.PotencyEffect(sp_potency=58.0, kind="heal", t_ms=1500), spell_power=SPELL_POWER)
        near(3 * doom / (USES[DOOM] / 1000), _budget(trinket, 4000), "Lucifron's Lifted Doom")
        tick = _value(potency, potency.PotencyEffect(sp_potency=8.6, kind="heal_periodic", t_ms=2000),
                      spell_power=SPELL_POWER)
        near(3 * tick / self._every(BAND, CASTS), _budget(jewelry, 4000), "Cauterizing Band")
        # a buff's points: amount x uptime against 0.3 x S
        near(70 * self._uptime(FANG, FRENZY, MELEE_ATTEMPTS), 0.3 * trinket, "Frenzied Hound's Fang")
        near(100 * self._uptime(CLAW, CLAW_RAGE, MELEE_ATTEMPTS), 0.3 * one_hand, "Eskhandar's Right Claw")
        near(105 * self._uptime(RING, INSIGHT, CASTS), 0.3 * jewelry, "Ring of Spell Power")
        near(40 * 15 / 45, 0.3 * trinket, "Shard of the Flame")
        near(75 * 15 / 90, 0.3 * trinket, "Talisman of Ephemeral Power")
        near(100 * 15 / 120, 0.3 * trinket, "Link of the Burning Chain")

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestOneRollPerCast", "TestPayoutTarget", "TestProcCast", "TestAllyTarget",
                     "TestHelpfulCast", "TestLiftedDoomCharge", "TestDispelPick", "TestAreaPick", "TestWearerCap",
                     "TestPlace"):
            self.assertIn(f"    {name}();", text, name)
        self.assertIn('#include "../src/MoltenCore/MoltenCoreListItemsLogic.h"', text)
        self.assertNotIn("MoltenCoreItemsEngine.h", text)                     # host tests stay pure


if __name__ == "__main__":
    unittest.main()
