"""
The tank trinket effects (tank trinket effects stage 1, 2026-12-10; .agents/plans/tank-trinket-effects/, user pick A
for all three): Ringside Bell (source/items/gnomeregan_effects.py, scripted in modules/mod-dungeon-bosses
src/TankTrinkets/tank_trinkets.cpp, ids mirrored in TankTrinketsLogic.h), Heart of the Scale (blackrock_spire_effects.py)
and Deadman's Hand (scarlet_monastery_effects.py), both pure data.

Checks:
  - the ids sit in their dungeons' `<dungeon>_items` reservations; the C++ header names the bell's ids; the one
    scripted_by() name is a script tank_trinkets.cpp registers, and the loader calls it;
  - each effect's item carries it with the right trigger and scale, and no item keeps its stock spell;
  - the proc rows: the bell's any-damage-taken row counts triggered hits; the two Uses take landed melee hits only;
  - the numbers: the 35% threshold, the shield's base potency and the 60 sec lockout; the burn's base potency with no
    spell power or attack power coefficient (user rule 2026-12-10), the armor, the 12 sec and 2 min; the chill's -20%
    for 8 sec, no mechanic, no dispel type, damage class NONE;
  - payouts never proc, the lockout has NO_IMMUNITIES, the tooltips show every number, the lints pass.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_tank_trinket_effects.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import potency  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.dsl.items import SpellTrigger  # noqa: E402

ITEMS_DIR = TOOL_ROOT / "source" / "items"
MODULE_SRC = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
HEADER = MODULE_SRC / "TankTrinkets" / "TankTrinketsLogic.h"
SCRIPT = MODULE_SRC / "TankTrinkets" / "tank_trinkets.cpp"
LOADER = MODULE_SRC / "dungeon_bosses_loader.cpp"

BELL, SAVED, RINGING_EARS = 214248, 214249, 214250
SCALES, BURN = 206812, 206813
HAND, CHILL = 212026, 212027
ALL = {BELL, SAVED, RINGING_EARS, SCALES, BURN, HAND, CHILL}

# effects file -> (its reservation, the spells this stage added to it)
FILES = {
    "gnomeregan_effects.py": ("gnomeregan_items", {BELL, SAVED, RINGING_EARS}),
    "blackrock_spire_effects.py": ("blackrock_spire_items", {SCALES, BURN}),
    "scarlet_monastery_effects.py": ("scarlet_monastery_items", {HAND, CHILL}),
}
# spell -> (trigger on its item, scale, item key)
ITEM_SPELLS = {
    BELL: (SpellTrigger.ON_EQUIP, "budget", "gnomer_ringside_bell"),
    SCALES: (SpellTrigger.USE, "budget", "brs_heart_of_the_scale"),
    HAND: (SpellTrigger.USE, None, "sm_deadmans_hand"),
}
SCRIPTS = {BELL: "spell_gnomer_item_ringside_bell"}
HEADER_IDS = {"SPELL_RINGSIDE_BELL": BELL, "SPELL_SAVED_BY_THE_BELL": SAVED, "SPELL_RINGING_EARS": RINGING_EARS}

TAKEN_DAMAGE = 0x00100000
MELEE_TAKEN = 0x28              # TAKEN_MELEE_AUTO_ATTACK | TAKEN_SPELL_MELEE_DMG_CLASS
STRUCK = 0x403                  # PROC_HIT_NORMAL | PROC_HIT_CRITICAL | PROC_HIT_ABSORB
TRIGGERED_CAN_PROC = 0x2
SUPPRESS_CASTER_PROCS = 0x00010000
PASSIVE = 0x40
NO_IMMUNITIES = 0x20000000
AURA_IS_DEBUFF = 0x04000000
APPLY_AURA = 6
SCHOOL_DAMAGE = 2
AURA_DUMMY = 4
PROC_TRIGGER_SPELL = 42
SCHOOL_ABSORB = 69
MOD_RESISTANCE = 22
MOD_MELEE_HASTE = 138


def _load(path: Path):
    return registry.load_class_file(path, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
                                    existing_creature_rows=id_blocks._AnyRows(),
                                    creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
                                    creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class TankTrinketEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.regs = {name: _load(ITEMS_DIR / name) for name in FILES}
        cls.spells, cls.procs, cls.bound, cls.bonus = {}, {}, set(), set()
        for reg in cls.regs.values():
            cls.spells.update({int(e["id"]): e for e in reg.spells})
            cls.procs.update({int(r["SpellId"]): r for r in reg.spell_procs})
            cls.bound |= {(int(r["spell_id"]), r["ScriptName"]) for r in reg.spell_script_names}
            cls.bonus |= {int(r["entry"]) for r in reg.spell_bonus_data}
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id)["Description_Lang_enUS"]

    def _effect(self, spell_id: int, index: int) -> dict:
        return self.spells[spell_id][f"effect{index}"]

    def _declared(self, spell_id: int, index: int = 0):
        return self.spells[spell_id]["_spell"].effects[index]

    def _proc(self, spell_id: int) -> tuple:
        row = self.procs[spell_id]
        return (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["AttributesMask"],
                row["Chance"], row["Cooldown"], row["Charges"], row["ProcsPerMinute"])

    # --- ids and bindings ----------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservations(self):
        for name, (reservation, ids) in FILES.items():
            declared = {int(e["id"]) for e in self.regs[name].spells}
            self.assertTrue(ids <= declared, name)
            self.assertEqual(id_blocks.out_of_reservation(reservation, {"spell": sorted(ids)}), [], name)

    def test_the_cpp_header_names_the_bells_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, HEADER_IDS)

    def test_every_binding_is_a_registered_script(self):
        ours = {(i, n) for i, n in self.bound if i in ALL}
        self.assertEqual(ours, set(SCRIPTS.items()))     # Heart of the Scale and Deadman's Hand: pure data
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        self.assertEqual(registered, set(SCRIPTS.values()))
        self.assertIn("void AddSC_tank_trinkets()", self.source)
        loader = LOADER.read_text()
        self.assertIn("void AddSC_tank_trinkets();", loader)
        self.assertIn("    AddSC_tank_trinkets();", loader)

    def test_items_carry_their_spell(self):
        from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: PLC0415

        reg = _load_items_registry()
        carriers = {}
        decls = {}
        for entry in reg.item_declarations:
            decls[entry["id"]] = entry["_decl"]
            for item_spell in entry["_decl"].spells or ():
                if item_spell.spell_id in ITEM_SPELLS:
                    carriers.setdefault(item_spell.spell_id, []).append((entry["id"], item_spell))
        self.assertEqual(set(carriers), set(ITEM_SPELLS))
        for spell_id, (trigger, scale, key) in ITEM_SPELLS.items():
            self.assertEqual(len(carriers[spell_id]), 1, spell_id)
            carrier, item_spell = carriers[spell_id][0]
            self.assertEqual(carrier, key)
            self.assertEqual((item_spell.trigger, item_spell.scale), (trigger, scale), key)
            self.assertEqual(item_spell.cooldown, -1, key)      # the spell's own cooldown
            self.assertEqual(len(decls[key].spells), 1, key)
            self.assertFalse(decls[key].keep_spells, key)       # the stock 17275 and 27867 are gone

    # --- the proc rows -------------------------------------------------------------------------------------------

    def test_proc_rows(self):
        self.assertEqual(self._proc(BELL), (TAKEN_DAMAGE, 0, 0, 0, TRIGGERED_CAN_PROC, 100.0, 0, 0, 0))
        self.assertEqual(self._proc(SCALES), (MELEE_TAKEN, 0x7, 0, STRUCK, 0, 100.0, 0, 0, 0))
        self.assertEqual(self._proc(HAND), (MELEE_TAKEN, 0x7, 0, STRUCK, 0, 100.0, 0, 0, 0))
        self.assertEqual(set(self.procs) & ALL, {BELL, SCALES, HAND})

    def test_lints_on_the_declarations(self):
        from lib import lint  # noqa: PLC0415

        for name, reg in self.regs.items():
            entries = list(reg.spells)
            self.assertEqual(lint.check_spell_proc_rows(list(reg.spell_procs), {}, allow={}), [], name)
            self.assertEqual(lint.check_zero_range_unit_target(entries), [], name)
            self.assertEqual(lint.check_range_on_nonself_helpers(entries), [], name)
            self.assertEqual(lint.check_potency_defense_type(entries, set()), [], name)

    # --- the numbers ---------------------------------------------------------------------------------------------

    def test_ringside_bell(self):
        bell = self._effect(BELL, 1)
        self.assertEqual((bell["type"], bell["apply_aura"], bell["base_points"] + 1), (APPLY_AURA, AURA_DUMMY, 35))
        self.assertTrue(int(self.spells[BELL]["attributes"]) & PASSIVE)
        shield = self._effect(SAVED, 1)
        self.assertEqual((shield["apply_aura"], shield["misc_value"]), (SCHOOL_ABSORB, 127))
        declared = self._declared(SAVED)
        self.assertEqual((declared.base_potency, declared.sp_potency, declared.ap_potency), (100.0, 0.0, 0.0))
        self.assertTrue(declared.rebase_exempt)
        self.assertEqual(self.spells[SAVED]["duration_ms"], 10000)
        self.assertEqual(self.spells[RINGING_EARS]["duration_ms"], 60000)
        # the lockout: no immunity refuses or purges it, and the wearer cannot cancel it (healer review finding 3)
        self.assertEqual(int(self.spells[RINGING_EARS]["attributes"]) & (NO_IMMUNITIES | AURA_IS_DEBUFF),
                         NO_IMMUNITIES | AURA_IS_DEBUFF)
        # one lockout for every tier: no text names its id, so no tier copies it
        for spell_id in (BELL, SAVED):
            self.assertNotIn(str(RINGING_EARS), self._description(spell_id))
        self.assertIn("below $s1% health", self._description(BELL))
        self.assertIn("once every 60 sec", self._description(BELL))
        script = self.source.split("class spell_gnomer_item_ringside_bell ", 1)[1].split("\n};\n", 1)[0]
        self.assertIn("ItemSpellCopies::Resolve(GetSpellInfo()->Id, SPELL_SAVED_BY_THE_BELL)", script)
        self.assertIn("PreventDefaultAction();", script)

    def test_heart_of_the_scale(self):
        scales = self.spells[SCALES]
        self.assertEqual((scales["cooldown_ms"], scales["duration_ms"]), (120000, 12000))
        self.assertFalse(int(scales.get("attributes") or 0) & PASSIVE)
        self.assertEqual((self._effect(SCALES, 1)["apply_aura"], self._declared(SCALES).trigger_spell),
                         (PROC_TRIGGER_SPELL, BURN))
        armor = self._effect(SCALES, 2)
        self.assertEqual((armor["apply_aura"], armor["misc_value"], armor["base_points"] + 1), (MOD_RESISTANCE, 1, 1000))
        burn = self._effect(BURN, 1)
        self.assertEqual(burn["type"], SCHOOL_DAMAGE)
        # user rule 2026-12-10: base potency only, so the fire damage is a flat number per item level tier
        declared = self._declared(BURN)
        self.assertEqual((declared.base_potency, declared.sp_potency, declared.ap_potency), (40.0, 0.0, 0.0))
        self.assertTrue(declared.rebase_exempt)
        self.assertEqual(self._raw(BURN)["EffectBonusMultiplier_1"], 0.0)   # no spell power coefficient
        self.assertNotIn(BURN, self.bonus)                                   # no spell_bonus_data row (no AP)
        self.assertEqual(int(self._raw(BURN)["DefenseType"]), 1)             # done-% mods and crit apply
        # 40 base potency is 107 on average at level 60, rebase exempt (a = 1), direct: the baked minimum is / 1.05
        resolved = potency.PotencyEffect(base_potency=40.0, kind=potency.KIND_DIRECT, rebase_exempt=True)
        self.assertAlmostEqual(potency.resolve(resolved, spell_level=1).level60_value * potency.DIRECT_MIN_DIVISOR,
                               107.0, places=6)

    def test_deadmans_hand(self):
        hand = self.spells[HAND]
        self.assertEqual((hand["cooldown_ms"], hand["duration_ms"]), (120000, 10000))
        self.assertFalse(int(hand.get("attributes") or 0) & PASSIVE)
        self.assertEqual((self._effect(HAND, 1)["apply_aura"], self._declared(HAND).trigger_spell),
                         (PROC_TRIGGER_SPELL, CHILL))
        chill = self._effect(CHILL, 1)
        self.assertEqual((chill["apply_aura"], chill["base_points"] + 1, chill["mechanic"]), (MOD_MELEE_HASTE, -20, 0))
        self.assertEqual(self.spells[CHILL]["duration_ms"], 8000)
        # it must work on bosses: no mechanic, no dispel type, damage class NONE (never misses)
        self.assertEqual(int(self.spells[CHILL].get("dispel") or 0), 0)
        self.assertEqual(int(self._raw(CHILL).get("DefenseType", 0)), 0)
        self.assertIn("20% slower", self._description(HAND).replace("$212027s1%", "20% slower"))

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_payouts_never_proc(self):
        # every spell the effects cast or apply carries SUPPRESS_CASTER_PROCS: all but the bell's Equip aura
        for spell_id in ALL - {BELL}:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)

    def test_tooltips(self):
        for spell_id in ALL:
            raw = self._raw(spell_id)
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
            self.assertNotIn("colour", raw["Description_Lang_enUS"].lower(), spell_id)
        for spell_id in (SCALES, HAND):                                                 # Uses: off the GCD
            self.assertEqual((self._raw(spell_id)["StartRecoveryTime"], self._raw(spell_id)["StartRecoveryCategory"]),
                             (0, 0), spell_id)
        self.assertIn("strike you in melee", self._description(SCALES))
        self.assertIn("$s2", self._description(SCALES))
        self.assertIn("strike you in melee", self._description(HAND))


if __name__ == "__main__":
    unittest.main()
