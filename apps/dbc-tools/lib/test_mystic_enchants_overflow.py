"""
Classless enchants W9, Overflow: the spells `source/world/mystic_enchants_overflow.py` declares and the definition
`lib/mystic_enchants_w9/overflow.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import AuraType, SpellModOp, registry  # noqa: E402
from lib.mystic_enchants_types import all_of  # noqa: E402
from lib.mystic_enchants_w9 import overflow as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_overflow.py"
FIRST, LAST = 227980, 227999


class OverflowTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (89, FIRST, 79302))
        self.assertEqual(P.SPELL_OVERFLOW_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_one_clause_needs_both_heals(self):
        (clause,) = P.ENCHANTS[0].clauses
        self.assertEqual(clause.requires, all_of(P.HEALING_TOUCH, P.CHAIN_HEAL))
        self.assertIn("50% more", clause.text)
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_buffs(self):
        self.assertEqual(sorted(self.spells), [FIRST, P.SPELL_FLOWING, P.SPELL_OVERFLOW_BUFF])
        flowing, buff = self.spells[P.SPELL_FLOWING], self.spells[P.SPELL_OVERFLOW_BUFF]
        self.assertEqual((flowing["duration_ms"], buff["duration_ms"]), (15000, 15000))
        self.assertEqual(flowing["raw_overrides"]["CumulativeAura"], P.CASTS_PER_OVERFLOW)
        self.assertFalse(buff["raw_overrides"].get("CumulativeAura"))

    def test_the_bonus_reaches_chain_heal_only(self):
        buff = self.spells[P.SPELL_OVERFLOW_BUFF]
        raw, effect = buff["raw_overrides"], buff["_spell"].effects[0]
        self.assertEqual((int(effect.apply_aura), effect.misc_value, effect.base_points + 1),
                         (int(AuraType.ADD_PCT_MODIFIER), int(SpellModOp.DAMAGE), 50))
        self.assertEqual((raw["SpellClassSet"], raw["EffectSpellClassMaskA_1"], raw["ProcCharges"]), (11, 0x100, 1))
        for column in ("EffectSpellClassMaskA_2", "EffectSpellClassMaskA_3", "SpellClassMask_1", "SpellClassMask_2",
                       "SpellClassMask_3"):
            self.assertFalse(raw.get(column), column)

    def test_the_proc_rows(self):
        rows = {row["SpellId"]: row for row in self.reg.spell_procs}
        self.assertEqual(sorted(rows), [FIRST, P.SPELL_OVERFLOW_BUFF])
        for spell_id, family, mask, attributes, charges in (
                (FIRST, 7, 0x20, 0, 0), (P.SPELL_OVERFLOW_BUFF, 11, 0x100, 8, 1)):
            row = rows[spell_id]
            self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                              row["SpellFamilyMask2"]), (family, mask, 0, 0))
            # Once per cast, never a triggered one.
            self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]),
                             (0x4000, 7, 1, 0))
            self.assertEqual((row["AttributesMask"], row["Chance"], row["Charges"]), (attributes, 100, charges))

    def test_the_scripts_and_the_core_ids(self):
        scripts = [(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names]
        self.assertEqual(sorted(scripts), [(P.CHAIN_HEAL, "spell_custom_overflow_chain_heal"),
                                           (FIRST, "spell_custom_overflow")])
        src = TOOL_ROOT.parents[1] / "src" / "server"
        cpp = (src / "scripts" / "Custom" / "custom_enchant_overflow.cpp").read_text(encoding="utf-8")
        for _, name in scripts:
            self.assertIn(f"RegisterSpellScript({name});", cpp)
        header = (src / "game" / "Entities" / "Player" / "EnchantOverflow.h").read_text(encoding="utf-8")
        for name in ("SPELL_OVERFLOW_AURA", "SPELL_FLOWING", "SPELL_OVERFLOW_BUFF", "CASTS_PER_OVERFLOW"):
            self.assertRegex(header, rf"\b{name}\s*= {getattr(P, name)}\b")


if __name__ == "__main__":
    unittest.main()
