"""
The Blackfathom Deeps list item effects (the Blackfathom Deeps gear stage, BFDG-FX):
source/items/blackfathom_deeps_effects.py and the scripts in modules/mod-dungeon-bosses
(src/BlackfathomDeeps/blackfathom_deeps_items.cpp, BlackfathomDeepsItemsLogic.h, BlackfathomDeepsItemsCommon.h, host
test tests/blackfathom_deeps_items_test.cpp). The items that carry them are the two LIST files
(blackfathom_deeps_shallows.py: Geyser Stone, Darkwater Talwar, Puffer Bladder; blackfathom_deeps_depths.py: Twilight
Dreamstone, Bite of Serra'kis, Strike of the Hydra, Fang of Aku'mai); their own tests check the lists.

Checks:
  - the ids: 218760-218772 in the reservation's list slice (218760-218799), below the hard mode slice (218800) and the
    build's `blackfathom_deeps` block (221000); the C++ headers name the same ids and slices; every scripted_by() name
    is a script blackfathom_deeps_items.cpp registers (prefix `spell_bfd_item_`); no creature;
  - each effect's item carries it with the right trigger and scale (skipped for an item whose LIST file has not
    landed); the rebuilt procs replace stock 16408, 8313 and 13526, which no source file declares or edits;
  - the doc's numbers (8 yd, 2 sec, 15 sec, 6 sec, 3 stacks, 2 min) are the spells' (docs/ from
    BLACKFATHOM_DEEPS_GEAR_DOCS_DIR, the docs root, else REPO_ROOT / "docs"; skipped without it);
  - the triggers: "your helpful spells" (G4 A: positive magic and none class, heal or no-heal type, hit phase), "your
    melee hits" (landed melee swings and abilities, ranged excluded, damage type, hit phase); flat chances with
    internal cooldowns, no procs per minute;
  - the potency kinds: every damage payout base potency only, rebase exempt, no spell power or attack power (G7 A);
    the Geyser's heal on spell power potency; Lucid's Crit rating a MOD_RATING amount;
  - triggered spells have a range, payouts never proc, the proc rows pass the spell_proc lint (`--only items` skips
    it), item spells pass the triggered-cast rules, potency is live (DefenseType), tooltips are tokens, visible
    auras are not passive, the Uses are off the GCD;
  - the Dreamstone's Use is a positive APPLY_AURA the bots press; the Puffer's Use is an enemy-unit DUMMY within 30 yd
    (bots press it at their target), refused by its script on a target a payout may not reach;
  - the area payouts: the Geyser's allies (group or raid, most injured, MaxTargets 5), the Puffer's enemies in combat
    in sight of the spot (IGNORE_LINE_OF_SIGHT, MaxTargets 5); the scripts roll after the filters and cast nothing
    inside a callback but the fuse's queued event;
  - the tier copies: the potencies on the primary ratio, Lucid's rating on the secondary-curve ratio; durations,
    chances, cooldowns, stacks, radii and caps stay (per-tier values pinned below, the ratios from the replayed
    itemization tables), and the Normal tier's values at the levels that wear them (20-31);
  - the sizing: each effect against the budget its 0.7 discount removed.

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
copies are built in memory from the declarations.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_effects.py
"""

from __future__ import annotations

import dataclasses
import os
import random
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

EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "blackfathom_deeps_effects.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
HEADER = MODULE_DIR / "BlackfathomDeepsItemsLogic.h"
COMMON = MODULE_DIR / "BlackfathomDeepsItemsCommon.h"
SCRIPT = MODULE_DIR / "blackfathom_deeps_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "blackfathom_deeps_items_test.cpp"
DOCS_DIR = Path(os.environ.get("BLACKFATHOM_DEEPS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "blackfathom-deeps-rework.md"

(GEYSER_STONE, GEYSER, TALWAR, SHADOW_BOLT, THROW, BURST, LUCID, BITE, POISON, HYDRA, CORROSIVE, FANG,
 CORRODE) = range(218760, 218773)
DECLARED = range(GEYSER_STONE, CORRODE + 1)
SLICE = range(218760, 218800)
HM_SLICE = range(218800, 218830)
RESERVATION = range(218760, 218860)
STOCK_PROCS = {TALWAR: 16408, BITE: 8313, HYDRA: 13526}     # the stock Chance on hit each rebuilt proc replaces

APPLY_AURA = 6
SCHOOL_DAMAGE = 2
HEAL = 10
DUMMY = 3
TRIGGER_SPELL = 64
PERIODIC_DAMAGE = 3
PROC_TRIGGER_SPELL = 42
MOD_RATING = 189
MOD_DAMAGE_PERCENT_TAKEN = 87
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_UNIT_DEST_AREA_ALLY = 31
TARGET_DEST_TARGET_ANY = 63
TARGET_DEST_DEST = 87
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
NO_REFLECTION = 0x00000080
IGNORE_LINE_OF_SIGHT = 0x00000004
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000
CRIT_RATING_MASK = (1 << 8) | (1 << 9) | (1 << 10)
DISPEL_POISON = 4
MELEE_HITS = 0x14
HELPFUL_SPELLS = 0x4400
RANGED = 0x40 | 0x100

# item key (the LIST files) -> (spell, trigger)
ITEM_SPELLS = {
    "bfd_geyser_stone": (GEYSER_STONE, SpellTrigger.ON_EQUIP),
    "bfd_darkwater_talwar": (TALWAR, SpellTrigger.ON_EQUIP),
    "bfd_puffer_bladder": (THROW, SpellTrigger.USE),
    "bfd_twilight_dreamstone": (LUCID, SpellTrigger.USE),
    "bfd_bite_of_serrakis": (BITE, SpellTrigger.ON_EQUIP),
    "bfd_strike_of_the_hydra": (HYDRA, SpellTrigger.ON_EQUIP),
    "bfd_fang_of_akumai": (FANG, SpellTrigger.ON_EQUIP),
}
SCRIPTS = {
    (GEYSER_STONE, "spell_bfd_item_geyser_stone"), (GEYSER, "spell_bfd_item_geyser"),
    (TALWAR, "spell_bfd_item_darkwater_talwar"), (THROW, "spell_bfd_item_puffer_bladder"),
    (BURST, "spell_bfd_item_pufferfish_burst"), (BITE, "spell_bfd_item_bite_of_serrakis"),
    (HYDRA, "spell_bfd_item_strike_of_the_hydra"), (FANG, "spell_bfd_item_fang_of_akumai"),
}
MELEE_PROCS = (TALWAR, BITE, HYDRA, FANG)
DAMAGE_PAYOUTS = (SHADOW_BOLT, BURST, POISON, CORROSIVE, CORRODE)
PAYOUTS = (GEYSER, LUCID) + DAMAGE_PAYOUTS
# (proc flags, type, phase, hit, attributes, chance, cooldown, charges, PPM)
PROC_ROWS = {
    GEYSER_STONE: (HELPFUL_SPELLS, 0x2 | 0x4, 0x2, 0x3, 0, 25.0, 10000, 0, 0),
    TALWAR: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
    BITE: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 15000, 0, 0),
    HYDRA: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 20000, 0, 0),
    FANG: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 30.0, 2000, 0, 0),
}
TRIGGERS = {GEYSER_STONE: GEYSER, TALWAR: SHADOW_BOLT, BITE: POISON, HYDRA: CORROSIVE, FANG: CORRODE}
# payout -> (school, base potency, kind, tick or 0, duration, stacks)
DAMAGE_SHAPES = {
    SHADOW_BOLT: (School.SHADOW, 95.0, "direct", 0, 0, 0),
    BURST: (School.NATURE, 330.0, "direct", 0, 0, 0),
    POISON: (School.NATURE, 10.0, "periodic", 2000, 20000, 0),
    CORROSIVE: (School.NATURE, 17.0, "periodic", 3000, 30000, 0),
    CORRODE: (School.NATURE, 6.0, "periodic", 2000, 6000, 3),
}

