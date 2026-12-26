"""
Classless enchants W2, Twilight Paragon: the spells `source/world/mystic_enchants_twilight_paragon.py` declares and the
definition `lib/mystic_enchants_w2/twilight_paragon.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w2 import twilight_paragon as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_twilight_paragon.py"
CLASSES = TOOL_ROOT / "source" / "classes"
FIRST, LAST = 226680, 226699

SCHOOL_HOLY, SCHOOL_SHADOW = 2, 32
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY = 2, 3
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ICE_LANCE_ICON = 186


class AnyTrainer:
    """Lets the class packages load without the trainer tables: only their spell rows are read here."""
    existing_trainer_spells: dict = {}

    def trainer_problems(self, trainer_id: int) -> list[str]:
        return []


class AnySet(set):
    def __contains__(self, item) -> bool:
        return True


def coefficients(spell: dict) -> tuple[float, float, float]:
    pot = spell["effect1"]["_potency"]
    return pot["sp_coefficient"], pot.get("ap_coefficient", 0.0), pot["t_seconds"]


class TwilightParagonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.stock = {}
        for name in ("paladin", "priest"):
            cls.stock.update({s["id"]: s for s in registry.load_class_package(
                CLASSES / name, ids_cfg=IDS, trainer_index=AnyTrainer(), existing_group_ids=AnySet()).spells})

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (33, FIRST, 79223))
        self.assertEqual(P.SPELL_TWILIGHT_PARAGON_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_spells(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 7)))
        self.assertEqual(P.ADDED_SPELLS, ())
        for spell in self.spells.values():
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON)
            self.assertEqual(spell["raw_overrides"].get("SpellClassSet", 0), 0, spell["id"])

    def test_the_clauses_put_the_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        light, darkness = enchant.clauses
        spell = KIND_SPELL
        self.assertEqual(light.aura, P.SPELL_PARAGON_ENGINE_AURA)
        self.assertEqual(light.requires, ((Requirement(spell, P.EXORCISM),),
                                          tuple(Requirement(spell, s) for s in P.BUILDERS)))
        self.assertEqual(darkness.aura, 0)
        self.assertEqual(darkness.requires[:2], light.requires)
        self.assertEqual(darkness.requires[2], (Requirement(spell, P.MIND_FLAY), Requirement(spell, P.MIND_SEAR)))

    def test_the_extra_hits_are_shadow_and_holy_and_set_nothing_off(self):
        for spell_id in (P.SPELL_TWILIGHT_EXORCISM, P.SPELL_TWILIGHT_FLAY, P.SPELL_TWILIGHT_SEAR):
            spell = self.spells[spell_id]
            self.assertEqual(spell["school"], SCHOOL_SHADOW | SCHOOL_HOLY)
            self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(spell["category"], 0)
            self.assertEqual(spell["raw_overrides"]["DefenseType"], 1)
            self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS)
            self.assertGreater(spell["range_yards"], 100)

    def test_the_exorcism_hit_passes_its_stacks_as_passed(self):
        effect2 = self.spells[P.SPELL_TWILIGHT_EXORCISM]["effect2"]
        self.assertEqual((effect2["type"], effect2["base_points"], effect2["die_sides"]), (EFFECT_DUMMY, 1, 0))

    def test_the_extra_hits_are_a_share_of_the_stock_potency(self):
        for extra, stock, pct in ((P.SPELL_TWILIGHT_EXORCISM, 879, P.SPEND_PCT_PER_STACK),
                                  (P.SPELL_TWILIGHT_FLAY, P.MIND_FLAY_TICK, P.DARKNESS_BONUS_PCT),
                                  (P.SPELL_TWILIGHT_SEAR, P.MIND_SEAR_TICK, P.DARKNESS_BONUS_PCT)):
            sp, ap, t = coefficients(self.spells[extra])
            stock_sp, stock_ap, stock_t = coefficients(self.stock[stock])
            self.assertEqual(t, stock_t, extra)
            self.assertAlmostEqual(sp, stock_sp * pct / 100, places=6, msg=extra)
            self.assertAlmostEqual(ap, stock_ap * pct / 100, places=6, msg=extra)

    def test_the_buffs(self):
        light = self.spells[P.SPELL_PARAGON_OF_LIGHT]
        self.assertEqual(light["raw_overrides"]["CumulativeAura"], P.LIGHT_MAX_STACKS)
        self.assertEqual(light["duration_ms"], P.LIGHT_DURATION_S * 1000)
        darkness = self.spells[P.SPELL_PARAGON_OF_DARKNESS]
        self.assertEqual(darkness["duration_ms"], P.DARKNESS_MAX_S * 1000)
        self.assertEqual(darkness["effect1"]["base_points"] + darkness["effect1"]["die_sides"], P.DARKNESS_BONUS_PCT)

    def test_the_engine_row_is_every_direct_holy_hit_of_any_family(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SchoolMask"], row["SpellFamilyName"], row["ProcFlags"],
                          row["SpellPhaseMask"], row["AttributesMask"]),
                         (P.SPELL_PARAGON_ENGINE_AURA, SCHOOL_HOLY, 0, 0x10000, 2, 0))

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_TWILIGHT_PARAGON_AURA, "spell_custom_twilight_paragon_aura"),
            (P.SPELL_PARAGON_ENGINE_AURA, "spell_custom_twilight_paragon_engine"),
            (P.SPELL_TWILIGHT_EXORCISM, "spell_custom_twilight_paragon_exorcism"),
            (P.MIND_FLAY_TICK, "spell_custom_twilight_paragon_darkness"),
            (P.MIND_SEAR_TICK, "spell_custom_twilight_paragon_darkness"),
        })


if __name__ == "__main__":
    unittest.main()
