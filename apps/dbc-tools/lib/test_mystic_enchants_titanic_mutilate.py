"""
Classless enchants W4, Titanic Mutilate: the spells `source/world/mystic_enchants_titanic_mutilate.py` declares, the
definition `lib/mystic_enchants_w4/titanic_mutilate.py`, and what the twin must share with Mutilate 1329 and its
main-hand hand 203827 (`source/classes/rogue/`). The rogue package is read as text (loading it needs the live data);
the rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import importlib.util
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
from lib.mystic_enchants_w4 import titanic_mutilate as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_titanic_mutilate.py"
ROGUE = TOOL_ROOT / "source" / "classes" / "rogue"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantTitanicMutilate.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_titanic_mutilate.cpp"
FIRST, LAST = 227170, 227189

ICE_LANCE_ICON = 186
WEAPON_PERCENT_DAMAGE, NORMALIZED_WEAPON_DMG, ADD_COMBO_POINTS, TRIGGER_SPELL = 31, 121, 80, 64
ANY_MELEE_WEAPON = 173555
ATTR3_REQUIRES_OFF_HAND = 0x1000000
ATTR3_REQUIRES_MAIN_HAND = 0x400
ATTR3_NOT_A_PROC = 0x200
ATTR0_DO_NOT_DISPLAY = 0x80
LINE_ROGUE_ASSASSINATION, LINE_HERO_ROGUE_MASK = 253, 512
STOCK_SCRIPTS = {"spell_rog_mutilate_rework", "spell_rog_dual_strike_hand"}


def _load_masks():
    spec = importlib.util.spec_from_file_location("_rogue_masks_w4", ROGUE / "_masks.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _block(text: str, start: str, end: str) -> str:
    begin = text.index(start)
    return text[begin:text.index(end, begin)]


class TitanicMutilateTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.masks = _load_masks()
        cls.hand_src = _block((ROGUE / "rogue_assassination.py").read_text(), "def _mutilate_hand(",
                              "mutilate_mh_203827 =")
        cls.parent_src = _block((ROGUE / "rogue_spells.py").read_text(), "mutilate_1329 = spell(",
                                "unbind_script(-1329")
        cls.parent, cls.strike = cls.spells[P.SPELL_TITANIC_MUTILATE], cls.spells[P.SPELL_TITANIC_MUTILATE_STRIKE]

    def raw(self, spell: dict, column: str):
        return spell["raw_overrides"].get(column, 0)

    def parent_raw(self, column: str) -> int:
        return int(re.search(rf"'{column}': (\d+)", self.parent_src).group(1))

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (56, FIRST, 79254))
        self.assertEqual(P.SPELL_TITANIC_MUTILATE_AURA, FIRST)
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2])

    def test_every_spell_is_in_the_block_and_matches_the_header(self):
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)
        self.assertEqual(int(re.search(r"\bBLEED_BONUS_PCT\s*=\s*(\d+)", header).group(1)), P.BLEED_BONUS_PCT)
        self.assertEqual(int(re.search(r"\bCLAUSE_TITANIC_MUTILATE\s*=\s*(\d+)", header).group(1)),
                         P.CLAUSE_TITANIC_MUTILATE)

    def test_the_twins_count_as_mutilate_and_its_main_hand(self):
        self.assertEqual(P.ADDED_SPELLS, (
            T.taught_spell(P.ENCHANT_TITANIC_MUTILATE, P.SPELL_TITANIC_MUTILATE, 4, original=1329),
            T.helper_spell(P.ENCHANT_TITANIC_MUTILATE, P.SPELL_TITANIC_MUTILATE_STRIKE, 203827),
        ))

    def test_the_hand_numbers_are_mutilates(self):
        # A retune of Mutilate's hands must be made here too.
        self.assertIn(f"weapon_potency={P.HAND_WEAPON_PCT},", self.hand_src)
        self.assertIn(f"sp_potency={P.HAND_FLAT_POTENCY},", self.hand_src)
        self.assertEqual(P.STRIKE_WEAPON_PCT, 135)
        self.assertAlmostEqual(P.STRIKE_FLAT_POTENCY, P.HAND_FLAT_POTENCY * 1.5, places=4)

    def test_the_strike_is_one_hand_at_one_and_a_half(self):
        e1, e2 = self.strike["effect1"], self.strike["effect2"]
        self.assertEqual((e1["type"], e2["type"]), (WEAPON_PERCENT_DAMAGE, NORMALIZED_WEAPON_DMG))
        self.assertEqual(e1["_potency"]["total_potency"], P.STRIKE_WEAPON_PCT)
        self.assertAlmostEqual(e2["_potency"]["total_potency"], P.STRIKE_FLAT_POTENCY, places=4)
        self.assertIsNone(self.strike["effect3"])
        # The hand's frame: hidden, main hand, a poison roller, the hands' talents (d2 0x100000) and nothing else.
        self.assertTrue(self.strike["attributes"] & ATTR0_DO_NOT_DISPLAY)
        self.assertEqual(self.raw(self.strike, "AttributesEx3"), ATTR3_NOT_A_PROC | ATTR3_REQUIRES_MAIN_HAND)
        self.assertEqual(self.raw(self.strike, "SpellClassSet"), 8)
        self.assertEqual(self.raw(self.strike, "SpellClassMask_3"), self.masks.MUTILATE_HANDS)
        self.assertEqual(self.raw(self.strike, "SpellClassMask_1"), 0)
        self.assertEqual(self.raw(self.strike, "SpellClassMask_2"), 0)
        self.assertEqual(self.raw(self.strike, "EquippedItemSubclass"), ANY_MELEE_WEAPON)
        self.assertEqual(self.raw(self.strike, "RangeIndex"), 2)       # melee range, not the null-range trap
        self.assertEqual(self.raw(self.strike, "DefenseType"), 2)

    def test_the_parent_is_mutilate_without_the_off_hand(self):
        e1, e2 = self.parent["effect1"], self.parent["effect2"]
        self.assertEqual((e1["type"], e2["type"]), (ADD_COMBO_POINTS, TRIGGER_SPELL))
        self.assertEqual(e1["base_points"] + e1["die_sides"], 2)                   # Mutilate's 2 points
        self.assertIn("base_points=1, implicit_target_a=6", self.parent_src)        # ... as Mutilate's
        self.assertEqual(e2["trigger_spell"], P.SPELL_TITANIC_MUTILATE_STRIKE)
        self.assertIsNone(self.parent["effect3"])
        self.assertIn(f"mana_cost={self.parent['mana_cost']},", self.parent_src)    # Mutilate's cost
        self.assertEqual(self.parent["power_type"], 3)
        self.assertEqual(self.parent["attributes"], int(re.search(r"attributes=(\d+)", self.parent_src).group(1)))
        for column in ("AttributesEx", "AttributesEx2", "SpellClassSet", "SpellClassMask_2", "SpellVisualID_1",
                       "StartRecoveryCategory", "StartRecoveryTime", "DefenseType", "PreventionType", "RangeIndex",
                       "FacingCasterFlags", "BaseLevel", "SpellLevel", "MaxLevel"):
            self.assertEqual(self.raw(self.parent, column), self.parent_raw(column), column)
        self.assertEqual(self.raw(self.parent, "SpellClassMask_2"), self.masks.MUTILATE_PARENT_D1)
        self.assertEqual(self.raw(self.parent, "AttributesEx3"),
                         self.parent_raw("AttributesEx3") & ~ATTR3_REQUIRES_OFF_HAND)
        self.assertTrue(self.parent_raw("AttributesEx3") & ATTR3_REQUIRES_OFF_HAND)
        self.assertEqual(self.raw(self.parent, "EquippedItemSubclass"), ANY_MELEE_WEAPON)
        self.assertNotEqual(self.parent["spell_icon_id"], ICE_LANCE_ICON)
        self.assertIn("Counts as Mutilate.", self.raw(self.parent, "Description_Lang_enUS"))
        self.assertIn("two-handers", self.raw(self.parent, "Description_Lang_enUS"))

    def test_no_forbidden_rogue_bits(self):
        # Never d1 0x2 / 0x4 / 0x8 (FORBIDDEN_D1), Eviscerate's d0 b17 or Sinister Strike's d0 0x2.
        for spell in self.spells.values():
            self.assertEqual(self.raw(spell, "SpellClassMask_1"), 0, spell["id"])
            self.assertEqual(self.raw(spell, "SpellClassMask_2") & 0xE, 0, spell["id"])
            for column, value in spell["raw_overrides"].items():
                if column.startswith("EffectSpellClassMask"):
                    self.assertEqual(value, 0, column)
        self.assertEqual(list(self.reg.spell_procs), [])

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_TITANIC_MUTILATE, "spell_rog_mutilate_rework"),
            (P.SPELL_TITANIC_MUTILATE, "spell_custom_titanic_mutilate"),
            (P.SPELL_TITANIC_MUTILATE_STRIKE, "spell_rog_dual_strike_hand"),
            (P.SPELL_TITANIC_MUTILATE_STRIKE, "spell_custom_titanic_mutilate_strike"),
        })
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts} - STOCK_SCRIPTS)

    def test_the_tab_rows(self):
        rows = {(r["skill_line"], r["class_mask"]) for r in self.reg.skill_line_abilities
                if r["spell_id"] == P.SPELL_TITANIC_MUTILATE}
        self.assertEqual(rows, {(LINE_ROGUE_ASSASSINATION, 8), (1004, LINE_HERO_ROGUE_MASK)})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])

    def test_the_clause(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.MUTILATE))
        self.assertLessEqual(len(clause.text), 550)
        self.assertNotIn("Requires", clause.text)
        self.assertIn("Counts as Mutilate", clause.text)
        self.assertLessEqual(len(self.raw(self.spells[FIRST], "Description_Lang_enUS")), 550)


if __name__ == "__main__":
    unittest.main()
