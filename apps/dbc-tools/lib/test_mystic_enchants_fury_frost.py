"""
Classless enchants W4, Glacial Fury (Fury x Frost Mage epic): the spells `source/world/mystic_enchants_fury_frost.py`
declares, its bindings on stock spells and the definition `lib/mystic_enchants_w4/fury_frost.py`. The rules every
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
from lib.mystic_enchants_w4 import fury_frost as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_fury_frost.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantFuryFrost.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_fury_frost.cpp"
FIRST, LAST = 227190, 227209
ICE_LANCE_ICON = 186        # the Frost triple damage is keyed on it


class FuryFrostTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (57, FIRST, 79255))
        self.assertEqual(P.SPELL_FURY_FROST_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), [FIRST])
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_matches(self):
        header = HEADER.read_text()

        def value(name: str) -> str:
            match = re.search(rf"\b{name}\s*=\s*([\d.]+)", header)
            self.assertIsNotNone(match, name)
            return match.group(1)

        self.assertEqual(int(value("SPELL_FURY_FROST_AURA")), P.SPELL_FURY_FROST_AURA)
        self.assertEqual(int(value("SPELL_BLOODTHIRST")), P.BLOODTHIRST)
        self.assertEqual(int(value("SPELL_WHIRLWIND")), P.WHIRLWIND)
        self.assertEqual(int(value("SPELL_ICE_LANCE")), P.ICE_LANCE)
        self.assertEqual(int(value("CLAUSE_FINGERS")), P.CLAUSE_FINGERS)
        self.assertEqual(int(value("CLAUSE_ENRAGE")), P.CLAUSE_ENRAGE)
        self.assertEqual(float(value("FINGERS_CHANCE_PCT")), P.FINGERS_CHANCE_PCT)
        self.assertEqual(int(value("ENRAGE_CREDIT_RAGE")), P.ENRAGE_CREDIT_RAGE)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (FIRST, "spell_custom_fury_frost_aura"),
            (P.BLOODTHIRST, "spell_custom_fury_frost_strike"),
            (P.WHIRLWIND, "spell_custom_fury_frost_strike"),
            (P.ICE_LANCE, "spell_custom_fury_frost_ice_lance"),
        })
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_no_proc_row_and_no_class_mask(self):
        # Script bindings only: a mask row on Whirlwind's bit would also see 44949 and Bladestorm's 50622.
        self.assertEqual(list(self.reg.spell_procs), [])
        for spell in self.reg.spells:
            for column, value in spell["raw_overrides"].items():
                if column.startswith("EffectSpellClassMask") or column.startswith("SpellClassMask"):
                    self.assertEqual(value, 0, column)
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        fingers, enrage = enchant.clauses
        self.assertEqual(fingers.requires, T.all_of(T.any_of(P.BLOODTHIRST, P.WHIRLWIND), P.ICE_LANCE))
        self.assertEqual(enrage.requires, T.all_of(P.ICE_LANCE, P.ENRAGE))
        for clause in enchant.clauses:
            self.assertLessEqual(len(clause.text), 550)
            self.assertNotIn("Requires", clause.text)
            self.assertEqual(clause.aura, 0)
        self.assertEqual(P.ENRAGE, 12317)

    def test_nothing_is_taught_or_a_helper(self):
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_aura_text_fits(self):
        text = self.spells[FIRST]["raw_overrides"]["Description_Lang_enUS"]
        self.assertLessEqual(len(text), 550)
        self.assertIn("20%", text)
        self.assertIn("15 rage", text)


if __name__ == "__main__":
    unittest.main()
