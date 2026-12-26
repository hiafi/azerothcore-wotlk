"""
Classless enchants W2, Sacred Embers (the Holy Fire amplifier; working name): the spells
`source/world/mystic_enchants_amp_holy_fire.py` declares, the proc row, the bindings and the definition
`lib/mystic_enchants_w2/amp_holy_fire.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w2 import amp_holy_fire as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_holy_fire.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpHolyFire.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_amp_holy_fire.cpp"
FIRST, LAST = 227000, 227009


class AmpHolyFireTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (38, FIRST, 79244))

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
        self.assertEqual(clause.requires, T.all_of(P.HOLY_FIRE))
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

    def test_the_row_takes_damage_over_time_ticks_at_5_percent(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["ProcFlags"], row["Chance"], row["Cooldown"]), (0x40000, 5, 0))
        self.assertEqual(P.RESET_CHANCE_PCT, 5)
        raw = self.spells[FIRST].get("raw_overrides") or self.spells[FIRST]
        self.assertEqual(raw["ProcChance"], 5)     # the tooltip's \$h

    def test_the_header_resets_holy_fire(self):
        self.assertRegex(HEADER.read_text(), r"SPELL_HOLY_FIRE\s*=\s*14914\b")


if __name__ == "__main__":
    unittest.main()
