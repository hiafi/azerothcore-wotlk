"""
Classless enchants W3, Legacy of the Arcanist: the spells `source/world/mystic_enchants_legacy_of_the_arcanist.py`
declares and the definition `lib/mystic_enchants_w3/legacy_of_the_arcanist.py`. The rules every enchant keeps are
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

from lib import lint, source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w3 import legacy_of_the_arcanist as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_legacy_of_the_arcanist.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantLegacyOfTheArcanist.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_legacy_of_the_arcanist.cpp"
FIRST, LAST = 226880, 226899

ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ICON_ICE_LANCE_TRIPLE = 186


def header_value(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", HEADER.read_text())
    assert match, name
    return int(match.group(1))


class LegacyOfTheArcanistTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.procs = {row["SpellId"]: row for row in cls.reg.spell_procs}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (46, FIRST, 79233))
        self.assertEqual(P.SPELL_LEGACY_OF_THE_ARCANIST_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_ids_match_the_header(self):
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                self.assertEqual(header_value(name), value, name)
        self.assertEqual(header_value("SPELL_ARCANE_MISSILE"), P.ARCANE_MISSILE)
        self.assertEqual(header_value("LIMIT_MS"), P.LIMIT_S * 1000)
        self.assertEqual(header_value("METEOR_NEARBY"), P.METEOR_NEARBY)
        # The header's school order is the definitions'.
        masks = re.search(r"SCHOOL_MASKS = \{([^}]*)\}", HEADER.read_text()).group(1)
        self.assertEqual([int(m, 16) for m in masks.split(",")], [school for _, _, school, _, _ in P.METEORS])

    def test_one_clause_with_no_requirement(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual((clause.requires, clause.aura), ((), 0))
        self.assertEqual(header_value("CLAUSE_METEORS"), 1)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        self.assertEqual(set(re.findall(r"RegisterSpellScript\((\w+)\);", code)), {name for _, name in self.scripts})
        meteors = {spell_id for spell_id, _, _, _, _ in P.METEORS}
        self.assertEqual({spell_id for spell_id, _ in self.scripts},
                         {P.SPELL_LEGACY_OF_THE_ARCANIST_AURA, P.ARCANE_MISSILE} | meteors)

    def test_the_row_is_every_direct_hit_of_any_family(self):
        (row,) = self.procs.values()
        self.assertEqual(row["SpellId"], P.SPELL_LEGACY_OF_THE_ARCANIST_AURA)
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"], row["SchoolMask"]), (0, 0, 0, 0, 0))
        # Direct hits only, phase HIT, triggered casts kept out (copies, cleaves, ticks, the Meteors).
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"],
                          row["AttributesMask"]), (0x10000, 1, 2, 0, 0))

    def test_the_meteors_are_copy_like_hits_of_their_school(self):
        looks = set()
        for spell_id, name, school, icon, visual in P.METEORS:
            meteor = self.spells[spell_id]
            raw = meteor["raw_overrides"]
            self.assertEqual((meteor["name"], meteor["school"], meteor["spell_icon_id"]), (name, school, icon))
            self.assertEqual(raw["SpellVisualID_1"], visual)
            self.assertNotEqual(icon, ICON_ICE_LANCE_TRIPLE)
            self.assertEqual(raw["SpellClassSet"], 0)
            self.assertTrue(raw["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS)
            target, splash = meteor["_spell"].effects
            self.assertEqual((target.sp_potency, splash.sp_potency), (40.0, 40.0))
            self.assertEqual(target.implicit_target_a, 6)
            self.assertEqual((splash.implicit_target_a, splash.implicit_target_b, splash.radius_yards), (53, 16, 8.0))
            looks.add(visual)
        self.assertEqual(len(looks), 4)

    def test_lints(self):
        built = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(built), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(built), [])
        self.assertEqual(lint.check_custom_equipped_item_class(built), [])
        self.assertEqual(lint.check_potency_defense_type(built, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_nothing_is_an_added_spell(self):
        self.assertEqual(P.ADDED_SPELLS, ())


if __name__ == "__main__":
    unittest.main()