# The per-tier ratios item_spell_copies gives a `vanilla_dungeon` item (reference Heroic 66 Epic), read from the
# replayed itemization tables 2026-12-11 (see `_assert_generator_ratios`): tier -> (ilvl, quality, primary,
# secondary). The slot multiplier cancels (trinket, one-hand and two-hand alike). Normal is each item's own level,
# Rare (HANDOFF 1.3, G1 A).
TIER_RATIOS = {
    "normal_25": (25, 3, 0.2077, 0.1846),       # Geyser Stone (Ghamoo-ra)
    "normal_26": (26, 3, 0.2077, 0.1846),       # Darkwater Talwar 11121 (stock 26)
    "normal_28": (28, 3, 0.225, 0.2077),        # Puffer Bladder (Gelihast), Bite of Serra'kis 6904 (stock 28)
    "normal_29": (29, 3, 0.2423, 0.2192),       # Twilight Dreamstone (Kelris)
    "normal_31": (31, 3, 0.2596, 0.2423),       # Strike of the Hydra 6909 (stock 31), Fang of Aku'mai
    "empowered_1": (76, 4, 1.0962, 1.3462),
    "empowered_2": (86, 4, 1.1346, 1.8333),
    "empowered_3": (96, 4, 1.2308, 2.4872),
}
NORMAL_TIER = {GEYSER_STONE: "normal_25", TALWAR: "normal_26", THROW: "normal_28", LUCID: "normal_29",
               BITE: "normal_28", HYDRA: "normal_31", FANG: "normal_31"}
# root -> payout -> tier -> potency (base potency for damage, spell power potency for the heal). The Normal values of
# the Geyser, the Talwar, the Bite and the Hydra are their copy_floor (review M2, ruled B 2026-12-11); the Heroic and
# Empowered values are the plain ratio, unchanged by the floors.
EXPECTED_POTENCY = {
    GEYSER_STONE: (GEYSER, {"heroic": 8.0, "normal": 6.0, "empowered_1": 8.7696, "empowered_2": 9.0768,
                            "empowered_3": 9.8464}),
    TALWAR: (SHADOW_BOLT, {"heroic": 95.0, "normal": 50.0, "empowered_1": 104.139, "empowered_2": 107.787,
                           "empowered_3": 116.926}),
    THROW: (BURST, {"heroic": 330.0, "normal": 74.25, "empowered_1": 361.746, "empowered_2": 374.418,
                    "empowered_3": 406.164}),
    BITE: (POISON, {"heroic": 10.0, "normal": 7.0, "empowered_1": 10.962, "empowered_2": 11.346,
                    "empowered_3": 12.308}),
    HYDRA: (CORROSIVE, {"heroic": 17.0, "normal": 5.0, "empowered_1": 18.6354, "empowered_2": 19.2882,
                        "empowered_3": 20.9236}),
    FANG: (CORRODE, {"heroic": 6.0, "normal": 1.5576, "empowered_1": 6.5772, "empowered_2": 6.8076,
                     "empowered_3": 7.3848}),
}
# payout -> the Normal copy's potency without its floor (the plain ratio: what M2 found thin) and the floor
NORMAL_FLOORS = {GEYSER: (1.6616, 6.0), SHADOW_BOLT: (19.7315, 50.0), POISON: (2.25, 7.0), CORROSIVE: (4.4132, 5.0)}
# tier -> Lucid's Crit rating (rounded, the copies' amount): 100 at 66
EXPECTED_CRIT = {"heroic": 100, "normal": 22, "empowered_1": 135, "empowered_2": 183, "empowered_3": 249}

