"""
Classless enchants P1, Ice Lash: the spells `source/world/mystic_enchants_ice_lash.py` declares, the definition
`lib/mystic_enchants_p1/ice_lash.py`, what Ice Lash must share with Lava Lash 60103 (`source/classes/shaman/`), and the
class bit that keeps Flametongue's +40% on Lava Lash alone.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_types as T  # noqa: E402
from lib import dbcfmt, source, spell_tables, state  # noqa: E402
from lib import test_id_blocks as t  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_p1 import ice_lash as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
CLASSES = TOOL_ROOT / "source" / "classes"
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))
FIRE, FROST = 4, 16
FAMILY_SHAMAN = 11
FLAMETONGUE, LAVA_BURST = 8024, 51505
WEAPON_PERCENT_DAMAGE = 31


def by_id(reg) -> dict[int, dict]:
    return {s["id"]: s for s in reg.spells}


def masks(entry: dict, prefix: str = "SpellClassMask_") -> tuple[int, int, int]:
    return tuple(int(entry["raw_overrides"].get(f"{prefix}{word}", 0)) for word in (1, 2, 3))


def matches(effect_mask: tuple[int, ...], spell_mask: tuple[int, ...]) -> bool:
    return any(a & b for a, b in zip(effect_mask, spell_mask))


class IceLashTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(TOOL_ROOT / "source" / "world" / "mystic_enchants_ice_lash.py", ids_cfg=IDS)
        cls.spells = by_id(cls.reg)
        cls.ice = cls.spells[P.SPELL_ICE_LASH]
        cls.shaman = by_id(registry.load_class_package(
            CLASSES / "shaman", ids_cfg=IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
            shapeshift_index={}, existing_creature_rows=t._AnyRows(), live_data=LIVE,
            creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS))
        cls.lava = cls.shaman[P.LAVA_LASH]

    def test_the_ids_stay_in_the_block(self):
        self.assertEqual(sorted(self.spells), [226360, 226361])

    def test_ice_lash_is_lava_lash_but_for_school_damage_and_look(self):
        self.assertEqual((self.ice["school"], self.lava["school"]), (FROST, FIRE))
        for column in ("attributes", "cast_time_ms", "cooldown_ms", "category_cooldown_ms", "mana_cost",
                       "mana_cost_pct", "range_yards"):
            self.assertEqual(self.ice[column], self.lava[column], column)
        for column in ("AttributesEx", "AttributesEx2", "AttributesEx3", "AttributesEx4", "DefenseType",
                       "PreventionType", "EquippedItemClass", "EquippedItemInvTypes", "EquippedItemSubclass",
                       "FacingCasterFlags", "RangeIndex", "SpellClassSet", "SpellLevel", "SpellPriority",
                       "StartRecoveryCategory", "StartRecoveryTime"):
            self.assertEqual(self.ice["raw_overrides"].get(column, 0), self.lava["raw_overrides"].get(column, 0),
                             column)
        self.assertNotEqual(self.ice["spell_icon_id"], self.lava["spell_icon_id"])

    def test_it_strikes_for_the_mapped_percent(self):
        effect = self.ice["effect1"]
        self.assertEqual(effect["type"], WEAPON_PERCENT_DAMAGE)
        self.assertEqual(effect["base_points"] + 1, P.WEAPON_POTENCY)
        self.assertEqual(P.WEAPON_POTENCY, 150)

    def test_the_aura_holds_the_frostbrand_bonus(self):
        self.assertEqual(self.spells[P.SPELL_ICE_LASH_AURA]["effect1"]["base_points"] + 1, P.FROSTBRAND_BONUS_PCT)

    def test_the_frostbrand_bonus_is_lava_lashs_flametongue_bonus(self):
        self.assertEqual(self.shaman[FLAMETONGUE]["effect1"]["base_points"] + 1, P.FROSTBRAND_BONUS_PCT)

    def test_flametongue_raises_lava_lash_and_lava_burst_and_not_ice_lash(self):
        flametongue = masks(self.shaman[FLAMETONGUE], "EffectSpellClassMaskA_")
        self.assertTrue(matches(flametongue, masks(self.lava)))
        self.assertTrue(matches(flametongue, masks(self.shaman[LAVA_BURST])))
        self.assertFalse(matches(flametongue, masks(self.ice)))
        self.assertEqual(self.ice["raw_overrides"]["SpellClassSet"], FAMILY_SHAMAN)

    def test_the_split_bit_is_lava_lashs_alone(self):
        owners = [i for i, s in self.shaman.items()
                  if s["raw_overrides"].get("SpellClassSet") == FAMILY_SHAMAN and masks(s)[2] & 0x80]
        self.assertEqual(owners, [P.LAVA_LASH])
        # An all-bit mask (Nature's Guardian, Ancestral Knowledge) names every Shaman spell and gains nothing new.
        readers = [i for i, s in self.shaman.items() for letter in "ABC"
                   if s["raw_overrides"].get("SpellClassSet") == FAMILY_SHAMAN
                   and masks(s, f"EffectSpellClassMask{letter}_")[2] & 0x80
                   and masks(s, f"EffectSpellClassMask{letter}_")[2] != 0xFFFFFFFF]
        self.assertEqual(readers, [FLAMETONGUE])

    def test_ice_lash_keeps_every_other_lava_lash_bit(self):
        ice, lava = masks(self.ice), masks(self.lava)
        self.assertEqual((ice[0], ice[1], ice[2] | 0x80), lava)

    def test_the_scripts(self):
        rows = {(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names}
        self.assertEqual(rows, {(P.SPELL_ICE_LASH, "spell_sha_stoneskin_grant"),
                                (P.SPELL_ICE_LASH, "spell_custom_ice_lash")})

    def test_the_clauses(self):
        enchant, = P.ENCHANTS
        teach, fingers = enchant.clauses
        self.assertEqual(teach.requires, ((T.OFFHAND_WEAPON,),))
        self.assertEqual(fingers.requires[0], (T.OFFHAND_WEAPON,))
        self.assertEqual([need.value for need in fingers.requires[1]],
                         [P.FINGERS_OF_FROST_TALENT, P.FROZEN_ORB, P.SUMMON_WATER_ELEMENTAL])
        self.assertIn("Counts as Lava Lash", teach.text)
        self.assertIn("Counts as Lava Lash", self.ice["raw_overrides"]["Description_Lang_enUS"])

    def test_the_taught_spell(self):
        added, = P.ADDED_SPELLS
        self.assertEqual((added.spell, added.original, added.taught, added.class_id),
                         (P.SPELL_ICE_LASH, P.LAVA_LASH, True, P.SHAMAN))


if __name__ == "__main__":
    unittest.main()
