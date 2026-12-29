"""
Classless enchants W7, Corrupted Bear Form: the spells `source/world/mystic_enchants_corrupted_bear_form.py` declares
and the definition `lib/mystic_enchants_w7/corrupted_bear_form.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import lint  # noqa: E402
from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w7 import corrupted_bear_form as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_corrupted_bear_form.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantCorruptedBearForm.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_corrupted_bear_form.cpp"
FIRST, LAST = 227740, 227759


class CorruptedBearFormTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (77, FIRST, 79290))
        self.assertEqual(P.SPELL_CORRUPTED_BEAR_FORM_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2])
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_matches(self):
        header = HEADER.read_text()
        for name, value in (("SPELL_CORRUPTED_BEAR_FORM_AURA", P.SPELL_CORRUPTED_BEAR_FORM_AURA),
                            ("SPELL_CORRUPTED_BEAR_FORM_FORM", P.SPELL_CORRUPTED_BEAR_FORM_FORM),
                            ("SPELL_CORRUPTED_STRIKE", P.SPELL_CORRUPTED_STRIKE), ("SPELL_CORRUPTION", P.CORRUPTION),
                            ("SPELL_MAUL", P.MAUL), ("SPELL_MANGLE_BEAR", P.MANGLE_BEAR),
                            ("CORRUPTION_CHANCE_PCT", P.CORRUPTION_CHANCE_PCT)):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        strike, corruption = enchant.clauses
        bear = T.any_of(5487, 9634)
        self.assertEqual(strike.requires, T.all_of(bear))
        self.assertEqual(corruption.requires, T.all_of(172, bear))
        for clause in enchant.clauses:
            self.assertNotIn("Requires", clause.text)
        self.assertIn("30% less Physical damage", strike.text)
        self.assertIn("30% chance", corruption.text)
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_penalty_is_physical_only(self):
        effect = self.spells[P.SPELL_CORRUPTED_BEAR_FORM_FORM]["effect1"]
        self.assertEqual(int(effect["apply_aura"]), 79)
        self.assertEqual(effect["base_points"] + effect["die_sides"], -30)
        self.assertEqual(effect["misc_value"], 1)
        raw = self.spells[P.SPELL_CORRUPTED_BEAR_FORM_FORM]["raw_overrides"]
        self.assertEqual(raw.get("EquippedItemClass", -1), -1)
        self.assertFalse(raw.get("ShapeshiftMask"))     # the bear gate, never a Stances mask

    def test_the_strike(self):
        strike = self.spells[P.SPELL_CORRUPTED_STRIKE]
        self.assertEqual(int(strike["school"]), 0x20)
        damage = strike["_spell"].effects[0]
        self.assertEqual((damage.ap_potency, damage.sp_potency), (25.0, 6.25))
        self.assertTrue(strike["raw_overrides"]["AttributesEx3"] & kit.ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertFalse(strike["raw_overrides"].get("AttributesEx", 0) & kit.ATTR1_NO_THREAT)

    def test_the_only_threat_row_is_the_strikes(self):
        (row,) = self.reg.spell_threats
        self.assertEqual((row["entry"], row["flatMod"], row["pctMod"], row["apPctMod"]),
                         (P.SPELL_CORRUPTED_STRIKE, 0, 2.0, 0))

    def test_the_proc_row_is_landed_auto_attacks_only(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["ProcFlags"], row["SpellPhaseMask"], row["Chance"], row["Cooldown"]),
                         (FIRST, 0x4, 0, 100, 0))
        self.assertEqual(row["HitMask"], 0x443)
        self.assertFalse(row["HitMask"] & (0x4 | 0x10 | 0x20 | 0x80 | 0x100))   # miss, dodge, parry, evade, immune

    def test_the_bindings(self):
        ability = "spell_custom_corrupted_bear_form_ability"
        self.assertEqual(self.scripts, {
            (FIRST, "spell_custom_corrupted_bear_form_enchant"), (FIRST, kit.BEAR_GATE_SCRIPT),
            (P.MAUL, ability), (P.MANGLE_BEAR, ability), (P.SPELL_CORRUPTED_STRIKE, kit.STRIKE_HIT_SCRIPT)})
        text = SCRIPT.read_text()
        for name in ("spell_custom_corrupted_bear_form_enchant", ability):
            self.assertIn(f"RegisterSpellScript({name});", text)

    def test_no_class_mask_and_no_family(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertFalse(raw.get("SpellClassSet"), spell_id)
            for key in raw:
                if "ClassMask" in key:
                    self.assertFalse(raw[key], (spell_id, key))

    def test_lints_and_texts(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])
        for spell in entries:
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS", "")), 550, spell["id"])


if __name__ == "__main__":
    unittest.main()
