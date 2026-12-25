"""
Classless enchants P1, Pure Shadow and its amplifiers: the spells, class masks, bindings and clauses.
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
from lib.mystic_enchants_p1 import pure_shadow as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_pure_shadow.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantPureShadow.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_pure_shadow.cpp"

ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000


def amount(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


class PureShadowTest(unittest.TestCase):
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

    def test_ids_are_in_the_block_and_match_the_header(self):
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertTrue(226220 <= value <= 226299, name)
                self.assertIn(value, self.spells)
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        for spell_id, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", code)
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_the_stacks(self):
        for spell_id in (P.SPELL_PURE_SHADOW_STACKS, P.SPELL_DEEPENING_SHADOW_STACKS, P.SPELL_PIERCING_SHADOW_STACKS):
            self.check_stack_buff(spell_id, 10, 15)

        # The stack itself shows no number, so a missing amplifier shows no 0% line.
        text = self.spells[P.SPELL_PURE_SHADOW_STACKS]["raw_overrides"]["AuraDescription_Lang_enUS"]
        self.assertNotIn("%", text)

    def test_deepening_shadow_raises_shadow_damage_only(self):
        buff = self.spells[P.SPELL_DEEPENING_SHADOW_STACKS]
        effect = buff["effect1"]
        self.assertEqual((effect["apply_aura"], effect["misc_value"], amount(effect)), (79, 32, 2))
        self.assertIsNone(buff["effect2"])

    def test_piercing_shadow_reaches_shadowburn_once(self):
        buff = self.spells[P.SPELL_PIERCING_SHADOW_STACKS]
        school, burn = buff["effect1"], buff["effect2"]
        self.assertEqual((school["apply_aura"], school["misc_value"], amount(school)), (71, 32, 1))
        self.assertEqual((burn["apply_aura"], burn["misc_value"], amount(burn)), (107, 7, 1))
        raw = buff["raw_overrides"]
        # Letter B = EFFECT_1. Warlock family, Shadowburn's bit and nothing else.
        masks = {key: value for key, value in raw.items() if key.startswith("EffectSpellClassMask") and value}
        self.assertEqual((raw["SpellClassSet"], masks), (5, {"EffectSpellClassMaskB_1": 0x80}))

    def test_shadow_crash_is_one_unstunning_hit_on_the_area(self):
        crash = self.spells[P.SPELL_SHADOW_CRASH]
        effect = crash["effect1"]
        self.assertEqual((effect["type"], effect["implicit_target_a"], effect["radius_yards"]), (2, 16, 8.0))
        self.assertEqual(effect["_potency"]["total_potency"], 200.0)
        self.assertIsNone(crash["effect2"])
        self.assertEqual(crash["school"], 32)
        self.assertFalse(crash.get("mechanic"))
        raw = crash["raw_overrides"]
        self.assertFalse([key for key, value in raw.items() if key.startswith("SpellClassMask") and value])
        self.assertGreaterEqual(crash["range_yards"], 30.0)

    def test_the_player_spells_are_bound(self):
        for builder in (686, 17877, 32379):
            self.assertIn((builder, "spell_custom_pure_shadow_builder"), self.scripts)
        self.assertIn((30283, "spell_custom_pure_shadow_spender"), self.scripts)
        self.assertIn((17877, "spell_custom_quickened_fury"), self.scripts)

    def test_clauses(self):
        pure, deepening, piercing, fury = P.ENCHANTS
        self.assertEqual([len(e.clauses) for e in P.ENCHANTS], [1, 1, 1, 1])
        self.assertEqual(pure.clauses[0].requires, T.all_of(30283, T.any_of(686, 17877, 32379)))
        needs_pure = T.any_of(T.enchant_on(2))
        self.assertEqual(deepening.clauses[0].requires, (needs_pure,))
        self.assertEqual(piercing.clauses[0].requires, (needs_pure,))
        self.assertEqual(fury.clauses[0].requires, T.all_of(17877, 30283))     # the key ability first, no enchant
        for enchant in (deepening, piercing, fury):
            self.assertNotIn("Requires", enchant.clauses[0].text)
        self.assertIn("SHADOWFURY_REDUCTION_MS = 5000", HEADER.read_text())
        self.assertIn("by 5 sec", fury.clauses[0].text)


if __name__ == "__main__":
    unittest.main()
