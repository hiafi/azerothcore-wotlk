"""
The healer trinket effects (healer trinket effects stage 1, 2026-12-09; .agents/plans/healer-trinket-effects/, user
pick A for all four): Shard of the Blood Filled Orb (source/items/ragefire_chasm_effects.py), Undying Ember
(blackrock_depths_effects.py), Whitemane's Vigil Candle (scarlet_monastery_effects.py) and Martyr's Reliquary
(zul_farrak_effects.py), scripted in modules/mod-dungeon-bosses src/HealerTrinkets/healer_trinkets.cpp (ids mirrored
in HealerTrinketsLogic.h).

Checks:
  - the ids sit in their dungeons' `<dungeon>_items` reservations; the C++ header names the same ids; every
    scripted_by() name is a script healer_trinkets.cpp registers, and the loader calls it;
  - each effect's item carries it with the right trigger and scale;
  - the proc rows: "your helpful spells" (landed positive magic and none class casts, heal and no-heal types, the hit
    phase), the chances, internal cooldowns and charges; the ember's taken-damage row counts triggered hits;
  - the numbers: the haste rating, the ember's threshold and the lockout, the heals' potency, the Reliquary's 30% for 3
    spells and 10% health, the cooldowns, off the GCD;
  - payouts never proc, the tooltips say "helpful spells" and show every number, the spell_proc lint passes.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_healer_trinket_effects.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.dsl.items import SpellTrigger  # noqa: E402

ITEMS_DIR = TOOL_ROOT / "source" / "items"
MODULE_SRC = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
HEADER = MODULE_SRC / "HealerTrinkets" / "HealerTrinketsLogic.h"
SCRIPT = MODULE_SRC / "HealerTrinkets" / "healer_trinkets.cpp"
LOADER = MODULE_SRC / "dungeon_bosses_loader.cpp"

SHARD, QUICKENING = 213508, 213509
EMBER, SMOLDERING, REBIRTH, BURNT_OUT = 206854, 206855, 206856, 206857
VIGIL, MERCY = 212024, 212025
RELIQUARY = 213809

# effects file -> (its reservation, the spells this stage added to it)
FILES = {
    "ragefire_chasm_effects.py": ("ragefire_chasm_items", {SHARD, QUICKENING}),
    "blackrock_depths_effects.py": ("blackrock_depths_items", {EMBER, SMOLDERING, REBIRTH, BURNT_OUT}),
    "scarlet_monastery_effects.py": ("scarlet_monastery_items", {VIGIL, MERCY}),
    "zul_farrak_effects.py": ("zul_farrak_items", {RELIQUARY}),
}
# spell -> (trigger on its item, scale, item key)
ITEM_SPELLS = {
    SHARD: (SpellTrigger.ON_EQUIP, "budget", "rfc_shard_of_the_blood_filled_orb"),
    EMBER: (SpellTrigger.ON_EQUIP, "budget", "brd_undying_ember"),
    VIGIL: (SpellTrigger.USE, "budget", "sm_whitemanes_vigil_candle"),
    RELIQUARY: (SpellTrigger.USE, None, "zf_martyrs_reliquary"),
}
SCRIPTS = {
    SHARD: "spell_rfc_item_shard_of_the_blood_filled_orb",
    EMBER: "spell_brd_item_undying_ember",
    SMOLDERING: "spell_brd_item_smoldering_ember",
    VIGIL: "spell_sm_item_whitemanes_vigil",
    RELIQUARY: "spell_zf_item_martyrs_reliquary",
}
HEADER_IDS = {
    "SPELL_SHARD_OF_THE_BLOOD_FILLED_ORB": SHARD, "SPELL_ORBS_QUICKENING": QUICKENING,
    "SPELL_UNDYING_EMBER": EMBER, "SPELL_SMOLDERING_EMBER": SMOLDERING, "SPELL_EMBERS_REBIRTH": REBIRTH,
    "SPELL_BURNT_OUT": BURNT_OUT, "SPELL_WHITEMANES_VIGIL": VIGIL, "SPELL_VIGILS_MERCY": MERCY,
    "SPELL_MARTYRS_RELIQUARY": RELIQUARY,
}

HELPFUL_FLAGS = 0x4400          # DONE_SPELL_MAGIC_DMG_CLASS_POS | DONE_SPELL_NONE_DMG_CLASS_POS
HELPFUL_TYPES = 0x6             # HEAL | NO_DMG_HEAL
TAKEN_DAMAGE = 0x00100000
TRIGGERED_CAN_PROC = 0x2
SUPPRESS_CASTER_PROCS = 0x00010000
PASSIVE = 0x40
NO_IMMUNITIES = 0x20000000
AURA_IS_DEBUFF = 0x04000000
HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)
APPLY_AURA = 6
HEAL = 10
DUMMY_EFFECT = 3
AURA_DUMMY = 4
SCHOOL_ABSORB = 69
MOD_HEALING_DONE_PERCENT = 136
PROC_TRIGGER_SPELL = 42
MOD_RATING = 189


def _load(path: Path):
    return registry.load_class_file(path, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
                                    existing_creature_rows=id_blocks._AnyRows(),
                                    creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
                                    creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class HealerTrinketEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.regs = {name: _load(ITEMS_DIR / name) for name in FILES}
        cls.spells, cls.procs, cls.bound = {}, {}, set()
        for reg in cls.regs.values():
            cls.spells.update({int(e["id"]): e for e in reg.spells})
            cls.procs.update({int(r["SpellId"]): r for r in reg.spell_procs})
            cls.bound |= {(int(r["spell_id"]), r["ScriptName"]) for r in reg.spell_script_names}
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

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, HEADER_IDS)

    def test_every_binding_is_a_registered_script(self):
        ours = {(i, n) for i, n in self.bound if i in HEADER_IDS.values()}
        self.assertEqual(ours, set(SCRIPTS.items()))
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        registered |= set(re.findall(r"RegisterSpellAndAuraScriptPair\((\w+),", self.source))
        self.assertEqual(registered, set(SCRIPTS.values()))
        self.assertIn("void AddSC_healer_trinkets()", self.source)
        loader = LOADER.read_text()
        self.assertIn("void AddSC_healer_trinkets();", loader)
        self.assertIn("    AddSC_healer_trinkets();", loader)

    def test_items_carry_their_spell(self):
        from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: PLC0415

        reg = _load_items_registry()
        carriers = {}
        for entry in reg.item_declarations:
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

    # --- the proc rows -------------------------------------------------------------------------------------------

    def test_proc_rows(self):
        self.assertEqual(self._proc(SHARD), (HELPFUL_FLAGS, HELPFUL_TYPES, 0x2, 0x3, 0, 15.0, 40000, 0, 0))
        self.assertEqual(self._proc(EMBER), (HELPFUL_FLAGS, HELPFUL_TYPES, 0x2, 0x3, 0, 100.0, 0, 0, 0))
        self.assertEqual(self._proc(SMOLDERING), (TAKEN_DAMAGE, 0, 0, 0, TRIGGERED_CAN_PROC, 100.0, 0, 1, 0))
        self.assertEqual(self._proc(RELIQUARY), (HELPFUL_FLAGS, HELPFUL_TYPES, 0x2, 0x3, 0, 100.0, 0, 3, 0))
        self.assertEqual(set(self.procs) & set(HEADER_IDS.values()), {SHARD, EMBER, SMOLDERING, RELIQUARY})

    def test_lints_on_the_declarations(self):
        from lib import lint  # noqa: PLC0415

        for name, reg in self.regs.items():
            entries = list(reg.spells)
            self.assertEqual(lint.check_spell_proc_rows(list(reg.spell_procs), {}, allow={}), [], name)
            self.assertEqual(lint.check_zero_range_unit_target(entries), [], name)
            self.assertEqual(lint.check_range_on_nonself_helpers(entries), [], name)
            self.assertEqual(lint.check_potency_defense_type(entries, set()), [], name)

    # --- the numbers ---------------------------------------------------------------------------------------------

    def test_shard(self):
        self.assertEqual((self._effect(SHARD, 1)["type"], self._effect(SHARD, 1)["apply_aura"]),
                         (APPLY_AURA, PROC_TRIGGER_SPELL))
        self.assertEqual(self._declared(SHARD).trigger_spell, QUICKENING)
        buff = self._effect(QUICKENING, 1)
        self.assertEqual((buff["apply_aura"], buff["misc_value"], buff["base_points"] + 1),
                         (MOD_RATING, HASTE_RATING_MASK, 60))
        self.assertEqual(self.spells[QUICKENING]["duration_ms"], 10000)

    def test_ember(self):
        self.assertEqual(self._declared(EMBER).trigger_spell, SMOLDERING)
        ember = self._effect(SMOLDERING, 1)
        self.assertEqual((ember["apply_aura"], ember["base_points"] + 1), (AURA_DUMMY, 30))   # below 30% health
        self.assertEqual(self.spells[SMOLDERING]["duration_ms"], 10000)
        self.assertGreaterEqual(self.spells[SMOLDERING]["range_yards"], 40.0)
        self.assertEqual(self._effect(REBIRTH, 1)["type"], HEAL)
        self.assertEqual(self._declared(REBIRTH).sp_potency, 150.0)     # user decision 2026-12-09 (doubled)
        self.assertEqual(self.spells[BURNT_OUT]["duration_ms"], 30000)
        # review finding 3: no immunity refuses or purges the lockout, and the wearer cannot cancel it
        self.assertEqual(int(self.spells[BURNT_OUT]["attributes"]) & (NO_IMMUNITIES | AURA_IS_DEBUFF),
                         NO_IMMUNITIES | AURA_IS_DEBUFF)
        self.assertIn("30 sec", self._description(EMBER))

    def test_vigil(self):
        absorb = self._effect(VIGIL, 1)
        self.assertEqual((absorb["apply_aura"], absorb["misc_value"]), (SCHOOL_ABSORB, 127))
        self.assertEqual((self.spells[VIGIL]["cooldown_ms"], self.spells[VIGIL]["duration_ms"]), (180000, 10000))
        self.assertEqual(self.spells[VIGIL]["range_yards"], 40.0)
        self.assertEqual(self._effect(MERCY, 1)["type"], HEAL)
        self.assertEqual(self._declared(MERCY).sp_potency, 98.0)        # about 2,000 at 66 (user decision)
        self.assertIn("leaves them at 1 health instead", self._description(VIGIL))
        # only the lethal part, after the other absorbs; the heal waits for the blow (user decision, review 1)
        script = self.source.split("class spell_sm_item_whitemanes_vigil ", 1)[1].split("\n};\n", 1)[0]
        self.assertIn("VigilAbsorb(dmgInfo.GetDamage(), OtherAbsorbs(", script)
        self.assertIn("m_Events.AddEventAtOffset", script)

    def test_reliquary(self):
        bonus, cost = self._effect(RELIQUARY, 1), self._effect(RELIQUARY, 2)
        self.assertEqual((bonus["apply_aura"], bonus["base_points"] + 1), (MOD_HEALING_DONE_PERCENT, 30))
        self.assertEqual((cost["type"], cost["base_points"] + 1), (DUMMY_EFFECT, 10))
        self.assertEqual((self.spells[RELIQUARY]["cooldown_ms"], self.spells[RELIQUARY]["duration_ms"]),
                         (120000, 15000))
        self.assertIn("next 3 helpful spells", self._description(RELIQUARY))

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_payouts_never_proc(self):
        # every spell the effects cast or apply (all but the two Equip auras) carries SUPPRESS_CASTER_PROCS
        payouts = set(HEADER_IDS.values()) - {SHARD, EMBER}
        self.assertEqual(payouts, {QUICKENING, SMOLDERING, REBIRTH, BURNT_OUT, VIGIL, MERCY, RELIQUARY})
        for spell_id in payouts:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)

    def test_helpful_spells_leave_out_self_only_spells(self):
        # user decision 2026-12-09, option B: one predicate (IsSelfOnlySpell) in the helpful rule every proc uses
        self.assertIn("constexpr bool IsSelfOnlySpell(", self.header)
        self.assertIn("!cast.selfOnlySpell", self.header)
        self.assertIn("cast.selfOnlySpell = !spellInfo || SelfOnly(spellInfo);", self.source)
        for name in ("spell_rfc_item_shard_of_the_blood_filled_orb", "spell_brd_item_undying_ember",
                     "spell_zf_item_martyrs_reliquary_aura"):
            script = self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]
            self.assertIn("HelpfulOf(", script, name)

    def test_tooltips(self):
        for spell_id in HEADER_IDS.values():
            raw = self._raw(spell_id)
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
            self.assertNotIn("colour", raw["Description_Lang_enUS"].lower(), spell_id)
        for spell_id in (SHARD, EMBER, RELIQUARY):
            self.assertIn("helpful spells", self._description(spell_id), spell_id)
        for spell_id in (SHARD, EMBER):
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
        for spell_id in (VIGIL, RELIQUARY):                                             # Uses: off the GCD
            self.assertEqual((self._raw(spell_id)["StartRecoveryTime"], self._raw(spell_id)["StartRecoveryCategory"]),
                             (0, 0), spell_id)
        for spell_id in (REBIRTH, MERCY):
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), 1, spell_id)    # potency is live


if __name__ == "__main__":
    unittest.main()
