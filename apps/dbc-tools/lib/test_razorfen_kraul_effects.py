"""
The Razorfen Kraul list item effects (the Razorfen Kraul gear stage, RKG-FX): source/items/razorfen_kraul_effects.py
and the scripts in modules/mod-dungeon-bosses (src/RazorfenKraul/razorfen_kraul_items.cpp, RazorfenKraulItemsLogic.h,
host test tests/razorfen_kraul_items_test.cpp). The items that carry them are the two LIST files
(razorfen_kraul_trunk.py: Volatile Flask, Ramtusk's Broken Tusk; razorfen_kraul_warrens.py: Draught of the Boar God);
their own tests check the lists.

Checks:
  - the ids: 218660-218665 in the reservation's list slice (218660-218689), below the hard mode slice (218690) and the
    build's `razorfen_kraul` block (220400); the C++ header names the same ids; every scripted_by() name is a script
    razorfen_kraul_items.cpp registers (prefix `spell_rfk_item_`);
  - each effect's item carries it with the right trigger and scale (skipped for an item whose LIST file has not
    landed);
  - the doc's durations (6 sec, 10 sec, 15 sec, 2 min) are the spells' (docs/ from RAZORFEN_KRAUL_GEAR_DOCS_DIR, else
    REPO_ROOT / "docs"; skipped without it);
  - the numbers and triggers of the three effects (proc flags, types, phases, hit masks, chances, internal cooldowns,
    durations, cooldowns, potency and its kind, the rating, the percents); U12 A: the Flask's proc row reads "your
    damaging spells" as the hard mode Jawbone's does (the same type and phase masks);
  - triggered spells have a range, payouts never proc, the proc rows pass the spell_proc lint (`--only items` skips
    it), item spells pass the triggered-cast rules, potency is live (DefenseType), tooltips are tokens, visible buffs
    are not passive, the Use is off the GCD;
  - the Draught's Use is a positive spell the bots press (no debuff attribute, every effect a positive APPLY_AURA on
    the caster, no TRIGGER_SPELL, no damage taken increase), and its burn cannot be dodged (no dispel type,
    NO_IMMUNITIES, NO_AURA_CANCEL, its own aura queued one update later) and reads like the Vial of Tainted Blood's
    (the same tick share, half the total: "a little");
  - the scripts: one roll per cast, the payout filter, the wearer's own cast; nothing cast inside a callback;
  - the tier copies: the ignition's potency on the primary ratio, the Fury's Haste rating on the secondary-curve
    ratio; durations, chances, cooldowns stay (per-tier values pinned below, the ratios from the replayed itemization
    tables), and the Normal tier's values at the levels that wear it (28-36);
  - the sizing: each effect against the budget its 0.7 discount removed (the Wailing Caverns list numbers on the same
    ladder and slot).

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
copies are built in memory from the declarations.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_effects.py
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
from lib.dsl import RANGE_SELF, School, registry  # noqa: E402
from lib.dsl.items import SpellTrigger  # noqa: E402

EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "razorfen_kraul_effects.py"
HARD_MODE_EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "razorfen_kraul_hard_mode_effects.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
HEADER = MODULE_DIR / "RazorfenKraulItemsLogic.h"
SCRIPT = MODULE_DIR / "razorfen_kraul_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "razorfen_kraul_items_test.cpp"
DOCS_DIR = Path(os.environ.get("RAZORFEN_KRAUL_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "razorfen-kraul-rework.md"

(FLASK, IGNITION, TUSK, FURY, DRAUGHT, BURN) = range(218660, 218666)
DECLARED = range(FLASK, BURN + 1)
SLICE = range(218660, 218690)
HM_SLICE = range(218690, 218720)
RESERVATION = range(218660, 218760)
JAWBONE, VIAL, VIAL_BURN = 218690, 218694, 218695      # the hard mode effects (RKG-HM), for the cross-checks

APPLY_AURA = 6
TRIGGER_SPELL = 64
PERIODIC_DAMAGE = 3
PROC_TRIGGER_SPELL = 42
MOD_DAMAGE_PERCENT_TAKEN = 87
PERIODIC_DAMAGE_PERCENT = 89
MOD_HEALING_DONE_PERCENT = 136
MOD_RATING = 189
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
NO_IMMUNITIES = 0x20000000
NO_AURA_CANCEL = 0x80000000
NO_REFLECTION = 0x00000080
CANT_CRIT = 0x20000000
SUPPRESS_CASTER_PROCS = 0x00010000
SUPPRESS_TARGET_PROCS = 0x00020000
HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)
DISPEL_MAGIC = 1

# item key (the LIST files) -> (spell, trigger, scale)
ITEM_SPELLS = {
    "rfk_volatile_flask": (FLASK, SpellTrigger.ON_EQUIP, "budget"),
    "rfk_ramtusks_broken_tusk": (TUSK, SpellTrigger.ON_EQUIP, "budget"),
    "rfk_draught_of_the_boar_god": (DRAUGHT, SpellTrigger.USE, None),     # percents only (G9 A): no copies
}
SCRIPTS = {
    (FLASK, "spell_rfk_item_volatile_flask"), (TUSK, "spell_rfk_item_ramtusks_broken_tusk"),
    (DRAUGHT, "spell_rfk_item_draught_of_the_boar_god"),
}
PAYOUTS = (IGNITION, FURY, DRAUGHT, BURN)

# The per-tier ratios item_spell_copies gives a `vanilla_dungeon` trinket (reference Heroic 66 Epic), read from the
# replayed itemization tables 2026-12-10 (see `_assert_generator_ratios`): tier -> (ilvl, quality, primary,
# secondary). The slot multiplier cancels. Normal is each item's own level, Rare (HANDOFF 1.3, G1 A).
TIER_RATIOS = {
    "normal_33": (33, 3, 0.2942, 0.2654),       # Volatile Flask (Roogug, G1 A)
    "normal_34": (34, 3, 0.3115, 0.2885),       # Ramtusk's Broken Tusk
    "empowered_1": (76, 4, 1.0962, 1.3462),
    "empowered_2": (86, 4, 1.1346, 1.8333),
    "empowered_3": (96, 4, 1.2308, 2.4872),
}
NORMAL_TIER = {FLASK: "normal_33", TUSK: "normal_34"}
# tier -> Ramtusk's Fury's Haste rating (rounded, the copies' amount): 50 at 66
EXPECTED_HASTE = {"heroic": 50, "normal": 14, "empowered_1": 67, "empowered_2": 92, "empowered_3": 124}
# tier -> Volatile Ignition's spell power potency a tick: 20 at 66
EXPECTED_IGNITION = {"heroic": 20.0, "normal": 5.884, "empowered_1": 21.924, "empowered_2": 22.692,
                     "empowered_3": 24.616}

# The sizing method (the Zul'Gurub FX-1 method, the Wailing Caverns list numbers on the same ladder and slot): a 66
# Epic trinket's 0.7 discount removes about 11 stat points, at 0.1% of output a point and 2,000 output about 22 a
# second (WCG-FX); the Thunder Lizard's Horn (the same slot and tier) averages 12.5 Haste rating (100 for 15 sec every
# 2 min). Payouts valued at 600 spell power, level 60.
SIZING_SP = 600.0
OUTPUT = 2000.0
TRINKET_BUDGET_DPS = 22.0
HORN_AVERAGE_RATING = 100 * 15 / 120
SIZING_TOLERANCE = 0.15
SPELL_ATTEMPTS = 2 / 3              # damaging spells a second (the Zul'Gurub rate)
MELEE_ATTEMPTS = 1.3                # landed melee hits a second (the Dire Maul Wildshaper's Hide rate)
DRAUGHT_PREMIUM = (1.0, 1.3)        # the Draught against its budget: the burn buys a premium (the Vial's band)


def _load(path: Path):
    return registry.load_class_file(path, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
                                    existing_creature_rows=id_blocks._AnyRows(),
                                    creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
                                    creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class RazorfenKraulListEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load(EFFECTS_FILE)
        cls.spells = {int(e["id"]): e for e in cls.reg.spells}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs}
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()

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
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(SLICE))
        self.assertLess(max(DECLARED), HM_SLICE.start)     # the hard mode items (RKG-HM) start there
        self.assertLess(max(DECLARED), 220400)              # the build's `razorfen_kraul` starts there
        self.assertEqual(set(self.procs), {FLASK, TUSK})

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_VOLATILE_FLASK": FLASK, "SPELL_VOLATILE_IGNITION": IGNITION, "SPELL_RAMTUSKS_BROKEN_TUSK": TUSK,
            "SPELL_RAMTUSKS_FURY": FURY, "SPELL_BLOOD_OF_THE_BOAR_GOD": DRAUGHT, "SPELL_BOAR_GODS_BURN": BURN,
        })
        self.assertIn(f"kSpellsRazorfenKraulItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsListEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsListDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertNotIn("NPC_", self.header)              # no creature: 301365-301369 stay the hard mode's spare
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            FLASK: "Volatile Flask", IGNITION: "Volatile Ignition", TUSK: "Ramtusk's Broken Tusk",
            FURY: "Ramtusk's Fury", DRAUGHT: "Blood of the Boar God", BURN: "Boar God's Burn",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_rfk_item_") for name in registered))
        self.assertIn("void AddSC_razorfen_kraul_items()", self.source)
        # the payouts are pure data: no script, and no script casts a scaled payout by its base id
        self.assertEqual(set(DECLARED) - {spell_id for spell_id, _ in bound}, {IGNITION, FURY, BURN})
        for name in ("SPELL_VOLATILE_IGNITION", "SPELL_RAMTUSKS_FURY"):
            self.assertNotIn(name, self.source)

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
        self.assertTrue(set(carriers) <= {spell_id for spell_id, _, _ in ITEM_SPELLS.values()}, sorted(carriers))
        missing = []
        for key, (spell_id, trigger, scale) in ITEM_SPELLS.items():
            if spell_id not in carriers:
                missing.append(key)
                continue
            self.assertEqual(len(carriers[spell_id]), 1, spell_id)
            carrier, item_spell = carriers[spell_id][0]
            self.assertEqual(carrier, key)
            self.assertEqual((item_spell.trigger, item_spell.scale), (trigger, scale), key)
            self.assertEqual(item_spell.cooldown, -1, key)      # the spell's own cooldown
        if missing:
            self.skipTest(f"not declared yet (LIST WPs): {missing}")

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set RAZORFEN_KRAUL_GEAR_DOCS_DIR)")
    def test_the_doc_durations(self):
        """The doc's effect texts (## Loot, the Loot list): Fire damage over 6 sec, Haste for 10 sec, healing for 15 sec
        with a 2 min cooldown."""
        text = DOC.read_text()
        rows = {name: line for name in ("Volatile Flask", "Ramtusk's Broken Tusk", "Draught of the Boar God")
                for line in text.splitlines() if line.startswith("|") and f"**{name}**" in line}
        self.assertEqual(len(rows), 3, sorted(rows))
        self.assertIn("douse and ignite the target for Fire damage over 6 sec", rows["Volatile Flask"])
        self.assertEqual(self.spells[IGNITION]["duration_ms"], 6000)
        self.assertIn("your melee hits may give you Haste for 10 sec", rows["Ramtusk's Broken Tusk"])
        self.assertEqual(self.spells[FURY]["duration_ms"], 10000)
        self.assertIn("raising your healing for 15 sec while the blood burns you a little, 2 min cooldown",
                      rows["Draught of the Boar God"])
        self.assertEqual((self.spells[DRAUGHT]["duration_ms"], self.spells[DRAUGHT]["cooldown_ms"]), (15000, 120000))

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_triggered_spells_have_a_range(self):
        self.assertGreaterEqual(self.spells[IGNITION]["range_yards"], 40.0)     # on the enemy hit
        for spell_id in (FURY, DRAUGHT, BURN):
            self.assertEqual(self.spells[spell_id]["range_yards"], RANGE_SELF, spell_id)  # a range row, on the wearer

    def test_lints_on_the_declarations(self):
        # generate's spell lints run only on the full path (not under --only items): a phase mask on TAKEN flags logs
        # "won't be used" at boot (Dire Maul R m1); a unit-targeted spell with no range never lands.
        from lib import lint  # noqa: PLC0415
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_percent_field_potency(entries), [])

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        self.assertTrue(int(self._raw(BURN)["AttributesEx3"]) & SUPPRESS_TARGET_PROCS)   # no taken proc feeds on it
        self.assertTrue(int(self._raw(IGNITION)["AttributesEx"]) & NO_REFLECTION)
        for row in self.procs.values():
            self.assertFalse(int(row["AttributesMask"]) & 0x2, row["SpellId"])     # no TRIGGERED_CAN_PROC
            self.assertEqual(row["ProcsPerMinute"], 0, row["SpellId"])             # flat chances (Systems.md 5)
            self.assertGreater(row["Cooldown"], 0, row["SpellId"])                 # every proc has a throttle
            self.assertEqual((row["SpellFamilyName"], row["Charges"]), (0, 0), row["SpellId"])
            # the Spell.dbc columns say the same
            self.assertEqual((self._raw(row["SpellId"])["ProcTypeMask"], self._raw(row["SpellId"])["ProcChance"]),
                             (row["ProcFlags"], int(row["Chance"])), row["SpellId"])

    def test_tooltips_and_item_spell_rules(self):
        for spell_id, entry in self.spells.items():
            raw = entry["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertEqual(raw["SpellClassSet"], 0, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
            self.assertNotIn("$n", raw["Description_Lang_enUS"], spell_id)            # never renders in game
            # typed numbers never: every amount is a token
            self.assertNotRegex(raw["Description_Lang_enUS"], r"(?<![$\w.])\d+(?: sec| yd|%)", spell_id)
        for spell_id in (FLASK, TUSK):
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
        for spell_id in (IGNITION, FURY, DRAUGHT):
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & (PASSIVE | AURA_IS_DEBUFF), spell_id)
        self.assertEqual(int(self._raw(IGNITION)["DefenseType"]), 1)                  # potency is live
        self.assertIn("$218661t1 sec for $218661d", self._description(FLASK))
        self.assertIn("haste rating by $218663s1 for $218663d", self._description(TUSK))
        self.assertIn("healing done by $s1% for $d", self._description(DRAUGHT))
        self.assertIn("$218665s1% of your maximum health every $218665t1 sec", self._description(DRAUGHT))
        self.assertIn("$s1% of your maximum health every $t1 sec for $d", self._description(BURN))

    # --- each effect ---------------------------------------------------------------------------------------------

    def test_volatile_flask(self):
        # U12 A: landed harmful spells with damage, hit phase; 20% / 15 sec (G4 A)
        self.assertEqual(self._proc(FLASK), (0x11000, 0x1, 0x2, 0x3, 0, 20.0, 15000, 0, 0))
        aura = self._effect(FLASK)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                         (PROC_TRIGGER_SPELL, IGNITION, TARGET_UNIT_CASTER))
        ignition, tick = self.spells[IGNITION], self._effect(IGNITION)
        self.assertEqual((int(ignition["school"]), ignition["duration_ms"], tick["apply_aura"], tick["amplitude"],
                          tick["implicit_target_a"]),
                         (int(School.FIRE), 6000, PERIODIC_DAMAGE, 2000, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual(int(self._raw(IGNITION)["DispelType"]), DISPEL_MAGIC)
        self.assertFalse(int(self._raw(IGNITION).get("CumulativeAura") or 0))     # one per target: refresh, no stack
        declared = self._declared(IGNITION)
        self.assertEqual((declared.sp_potency, declared.ap_potency or 0, declared.base_potency, declared.potency_kind),
                         (20.0, 0, None, "periodic"))                          # spell power potency (budget)
        self.assertTrue(self._effect(IGNITION).get("_potency"))
        script = self._script("spell_rfk_item_volatile_flask")
        for rule in ("VolatileFlaskCounts(CastOf(wearer, eventInfo), StateOf(wearer, eventInfo.GetActionTarget()))",
                     "FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", "DoCheckProc"):
            self.assertIn(rule, script)
        self.assertNotIn("CastSpell", script)                  # the data triggers the ignition
        state = self.source.split("PayoutTarget StateOf(", 1)[1].split("\n}\n", 1)[0]
        for rule in ("victim->IsInCombat()", "HasBreakableByDamageCrowdControlAura(wearer)", "PlayerSide(victim)",
                     "wearer->IsValidAttackTarget(victim)", "victim->IsAlive()"):
            self.assertIn(rule, state)

    def test_the_flask_reads_damaging_spells_as_the_jawbone(self):
        """U12 A: "your damaging spells" means hits that deal damage, on the Flask and on HM's Jawbone of the Risen
        Crone: both proc rows carry the same type and phase masks and the same harmful spell flags."""
        hard_mode = {int(r["SpellId"]): r for r in _load(HARD_MODE_EFFECTS_FILE).spell_procs}
        jawbone, flask = hard_mode[JAWBONE], self.procs[FLASK]
        for column in ("ProcFlags", "SpellTypeMask", "SpellPhaseMask", "HitMask"):
            self.assertEqual(flask[column], jawbone[column], column)

    def test_ramtusks_broken_tusk(self):
        # G5 A: landed melee swings and melee abilities, ranged excluded; 15% / 35 sec
        self.assertEqual(self._proc(TUSK), (0x14, 0x1, 0x2, 0x3, 0, 15.0, 35000, 0, 0))
        self.assertFalse(self.procs[TUSK]["ProcFlags"] & (0x40 | 0x100))          # no ranged swing or ability
        aura = self._effect(TUSK)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                         (PROC_TRIGGER_SPELL, FURY, TARGET_UNIT_CASTER))
        fury, buff = self.spells[FURY], self._effect(FURY)
        self.assertEqual((fury["duration_ms"], buff["apply_aura"], buff["misc_value"], self._amount(FURY),
                          buff["implicit_target_a"]), (10000, MOD_RATING, HASTE_RATING_MASK, 50, TARGET_UNIT_CASTER))
        self.assertFalse(int(self._raw(FURY).get("CumulativeAura") or 0))         # a new proc refreshes it
        self.assertGreater(self.procs[TUSK]["Cooldown"], fury["duration_ms"])      # never two overlapping
        script = self._script("spell_rfk_item_ramtusks_broken_tusk")
        for rule in ("BrokenTuskCounts(CastOf(GetTarget(), eventInfo))",
                     "FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", "DoCheckProc"):
            self.assertIn(rule, script)
        self.assertNotIn("CastSpell", script)

    def test_draught_of_the_boar_god(self):
        use, raw = self.spells[DRAUGHT], self._raw(DRAUGHT)
        self.assertEqual((use["cooldown_ms"], use["duration_ms"], raw["StartRecoveryTime"],
                          raw["StartRecoveryCategory"]), (120000, 15000, 0, 0))   # 2 min, off the GCD
        self.assertEqual(len(self._effects(DRAUGHT)), 1)
        buff = self._effect(DRAUGHT)
        self.assertEqual((buff["type"], buff["apply_aura"], self._amount(DRAUGHT), buff["implicit_target_a"]),
                         (APPLY_AURA, MOD_HEALING_DONE_PERCENT, 10, TARGET_UNIT_CASTER))
        self.assertNotIn(DRAUGHT, self.procs)

    def test_the_draughts_use_is_positive_and_bots_press_it(self):
        """SpellInfo::_IsPositiveEffect: no AURA_IS_DEBUFF attribute, every effect an APPLY_AURA on the caster whose
        aura reads positive (MOD_HEALING_DONE_PERCENT is in no negative case; a positive amount), no TRIGGER_SPELL (a
        negative triggered spell could make the Use negative), nothing naming the burn. UseTrinketAction::UseTrinket
        presses a positive Use with an APPLY_AURA effect; a tank skips one with a damage taken increase: none here."""
        use = self.spells[DRAUGHT]
        self.assertFalse(int(use.get("attributes") or 0) & (AURA_IS_DEBUFF | PASSIVE))
        for n, _ in enumerate(self._effects(DRAUGHT), 1):
            entry = self._effect(DRAUGHT, n)
            self.assertEqual(entry["type"], APPLY_AURA, n)
            self.assertNotEqual(entry["type"], TRIGGER_SPELL, n)
            self.assertEqual(entry["apply_aura"], MOD_HEALING_DONE_PERCENT, n)
            self.assertGreater(self._amount(DRAUGHT, n), 0, n)
            self.assertEqual(entry["implicit_target_a"], TARGET_UNIT_CASTER, n)
            self.assertNotEqual(entry["apply_aura"], MOD_DAMAGE_PERCENT_TAKEN, n)
            self.assertFalse(entry.get("trigger_spell"), n)

    def test_the_burn_cannot_be_dodged(self):
        burn = self.spells[BURN]
        self.assertEqual(int(burn["attributes"]) & (AURA_IS_DEBUFF | NO_IMMUNITIES | NO_AURA_CANCEL),
                         AURA_IS_DEBUFF | NO_IMMUNITIES | NO_AURA_CANCEL)
        self.assertEqual(int(burn["_spell"].dispel), 0)                     # no dispel type
        self.assertTrue(int(self._raw(BURN)["AttributesEx2"]) & CANT_CRIT)
        # physical (RKG-R M1): no partial resist roll and no school ward shrinks the tick (Unit::CalcAbsorbResist
        # rolls resists for magic schools only); the percent tick runs no armor step
        self.assertEqual(int(burn["school"]), int(School.NORMAL))
        tick = self._effect(BURN)
        self.assertEqual((burn["duration_ms"], tick["apply_aura"], tick["amplitude"], self._amount(BURN),
                          tick["implicit_target_a"]),
                         (15000, PERIODIC_DAMAGE_PERCENT, 3000, 2, TARGET_UNIT_CASTER))
        self.assertEqual(burn["duration_ms"], self.spells[DRAUGHT]["duration_ms"])     # the buff's whole time
        self.assertEqual(burn["duration_ms"] // tick["amplitude"] * self._amount(BURN), 10)  # 10% of max health
        self.assertTrue(self._declared(BURN).potency_excluded)            # a share of health, not a level curve
        self.assertFalse(self._effect(BURN).get("_potency"))
        script = self._script("spell_rfk_item_draught_of_the_boar_god")
        apply = script.split("void AfterApply", 1)[1].split("void Register", 1)[0]
        for rule in ("wearer->m_Events.AddEventAtOffset(", "BurnLands(start, now)",
                     "wearer->CastSpell(wearer, SPELL_BOAR_GODS_BURN, true)", "now.wearerInstanceId = ",
                     "Milliseconds(0)"):
            self.assertIn(rule, apply)
        # the burn is cast inside the queued event, never in the aura callback itself
        self.assertLess(apply.index("m_Events.AddEventAtOffset"), apply.index("CastSpell(wearer, SPELL_BOAR_GODS_BURN"))
        self.assertIn("AfterEffectApply += AuraEffectApplyFn(spell_rfk_item_draught_of_the_boar_god::AfterApply, "
                      "EFFECT_0,\n            SPELL_AURA_MOD_HEALING_DONE_PERCENT, AURA_EFFECT_HANDLE_REAL)", script)
        self.assertEqual(self.source.count("->CastSpell("), 1)                  # the burn is the only cast
        self.assertNotIn("AfterEffectRemove", self.source)

    def test_the_burn_reads_like_the_vials(self):
        """Q-HM4: the Draught's and the hard mode Vial's burns share their shape (a separate self debuff, no dispel
        type, NO_IMMUNITIES, NO_AURA_CANCEL, the same 2% tick); the Draught's is "a little": half the Vial's total."""
        hard_mode = {int(e["id"]): e for e in _load(HARD_MODE_EFFECTS_FILE).spells}
        vial_burn, burn = hard_mode[VIAL_BURN], self.spells[BURN]
        shape = AURA_IS_DEBUFF | NO_IMMUNITIES | NO_AURA_CANCEL
        self.assertEqual(int(burn["attributes"]) & shape, int(vial_burn["attributes"]) & shape)
        self.assertEqual(int(burn["_spell"].dispel), int(vial_burn["_spell"].dispel))
        self.assertEqual(int(burn["school"]), int(vial_burn["school"]))         # both physical (RKG-R M1)
        self.assertEqual(self._amount(BURN), vial_burn["effect1"]["base_points"] + 1)   # the same tick share

        def total(entry):
            return entry["duration_ms"] // entry["effect1"]["amplitude"] * (entry["effect1"]["base_points"] + 1)

        self.assertEqual(total(burn) * 2, total(vial_burn))                  # 10% against 20%

    def test_the_scripts_cast_nothing_inside_a_callback(self):
        self.assertIn("playerSide = PlayerSide(victim)", self.source)
        for name in ("spell_rfk_item_volatile_flask", "spell_rfk_item_ramtusks_broken_tusk"):
            self.assertNotIn("CastSpell", self._script(name))

    # --- tier copies ---------------------------------------------------------------------------------------------

    def _copies(self, item_spell_copies, index, root, tier):
        name = NORMAL_TIER[root] if tier == "normal" else tier
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        ratio, rating_ratio = TIER_RATIOS[name][2], TIER_RATIOS[name][3]
        return item_spell_copies.build_copies(index, index.family(root), remap, ratio, "test", rating_ratio)

    def test_scaled_tiers(self):
        """The copy families and what grows: the ignition's potency on the primary ratio, the Fury's Haste rating on
        the secondary-curve ratio; durations, chances and cooldowns stay. The Draught is no scaled family (its item
        carries no scale=): one spell for every tier."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        self.assertEqual(sorted(index.family(FLASK)), [FLASK, IGNITION])
        self.assertEqual(sorted(index.family(TUSK)), [TUSK, FURY])
        for root in (FLASK, TUSK):
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self._assert_generator_ratios(item_spell_copies)
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        self.assertEqual(self._amount(FURY), EXPECTED_HASTE["heroic"])
        self.assertEqual(self._declared(IGNITION).sp_potency, EXPECTED_IGNITION["heroic"])
        for tier in ("normal", "empowered_1", "empowered_2", "empowered_3"):
            fury = self._copies(item_spell_copies, index, TUSK, tier)
            self.assertEqual(fury[FURY].effects[0].base_points + 1, EXPECTED_HASTE[tier], tier)
            self.assertEqual(fury[FURY].duration_ms, 10000, tier)
            self.assertEqual(fury[TUSK].effects[0].trigger_spell, remap[FURY], tier)     # its own buff
            flask = self._copies(item_spell_copies, index, FLASK, tier)
            self.assertAlmostEqual(flask[IGNITION].effects[0].sp_potency, EXPECTED_IGNITION[tier], places=3, msg=tier)
            self.assertEqual((flask[IGNITION].duration_ms, flask[IGNITION].effects[0].amplitude), (6000, 2000), tier)
            self.assertEqual(flask[FLASK].effects[0].trigger_spell, remap[IGNITION], tier)

    def test_normal_values_at_the_levels_that_wear_them(self):
        """The Normal tier's numbers where it drops (HANDOFF 4: the leveling caveat): the Flask's tick at 33's ratio
        at level 28-33, base only and with 150 spell power; the Tusk's 14 Haste rating. Small on purpose: the same
        budget share, a level 30 player's numbers (the STAGE-RKG-FX report)."""
        from lib import potency  # noqa: PLC0415

        def tick(sp_potency, level, spell_power):
            resolved = potency.resolve(potency.PotencyEffect(sp_potency=sp_potency, kind="periodic", t_ms=2000), 1)
            return potency.simulate_value(resolved, level, 1) + resolved.sp_coefficient * spell_power

        normal = EXPECTED_IGNITION["normal"]
        self.assertAlmostEqual(tick(normal, 28, 0), 3.0, delta=0.5)
        self.assertAlmostEqual(tick(normal, 30, 150), 12.7, delta=0.5)
        self.assertAlmostEqual(tick(normal, 33, 150), 13.7, delta=0.5)
        # the Heroic tick at 60 for comparison (the declared spell)
        self.assertAlmostEqual(tick(EXPECTED_IGNITION["heroic"], 60, SIZING_SP), 166.3, delta=1.0)
        self.assertEqual(EXPECTED_HASTE["normal"], 14)

    def _assert_generator_ratios(self, copies_lib):
        """The ratios above are the generator's own on the replayed itemization tables (skipped on a bare checkout)."""
        from lib import item_variants  # noqa: PLC0415

        try:
            tables, _ = item_variants.load_itemization_tables()
        except Exception:  # noqa: BLE001 - the replay needs the repo's SQL; the literals above still pin the copies
            return
        trinket, epic = 12, 4
        reference = item_variants.ResolvedTier("k", "a", "a", 1, False, 66, epic, 60, False, None, {}, {})
        for tier, (ilvl, quality, ratio, rating_ratio) in TIER_RATIOS.items():
            other = item_variants.ResolvedTier("k", "b", "b", 0, False, ilvl, quality, 60, False, None, {}, {})
            self.assertEqual((copies_lib.tier_ratio(tables, reference, other, trinket),
                              copies_lib.tier_rating_ratio(tables, reference, other, trinket)), (ratio, rating_ratio),
                             tier)

    # --- the sizing ----------------------------------------------------------------------------------------------

    def test_sizing(self):
        """Each effect against the budget its 0.7 discount removed (module docstring, Sizing), at the Heroic tier."""
        from lib import potency  # noqa: PLC0415

        # the Flask: one ignition every ICD + the wait at the chance and the spell rate, 3 ticks at 600 spell power
        every = self.procs[FLASK]["Cooldown"] / 1000 + 1 / (self.procs[FLASK]["Chance"] / 100 * SPELL_ATTEMPTS)
        self.assertAlmostEqual(every, 22.5)
        resolved = potency.resolve(potency.PotencyEffect(sp_potency=self._declared(IGNITION).sp_potency,
                                                         kind="periodic", t_ms=2000), 60)
        ticks = self.spells[IGNITION]["duration_ms"] // self._effect(IGNITION)["amplitude"]
        flask_dps = ticks * (resolved.level60_value + resolved.sp_coefficient * SIZING_SP) / every
        self.assertLessEqual(abs(flask_dps / TRINKET_BUDGET_DPS - 1.0), SIZING_TOLERANCE, f"Flask: {flask_dps:.1f}")
        # the Tusk: the internal cooldown outlasts the buff, so uptime = duration / (ICD + the wait)
        rate = self.procs[TUSK]["Chance"] / 100 * MELEE_ATTEMPTS
        uptime = (self.spells[FURY]["duration_ms"] / 1000) / (self.procs[TUSK]["Cooldown"] / 1000 + 1 / rate)
        self.assertAlmostEqual(uptime, 0.25, delta=0.02)
        average = self._amount(FURY) * uptime
        self.assertLessEqual(abs(average / HORN_AVERAGE_RATING - 1.0), SIZING_TOLERANCE, f"Tusk: {average:.1f}")
        # the Draught: its average healing share against the trinket's budget share, the burn's premium allowed
        share = self._amount(DRAUGHT) / 100 * self.spells[DRAUGHT]["duration_ms"] / self.spells[DRAUGHT]["cooldown_ms"]
        ratio = share / (TRINKET_BUDGET_DPS / OUTPUT)
        self.assertGreaterEqual(ratio, DRAUGHT_PREMIUM[0], f"Draught: {ratio:.2f} of the budget")
        self.assertLessEqual(ratio, DRAUGHT_PREMIUM[1], f"Draught: {ratio:.2f} of the budget")

    def test_round_visible_numbers(self):
        """Visible percents in multiples of 5 (mem: round visible numbers), the burn's small share excepted; chances
        too; the rating a round number."""
        self.assertEqual(self._amount(DRAUGHT) % 5, 0)
        self.assertEqual(self._amount(FURY) % 5, 0)
        for row in self.procs.values():
            self.assertEqual(row["Chance"] % 5, 0, row["SpellId"])

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestCopies", "TestOneRollPerCast", "TestPayoutTarget", "TestVolatileFlask",
                     "TestBrokenTusk", "TestBurn"):
            self.assertIn(f"    {name}();", text, name)
        self.assertIn('#include "../src/RazorfenKraul/RazorfenKraulItemsLogic.h"', text)


if __name__ == "__main__":
    unittest.main()
