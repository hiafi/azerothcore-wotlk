"""
Classless enchants W1, Frost Bomb: the spells `source/world/mystic_enchants_frost_bomb.py` declares and the definition
`lib/mystic_enchants_w1/frost_bomb.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w1 import frost_bomb as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_frost_bomb.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantFrostBomb.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_frost_bomb.cpp"
FIRST, LAST = 226540, 226559

FROST = 16
SCHOOL_DAMAGE, DUMMY_EFFECT, APPLY_AURA = 2, 3, 6
AURA_DUMMY, AURA_MOD_CASTING_SPEED_NOT_STACK = 4, 65
ICE_LANCE_ICON = 186
FAMILY_MAGE = 3
ATTR3_DOT_STACKING_RULE = 0x80
LINE_MAGE_FROST = 6
TARGET_DEST_TARGET_ENEMY, TARGET_DEST_DEST, TARGET_UNIT_DEST_AREA_ENEMY = 53, 87, 16


class FrostBombTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (18, FIRST, 79216))
        self.assertEqual(P.SPELL_FROST_BOMB_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 5)))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_bomb_is_the_rulings_spell(self):
        bomb = self.spells[P.SPELL_FROST_BOMB]
        self.assertEqual((bomb["school"], bomb["cast_time_ms"], bomb["cooldown_ms"], bomb["mana_cost_pct"],
                          bomb["range_yards"], bomb["duration_ms"]), (FROST, 0, 10000, 12, 40.0, 6000))
        self.assertEqual((bomb["effect1"]["type"], bomb["effect1"]["apply_aura"]), (APPLY_AURA, AURA_DUMMY))
        # EFFECT_0 counts the Water Elemental cuts: it must start at 0
        self.assertEqual((bomb["effect1"]["base_points"], bomb["effect1"]["die_sides"]), (0, 0))
        self.assertTrue(self.raw(P.SPELL_FROST_BOMB, "AttributesEx3") & ATTR3_DOT_STACKING_RULE)
        self.assertEqual(self.raw(P.SPELL_FROST_BOMB, "StartRecoveryTime"), 1500)

    def test_no_mage_modifier_or_ice_lance_rule_reaches_the_bomb(self):
        self.assertEqual(self.raw(P.SPELL_FROST_BOMB, "SpellClassSet"), FAMILY_MAGE)
        for word in "123":
            self.assertFalse(self.raw(P.SPELL_FROST_BOMB, f"SpellClassMask_{word}"))
        for spell_id, spell in self.spells.items():
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON, spell_id)
        for spell_id in (P.SPELL_FROST_BOMB_WAVE, P.SPELL_FROST_BOMB_BLAST, P.SPELL_FROST_BOMB_HASTE):
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0, spell_id)

    def test_the_wave_and_the_explosion(self):
        wave, blast = self.spells[P.SPELL_FROST_BOMB_WAVE], self.spells[P.SPELL_FROST_BOMB_BLAST]
        self.assertEqual((wave["school"], blast["school"]), (FROST, FROST))
        self.assertEqual((wave["effect1"]["type"], wave["effect1"]["_potency"]["total_potency"]),
                         (SCHOOL_DAMAGE, P.WAVE_POTENCY))
        self.assertEqual((blast["effect1"]["type"], blast["effect1"]["_potency"]["total_potency"]),
                         (SCHOOL_DAMAGE, P.BLAST_POTENCY))
        self.assertEqual((wave["effect1"]["implicit_target_a"], wave["effect1"]["implicit_target_b"],
                          wave["effect1"]["radius_yards"]),
                         (TARGET_DEST_TARGET_ENEMY, TARGET_UNIT_DEST_AREA_ENEMY, 8.0))
        self.assertEqual((blast["effect1"]["implicit_target_a"], blast["effect1"]["implicit_target_b"],
                          blast["effect1"]["radius_yards"]),
                         (TARGET_DEST_DEST, TARGET_UNIT_DEST_AREA_ENEMY, 10.0))
        # the cuts left are read raw by the script: no die, or the cast value would be one lower
        self.assertEqual((blast["effect2"]["type"], blast["effect2"]["die_sides"]), (DUMMY_EFFECT, 0))
        for spell_id in (P.SPELL_FROST_BOMB_WAVE, P.SPELL_FROST_BOMB_BLAST):
            self.assertGreater(self.spells[spell_id]["range_yards"], 0, spell_id)       # else its cast fails silently
            self.assertEqual(self.raw(spell_id, "DefenseType"), 1, spell_id)            # else no spell power

    def test_the_haste_stacks(self):
        haste = self.spells[P.SPELL_FROST_BOMB_HASTE]
        self.assertFalse(haste["attributes"] & kit.ATTR0_PASSIVE)
        self.assertEqual((haste["effect1"]["apply_aura"], haste["effect1"]["base_points"] + 1),
                         (AURA_MOD_CASTING_SPEED_NOT_STACK, 1))
        self.assertEqual((haste["duration_ms"], self.raw(P.SPELL_FROST_BOMB_HASTE, "CumulativeAura")), (15000, 10))
        unsaved = {r["spell_id"] for r in self.reg.custom_attrs if r["attributes"] & kit.ATTR0_CU_AURA_CANNOT_BE_SAVED}
        self.assertEqual(unsaved, {P.SPELL_FROST_BOMB_AURA, P.SPELL_FROST_BOMB, P.SPELL_FROST_BOMB_HASTE})

    def test_no_spell_modifies_or_procs_off_other_spells(self):
        self.assertEqual(self.reg.spell_procs, [])
        for spell_id in self.spells:
            self.assertFalse(self.raw(spell_id, "ProcTypeMask"), spell_id)
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_taught_spell(self):
        (bomb,) = P.ADDED_SPELLS
        self.assertEqual((bomb.spell, bomb.original, bomb.taught, bomb.class_id), (P.SPELL_FROST_BOMB, 0, True, 8))
        lines = {row["skill_line"] for row in self.reg.skill_line_abilities if row["spell_id"] == P.SPELL_FROST_BOMB}
        self.assertIn(LINE_MAGE_FROST, lines)
        self.assertEqual(len(lines), 2)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_FROST_BOMB_AURA, "spell_enchant_frost_bomb_enchant"),
            (P.SPELL_FROST_BOMB, "spell_enchant_frost_bomb"), (P.SPELL_FROST_BOMB, "spell_enchant_frost_bomb_aura"),
            (P.SPELL_FROST_BOMB_WAVE, "spell_enchant_frost_bomb_damage"),
            (P.SPELL_FROST_BOMB_BLAST, "spell_enchant_frost_bomb_damage"),
            (P.FROSTBOLT, "spell_enchant_frost_bomb_wave"), (P.CONE_OF_COLD, "spell_enchant_frost_bomb_wave"),
            (P.DEEP_FREEZE, "spell_enchant_frost_bomb_wave")})
        script = SCRIPT.read_text()
        for _, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", script)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([c.requires for c in enchant.clauses],
                         [(), T.all_of(T.any_of(116, 120, 44572)), (), T.all_of(31687)])
        self.assertIn("Teaches you Frost Bomb", enchant.clauses[0].text)
        self.assertIn("immune", enchant.clauses[1].text)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_") or name in ("FROSTBOLT", "CONE_OF_COLD", "DEEP_FREEZE",
                                                     "SUMMON_WATER_ELEMENTAL"):
                self.assertRegex(header, rf"\b(SPELL_)?{name}\s*=\s*{value},")
        self.assertRegex(header, rf"WATER_ELEMENTAL_CUT_MS = {P.WATER_ELEMENTAL_CUT_S * 1000};")
        self.assertRegex(header, rf"WATER_ELEMENTAL_MAX_CUTS = "
                                 rf"{P.WATER_ELEMENTAL_CUT_MAX_S // P.WATER_ELEMENTAL_CUT_S};")
        self.assertEqual(len(re.findall(r"\bCLAUSE_[A-Z_]+\s*=", header)), len(P.ENCHANTS[0].clauses))


if __name__ == "__main__":
    unittest.main()
