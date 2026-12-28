"""
Classless enchants W5, Beast and Blade: the spells `source/world/mystic_enchants_beast_and_blade.py` declares and the
definition `lib/mystic_enchants_w5/beast_and_blade.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_types import KIND_SPELL  # noqa: E402
from lib.mystic_enchants_w5 import beast_and_blade as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_beast_and_blade.py"
HEADER = TOOL_ROOT.parents[1] / "src" / "server" / "game" / "Entities" / "Player" / "EnchantBeastAndBlade.h"
FIRST, LAST = 227290, 227309
MOD_DAMAGE_PERCENT_DONE, MOD_DAMAGE_PERCENT_TAKEN, DUMMY = 79, 87, 4
ALL_SCHOOLS = 127
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
ICON_TRIPLE_DAMAGE = 186  # the Ice Lance trap
AURA_TEXT_LIMIT = 550


class BeastAndBladeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.header = HEADER.read_text(encoding="utf-8")

    def _raw(self, spell_id):
        return self.spells[spell_id]["raw_overrides"]

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (62, FIRST, 79260))
        self.assertEqual(P.SPELL_BEAST_AND_BLADE_AURA, FIRST)
        self.assertEqual((P.SPELL_BLADE_BEAST, P.SPELL_PLAN_OF_ATTACK, P.SPELL_DOUBLE_TEAM),
                         (FIRST + 1, FIRST + 2, FIRST + 3))

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(set(self.spells), {FIRST, FIRST + 1, FIRST + 2, FIRST + 3})
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        blade, plan = enchant.clauses
        self.assertFalse(blade.requires)
        self.assertEqual([[(r.kind, r.value) for r in g] for g in plan.requires], [[(KIND_SPELL, P.AMBUSH)]])
        self.assertFalse(P.ADDED_SPELLS)

    def test_blade_beast(self):
        spell = self.spells[P.SPELL_BLADE_BEAST]
        raw = self._raw(P.SPELL_BLADE_BEAST)
        self.assertEqual(raw["CumulativeAura"], P.BLADE_BEAST_MAX_STACKS)
        self.assertEqual(spell["duration_ms"], P.BLADE_BEAST_DURATION_S * 1000)
        done, taken = spell["effect1"], spell["effect2"]
        self.assertEqual((done["apply_aura"], done["misc_value"], done["base_points"] + 1),
                         (MOD_DAMAGE_PERCENT_DONE, ALL_SCHOOLS, P.BLADE_BEAST_DAMAGE_PCT))
        self.assertEqual((taken["apply_aura"], taken["misc_value"], taken["base_points"] + 1),
                         (MOD_DAMAGE_PERCENT_TAKEN, ALL_SCHOOLS, -P.BLADE_BEAST_TAKEN_PCT))

    def test_plan_of_attack_and_double_team(self):
        plan, team = self.spells[P.SPELL_PLAN_OF_ATTACK], self.spells[P.SPELL_DOUBLE_TEAM]
        self.assertEqual(self._raw(P.SPELL_PLAN_OF_ATTACK)["CumulativeAura"], P.PLAN_OF_ATTACK_MAX_STACKS)
        self.assertEqual(self._raw(P.SPELL_DOUBLE_TEAM)["CumulativeAura"], P.PLAN_OF_ATTACK_MAX_STACKS)
        self.assertEqual(team["duration_ms"], P.DOUBLE_TEAM_DURATION_S * 1000)
        self.assertEqual(plan["duration_ms"], P.PLAN_OF_ATTACK_DURATION_S * 1000)
        for spell in (plan, team):
            self.assertEqual((spell["effect1"]["apply_aura"], spell["effect1"]["base_points"] + 1),
                             (DUMMY, P.DOUBLE_TEAM_PCT_PER_STACK))

    def test_no_class_mask_and_never_saved(self):
        attrs = {a["spell_id"]: a["attributes"] for a in self.reg.custom_attrs}
        for spell_id in (P.SPELL_BLADE_BEAST, P.SPELL_PLAN_OF_ATTACK, P.SPELL_DOUBLE_TEAM):
            raw = self._raw(spell_id)
            self.assertEqual(raw.get("SpellClassSet", 0), 0, spell_id)
            self.assertFalse([k for k, v in raw.items() if "ClassMask" in k and v], spell_id)
            self.assertTrue(attrs[spell_id] & ATTR0_CU_AURA_CANNOT_BE_SAVED, spell_id)

    def test_the_header_numbers(self):
        for name, value in (("BLADE_BEAST_MAX_STACKS", P.BLADE_BEAST_MAX_STACKS),
                            ("BLADE_BEAST_DAMAGE_PCT", P.BLADE_BEAST_DAMAGE_PCT),
                            ("BLADE_BEAST_TAKEN_PCT", P.BLADE_BEAST_TAKEN_PCT),
                            ("ENERGY_PER_SPECIAL", P.ENERGY_PER_SPECIAL),
                            ("PLAN_OF_ATTACK_CHANCE_PER_POINT", P.PLAN_OF_ATTACK_CHANCE_PER_POINT),
                            ("PLAN_OF_ATTACK_MAX_STACKS", P.PLAN_OF_ATTACK_MAX_STACKS),
                            ("DOUBLE_TEAM_PCT_PER_STACK", P.DOUBLE_TEAM_PCT_PER_STACK)):
            self.assertRegex(self.header, rf"{name} = {value};")
        for name, value in (("SPELL_BLADE_BEAST", P.SPELL_BLADE_BEAST),
                            ("SPELL_PLAN_OF_ATTACK", P.SPELL_PLAN_OF_ATTACK),
                            ("SPELL_DOUBLE_TEAM", P.SPELL_DOUBLE_TEAM), ("SPELL_AMBUSH", P.AMBUSH)):
            self.assertRegex(self.header, rf"{name}\s+= {value},")

    def test_the_enchant_aura_cleans_up(self):
        names = {(r["spell_id"], r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(names, {(FIRST, "spell_custom_beast_and_blade_enchant")})

    def test_icons_and_texts(self):
        icons = [spell["spell_icon_id"] for spell in self.spells.values()]
        self.assertEqual(len(icons), len(set(icons)))
        self.assertNotIn(ICON_TRIPLE_DAMAGE, icons)
        for spell in self.spells.values():
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS", "")), AURA_TEXT_LIMIT)
        self.assertNotRegex(" ".join(c.text for c in P.ENCHANTS[0].clauses), r"focus")


if __name__ == "__main__":
    unittest.main()
