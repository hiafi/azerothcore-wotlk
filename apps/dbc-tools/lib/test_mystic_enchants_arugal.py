"""
Classless enchants P1, Disciple of Arugal: the spells `source/world/mystic_enchants_arugal.py` declares, the definition
`lib/mystic_enchants_p1/arugal.py`, and what Shadow Missiles must share with Arcane Missiles (`source/classes/mage/`).
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, source, spell_tables, state  # noqa: E402
from lib import test_id_blocks as t  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_p1 import arugal as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
CLASSES = TOOL_ROOT / "source" / "classes"
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))
CORRECTIONS = REPO_ROOT / "src" / "server" / "game" / "Spells" / "SpellInfoCorrections.cpp"
# The warlock file overrides form 23; its stock row does not matter here (a checkout may lack the DBC).
FORMS = {23: {"ID": 23, "flags1": 0, "modelID_A": 0}}
SHADOW, ARCANE = 32, 64
FAMILY_WARLOCK = 5
SUPPRESS_TARGET_PROCS = 0x20000
SHARED = ("attributes", "cast_time_ms", "cooldown_ms", "category_cooldown_ms", "mana_cost", "mana_cost_pct",
          "range_yards", "duration_ms")
SHARED_RAW = ("AttributesEx", "AttributesEx2", "AttributesEx4", "AttributesEx5", "AttributesEx6", "BaseLevel",
              "ChannelInterruptFlags", "DefenseType", "FacingCasterFlags", "InterruptFlags", "MaxLevel",
              "PreventionType", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "SpellClassSet",
              "SpellLevel", "SpellPriority", "Speed", "StartRecoveryCategory", "StartRecoveryTime")


def load(name: str) -> dict[int, dict]:
    reg = registry.load_class_package(
        CLASSES / name, ids_cfg=IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
        shapeshift_index=FORMS, existing_creature_rows=t._AnyRows(), live_data=LIVE,
        creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)
    return {s["id"]: s for s in reg.spells}


class ArugalTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(TOOL_ROOT / "source" / "world" / "mystic_enchants_arugal.py", ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.mage = load("mage")
        cls.warlock = load("warlock")

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def assert_twin(self, twin: int, original: int):
        self.assertEqual((self.spells[twin]["school"], self.mage[original]["school"]), (SHADOW, ARCANE))
        for column in SHARED:
            self.assertEqual(self.spells[twin].get(column), self.mage[original].get(column), column)
        for column in SHARED_RAW:
            self.assertEqual(self.raw(twin, column), self.mage[original]["raw_overrides"].get(column, 0), column)

    def test_the_ids_stay_in_the_block(self):
        self.assertEqual(sorted(self.spells), list(range(226320, 226325)))

    def test_shadow_missiles_is_arcane_missiles_but_for_school_look_and_missile(self):
        self.assert_twin(P.SPELL_SHADOW_MISSILES, P.ARCANE_MISSILES)
        twin, original = self.spells[P.SPELL_SHADOW_MISSILES], self.mage[P.ARCANE_MISSILES]
        self.assertEqual(twin["effect1"], original["effect1"])
        self.assertEqual(original["effect2"]["trigger_spell"], P.ARCANE_MISSILE)
        self.assertEqual(twin["effect2"], {**original["effect2"], "trigger_spell": P.SPELL_SHADOW_MISSILE})

    def test_the_flag_arcane_missiles_gets_in_the_core_is_in_the_row(self):
        self.assertEqual(self.raw(P.SPELL_SHADOW_MISSILES, "AttributesEx3"), SUPPRESS_TARGET_PROCS)
        text = CORRECTIONS.read_text(encoding="utf-8")
        at = text.index("5143,")
        self.assertIn("SPELL_ATTR3_SUPPRESS_TARGET_PROCS", text[at:at + 600])

    def test_the_missile_is_the_arcane_missile_at_the_mapped_potency(self):
        self.assert_twin(P.SPELL_SHADOW_MISSILE, P.ARCANE_MISSILE)
        self.assertEqual(self.raw(P.SPELL_SHADOW_MISSILE, "AttributesEx3"),
                         self.mage[P.ARCANE_MISSILE]["raw_overrides"]["AttributesEx3"])
        self.assertEqual(self.spells[P.SPELL_SHADOW_MISSILE]["effect1"]["implicit_target_a"],
                         self.mage[P.ARCANE_MISSILE]["effect1"]["implicit_target_a"])
        twin, original = (spells[i]["effect1"]["_potency"] for spells, i in
                          ((self.spells, P.SPELL_SHADOW_MISSILE), (self.mage, P.ARCANE_MISSILE)))
        self.assertEqual((twin["total_potency"], P.MISSILE_POTENCY), (37.0, 37.0))
        for key in ("t_seconds", "variance_pct", "kind", "spell_level", "ap_coefficient"):
            self.assertEqual(twin[key], original[key], key)

    def test_only_shadow_bolt_reaches_the_barrage_clause(self):
        row, = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SpellFamilyName"], row["Chance"], row["AttributesMask"]),
                         (P.SPELL_ARUGAL_BARRAGE_AURA, FAMILY_WARLOCK, 100, 0))
        bolt = self.warlock[P.SHADOW_BOLT]["raw_overrides"]
        self.assertEqual(bolt["SpellClassSet"], FAMILY_WARLOCK)
        self.assertTrue(row["SpellFamilyMask0"] & bolt["SpellClassMask_1"])

    def test_the_taint_is_one_debuff_per_caster_of_ten(self):
        self.assertEqual(self.raw(P.SPELL_TAINT, "CumulativeAura"), 10)
        self.assertEqual(self.raw(P.SPELL_TAINT, "AttributesEx3") & 0x80, 0x80)

    def test_the_aura_holds_the_tick_bonus(self):
        self.assertEqual(self.spells[P.SPELL_ARUGAL_AURA]["effect1"]["base_points"] + 1, P.TAINT_TICK_PCT)

    def test_the_scripts(self):
        rows = {(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names}
        self.assertEqual(rows, {
            (P.SPELL_SHADOW_MISSILES, "spell_mage_arcane_missiles"),
            (P.SPELL_ARUGAL_BARRAGE_AURA, "spell_custom_arugal_barrage"),
            (P.SHADOW_BOLT, "spell_custom_arugal_taint"), (P.SPELL_SHADOW_MISSILE, "spell_custom_arugal_taint")})

    def test_the_clauses(self):
        enchant, = P.ENCHANTS
        teach, barrage, taint = enchant.clauses
        self.assertEqual(teach.requires, ())
        self.assertIn("Counts as Arcane Missiles", teach.text)
        self.assertEqual([[need.value for need in group] for group in barrage.requires],
                         [[P.SHADOW_BOLT], [P.MISSILE_BARRAGE_TALENT]])
        self.assertEqual([clause.aura for clause in enchant.clauses], [0, P.SPELL_ARUGAL_BARRAGE_AURA, 0])
        self.assertEqual([[need.value for need in group] for group in taint.requires], [list(P.TAINT_SPENDERS)])

    def test_the_added_spells(self):
        self.assertEqual([(a.spell, a.original, a.taught, a.class_id) for a in P.ADDED_SPELLS],
                         [(P.SPELL_SHADOW_MISSILES, P.ARCANE_MISSILES, True, P.MAGE),
                          (P.SPELL_SHADOW_MISSILE, P.ARCANE_MISSILE, False, 0)])


if __name__ == "__main__":
    unittest.main()
