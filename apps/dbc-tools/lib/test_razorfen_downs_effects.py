"""
The Razorfen Downs list item effects (the Razorfen Downs gear stage, RFDG-FX): source/items/razorfen_downs_effects.py
and the scripts in modules/mod-dungeon-bosses (src/RazorfenDowns/razorfen_downs_items.cpp, RazorfenDownsItemsLogic.h,
RazorfenDownsItemsCommon.h, RazorfenDownsItemsEngine.h, host test tests/razorfen_downs_items_test.cpp). The items that
carry them are the two LIST files (razorfen_downs_south.py: Cinder of the Quenched Idol; razorfen_downs_west.py: Second
Helping, Hand of the Coldbringer, Glutton's Cleaver, Coldrage Dagger); their own tests check the lists.

Checks:
  - the ids: 218860-218870 in the reservation's list slice (218860-218889), below the hard mode slice (218890) and the
    build's `razorfen_downs` block (221600); the C++ headers name the same ids and slices; every scripted_by() name is
    a script razorfen_downs_items.cpp registers (prefix `spell_rfd_item_`); no creature;
  - each effect's item carries it with the right trigger and scale (skipped for an item whose LIST file has not
    landed); the rebuilt procs replace stock 18075 and 13439, which no source file declares or edits;
  - the doc's numbers (half health, 8 sec, 2 min, 3 charges, 90 sec) are the spells' (docs/ from
    RAZORFEN_DOWNS_GEAR_DOCS_DIR, the docs root, else REPO_ROOT / "docs"; skipped without it);
  - the triggers: "your melee and ranged hits" (G10 A: 0x154), "your melee hits" (0x14, ranged excluded), "your
    damaging spells or attacks" (U12 A: 0x11154, damage type, hit phase), any damage taken (Second Helping: no phase
    mask, TRIGGERED_CAN_PROC); flat chances with internal cooldowns, no procs per minute;
  - the potency kinds: every damage payout base potency only, rebase exempt, no spell power or attack power (G8 A);
    Second Helping's meal base potency heal_periodic, rebase exempt (G9 A); the Frostbolt's slow a fixed percent;
  - triggered spells have a range, payouts never proc, the proc rows pass the spell_proc lint (`--only items` skips
    it), item spells pass the triggered-cast rules, potency is live (DefenseType), tooltips are tokens, visible auras
    are not passive, the Use is off the GCD;
  - the Hand's Use is a positive APPLY_AURA the bots press, with 3 charges; Second Helping's lockout is a visible
    debuff nothing removes;
  - the tier copies: the potencies on the primary ratio, the slow and every duration, chance, cooldown and charge
    stay (per-tier values pinned below, the ratios from the replayed itemization tables); the G3 A Normal floors on
    the two rebuilt procs; the Normal tier's values at the required levels (35-39);
  - the sizing: each effect against the budget its 0.7 discount removed.

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
copies are built in memory from the declarations.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_effects.py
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

EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "razorfen_downs_effects.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
HEADER = MODULE_DIR / "RazorfenDownsItemsLogic.h"
COMMON = MODULE_DIR / "RazorfenDownsItemsCommon.h"
ENGINE = MODULE_DIR / "RazorfenDownsItemsEngine.h"
SCRIPT = MODULE_DIR / "razorfen_downs_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "razorfen_downs_items_test.cpp"
DOCS_DIR = Path(os.environ.get("RAZORFEN_DOWNS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "razorfen-downs-rework.md"

(CINDER, GOUT, HELPING, MEAL, FULL, HAND, SHATTER, CLEAVER, REND, DAGGER, FROSTBOLT) = range(218860, 218871)
DECLARED = range(CINDER, FROSTBOLT + 1)
SLICE = range(218860, 218890)
HM_SLICE = range(218890, 218915)
RESERVATION = range(218860, 218940)
STOCK_PROCS = {CLEAVER: 18075, DAGGER: 13439}     # the stock Chance on hit each rebuilt proc replaces
STOCK_BASES = {CLEAVER: 10772, DAGGER: 10761}

APPLY_AURA = 6
SCHOOL_DAMAGE = 2
DUMMY = 4
PERIODIC_DAMAGE = 3
PERIODIC_HEAL = 8
MOD_DECREASE_SPEED = 33
PROC_TRIGGER_SPELL = 42
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
NO_IMMUNITIES = 0x20000000
NO_AURA_CANCEL = 0x80000000
NO_REFLECTION = 0x00000080
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000
MECHANIC_SNARE = 11
MECHANIC_BLEED = 15
DISPEL_MAGIC = 1
DMG_CLASS_MAGIC = 1
DMG_CLASS_MELEE = 2
MELEE_HITS = 0x14
WEAPON_HITS = 0x154
DAMAGING = 0x11154
TAKEN_DAMAGE = 0x100000
TRIGGERED_CAN_PROC = 0x2
RANGED = 0x40 | 0x100

# item key (the LIST files) -> (spell, trigger)
ITEM_SPELLS = {
    "rfd_cinder_of_the_quenched_idol": (CINDER, SpellTrigger.ON_EQUIP),
    "rfd_second_helping": (HELPING, SpellTrigger.ON_EQUIP),
    "rfd_hand_of_the_coldbringer": (HAND, SpellTrigger.USE),
    "rfd_gluttons_cleaver": (CLEAVER, SpellTrigger.ON_EQUIP),
    "rfd_coldrage_dagger": (DAGGER, SpellTrigger.ON_EQUIP),
}
SCRIPTS = {
    (CINDER, "spell_rfd_item_cinder_of_the_quenched_idol"), (HELPING, "spell_rfd_item_second_helping"),
    (HAND, "spell_rfd_item_hand_of_the_coldbringer"), (CLEAVER, "spell_rfd_item_gluttons_cleaver"),
    (DAGGER, "spell_rfd_item_coldrage_dagger"),
}
HIT_PROCS = (CINDER, CLEAVER, DAGGER, HAND)         # one script class, spell_rfd_item_hit_proc
DAMAGE_PAYOUTS = (GOUT, SHATTER, REND, FROSTBOLT)
PAYOUTS = (MEAL, FULL) + DAMAGE_PAYOUTS
# (proc flags, type, phase, hit, attributes, chance, cooldown, charges, PPM)
PROC_ROWS = {
    CINDER: (WEAPON_HITS, 0x1, 0x2, 0x3, 0, 20.0, 5000, 0, 0),
    HELPING: (TAKEN_DAMAGE, 0, 0, 0, TRIGGERED_CAN_PROC, 100.0, 0, 0, 0),
    HAND: (DAMAGING, 0x1, 0x2, 0x3, 0, 100.0, 0, 3, 0),
    CLEAVER: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 20.0, 20000, 0, 0),
    DAGGER: (MELEE_HITS, 0x1, 0x2, 0x3, 0, 15.0, 10000, 0, 0),
}
TRIGGERS = {CINDER: GOUT, HAND: SHATTER, CLEAVER: REND, DAGGER: FROSTBOLT}
# payout -> (school, base potency, kind, tick or 0, duration, defense type)
DAMAGE_SHAPES = {
    GOUT: (School.FIRE, 75.0, "direct", 0, 0, DMG_CLASS_MAGIC),
    SHATTER: (School.FROST, 245.0, "direct", 0, 0, DMG_CLASS_MAGIC),
    REND: (School.NORMAL, 10.0, "periodic", 6000, 30000, DMG_CLASS_MELEE),
    FROSTBOLT: (School.FROST, 95.0, "direct", 0, 5000, DMG_CLASS_MAGIC),
}

# The per-tier ratios item_spell_copies gives a `vanilla_dungeon` item (reference Heroic 66 Epic), read from the
# replayed itemization tables 2026-12-12 (see `_assert_generator_ratios`): tier -> (ilvl, quality, primary,
# secondary). The slot multiplier cancels (trinket and one-hand alike). Normal is each item's own level, Rare
# (HANDOFF 1.3).
TIER_RATIOS = {
    "normal_40": (40, 3, 0.3635, 0.3346),       # Cinder of the Quenched Idol (The Idol)
    "normal_41": (41, 3, 0.3808, 0.3462),       # Glutton's Cleaver 10772 (stock 41)
    "normal_42": (42, 3, 0.3808, 0.3462),       # Second Helping (Glutton)
    "normal_44": (44, 3, 0.4673, 0.4269),       # Hand of the Coldbringer (Amnennar), Coldrage Dagger 10761 (stock 44)
    "empowered_1": (76, 4, 1.0962, 1.3462),
    "empowered_2": (86, 4, 1.1346, 1.8333),
    "empowered_3": (96, 4, 1.2308, 2.4872),
}
NORMAL_TIER = {CINDER: "normal_40", HELPING: "normal_42", HAND: "normal_44", CLEAVER: "normal_41",
               DAGGER: "normal_44"}
# root -> payout -> tier -> base potency. The Normal values are the plain ratio: the two floors (G3 A) sit below it.
EXPECTED_POTENCY = {
    CINDER: (GOUT, {"heroic": 75.0, "normal": 27.2625, "empowered_1": 82.215, "empowered_2": 85.095,
                    "empowered_3": 92.31}),
    HELPING: (MEAL, {"heroic": 32.0, "normal": 12.1856, "empowered_1": 35.0784, "empowered_2": 36.3072,
                     "empowered_3": 39.3856}),
    HAND: (SHATTER, {"heroic": 245.0, "normal": 114.4885, "empowered_1": 268.569, "empowered_2": 277.977,
                     "empowered_3": 301.546}),
    CLEAVER: (REND, {"heroic": 10.0, "normal": 3.808, "empowered_1": 10.962, "empowered_2": 11.346,
                     "empowered_3": 12.308}),
    DAGGER: (FROSTBOLT, {"heroic": 95.0, "normal": 44.3935, "empowered_1": 104.139, "empowered_2": 107.787,
                         "empowered_3": 116.926}),
}
# G3 A: payout -> (the Normal floor, the stock spell's value at the item's required level, that level, kind, tick)
NORMAL_FLOORS = {REND: (3.0, 15, 36, "periodic", 6000), FROSTBOLT: (19.5, 25, 37, "direct", 1500)}

# The sizing method (the wailing_caverns_effects.py "Sizing" method, the dps_trinket_kit.py flat numbers): about 22 a
# second on a 66 Epic trinket, about 17 on a one-hand weapon; a tank trinket's 1.1% of the tank sim boss's 1,250 a
# second, about 14 (the Ringside Bell's line).
TRINKET_BUDGET = 22.0
ONE_HAND_BUDGET = 17.0
TANK_BUDGET = 14.0
SIZING_TOLERANCE = 0.15
MELEE_ATTEMPTS = 1.3                # landed melee (or ranged) hits a second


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


class RazorfenDownsListEffectsTest(unittest.TestCase):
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
        self.assertEqual(id_blocks.out_of_reservation("razorfen_downs_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(SLICE))
        self.assertLess(max(DECLARED), HM_SLICE.start)      # the hard mode items (RFDG-HM) start there
        self.assertLess(max(DECLARED), 221600)              # the build's `razorfen_downs` starts there
        self.assertEqual(set(self.procs), set(PROC_ROWS))
        self.assertEqual(self.reg.creatures if hasattr(self.reg, "creatures") else [], [])   # no creature (301375)

    def test_the_cpp_headers_name_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_CINDER_OF_THE_QUENCHED_IDOL": CINDER, "SPELL_CINDER_GOUT_OF_FLAME": GOUT,
            "SPELL_SECOND_HELPING": HELPING, "SPELL_SECOND_HELPING_MEAL": MEAL, "SPELL_SECOND_HELPING_FULL": FULL,
            "SPELL_HAND_OF_THE_COLDBRINGER": HAND, "SPELL_HAND_SHATTER": SHATTER,
            "SPELL_GLUTTONS_CLEAVER": CLEAVER, "SPELL_CLEAVER_REND": REND, "SPELL_COLDRAGE_DAGGER": DAGGER,
            "SPELL_COLDRAGE_FROSTBOLT": FROSTBOLT,
        })
        self.assertIn(f"kSpellsRazorfenDownsItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsListEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.common)
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", self.common)
        self.assertIn("kCreaturesRazorfenDownsItems{ 301375, 301379 }", self.common)
        self.assertIn(f"kSpellsListDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertNotIn("NPC_", self.header)              # no creature: 301375 stays spare
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            CINDER: "Cinder of the Quenched Idol", GOUT: "Gout of Flame", HELPING: "Second Helping",
            MEAL: "Second Helping", FULL: "Full", HAND: "Hand of the Coldbringer", SHATTER: "Shatter",
            CLEAVER: "Glutton's Cleaver", REND: "Rend", DAGGER: "Coldrage Dagger", FROSTBOLT: "Frostbolt",
        })
        # the common header is pure (the hard mode header includes it too); the engine glue is the one shared header
        for include in re.findall(r'#include [<"]([^>"]+)[>"]', self.common):
            self.assertIn(include, {"array", "cstddef", "cstdint"})
        self.assertIn('#include "RazorfenDownsItemsCommon.h"', self.header)
        self.assertIn('#include "RazorfenDownsItemsCommon.h"', self.engine)
        self.assertIn('#include "RazorfenDownsItemsEngine.h"', self.source)
        for glue in ("inline CastStamp StampOf(", "inline PayoutTarget StateOf(", "inline AllyTarget AllyOf(",
                     "inline ProcCast CastOf(", "inline HelpfulCast HelpfulOf(", "inline uint32 TierSpell("):
            self.assertIn(glue, self.engine)
        # no duplicated glue in the .cpp (BFDG-R N3)
        for name in ("NowMs()\n{", "StampOf(Spell const* spell)\n{", "StateOf(Unit* wearer", "CastOf(Unit* wearer"):
            self.assertNotIn(f"static {name}", self.source)

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        registered |= set(re.findall(r'RegisterSpellScriptWithArgs\(\w+, "(\w+)"\)', self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_rfd_item_") for name in registered))
        self.assertIn("void AddSC_razorfen_downs_items()", self.source)
        # the four hit procs share one class
        for spell_id in HIT_PROCS:
            name = next(n for s, n in SCRIPTS if s == spell_id)
            self.assertIn(f'RegisterSpellScriptWithArgs(spell_rfd_item_hit_proc, "{name}")', self.source)
        # the payouts and the lockout are pure data: no script, and no script casts a scaled family spell by its base
        # id (the meal goes through TierSpell; Full is one spell for every tier)
        self.assertEqual(set(DECLARED) - {spell_id for spell_id, _ in bound}, set(PAYOUTS))
        for name in ("SPELL_CINDER_GOUT_OF_FLAME", "SPELL_HAND_SHATTER", "SPELL_CLEAVER_REND",
                     "SPELL_COLDRAGE_FROSTBOLT"):
            self.assertNotIn(name, self.source)
        self.assertIn("TierSpell(GetSpellInfo(), SPELL_SECOND_HELPING_MEAL)", self.source)
        self.assertNotRegex(self.source, r"CastSpell\(wearer, SPELL_SECOND_HELPING_MEAL")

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
        """G5 A: the rebuilt procs are new spells; the stock 18075 and 13439 (13439 also on Hammer of the Northern Wind
        810, Frost Tiger Blade 3854 and Winter's Bite 10623) are never declared or edited in source/."""
        for path in (TOOL_ROOT / "source").rglob("*.py"):
            text = path.read_text()
            for stock in STOCK_PROCS.values():
                self.assertNotRegex(text, rf"\bid\s*=\s*{stock}\b", f"{path.name} declares {stock}")
                self.assertNotRegex(text, rf"\b\w+_{stock}\s*=\s*spell\(", f"{path.name} declares {stock}")
        for spell_id in DECLARED:
            self.assertNotIn(spell_id, STOCK_PROCS.values())

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set RAZORFEN_DOWNS_GEAR_DOCS_DIR)")
    def test_the_doc_numbers(self):
        """The doc's effect texts (## Loot, the list, ruling 29)."""
        text = DOC.read_text()
        names = ("Cinder of the Quenched Idol", "Second Helping", "Hand of the Coldbringer")
        rows = {name: line for name in names for line in text.splitlines()
                if line.startswith("|") and f"**{name}**" in line}
        self.assertEqual(len(rows), 3, sorted(rows))
        self.assertIn("your melee and ranged hits may spit a gout of flame at the target for Fire damage",
                      rows["Cinder of the Quenched Idol"])
        self.assertEqual(int(self.spells[GOUT]["school"]), int(School.FIRE))
        self.assertIn("falling below half health makes you eat, healing you over 8 sec, at most once every 2 min",
                      rows["Second Helping"])
        self.assertEqual(self._amount(HELPING), 50)
        self.assertEqual((self.spells[MEAL]["duration_ms"], self.spells[FULL]["duration_ms"]), (8000, 120000))
        self.assertIn("your next 3 damaging spells or attacks Shatter for extra Frost damage, 90 sec cooldown",
                      rows["Hand of the Coldbringer"])
        self.assertEqual((int(self._raw(HAND)["ProcCharges"]), self.spells[HAND]["cooldown_ms"]), (3, 90000))
        self.assertEqual(int(self.spells[SHATTER]["school"]), int(School.FROST))
        for name, proc in (("Glutton's Cleaver", "bleed"), ("Coldrage Dagger", "chilling")):
            row = next(line for line in text.splitlines() if line.startswith("|") and f"| {name} | Alter" in line)
            self.assertIn(f"keeps its {proc} proc", row)

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_triggered_spells_have_a_range(self):
        for spell_id in DAMAGE_PAYOUTS:
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 40.0, spell_id)
        for spell_id in (MEAL, FULL, HAND):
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
        for spell_id in PAYOUTS + (HAND,):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in DAMAGE_PAYOUTS:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & ALWAYS_HIT, spell_id)
        for spell_id, row in self.procs.items():
            # only Second Helping reads a boss's triggered hits (taken damage); nothing the wearer triggers procs
            self.assertEqual(bool(int(row["AttributesMask"]) & TRIGGERED_CAN_PROC), spell_id == HELPING, spell_id)
            self.assertEqual(row["ProcsPerMinute"], 0, spell_id)                 # flat chances (Systems.md 5)
            self.assertEqual((row["SpellFamilyName"], row["Charges"]), (0, 3 if spell_id == HAND else 0), spell_id)
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (row["ProcFlags"], int(row["Chance"])), spell_id)
        for spell_id in (CINDER, CLEAVER, DAGGER):                               # every chance proc has a throttle
            self.assertGreater(self.procs[spell_id]["Cooldown"], 0, spell_id)

    def test_tooltips_and_item_spell_rules(self):
        for spell_id, entry in self.spells.items():
            raw = entry["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertEqual(raw["SpellClassSet"], 0, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
            # typed numbers never: every amount, duration and percent is a token
            self.assertNotRegex(raw["Description_Lang_enUS"], r"(?<![$\w.])\d+(?: sec| yd|%)", spell_id)
            self.assertNotRegex(raw.get("AuraDescription_Lang_enUS", ""), r"(?<![$\w.])\d+(?: sec| yd|%)", spell_id)
        for spell_id in DAMAGE_PAYOUTS + (MEAL,):                                # potency is live
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]),
                             DAMAGE_SHAPES[spell_id][5] if spell_id in DAMAGE_SHAPES else DMG_CLASS_MAGIC, spell_id)
        for spell_id in (CINDER, HELPING, CLEAVER, DAGGER):
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
        for spell_id in (HAND, MEAL, FULL) + DAMAGE_PAYOUTS:
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & PASSIVE, spell_id)
        raw = self._raw(HAND)                                                    # off the GCD, 90 sec
        self.assertEqual((raw["StartRecoveryTime"], raw["StartRecoveryCategory"], self.spells[HAND]["cooldown_ms"]),
                         (0, 0, 90000))
        self.assertIn("Your next $n damaging spells or attacks within $d Shatter", self._description(HAND))
        self.assertIn("below $s1% health", self._description(HELPING))
        self.assertIn("over $218863d", self._description(HELPING))
        self.assertIn("every $218868t1 sec for $218868d", self._description(CLEAVER))
        self.assertIn("by $218870s2% for $218870d", self._description(DAGGER))
        self.assertIn("by $s2% for $d", self._description(FROSTBOLT))
        # the lockout is named by no text, so no tier copies it (one Full for every tier)
        for spell_id in DECLARED:
            self.assertNotIn(f"${FULL}", self._description(spell_id), spell_id)

    # --- each effect ---------------------------------------------------------------------------------------------

    def test_proc_rows(self):
        for spell_id, row in PROC_ROWS.items():
            self.assertEqual(self._proc(spell_id), row, spell_id)
            self.assertEqual(len(self._effects(spell_id)), 1, spell_id)
        for spell_id, payout in TRIGGERS.items():
            aura = self._effect(spell_id)
            self.assertEqual((aura["type"], aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                             (APPLY_AURA, PROC_TRIGGER_SPELL, payout, TARGET_UNIT_CASTER), spell_id)
        for spell_id in (CLEAVER, DAGGER):                   # "your melee hits": no ranged swing or ability
            self.assertFalse(self.procs[spell_id]["ProcFlags"] & RANGED, spell_id)
        # "your melee and ranged hits" (G10 A): auto attacks of either kind and melee and ranged abilities, no spell
        self.assertEqual(self.procs[CINDER]["ProcFlags"], MELEE_HITS | RANGED)
        # "your damaging spells or attacks" (G11 A, U12 A): harmful spells and every weapon hit, never a periodic tick
        self.assertFalse(self.procs[HAND]["ProcFlags"] & 0x00040000)
        self.assertEqual(self.procs[HAND]["ProcFlags"] & WEAPON_HITS, WEAPON_HITS)

    def test_hit_procs(self):
        """G5 A, G10 A, G11 A: the four hit procs share one script: one roll (one charge) per cast after the payout
        rule; the data triggers the tier's payout."""
        script = self._script("spell_rfd_item_hit_proc")
        self.assertIn("HitProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),\n"
                      "            StateOf(wearer, eventInfo.GetActionTarget()))", script)
        self.assertIn("DoCheckProc", script)
        self.assertNotIn("CastSpell", script)
        state = self.engine.split("inline PayoutTarget StateOf(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("victim->IsInCombat()", "HasBreakableByDamageCrowdControlAura(wearer)", "PlayerSide(victim)",
                     "wearer->IsValidAttackTarget(victim)", "victim->IsAlive()"):
            self.assertIn(rule, state)
        self.assertIn("cast.fromItem = spell && spell->m_CastItem", self.engine)    # never an item's spell
        logic = self.header.split("constexpr bool HitProcRolls(", 1)[1].split("\n    }\n", 1)[0]
        self.assertLess(logic.index("HitCounts(cast, victim)"), logic.index("TakeRoll(rolled, now)"))

    def test_second_helping(self):
        """G9 A: the below-half shape (the Ringside Bell, the Cloak of Dark Protection): a TAKEN proc row with no phase
        mask; the script feeds the wearer alive below 50% with no Full up, the lockout first; the meal is a base
        potency heal over time; the lockout a visible debuff nothing removes."""
        equip = self._effect(HELPING)
        self.assertEqual((equip["type"], equip["apply_aura"], equip["implicit_target_a"]),
                         (APPLY_AURA, DUMMY, TARGET_UNIT_CASTER))
        self.assertEqual(self._amount(HELPING), 50)
        self.assertEqual(self.procs[HELPING]["SpellPhaseMask"], 0)              # Dire Maul R m1: none on TAKEN
        meal = self._effect(MEAL)
        self.assertEqual((meal["type"], meal["apply_aura"], meal["amplitude"], meal["implicit_target_a"]),
                         (APPLY_AURA, PERIODIC_HEAL, 2000, TARGET_UNIT_CASTER))
        self.assertEqual(self.spells[MEAL]["duration_ms"], 8000)
        declared = self._declared(MEAL)
        self.assertEqual((declared.base_potency, declared.sp_potency or 0, declared.ap_potency or 0,
                          declared.potency_kind, declared.rebase_exempt), (32.0, 0, 0, "heal_periodic", True))
        self.assertTrue(meal.get("_potency"))
        raw = self._raw(MEAL)
        self.assertFalse(int(raw.get("AuraInterruptFlags") or 0))                # nothing interrupts the meal
        self.assertFalse(int(raw.get("ChannelInterruptFlags") or 0))
        self.assertFalse(int(raw.get("DispelType") or 0))
        self.assertFalse(int(self.spells[MEAL].get("attributes") or 0) & AURA_IS_DEBUFF)
        full = self.spells[FULL]
        self.assertEqual(int(full["attributes"]) & (AURA_IS_DEBUFF | NO_IMMUNITIES | NO_AURA_CANCEL),
                         AURA_IS_DEBUFF | NO_IMMUNITIES | NO_AURA_CANCEL)
        self.assertFalse(int(self._raw(FULL).get("DispelType") or full.get("dispel") or 0))
        self.assertEqual((self._effect(FULL)["type"], self._effect(FULL)["apply_aura"]), (APPLY_AURA, DUMMY))
        script = self._script("spell_rfd_item_second_helping")
        for rule in ("HealthUnderPct(wearer->GetHealth(), wearer->GetMaxHealth(), threshold->GetAmount())",
                     "wearer->IsAlive()", "wearer->HasAura(SPELL_SECOND_HELPING_FULL)", "MealServes(state)",
                     "PreventDefaultAction()", "OnEffectProc", "SPELL_AURA_DUMMY"):
            self.assertIn(rule, script)
        proc = script.split("void HandleProc", 1)[1].split("void Register", 1)[0]
        self.assertLess(proc.index("SPELL_SECOND_HELPING_FULL"), proc.index("SPELL_SECOND_HELPING_MEAL"))

    def test_hand_of_the_coldbringers_use_is_positive_and_bots_press_it(self):
        """SpellInfo::_IsPositiveEffect: no AURA_IS_DEBUFF attribute, the one effect an APPLY_AURA on the caster
        (PROC_TRIGGER_SPELL reads positive: the trigger's negativity is not inherited). UseTrinketAction::UseTrinket
        presses a positive Use with an APPLY_AURA effect; a tank skips one that raises its damage taken: none here."""
        hand = self.spells[HAND]
        self.assertFalse(int(hand.get("attributes") or 0) & (AURA_IS_DEBUFF | PASSIVE))
        self.assertEqual(hand["duration_ms"], 20000)
        self.assertEqual(len(self._effects(HAND)), 1)
        aura = self._effect(HAND)
        self.assertEqual((aura["type"], aura["apply_aura"], aura["implicit_target_a"]),
                         (APPLY_AURA, PROC_TRIGGER_SPELL, TARGET_UNIT_CASTER))
        self.assertEqual((int(self._raw(HAND)["ProcCharges"]), self.procs[HAND]["Charges"]), (3, 3))
        self.assertEqual((int(self._raw(HAND)["ProcChance"]), self.procs[HAND]["Chance"]), (100, 100.0))

    def test_damage_payouts(self):
        """G8 A: every damage payout a flat number per item level (base potency only, rebase exempt); the stock
        shapes (G5 A): Rend a Physical bleed, a tick every 6 sec for 30 sec, no armor; the Frostbolt's 50% slow for 5
        sec (G6 A), dispel type Magic."""
        for spell_id, (school, potency, kind, tick, duration, defense) in DAMAGE_SHAPES.items():
            declared = self._declared(spell_id)
            self.assertEqual(int(self.spells[spell_id]["school"]), int(school), spell_id)
            self.assertEqual((declared.base_potency, declared.sp_potency or 0, declared.ap_potency or 0,
                              declared.potency_kind, declared.rebase_exempt), (potency, 0, 0, kind, True), spell_id)
            self.assertTrue(self._effect(spell_id).get("_potency"), spell_id)
            self.assertEqual(self.spells[spell_id]["duration_ms"], duration, spell_id)
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), defense, spell_id)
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
        self.assertEqual(len(self._effects(REND)), 1)
        # Frostbolt: damage, then the slow (a percent: never scaled), dispel type Magic, a bolt
        self.assertEqual(len(self._effects(FROSTBOLT)), 2)
        slow = self._effect(FROSTBOLT, 2)
        self.assertEqual((slow["type"], slow["apply_aura"], slow["mechanic"], slow["implicit_target_a"]),
                         (APPLY_AURA, MOD_DECREASE_SPEED, MECHANIC_SNARE, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual(self._amount(FROSTBOLT, 2), -50)
        self.assertFalse(self._declared(FROSTBOLT, 1).scale_amount)
        self.assertEqual(self.spells[FROSTBOLT]["dispel"], DISPEL_MAGIC)
        self.assertEqual(float(self._raw(FROSTBOLT)["Speed"]), 28.0)             # 13439's
        # the stock looks (HANDOFF 4.1) and none of the build's (Fireball 516, Ice Lance 7906, Frost Armor 124,
        # Chilled 675)
        self.assertEqual(int(self._raw(REND)["SpellVisualID_1"]), 372)            # 18075's
        self.assertEqual(int(self._raw(FROSTBOLT)["SpellVisualID_1"]), 13)        # 13439's
        for spell_id in self.spells:
            self.assertNotIn(int(self._raw(spell_id).get("SpellVisualID_1") or 0), (516, 7906, 124, 675), spell_id)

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
        """The copy families and what grows: every payout's potency on the primary ratio; durations, chances,
        cooldowns, charges, the threshold and the slow stay; Full is in no family (one spell for every tier)."""
        from lib import item_spell_copies  # noqa: PLC0415

        index = self._index(item_spell_copies)
        families = {CINDER: [CINDER, GOUT], HELPING: [HELPING, MEAL], HAND: [HAND, SHATTER],
                    CLEAVER: [CLEAVER, REND], DAGGER: [DAGGER, FROSTBOLT]}
        for root, family in families.items():
            self.assertEqual(sorted(index.family(root)), family, root)
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self._assert_generator_ratios(item_spell_copies)
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        for tier in ("normal", "empowered_1", "empowered_2", "empowered_3"):
            for root, (payout, expected) in EXPECTED_POTENCY.items():
                copies = self._copies(item_spell_copies, index, root, tier)
                effect = copies[payout].effects[0]
                self.assertAlmostEqual(effect.base_potency, expected[tier], places=3, msg=(root, tier))
                self.assertEqual(copies[payout].duration_ms, self.spells[payout]["duration_ms"], (root, tier))
                if root != HELPING:
                    self.assertEqual(copies[root].effects[0].trigger_spell, remap[payout], (root, tier))
            helping = self._copies(item_spell_copies, index, HELPING, tier)
            self.assertEqual(helping[HELPING].effects[0].base_points + 1, 50, tier)     # the threshold never scales
            self.assertNotIn(FULL, helping)
            hand = self._copies(item_spell_copies, index, HAND, tier)
            self.assertEqual((hand[HAND].cooldown_ms, hand[HAND].duration_ms), (90000, 20000), tier)
            self.assertEqual(int(hand[HAND].raw_overrides["ProcCharges"]), 3, tier)
            bolt = self._copies(item_spell_copies, index, DAGGER, tier)[FROSTBOLT]
            self.assertEqual(bolt.effects[1].base_points + 1, -50, tier)                 # the slow never scales
        for root, (payout, expected) in EXPECTED_POTENCY.items():
            self.assertEqual(self._declared(payout).base_potency, expected["heroic"])

    def test_normal_floors(self):
        """G3 A (user 2026-12-12, the Blackfathom Deeps rule): the two rebuilt procs carry a Normal copy_floor sized so
        the item's required level reads the stock spell or more; nothing else declares one. Both sit below the plain
        ratio today, so they bind only if a retune lowers the Heroic number (checked on a lowered twin)."""
        from lib import item_spell_copies, potency  # noqa: PLC0415

        index = self._index(item_spell_copies)
        for spell_id in DECLARED:
            floors = {n: e.copy_floor for n, e in enumerate(self._effects(spell_id)) if e.copy_floor is not None}
            if spell_id in NORMAL_FLOORS:
                self.assertEqual(floors, {0: {"normal": NORMAL_FLOORS[spell_id][0]}}, spell_id)
            else:
                self.assertEqual(floors, {}, spell_id)
        for root, payout in ((CLEAVER, REND), (DAGGER, FROSTBOLT)):
            floor, stock, level, kind, t_ms = NORMAL_FLOORS[payout]
            # the floor reads the stock value or more at the required level
            self.assertGreaterEqual(_flat(potency, floor, kind, t_ms, level), stock, payout)
            self.assertLess(_flat(potency, floor, kind, t_ms, level), stock * 1.1, payout)     # and not much more
            # today the plain ratio is above the floor: the Normal copy takes the ratio
            plain = EXPECTED_POTENCY[root][1]["normal"]
            self.assertGreater(plain, floor, payout)
            floored = self._copies(item_spell_copies, index, root, "normal")
            self.assertAlmostEqual(floored[payout].effects[0].base_potency, plain, places=3)
            # a lowered Heroic number: the floor binds
            ratio = TIER_RATIOS[NORMAL_TIER[root]][2]
            lowered = dataclasses.replace(self._declared(payout), base_potency=floor / ratio / 2)
            scaled = item_spell_copies._scaled_effect(lowered, ratio, {}, None, "normal")
            self.assertEqual(scaled.base_potency, floor, payout)
            self.assertEqual(item_spell_copies._scaled_effect(lowered, ratio, {}, None, "empowered_1").base_potency,
                             lowered.base_potency * ratio, payout)

    def test_normal_values_at_the_levels_that_wear_them(self):
        """The Normal tier's numbers at the required level (HANDOFF 4: the leveling caveat; 35-39): the gout about 31
        at 35, the meal 83 a tick at 37, a Shatter about 163 at 39, the Rend 19 a tick at 36 (stock 15), the
        Frostbolt about 58 at 37 (stock 20-30)."""
        from lib import potency  # noqa: PLC0415

        def normal(root):
            return EXPECTED_POTENCY[root][1]["normal"]

        self.assertAlmostEqual(_flat(potency, normal(CINDER), "direct", 1500, 35), 31.5, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(CINDER), "direct", 1500, 40), 39.9, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(HELPING), "heal_periodic", 2000, 37), 83.0, delta=1.0)
        self.assertAlmostEqual(4 * _flat(potency, normal(HELPING), "heal_periodic", 2000, 37), 332, delta=3)
        self.assertAlmostEqual(_flat(potency, normal(HAND), "direct", 1500, 39), 162.75, delta=1.0)
        self.assertAlmostEqual(_flat(potency, normal(CLEAVER), "periodic", 6000, 36), 19.0, delta=0.5)
        self.assertAlmostEqual(_flat(potency, normal(DAGGER), "direct", 1500, 37), 57.75, delta=0.5)
        # the Heroic tier at 60 for comparison (the declared spells)
        self.assertAlmostEqual(_flat(potency, 75.0, "direct", 1500), 200.8, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 32.0, "heal_periodic", 2000), 451.8, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 245.0, "direct", 1500), 655.2, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 10.0, "periodic", 6000), 107.0, delta=1.0)
        self.assertAlmostEqual(_flat(potency, 95.0, "direct", 1500), 254.4, delta=1.0)

    def _assert_generator_ratios(self, copies_lib):
        """The ratios above are the generator's own on the replayed itemization tables (skipped on a bare checkout)."""
        from lib import item_variants  # noqa: PLC0415

        try:
            tables, _ = item_variants.load_itemization_tables()
        except Exception:  # noqa: BLE001 - the replay needs the repo's SQL; the literals above still pin the copies
            return
        epic = 4
        reference = item_variants.ResolvedTier("k", "a", "a", 1, False, 66, epic, 60, False, None, {}, {})
        for inv_type in (12, 13):               # trinket, one-hand: the slot multiplier cancels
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

        near(_flat(potency, 75.0, "direct", 1500) / self._every(CINDER, MELEE_ATTEMPTS), TRINKET_BUDGET, "Cinder")
        meal_ticks = self.spells[MEAL]["duration_ms"] // self._effect(MEAL)["amplitude"]
        self.assertEqual(meal_ticks, 4)
        near(meal_ticks * _flat(potency, 32.0, "heal_periodic", 2000) / (self.spells[FULL]["duration_ms"] / 1000),
             TANK_BUDGET, "Second Helping")
        near(3 * _flat(potency, 245.0, "direct", 1500) / (self.spells[HAND]["cooldown_ms"] / 1000), TRINKET_BUDGET,
             "Hand of the Coldbringer")
        near(_flat(potency, 95.0, "direct", 1500) / self._every(DAGGER, MELEE_ATTEMPTS), ONE_HAND_BUDGET, "Dagger")
        # Rend: uptime = E[min(duration, ICD + wait)] / E[ICD + wait] with an exponential wait
        row = self.procs[CLEAVER]
        icd, lam = row["Cooldown"] / 1000, row["Chance"] / 100 * MELEE_ATTEMPTS
        duration = self.spells[REND]["duration_ms"] / 1000
        uptime = (icd + (1 - math.exp(-lam * (duration - icd))) / lam) / (icd + 1 / lam)
        self.assertAlmostEqual(uptime, 0.99, delta=0.01)
        near(uptime * _flat(potency, 10.0, "periodic", 6000) / 6, ONE_HAND_BUDGET, "Glutton's Cleaver")

    def test_round_visible_numbers(self):
        """Chances in multiples of 5 (mem: round visible numbers); the threshold and the slow round percents."""
        for row in self.procs.values():
            self.assertEqual(row["Chance"] % 5, 0, row["SpellId"])
        self.assertEqual(self._amount(HELPING) % 5, 0)
        self.assertEqual(self._amount(FROSTBOLT, 2) % 5, 0)

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestOneRollPerCast", "TestFiltersBeforeTheRoll", "TestPayoutTarget", "TestProcCast",
                     "TestAllyTarget", "TestHelpfulCast", "TestHitProc", "TestHandCharges", "TestSecondHelping",
                     "TestCap"):
            self.assertIn(f"    {name}();", text, name)
        self.assertIn('#include "../src/RazorfenDowns/RazorfenDownsItemsLogic.h"', text)
        self.assertNotIn("RazorfenDownsItemsEngine.h", text)                    # host tests stay pure


if __name__ == "__main__":
    unittest.main()
