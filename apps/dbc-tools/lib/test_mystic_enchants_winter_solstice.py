"""
Classless enchants W2, Winter Solstice: the spells `source/world/mystic_enchants_winter_solstice.py` declares and the
definition `lib/mystic_enchants_w2/winter_solstice.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w2 import winter_solstice as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_winter_solstice.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantWinterSolstice.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_winter_solstice.cpp"
FIRST, LAST = 226640, 226659

ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ICON_ICE_LANCE_TRIPLE = 186
FROST_ARCANE = 16 | 64


def header_value(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", HEADER.read_text())
    assert match, name
    return int(match.group(1))


class WinterSolsticeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.procs = {row["SpellId"]: row for row in cls.reg.spell_procs}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (31, FIRST, 79221))
        self.assertEqual(P.SPELL_WINTER_SOLSTICE_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_ids_match_the_header(self):
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                self.assertEqual(header_value(name), value, name)
        for name, value in (("SPELL_FROSTBOLT", P.FROSTBOLT), ("SPELL_ICE_LANCE", P.ICE_LANCE),
                            ("SPELL_STARSURGE", P.STARSURGE),
                            ("SPELL_FINGERS_OF_FROST_CHARGES", P.FINGERS_OF_FROST_CHARGES)):
            self.assertEqual(header_value(name), value, name)
        for name, value in (("MAX_STACKS", P.MAX_STACKS), ("STACKS_PER_CHARGE", P.STACKS_PER_CHARGE),
                            ("MAX_FINGERS_CHARGES", P.MAX_FINGERS_CHARGES)):
            self.assertEqual(header_value(name), value, name)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})
        # Only the enchant's own spells are bound: no stock spell gets a second script.
        self.assertEqual({spell_id for spell_id, _ in self.scripts}, {P.SPELL_WINTER_SOLSTICE_AURA, P.SPELL_COMET})

    def test_the_row_is_every_direct_hit_of_any_family(self):
        (row,) = self.procs.values()
        self.assertEqual(row["SpellId"], P.SPELL_WINTER_SOLSTICE_AURA)
        # Family 0, no mask, no school: Mage and Druid spells and twins of any family reach CheckProc (OriginalOf).
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"], row["SchoolMask"]), (0, 0, 0, 0, 0))
        # Direct hits only, phase HIT (a miss neither stacks nor spends), triggered casts kept out (the Comet).
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"],
                          row["AttributesMask"]), (0x10000, 1, 2, 0, 0))

    def test_winter_sky_stacks_to_five_for_fifteen_seconds(self):
        sky = self.spells[P.SPELL_WINTER_SKY]
        raw = sky["raw_overrides"]
        self.assertEqual(sky["duration_ms"], P.STACK_DURATION_S * 1000)
        self.assertEqual(raw["CumulativeAura"], P.MAX_STACKS)
        self.assertEqual((P.MAX_STACKS, P.STACK_DURATION_S), (5, 15))
        self.assertEqual(raw["SpellClassSet"], 0)

    def test_the_comet_is_a_copy_like_hit(self):
        comet = self.spells[P.SPELL_COMET]
        raw = comet["raw_overrides"]
        self.assertEqual(comet["school"], FROST_ARCANE)
        # Class set 0: no Mage or Druid modifier, and Fingers of Frost's family-3 spend row never sees it.
        self.assertEqual(raw["SpellClassSet"], 0)
        self.assertTrue(raw["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS)
        target, splash, stacks = comet["_spell"].effects
        self.assertEqual((target.sp_potency, splash.sp_potency), (30.0, 15.0))
        self.assertEqual(splash.sp_potency * 2, target.sp_potency)
        self.assertEqual((splash.implicit_target_a, splash.implicit_target_b, splash.radius_yards), (53, 16, 8.0))
        self.assertEqual(target.implicit_target_a, 6)
        self.assertEqual(int(stacks.type), 3)    # DUMMY: carries the stacks spent

    def test_nothing_is_an_added_spell(self):
        # The Comet must not count as Starsurge, Frostbolt or Ice Lance for any OriginalOf site.
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_no_spell_uses_the_ice_lance_icon(self):
        for spell_id, spell in self.spells.items():
            self.assertNotEqual(spell["spell_icon_id"], ICON_ICE_LANCE_TRIPLE, spell_id)

    def test_lints(self):
        built = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(built), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(built), [])
        self.assertEqual(lint.check_custom_equipped_item_class(built), [])
        self.assertEqual(lint.check_potency_defense_type(built, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_clauses(self):
        (enchant,) = P.ENCHANTS
        comet, fingers = enchant.clauses
        frost = T.any_of(116, 30455)
        # Starsurge first (the key ability); the Fingers of Frost talent only for the charges.
        self.assertEqual(comet.requires, T.all_of(200333, frost))
        self.assertEqual(fingers.requires, T.all_of(44543, 200333, frost))
        self.assertEqual((comet.aura, fingers.aura), (0, 0))

    def test_the_clauses_match_the_header(self):
        self.assertEqual((header_value("CLAUSE_COMET"), header_value("CLAUSE_FINGERS")), (1, 2))


if __name__ == "__main__":
    unittest.main()
