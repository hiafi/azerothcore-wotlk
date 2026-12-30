"""
Classless enchants W1, Fingers of Death: the spells `source/world/mystic_enchants_fingers_of_death.py` declares and the
definition `lib/mystic_enchants_w1/fingers_of_death.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w1 import fingers_of_death as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_fingers_of_death.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantFingersOfDeath.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_fingers_of_death.cpp"
FIRST, LAST = 226480, 226499

ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
AURA_ADD_PCT_MODIFIER = 108
SPELLMOD_DOT = 22
ICON_ICE_LANCE_TRIPLE = 186


class FingersOfDeathTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def check_stack_buff(self, spell_id: int, stacks: int, seconds: int):
        buff = self.spells[spell_id]
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE, spell_id)      # a passive aura is never sent
        self.assertEqual(buff["raw_overrides"]["CumulativeAura"], stacks)
        self.assertEqual(buff["duration_ms"], seconds * 1000)
        self.assertIn(spell_id, self.unsaved)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (15, FIRST, 79213))
        self.assertEqual(P.SPELL_FINGERS_OF_DEATH_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_ids_match_the_header(self):
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)
        match = re.search(r"\bGRANTED_CHARGES\s*=\s*(\d+)", header)
        self.assertEqual(int(match.group(1)), P.GRANTED_CHARGES)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_both_fingers_of_frost_paths_are_hooked(self):
        # 74396 for every gain and refresh, 44544 for the talent's direct refresh (no hook on 74396 there).
        bound = {spell_id for spell_id, name in self.scripts if name.startswith("spell_custom_fingers_of_death_grant")}
        self.assertEqual(bound, {P.FINGERS_OF_FROST_CHARGES, P.FINGERS_OF_FROST_AURASTATE})

    def test_the_charges(self):
        self.check_stack_buff(P.SPELL_FINGERS_OF_DEATH_CHARGES, P.GRANTED_CHARGES, P.CHARGE_DURATION_S)

    def test_hungering_touch_is_a_dot_modifier_on_vampiric_touch_only(self):
        self.check_stack_buff(P.SPELL_HUNGERING_TOUCH, P.TOUCH_MAX_STACKS, P.TOUCH_DURATION_S)
        touch = self.spells[P.SPELL_HUNGERING_TOUCH]
        raw = touch["raw_overrides"]
        effect = touch["effect1"]
        self.assertEqual((effect["apply_aura"], effect["misc_value"]), (AURA_ADD_PCT_MODIFIER, SPELLMOD_DOT))
        self.assertEqual(effect["base_points"] + effect["die_sides"], P.TOUCH_BONUS_PCT)
        # Family 6, dword 1 bit 0x400: Vampiric Touch 34914 alone holds it (live spell_dbc scan, 2026-12-25).
        self.assertEqual(raw["SpellClassSet"], 6)
        # A is effect 1 and _2 its dword 1. An empty mask on the effect in use would reach every priest spell.
        self.assertEqual({k: v for k, v in raw.items() if k.startswith("EffectSpellClassMask") and v},
                         {"EffectSpellClassMaskA_2": 0x400})

    def test_shadow_lance_is_family_zero_shadow(self):
        lance = self.spells[P.SPELL_SHADOW_LANCE]
        raw = lance["raw_overrides"]
        self.assertEqual((raw["SpellClassSet"], lance["school"]), (0, 32))
        self.assertGreater(raw["Speed"], 0)
        (effect,) = lance["_spell"].effects
        self.assertEqual(effect.sp_potency, P.SHADOW_LANCE_POTENCY)

    def test_no_spell_uses_the_ice_lance_icon(self):
        for spell_id, spell in self.spells.items():
            self.assertNotEqual(spell["spell_icon_id"], ICON_ICE_LANCE_TRIPLE, spell_id)

    def test_no_proc_rows(self):
        self.assertEqual(list(self.reg.spell_procs), [])

    def test_lints(self):
        built = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(built), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(built), [])
        self.assertEqual(lint.check_custom_equipped_item_class(built), [])
        self.assertEqual(lint.check_potency_defense_type(built, set()), [])

    def test_clauses(self):
        (enchant,) = P.ENCHANTS
        lance, touch = enchant.clauses
        self.assertEqual(lance.requires, T.all_of(44543, 30455))
        self.assertEqual(touch.requires, T.all_of(34914, 44543, 30455))


if __name__ == "__main__":
    unittest.main()
