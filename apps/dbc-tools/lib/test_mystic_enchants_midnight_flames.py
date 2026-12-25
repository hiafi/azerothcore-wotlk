"""
Classless enchants W1, Midnight Flames: the spells `source/world/mystic_enchants_midnight_flames.py` declares and the
definition `lib/mystic_enchants_w1/midnight_flames.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w1 import midnight_flames as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_midnight_flames.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantMidnightFlames.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_midnight_flames.cpp"
FIRST, LAST = 226400, 226419

ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000


def header_value(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", HEADER.read_text())
    assert match, name
    return int(match.group(1))


class MidnightFlamesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (11, FIRST, 79209))
        self.assertEqual(P.SPELL_MIDNIGHT_FLAMES_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_names_the_same_ids_and_numbers(self):
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                self.assertEqual(header_value(name), value, name)
        self.assertEqual(header_value("MAX_STACKS"), P.MAX_STACKS)
        self.assertEqual(header_value("DIRECT_PCT_PER_STACK"), P.DIRECT_PCT_PER_STACK)
        for spell_id in P.KINDLING_TICKS + (P.PYROBLAST,):
            self.assertRegex(HEADER.read_text(), rf"= {spell_id},")

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})
        self.assertEqual(self.scripts, {(FIRST, "spell_custom_midnight_flames_tick"),
                                        (P.PYROBLAST, "spell_custom_midnight_flames_pyroblast")})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_only_the_four_dots_ticks_reach_the_script(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        # Periodic damage only (0x40000), so a direct hit of Immolate or Conflagrate adds nothing; phase HIT.
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["Chance"]),
                         (0x40000, 1, 2, 100))
        # Warlock: Corruption 0x2 | Immolate 0x4, Conflagrate 0x800000, Shadowflame's DoT 0x2 in the third word.
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (5, 0x6, 0x800000, 0x2))
        self.assertEqual(row["AttributesMask"], 0)
        self.assertEqual(self.spells[FIRST]["raw_overrides"]["ProcTypeMask"], 0x40000)

    def test_the_stacks_are_a_per_caster_debuff(self):
        kindling = self.spells[P.SPELL_SHADOW_KINDLING]
        raw = kindling["raw_overrides"]
        self.assertFalse(kindling["attributes"] & ATTR0_PASSIVE)
        self.assertEqual(raw["CumulativeAura"], 5)
        self.assertTrue(raw["AttributesEx3"] & 0x80)      # DOT_STACKING_RULE in this fork: one debuff per caster
        self.assertEqual(kindling["duration_ms"], 15000)
        effect = kindling["effect1"]
        self.assertEqual(effect["base_points"] + effect["die_sides"], 10)
        self.assertEqual(effect["implicit_target_a"], 6)
        self.assertGreater(kindling["range_yards"], 100)
        self.assertIn(P.SPELL_SHADOW_KINDLING, self.unsaved)

    def test_the_clause(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(11366, T.any_of(172, 348, 17962, 47897)))
        self.assertEqual(clause.aura, 0)
        self.assertNotIn("Requires", clause.text)

    def test_the_icons_are_not_ice_lance(self):
        for spell in self.spells.values():
            self.assertNotEqual(spell["spell_icon_id"], 186, spell["id"])


if __name__ == "__main__":
    unittest.main()
