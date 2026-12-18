"""
The Sunken Temple list item effects (the Sunken Temple gear stage, STG-FX): source/items/sunken_temple_effects.py,
source/npcs/sunken_temple/items.py (Dragon's Call's whelp) and the scripts in modules/mod-dungeon-bosses
(src/SunkenTemple/sunken_temple_items.cpp, SunkenTempleItemsLogic.h, SunkenTempleItemsCommon.h,
SunkenTempleItemsEngine.h, host test tests/sunken_temple_items_test.cpp). The items that carry them are the three LIST
files (sunken_temple_list_a.py: Smoldering Claw, Firebreather, Drakefang Butcher; sunken_temple_list_b.py: Blade of the
Wretched, Fist of the Damned, Vial of Corrupted Blood; sunken_temple_list_c.py: Dragon's Call, Shed Scale of the
Dreamer); their own tests check the lists.

Checks:
  - the ids: 223100-223116 in the reservation's list slice (223100-223139), below the hard mode slice (223140) and the
    build's planned `sunken_temple` block (223600); creature 301385 in the creature slice; the C++ headers name the
    same ids and slices; every scripted_by() name is a script sunken_temple_items.cpp registers (prefix
    `spell_sunk_item_`);
  - each effect's item carries it with the right trigger and scale (skipped for an item whose LIST file has not
    landed); the rebuilt procs replace stock 15662, 16413, 14118, 18088, 18084 and 13049, which no source file
    declares;
  - the doc's rows (docs/ from SUNKEN_TEMPLE_GEAR_DOCS_DIR, the docs root, else REPO_ROOT / "docs"; skipped without
    it);
  - the triggers: "your melee hits" (0x14), "your attacks and damaging spells" (G9 A: 0x11154, damage type, hit
    phase); flat chances with internal cooldowns, no procs per minute; Dragon's Call's cooldown longer than the whelp;
  - the potency kinds: every damage payout base potency only, rebase exempt (G12 A); the absorb base potency, absorb
    kind (G10 A);
  - triggered spells have a range, payouts never proc, the proc rows pass the spell_proc lint (`--only items` skips
    it), potency is live (DefenseType), tooltips are tokens, the Use is off the GCD and positive with APPLY_AURA;
  - the Vial's jump: a script on the Equip, never on the infection (it never jumps again);
  - the whelp: the clock, the breath, the look, the helper engine (StrikeWithHelper, SummonHelper) and its columns;
  - the tier copies: the potencies on the primary ratio, every duration, chance, cooldown and the radius stay
    (per-tier values pinned below, the ratios from the replayed itemization tables); the G4 A Normal floors on the
    six rebuilt procs; the Normal tier's values at the required levels (48-52);
  - the sizing: each effect against the budget its 0.7 discount removed.

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
copies are built in memory from the declarations.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunken_temple_effects.py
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

EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "sunken_temple_effects.py"
CREATURES_FILE = TOOL_ROOT / "source" / "npcs" / "sunken_temple" / "items.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "SunkenTempleItemsLogic.h"
COMMON = MODULE_DIR / "SunkenTempleItemsCommon.h"
ENGINE = MODULE_DIR / "SunkenTempleItemsEngine.h"
SCRIPT = MODULE_DIR / "sunken_temple_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "sunken_temple_items_test.cpp"
DOCS_DIR = Path(os.environ.get("SUNKEN_TEMPLE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "sunken-temple-rework.md"
TRACKER = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"

(CLAW, CLAW_FIREBALL, BREATHER, BREATHER_FIREBALL, BUTCHER, REND, BLADE, CORRUPTION, FIST, DRAIN, VIAL, BLOOD, CALL,
 CLOCK, BREATH, LOOK, SCALE) = range(223100, 223117)
DECLARED = range(CLAW, SCALE + 1)
SLICE = range(223100, 223140)
HM_SLICE = range(223140, 223180)
RESERVATION = range(223100, 223200)
BUILD_START = 223600
WHELP = 301385
# the stock Chance on hit each rebuilt proc replaces, and the stock item it sits on
STOCK_PROCS = {CLAW: 15662, BREATHER: 16413, BUTCHER: 14118, BLADE: 18088, FIST: 18084, CALL: 13049}
STOCK_BASES = {CLAW: 12243, BREATHER: 10797, BUTCHER: 12463, BLADE: 10803, FIST: 10804, CALL: 10847}

APPLY_AURA = 6
SCHOOL_DAMAGE = 2
DUMMY_EFFECT = 3
HEALTH_LEECH = 9
PERIODIC_DAMAGE = 3
DUMMY_AURA = 4
PROC_TRIGGER_SPELL = 42
SCHOOL_ABSORB = 69
PERIODIC_DUMMY = 226
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_TARGET_ANY = 25
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
NO_REFLECTION = 0x00000080
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000
MECHANIC_BLEED = 15
DISPEL_MAGIC = 1
DMG_CLASS_MAGIC = 1
DMG_CLASS_MELEE = 2
MELEE_HITS = 0x14
DAMAGING = 0x11154
TRIGGERED_CAN_PROC = 0x2
RANGED = 0x40 | 0x100
PERIODIC_FLAG = 0x00040000

# item key (the LIST files) -> (spell, trigger)
ITEM_SPELLS = {
    "sunk_smoldering_claw": (CLAW, SpellTrigger.ON_EQUIP),
    "sunk_firebreather": (BREATHER, SpellTrigger.ON_EQUIP),
    "sunk_drakefang_butcher": (BUTCHER, SpellTrigger.ON_EQUIP),
    "sunk_blade_of_the_wretched": (BLADE, SpellTrigger.ON_EQUIP),
    "sunk_fist_of_the_damned": (FIST, SpellTrigger.ON_EQUIP),
    "sunk_vial_of_corrupted_blood": (VIAL, SpellTrigger.ON_EQUIP),
    "sunk_dragons_call": (CALL, SpellTrigger.ON_EQUIP),
    "sunk_shed_scale_of_the_dreamer": (SCALE, SpellTrigger.USE),
}
SCRIPTS = {
    (CLAW, "spell_sunk_item_smoldering_claw"), (BREATHER, "spell_sunk_item_firebreather"),
    (BUTCHER, "spell_sunk_item_drakefang_butcher"), (BLADE, "spell_sunk_item_blade_of_the_wretched"),
    (FIST, "spell_sunk_item_fist_of_the_damned"), (VIAL, "spell_sunk_item_vial_of_corrupted_blood"),
    (CALL, "spell_sunk_item_dragons_call"), (CLOCK, "spell_sunk_item_dragons_call_whelp"),
}
HIT_PROCS = (CLAW, BREATHER, BUTCHER, BLADE, FIST)      # one script class, spell_sunk_item_hit_proc
DAMAGE_PAYOUTS = (CLAW_FIREBALL, BREATHER_FIREBALL, REND, CORRUPTION, DRAIN, BLOOD, BREATH)
# (proc flags, type, phase, hit, attributes, chance, cooldown, charges, PPM)
PROC_ROWS = {
    CLAW: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
    BREATHER: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
    BUTCHER: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 20000, 0, 0),
    BLADE: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 10000, 0, 0),
    FIST: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 10000, 0, 0),
    VIAL: (DAMAGING, 0x1, 0x2, 0x3, 0, 25.0, 10000, 0, 0),
    CALL: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 20000, 0, 0),
}
TRIGGERS = {CLAW: CLAW_FIREBALL, BREATHER: BREATHER_FIREBALL, BUTCHER: REND, BLADE: CORRUPTION, FIST: DRAIN,
            VIAL: BLOOD, CALL: CLOCK}
# payout -> [(effect index, effect type, aura, base potency, kind, tick or 0)], duration, defense type, visual, school
DAMAGE_SHAPES = {
    CLAW_FIREBALL: ([(1, SCHOOL_DAMAGE, 0, 145.0, "direct", 0), (2, APPLY_AURA, PERIODIC_DAMAGE, 6.0, "periodic",
                                                                 2000)], 6000, DMG_CLASS_MAGIC, 67, School.FIRE),
    BREATHER_FIREBALL: ([(1, SCHOOL_DAMAGE, 0, 80.0, "direct", 0), (2, APPLY_AURA, PERIODIC_DAMAGE, 4.0, "periodic",
                                                                    2000)], 6000, DMG_CLASS_MAGIC, 67, School.FIRE),
    REND: ([(1, APPLY_AURA, PERIODIC_DAMAGE, 17.0, "periodic", 3000)], 30000, DMG_CLASS_MELEE, 372, School.NORMAL),
    CORRUPTION: ([(1, APPLY_AURA, PERIODIC_DAMAGE, 44.0, "periodic", 1000)], 3000, DMG_CLASS_MAGIC, 381,
                 School.SHADOW),
    DRAIN: ([(1, HEALTH_LEECH, 0, 85.0, "direct", 0)], 0, DMG_CLASS_MAGIC, 680, School.SHADOW),
    BLOOD: ([(1, APPLY_AURA, PERIODIC_DAMAGE, 8.0, "periodic", 2000)], 10000, DMG_CLASS_MAGIC, 7273, School.NATURE),
    BREATH: ([(1, SCHOOL_DAMAGE, 0, 30.0, "direct", 0)], 0, DMG_CLASS_MAGIC, 0, School.NATURE),
}
# the build's looks (HANDOFF 4.1; docs/dungeons/sunken-temple-rework.md): Acid Breath 12884's SV 2619 (the Weaver's
# Acid Spit), Slime Pool 66883's
BUILD_VISUALS = (2619,)

# The per-tier ratios item_spell_copies gives a `vanilla_dungeon` item (reference Heroic 66 Epic), read from the
# replayed itemization tables 2026-12-18 (see `_assert_generator_ratios`): tier -> (ilvl, quality, primary,
# secondary). The slot multiplier cancels (trinket and weapons alike). Normal is each item's own level, Rare.
TIER_RATIOS = {
    "normal_53": (53, 3, 0.5538, 0.5077),       # Firebreather 10797, Drakefang Butcher 12463 (53 / 48)
    "normal_54": (54, 3, 0.5538, 0.5077),       # Smoldering Claw, Blade, Fist (54 / 49), Vial of Corrupted Blood
    "normal_56": (56, 3, 0.5885, 0.5423),       # Shed Scale of the Dreamer (56 / 51, G30 A)
    "normal_57": (57, 3, 0.6058, 0.5538),       # Dragon's Call 10847 (57 / 52)
    "empowered_1": (76, 4, 1.0962, 1.3462),
    "empowered_2": (86, 4, 1.1346, 1.8333),
    "empowered_3": (96, 4, 1.2308, 2.4872),
}
NORMAL_TIER = {CLAW: "normal_54", BREATHER: "normal_53", BUTCHER: "normal_53", BLADE: "normal_54", FIST: "normal_54",
               VIAL: "normal_54", CALL: "normal_57", SCALE: "normal_56"}
REQUIRED_LEVEL = {CLAW: 49, BREATHER: 48, BUTCHER: 48, BLADE: 49, FIST: 49, VIAL: 49, CALL: 52, SCALE: 51}
HEROIC_TIERS = ("empowered_1", "empowered_2", "empowered_3")
# root -> [(scaled spell, effect index 0-based, potency field, the Heroic number)]
POTENCY = {
    CLAW: [(CLAW_FIREBALL, 0, "base_potency", 145.0), (CLAW_FIREBALL, 1, "base_potency", 6.0)],
    BREATHER: [(BREATHER_FIREBALL, 0, "base_potency", 80.0), (BREATHER_FIREBALL, 1, "base_potency", 4.0)],
    BUTCHER: [(REND, 0, "base_potency", 17.0)],
    BLADE: [(CORRUPTION, 0, "base_potency", 44.0)],
    FIST: [(DRAIN, 0, "base_potency", 85.0)],
    VIAL: [(BLOOD, 0, "base_potency", 8.0)],
    CALL: [(BREATH, 0, "base_potency", 30.0)],
    SCALE: [(SCALE, 0, "base_potency", 160.0)],
}
# G4 A: (payout, effect index 0-based) -> (the Normal floor, the stock value at the item's required level, that level,
# kind, time basis). The stock values: 15662 135 and 5, 16413 70 and 3, 14118 15, 18088 30, 18084 30; the breath's
# 52.5 = the stock whelp 8776's Acid Spit 9591 (64 to 86, 75 on average) about 3.5 times in its 15 sec, over 5 breaths.
NORMAL_FLOORS = {
    (CLAW_FIREBALL, 0): (67.0, 135, 49, "direct", 1500), (CLAW_FIREBALL, 1): (1.6, 5, 49, "periodic", 2000),
    (BREATHER_FIREBALL, 0): (36.0, 70, 48, "direct", 1500), (BREATHER_FIREBALL, 1): (0.8, 3, 48, "periodic", 2000),
    (REND, 0): (3.65, 15, 48, "periodic", 3000), (CORRUPTION, 0): (21.6, 30, 49, "periodic", 1000),
    (DRAIN, 0): (15.0, 30, 49, "direct", 1500), (BREATH, 0): (23.4, 52.5, 52, "direct", 1500),
}
FLOOR_ROOT = {CLAW_FIREBALL: CLAW, BREATHER_FIREBALL: BREATHER, REND: BUTCHER, CORRUPTION: BLADE, DRAIN: FIST,
              BREATH: CALL}
BINDING_FLOORS = {(BREATH, 0)}      # the breath's floor binds today (above the plain Normal ratio)

# The sizing method (the module docstring's "Sizing"): about 22 a second on a 66 Epic trinket, about 17 on a one-hand
# weapon, about 30 on a two-hander, a tank's 14.
TRINKET_BUDGET = 22.0
ONE_HAND_BUDGET = 17.0
TWO_HAND_BUDGET = 30.0
TANK_BUDGET = 14.0
SIZING_TOLERANCE = 0.15
MELEE_ATTEMPTS = 1.3                # landed melee hits (or attacks and damaging spells) a second

# The lint gap FX reports to INT (shared-file request): check_percent_field_potency does not list HEALTH_LEECH (9) as
# a damage shaped effect yet; once INT adds it the message is gone and the filter below finds nothing to drop.
LEECH_LINT_GAP = "spell 223109 (Drain Life) effect 0: potency on effect type 9 aura 0"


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


class SunkenTempleListEffectsTest(unittest.TestCase):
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

    def _proc(self, spell_id: int) -> tuple:
        row = self.procs[spell_id]
        return (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["AttributesMask"],
                row["Chance"], row["Cooldown"], row["Charges"], row["ProcsPerMinute"])

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    # --- ids and bindings ----------------------------------------------------------------------------------------

    def test_ids_sit_in_the_list_slice(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(SLICE))
        self.assertLess(max(DECLARED), HM_SLICE.start)      # the hard mode items (STG-HM) start there
        self.assertLess(max(DECLARED), BUILD_START)         # the build's planned `sunken_temple` starts there
        self.assertEqual(set(self.procs), set(PROC_ROWS))
        self.assertEqual(self.reg.creature_templates, [])   # the whelp lives in source/npcs/sunken_temple/items.py
        self.assertEqual([int(c["entry"]) for c in self.creatures.creature_templates], [WHELP])
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple_items", {"creature": {WHELP}}), [])
        self.assertEqual(self.creatures.spells, [])

    def test_the_cpp_headers_name_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_SMOLDERING_CLAW": CLAW, "SPELL_SMOLDERING_CLAW_FIREBALL": CLAW_FIREBALL,
            "SPELL_FIREBREATHER": BREATHER, "SPELL_FIREBREATHER_FIREBALL": BREATHER_FIREBALL,
            "SPELL_DRAKEFANG_BUTCHER": BUTCHER, "SPELL_DRAKEFANG_REND": REND, "SPELL_BLADE_OF_THE_WRETCHED": BLADE,
            "SPELL_BLADE_CORRUPTION": CORRUPTION, "SPELL_FIST_OF_THE_DAMNED": FIST, "SPELL_FIST_DRAIN_LIFE": DRAIN,
            "SPELL_VIAL_OF_CORRUPTED_BLOOD": VIAL, "SPELL_VIAL_CORRUPTED_BLOOD": BLOOD, "SPELL_DRAGONS_CALL": CALL,
            "SPELL_DRAGONS_CALL_WHELP": CLOCK, "SPELL_EMERALD_BREATH": BREATH, "SPELL_EMERALD_BREATH_LOOK": LOOK,
            "SPELL_SHED_SCALE_OF_THE_DREAMER": SCALE,
        })
        self.assertEqual(re.findall(r"\b(NPC_[A-Z_]+)\s*=\s*(\d+)", self.header),
                         [("NPC_EMERALD_DRAGON_WHELP", str(WHELP))])
        self.assertIn(f"kSpellsSunkenTempleItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsListEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", self.common)
        self.assertIn("kCreaturesSunkenTempleItems{ 301385, 301389 }", self.common)
        self.assertIn(f"kCreaturesListEffects{{ {WHELP}, {WHELP} }}", self.common)
        self.assertIn("kCreaturesHardModeEffects{ 301386, 301386 }", self.common)
        self.assertIn(f"kSpellsListDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            CLAW: "Smoldering Claw", CLAW_FIREBALL: "Fireball", BREATHER: "Firebreather", BREATHER_FIREBALL: "Fireball",
            BUTCHER: "Drakefang Butcher", REND: "Rend", BLADE: "Blade of the Wretched", CORRUPTION: "Corruption",
            FIST: "Fist of the Damned", DRAIN: "Drain Life", VIAL: "Vial of Corrupted Blood", BLOOD: "Corrupted Blood",
            CALL: "Dragon's Call", CLOCK: "Dragon's Call", BREATH: "Emerald Breath", LOOK: "Emerald Breath",
            SCALE: "Shed Scale of the Dreamer",
        })
        # the common header is pure (the hard mode header includes it too); the engine glue is the one shared header
        for include in re.findall(r'#include [<"]([^>"]+)[>"]', self.common):
            self.assertIn(include, {"array", "cstddef", "cstdint"})
        for include in re.findall(r'#include [<"]([^>"]+)[>"]', self.header):
            self.assertIn(include, {"ItemSpellCopies.h", "SunkenTempleItemsCommon.h", "cstdint"})
        self.assertIn('#include "SunkenTempleItemsCommon.h"', self.engine)
        self.assertIn('#include "SunkenTempleItemsEngine.h"', self.source)
        for glue in ("inline CastStamp StampOf(", "inline PayoutTarget StateOf(", "inline AllyTarget AllyOf(",
                     "inline ProcCast CastOf(", "inline HelpfulCast HelpfulOf(", "inline uint32 TierSpell(",
                     "inline Place PlaceOf(", "inline bool StillThere(", "inline Unit* JumpTarget(",
                     "inline void DismissHelpers(", "inline ObjectGuid SummonHelper(", "inline Unit* HelperTarget(",
                     "inline bool StrikeWithHelper("):
            self.assertIn(glue, self.engine)
        # no duplicated glue in the .cpp (BFDG-R N3), no anonymous namespace, the include block sorted
        for name in ("NowMs()\n{", "StampOf(Spell const* spell)\n{", "StateOf(Unit* wearer", "CastOf(Unit* wearer"):
            self.assertNotIn(f"static {name}", self.source)
        self.assertNotIn("namespace\n{", self.source)
        for text in (self.source, self.engine):
            quoted = re.findall(r'#include "([^"]+)"', text)
            self.assertEqual(quoted, sorted(quoted, key=str.lower))

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        registered |= set(re.findall(r'RegisterSpellScriptWithArgs\(\w+, "(\w+)"\)', self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_sunk_item_") for name in registered))
        self.assertIn("void AddSC_sunken_temple_items()", self.source)
        for spell_id in HIT_PROCS:
            name = next(n for s, n in SCRIPTS if s == spell_id)
            self.assertIn(f'RegisterSpellScriptWithArgs(spell_sunk_item_hit_proc, "{name}")', self.source)
        # the payouts are pure data: no script casts a scaled family spell by its base id (the clock, the breath and
        # the infection go through TierSpell; the look is one spell for every tier)
        self.assertEqual(set(DECLARED) - {spell_id for spell_id, _ in bound},
                         {CLAW_FIREBALL, BREATHER_FIREBALL, REND, CORRUPTION, DRAIN, BLOOD, BREATH, LOOK, SCALE})
        for name in ("SPELL_SMOLDERING_CLAW_FIREBALL", "SPELL_FIREBREATHER_FIREBALL", "SPELL_DRAKEFANG_REND",
                     "SPELL_BLADE_CORRUPTION", "SPELL_FIST_DRAIN_LIFE", "SPELL_SHED_SCALE_OF_THE_DREAMER"):
            self.assertNotIn(name, self.source)
        for name in ("SPELL_VIAL_CORRUPTED_BLOOD", "SPELL_EMERALD_BREATH", "SPELL_DRAGONS_CALL_WHELP"):
            self.assertIn(f"TierSpell(GetSpellInfo(), {name})", self.source)
            self.assertNotRegex(self.source, rf"CastSpell\([^;]*(?<!TierSpell\(GetSpellInfo\(\), )\b{name}\b(?!_)")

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
        """G11 A: the rebuilt procs are new spells; the stock 15662, 16413, 14118, 18088, 18084 and 13049 (and the
        stock whelp's Acid Spit 9591, creature 8776) are never declared or edited in source/."""
        for path in (TOOL_ROOT / "source").rglob("*.py"):
            text = path.read_text()
            for stock in tuple(STOCK_PROCS.values()) + (9591,):
                self.assertNotRegex(text, rf"\bid\s*=\s*{stock}\b", f"{path.name} declares {stock}")
                self.assertNotRegex(text, rf"\b\w+_{stock}\s*=\s*spell\(", f"{path.name} declares {stock}")
            self.assertNotRegex(text, r"creature_template\(\s*8776\b", f"{path.name} declares 8776")

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set SUNKEN_TEMPLE_GEAR_DOCS_DIR)")
    def test_the_doc_rows(self):
        """The doc's list rows (## Loot, decisions 63 and 64) name each effect; the tracker's rows match."""
        for path in (DOC, TRACKER):
            text = path.read_text()
            rows = {line for line in text.splitlines() if line.startswith("|")}

            def row(name: str) -> str:
                found = [line for line in rows if f"| {name} |" in line or f"| **{name}** |" in line]
                self.assertEqual(len(found), 1, (path.name, name))
                return found[0]

            self.assertIn("keeps its Fireball proc", row("Smoldering Claw"))
            self.assertIn("keeps its Fireball proc", row("Firebreather"))
            self.assertIn("keeps its Rend proc", row("Drakefang Butcher"))
            self.assertIn("keeps its Corruption proc", row("Blade of the Wretched"))
            self.assertIn("keeps its Drain Life proc", row("Fist of the Damned"))
            self.assertIn("keeps its whelp proc", row("Dragon's Call"))
            self.assertIn("Crit, Proc Chance; proc", row("Vial of Corrupted Blood"))
            self.assertIn("Dodge, Versatility; Use", row("Shed Scale of the Dreamer"))

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_triggered_spells_have_a_range(self):
        for spell_id in DAMAGE_PAYOUTS + (LOOK,):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 40.0, spell_id)
        for spell_id in (CLOCK, SCALE):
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
        errors = lint.check_percent_field_potency(entries)
        self.assertEqual([e for e in errors if not e.startswith(LEECH_LINT_GAP)], [])
        if HEALTH_LEECH in getattr(lint, "_POTENCY_EFFECT_TYPES", frozenset()):
            self.assertEqual(errors, [])

    def test_payouts_never_proc(self):
        for spell_id in DAMAGE_PAYOUTS + (LOOK, CLOCK, SCALE):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in DAMAGE_PAYOUTS:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & ALWAYS_HIT, spell_id)
        for spell_id, row in self.procs.items():
            self.assertFalse(int(row["AttributesMask"]) & TRIGGERED_CAN_PROC, spell_id)   # triggered hits never
            self.assertEqual(row["ProcsPerMinute"], 0, spell_id)                 # flat chances (Systems.md 5)
            self.assertEqual((row["SpellFamilyName"], row["Charges"]), (0, 0), spell_id)
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (row["ProcFlags"], int(row["Chance"])), spell_id)
            self.assertGreater(row["Cooldown"], 0, spell_id)                     # every proc has a throttle
            self.assertFalse(row["ProcFlags"] & PERIODIC_FLAG, spell_id)         # no tick ever rolls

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
            self.assertNotIn(int(raw.get("SpellVisualID_1") or 0), BUILD_VISUALS, spell_id)
        for spell_id, shape in DAMAGE_SHAPES.items():                            # potency is live
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), shape[2], spell_id)
        for spell_id in PROC_ROWS:
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
        for spell_id in (CLOCK, LOOK, SCALE) + DAMAGE_PAYOUTS:
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & PASSIVE, spell_id)
        self.assertIn("every $223101t2 sec for $223101d", self._description(CLAW))
        self.assertIn("every $223103t2 sec for $223103d", self._description(BREATHER))
        self.assertIn("every $223105t1 sec for $223105d", self._description(BUTCHER))
        self.assertIn("every $223107t1 sec for $223107d", self._description(BLADE))
        self.assertIn("heal you for the amount drained", self._description(FIST))
        self.assertIn("every $223111t1 sec for $223111d. It also jumps to one other enemy in combat within $a2 yd",
                      self._description(VIAL))
        self.assertIn("every $223113t1 sec for $223113d", self._description(CALL))
        self.assertIn("for $d", self._description(SCALE))
        # the look is named by no text, so no tier copies it (one look for every tier)
        for spell_id in DECLARED:
            self.assertNotIn(f"${LOOK}", self._raw(spell_id).get("Description_Lang_enUS") or "", spell_id)

    # --- each effect ---------------------------------------------------------------------------------------------

    def test_proc_rows(self):
        for spell_id, row in PROC_ROWS.items():
            self.assertEqual(self._proc(spell_id), row, spell_id)
        for spell_id, payout in TRIGGERS.items():
            aura = self._effect(spell_id)
            self.assertEqual((aura["type"], aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                             (APPLY_AURA, PROC_TRIGGER_SPELL, payout, TARGET_UNIT_CASTER), spell_id)
        for spell_id in HIT_PROCS + (CALL,):            # "your melee hits": no ranged swing or ability, one effect
            self.assertFalse(self.procs[spell_id]["ProcFlags"] & RANGED, spell_id)
            self.assertEqual(len(self._effects(spell_id)), 1, spell_id)
        # "your attacks and damaging spells" (G9 A): harmful spells and every weapon hit
        self.assertEqual(self.procs[VIAL]["ProcFlags"] & 0x154, 0x154)
        self.assertEqual(self.procs[VIAL]["ProcFlags"] & 0x11000, 0x11000)
        # Dragon's Call: the internal cooldown is longer than the whelp's life (one whelp per wearer)
        self.assertGreater(self.procs[CALL]["Cooldown"], self.spells[CLOCK]["duration_ms"])

    def test_hit_procs(self):
        """The five melee hit procs share one script: one roll per cast after the payout rule; the data triggers the
        tier's payout. The Vial and Dragon's Call use the same rule."""
        script = self._script("spell_sunk_item_hit_proc")
        self.assertIn("HitProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),", script)
        self.assertIn("StateOf(wearer, eventInfo.GetActionTarget()))", script)
        self.assertIn("DoCheckProc", script)
        self.assertNotIn("CastSpell", script)
        for name in ("spell_sunk_item_vial_of_corrupted_blood", "spell_sunk_item_dragons_call"):
            self.assertIn("HitProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),",
                          self._script(name))
        state = self.engine.split("inline PayoutTarget StateOf(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("IsInCombat()", "HasBreakableByDamageCrowdControlAura(", "PlayerSide(",
                     "IsValidAttackTarget(", "IsAlive()"):
            self.assertIn(rule, state)
        self.assertIn("m_CastItem", self.engine)                                # never an item's spell
        logic = self.header.split("constexpr bool HitProcRolls(", 1)[1].split("\n    }\n", 1)[0]
        self.assertLess(logic.index("HitCounts(cast, victim)"), logic.index("TakeRoll(rolled, now)"))

    def test_the_vial_jumps_once(self):
        """G9 A: effect 2 carries the jump's radius (5 yd, the same every tier); the Equip's script (AfterEffectProc,
        after the data infected the enemy hit) lands the same tier's infection on the nearest other enemy a payout may
        reach that the enemy hit can see. The infection itself has no script and no proc row, so it never jumps."""
        self.assertEqual(len(self._effects(VIAL)), 2)
        radius = self._effect(VIAL, 2)
        self.assertEqual((radius["type"], radius["apply_aura"], radius["implicit_target_a"], radius["radius_yards"]),
                         (APPLY_AURA, DUMMY_AURA, TARGET_UNIT_CASTER, 5.0))
        self.assertNotIn(BLOOD, {int(r["spell_id"]) for r in self.reg.spell_script_names})
        self.assertNotIn(BLOOD, self.procs)
        self.assertFalse(int(self._raw(BLOOD).get("CumulativeAura") or 0))     # a new one refreshes
        self.assertFalse(int(self.spells[BLOOD].get("dispel") or 0))
        script = self._script("spell_sunk_item_vial_of_corrupted_blood")
        for rule in ("AfterEffectProc", "JumpTarget(wearer, enemyHit, radius)", "kVialJumpRadiusEffect",
                     "CalcRadius(", "TierSpell(GetSpellInfo(), SPELL_VIAL_CORRUPTED_BLOOD)", "SPELL_AURA_PROC_TRIGGER"):
            self.assertIn(rule, script)
        self.assertNotIn("PreventDefaultAction", script)                     # the data infects the enemy hit
        jump = self.engine.split("inline Unit* JumpTarget(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("AnyUnfriendlyUnitInObjectRangeCheck", "StateOf(wearer, unit)", "IsWithinLOSInMap(unit)",
                     "unit == enemyHit", "PickJump("):
            self.assertIn(rule, jump)
        pick = self.common.split("constexpr bool JumpHolds(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("!candidate.isEnemyHit", "PayoutReaches(candidate.state)", "candidate.inSightOfEnemyHit"):
            self.assertIn(rule, pick)

    def test_dragons_call_whelp(self):
        """G13 A: the Equip casts the tier's clock on the wearer and calls the whelp; the clock (10 sec, a
        PERIODIC_DUMMY every 2 sec: 5 breaths) holds the whelp; each tick the whelp shows the look and the wearer
        casts the tier's breath at its current target, found again each tick (selection, else victim), only if a
        payout may reach it and the whelp sees it; one whelp per wearer."""
        clock = self._effect(CLOCK)
        self.assertEqual((clock["type"], clock["apply_aura"], clock["amplitude"], clock["implicit_target_a"]),
                         (APPLY_AURA, PERIODIC_DUMMY, 2000, TARGET_UNIT_CASTER))
        self.assertEqual(self.spells[CLOCK]["duration_ms"], 10000)
        self.assertEqual(self.spells[CLOCK]["duration_ms"] // clock["amplitude"], 5)
        self.assertFalse(int(self.spells[CLOCK].get("attributes") or 0) & AURA_IS_DEBUFF)
        look = self._effect(LOOK)
        self.assertEqual((look["type"], look["implicit_target_a"]), (DUMMY_EFFECT, TARGET_UNIT_TARGET_ANY))
        self.assertEqual((int(self._raw(LOOK)["SpellVisualID_1"]), float(self._raw(LOOK)["Speed"])), (854, 24.0))
        self.assertEqual(float(self._raw(BREATH)["Speed"]), 24.0)              # lands with the spit
        call = self._script("spell_sunk_item_dragons_call")
        for rule in ("PreventDefaultAction()", "TierSpell(GetSpellInfo(), SPELL_DRAGONS_CALL_WHELP)",
                     "wearer->CastSpell(wearer, clockId, true, nullptr, aurEff)", "kWhelpScript", "->Call()"):
            self.assertIn(rule, call)
        whelp = self._script("spell_sunk_item_dragons_call_whelp")
        for rule in ("SummonHelper(wearer, NPC_EMERALD_DRAGON_WHELP, HelperLifeMs(GetMaxDuration()))",
                     "PlaceOf(wearer)", "StrikeWithHelper(", "SPELL_EMERALD_BREATH_LOOK",
                     "TierSpell(GetSpellInfo(), SPELL_EMERALD_BREATH)", "SPELL_AURA_PERIODIC_DUMMY"):
            self.assertIn(rule, whelp)
        self.assertIn('kWhelpScript = "spell_sunk_item_dragons_call_whelp"', self.source)
        strike = self.engine.split("inline bool StrikeWithHelper(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("StillThere(wearer, place)", "ObjectAccessor::GetCreature(*wearer, helperGuid)",
                     "HelperTarget(wearer, strike.pick)", "IsWithinLOSInMap(target)", "HelperStrikes(strike)",
                     "helper->CastSpell(target, lookId, true)", "wearer->CastSpell(target, payoutId, true, nullptr,"):
            self.assertIn(rule, strike)
        target = self.engine.split("inline Unit* HelperTarget(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("GetSelectedUnit()", "GetVictim()", "PickHelperTarget("):
            self.assertIn(rule, target)
        summon = self.engine.split("inline ObjectGuid SummonHelper(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("DismissHelpers(wearer, entry)", "GetFirstCollisionPosition(", "TEMPSUMMON_TIMED_DESPAWN",
                     "REACT_PASSIVE", "MoveFollow("):
            self.assertIn(rule, summon)
        dismiss = self.engine.split("inline void DismissHelpers(", 1)[1].split("\n    }\n", 1)[0]
        self.assertIn("GetSummonerGUID() == wearer->GetGUID()", dismiss)
        self.assertIn("DespawnOrUnsummon()", dismiss)

    def test_the_whelp(self):
        """Creature 301385: a look only (the Stratholme helper's columns), the stock Emerald Dragon Whelp's display
        694; the stock 8776 is not touched."""
        (whelp,) = self.creatures.creature_templates
        self.assertEqual((whelp["name"], whelp["type"], whelp["faction"], whelp["unit_flags"], whelp["flags_extra"],
                          whelp["DamageModifier"], whelp["lootid"], whelp["ScriptName"], whelp["AIName"]),
                         ("Emerald Dragon Whelp", 2, 35, 0x2 | 0x02000000, 0x40, 0.0, 0, "", ""))
        (model,) = self.creatures.creature_template_models
        self.assertEqual((model["CreatureID"], model["CreatureDisplayID"]), (WHELP, 694))

    def test_shed_scale_use_is_positive_and_bots_press_it(self):
        """G10 A: SpellInfo::_IsPositiveEffect: no AURA_IS_DEBUFF attribute, a SCHOOL_ABSORB APPLY_AURA on the caster.
        UseTrinketAction presses a positive Use with an APPLY_AURA effect. Off the GCD, 2 min, 10 sec; the absorb on
        base potency (a tank self effect), every school."""
        scale = self.spells[SCALE]
        self.assertFalse(int(scale.get("attributes") or 0) & (AURA_IS_DEBUFF | PASSIVE))
        self.assertEqual(len(self._effects(SCALE)), 1)
        absorb = self._effect(SCALE)
        self.assertEqual((absorb["type"], absorb["apply_aura"], absorb["misc_value"], absorb["implicit_target_a"]),
                         (APPLY_AURA, SCHOOL_ABSORB, 127, TARGET_UNIT_CASTER))
        declared = self._declared(SCALE)
        self.assertEqual((declared.base_potency, declared.sp_potency or 0, declared.ap_potency or 0,
                          declared.potency_kind, declared.rebase_exempt), (160.0, 0, 0, "absorb", True))
        self.assertTrue(absorb.get("_potency"))
        raw = self._raw(SCALE)
        self.assertEqual((raw["StartRecoveryTime"], raw["StartRecoveryCategory"], scale["cooldown_ms"],
                          scale["duration_ms"]), (0, 0, 120000, 10000))
        self.assertFalse(int(raw.get("DispelType") or scale.get("dispel") or 0))

    def test_damage_payouts(self):
        """G12 A: every damage payout a flat number per item level (base potency only, rebase exempt); the stock
        shapes (G11 A, G15 A, G16 A, G17 A); the stock looks (HANDOFF 4.1) and none of the build's."""
        for spell_id, (effects, duration, defense, visual, school) in DAMAGE_SHAPES.items():
            self.assertEqual(int(self.spells[spell_id]["school"]), int(school), spell_id)
            self.assertEqual(len(self._effects(spell_id)), len(effects), spell_id)
            for index, effect_type, aura, potency, kind, tick in effects:
                declared = self._declared(spell_id, index - 1)
                self.assertEqual((declared.base_potency, declared.sp_potency or 0, declared.ap_potency or 0,
                                  declared.potency_kind, declared.rebase_exempt), (potency, 0, 0, kind, True),
                                 (spell_id, index))
                effect = self._effect(spell_id, index)
                self.assertTrue(effect.get("_potency"), (spell_id, index))
                self.assertEqual((effect["type"], effect.get("apply_aura") or 0, effect.get("amplitude") or 0,
                                  effect["implicit_target_a"]),
                                 (effect_type, aura, tick, TARGET_UNIT_TARGET_ENEMY), (spell_id, index))
            self.assertEqual(self.spells[spell_id]["duration_ms"], duration, spell_id)
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), defense, spell_id)
            self.assertEqual(int(self._raw(spell_id).get("SpellVisualID_1") or 0), visual, spell_id)
        # Rend: the bleed mechanic on the spell and the effect (Unit::IsDamageReducedByArmor), no dispel, no stacks
        self.assertEqual((self.spells[REND]["mechanic"], self._effect(REND)["mechanic"]),
                         (MECHANIC_BLEED, MECHANIC_BLEED))
        self.assertFalse(int(self._raw(REND).get("DispelType") or self.spells[REND].get("dispel") or 0))
        self.assertFalse(int(self._raw(REND).get("CumulativeAura") or 0))
        # Corruption: dispel type Magic (18088's, G17 A)
        self.assertEqual(self.spells[CORRUPTION]["dispel"], DISPEL_MAGIC)
        # Drain Life: the heal is the damage drained (EffectMultipleValue 1, 18084's)
        self.assertEqual(float(self._raw(DRAIN)["EffectMultipleValue_1"]), 1.0)
        # no list payout is a direct physical hit: the Haunting Mark needs no skip (IsItemSpell kept for a later one)
        for spell_id, (effects, _, defense, _, school) in DAMAGE_SHAPES.items():
            if school == School.NORMAL:
                self.assertTrue(all(e[1] == APPLY_AURA for e in effects), spell_id)
        self.assertIn("constexpr bool IsItemSpell(std::uint32_t spellId)", self.header)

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

    def _ratio(self, root, tier):
        return TIER_RATIOS[NORMAL_TIER[root] if tier == "normal" else tier][2]

    def test_scaled_tiers(self):
        """The copy families and what grows: every potency on the primary ratio; durations, ticks, chances, cooldowns
        and the radius stay; the look is in no family (one spell every tier)."""
        from lib import item_spell_copies  # noqa: PLC0415

        index = self._index(item_spell_copies)
        families = {CLAW: [CLAW, CLAW_FIREBALL], BREATHER: [BREATHER, BREATHER_FIREBALL], BUTCHER: [BUTCHER, REND],
                    BLADE: [BLADE, CORRUPTION], FIST: [FIST, DRAIN], VIAL: [VIAL, BLOOD], CALL: [CALL, CLOCK, BREATH],
                    SCALE: [SCALE]}
        for root, family in families.items():
            self.assertEqual(sorted(index.family(root)), family, root)
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self._assert_generator_ratios(item_spell_copies)
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        for tier in ("normal",) + HEROIC_TIERS:
            for root, lines in POTENCY.items():
                ratio = self._ratio(root, tier)
                copies = self._copies(item_spell_copies, index, root, tier)
                for spell_id, effect, field, heroic in lines:
                    value = getattr(copies[spell_id].effects[effect], field)
                    floor = NORMAL_FLOORS.get((spell_id, effect))
                    expected = heroic * ratio
                    if tier == "normal" and floor is not None:
                        expected = max(expected, floor[0])
                    self.assertAlmostEqual(value, expected, places=3, msg=(root, tier, spell_id, effect))
                    self.assertEqual(copies[spell_id].duration_ms, self.spells[spell_id]["duration_ms"], (root, tier))
                if root in TRIGGERS:
                    self.assertEqual(copies[root].effects[0].trigger_spell, remap[TRIGGERS[root]], (root, tier))
            vial = self._copies(item_spell_copies, index, VIAL, tier)[VIAL]
            self.assertEqual(vial.effects[1].radius_yards, 5.0, tier)                    # the jump never widens
            call = self._copies(item_spell_copies, index, CALL, tier)
            self.assertEqual((call[CLOCK].duration_ms, call[CLOCK].effects[0].amplitude), (10000, 2000), tier)
            self.assertNotIn(LOOK, call)
            scale = self._copies(item_spell_copies, index, SCALE, tier)[SCALE]
            self.assertEqual((scale.cooldown_ms, scale.duration_ms), (120000, 10000), tier)     # G23 A: its own
        for root, lines in POTENCY.items():
            for spell_id, effect, field, heroic in lines:
                self.assertEqual(getattr(self._declared(spell_id, effect), field), heroic)

    def test_normal_floors(self):
        """G4 A: the six rebuilt damage procs carry a Normal copy_floor on every potency line, sized so the item's
        required level reads the stock spell or more (and not much more); the trinkets carry none. Five sit below the
        plain ratio (they bind only if a retune lowers the Heroic number, checked on a lowered twin); the breath's binds
        today."""
        from lib import item_spell_copies, potency  # noqa: PLC0415

        for spell_id in DECLARED:
            floors = {n: e.copy_floor for n, e in enumerate(self._effects(spell_id)) if e.copy_floor is not None}
            expected = {index: {"normal": value[0]} for (payout, index), value in NORMAL_FLOORS.items()
                        if payout == spell_id}
            self.assertEqual(floors, expected, spell_id)
        for (payout, index), (floor, stock, level, kind, t_ms) in NORMAL_FLOORS.items():
            self.assertGreaterEqual(_flat(potency, floor, kind, t_ms, level), stock, (payout, index))
            self.assertLess(_flat(potency, floor, kind, t_ms, level), stock * 1.1 + 1, (payout, index))
            root = FLOOR_ROOT[payout]
            ratio = TIER_RATIOS[NORMAL_TIER[root]][2]
            plain = getattr(self._declared(payout, index), "base_potency") * ratio
            if (payout, index) in BINDING_FLOORS:
                self.assertLess(plain, floor, (payout, index))
                self.assertLess(floor, getattr(self._declared(payout, index), "base_potency"))   # below Heroic
            else:
                self.assertGreater(plain, floor, (payout, index))
            lowered = dataclasses.replace(self._declared(payout, index), base_potency=floor / ratio / 2)
            scaled = item_spell_copies._scaled_effect(lowered, ratio, {}, None, "normal")
            self.assertEqual(scaled.base_potency, floor, (payout, index))
            self.assertEqual(item_spell_copies._scaled_effect(lowered, ratio, {}, None, "empowered_1").base_potency,
                             lowered.base_potency * ratio, (payout, index))

    def test_normal_values_at_the_levels_that_wear_them(self):
        """The Normal tier's numbers at the required level (HANDOFF 4: the leveling caveat): the Claw's Fireball about
        163 and 9 a tick at 49 (stock 135 and 5), Firebreather's about 86 and 6 at 48 (stock 70 and 3), the Rend 37 a
        tick at 48 (stock 15), the Corruption 32 a tick at 49 (stock 30), the drain about 96 at 49 (stock 30), the Vial
        13 a tick at 49, the breath 52.5 at 52 (its floor), the absorb about 796 at 51."""
        from lib import potency  # noqa: PLC0415

        def normal(root, heroic, payout=None, index=0):
            value = heroic * TIER_RATIOS[NORMAL_TIER[root]][2]
            floor = NORMAL_FLOORS.get((payout, index))
            return max(value, floor[0]) if floor else value

        level = REQUIRED_LEVEL
        self.assertAlmostEqual(_flat(potency, normal(CLAW, 145.0), "direct", 1500, level[CLAW]), 162.75, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(CLAW, 6.0), "periodic", 2000, level[CLAW]), 9.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(BREATHER, 80.0), "direct", 1500, level[BREATHER]), 86.1,
                               delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(BREATHER, 4.0), "periodic", 2000, level[BREATHER]), 6.0,
                               delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(BUTCHER, 17.0), "periodic", 3000, level[BUTCHER]), 37.0,
                               delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(BLADE, 44.0), "periodic", 1000, level[BLADE]), 32.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(FIST, 85.0), "direct", 1500, level[FIST]), 95.55, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(VIAL, 8.0), "periodic", 2000, level[VIAL]), 13.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(CALL, 30.0, BREATH), "direct", 1500, level[CALL]), 52.5,
                               delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(SCALE, 160.0), "absorb", 1500, level[SCALE]), 796.0, delta=2.0)
        # the Heroic tier at 60 for comparison (the declared spells)
        self.assertAlmostEqual(_flat(potency, 145.0, "direct", 1500), 387.45, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 80.0, "direct", 1500), 214.2, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 17.0, "periodic", 3000), 91.0, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 44.0, "periodic", 1000), 78.0, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 85.0, "direct", 1500), 227.85, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 8.0, "periodic", 2000), 29.0, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 30.0, "direct", 1500), 79.8, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 160.0, "absorb", 1500), 1695.0, delta=5.0)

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

        def fireball(direct, burn):
            return _flat(potency, direct, "direct", 1500) + 3 * _flat(potency, burn, "periodic", 2000)

        near(fireball(145.0, 6.0) / self._every(CLAW, MELEE_ATTEMPTS), TWO_HAND_BUDGET, "Smoldering Claw")
        near(fireball(80.0, 4.0) / self._every(BREATHER, MELEE_ATTEMPTS), ONE_HAND_BUDGET, "Firebreather")
        self.assertAlmostEqual(self._uptime(BUTCHER, REND, MELEE_ATTEMPTS), 0.99, delta=0.01)
        near(self._uptime(BUTCHER, REND, MELEE_ATTEMPTS) * _flat(potency, 17.0, "periodic", 3000) / 3,
             TWO_HAND_BUDGET, "Drakefang Butcher")
        near(3 * _flat(potency, 44.0, "periodic", 1000) / self._every(BLADE, MELEE_ATTEMPTS), ONE_HAND_BUDGET,
             "Blade of the Wretched")
        near(_flat(potency, 85.0, "direct", 1500) / self._every(FIST, MELEE_ATTEMPTS), ONE_HAND_BUDGET,
             "Fist of the Damned")
        self.assertAlmostEqual(self._uptime(VIAL, BLOOD, MELEE_ATTEMPTS), 0.76, delta=0.02)
        near(2 * self._uptime(VIAL, BLOOD, MELEE_ATTEMPTS) * _flat(potency, 8.0, "periodic", 2000) / 2,
             TRINKET_BUDGET, "Vial of Corrupted Blood at 2")
        breaths = self.spells[CLOCK]["duration_ms"] // self._effect(CLOCK)["amplitude"]
        near(breaths * _flat(potency, 30.0, "direct", 1500) / self._every(CALL, MELEE_ATTEMPTS), ONE_HAND_BUDGET,
             "Dragon's Call")
        near(_flat(potency, 160.0, "absorb", 1500) / (self.spells[SCALE]["cooldown_ms"] / 1000), TANK_BUDGET,
             "Shed Scale of the Dreamer")

    def test_round_visible_numbers(self):
        """Chances in multiples of 5 (mem: round visible numbers)."""
        for row in self.procs.values():
            self.assertEqual(row["Chance"] % 5, 0, row["SpellId"])

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestOneRollPerCast", "TestFiltersBeforeTheRoll", "TestPayoutTarget", "TestProcCast",
                     "TestAllyTarget", "TestHelpfulCast", "TestHitProc", "TestJump", "TestHelperClock", "TestPlace"):
            self.assertIn(f"    {name}();", text, name)
        self.assertIn('#include "../src/SunkenTemple/SunkenTempleItemsLogic.h"', text)
        self.assertNotIn("SunkenTempleItemsEngine.h", text)                     # host tests stay pure


if __name__ == "__main__":
    unittest.main()
