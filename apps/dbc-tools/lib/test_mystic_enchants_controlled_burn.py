"""
Classless enchants W1, Controlled Burn: the spells `source/world/mystic_enchants_controlled_burn.py` declares and the
definition `lib/mystic_enchants_w1/controlled_burn.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import lint, source  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w1 import controlled_burn as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_controlled_burn.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantControlledBurn.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_controlled_burn.cpp"
UNIT = REPO_ROOT / "src/server/game/Entities/Unit/Unit.cpp"
DESTRUCTION = REPO_ROOT / "src/server/scripts/Spells/spell_warlock_destruction.cpp"
FIRST, LAST = 226520, 226539

ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000


def header_value(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(0x[0-9A-Fa-f]+|\d+)", HEADER.read_text())
    assert match, name
    return int(match.group(1), 0)


class ControlledBurnTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.procs = {row["SpellId"]: row for row in cls.reg.spell_procs}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (17, FIRST, 79215))
        self.assertEqual(P.SPELL_CONTROLLED_BURN_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_names_the_same_ids_and_numbers(self):
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                self.assertEqual(header_value(name), value, name)
        self.assertEqual(header_value("MAX_STACKS"), P.MAX_STACKS)
        self.assertEqual(header_value("FIRE_TAKEN_PCT_PER_STACK"), P.FIRE_TAKEN_PCT_PER_STACK)
        for spell_id in P.STACK_BUILDERS + (P.IMMOLATE, P.CONFLAGRATE):
            self.assertRegex(HEADER.read_text(), rf"= {spell_id},")

    def test_the_clause_constants_follow_the_definition(self):
        (enchant,) = P.ENCHANTS
        auras = [clause.aura for clause in enchant.clauses]
        self.assertEqual(auras, [P.SPELL_CONTROLLED_BURN_DURATION_AURA, P.SPELL_CONTROLLED_BURN_STACK_AURA, 0,
                                 P.SPELL_CONTROLLED_BURN_HOT_STREAK_AURA])
        for index, name in enumerate(("CLAUSE_IMMOLATE_DURATION", "CLAUSE_FIRE_TAKEN", "CLAUSE_SAVE",
                                      "CLAUSE_HOT_STREAK"), start=1):
            self.assertEqual(header_value(name), index, name)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        requires = [clause.requires for clause in enchant.clauses]
        self.assertEqual(requires, [
            T.all_of(348),
            T.all_of(T.any_of(50796, 29722, 5676, 2948)),
            T.all_of(50796, 348),
            T.all_of(17962, 44445),
        ])
        for clause in enchant.clauses:
            self.assertNotIn("Requires", clause.text)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})
        self.assertEqual(self.scripts, {
            (P.SPELL_CONTROLLED_BURN_STACK_AURA, "spell_custom_controlled_burn_builder"),
            (P.SPELL_CONTROLLED_BURN_HOT_STREAK_AURA, "spell_custom_controlled_burn_hot_streak"),
            (P.CHAOS_BOLT, "spell_custom_controlled_burn_chaos_bolt"),
        })

    def test_the_core_hooks_are_there(self):
        self.assertIn("MysticEnchants::ControlledBurn::ApplyFireTaken(this, caster, spellProto, TakenTotalMod);",
                      UNIT.read_text())
        self.assertIn("MysticEnchants::ControlledBurn::UseSave(caster, target)", DESTRUCTION.read_text())

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_immolate_lasts_three_seconds_longer(self):
        aura = self.spells[P.SPELL_CONTROLLED_BURN_DURATION_AURA]
        effect = aura["effect1"]
        # ADD_FLAT_MODIFIER (107), SPELLMOD_DURATION (1), +3000 ms, scoped to Immolate's bit in the Warlock family.
        self.assertEqual((effect["apply_aura"], effect["misc_value"], effect["base_points"] + effect["die_sides"]),
                         (107, 1, 3000))
        raw = aura["raw_overrides"]
        self.assertEqual((raw["SpellClassSet"], raw["EffectSpellClassMaskA_1"]), (5, 0x4))
        self.assertEqual(raw.get("EffectSpellClassMaskB_1", 0), 0)
        self.assertEqual(raw.get("EffectSpellClassMaskC_1", 0), 0)

    def test_the_builders_row(self):
        row = self.procs[P.SPELL_CONTROLLED_BURN_STACK_AURA]
        # Family 0 (Scorch is a Mage spell), Fire school, direct magic damage, phase HIT; triggered casts stay out.
        self.assertEqual((row["SpellFamilyName"], row["SchoolMask"], row["ProcFlags"], row["SpellTypeMask"],
                          row["SpellPhaseMask"], row["AttributesMask"], row["Chance"]), (0, 4, 0x10000, 1, 2, 0, 100))

    def test_the_hot_streak_row(self):
        row = self.procs[P.SPELL_CONTROLLED_BURN_HOT_STREAK_AURA]
        # Conflagrate's bit only; its direct hit (0x10000), not its DoT ticks (0x40000); crit or not (HitMask 0).
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (5, 0, 0x800000, 0))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]),
                         (0x10000, 1, 2, 0))

    def test_the_target_debuffs_are_per_caster(self):
        for spell_id, stacks in ((P.SPELL_CONTROLLED_BURN_STACK, 5), (P.SPELL_CONTROLLED_BURN_SAVE, None)):
            debuff = self.spells[spell_id]
            raw = debuff["raw_overrides"]
            self.assertFalse(debuff["attributes"] & ATTR0_PASSIVE, spell_id)
            self.assertTrue(raw["AttributesEx3"] & 0x80, spell_id)     # one debuff per caster in this fork
            self.assertEqual(raw.get("CumulativeAura"), stacks, spell_id)
            self.assertGreater(debuff["range_yards"], 100, spell_id)
            self.assertIn(spell_id, self.unsaved)
        effect = self.spells[P.SPELL_CONTROLLED_BURN_STACK]["effect1"]
        self.assertEqual(effect["base_points"] + effect["die_sides"], P.FIRE_TAKEN_PCT_PER_STACK)
        self.assertEqual(self.spells[P.SPELL_CONTROLLED_BURN_STACK]["duration_ms"], P.STACK_DURATION_S * 1000)

    def test_the_icons_are_not_ice_lance(self):
        for spell in self.spells.values():
            self.assertNotEqual(spell["spell_icon_id"], 186, spell["id"])


if __name__ == "__main__":
    unittest.main()
