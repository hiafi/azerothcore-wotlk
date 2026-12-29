"""
Classless enchants W9, Seed of Life: the spells `source/world/mystic_enchants_seed_of_life.py` declares and the
definition `lib/mystic_enchants_w9/seed_of_life.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import AuraType, School, registry  # noqa: E402
from lib.mystic_enchants_types import all_of, any_of  # noqa: E402
from lib.mystic_enchants_w9 import seed_of_life as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_seed_of_life.py"
FIRST, LAST = 227960, 227979


class SeedOfLifeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.typed = {s["id"]: s["_spell"] for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (88, FIRST, 79301))
        self.assertEqual(P.SPELL_SEED_OF_LIFE_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_each_clause_needs_its_own_kit(self):
        plant, bloom = P.ENCHANTS[0].clauses
        self.assertEqual(plant.requires, all_of(any_of(P.REJUVENATION, P.REGROWTH)))
        self.assertEqual(bloom.requires, all_of(P.BLOOM))
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_seed(self):
        seed = self.typed[P.SPELL_SEED_OF_LIFE_HOT]
        (tick,) = seed.effects
        self.assertEqual((int(tick.apply_aura), tick.amplitude, tick.sp_potency, tick.potency_kind),
                         (int(AuraType.PERIODIC_HEAL), 3000, 1.5, "heal_periodic"))
        self.assertEqual((seed.duration_ms, int(seed.school), seed.range_yards), (12000, int(School.NATURE), 100.0))
        raw = self.spells[P.SPELL_SEED_OF_LIFE_HOT]["raw_overrides"]
        self.assertEqual((raw["CumulativeAura"], raw["DefenseType"]), (8, 1))

    def test_the_seed_is_a_druid_spell_that_no_mask_reaches(self):
        # Family 0 would read as an item's heal over time; with a bit, druid talents would reach it or a seed plant one.
        raw = self.spells[P.SPELL_SEED_OF_LIFE_HOT]["raw_overrides"]
        self.assertEqual(raw["SpellClassSet"], 7)
        self.assertFalse(any(raw.get(f"SpellClassMask_{n}") for n in (1, 2, 3)))

    def test_the_proc_row(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SpellFamilyName"], row["ProcFlags"], row["SpellPhaseMask"]),
                         (FIRST, 7, 0x40000, 2))
        self.assertEqual((row["SpellFamilyMask0"], row["SpellFamilyMask1"], row["SpellFamilyMask2"]), (0x50, 0, 0))
        # No heal type: a tick that a heal absorb eats still plants.
        self.assertEqual((row["SpellTypeMask"], row["HitMask"], row["Chance"], row["Cooldown"]), (0, 0, 100, 0))

    def test_the_numbers_are_on_the_aura(self):
        aura = self.spells[FIRST]
        self.assertEqual([aura[f"effect{n}"]["base_points"] + aura[f"effect{n}"]["die_sides"] for n in (1, 2)],
                         [10, 1])
        plant, bloom = P.ENCHANTS[0].clauses
        for text in ("every 3 sec for 12 sec", "up to 8 times"):
            self.assertIn(text, plant.text)
        for text in ("10% more per seed", "takes 1 sec off"):
            self.assertIn(text, bloom.text)

    def test_the_scripts_and_the_core_ids(self):
        scripts = sorted((row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names)
        self.assertEqual(scripts, [(200560, "spell_custom_seed_of_life_bloom"),
                                   (200561, "spell_custom_seed_of_life_bloom"), (FIRST, "spell_custom_seed_of_life")])
        src = TOOL_ROOT.parents[1] / "src" / "server"
        cpp = (src / "scripts" / "Custom" / "custom_enchant_seed_of_life.cpp").read_text(encoding="utf-8")
        for _, name in scripts:
            self.assertIn(f"RegisterSpellScript({name});", cpp)
        header = (src / "game" / "Entities" / "Player" / "EnchantSeedOfLife.h").read_text(encoding="utf-8")
        self.assertRegex(header, rf"SPELL_SEED_OF_LIFE_HOT\s*=\s*{P.SPELL_SEED_OF_LIFE_HOT}\b")


if __name__ == "__main__":
    unittest.main()
