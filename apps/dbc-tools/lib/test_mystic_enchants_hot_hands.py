"""
Classless enchants W1, Hot Hands: the spells `source/world/mystic_enchants_hot_hands.py` declares and the definition
`lib/mystic_enchants_w1/hot_hands.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.dsl import AuraType, SpellModOp, registry  # noqa: E402
from lib.mystic_enchants_w1 import hot_hands as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_hot_hands.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantHotHands.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_hot_hands.cpp"
FIRST, LAST = 226420, 226439

ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000


def amount(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


class HotHandsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (12, FIRST, 79210))
        self.assertEqual(P.SPELL_HOT_HANDS_AURA, FIRST)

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
        match = re.search(r"DEFAULT_MASTERY_CUT_PCT\s*=\s*(\d+)", header)
        self.assertEqual(int(match.group(1)), P.MASTERY_CUT_PCT)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})
        self.assertEqual(self.scripts, {(FIRST, "spell_custom_hot_hands_enchant"),
                                        (P.HOT_STREAK_PROC, "spell_custom_hot_hands_hot_streak")})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_the_aura_carries_the_mastery_cut(self):
        aura = self.spells[FIRST]
        effect = aura["effect1"]
        self.assertIsNone(aura["effect2"])
        self.assertEqual((effect["apply_aura"], amount(effect)), (AuraType.DUMMY, 50))
        self.assertIn("$s1%", aura["raw_overrides"]["Description_Lang_enUS"])

    def test_only_direct_pyroblast_hits_count(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        # Family Mage, Pyroblast's bit; direct magic damage only (0x40000, the DoT ticks, stays out); HIT phase; crit
        # and non-crit both reach the script.
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (3, 0x400000, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"],
                          row["Chance"], row["AttributesMask"]), (0x10000, 1, 2, 0, 100, 0))

    def test_the_free_pyroblast(self):
        free = self.spells[P.SPELL_HOT_HANDS_FREE_PYROBLAST]
        effect = free["effect1"]
        self.assertIsNone(free["effect2"])
        self.assertEqual((effect["apply_aura"], effect["misc_value"], amount(effect)),
                         (AuraType.ADD_PCT_MODIFIER, int(SpellModOp.COST), -100))
        raw = free["raw_overrides"]
        # Scoped to Pyroblast: a modifier with family 0 or no mask would match every spell.
        self.assertEqual((raw["SpellClassSet"], raw["EffectSpellClassMaskA_1"]), (3, 0x400000))
        self.assertTrue(free["attributes"] & ATTR0_PASSIVE)
        self.assertIn(P.SPELL_HOT_HANDS_FREE_PYROBLAST, self.unsaved)

    def test_the_clause(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(44445, 11366))     # the talent first
        self.assertIn("Warden of Demonreach", clause.text)
        self.assertIn("50%", clause.text)


if __name__ == "__main__":
    unittest.main()
