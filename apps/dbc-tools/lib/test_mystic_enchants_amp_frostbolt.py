"""
Classless enchants W1, Quickening Frost (the Frostbolt amplifier; working name): the spells
`source/world/mystic_enchants_amp_frostbolt.py` declares, the proc row, the bindings and the definition
`lib/mystic_enchants_w1/amp_frostbolt.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w1 import amp_frostbolt as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_frostbolt.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpFrostbolt.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_amp_frostbolt.cpp"
FIRST, LAST = 226920, 226929

ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000


def amount(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


class AmpFrostboltTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (23, FIRST, 79236))
        self.assertEqual(P.SPELL_AMP_FROSTBOLT_AURA, FIRST)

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
        self.assertEqual(clause.requires, T.all_of(P.FROSTBOLT))
        self.assertLessEqual(len(clause.text), 550)
        self.assertNotIn("Requires", clause.text)

    def test_the_buff(self):
        buff = self.spells[P.SPELL_AMP_FROSTBOLT_BUFF]
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE)
        self.assertIn(P.SPELL_AMP_FROSTBOLT_BUFF, self.unsaved)
        raw = buff["raw_overrides"]
        self.assertEqual(raw["ProcCharges"], 1)                     # spent by the Frostbolt that uses it
        self.assertNotIn("ProcTypeMask", raw)                       # no proc entry: Player::RemoveSpellMods spends it
        self.assertEqual(buff["duration_ms"], 15000)
        effect = buff["effect1"]
        self.assertIsNone(buff["effect2"])
        # SPELLMOD_CASTING_TIME -25%, on the Frostbolt bit of family 3, effect 0's first dword.
        self.assertEqual((effect["apply_aura"], effect["misc_value"], amount(effect)), (108, 10, -25))
        self.assertEqual((raw["SpellClassSet"], raw["EffectSpellClassMaskA_1"]), (3, 0x20))

    def test_one_buff_per_cast_that_crit(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], P.SPELL_AMP_FROSTBOLT_AURA)
        self.assertEqual((row["ProcFlags"], row["SpellPhaseMask"], row["HitMask"], row["Chance"]), (0x10000, 1, 2, 100))
        # Family 0, any school: the script's OriginalOf check names Frostbolt. Triggered casts stay out.
        self.assertEqual((row["SpellFamilyName"], row["SchoolMask"], row["AttributesMask"]), (0, 0, 0))
        self.assertEqual(self.spells[P.SPELL_AMP_FROSTBOLT_AURA]["raw_overrides"]["ProcTypeMask"], 0x10000)


if __name__ == "__main__":
    unittest.main()
