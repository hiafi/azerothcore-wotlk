"""
Classless enchants W5, Marked for Judgement (Marksmanship x Retribution epic): the spells
`source/world/mystic_enchants_mm_ret.py` declares and the definition `lib/mystic_enchants_w5/mm_ret.py`. The rules every
enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w5 import mm_ret as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_mm_ret.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantMmRet.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_mm_ret.cpp"
AIMED_SHOT_SCRIPT = REPO_ROOT / "src/server/scripts/Spells/spell_hunter_marksmanship.cpp"
FIRST, LAST = 227330, 227349
ICE_LANCE_ICON = 186        # the Frost triple damage is keyed on it


class MmRetTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (64, FIRST, 79262))
        self.assertEqual(P.SPELL_MM_RET_AURA, FIRST)
        self.assertEqual(enchant.name, "Marked for Judgement")

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), [FIRST])
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_matches(self):
        header = HEADER.read_text()

        def value(name: str) -> int:
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            return int(match.group(1))

        self.assertEqual(value("SPELL_MM_RET_AURA"), P.SPELL_MM_RET_AURA)
        self.assertEqual(value("SPELL_AIMED_SHOT"), P.AIMED_SHOT)
        self.assertEqual(value("SPELL_JUDGEMENT"), P.JUDGEMENT)
        self.assertEqual(value("CLAUSE_SEALS"), P.CLAUSE_SEALS)
        self.assertEqual(value("CLAUSE_JUDGEMENT"), P.CLAUSE_JUDGEMENT)
        self.assertEqual(value("MARK_STACKS_PER_SEAL_STACK"), P.MARK_STACKS_PER_SEAL_STACK)
        self.assertEqual(value("JUDGEMENT_MARK_GAIN"), P.JUDGEMENT_MARK_GAIN)

    def test_no_binding_no_proc_row_no_class_mask(self):
        # Clause 1 is a call from Aimed Shot's script, clause 2 a PlayerScript: no row on a stock spell.
        self.assertEqual(list(self.reg.spell_script_names), [])
        self.assertEqual(list(self.reg.spell_procs), [])
        for spell in self.reg.spells:
            for column, value in spell["raw_overrides"].items():
                if column.startswith("EffectSpellClassMask") or column.startswith("SpellClassMask"):
                    self.assertEqual(value, 0, column)
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON)
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON)

    def test_the_hooks_are_wired(self):
        self.assertIn("new custom_enchant_mm_ret_judgement();", SCRIPT.read_text())
        aimed = AIMED_SHOT_SCRIPT.read_text()
        self.assertEqual(aimed.count("MysticEnchants::MmRet::OnAimedShotMarksSpent("), 1)
        # right after the primary's spend, so only the primary target's stacks count
        self.assertRegex(aimed, r"ConsumeMarks\(player, target, _primary\);\n\s*MysticEnchants::MmRet::"
                                r"OnAimedShotMarksSpent\(player, GetSpellInfo\(\)->Id, _primary\);")

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        seals, judgement = enchant.clauses
        self.assertEqual(seals.requires, T.all_of(P.AIMED_SHOT, T.any_of(21084, 20375, 31801, 20164, 20165, 20166)))
        self.assertEqual(judgement.requires, T.all_of(P.JUDGEMENT, T.any_of(201920, 201921, 201922)))
        for clause in enchant.clauses:
            self.assertLessEqual(len(clause.text), 550)
            self.assertNotIn("Requires", clause.text)
            self.assertEqual(clause.aura, 0)

    def test_nothing_is_taught_or_a_helper(self):
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_aura_text_fits(self):
        text = self.spells[FIRST]["raw_overrides"]["Description_Lang_enUS"]
        self.assertLessEqual(len(text), 550)
        self.assertIn("every 2 mark stacks", text)
        self.assertIn("adds 2 stacks", text)


if __name__ == "__main__":
    unittest.main()
