"""
Classless enchants W3, Purging Fire (the Exorcism amplifier; working name): the spells
`source/world/mystic_enchants_amp_exorcism.py` declares, the proc row, the bindings and the definition
`lib/mystic_enchants_w3/amp_exorcism.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w3 import amp_exorcism as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_exorcism.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpExorcism.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_amp_exorcism.cpp"
FIRST, LAST = 227020, 227029
SPELLMOD_CASTING_TIME = 10
AURA_ADD_PCT_MODIFIER = 108


class AmpExorcismTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (48, FIRST, 79246))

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
        for name in ("EXORCISM", "HOLY_FIRE"):
            match = re.search(rf"\bSPELL_{name}\s*=\s*(\d+)", header)
            self.assertEqual(int(match.group(1)), getattr(P, name), name)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_the_clause_needs_only_exorcism(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.EXORCISM))
        self.assertLessEqual(len(clause.text), 550)
        self.assertNotIn("Requires", clause.text)

    def test_nothing_is_taught_or_a_helper(self):
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_proc_row_is_one_per_cast_and_never_sees_triggered_casts(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["SpellFamilyName"], row["SchoolMask"], row["AttributesMask"]), (0, 0, 0))
        self.assertEqual((row["SpellFamilyMask0"], row["SpellFamilyMask1"], row["SpellFamilyMask2"]), (0, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellPhaseMask"], row["Chance"]), (0x10000, 1, 100))
        self.assertTrue(row["HitMask"] & 1)         # the CAST phase reports PROC_HIT_NORMAL on every cast
        self.assertNotIn((FIRST + 1), {r["SpellId"] for r in self.reg.spell_procs})

    def test_the_buff_makes_only_exorcism_instant(self):
        buff = self.spells[P.SPELL_AMP_EXORCISM_BUFF]
        raw = buff.get("raw_overrides") or buff
        effect = buff["effect1"]
        self.assertIsNone(buff["effect2"])
        amount = effect["base_points"] + effect["die_sides"]    # Art of War 59578: raw -101, value -100
        self.assertEqual((effect["apply_aura"], effect["misc_value"], amount),
                         (AURA_ADD_PCT_MODIFIER, SPELLMOD_CASTING_TIME, -100))
        # Family 10, effect 1 dword 1 bit 0x2: Exorcism's ranks only (census W3-B section 4; Art of War 59578's bit).
        self.assertEqual(raw["SpellClassSet"], 10)
        self.assertEqual(raw.get("EffectSpellClassMaskA_1", 0), 0)
        self.assertEqual(raw["EffectSpellClassMaskA_2"], 0x2)
        self.assertEqual(raw.get("EffectSpellClassMaskA_3", 0), 0)
        # No charges: the script removes it on the next Exorcism cast.
        self.assertEqual(raw.get("ProcCharges", 0), 0)
        self.assertEqual(buff["duration_ms"], P.BUFF_DURATION_S * 1000)


if __name__ == "__main__":
    unittest.main()
