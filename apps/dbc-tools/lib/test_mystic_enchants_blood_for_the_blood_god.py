"""
Classless enchants W4, Blood for the Blood God: the spells `source/world/mystic_enchants_blood_for_the_blood_god.py`
declares and the definition `lib/mystic_enchants_w4/blood_for_the_blood_god.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w4 import blood_for_the_blood_god as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_blood_for_the_blood_god.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantBloodForTheBloodGod.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_blood_for_the_blood_god.cpp"
FIRST, LAST = 227150, 227169

PHYSICAL = 1
SCHOOL_DAMAGE, DUMMY_EFFECT, APPLY_AURA = 2, 3, 6
AURA_DUMMY = 4
TARGET_UNIT_SRC_AREA_ENEMY, TARGET_SRC_CASTER = 15, 22
ICE_LANCE_ICON = 186
DMG_CLASS_MELEE = 2


class BloodForTheBloodGodTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (55, FIRST, 79253))
        self.assertEqual(P.SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA, FIRST)
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2])

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_stacks(self):
        bathe = self.spells[P.SPELL_BATHE_IN_BLOOD]
        self.assertFalse(bathe["attributes"] & kit.ATTR0_PASSIVE)
        self.assertEqual((bathe["effect1"]["type"], bathe["effect1"]["apply_aura"]), (APPLY_AURA, AURA_DUMMY))
        self.assertEqual((bathe["duration_ms"], self.raw(P.SPELL_BATHE_IN_BLOOD, "CumulativeAura")), (60000, 30))
        self.assertTrue(self.raw(P.SPELL_BATHE_IN_BLOOD, "AttributesEx3") & kit.ATTR3_SUPPRESS_CASTER_PROCS)
        unsaved = {r["spell_id"] for r in self.reg.custom_attrs if r["attributes"] & kit.ATTR0_CU_AURA_CANNOT_BE_SAVED}
        self.assertEqual(unsaved, {P.SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA, P.SPELL_BATHE_IN_BLOOD})

    def test_favor_of_the_soulflayer(self):
        favor = self.spells[P.SPELL_FAVOR_OF_THE_SOULFLAYER]
        hit, carrier = favor["effect1"], favor["effect2"]
        self.assertEqual(favor["school"], PHYSICAL)
        self.assertEqual(hit["type"], SCHOOL_DAMAGE)
        # decision 2: attack power only, 15% per stack
        potency = hit["_potency"]
        self.assertEqual((potency["total_potency"], potency["kind"]), (P.FAVOR_POTENCY_PER_STACK, "direct"))
        self.assertGreater(potency["ap_coefficient"], 0)
        self.assertEqual(potency["sp_coefficient"], 0)
        self.assertEqual((hit["implicit_target_a"], hit["implicit_target_b"], hit["radius_yards"]),
                         (TARGET_SRC_CASTER, TARGET_UNIT_SRC_AREA_ENEMY, 8.0))
        # the stacks spent are read raw by the script: no die, or the cast value would be one lower; no unit target,
        # or the caster would take the OnHit
        self.assertEqual((carrier["type"], carrier["die_sides"], carrier["implicit_target_a"]),
                         (DUMMY_EFFECT, 0, TARGET_SRC_CASTER))
        self.assertEqual(self.raw(P.SPELL_FAVOR_OF_THE_SOULFLAYER, "DefenseType"), DMG_CLASS_MELEE)
        self.assertEqual(self.raw(P.SPELL_FAVOR_OF_THE_SOULFLAYER, "SpellLevel"), 50)
        # like Dragon Fury 227112: no dodge, parry or block, and no caster procs per enemy hit
        self.assertTrue(favor["attributes"] & 0x00200000)
        self.assertTrue(self.raw(P.SPELL_FAVOR_OF_THE_SOULFLAYER, "AttributesEx3") & kit.ATTR3_SUPPRESS_CASTER_PROCS)

    def test_class_sets_and_icons(self):
        for spell_id in self.spells:
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0, spell_id)
            for word in "123":
                self.assertFalse(self.raw(spell_id, f"SpellClassMask_{word}"), spell_id)
            self.assertNotEqual(self.spells[spell_id]["spell_icon_id"], ICE_LANCE_ICON, spell_id)
        self.assertEqual(self.spells[P.SPELL_BATHE_IN_BLOOD]["spell_icon_id"], P.ICON_BATHE_IN_BLOOD)
        self.assertEqual(self.spells[P.SPELL_FAVOR_OF_THE_SOULFLAYER]["spell_icon_id"], P.ICON_FAVOR)
        self.assertEqual(self.raw(P.SPELL_FAVOR_OF_THE_SOULFLAYER, "SpellVisualID_1"), P.VISUAL_FAVOR)

    def test_no_spell_modifies_or_procs_off_other_spells(self):
        self.assertEqual(self.reg.spell_procs, [])
        for spell_id in self.spells:
            self.assertFalse(self.raw(spell_id, "ProcTypeMask"), spell_id)
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_nothing_is_taught(self):
        self.assertEqual(P.ADDED_SPELLS, ())
        self.assertEqual(self.reg.skill_line_abilities, [])

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA, "spell_enchant_blood_for_the_blood_god_enchant"),
            (P.SPELL_FAVOR_OF_THE_SOULFLAYER, "spell_enchant_favor_of_the_soulflayer"),
            (P.EVISCERATE, "spell_enchant_bathe_in_blood"), (P.ENVENOM, "spell_enchant_bathe_in_blood"),
            (P.DEADLY_THROW, "spell_enchant_bathe_in_blood"),
            (P.HUNGER_FOR_BLOOD, "spell_enchant_blood_for_the_blood_god_spend")})
        script = SCRIPT.read_text()
        for _, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", script)

    def test_the_clause(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        # the key ability first
        self.assertEqual(clause.requires, T.all_of(51662, T.any_of(2098, 32645, 26679)))
        for words in ("20% chance per combo point", "up to 30", "60 sec", "can no longer be refreshed",
                      "Hunger for Blood consumes", "8 yards"):
            self.assertIn(words, clause.text)
        self.assertNotIn("colour", clause.text.lower())
        self.assertEqual(enchant.icon, P.TEXTURE)

    def test_the_tooltips(self):
        for spell_id in self.spells:
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                text = self.raw(spell_id, column) or ""
                self.assertLessEqual(len(text), 550, (spell_id, column))
        # the potency text, expanded on attack power
        for spell_id, column in ((P.SPELL_FAVOR_OF_THE_SOULFLAYER, "Description_Lang_enUS"),
                                 (P.SPELL_BATHE_IN_BLOOD, "AuraDescription_Lang_enUS"),
                                 (P.SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA, "Description_Lang_enUS")):
            self.assertIn("$AP", self.raw(spell_id, column), spell_id)
            self.assertNotIn("$SP", self.raw(spell_id, column), spell_id)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name in ("SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA", "SPELL_BATHE_IN_BLOOD", "SPELL_FAVOR_OF_THE_SOULFLAYER"):
            self.assertRegex(header, rf"\b{name}\s*=\s*{getattr(P, name)},")
        for name in ("EVISCERATE", "ENVENOM", "DEADLY_THROW", "HUNGER_FOR_BLOOD"):
            self.assertRegex(header, rf"\bSPELL_{name}\s*=\s*{getattr(P, name)},")
        self.assertRegex(header, rf"CHANCE_PCT_PER_POINT = {P.CHANCE_PCT_PER_POINT};")
        self.assertRegex(header, rf"MAX_STACKS = {P.MAX_STACKS};")
        self.assertEqual(len(re.findall(r"\bCLAUSE_[A-Z_]+\s*=", header)), len(P.ENCHANTS[0].clauses))


if __name__ == "__main__":
    unittest.main()
