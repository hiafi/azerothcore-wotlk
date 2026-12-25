"""
Classless enchants W1, Swarming Wrath (the Wrath amplifier; working name): the spells
`source/world/mystic_enchants_amp_wrath.py` declares and the definition `lib/mystic_enchants_w1/amp_wrath.py`. The
rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w1 import amp_wrath as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_wrath.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpWrath.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_amp_wrath.cpp"
FIRST, LAST = 226950, 226959


class AmpWrathTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (26, FIRST, 79239))
        self.assertEqual(set(self.spells), {FIRST})

    def test_one_clause_that_needs_only_wrath(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.WRATH))
        self.assertFalse(P.ADDED_SPELLS)

    def test_the_header_holds_the_same_numbers(self):
        header = HEADER.read_text()
        self.assertRegex(header, rf"EXTEND_MS = {P.EXTEND_S * 1000};")
        self.assertRegex(header, rf"CAP_MS = {P.CAP_S * 1000};")
        self.assertRegex(header, rf"SPELL_WRATH\s*= {P.WRATH},")

    def test_the_proc_is_a_nature_crit_at_the_hit_of_any_family(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (0, 0, 0, 0))
        self.assertEqual(row["ProcFlags"], 0x10000)
        self.assertEqual(row["SchoolMask"], 8)
        self.assertEqual(row["SpellPhaseMask"], 2)
        self.assertEqual(row["HitMask"], 2)

    def test_bindings(self):
        self.assertEqual(self.scripts, {(FIRST, "spell_enchant_amp_wrath_aura")})
        code = SCRIPT.read_text()
        self.assertEqual(set(re.findall(r"RegisterSpellScript\((\w+)\);", code)), {"spell_enchant_amp_wrath_aura"})
        self.assertIn("OriginalOf(spellInfo->Id) == SPELL_WRATH", code)

    def test_lints(self):
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])


if __name__ == "__main__":
    unittest.main()
