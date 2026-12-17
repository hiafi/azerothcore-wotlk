"""
The Maraudon list item effects (the Maraudon gear stage, MARG-FX): source/items/maraudon_effects.py,
source/npcs/maraudon/items.py (the Dud Detonator's mine) and the scripts in modules/mod-dungeon-bosses
(src/Maraudon/maraudon_items.cpp, MaraudonItemsLogic.h, MaraudonItemsCommon.h, MaraudonItemsEngine.h, host test
tests/maraudon_items_test.cpp). The items that carry them are the three LIST files (maraudon_list_a.py: Satyr's Lash;
maraudon_list_b.py: Claw of Celebras, Keeper's Lucid Charm, Gatorbite Axe, Fist of Stone, Shardling Core;
maraudon_list_c.py: Dud Detonator, Princess Theradras' Scepter); their own tests check the lists.

Checks:
  - the ids: 218940-218956 in the reservation's list slice (218940-218969), below the hard mode slice (218970) and the
    build's `maraudon` block (222300); creature 301380 in the creature slice; the C++ headers name the same ids and
    slices; every scripted_by() name is a script maraudon_items.cpp registers (prefix `spell_mara_item_`);
  - each effect's item carries it with the right trigger and scale (skipped for an item whose LIST file has not
    landed); the rebuilt procs replace stock 18205, 21952, 21949, 21951 and 21961, which no source file declares;
  - the doc's numbers (5 yd, 30 yd, 6 sec, 2 min, once per 3 sec) are the spells' (docs/ from MARAUDON_GEAR_DOCS_DIR,
    the docs root, else REPO_ROOT / "docs"; skipped without it);
  - the triggers: "your melee hits" (0x14), "your attacks and damaging spells" (G9 A: 0x11154, damage type, hit
    phase), "your helpful spells" (G10 A: 0x4400, heal or no-heal type, hit phase), a dodge or parry taken (0x28, no
    phase mask); flat chances with internal cooldowns, no procs per minute;
  - the potency kinds: every damage payout base potency only, rebase exempt (G8 A); the Charm spell power potency
    heal_periodic; Fist of Stone's mana a scaled amount; the Wound's armor cut a fixed percent;
  - triggered spells have a range, payouts never proc, the proc rows pass the spell_proc lint (`--only items` skips
    it), potency is live (DefenseType), tooltips are tokens, the Use is off the GCD and positive;
  - the tier copies: the potencies and the mana on the primary ratio, every percent, duration, chance and cooldown
    stays (per-tier values pinned below, the ratios from the replayed itemization tables); the G3 A Normal floors on
    the four rebuilt damage procs; the Normal tier's values at the required levels (44-48);
  - the mine creature's columns; the sizing: each effect against the budget its 0.7 discount removed.

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
copies are built in memory from the declarations.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_maraudon_effects.py
"""

from __future__ import annotations

import dataclasses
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
from lib.dsl import RANGE_SELF, School, registry  # noqa: E402
from lib.dsl.items import SpellTrigger  # noqa: E402

EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "maraudon_effects.py"
CREATURES_FILE = TOOL_ROOT / "source" / "npcs" / "maraudon" / "items.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = MODULE_DIR / "MaraudonItemsLogic.h"
COMMON = MODULE_DIR / "MaraudonItemsCommon.h"
ENGINE = MODULE_DIR / "MaraudonItemsEngine.h"
SCRIPT = MODULE_DIR / "maraudon_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "maraudon_items_test.cpp"
DOCS_DIR = Path(os.environ.get("MARAUDON_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "maraudon-rework.md"

(DETONATOR, DROP, BLAST, LOOK, CHARM, CORE, SHARD, LASH, BOLT, CLAW, POISON, AXE, REND, FIST, ENERGIZE, SCEPTER,
 WOUND) = range(218940, 218957)
DECLARED = range(DETONATOR, WOUND + 1)
SLICE = range(218940, 218970)
HM_SLICE = range(218970, 218990)
RESERVATION = range(218940, 219000)
MINE = 301380
# the stock Chance on hit each rebuilt proc replaces, and the stock item it sits on
STOCK_PROCS = {LASH: 18205, CLAW: 21952, AXE: 21949, FIST: 21951, SCEPTER: 21961}
STOCK_BASES = {LASH: 17752, CLAW: 17738, AXE: 17730, FIST: 17943, SCEPTER: 17766}

APPLY_AURA = 6
SCHOOL_DAMAGE = 2
DUMMY = 3
ENERGIZE_EFFECT = 30
PERIODIC_DAMAGE = 3
PERIODIC_HEAL = 8
PROC_TRIGGER_SPELL = 42
MOD_RESISTANCE_PCT = 101
PROC_TRIGGER_SPELL_WITH_VALUE = 231
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_UNIT_CASTER_AREA_PARTY = 20
TARGET_DEST_DEST = 87
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
ALLOW_CAST_WHILE_DEAD = 0x00800000
IGNORE_LINE_OF_SIGHT = 0x4
NO_REFLECTION = 0x00000080
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000
MECHANIC_BLEED = 15
DISPEL_POISON = 4
DMG_CLASS_MAGIC = 1
DMG_CLASS_MELEE = 2
MELEE_HITS = 0x14
DAMAGING = 0x11154
HELPFUL = 0x4400
TAKEN_MELEE = 0x28
TRIGGERED_CAN_PROC = 0x2
RANGED = 0x40 | 0x100

# item key (the LIST files) -> (spell, trigger)
ITEM_SPELLS = {
    "mara_satyrs_lash": (LASH, SpellTrigger.ON_EQUIP),
    "mara_claw_of_celebras": (CLAW, SpellTrigger.ON_EQUIP),
    "mara_keepers_lucid_charm": (CHARM, SpellTrigger.USE),
    "mara_gatorbite_axe": (AXE, SpellTrigger.ON_EQUIP),
    "mara_fist_of_stone": (FIST, SpellTrigger.ON_EQUIP),
    "mara_shardling_core": (CORE, SpellTrigger.ON_EQUIP),
    "mara_dud_detonator": (DETONATOR, SpellTrigger.ON_EQUIP),
    "mara_princess_theradras_scepter": (SCEPTER, SpellTrigger.ON_EQUIP),
}
SCRIPTS = {
    (DETONATOR, "spell_mara_item_dud_detonator"), (DROP, "spell_mara_item_dud_detonator_drop"),
    (BLAST, "spell_mara_item_dud_detonator_blast"), (CHARM, "spell_mara_item_keepers_lucid_charm"),
    (CORE, "spell_mara_item_shardling_core"), (LASH, "spell_mara_item_satyrs_lash"),
    (CLAW, "spell_mara_item_claw_of_celebras"), (AXE, "spell_mara_item_gatorbite_axe"),
    (FIST, "spell_mara_item_fist_of_stone"), (SCEPTER, "spell_mara_item_princess_theradras_scepter"),
}
HIT_PROCS = (DETONATOR, LASH, CLAW, AXE, SCEPTER)      # one script class, spell_mara_item_hit_proc
DAMAGE_PAYOUTS = (BLAST, SHARD, BOLT, POISON, REND, WOUND)
PAYOUTS = (DROP, ENERGIZE) + DAMAGE_PAYOUTS
# (proc flags, type, phase, hit, attributes, chance, cooldown, charges, PPM)
PROC_ROWS = {
    DETONATOR: (DAMAGING, 0x1, 0x2, 0x3, 0, 25.0, 10000, 0, 0),
    CORE: (TAKEN_MELEE, 0, 0, 0x30, 0, 100.0, 3000, 0, 0),
    LASH: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
    CLAW: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 15000, 0, 0),
    AXE: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 20000, 0, 0),
    FIST: (HELPFUL, 0x6, 0x2, 0x3, 0, 20.0, 10000, 0, 0),
    SCEPTER: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 10000, 0, 0),
}
TRIGGERS = {DETONATOR: DROP, CORE: SHARD, LASH: BOLT, CLAW: POISON, AXE: REND, SCEPTER: WOUND}
# payout -> (school, base potency, kind, tick or 0, duration, defense type, visual)
DAMAGE_SHAPES = {
    BLAST: (School.FIRE, 36.0, "direct", 0, 0, DMG_CLASS_MAGIC, 0),
    SHARD: (School.NATURE, 42.0, "direct", 0, 0, DMG_CLASS_MAGIC, 98),
    BOLT: (School.SHADOW, 95.0, "direct", 0, 0, DMG_CLASS_MAGIC, 64),
    POISON: (School.NATURE, 10.0, "periodic", 2000, 20000, DMG_CLASS_MAGIC, 19),
    REND: (School.NORMAL, 17.0, "periodic", 3000, 30000, DMG_CLASS_MELEE, 372),
    WOUND: (School.NORMAL, 155.0, "direct", 0, 30000, DMG_CLASS_MELEE, 121),
}
# the build's looks (HANDOFF 4.1): Boulder SV 1506, Bomb SV 148, the Hypertech Mine's visual 10865
BUILD_VISUALS = (1506, 148, 10865)

