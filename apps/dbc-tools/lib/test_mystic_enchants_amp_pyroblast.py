"""
Classless enchants W2, Spreading Flame (the Pyroblast amplifier; working name): the spells
`source/world/mystic_enchants_amp_pyroblast.py` declares, the proc row, the bindings and the definition
`lib/mystic_enchants_w2/amp_pyroblast.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w2 import amp_pyroblast as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_pyroblast.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpPyroblast.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_amp_pyroblast.cpp"
FIRST, LAST = 226990, 226999


class AmpPyroblastTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (37, FIRST, 79243))

    def test_every_spell_is_in_the_block_and_matches_the_header(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_the_clause_needs_only_the_spell(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.PYROBLAST))
        self.assertLessEqual(len(clause.text), 550)
        self.assertNotIn("Requires", clause.text)

    def test_nothing_is_taught_or_a_helper(self):
        # A copy or spread registered with an original would count as the spell for every OriginalOf site.
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_proc_row_is_family_0_and_never_sees_triggered_casts(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["SpellFamilyName"], row["SchoolMask"], row["AttributesMask"]), (0, 0, 0))
        self.assertEqual((row["SpellFamilyMask0"], row["SpellFamilyMask1"], row["SpellFamilyMask2"]), (0, 0, 0))
        self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]), (1, 2, 3))

    def test_the_row_takes_every_landed_direct_hit(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["ProcFlags"], row["Chance"]), (0x10000, 100))

    def test_the_spread_numbers(self):
        self.assertEqual((P.SPREAD_TARGETS, P.SPREAD_RADIUS), (2, 8))
        header = HEADER.read_text()
        self.assertRegex(header, r"MAX_SPREAD_TARGETS\s*=\s*2\b")
        self.assertRegex(header, r"SPREAD_RADIUS\s*=\s*8\.0f")


if __name__ == "__main__":
    unittest.main()
