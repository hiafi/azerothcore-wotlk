"""
Classless enchants W10, Champion of Justice: the spells `source/world/mystic_enchants_champion_of_justice.py` declares
and the definition `lib/mystic_enchants_w10/champion_of_justice.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w10 import champion_of_justice as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_champion_of_justice.py"
HEADER = TOOL_ROOT.parents[1] / "src/server/game/Entities/Player/EnchantChampionOfJustice.h"
PALADIN = TOOL_ROOT / "source" / "classes" / "paladin"
FIRST, LAST = 228220, 228239


class AnyTrainer:
    """Lets the paladin package load without the trainer tables: only its spell rows are read here."""
    existing_trainer_spells: dict = {}

    def trainer_problems(self, trainer_id: int) -> list[str]:
        return []


class AnySet(set):
    """Accepts every stock spell group: only the spell rows are read here."""
    def __contains__(self, item) -> bool:
        return True


class ChampionOfJusticeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (95, FIRST, 79308))
        self.assertEqual(P.SPELL_CHAMPION_OF_JUSTICE_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 10)))

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_header_has_the_ids_and_numbers(self):
        header = HEADER.read_text(encoding="utf-8")
        names = [n for n in vars(P) if n.startswith("SPELL_")]
        self.assertEqual(len(names), 10)
        for name in names:
            self.assertRegex(header, rf"{name}\s*=\s*{getattr(P, name)},", name)
        self.assertRegex(header, rf"SPELL_CRUSADER_STRIKE\s*=\s*{P.CRUSADER_STRIKE},")
        for name in ("CLAUSE_CONVERSION", "CLAUSE_DIVINE_JUSTICE", "CLAUSE_CRUSADERS_JUSTICE"):
            self.assertRegex(header, rf"{name}\s*=\s*{getattr(P, name)},", name)
        ticks = P.DIVINE_JUSTICE_DURATION_S // P.DIVINE_JUSTICE_TICK_S
        for line in (f"DIVINE_JUSTICE_ALLIES = {P.DIVINE_JUSTICE_ALLIES};",
                     f"DIVINE_JUSTICE_RANGE = {P.DIVINE_JUSTICE_RANGE}.0f;", f"DIVINE_JUSTICE_TICKS = {ticks};",
                     f"BOND_HEAL_PCT = {P.BOND_HEAL_PCT};", f"BOND_HEAL_RANGE = {P.BOND_HEAL_RANGE}.0f;"):
            self.assertIn(line, header)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        conversion, storm, justice = enchant.clauses
        self.assertEqual(conversion.requires, ((P.SPIRIT_FOCUS,),))
        self.assertEqual(conversion.aura, P.SPELL_JUSTICE_CONVERSION)
        self.assertEqual([[n.value for n in g] for g in storm.requires], [[P.DIVINE_STORM]])
        self.assertEqual([[n.value for n in g] for g in justice.requires], [[P.CRUSADER_STRIKE]])
        self.assertEqual({(a.spell, a.original, a.taught) for a in P.ADDED_SPELLS},
                         {(P.SPELL_CRUSADERS_JUSTICE, 0, True),
                          (P.SPELL_CRUSADERS_JUSTICE_STRIKE, P.CRUSADER_STRIKE, False)})

    def test_the_conversion(self):
        effect = self.spells[P.SPELL_JUSTICE_CONVERSION]["effect1"]
        self.assertEqual((effect["apply_aura"], effect["base_points"] + 1, effect["misc_value"]), (238, 50, 127))

    def test_the_strike_has_crusader_strikes_frame(self):
        paladin = {s["id"]: s for s in registry.load_class_package(
            PALADIN, ids_cfg=IDS, trainer_index=AnyTrainer(), existing_group_ids=AnySet()).spells}
        original, strike = paladin[P.CRUSADER_STRIKE], self.spells[P.SPELL_CRUSADERS_JUSTICE_STRIKE]
        for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "DefenseType",
                       "PreventionType", "EquippedItemClass", "EquippedItemSubclass", "AttributesEx",
                       "AttributesEx6", "SpellVisualID_1"):
            self.assertEqual(self.raw(strike["id"], column), original["raw_overrides"].get(column, 0), column)
        for column in ("school", "attributes"):
            self.assertEqual(strike[column], original[column], column)
        for effect in ("effect1", "effect2"):
            self.assertEqual(strike[effect]["type"], original[effect]["type"], effect)
        # A triggered cast that seals and talents still answer, with no cost, cooldown or global cooldown of its own.
        self.assertEqual(self.raw(strike["id"], "AttributesEx3"), 0x200)
        self.assertEqual((strike["mana_cost_pct"], strike["cooldown_ms"], self.raw(strike["id"], "StartRecoveryTime")),
                         (0, 0, 0))

    def test_the_button_is_no_strike(self):
        button = self.spells[P.SPELL_CRUSADERS_JUSTICE]
        for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "DefenseType"):
            self.assertEqual(self.raw(button["id"], column), 0, column)
        self.assertEqual(self.raw(button["id"], "CasterAuraSpell"), P.SPELL_JUSTICE)
        self.assertEqual(self.raw(button["id"], "StartRecoveryTime"), 1500)
        self.assertEqual((button["mana_cost_pct"], button["cooldown_ms"]), (5, 0))
        self.assertEqual(tuple(button["range_yards"]), (5.0, 30.0))
        self.assertEqual(button["effect1"]["implicit_target_a"], 25)

    def test_justice_and_the_bond(self):
        justice, bond = self.spells[P.SPELL_JUSTICE], self.spells[P.SPELL_CRUSADERS_BOND]
        self.assertEqual((self.raw(justice["id"], "CumulativeAura"), justice["duration_ms"]), (3, 15000))
        # A dummy with no family, so neither Beacon's scan (periodic trigger) nor its family bit finds it.
        self.assertEqual((bond["effect1"]["apply_aura"], bond["duration_ms"]), (4, 30000))
        self.assertEqual((self.raw(bond["id"], "SpellClassSet"), self.raw(bond["id"], "AttributesEx5")), (0, 0x20))

    def test_the_heals_are_no_paladin_spells(self):
        for spell_id, potency in ((P.SPELL_CRUSADERS_JUSTICE_HEAL, 60), (P.SPELL_DIVINE_JUSTICE_AMOUNT, 20)):
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0)
            self.assertEqual(self.spells[spell_id]["effect1"]["_potency"]["total_potency"], potency)

    def test_the_scripts(self):
        bound = {(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names}
        for pair in ((P.SPELL_CHAMPION_OF_JUSTICE_AURA, "spell_custom_champion_of_justice"),
                     (P.SPELL_CRUSADERS_JUSTICE, "spell_custom_crusaders_justice"),
                     (P.SPELL_CRUSADERS_JUSTICE_STRIKE, "spell_pal_seal_builder"),
                     (P.SPELL_CRUSADERS_JUSTICE_STRIKE, "spell_pal_crusader_strike_ret"),
                     (P.SPELL_CRUSADERS_JUSTICE_STRIKE, "spell_custom_one_with_the_light_strike"),
                     (P.SPELL_CRUSADERS_JUSTICE_STRIKE, "spell_custom_crusaders_justice_strike"),
                     (P.CRUSADER_STRIKE, "spell_custom_champion_of_justice_builder"),
                     (P.DIVINE_STORM, "spell_custom_champion_of_justice_divine_storm")):
            self.assertIn(pair, bound)
        self.assertEqual(self.reg.spell_procs, [])


if __name__ == "__main__":
    unittest.main()