# The per-tier ratios item_spell_copies gives a `vanilla_dungeon` item (reference Heroic 66 Epic), read from the
# replayed itemization tables 2026-12-16 (see `_assert_generator_ratios`): tier -> (ilvl, quality, primary,
# secondary). The slot multiplier cancels (trinket and weapons alike). Normal is each item's own level, Rare.
TIER_RATIOS = {
    "normal_50": (50, 3, 0.5019, 0.4615),       # Satyr's Lash 17752 (stock 50 / 44)
    "normal_52": (52, 3, 0.5538, 0.5077),       # Claw of Celebras 17738, Keeper's Lucid Charm (Celebras)
    "normal_53": (53, 3, 0.5538, 0.5077),       # Gatorbite Axe, Fist of Stone, Shardling Core, Dud Detonator
    "normal_54": (54, 3, 0.5538, 0.5077),       # Princess Theradras' Scepter 17766 (stock 54 / 48)
    "empowered_1": (76, 4, 1.0962, 1.3462),
    "empowered_2": (86, 4, 1.1346, 1.8333),
    "empowered_3": (96, 4, 1.2308, 2.4872),
}
NORMAL_TIER = {LASH: "normal_50", CLAW: "normal_52", CHARM: "normal_52", AXE: "normal_53", FIST: "normal_53",
               CORE: "normal_53", DETONATOR: "normal_53", SCEPTER: "normal_54"}
HEROIC_TIERS = ("empowered_1", "empowered_2", "empowered_3")
# root -> (scaled spell, potency field, the Heroic number). The Normal values are the plain ratio: the four floors
# (G3 A) sit below it.
POTENCY = {
    DETONATOR: (BLAST, "base_potency", 36.0),
    CHARM: (CHARM, "sp_potency", 11.0),
    CORE: (SHARD, "base_potency", 42.0),
    LASH: (BOLT, "base_potency", 95.0),
    CLAW: (POISON, "base_potency", 10.0),
    AXE: (REND, "base_potency", 17.0),
    SCEPTER: (WOUND, "base_potency", 155.0),
}
# G3 A: payout -> (the Normal floor, the stock spell's value at the item's required level, that level, kind, tick)
NORMAL_FLOORS = {BOLT: (41.25, 70, 44, "direct", 1500), POISON: (3.6, 9, 46, "periodic", 2000),
                 REND: (5.75, 23, 48, "periodic", 3000), WOUND: (82.0, 160, 48, "direct", 1500)}
FIST_MANA = 150
STOCK_FIST_MANA = 50                # 21951's

# The sizing method (the module docstring's "Sizing"): about 22 a second on a 66 Epic trinket, about 17 on a one-hand
# weapon, about 30 on a two-hander, a tank's 14; a healer trinket's 22 healing a second at 600 spell power.
TRINKET_BUDGET = 22.0
ONE_HAND_BUDGET = 17.0
TWO_HAND_BUDGET = 30.0
TANK_BUDGET = 14.0
SIZING_TOLERANCE = 0.15
MELEE_ATTEMPTS = 1.3                # landed melee hits a second
TAKEN_SWINGS, AVOIDED = 1.0, 0.2    # melee swings taken a second, the share dodged or parried
HELPFUL_ATTEMPTS = 0.65             # landed helpful spells a second
MANA_WORTH = 2.0                    # healing a mana point is worth
HEALER_SPELL_POWER = 600


def _load(path: Path):
    return registry.load_class_file(path, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
                                    existing_creature_rows=id_blocks._AnyRows(),
                                    creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
                                    creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)


def _flat(potency_lib, base_potency: float, kind: str, t_ms: int, level: int = 60) -> float:
    """The average value of a rebase exempt base potency line at `level` (no stat term)."""
    resolved = potency_lib.resolve(potency_lib.PotencyEffect(base_potency=base_potency, kind=kind, t_ms=t_ms,
                                                             rebase_exempt=True), 1)
    low = potency_lib.simulate_value(resolved, level, 1)
    high = potency_lib.simulate_value(resolved, level, 1, 1 + resolved.variance_pct / 100)
    return (low + high) / 2


