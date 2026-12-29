"""
Classless enchants W9, Disciple of the Tides: the spells `source/world/mystic_enchants_disciple_of_the_tides.py`
declares and the definition `lib/mystic_enchants_w9/disciple_of_the_tides.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, source, spell_tables, state  # noqa: E402
from lib import test_id_blocks as t  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w9 import disciple_of_the_tides as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_disciple_of_the_tides.py"
HEADER = TOOL_ROOT.parents[1] / "src/server/game/Entities/Player/EnchantDiscipleOfTheTides.h"
SHAMAN = TOOL_ROOT / "source" / "classes" / "shaman"
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))
FIRST, LAST = 227940, 227959


class DiscipleOfTheTidesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (87, FIRST, 79300))
        self.assertEqual(P.SPELL_DISCIPLE_OF_THE_TIDES_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_header_names_the_same_ids(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 6)))
        header = HEADER.read_text(encoding="utf-8")
        for name in ("SPELL_DISCIPLE_OF_THE_TIDES_AURA", "SPELL_BLESSED_WAVES", "SPELL_BLESSED_WAVES_BOLT",
                     "SPELL_TIDAL_SHIELD", "SPELL_TIDAL_SHIELD_ABSORB", "SPELL_TIDAL_SWELL", "CLAUSE_BLESSED_WAVES",
                     "CLAUSE_TIDAL_SHIELD"):
            self.assertRegex(header, rf"{name}\s*=\s*{getattr(P, name)},", name)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([[[need.value for need in g] for g in c.requires] for c in enchant.clauses],
                         [[[P.LESSER_HEALING_WAVE]]] * 2)
        self.assertEqual({(a.spell, a.original, a.taught) for a in P.ADDED_SPELLS},
                         {(P.SPELL_BLESSED_WAVES, 0, True), (P.SPELL_TIDAL_SHIELD, P.LESSER_HEALING_WAVE, True)})

    def test_blessed_waves_is_three_jumping_bolts(self):
        channel, bolt = self.spells[P.SPELL_BLESSED_WAVES], self.spells[P.SPELL_BLESSED_WAVES_BOLT]
        self.assertEqual((channel["duration_ms"], channel["cooldown_ms"]), (2000, 20000))
        self.assertEqual((channel["effect2"]["apply_aura"], channel["effect2"]["amplitude"]), (226, 1000))
        # 0x200: a bolt at once, so 2 sec hold three.
        self.assertEqual(self.raw(P.SPELL_BLESSED_WAVES, "AttributesEx5"), 0x2200)
        effect = bolt["effect1"]
        self.assertEqual((effect["implicit_target_a"], effect["chain_targets"]), (45, 3))
        self.assertEqual(effect["_potency"]["total_potency"], 40)
        self.assertEqual(self.raw(P.SPELL_BLESSED_WAVES_BOLT, "EffectChainAmplitude_1"), 0.7)
        self.assertEqual(self.raw(P.SPELL_BLESSED_WAVES_BOLT, "AttributesEx3"), 0x200)

    def test_blessed_waves_is_no_chain_heal(self):
        self.assertEqual(self.raw(P.SPELL_BLESSED_WAVES_BOLT, "SpellClassSet"), 11)
        for spell_id in (P.SPELL_BLESSED_WAVES, P.SPELL_BLESSED_WAVES_BOLT):
            for column in ("SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3"):
                self.assertEqual(self.raw(spell_id, column), 0)

    def test_tidal_shield_is_lesser_healing_wave(self):
        shaman = registry.load_class_package(
            SHAMAN, ids_cfg=IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(), shapeshift_index={},
            existing_creature_rows=t._AnyRows(), live_data=LIVE,
            creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)
        (original,) = [s for s in shaman.spells if s["id"] == P.LESSER_HEALING_WAVE]
        twin = self.spells[P.SPELL_TIDAL_SHIELD]
        for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "DefenseType",
                       "PreventionType", "InterruptFlags", "SpellLevel", "BaseLevel", "MaxLevel", "SpellVisualID_1",
                       "StartRecoveryCategory", "StartRecoveryTime", "SpellDescriptionVariableID"):
            self.assertEqual(self.raw(twin["id"], column), original["raw_overrides"].get(column, 0), column)
        for column in ("school", "attributes", "mana_cost_pct", "cast_time_ms", "cooldown_ms", "range_yards"):
            self.assertEqual(twin[column], original[column], column)
        self.assertEqual(twin["effect1"], original["effect1"])

    def test_tidal_shield_has_both_scripts(self):
        text = SOURCE.read_text(encoding="utf-8")
        self.assertIn("scripted_by(tidal_shield_227943, 'spell_sha_resto_healing_wave', 'spell_custom_tidal_shield')",
                      text)

    def test_the_stacks(self):
        self.assertEqual(self.raw(P.SPELL_TIDAL_SHIELD, "CasterAuraSpell"), P.SPELL_TIDAL_SWELL)
        self.assertEqual(self.raw(P.SPELL_TIDAL_SWELL, "CumulativeAura"), 5)
        self.assertEqual(self.spells[P.SPELL_TIDAL_SWELL]["duration_ms"], 30000)

    def test_the_absorb(self):
        absorb = self.spells[P.SPELL_TIDAL_SHIELD_ABSORB]
        self.assertEqual((absorb["effect1"]["apply_aura"], absorb["effect1"]["misc_value"]), (69, 127))
        self.assertEqual(absorb["duration_ms"], 15000)
        aura = self.spells[FIRST]
        self.assertEqual((aura["effect1"]["base_points"] + 1, aura["effect2"]["base_points"] + 1), (50, 10))

    def test_one_proc_row_and_none_on_the_stacks(self):
        # A row on the stacks would let Lesser Healing Wave spend one: it shares the family bit.
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (FIRST, 11, 0x80, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["AttributesMask"]),
                         (0x4000, 2, 2, 0))


if __name__ == "__main__":
    unittest.main()
