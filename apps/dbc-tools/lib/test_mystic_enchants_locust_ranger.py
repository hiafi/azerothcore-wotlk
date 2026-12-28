"""
Classless enchants W5, Locust Ranger: the spells `source/world/mystic_enchants_locust_ranger.py` declares and the
definition `lib/mystic_enchants_w5/locust_ranger.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_types import KIND_SPELL  # noqa: E402
from lib.mystic_enchants_w5 import locust_ranger as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_locust_ranger.py"
HEADER = TOOL_ROOT.parents[1] / "src" / "server" / "game" / "Entities" / "Player" / "EnchantLocustRanger.h"
FIRST, LAST = 227270, 227289
FAMILY_HUNTER = 9
STEADY_SHOT_D2 = 0x20000000
INTERRUPT_FLAG_MOVEMENT = 0x1
ATTR0_USES_RANGED_SLOT = 0x2
ADD_FLAT_MODIFIER, ADD_PCT_MODIFIER = 107, 108
SPELLMOD_DAMAGE, SPELLMOD_CRITICAL_CHANCE, SPELLMOD_NOT_LOSE_CASTING_TIME = 0, 7, 9
ICON_TRIPLE_DAMAGE = 186  # the Ice Lance trap
AURA_TEXT_LIMIT = 550


class LocustRangerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.header = HEADER.read_text(encoding="utf-8")

    def _raw(self, spell_id):
        return self.spells[spell_id]["raw_overrides"]

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (61, FIRST, 79259))
        self.assertEqual(P.SPELL_LOCUST_RANGER_AURA, FIRST)
        self.assertEqual((P.SPELL_LOCUST_SHOT, P.SPELL_LOCUST_SHOT_TALENTS), (FIRST + 1, FIRST + 2))

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(set(self.spells), {FIRST, P.SPELL_LOCUST_SHOT, P.SPELL_LOCUST_SHOT_TALENTS})
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        shot, chimera = enchant.clauses
        self.assertEqual([[(r.kind, r.value) for r in g] for g in shot.requires], [[(KIND_SPELL, P.CHIMERA_SHOT)]])
        self.assertEqual(shot.aura, P.SPELL_LOCUST_SHOT_TALENTS)
        # The key ability first: Chimera Shot, then Serpent Sting.
        self.assertEqual([[(r.kind, r.value) for r in g] for g in chimera.requires],
                         [[(KIND_SPELL, P.CHIMERA_SHOT)], [(KIND_SPELL, P.SERPENT_STING)]])
        self.assertEqual(chimera.aura, 0)
        for clause in enchant.clauses:
            self.assertNotIn('Requires', clause.text)
        self.assertIn('bow, gun or crossbow', shot.text)

    def test_locust_shot_is_taught_on_the_hunter_tab(self):
        (added,) = P.ADDED_SPELLS
        self.assertEqual((added.enchant, added.spell, added.taught, added.class_id, added.original),
                         (61, P.SPELL_LOCUST_SHOT, True, P.HUNTER, 0))
        lines = {r["skill_line"] for r in self.reg.skill_line_abilities if r["spell_id"] == P.SPELL_LOCUST_SHOT}
        self.assertIn(P.LINE_HUNTER_MARKSMANSHIP, lines)
        self.assertEqual(len(lines), 2)

    def test_locust_shot_is_a_hunter_shot_on_its_own_bit(self):
        raw = self._raw(P.SPELL_LOCUST_SHOT)
        self.assertEqual(raw["SpellClassSet"], FAMILY_HUNTER)
        self.assertEqual((raw.get("SpellClassMask_1", 0), raw.get("SpellClassMask_2", 0),
                          raw.get("SpellClassMask_3", 0)), (0, P.LOCUST_SHOT_MASK_D1, 0))
        self.assertFalse(raw.get("SpellClassMask_3", 0) & STEADY_SHOT_D2)
        # The ranged weapon and ranged attack power (census B 1.1.1).
        self.assertEqual((raw["EquippedItemClass"], raw["EquippedItemSubclass"], raw["DefenseType"]), (2, 262156, 3))
        self.assertTrue(self.spells[P.SPELL_LOCUST_SHOT]["attributes"] & ATTR0_USES_RANGED_SLOT)
        self.assertEqual(raw["RangeIndex"], 114)
        self.assertEqual(self.spells[P.SPELL_LOCUST_SHOT]["range_yards"], 35.0)

    def test_locust_shot_casts_while_moving(self):
        spell = self.spells[P.SPELL_LOCUST_SHOT]
        raw = self._raw(P.SPELL_LOCUST_SHOT)
        self.assertFalse(raw["InterruptFlags"] & INTERRUPT_FLAG_MOVEMENT)
        self.assertEqual(raw["CastingTimeIndex"], 4)       # 1000 ms + the ranged-slot 500 = 1.5 sec
        self.assertEqual(spell["cast_time_ms"], P.CAST_MS)
        self.assertEqual(spell["cooldown_ms"], P.COOLDOWN_MS)
        self.assertEqual(spell.get("category", 0), 0)

    def test_locust_shot_damage_is_ranged_weapon_damage_as_nature(self):
        spell = self.spells[P.SPELL_LOCUST_SHOT]
        self.assertEqual(spell["school"], 8)                # Nature
        self.assertEqual(spell["effect2"]["base_points"] + 1, P.WEAPON_PCT)
        self.assertEqual(spell["effect2"]["_potency"]["kind"], "weapon")

    def test_the_copies_sit_on_the_locust_bit_only(self):
        aura = self.spells[P.SPELL_LOCUST_SHOT_TALENTS]
        raw = self._raw(P.SPELL_LOCUST_SHOT_TALENTS)
        self.assertEqual(raw["SpellClassSet"], FAMILY_HUNTER)
        expected = [(ADD_PCT_MODIFIER, SPELLMOD_DAMAGE), (ADD_FLAT_MODIFIER, SPELLMOD_CRITICAL_CHANCE),
                    (ADD_PCT_MODIFIER, SPELLMOD_NOT_LOSE_CASTING_TIME)]
        for index, (effect, (aura_type, op)) in enumerate(zip("ABC", expected), start=1):
            got = aura[f"effect{index}"]
            self.assertEqual((got["apply_aura"], got["misc_value"]), (aura_type, op))
            masks = tuple(raw.get(f"EffectSpellClassMask{effect}_{dword}", 0) for dword in (1, 2, 3))
            self.assertEqual(masks, (0, P.LOCUST_SHOT_MASK_D1, 0), effect)

    def test_the_copy_tables_match_the_header(self):
        for name, table in (("COPY_DAMAGE", P.COPY_DAMAGE), ("COPY_CRIT", P.COPY_CRIT),
                            ("COPY_PUSHBACK", P.COPY_PUSHBACK)):
            block = re.search(name + r"\s*=\s*\{\{(.*?)\}\};", self.header, re.S).group(1)
            entries = re.findall(r"\{\s*\{\s*(\d+),\s*(\d+),\s*(\d+)\s*\},\s*(\d+)\s*\}", block)
            self.assertEqual([(tuple(int(i) for i in e[:3]), int(e[3])) for e in entries],
                             [(tuple(ranks), effect) for ranks, effect in table], name)

    def test_the_header_numbers(self):
        for name, value in (("WEAPON_PCT", P.WEAPON_PCT), ("COOLDOWN_MS", P.COOLDOWN_MS),
                            ("CHIMERA_CUT_MS", P.CHIMERA_CUT_MS)):
            self.assertRegex(self.header, rf"{name} = {value};")
        self.assertIn(f"SPELL_CHIMERA_SHOT          = {P.CHIMERA_SHOT}", self.header)
        self.assertIn(f"SPELL_SERPENT_STING         = {P.SERPENT_STING}", self.header)

    def test_the_scripts(self):
        names = {(r["spell_id"], r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertIn((P.SPELL_LOCUST_SHOT, "spell_custom_locust_shot"), names)
        self.assertIn((P.SPELL_LOCUST_SHOT_TALENTS, "spell_custom_locust_shot_talents"), names)

    def test_icons_and_texts(self):
        for spell_id, spell in self.spells.items():
            self.assertNotEqual(spell["spell_icon_id"], ICON_TRIPLE_DAMAGE, spell_id)
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS", "")), AURA_TEXT_LIMIT)
        self.assertEqual(self.spells[P.SPELL_LOCUST_SHOT]["spell_icon_id"], P.ICON_LOCUST_SHOT)
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON_ENCHANT)


if __name__ == "__main__":
    unittest.main()