def _heal_tick(potency_lib, sp_potency: float, level: int, spell_power: float) -> float:
    """A spell power potency heal_periodic tick (T 2 sec) at `level` with `spell_power`."""
    resolved = potency_lib.resolve(potency_lib.PotencyEffect(sp_potency=sp_potency, kind="heal_periodic",
                                                             t_ms=2000), 1)
    return potency_lib.simulate_value(resolved, level, 1) + resolved.sp_coefficient * spell_power


class MaraudonListEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load(EFFECTS_FILE)
        cls.spells = {int(e["id"]): e for e in cls.reg.spells}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs}
        cls.creatures = _load(CREATURES_FILE)
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()
        cls.common = COMMON.read_text()
        cls.engine = ENGINE.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id)["Description_Lang_enUS"]

    def _effect(self, spell_id: int, index: int = 1) -> dict:
        return self.spells[spell_id][f"effect{index}"]

    def _declared(self, spell_id: int, index: int = 0):
        return self.spells[spell_id]["_spell"].effects[index]

    def _effects(self, spell_id: int) -> list:
        return [e for e in self.spells[spell_id]["_spell"].effects if e is not None]

    def _amount(self, spell_id: int, index: int = 1) -> int:
        return self._effect(spell_id, index)["base_points"] + 1

    def _proc(self, spell_id: int) -> tuple:
        row = self.procs[spell_id]
        return (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["AttributesMask"],
                row["Chance"], row["Cooldown"], row["Charges"], row["ProcsPerMinute"])

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    # --- ids and bindings ----------------------------------------------------------------------------------------

    def test_ids_sit_in_the_list_slice(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("maraudon_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(SLICE))
        self.assertLess(max(DECLARED), HM_SLICE.start)      # the hard mode items (MARG-HM) start there
        self.assertLess(max(DECLARED), 222300)              # the build's `maraudon` starts there
        self.assertEqual(set(self.procs), set(PROC_ROWS))
        self.assertEqual(self.reg.creature_templates, [])   # the mine lives in source/npcs/maraudon/items.py
        self.assertEqual([int(c["entry"]) for c in self.creatures.creature_templates], [MINE])
        self.assertEqual(id_blocks.out_of_reservation("maraudon_items", {"creature": {MINE}}), [])
        self.assertEqual(self.creatures.spells, [])

    def test_the_cpp_headers_name_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_DUD_DETONATOR": DETONATOR, "SPELL_DUD_DETONATOR_DROP": DROP, "SPELL_DUD_BLAST": BLAST,
            "SPELL_DUD_BLAST_LOOK": LOOK, "SPELL_KEEPERS_LUCID_CHARM": CHARM, "SPELL_SHARDLING_CORE": CORE,
            "SPELL_SHARDLING_FLUNG_SHARD": SHARD, "SPELL_SATYRS_LASH": LASH, "SPELL_SATYRS_LASH_SHADOW_BOLT": BOLT,
            "SPELL_CLAW_OF_CELEBRAS": CLAW, "SPELL_CLAW_POISON": POISON, "SPELL_GATORBITE_AXE": AXE,
            "SPELL_GATORBITE_REND": REND, "SPELL_FIST_OF_STONE": FIST, "SPELL_FIST_OF_STONE_ENERGIZE": ENERGIZE,
            "SPELL_PRINCESS_THERADRAS_SCEPTER": SCEPTER, "SPELL_SCEPTER_WOUND": WOUND,
        })
        self.assertEqual(re.findall(r"\b(NPC_[A-Z_]+)\s*=\s*(\d+)", self.header), [("NPC_DUD_MINE", str(MINE))])
        self.assertIn(f"kSpellsMaraudonItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsListEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", self.common)
        self.assertIn("kCreaturesMaraudonItems{ 301380, 301384 }", self.common)
        self.assertIn(f"kCreaturesListEffects{{ {MINE}, {MINE} }}", self.common)
        self.assertIn(f"kSpellsListDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            DETONATOR: "Dud Detonator", DROP: "Dud Detonator", BLAST: "Dud Blast", LOOK: "Dud Blast",
            CHARM: "Keeper's Lucid Charm", CORE: "Shardling Core", SHARD: "Flung Shard", LASH: "Satyr's Lash",
            BOLT: "Shadow Bolt", CLAW: "Claw of Celebras", POISON: "Poison", AXE: "Gatorbite Axe", REND: "Rend",
            FIST: "Fist of Stone", ENERGIZE: "Fist of Stone", SCEPTER: "Princess Theradras' Scepter",
            WOUND: "Wound",
        })
        # the common header is pure (the hard mode header includes it too); the engine glue is the one shared header
        for include in re.findall(r'#include [<"]([^>"]+)[>"]', self.common):
            self.assertIn(include, {"array", "cstddef", "cstdint"})
        for include in re.findall(r'#include [<"]([^>"]+)[>"]', self.header):
            self.assertIn(include, {"ItemSpellCopies.h", "MaraudonItemsCommon.h", "cstdint"})
        self.assertIn('#include "MaraudonItemsCommon.h"', self.engine)
        self.assertIn('#include "MaraudonItemsEngine.h"', self.source)
        for glue in ("inline CastStamp StampOf(", "inline PayoutTarget StateOf(", "inline AllyTarget AllyOf(",
                     "inline ProcCast CastOf(", "inline HelpfulCast HelpfulOf(", "inline uint32 TierSpell(",
                     "inline Place PlaceOf(", "inline bool StillThere("):
            self.assertIn(glue, self.engine)
        # no duplicated glue in the .cpp (BFDG-R N3), no anonymous namespace
        for name in ("NowMs()\n{", "StampOf(Spell const* spell)\n{", "StateOf(Unit* wearer", "CastOf(Unit* wearer"):
            self.assertNotIn(f"static {name}", self.source)
        self.assertNotIn("namespace\n{", self.source)

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        registered |= set(re.findall(r'RegisterSpellScriptWithArgs\(\w+, "(\w+)"\)', self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_mara_item_") for name in registered))
        self.assertIn("void AddSC_maraudon_items()", self.source)
        for spell_id in HIT_PROCS:
            name = next(n for s, n in SCRIPTS if s == spell_id)
            self.assertIn(f'RegisterSpellScriptWithArgs(spell_mara_item_hit_proc, "{name}")', self.source)
        # the payouts are pure data (the blast's area filter aside): no script casts a scaled family spell by its base
        # id (the drop's blast goes through TierSpell; the look is one spell for every tier)
        self.assertEqual(set(DECLARED) - {spell_id for spell_id, _ in bound},
                         {LOOK, SHARD, BOLT, POISON, REND, ENERGIZE, WOUND})
        for name in ("SPELL_SHARDLING_FLUNG_SHARD", "SPELL_SATYRS_LASH_SHADOW_BOLT", "SPELL_CLAW_POISON",
                     "SPELL_GATORBITE_REND", "SPELL_FIST_OF_STONE_ENERGIZE", "SPELL_SCEPTER_WOUND"):
            self.assertNotIn(name, self.source)
        self.assertIn("TierSpell(GetSpellInfo(), SPELL_DUD_BLAST)", self.source)
        self.assertNotRegex(self.source, r"CastSpell\([^;]*SPELL_DUD_BLAST\b(?!_LOOK)")

    def test_items_carry_their_spell(self):
        """Each effect sits on exactly one item of the LIST files, with its trigger and scale="budget"."""
        try:
            from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: PLC0415

            reg = _load_items_registry()
        except Exception as error:  # noqa: BLE001 - a LIST file mid-edit must not hide the other checks
            self.skipTest(f"source/items does not load yet: {error}")
        carriers = {}
        for entry in reg.item_declarations:
            for item_spell in entry["_decl"].spells or ():
                if item_spell.spell_id in DECLARED:
                    carriers.setdefault(item_spell.spell_id, []).append((entry["id"], entry["_decl"], item_spell))
        self.assertTrue(set(carriers) <= {spell_id for spell_id, _ in ITEM_SPELLS.values()}, sorted(carriers))
        missing = []
        for key, (spell_id, trigger) in ITEM_SPELLS.items():
            if spell_id not in carriers:
                missing.append(key)
                continue
            self.assertEqual(len(carriers[spell_id]), 1, spell_id)
            carrier, decl, item_spell = carriers[spell_id][0]
            self.assertEqual(carrier, key)
            self.assertEqual((item_spell.trigger, item_spell.scale), (trigger, "budget"), key)
            self.assertEqual(item_spell.cooldown, -1, key)      # the spell's own cooldown
            if spell_id in STOCK_PROCS:                        # the rebuilt proc replaces the stock slot
                self.assertEqual(getattr(decl, "base", None), STOCK_BASES[spell_id])
                self.assertEqual(len(decl.spells), 1, key)
                self.assertNotIn(STOCK_PROCS[spell_id], {s.spell_id for s in decl.spells}, key)
        if missing:
            self.skipTest(f"not declared yet (LIST WPs): {missing}")

    def test_the_stock_procs_are_untouched(self):
        """G5 A: the rebuilt procs are new spells; the stock 18205, 21952, 21949, 21951 and 21961 (18205 also on item
        3194, 21951 on the stock twin 17733) are never declared or edited in source/."""
        for path in (TOOL_ROOT / "source").rglob("*.py"):
            text = path.read_text()
            for stock in STOCK_PROCS.values():
                self.assertNotRegex(text, rf"\bid\s*=\s*{stock}\b", f"{path.name} declares {stock}")
                self.assertNotRegex(text, rf"\b\w+_{stock}\s*=\s*spell\(", f"{path.name} declares {stock}")

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set MARAUDON_GEAR_DOCS_DIR)")
    def test_the_doc_numbers(self):
        """The doc's effect texts (## Loot, the list, decision 42)."""
        text = DOC.read_text()
        names = ("Dud Detonator", "Keeper's Lucid Charm", "Shardling Core")
        rows = {name: line for name in names for line in text.splitlines()
                if line.startswith("|") and f"**{name}**" in line}
        self.assertEqual(len(rows), 3, sorted(rows))
        self.assertIn("attacks may drop a mine at the target that blasts enemies in combat within 5 yd",
                      rows["Dud Detonator"])
        self.assertEqual(self._effect(BLAST)["radius_yards"], 5.0)
        self.assertEqual(int(self.spells[BLAST]["school"]), int(School.FIRE))
        self.assertIn("heals the party within 30 yd over 6 sec, 2 min cooldown", rows["Keeper's Lucid Charm"])
        self.assertEqual((self._effect(CHARM)["radius_yards"], self.spells[CHARM]["duration_ms"],
                          self.spells[CHARM]["cooldown_ms"]), (30.0, 6000, 120000))
        self.assertIn("a dodge or parry flings a shard at the attacker, once per 3 sec", rows["Shardling Core"])
        self.assertEqual(self.procs[CORE]["Cooldown"], 3000)
        for name, proc in (("Satyr's Lash", "Shadow Bolt"), ("Claw of Celebras", "poison"),
                           ("Fist of Stone", "mana"), ("Princess Theradras' Scepter", "Wound"),
                           ("Gatorbite Axe", "Rend")):
            row = next(line for line in text.splitlines() if line.startswith("|") and f"| {name} | Alter" in line)
            self.assertIn(f"keeps its {proc} proc", row)

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_triggered_spells_have_a_range(self):
        for spell_id in DAMAGE_PAYOUTS + (DROP, ENERGIZE):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 40.0, spell_id)
        for spell_id in (CHARM, LOOK):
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
        self.assertEqual(lint.check_percent_field_potency(entries), [])

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS + (CHARM,):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in DAMAGE_PAYOUTS + (DROP,):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & ALWAYS_HIT, spell_id)
        for spell_id, row in self.procs.items():
            self.assertFalse(int(row["AttributesMask"]) & TRIGGERED_CAN_PROC, spell_id)   # triggered hits never
            self.assertEqual(row["ProcsPerMinute"], 0, spell_id)                 # flat chances (Systems.md 5)
            self.assertEqual((row["SpellFamilyName"], row["Charges"]), (0, 0), spell_id)
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (row["ProcFlags"], int(row["Chance"])), spell_id)
            self.assertGreater(row["Cooldown"], 0, spell_id)                     # every proc has a throttle

    def test_tooltips_and_item_spell_rules(self):
        for spell_id, entry in self.spells.items():
            raw = entry["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertEqual(raw["SpellClassSet"], 0, spell_id)
            self.assertNotIn("{pot", raw.get("Description_Lang_enUS", ""), spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
            # typed numbers never: every amount, duration and percent is a token
            self.assertNotRegex(raw.get("Description_Lang_enUS", ""), r"(?<![$\w.])\d+(?: sec| yd|%)", spell_id)
            self.assertNotRegex(raw.get("AuraDescription_Lang_enUS", ""), r"(?<![$\w.])\d+(?: sec| yd|%)", spell_id)
        for spell_id, shape in DAMAGE_SHAPES.items():                            # potency is live
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), shape[5], spell_id)
        self.assertEqual(int(self._raw(CHARM)["DefenseType"]), DMG_CLASS_MAGIC)  # spell power on the heal
        for spell_id in (DETONATOR, CORE, LASH, CLAW, AXE, FIST, SCEPTER):
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
        for spell_id in (CHARM, LOOK, DROP) + DAMAGE_PAYOUTS:
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & PASSIVE, spell_id)
        self.assertIn("After $218941d it blasts up to 5 enemies in combat within $218942a1 yd for ",
                      self._description(DETONATOR))
        self.assertIn("within $a1 yd for ", self._description(CHARM))
        self.assertIn("every $t1 sec for $d", self._description(CHARM))
        self.assertIn("every $218950t1 sec for $218950d", self._description(CLAW))
        self.assertIn("every $218952t1 sec for $218952d", self._description(AXE))
        self.assertIn("restore $s1 mana", self._description(FIST))
        self.assertIn("lower its armor by $218956s2% for $218956d", self._description(SCEPTER))
        self.assertIn("lowers its armor by $s2% for $d", self._description(WOUND))
        # the look is named by no text, so no tier copies it (one look for every tier)
        for spell_id in DECLARED:
            self.assertNotIn(f"${LOOK}", self._description(spell_id) if self._raw(spell_id).get(
                "Description_Lang_enUS") else "", spell_id)

    # --- each effect ---------------------------------------------------------------------------------------------

    def test_proc_rows(self):
        for spell_id, row in PROC_ROWS.items():
            self.assertEqual(self._proc(spell_id), row, spell_id)
            self.assertEqual(len(self._effects(spell_id)), 1, spell_id)
        for spell_id, payout in TRIGGERS.items():
            aura = self._effect(spell_id)
            self.assertEqual((aura["type"], aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                             (APPLY_AURA, PROC_TRIGGER_SPELL, payout, TARGET_UNIT_CASTER), spell_id)
        for spell_id in (LASH, CLAW, AXE, SCEPTER):         # "your melee hits": no ranged swing or ability
            self.assertFalse(self.procs[spell_id]["ProcFlags"] & RANGED, spell_id)
        # "your attacks and damaging spells" (G9 A): harmful spells and every weapon hit, never a periodic tick
        self.assertFalse(self.procs[DETONATOR]["ProcFlags"] & 0x00040000)
        self.assertEqual(self.procs[DETONATOR]["ProcFlags"] & 0x154, 0x154)
        # the tank's TAKEN row: no phase mask (Dire Maul R m1), dodge or parry only
        self.assertEqual((self.procs[CORE]["SpellPhaseMask"], self.procs[CORE]["HitMask"]), (0, 0x10 | 0x20))
        # "your helpful spells" (G10 A): never a periodic tick (0x40000), never a harmful spell
        self.assertFalse(self.procs[FIST]["ProcFlags"] & (0x00040000 | 0x00010000 | 0x00001000))

    def test_hit_procs(self):
        """The five hit procs share one script: one roll per cast after the payout rule; the data triggers the tier's
        payout."""
        script = self._script("spell_mara_item_hit_proc")
        self.assertIn("HitProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),", script)
        self.assertIn("StateOf(wearer, eventInfo.GetActionTarget()))", script)
        self.assertIn("DoCheckProc", script)
        self.assertNotIn("CastSpell", script)
        state = self.engine.split("inline PayoutTarget StateOf(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("IsInCombat()", "HasBreakableByDamageCrowdControlAura(", "PlayerSide(",
                     "IsValidAttackTarget(", "IsAlive()"):
            self.assertIn(rule, state)
        self.assertIn("m_CastItem", self.engine)                                # never an item's spell
        logic = self.header.split("constexpr bool HitProcRolls(", 1)[1].split("\n    }\n", 1)[0]
        self.assertLess(logic.index("HitCounts(cast, victim)"), logic.index("TakeRoll(rolled, now)"))

    def test_dud_detonator(self):
        """G9 A: the drop is a DUMMY on the enemy whose duration is the fuse; the mine appears at its feet and the
        wearer's event queue casts the tier's blast at the spot; the blast hits up to 5 enemies within 5 yd of the
        spot, in sight of it, the nearest first; the look is the mine's own cast."""
        drop = self._effect(DROP)
        self.assertEqual((drop["type"], drop["implicit_target_a"]), (DUMMY, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual(self.spells[DROP]["duration_ms"], 1000)
        blast = self._effect(BLAST)
        self.assertEqual((blast["type"], blast["implicit_target_a"], blast["implicit_target_b"], blast["radius_yards"]),
                         (SCHOOL_DAMAGE, TARGET_DEST_DEST, TARGET_UNIT_DEST_AREA_ENEMY, 5.0))
        self.assertEqual(int(self._raw(BLAST)["MaxTargets"]), 5)
        self.assertTrue(int(self.spells[BLAST]["attributes"]) & ALLOW_CAST_WHILE_DEAD)
        self.assertTrue(int(self._raw(BLAST)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT)
        look = self._effect(LOOK)
        self.assertEqual((look["type"], look["implicit_target_a"]), (DUMMY, TARGET_UNIT_CASTER))
        self.assertEqual(int(self._raw(LOOK)["SpellVisualID_1"]), 10160)         # Land Mine Detonation 45768
        self.assertEqual(int(self._raw(DROP).get("SpellVisualID_1") or 0), 0)
        self.assertEqual(int(self._raw(BLAST).get("SpellVisualID_1") or 0), 0)   # nothing plays on the wearer
        drop_script = self._script("spell_mara_item_dud_detonator_drop")
        for rule in ("FuseMs(", "MineLifeMs(", "NPC_DUD_MINE", "TEMPSUMMON_TIMED_DESPAWN", "m_Events.AddEventAtOffset",
                     "StillThere(", "SPELL_DUD_BLAST_LOOK", "ObjectAccessor::GetCreature", "SPELL_EFFECT_DUMMY"):
            self.assertIn(rule, drop_script)
        blast_script = self._script("spell_mara_item_dud_detonator_blast")
        for rule in ("AreaEnemyHolds(", "IsWithinLOS(", "KeepNearest(", "MaxAffectedTargets",
                     "TARGET_UNIT_DEST_AREA_ENEMY", "OnObjectAreaTargetSelect"):
            self.assertIn(rule, blast_script)

    def test_keepers_lucid_charm_use_is_positive_and_bots_press_it(self):
        """SpellInfo::_IsPositiveEffect: no AURA_IS_DEBUFF attribute, a PERIODIC_HEAL APPLY_AURA. UseTrinketAction
        presses a positive Use with an APPLY_AURA effect. Off the GCD, 2 min; the ally filter on the area."""
        charm = self.spells[CHARM]
        self.assertFalse(int(charm.get("attributes") or 0) & (AURA_IS_DEBUFF | PASSIVE))
        self.assertEqual(len(self._effects(CHARM)), 1)
        heal = self._effect(CHARM)
        self.assertEqual((heal["type"], heal["apply_aura"], heal["amplitude"], heal["implicit_target_a"],
                          heal["radius_yards"]), (APPLY_AURA, PERIODIC_HEAL, 2000, TARGET_UNIT_CASTER_AREA_PARTY, 30.0))
        declared = self._declared(CHARM)
        self.assertEqual((declared.sp_potency, declared.base_potency or 0, declared.ap_potency or 0,
                          declared.potency_kind), (11.0, 0, 0, "heal_periodic"))
        self.assertTrue(heal.get("_potency"))
        raw = self._raw(CHARM)
        self.assertEqual((raw["StartRecoveryTime"], raw["StartRecoveryCategory"], charm["cooldown_ms"]),
                         (0, 0, 120000))
        self.assertFalse(int(raw.get("DispelType") or charm.get("dispel") or 0))
        script = self._script("spell_mara_item_keepers_lucid_charm")
        for rule in ("CharmReaches(AllyOf(", "TARGET_UNIT_CASTER_AREA_PARTY", "OnObjectAreaTargetSelect"):
            self.assertIn(rule, script)

    def test_shardling_core(self):
        script = self._script("spell_mara_item_shardling_core")
        self.assertIn("ShardFlies(wearer->IsAlive(), eventInfo.GetHitMask(), StateOf(wearer, eventInfo.GetActor()))",
                      script)
        self.assertNotIn("CastSpell", script)
        self.assertEqual(int(self.spells[SHARD]["school"]), int(School.NATURE))  # G23 A
        self.assertEqual(float(self._raw(SHARD)["Speed"]), 40.0)

    def test_fist_of_stone(self):
        """G10 A: the WITH_VALUE aura passes its amount (the mana, grown per tier) to the energize on the wearer; the
        helpful-spell rule and one roll per cast."""
        aura = self._effect(FIST)
        self.assertEqual((aura["type"], aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                         (APPLY_AURA, PROC_TRIGGER_SPELL_WITH_VALUE, ENERGIZE, TARGET_UNIT_CASTER))
        self.assertEqual(self._amount(FIST), FIST_MANA)
        self.assertTrue(self._declared(FIST).scale_amount)
        energize = self._effect(ENERGIZE)
        self.assertEqual((energize["type"], energize["misc_value"], energize["implicit_target_a"]),
                         (ENERGIZE_EFFECT, 0, TARGET_UNIT_CASTER))
        script = self._script("spell_mara_item_fist_of_stone")
        self.assertIn("HelpfulProcRolls(_rolled,", script)
        self.assertNotIn("CastSpell", script)
        logic = self.header.split("constexpr bool HelpfulProcRolls(", 1)[1].split("\n    }\n", 1)[0]
        self.assertLess(logic.index("AllyReaches(ally)"), logic.index("TakeRoll(rolled, now)"))

    def test_damage_payouts(self):
        """G8 A: every damage payout a flat number per item level (base potency only, rebase exempt); the stock
        shapes (G7 A); the stock looks (HANDOFF 4.1) and none of the build's."""
        for spell_id, (school, potency, kind, tick, duration, defense, visual) in DAMAGE_SHAPES.items():
            declared = self._declared(spell_id)
            self.assertEqual(int(self.spells[spell_id]["school"]), int(school), spell_id)
            self.assertEqual((declared.base_potency, declared.sp_potency or 0, declared.ap_potency or 0,
                              declared.potency_kind, declared.rebase_exempt), (potency, 0, 0, kind, True), spell_id)
            self.assertTrue(self._effect(spell_id).get("_potency"), spell_id)
            self.assertEqual(self.spells[spell_id]["duration_ms"], duration, spell_id)
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), defense, spell_id)
            self.assertEqual(int(self._raw(spell_id).get("SpellVisualID_1") or 0), visual, spell_id)
            if tick:
                effect = self._effect(spell_id)
                self.assertEqual((effect["apply_aura"], effect["amplitude"], effect["implicit_target_a"]),
                                 (PERIODIC_DAMAGE, tick, TARGET_UNIT_TARGET_ENEMY), spell_id)
            else:
                self.assertEqual(self._effect(spell_id)["type"], SCHOOL_DAMAGE, spell_id)
        # Rend: the bleed mechanic on the spell and the effect (Unit::IsDamageReducedByArmor), no dispel, no stacks
        self.assertEqual((self.spells[REND]["mechanic"], self._effect(REND)["mechanic"]),
                         (MECHANIC_BLEED, MECHANIC_BLEED))
        self.assertFalse(int(self._raw(REND).get("DispelType") or self.spells[REND].get("dispel") or 0))
        self.assertFalse(int(self._raw(REND).get("CumulativeAura") or 0))
        # the poison: dispel type Poison (21952's)
        self.assertEqual(self.spells[POISON]["dispel"], DISPEL_POISON)
        # the Wound: damage, then armor -5% (a percent: never scaled), no bleed
        self.assertEqual(len(self._effects(WOUND)), 2)
        cut = self._effect(WOUND, 2)
        self.assertEqual((cut["type"], cut["apply_aura"], cut["misc_value"], cut["implicit_target_a"]),
                         (APPLY_AURA, MOD_RESISTANCE_PCT, 1, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual(self._amount(WOUND, 2), -5)
        self.assertTrue(self._declared(WOUND, 1).potency_excluded)
        self.assertFalse(self.spells[WOUND].get("mechanic"))
        self.assertEqual(float(self._raw(BOLT)["Speed"]), 20.0)                  # 18205's
        for spell_id in self.spells:
            self.assertNotIn(int(self._raw(spell_id).get("SpellVisualID_1") or 0), BUILD_VISUALS, spell_id)
        # the Wound is a direct melee class hit: the Haunting Mark skip asks IsItemSpell (INT's shared-file line)
        self.assertIn("constexpr bool IsItemSpell(std::uint32_t spellId)", self.header)

    def test_the_mine(self):
        """Creature 301380: a look only (the Stratholme helper's columns), the stock Proximity Bomb's display 277, not
        the build's Hypertech Mine 6271."""
        (mine,) = self.creatures.creature_templates
        self.assertEqual((mine["name"], mine["type"], mine["faction"], mine["unit_flags"], mine["flags_extra"],
                          mine["DamageModifier"], mine["lootid"], mine["ScriptName"], mine["AIName"]),
                         ("Dud Mine", 10, 35, 0x2 | 0x02000000, 0x40, 0.0, 0, "", ""))
        (model,) = self.creatures.creature_template_models
        self.assertEqual((model["CreatureID"], model["CreatureDisplayID"]), (MINE, 277))
        self.assertNotEqual(model["CreatureDisplayID"], 6271)

    # --- tier copies ---------------------------------------------------------------------------------------------

    def _copies(self, item_spell_copies, index, root, tier, floors: bool = True):
        name = NORMAL_TIER[root] if tier == "normal" else tier
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        ratio, rating_ratio = TIER_RATIOS[name][2], TIER_RATIOS[name][3]
        return item_spell_copies.build_copies(index, index.family(root), remap, ratio, "test", rating_ratio,
                                              tier if floors else None)

    def _index(self, item_spell_copies):
        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        return item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})

    def test_scaled_tiers(self):
        """The copy families and what grows: every potency and the mana on the primary ratio; durations, chances,
        cooldowns, the fuse, the radius and the armor cut stay; the look is in no family."""
        from lib import item_spell_copies  # noqa: PLC0415

        index = self._index(item_spell_copies)
        families = {DETONATOR: [DETONATOR, DROP, BLAST], CHARM: [CHARM], CORE: [CORE, SHARD], LASH: [LASH, BOLT],
                    CLAW: [CLAW, POISON], AXE: [AXE, REND], FIST: [FIST, ENERGIZE], SCEPTER: [SCEPTER, WOUND]}
        for root, family in families.items():
            self.assertEqual(sorted(index.family(root)), family, root)
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self._assert_generator_ratios(item_spell_copies)
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        for tier in ("normal",) + HEROIC_TIERS:
            for root, (spell_id, field, heroic) in POTENCY.items():
                ratio = TIER_RATIOS[NORMAL_TIER[root] if tier == "normal" else tier][2]
                copies = self._copies(item_spell_copies, index, root, tier)
                self.assertAlmostEqual(getattr(copies[spell_id].effects[0], field), heroic * ratio, places=3,
                                       msg=(root, tier))
                self.assertEqual(copies[spell_id].duration_ms, self.spells[spell_id]["duration_ms"], (root, tier))
                if root in TRIGGERS:
                    self.assertEqual(copies[root].effects[0].trigger_spell, remap[TRIGGERS[root]], (root, tier))
            detonator = self._copies(item_spell_copies, index, DETONATOR, tier)
            self.assertEqual(detonator[DROP].duration_ms, 1000, tier)                    # the fuse never scales
            self.assertEqual(detonator[BLAST].effects[0].radius_yards, 5.0, tier)
            self.assertEqual(int(detonator[BLAST].raw_overrides["MaxTargets"]), 5, tier)
            self.assertNotIn(LOOK, detonator)
            charm = self._copies(item_spell_copies, index, CHARM, tier)[CHARM]
            self.assertEqual((charm.cooldown_ms, charm.duration_ms, charm.effects[0].radius_yards),
                             (120000, 6000, 30.0), tier)
            fist = self._copies(item_spell_copies, index, FIST, tier)
            ratio = TIER_RATIOS[NORMAL_TIER[FIST] if tier == "normal" else tier][2]
            self.assertAlmostEqual(fist[FIST].effects[0].base_points + 1, FIST_MANA * ratio, delta=1.0, msg=tier)
            self.assertEqual(fist[FIST].effects[0].trigger_spell, remap[ENERGIZE], tier)
            wound = self._copies(item_spell_copies, index, SCEPTER, tier)[WOUND]
            self.assertEqual(wound.effects[1].base_points + 1, -5, tier)                 # the armor cut never scales
        for root, (spell_id, field, heroic) in POTENCY.items():
            self.assertEqual(getattr(self._declared(spell_id), field), heroic)

    def test_normal_floors(self):
        """G3 A: the four rebuilt damage procs carry a Normal copy_floor sized so the item's required level reads the
        stock spell or more; nothing else declares one. All sit below the plain ratio today, so they bind only if a
        retune lowers the Heroic number (checked on a lowered twin). Fist of Stone's mana is no potency (no floor):
        its plain Normal ratio stays at or above the stock 50."""
        from lib import item_spell_copies, potency  # noqa: PLC0415

        index = self._index(item_spell_copies)
        for spell_id in DECLARED:
            floors = {n: e.copy_floor for n, e in enumerate(self._effects(spell_id)) if e.copy_floor is not None}
            if spell_id in NORMAL_FLOORS:
                self.assertEqual(floors, {0: {"normal": NORMAL_FLOORS[spell_id][0]}}, spell_id)
            else:
                self.assertEqual(floors, {}, spell_id)
        for root, payout in ((LASH, BOLT), (CLAW, POISON), (AXE, REND), (SCEPTER, WOUND)):
            floor, stock, level, kind, t_ms = NORMAL_FLOORS[payout]
            self.assertGreaterEqual(_flat(potency, floor, kind, t_ms, level), stock, payout)
            self.assertLess(_flat(potency, floor, kind, t_ms, level), stock * 1.1, payout)     # and not much more
            ratio = TIER_RATIOS[NORMAL_TIER[root]][2]
            plain = POTENCY[root][2] * ratio
            self.assertGreater(plain, floor, payout)
            floored = self._copies(item_spell_copies, index, root, "normal")
            self.assertAlmostEqual(floored[payout].effects[0].base_potency, plain, places=3)
            lowered = dataclasses.replace(self._declared(payout), base_potency=floor / ratio / 2)
            scaled = item_spell_copies._scaled_effect(lowered, ratio, {}, None, "normal")
            self.assertEqual(scaled.base_potency, floor, payout)
            self.assertEqual(item_spell_copies._scaled_effect(lowered, ratio, {}, None, "empowered_1").base_potency,
                             lowered.base_potency * ratio, payout)
        fist = self._copies(item_spell_copies, index, FIST, "normal")[FIST]
        self.assertGreaterEqual(fist.effects[0].base_points + 1, STOCK_FIST_MANA)

    def test_normal_values_at_the_levels_that_wear_them(self):
        """The Normal tier's numbers at the required level (HANDOFF 4: the leveling caveat): the blast about 39 at 48,
        the Charm about 78 a tick at 47 with 250 spell power, the shard about 45 at 48, the bolt about 82 at 44 (stock
        55-85), the poison 13 a tick at 46 (stock 9), the Rend 37 a tick at 48 (stock 23), the Wound about 168 at 48
        (stock 160), 83 mana (stock 50)."""
        from lib import potency  # noqa: PLC0415

        def normal(root):
            return POTENCY[root][2] * TIER_RATIOS[NORMAL_TIER[root]][2]

        self.assertAlmostEqual(_flat(potency, normal(DETONATOR), "direct", 1500, 48), 38.85, delta=0.5)
        self.assertAlmostEqual(_heal_tick(potency, normal(CHARM), 47, 250), 78.0, delta=1.0)
        self.assertAlmostEqual(_flat(potency, normal(CORE), "direct", 1500, 48), 45.15, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(LASH), "direct", 1500, 44), 81.9, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(CLAW), "periodic", 2000, 46), 13.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(AXE), "periodic", 3000, 48), 37.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(SCEPTER), "direct", 1500, 48), 168.0, delta=0.5)
        self.assertAlmostEqual(FIST_MANA * TIER_RATIOS[NORMAL_TIER[FIST]][2], 83.07, delta=0.1)
        # the Heroic tier at 60 for comparison (the declared spells)
        self.assertAlmostEqual(_flat(potency, 36.0, "direct", 1500), 96.6, delta=1.0)
        self.assertAlmostEqual(_heal_tick(potency, 11.0, 60, HEALER_SPELL_POWER), 299.75, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 42.0, "direct", 1500), 112.35, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 95.0, "direct", 1500), 254.1, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 10.0, "periodic", 2000), 36.0, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 17.0, "periodic", 3000), 91.0, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 155.0, "direct", 1500), 414.75, delta=1.0)

    def _assert_generator_ratios(self, copies_lib):
        """The ratios above are the generator's own on the replayed itemization tables (skipped on a bare checkout)."""
        from lib import item_variants  # noqa: PLC0415

        try:
            tables, _ = item_variants.load_itemization_tables()
        except Exception:  # noqa: BLE001 - the replay needs the repo's SQL; the literals above still pin the copies
            return
        epic = 4
        reference = item_variants.ResolvedTier("k", "a", "a", 1, False, 66, epic, 60, False, None, {}, {})
        for inv_type in (12, 13, 17):           # trinket, one-hand, two-hand: the slot multiplier cancels
            for tier, (ilvl, quality, ratio, rating_ratio) in TIER_RATIOS.items():
                other = item_variants.ResolvedTier("k", "b", "b", 0, False, ilvl, quality, 60, False, None, {}, {})
                self.assertEqual((copies_lib.tier_ratio(tables, reference, other, inv_type),
                                  copies_lib.tier_rating_ratio(tables, reference, other, inv_type)),
                                 (ratio, rating_ratio), (inv_type, tier))

    # --- the sizing ----------------------------------------------------------------------------------------------

    def _every(self, spell_id: int, rate: float) -> float:
        row = self.procs[spell_id]
        return row["Cooldown"] / 1000 + 1 / (row["Chance"] / 100 * rate)

    def _uptime(self, spell_id: int, payout: int, rate: float) -> float:
        """E[min(duration, ICD + wait)] / E[ICD + wait] with an exponential wait."""
        row = self.procs[spell_id]
        icd, lam = row["Cooldown"] / 1000, row["Chance"] / 100 * rate
        duration = self.spells[payout]["duration_ms"] / 1000
        return (icd + (1 - math.exp(-lam * (duration - icd))) / lam) / (icd + 1 / lam)

    def test_sizing(self):
        """Each effect against the budget its 0.7 discount removed (module docstring, Sizing), at the Heroic tier."""
        from lib import potency  # noqa: PLC0415

        def near(value, budget, label):
            self.assertLessEqual(abs(value / budget - 1.0), SIZING_TOLERANCE, f"{label}: {value:.1f} vs {budget}")

        near(3 * _flat(potency, 36.0, "direct", 1500) / self._every(DETONATOR, MELEE_ATTEMPTS), TRINKET_BUDGET,
             "Dud Detonator at 3")
        ticks = self.spells[CHARM]["duration_ms"] // self._effect(CHARM)["amplitude"]
        self.assertEqual(ticks, 3)
        near(3 * ticks * _heal_tick(potency, 11.0, 60, HEALER_SPELL_POWER) / (self.spells[CHARM]["cooldown_ms"] / 1000),
             TRINKET_BUDGET, "Keeper's Lucid Charm at 3")
        near(_flat(potency, 42.0, "direct", 1500) / self._every(CORE, TAKEN_SWINGS * AVOIDED), TANK_BUDGET,
             "Shardling Core")
        near(_flat(potency, 95.0, "direct", 1500) / self._every(LASH, MELEE_ATTEMPTS), ONE_HAND_BUDGET, "Satyr's Lash")
        self.assertAlmostEqual(self._uptime(CLAW, POISON, MELEE_ATTEMPTS), 0.94, delta=0.02)
        near(self._uptime(CLAW, POISON, MELEE_ATTEMPTS) * _flat(potency, 10.0, "periodic", 2000) / 2, ONE_HAND_BUDGET,
             "Claw of Celebras")
        self.assertAlmostEqual(self._uptime(AXE, REND, MELEE_ATTEMPTS), 0.99, delta=0.01)
        near(self._uptime(AXE, REND, MELEE_ATTEMPTS) * _flat(potency, 17.0, "periodic", 3000) / 3, TWO_HAND_BUDGET,
             "Gatorbite Axe")
        near(FIST_MANA * MANA_WORTH / self._every(FIST, HELPFUL_ATTEMPTS), ONE_HAND_BUDGET, "Fist of Stone")
        near(_flat(potency, 155.0, "direct", 1500) / self._every(SCEPTER, MELEE_ATTEMPTS), TWO_HAND_BUDGET,
             "Princess Theradras' Scepter")

    def test_round_visible_numbers(self):
        """Chances in multiples of 5 (mem: round visible numbers); the armor cut and the mana round."""
        for row in self.procs.values():
            self.assertEqual(row["Chance"] % 5, 0, row["SpellId"])
        self.assertEqual(self._amount(WOUND, 2) % 5, 0)
        self.assertEqual(self._amount(FIST) % 50, 0)

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestOneRollPerCast", "TestFiltersBeforeTheRoll", "TestPayoutTarget", "TestProcCast",
                     "TestAllyTarget", "TestHelpfulCast", "TestHitProc", "TestHelpfulProc", "TestShardFlies",
                     "TestFuse", "TestCap"):
            self.assertIn(f"    {name}();", text, name)
        self.assertIn('#include "../src/Maraudon/MaraudonItemsLogic.h"', text)
        self.assertNotIn("MaraudonItemsEngine.h", text)                         # host tests stay pure


if __name__ == "__main__":
    unittest.main()