# The sizing method (the wailing_caverns_effects.py "Sizing" method, the dps_trinket_kit.py flat numbers): about 22 a
# second on a 66 Epic trinket, about 17 on a one-hand weapon, about 30 on a two-hander (slot 1.0 against 0.5625).
# Heals valued at 600 spell power, level 60.
SIZING_SP = 600.0
TRINKET_BUDGET = 22.0
ONE_HAND_BUDGET = 17.0
TWO_HAND_BUDGET = 30.0
HEAL_BUDGET = 30.0                  # Naralex's Dreamcatcher's, the same slot and ladder
HORN_AVERAGE_RATING = 100 * 15 / 120
SIZING_TOLERANCE = 0.15
MELEE_ATTEMPTS = 1.3                # landed melee hits a second (one-hand, trinket)
TWO_HAND_ATTEMPTS = 1.0             # a two-hander's slower swings
HELPFUL_ATTEMPTS = 0.65             # landed helpful spells a second (the healer trinket pass)
AOE_SIZED_FOR = 3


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


def _heal(potency_lib, sp_potency: float, level: int, spell_power: float) -> float:
    resolved = potency_lib.resolve(potency_lib.PotencyEffect(sp_potency=sp_potency, kind="heal", t_ms=1500), 1)
    low = potency_lib.simulate_value(resolved, level, 1)
    high = potency_lib.simulate_value(resolved, level, 1, 1 + resolved.variance_pct / 100)
    return (low + high) / 2 + resolved.sp_coefficient * spell_power


def _average_stacks(chance: float, cooldown_s: float, rate: float, duration_s: float, cap: int,
                    seconds: float = 100000.0) -> float:
    """A seeded simulation of a stacking proc: attempts arrive at `rate` a second (Poisson); a proc past the internal
    cooldown adds a stack (to `cap`) and refreshes the duration; returns the stacks on the target on average."""
    rng = random.Random(1)
    t = ready = 0.0
    stacks, expires, stack_time = 0, -1.0, 0.0
    upcoming = rng.expovariate(rate)
    while t < seconds:
        t = upcoming
        upcoming = t + rng.expovariate(rate)
        if t >= ready and rng.random() < chance:
            stacks = 1 if t > expires else min(cap, stacks + 1)
            expires, ready = t + duration_s, t + cooldown_s
        if expires > t:
            stack_time += stacks * (min(upcoming, expires) - t)
    return stack_time / seconds


class BlackfathomDeepsListEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load(EFFECTS_FILE)
        cls.spells = {int(e["id"]): e for e in cls.reg.spells}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs}
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()
        cls.common = COMMON.read_text()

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
        self.assertEqual(id_blocks.out_of_reservation("blackfathom_deeps_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(SLICE))
        self.assertLess(max(DECLARED), HM_SLICE.start)      # the hard mode items (BFDG-HM) start there
        self.assertLess(max(DECLARED), 221000)              # the build's `blackfathom_deeps` starts there
        self.assertEqual(set(self.procs), set(PROC_ROWS))
        self.assertEqual(self.reg.creatures if hasattr(self.reg, "creatures") else [], [])   # no creature (301370)

    def test_the_cpp_headers_name_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_GEYSER_STONE": GEYSER_STONE, "SPELL_GEYSER": GEYSER, "SPELL_DARKWATER_TALWAR": TALWAR,
            "SPELL_DARKWATER_SHADOW_BOLT": SHADOW_BOLT, "SPELL_THROW_PUFFERFISH": THROW,
            "SPELL_PUFFERFISH_BURST": BURST, "SPELL_LUCID": LUCID, "SPELL_BITE_OF_SERRAKIS": BITE,
            "SPELL_SERRAKIS_POISON": POISON, "SPELL_STRIKE_OF_THE_HYDRA": HYDRA,
            "SPELL_HYDRA_CORROSIVE_POISON": CORROSIVE, "SPELL_FANG_OF_AKUMAI": FANG, "SPELL_CORRODE": CORRODE,
        })
        self.assertIn(f"kSpellsBlackfathomDeepsItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsListEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", self.common)
        self.assertIn("kCreaturesBlackfathomDeepsItems{ 301370, 301374 }", self.common)
        self.assertIn(f"kSpellsListDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertNotIn("NPC_", self.header)              # no creature: 301370 stays spare
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            GEYSER_STONE: "Geyser Stone", GEYSER: "Geyser", TALWAR: "Darkwater Talwar", SHADOW_BOLT: "Shadow Bolt",
            THROW: "Throw Pufferfish", BURST: "Pufferfish Burst", LUCID: "Lucid", BITE: "Bite of Serra'kis",
            POISON: "Poison", HYDRA: "Strike of the Hydra", CORROSIVE: "Corrosive Poison", FANG: "Fang of Aku'mai",
            CORRODE: "Corrode",
        })
        # the common header is pure (the hard mode header includes it too)
        for include in re.findall(r'#include [<"]([^>"]+)[>"]', self.common):
            self.assertIn(include, {"ItemSpellCopies.h", "cstddef", "cstdint"})
        self.assertIn('#include "BlackfathomDeepsItemsCommon.h"', self.header)

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        registered |= set(re.findall(r'RegisterSpellScriptWithArgs\(\w+, "(\w+)"\)', self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_bfd_item_") for name in registered))
        self.assertIn("void AddSC_blackfathom_deeps_items()", self.source)
        # the four melee procs share one class
        for spell_id in MELEE_PROCS:
            name = next(n for s, n in SCRIPTS if s == spell_id)
            self.assertIn(f'RegisterSpellScriptWithArgs(spell_bfd_item_melee_proc, "{name}")', self.source)
        # the payouts and Lucid are pure data: no script, and no script casts a scaled family spell by its base id
        self.assertEqual(set(DECLARED) - {spell_id for spell_id, _ in bound},
                         {SHADOW_BOLT, LUCID, POISON, CORROSIVE, CORRODE})
        for name in ("SPELL_DARKWATER_SHADOW_BOLT", "SPELL_SERRAKIS_POISON", "SPELL_HYDRA_CORROSIVE_POISON",
                     "SPELL_CORRODE", "SPELL_GEYSER,", "SPELL_LUCID"):
            self.assertNotIn(name, self.source)
        self.assertIn("TierSpell(GetSpellInfo(), SPELL_PUFFERFISH_BURST)", self.source)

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
                self.assertEqual(getattr(decl, "base", None), {TALWAR: 11121, BITE: 6904, HYDRA: 6909}[spell_id])
                self.assertEqual(len(decl.spells), 1, key)
                self.assertNotIn(STOCK_PROCS[spell_id], {s.spell_id for s in decl.spells}, key)
        if missing:
            self.skipTest(f"not declared yet (LIST WPs): {missing}")

    def test_the_stock_procs_are_untouched(self):
        """G5 A: the rebuilt procs are new spells; the stock 16408, 8313 and 13526 (13526 also on Hookfang Shanker
        11635) are never declared or edited in source/ (they keep their stock rows)."""
        for path in (TOOL_ROOT / "source").rglob("*.py"):
            text = path.read_text()
            for stock in STOCK_PROCS.values():
                self.assertNotRegex(text, rf"\bid\s*=\s*{stock}\b", f"{path.name} declares {stock}")
                self.assertNotRegex(text, rf"\b\w+_{stock}\s*=\s*spell\(", f"{path.name} declares {stock}")
        for spell_id in DECLARED:
            self.assertNotIn(spell_id, STOCK_PROCS.values())

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set BLACKFATHOM_DEEPS_GEAR_DOCS_DIR)")
    def test_the_doc_numbers(self):
        """The doc's effect texts (## Loot, the Loot list, ruling 58)."""
        text = DOC.read_text()
        names = ("Geyser Stone", "Puffer Bladder", "Twilight Dreamstone", "Fang of Aku'mai")
        rows = {name: line for name in names for line in text.splitlines()
                if line.startswith("|") and f"**{name}**" in line}
        self.assertEqual(len(rows), 4, sorted(rows))
        self.assertIn("burst a geyser under the target, healing allies within 8 yd", rows["Geyser Stone"])
        self.assertEqual(self._declared(GEYSER).radius_yards, 8.0)
        self.assertIn("bursts after 2 sec for Nature damage to enemies in combat within 8 yd, 2 min cooldown",
                      rows["Puffer Bladder"])
        self.assertEqual(self._amount(THROW), 2)                           # the fuse
        self.assertEqual(self._declared(BURST).radius_yards, 8.0)
        self.assertEqual((int(self.spells[BURST]["school"]), self.spells[THROW]["cooldown_ms"]),
                         (int(School.NATURE), 120000))
        self.assertIn("become Lucid, gaining Crit for 15 sec, 2 min cooldown", rows["Twilight Dreamstone"])
        self.assertEqual((self.spells[LUCID]["duration_ms"], self.spells[LUCID]["cooldown_ms"]), (15000, 120000))
        self.assertIn("Corrode the target for Nature damage over 6 sec, stacking 3 times", rows["Fang of Aku'mai"])
        self.assertEqual((self.spells[CORRODE]["duration_ms"], int(self._raw(CORRODE)["CumulativeAura"])), (6000, 3))
        for name, stock in (("Darkwater Talwar", "Shadow Bolt"), ("Bite of Serra'kis", "Poison"),
                            ("Strike of the Hydra", "Corrosive Poison")):
            row = next(line for line in text.splitlines() if line.startswith("|") and f"| {name} | Alter" in line)
            self.assertIn(f"keeps its {stock} proc", row)

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_triggered_spells_have_a_range(self):
        for spell_id in (GEYSER,) + DAMAGE_PAYOUTS:
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 40.0, spell_id)
        self.assertEqual(self.spells[THROW]["range_yards"], 30.0)
        self.assertEqual(self.spells[LUCID]["range_yards"], RANGE_SELF)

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
        for spell_id in PAYOUTS + (THROW,):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in DAMAGE_PAYOUTS:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & ALWAYS_HIT, spell_id)
        for row in self.procs.values():
            self.assertFalse(int(row["AttributesMask"]) & 0x2, row["SpellId"])     # no TRIGGERED_CAN_PROC
            self.assertEqual(row["ProcsPerMinute"], 0, row["SpellId"])             # flat chances (Systems.md 5)
            self.assertGreater(row["Cooldown"], 0, row["SpellId"])                 # every proc has a throttle
            self.assertEqual((row["SpellFamilyName"], row["Charges"]), (0, 0), row["SpellId"])
            self.assertEqual((self._raw(row["SpellId"])["ProcTypeMask"], self._raw(row["SpellId"])["ProcChance"]),
                             (row["ProcFlags"], int(row["Chance"])), row["SpellId"])

    def test_tooltips_and_item_spell_rules(self):
        for spell_id, entry in self.spells.items():
            raw = entry["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertEqual(raw["SpellClassSet"], 0, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
            self.assertNotIn("$n", raw["Description_Lang_enUS"], spell_id)
            # typed numbers never: every amount, duration and radius is a token (the target cap "up to 5" excepted)
            self.assertNotRegex(raw["Description_Lang_enUS"], r"(?<![$\w.])\d+(?: sec| yd|%)", spell_id)
            if spell_id in PAYOUTS + (THROW,):
                self.assertEqual(int(raw["DefenseType"]) if "DefenseType" in raw else 0,
                                 0 if spell_id in (THROW, LUCID) else 1, spell_id)   # potency is live
        for spell_id in PROC_ROWS:
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
        for spell_id in (THROW, LUCID) + DAMAGE_PAYOUTS:
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & PASSIVE, spell_id)
        for spell_id in (THROW, LUCID):                                   # off the GCD, 2 min
            raw = self._raw(spell_id)
            self.assertEqual((raw["StartRecoveryTime"], raw["StartRecoveryCategory"],
                              self.spells[spell_id]["cooldown_ms"]), (0, 0, 120000), spell_id)
        self.assertIn("$218761a1 yd", self._description(GEYSER_STONE))
        self.assertIn("every $218768t1 sec for $218768d", self._description(BITE))
        self.assertIn("every $218770t1 sec for $218770d", self._description(HYDRA))
        self.assertIn("every $218772t1 sec for $218772d. Stacks up to $218772u times", self._description(FANG))
        self.assertIn("bursts $s1 sec after it lands", self._description(THROW))
        self.assertIn("$218765a1 yd", self._description(THROW))
        self.assertIn("critical strike rating by $s1 for $d", self._description(LUCID))

    # --- each effect ---------------------------------------------------------------------------------------------

    def test_proc_rows(self):
        for spell_id, row in PROC_ROWS.items():
            self.assertEqual(self._proc(spell_id), row, spell_id)
            aura = self._effect(spell_id)
            self.assertEqual((aura["type"], aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                             (APPLY_AURA, PROC_TRIGGER_SPELL, TRIGGERS[spell_id], TARGET_UNIT_CASTER), spell_id)
            self.assertEqual(len(self._effects(spell_id)), 1, spell_id)
        for spell_id in MELEE_PROCS:                     # "your melee hits": no ranged swing or ability
            self.assertFalse(self.procs[spell_id]["ProcFlags"] & RANGED, spell_id)
            self.assertEqual(self.procs[spell_id]["SpellTypeMask"], 0x1, spell_id)     # hits that deal damage

    def test_geyser_stone(self):
        """G4 A: "your helpful spells" (positive magic and none class; a heal, a buff or a heal over time's
        application; no periodic tick); the burst at the target's spot heals group or raid allies on spell power."""
        self.assertFalse(self.procs[GEYSER_STONE]["ProcFlags"] & ~HELPFUL_SPELLS)
        heal = self._effect(GEYSER)
        self.assertEqual((heal["type"], heal["implicit_target_a"], heal["implicit_target_b"]),
                         (HEAL, TARGET_DEST_TARGET_ANY, TARGET_UNIT_DEST_AREA_ALLY))
        self.assertEqual(int(self._raw(GEYSER)["MaxTargets"]), 5)
        declared = self._declared(GEYSER)
        self.assertEqual((declared.sp_potency, declared.ap_potency or 0, declared.base_potency, declared.potency_kind),
                         (8.0, 0, None, "heal"))                  # spell power potency (budget)
        self.assertFalse(declared.rebase_exempt)
        script = self._script("spell_bfd_item_geyser_stone")
        self.assertIn("GeyserStoneRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(GetTarget(), "
                      "eventInfo))", script)
        self.assertNotIn("CastSpell", script)                       # the data triggers the geyser
        helpful = self.source.split("static HelpfulCast HelpfulOf(", 1)[1].split("\n}\n", 1)[0]
        for rule in ("CastOf(wearer, eventInfo)", "SelfOnly(spellInfo)", "target->IsAlive()",
                     "wearer->IsFriendlyTo(target)"):
            self.assertIn(rule, helpful)
        area = self._script("spell_bfd_item_geyser")
        for rule in ("GeyserHolds(AllyOf(wearer, object->ToUnit()))", "MoreInjured(", "GetHealthPct()",
                     "CappedCount(targets.size(), GetSpellInfo()->MaxAffectedTargets)", "TARGET_UNIT_DEST_AREA_ALLY"):
            self.assertIn(rule, area)
        ally = self.source.split("static AllyTarget AllyOf(", 1)[1].split("\n}\n", 1)[0]
        for rule in ("IsInSameRaidWith(player)", "wearer->IsHostileTo(unit)", "unit->IsCharmed()", "unit->IsAlive()"):
            self.assertIn(rule, ally)

    def test_melee_procs(self):
        """G5 A, G9 A: the four melee procs share one script: one roll per cast after the payout rule."""
        script = self._script("spell_bfd_item_melee_proc")
        self.assertIn("MeleeProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),\n"
                      "            StateOf(wearer, eventInfo.GetActionTarget()))", script)
        self.assertIn("DoCheckProc", script)
        self.assertNotIn("CastSpell", script)
        state = self.source.split("PayoutTarget StateOf(", 1)[1].split("\n}\n", 1)[0]
        for rule in ("victim->IsInCombat()", "HasBreakableByDamageCrowdControlAura(wearer)", "PlayerSide(victim)",
                     "wearer->IsValidAttackTarget(victim)", "victim->IsAlive()"):
            self.assertIn(rule, state)
        self.assertIn("cast.fromItem = spell && spell->m_CastItem", self.source)    # never an item's spell

    def test_damage_payouts(self):
        """G7 A: every damage payout a flat number per item level (base potency only, rebase exempt); the poisons'
        stock shapes (G5 A) without Strike of the Hydra's armor reduction (G6 A)."""
        for spell_id, (school, potency, kind, tick, duration, stacks) in DAMAGE_SHAPES.items():
            declared = self._declared(spell_id)
            self.assertEqual(int(self.spells[spell_id]["school"]), int(school), spell_id)
            self.assertEqual((declared.base_potency, declared.sp_potency or 0, declared.ap_potency or 0,
                              declared.potency_kind, declared.rebase_exempt), (potency, 0, 0, kind, True), spell_id)
            self.assertTrue(self._effect(spell_id).get("_potency"), spell_id)
            self.assertEqual(len(self._effects(spell_id)), 1, spell_id)          # no armor reduction, nothing else
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), 1, spell_id)
            self.assertEqual(int(self._raw(spell_id).get("CumulativeAura") or 0), stacks, spell_id)
            if tick:
                effect = self._effect(spell_id)
                self.assertEqual((effect["apply_aura"], effect["amplitude"], self.spells[spell_id]["duration_ms"],
                                  effect["implicit_target_a"]),
                                 (PERIODIC_DAMAGE, tick, duration, TARGET_UNIT_TARGET_ENEMY), spell_id)
                self.assertEqual(int(self._raw(spell_id)["DispelType"]), DISPEL_POISON, spell_id)
        self.assertEqual(self._effect(SHADOW_BOLT)["type"], SCHOOL_DAMAGE)
        self.assertEqual(float(self._raw(SHADOW_BOLT)["Speed"]), 20.0)           # a bolt, 16408's speed
        self.assertEqual(int(self._raw(SHADOW_BOLT)["SpellVisualID_1"]), 64)     # 16408's look (HANDOFF 4.1)
        self.assertNotEqual(int(self._raw(CORROSIVE)["SpellVisualID_1"]), 835)   # the build's Corrosion tint

    def test_puffer_bladder(self):
        """G8 A: an enemy-unit Use within 30 yd (bots press it at their target), refused on a target a payout may not
        reach; the fuse in the Use's data; the burst at the landing spot, enemies in combat in sight, at most 5."""
        throw, effect = self.spells[THROW], self._effect(THROW)
        self.assertEqual((effect["type"], effect["implicit_target_a"], self._amount(THROW)),
                         (DUMMY, TARGET_UNIT_TARGET_ENEMY, 2))
        self.assertEqual(len(self._effects(THROW)), 1)
        self.assertGreater(float(self._raw(THROW)["Speed"]), 0)                   # the thrown fish's flight
        self.assertFalse(int(throw.get("attributes") or 0) & PASSIVE)
        burst = self._effect(BURST)
        self.assertEqual((burst["type"], burst["implicit_target_a"], burst["implicit_target_b"]),
                         (SCHOOL_DAMAGE, TARGET_DEST_DEST, TARGET_UNIT_DEST_AREA_ENEMY))
        self.assertEqual(int(self._raw(BURST)["MaxTargets"]), 5)
        self.assertTrue(int(self._raw(BURST)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT)
        use = self._script("spell_bfd_item_puffer_bladder")
        for rule in ("PufferAccepts(StateOf(wearer, target), natureImmune)",
                     "target->IsImmunedToDamageOrSchool(SPELL_SCHOOL_MASK_NATURE)", "SPELL_FAILED_BAD_TARGETS",
                     "OnCheckCast",
                     "PufferFuseMs(GetSpellInfo()->Effects[effIndex].CalcValue())",
                     "wearer->m_Events.AddEventAtOffset(",
                     "PufferBursts(start, now)", "wearer->CastSpell(spot.x, spot.y, spot.z, burst, true)",
                     "target->GetPositionX()", "SPELL_EFFECT_DUMMY"):
            self.assertIn(rule, use)
        landing = use.split("void HandleLanding", 1)[1].split("void Register", 1)[0]
        self.assertLess(landing.index("m_Events.AddEventAtOffset"), landing.index("CastSpell("))   # queued, not now
        area = self._script("spell_bfd_item_pufferfish_burst")
        for rule in ("PufferBurstHolds(StateOf(wearer, unit)", "unit->IsWithinLOS(spot->GetPositionX()",
                     "GetExplTargetDest()", "TARGET_UNIT_DEST_AREA_ENEMY"):
            self.assertIn(rule, area)
        self.assertEqual(self.source.count("->CastSpell("), 1)                    # the burst is the only cast

    def test_the_dreamstones_use_is_positive_and_bots_press_it(self):
        """SpellInfo::_IsPositiveEffect: no AURA_IS_DEBUFF attribute, every effect an APPLY_AURA on the caster whose
        aura reads positive (MOD_RATING with a positive amount), no TRIGGER_SPELL. UseTrinketAction::UseTrinket
        presses a positive Use with an APPLY_AURA effect; a tank skips one that raises its damage taken: none here."""
        lucid = self.spells[LUCID]
        self.assertFalse(int(lucid.get("attributes") or 0) & (AURA_IS_DEBUFF | PASSIVE))
        self.assertEqual(lucid["duration_ms"], 15000)
        for n, _ in enumerate(self._effects(LUCID), 1):
            entry = self._effect(LUCID, n)
            self.assertEqual((entry["type"], entry["apply_aura"], entry["misc_value"], entry["implicit_target_a"]),
                             (APPLY_AURA, MOD_RATING, CRIT_RATING_MASK, TARGET_UNIT_CASTER), n)
            self.assertGreater(self._amount(LUCID, n), 0, n)
            self.assertFalse(entry.get("trigger_spell"), n)
        self.assertEqual(self._amount(LUCID), EXPECTED_CRIT["heroic"])
        self.assertNotIn(LUCID, self.procs)
        self.assertNotIn("SPELL_LUCID", self.source)                            # pure data: no script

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

    def test_normal_floors(self):
        """Review M2, ruled B (user 2026-12-11): the Normal copies of the Geyser, the Talwar's bolt, the Bite's and the
        Hydra's poisons keep at least their copy_floor; nothing else declares one, and only the Normal tier names it.
        The floor is the copy's potency, so its tooltip and the item's text read it."""
        from lib import item_spell_copies  # noqa: PLC0415

        index = self._index(item_spell_copies)
        for spell_id in DECLARED:
            floors = {n: e.copy_floor for n, e in enumerate(self._effects(spell_id)) if e.copy_floor is not None}
            if spell_id in NORMAL_FLOORS:
                self.assertEqual(floors, {0: {"normal": NORMAL_FLOORS[spell_id][1]}}, spell_id)
            else:
                self.assertEqual(floors, {}, spell_id)
        for root, (payout, expected) in EXPECTED_POTENCY.items():
            if payout not in NORMAL_FLOORS:
                continue
            plain, floor = NORMAL_FLOORS[payout]
            unfloored = self._copies(item_spell_copies, index, root, "normal", floors=False)
            floored = self._copies(item_spell_copies, index, root, "normal")
            field = "sp_potency" if payout == GEYSER else "base_potency"
            self.assertAlmostEqual(getattr(unfloored[payout].effects[0], field), plain, places=3, msg=root)
            self.assertEqual(getattr(floored[payout].effects[0], field), floor, root)
            self.assertLess(plain, floor, root)
            self.assertIn(f"potency floored at {floor:g} (copy_floor)", floored[payout].notes, root)
            # The tooltip is a plain potency `floor` spell's: the payout's and the item's own text both read it.
            plain_spell = self.spells[payout]["_spell"]
            twin = dataclasses.replace(plain_spell, id=floored[payout].id, effects=[
                dataclasses.replace(plain_spell.effects[0], copy_floor=None, **{field: floor})])
            payout_text = floored[payout].to_entry()["raw_overrides"]["Description_Lang_enUS"]
            self.assertEqual(payout_text, twin.to_entry()["raw_overrides"]["Description_Lang_enUS"], root)
            self.assertNotEqual(payout_text,
                                unfloored[payout].to_entry()["raw_overrides"]["Description_Lang_enUS"], root)
            expression = item_spell_copies.tooltip_expressions(floored[payout].to_entry())[1][0]
            self.assertIn(expression, floored[root].to_entry()["raw_overrides"]["Description_Lang_enUS"], root)
            # Heroic keeps the declared spell; the Empowered tiers are above the floor and take the plain ratio.
            for tier in ("empowered_1", "empowered_2", "empowered_3"):
                copies = self._copies(item_spell_copies, index, root, tier)
                self.assertAlmostEqual(getattr(copies[payout].effects[0], field), expected[tier], places=3)
                self.assertNotIn("copy_floor", copies[payout].notes, (root, tier))

    def test_scaled_tiers(self):
        """The copy families and what grows: every payout's potency on the primary ratio, Lucid's rating on the
        secondary-curve ratio; durations, chances, cooldowns, stacks, radii and caps stay."""
        from lib import item_spell_copies  # noqa: PLC0415

        index = self._index(item_spell_copies)
        families = {GEYSER_STONE: [GEYSER_STONE, GEYSER], TALWAR: [TALWAR, SHADOW_BOLT], THROW: [THROW, BURST],
                    LUCID: [LUCID], BITE: [BITE, POISON], HYDRA: [HYDRA, CORROSIVE], FANG: [FANG, CORRODE]}
        for root, family in families.items():
            self.assertEqual(sorted(index.family(root)), family, root)
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self._assert_generator_ratios(item_spell_copies)
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        for tier in ("normal", "empowered_1", "empowered_2", "empowered_3"):
            lucid = self._copies(item_spell_copies, index, LUCID, tier)
            self.assertEqual(lucid[LUCID].effects[0].base_points + 1, EXPECTED_CRIT[tier], tier)
            self.assertEqual((lucid[LUCID].duration_ms, lucid[LUCID].cooldown_ms), (15000, 120000), tier)
            for root, (payout, expected) in EXPECTED_POTENCY.items():
                copies = self._copies(item_spell_copies, index, root, tier)
                effect = copies[payout].effects[0]
                grown = effect.sp_potency if payout == GEYSER else effect.base_potency
                self.assertAlmostEqual(grown, expected[tier], places=3, msg=(root, tier))
                self.assertEqual(copies[payout].duration_ms, self.spells[payout]["duration_ms"], (root, tier))
                self.assertEqual(copies[root].effects[0].trigger_spell if root != THROW else payout,
                                 remap[payout] if root != THROW else payout, (root, tier))
                if payout in (GEYSER, BURST):
                    self.assertEqual(effect.radius_yards, 8.0, (root, tier))
            puffer = self._copies(item_spell_copies, index, THROW, tier)
            self.assertEqual(puffer[THROW].effects[0].base_points + 1, 2, tier)      # the fuse never scales
            self.assertEqual(puffer[THROW].cooldown_ms, 120000, tier)
        for root, (payout, expected) in EXPECTED_POTENCY.items():
            declared = self._declared(payout)
            self.assertEqual(declared.sp_potency if payout == GEYSER else declared.base_potency, expected["heroic"])

    def test_normal_values_at_the_levels_that_wear_them(self):
        """The Normal tier's numbers where it drops (HANDOFF 4 and 8.1: the leveling caveat, Q-FX1): thin, the same
        budget share at a level 20-31 player's numbers; the stock procs dealt 25 (16408), 4 a tick (8313) and 7 a
        tick (13526). Review M2 B (2026-12-11) floors the Talwar, the Bite, the Hydra and the Geyser so the item's
        required level reads the stock value or more (the Geyser about 15 an ally)."""
        from lib import potency  # noqa: PLC0415

        def normal(root):
            return EXPECTED_POTENCY[root][1]["normal"]

        # (root, kind, tick, level the item starts at, its own item level) -> values pinned in the report
        self.assertAlmostEqual(_flat(potency, normal(TALWAR), "direct", 1500, 21), 25.5, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(TALWAR), "direct", 1500, 26), 31.5, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(THROW), "direct", 1500, 23), 40.1, delta=1.0)
        self.assertAlmostEqual(_flat(potency, normal(THROW), "direct", 1500, 28), 55.7, delta=1.0)
        self.assertAlmostEqual(_flat(potency, normal(BITE), "periodic", 2000, 23), 4.8, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(BITE), "periodic", 2000, 28), 7.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(HYDRA), "periodic", 3000, 26), 7.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(HYDRA), "periodic", 3000, 31), 10.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(FANG), "periodic", 2000, 26), 2.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(FANG), "periodic", 2000, 31), 2.0, delta=0.5)
        self.assertAlmostEqual(_heal(potency, normal(GEYSER_STONE), 20, 60), 14.9, delta=0.5)
        self.assertAlmostEqual(_heal(potency, normal(GEYSER_STONE), 25, 100), 21.8, delta=0.5)
        # the floors hold at the required level: the stock values (25, 4, 7) and about 15 for the geyser
        self.assertGreaterEqual(_flat(potency, normal(TALWAR), "direct", 1500, 21), 25)
        self.assertGreaterEqual(_flat(potency, normal(BITE), "periodic", 2000, 23), 4)
        self.assertGreaterEqual(_flat(potency, normal(HYDRA), "periodic", 3000, 26), 7)
        self.assertAlmostEqual(_heal(potency, normal(GEYSER_STONE), 20, 60), 15, delta=0.5)
        self.assertEqual(EXPECTED_CRIT["normal"], 22)
        # the Heroic tier at 60 for comparison (the declared spells)
        self.assertAlmostEqual(_flat(potency, 95.0, "direct", 1500), 254.1, delta=1.0)
        self.assertAlmostEqual(_heal(potency, 8.0, 60, SIZING_SP), 163.6, delta=1.0)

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

    def test_sizing(self):
        """Each effect against the budget its 0.7 discount removed (module docstring, Sizing), at the Heroic tier."""
        from lib import potency  # noqa: PLC0415

        def near(value, budget, label):
            self.assertLessEqual(abs(value / budget - 1.0), SIZING_TOLERANCE, f"{label}: {value:.1f} vs {budget}")

        # Geyser Stone: a geyser every ICD + the wait, sized for 3 allies at 600 spell power
        every = self._every(GEYSER_STONE, HELPFUL_ATTEMPTS)
        near(AOE_SIZED_FOR * _heal(potency, 8.0, 60, SIZING_SP) / every, HEAL_BUDGET, "Geyser Stone")
        # Darkwater Talwar: a bolt every ICD + the wait
        near(_flat(potency, 95.0, "direct", 1500) / self._every(TALWAR, MELEE_ATTEMPTS), ONE_HAND_BUDGET, "Talwar")
        # Puffer Bladder: 3 enemies a Use over the 2 min cooldown
        near(AOE_SIZED_FOR * _flat(potency, 330.0, "direct", 1500) / 120, TRINKET_BUDGET, "Puffer Bladder")
        # Twilight Dreamstone: the Horn's average rating
        near(self._amount(LUCID) * 15 / 120, HORN_AVERAGE_RATING, "Twilight Dreamstone")

        # the poisons: uptime = E[min(duration, ICD + wait)] / E[ICD + wait] with an exponential wait
        def poison_dps(spell_id, payout, rate, tick_s, potency_value):
            row = self.procs[spell_id]
            icd, lam = row["Cooldown"] / 1000, row["Chance"] / 100 * rate
            duration = self.spells[payout]["duration_ms"] / 1000
            extra = duration - icd
            covered = icd + (1 - pow(2.718281828, -lam * extra)) / lam if extra > 0 else duration
            uptime = covered / (icd + 1 / lam)
            return uptime * _flat(potency, potency_value, "periodic", int(tick_s * 1000)) / tick_s, uptime

        bite, bite_up = poison_dps(BITE, POISON, MELEE_ATTEMPTS, 2, 10.0)
        self.assertAlmostEqual(bite_up, 0.95, delta=0.02)
        near(bite, ONE_HAND_BUDGET, "Bite of Serra'kis")
        hydra, hydra_up = poison_dps(HYDRA, CORROSIVE, TWO_HAND_ATTEMPTS, 3, 17.0)
        self.assertAlmostEqual(hydra_up, 0.97, delta=0.02)
        near(hydra, TWO_HAND_BUDGET, "Strike of the Hydra")
        # Fang of Aku'mai: the simulated average stacks times a stack's tick every 2 sec
        row = self.procs[FANG]
        stacks = _average_stacks(row["Chance"] / 100, row["Cooldown"] / 1000, MELEE_ATTEMPTS,
                                 self.spells[CORRODE]["duration_ms"] / 1000, int(self._raw(CORRODE)["CumulativeAura"]))
        self.assertAlmostEqual(stacks, 2.1, delta=0.15)
        near(stacks * _flat(potency, 6.0, "periodic", 2000) / 2, TRINKET_BUDGET, "Fang of Aku'mai")

    def test_round_visible_numbers(self):
        """Chances in multiples of 5 (mem: round visible numbers); the rating a round number."""
        self.assertEqual(self._amount(LUCID) % 5, 0)
        for row in self.procs.values():
            self.assertEqual(row["Chance"] % 5, 0, row["SpellId"])

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestCopies", "TestOneRollPerCast", "TestFiltersBeforeTheRoll", "TestPayoutTarget",
                     "TestProcCast", "TestAllyTarget", "TestHelpfulCast", "TestGeyserOrderAndCap", "TestMeleeProc",
                     "TestCorrodeStacks", "TestPuffer"):
            self.assertIn(f"    {name}();", text, name)
        self.assertIn('#include "../src/BlackfathomDeeps/BlackfathomDeepsItemsLogic.h"', text)


if __name__ == "__main__":
    unittest.main()
