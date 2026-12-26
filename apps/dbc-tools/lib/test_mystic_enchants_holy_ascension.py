"""
Classless enchants W3, Holy Ascension: the spells `source/world/mystic_enchants_holy_ascension.py` declares and the
definition `lib/mystic_enchants_w3/holy_ascension.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_types import KIND_SPELL, Requirement  # noqa: E402
from lib.mystic_enchants_w3 import holy_ascension as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_holy_ascension.py"
FIRST, LAST = 226820, 226839
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ICE_LANCE_ICON = 186
EFFECT_DUMMY = 3


def req(*spells):
    return tuple(Requirement(KIND_SPELL, s) for s in spells)


class HolyAscensionTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (43, FIRST, 79230))
        self.assertEqual(P.SPELL_HOLY_ASCENSION_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 4)))
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_no_class_set_and_no_triple_damage_icon(self):
        self.assertEqual(P.ADDED_SPELLS, ())
        for spell in self.spells.values():
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON)
            self.assertEqual(spell["raw_overrides"].get("SpellClassSet", 0), 0, spell["id"])

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        exorcism, holy_shock, light = enchant.clauses
        self.assertEqual(exorcism.requires, (req(P.HOLY_FIRE), req(P.EXORCISM)))
        self.assertEqual(holy_shock.requires, (req(P.HOLY_FIRE), req(P.HOLY_SHOCK)))
        self.assertEqual(light.requires, (req(P.SMITE), req(P.HOLY_FIRE), req(P.EXORCISM, P.HOLY_SHOCK)))

    def test_the_buff_holds_both_parts(self):
        buff = self.spells[P.SPELL_HOLY_ASCENSION_BUFF]
        self.assertEqual(buff["duration_ms"], P.DURATION_S * 1000)
        amounts = [buff[f"effect{i}"]["base_points"] + buff[f"effect{i}"]["die_sides"] for i in (1, 2)]
        self.assertEqual(amounts, [P.EXORCISM_BONUS_PCT, P.HOLY_SHOCK_CRIT_PCT])
        light = self.spells[P.SPELL_LIGHT_OF_THE_ASCENDED]
        self.assertEqual(light["effect1"]["base_points"] + light["effect1"]["die_sides"], P.LIGHT_BONUS_PCT)
        self.assertEqual(light["duration_ms"], P.LIGHT_DURATION_S * 1000)

    def test_the_wave_takes_its_damage_as_passed_and_sets_nothing_off(self):
        wave = self.spells[P.SPELL_ASCENDED_WAVE]
        self.assertEqual(wave["school"], 0x2)
        effect2 = wave["effect2"]
        self.assertEqual((effect2["type"], effect2["base_points"], effect2["die_sides"]), (EFFECT_DUMMY, 0, 0))
        self.assertTrue(wave["raw_overrides"]["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertGreater(wave["range_yards"], 100)
        self.assertEqual(wave["category"], 0)

    def test_the_row_is_every_holy_cast_of_any_family(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SchoolMask"], row["SpellFamilyName"], row["ProcFlags"],
                          row["SpellPhaseMask"], row["AttributesMask"]),
                         (FIRST, 0x2, 0, 0x10000, 1, 0))

    def test_the_texts_fit(self):
        for spell in self.spells.values():
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS", "")), 550)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (FIRST, "spell_custom_holy_ascension_enchant"),
            (P.SPELL_ASCENDED_WAVE, "spell_custom_holy_ascension_wave"),
            (P.EXORCISM, "spell_custom_holy_ascension_exorcism"),
            (P.HOLY_SHOCK_DAMAGE, "spell_custom_holy_ascension_holy_shock"),
            (P.SMITE, "spell_custom_holy_ascension_smite"),
        })


if __name__ == "__main__":
    unittest.main()
