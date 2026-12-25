"""
Classless enchants W1, Snowblind: the spells `source/world/mystic_enchants_snowblind.py` declares and the definition
`lib/mystic_enchants_w1/snowblind.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w1 import snowblind as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_snowblind.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantSnowblind.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_snowblind.cpp"
FIRST, LAST = 226460, 226479

ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ATTR3_DOT_STACKING_RULE = 0x80
ICON_ICE_LANCE_TRIPLE = 186


def header_value(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", HEADER.read_text())
    assert match, name
    return int(match.group(1))


class SnowblindTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.procs = {row["SpellId"]: row for row in cls.reg.spell_procs}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (14, FIRST, 79212))
        self.assertEqual(P.SPELL_SNOWBLIND_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_ids_match_the_header(self):
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                self.assertEqual(header_value(name), value, name)

    def test_the_shatter_spells_match_the_header(self):
        body = re.search(r"IsShatterSpell\(uint32 originalId\)\s*{(.*?)}", HEADER.read_text(), re.S).group(1)
        names = re.findall(r"== (SPELL_\w+)", body)
        self.assertEqual({header_value(name) for name in names}, set(P.SHATTER_SPELLS))

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_the_prism_row_is_frostbolt_and_cone_of_cold_hits(self):
        row = self.procs[P.SPELL_SNOWBLIND_AURA]
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (3, 0x220, 0, 0))
        # Direct hits only (not periodic), phase HIT so each enemy hit gets one, triggered casts kept out.
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["AttributesMask"]),
                         (0x10000, 1, 2, 0))

    def test_the_shatter_row_is_a_direct_holy_crit(self):
        row = self.procs[P.SPELL_SNOWBLIND_SHATTER_AURA]
        self.assertEqual((row["SpellFamilyName"], row["SchoolMask"]), (0, 2))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"],
                          row["AttributesMask"]), (0x10000, 1, 2, 2, 0))

    def test_the_prism_is_a_frost_dot_per_caster(self):
        prism = self.spells[P.SPELL_ICE_PRISM]
        raw = prism["raw_overrides"]
        self.assertEqual(prism["duration_ms"], P.PRISM_DURATION_S * 1000)
        self.assertEqual(raw["SpellClassSet"], 0)
        self.assertTrue(raw["AttributesEx3"] & ATTR3_DOT_STACKING_RULE)
        (effect,) = prism["_spell"].effects
        self.assertEqual(effect.amplitude, P.PRISM_TICK_S * 1000)
        self.assertEqual(effect.sp_potency * (P.PRISM_DURATION_S // P.PRISM_TICK_S), P.PRISM_POTENCY)

    def test_the_shatter_suppresses_the_casters_procs(self):
        shatter = self.spells[P.SPELL_ICE_PRISM_SHATTER]
        raw = shatter["raw_overrides"]
        self.assertEqual(raw["SpellClassSet"], 0)
        self.assertTrue(raw["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS)
        (effect,) = shatter["_spell"].effects
        self.assertEqual((effect.sp_potency, effect.radius_yards), (P.SHATTER_POTENCY, float(P.SHATTER_RADIUS)))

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
        prism, shatter = enchant.clauses
        frost = T.any_of(116, 120)
        self.assertEqual(prism.requires, T.all_of(frost))
        self.assertEqual(shatter.requires, T.all_of(T.any_of(585, 14914, 47540, 879, 20473, 200223), frost))
        self.assertEqual((prism.aura, shatter.aura), (0, P.SPELL_SNOWBLIND_SHATTER_AURA))


if __name__ == "__main__":
    unittest.main()
