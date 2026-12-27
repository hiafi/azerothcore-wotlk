"""
Classless enchants W4, Fury of the Titans: the spells `source/world/mystic_enchants_fury_of_the_titans.py` declares and
the definition `lib/mystic_enchants_w4/fury_of_the_titans.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w4 import fury_of_the_titans as P  # noqa: E402
from lib import hero_abilities  # noqa: E402

HEADER = TOOL_ROOT.parents[1] / "src" / "server" / "game" / "Entities" / "Player" / "EnchantFuryOfTheTitans.h"
FAMILY_WARRIOR = 4
ATTR1_FINISHING_MOVE_DAMAGE = 0x00100000
ATTR3_REQUIRES_OFF_HAND_WEAPON = 0x1000000
WEAPON_PERCENT_DAMAGE = 31
ICON_TRIPLE_DAMAGE = 186  # the Ice Lance trap

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_fury_of_the_titans.py"
FIRST, LAST = 227070, 227089


class FuryOfTheTitansTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (51, FIRST, 79249))
        self.assertEqual(P.SPELL_FURY_OF_THE_TITANS_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_builder_clause_is_the_second_and_needs_nothing(self):
        # W4 WP1: clause 1 Titanic Strike (WP4), clause 2 the builder; EnchantFuryOfTheTitans.h CLAUSE_BUILDER = 2.
        (enchant,) = P.ENCHANTS
        self.assertEqual(len(enchant.clauses), 2)
        builder = enchant.clauses[1]
        self.assertEqual(builder.text, P.BUILDER_TEXT)
        self.assertFalse(builder.requires)

    def _raw(self, spell_id):
        return self.spells[spell_id]["raw_overrides"]

    def test_titanic_strike_is_a_warrior_finisher_with_its_own_bit(self):
        strike = self.spells[P.SPELL_TITANIC_STRIKE]
        raw = self._raw(P.SPELL_TITANIC_STRIKE)
        self.assertTrue(raw["AttributesEx"] & ATTR1_FINISHING_MOVE_DAMAGE)
        self.assertEqual(raw["SpellClassSet"], FAMILY_WARRIOR)
        self.assertEqual((raw.get("SpellClassMask_1", 0), raw.get("SpellClassMask_2", 0), raw["SpellClassMask_3"]),
                         (0, 0, P.TITANIC_STRIKE_MASK_D2))
        self.assertEqual(strike["mana_cost"], P.RAGE * 10)
        self.assertEqual(strike["cooldown_ms"], P.COOLDOWN_MS)
        self.assertIsNotNone(strike["range_yards"])
        self.assertEqual(strike["effect1"]["type"], WEAPON_PERCENT_DAMAGE)
        self.assertIsNone(strike["effect2"])

    def test_the_off_hand_strike_reads_the_off_hand(self):
        raw = self._raw(P.SPELL_TITANIC_STRIKE_OFF_HAND)
        self.assertTrue(raw["AttributesEx3"] & ATTR3_REQUIRES_OFF_HAND_WEAPON)
        self.assertFalse(raw.get("AttributesEx", 0) & ATTR1_FINISHING_MOVE_DAMAGE)
        self.assertEqual(raw["SpellClassMask_3"], P.TITANIC_STRIKE_MASK_D2)
        self.assertEqual(raw["EquippedItemClass"], -1)
        self.assertIsNotNone(self.spells[P.SPELL_TITANIC_STRIKE_OFF_HAND]["range_yards"])

    def test_the_bit_is_free_and_never_the_group_or_forbidden(self):
        from source.classes.warrior import _masks
        self.assertFalse(P.TITANIC_STRIKE_MASK_D2 & (_masks.DAMAGING_ABILITY_GROUP | _masks.FORBIDDEN_D2))
        self.assertEqual(_masks.TITANIC_STRIKE, P.TITANIC_STRIKE_MASK_D2)
        for name, value in vars(_masks).items():
            if name.isupper() and isinstance(value, int) and name != "TITANIC_STRIKE" \
                    and not name.startswith("FORBIDDEN"):
                self.assertNotEqual(value, P.TITANIC_STRIKE_MASK_D2, name)

    def test_the_momentum_buff_is_a_visible_three_stack(self):
        buff = self.spells[P.SPELL_TITANIC_MOMENTUM]
        self.assertFalse(buff["attributes"] & 0x40)
        self.assertEqual(buff["effect1"]["base_points"] + buff["effect1"]["die_sides"], P.MOMENTUM_PCT)
        self.assertEqual(self._raw(P.SPELL_TITANIC_MOMENTUM)["CumulativeAura"], P.MOMENTUM_STACKS)
        self.assertEqual(buff["duration_ms"], P.MOMENTUM_DURATION_S * 1000)
        self.assertIn("$s1%", self._raw(P.SPELL_TITANIC_MOMENTUM)["AuraDescription_Lang_enUS"])

    def test_the_press_marker_is_hidden_and_short(self):
        press = self.spells[P.SPELL_TITANIC_MOMENTUM_PRESS]
        self.assertTrue(press["attributes"] & 0x80)
        self.assertEqual(press["duration_ms"], P.PRESS_WINDOW_MS)

    def test_buff_and_marker_are_never_saved(self):
        saved = {row["spell_id"] for row in self.reg.custom_attrs}
        for spell_id in (P.SPELL_FURY_OF_THE_TITANS_AURA, P.SPELL_TITANIC_MOMENTUM, P.SPELL_TITANIC_MOMENTUM_PRESS):
            self.assertIn(spell_id, saved)

    def test_the_scripts_are_bound(self):
        bound = {(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names}
        self.assertIn((P.SPELL_TITANIC_STRIKE, "spell_custom_titanic_strike"), bound)
        self.assertIn((P.SPELL_TITANIC_STRIKE_OFF_HAND, "spell_custom_titanic_strike_off_hand"), bound)
        self.assertIn((P.SPELL_FURY_OF_THE_TITANS_AURA, "spell_custom_fury_of_the_titans_enchant"), bound)

    def test_titanic_strike_is_taught_on_the_fury_and_hero_tabs(self):
        (added,) = P.ADDED_SPELLS
        self.assertEqual((added.spell, added.taught, added.class_id, added.original),
                         (P.SPELL_TITANIC_STRIKE, True, P.WARRIOR, 0))
        lines = {row["skill_line"] for row in self.reg.skill_line_abilities if row["spell_id"] == added.spell}
        self.assertEqual(lines, {P.LINE_WARRIOR_FURY, hero_abilities.skill_line_id(P.WARRIOR)})

    def test_the_clause_and_the_tooltip_name_the_numbers_and_the_weapons(self):
        (enchant,) = P.ENCHANTS
        clause = enchant.clauses[0]
        self.assertFalse(clause.requires)
        tooltip = self._raw(P.SPELL_TITANIC_STRIKE)["Description_Lang_enUS"]
        for text in (clause.text, tooltip):
            self.assertIn(f"{P.PER_POINT_PCT}%", text)
            self.assertIn(f"{P.MOMENTUM_PCT}%", text)
            self.assertIn("dual wield or Titan's Grip", text)
        self.assertIn(f"{P.WEAPON_PCT}%", clause.text)
        self.assertIn("$s1%", tooltip)

    def test_the_icons_are_real_and_never_the_triple_damage_one(self):
        for spell_id in (P.SPELL_FURY_OF_THE_TITANS_AURA, P.SPELL_TITANIC_STRIKE, P.SPELL_TITANIC_MOMENTUM):
            self.assertNotIn(self.spells[spell_id]["spell_icon_id"], (1, ICON_TRIPLE_DAMAGE))
        (enchant,) = P.ENCHANTS
        self.assertNotIn("QuestionMark", enchant.icon)

    def test_the_core_names_the_same_numbers(self):
        header = HEADER.read_text()
        for name, value in (("SPELL_TITANIC_STRIKE", P.SPELL_TITANIC_STRIKE),
                            ("SPELL_TITANIC_STRIKE_OFF_HAND", P.SPELL_TITANIC_STRIKE_OFF_HAND),
                            ("SPELL_TITANIC_MOMENTUM", P.SPELL_TITANIC_MOMENTUM),
                            ("SPELL_TITANIC_MOMENTUM_PRESS", P.SPELL_TITANIC_MOMENTUM_PRESS),
                            ("WEAPON_PCT", P.WEAPON_PCT), ("PER_POINT_PCT", P.PER_POINT_PCT),
                            ("MOMENTUM_PCT", P.MOMENTUM_PCT), ("MOMENTUM_STACKS", P.MOMENTUM_STACKS),
                            ("MAX_COMBO_POINTS", P.MAX_COMBO_POINTS)):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)


if __name__ == "__main__":
    unittest.main()
