"""
Classless enchants W11, Thermal Void: the spells `source/world/mystic_enchants_thermal_void.py` declares and the
definition `lib/mystic_enchants_w11/thermal_void.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import gcd_haste, lint, source, spell_tables  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import AuraType, registry  # noqa: E402
from lib.mystic_enchants_w11 import thermal_void as P  # noqa: E402
from lib.test_mystic_enchants_stormhammer import LIVE  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_thermal_void.py"
SHAMAN_CLASS = TOOL_ROOT / "source" / "classes" / "shaman"
CORE = TOOL_ROOT.parents[1] / "src" / "server"
HEADER = CORE / "game" / "Entities" / "Player" / "EnchantThermalVoid.h"
SCRIPT = CORE / "scripts" / "Custom" / "custom_enchant_thermal_void.cpp"
FIRST, LAST = 228320, 228339
FROST = 16
AURA_MOD_RESISTANCE_EXCLUSIVE = 143
ATTR0_PASSIVE = 0x40
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000


def words(entry: dict, prefix: str = "SpellClassMask_") -> tuple[int, ...]:
    return tuple(int(entry["raw_overrides"].get(f"{prefix}{n}", 0)) for n in (1, 2, 3))


class ThermalVoidTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.blast = cls.spells[P.SPELL_FROST_BLAST]
        cls.storm = cls.spells[P.SPELL_SNOWSTORM]
        cls.hit = cls.spells[P.SPELL_SNOWSTORM_HIT]
        cls.clad = cls.spells[P.SPELL_CLAD_IN_FROST]
        cls.cloth = cls.spells[P.SPELL_CLOTH_ARMOR]
        shaman = registry.load_class_package(
            SHAMAN_CLASS, ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
            existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(), shapeshift_index={},
            live_data=LIVE, creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)
        cls.shock = next(s for s in shaman.spells if s["id"] == P.FROST_SHOCK)

    def raw(self, spell: dict, column: str):
        return spell["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (100, FIRST, 79313))
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 6)))
        self.assertLessEqual(max(self.spells), LAST)
        header = HEADER.read_text()
        for name in ("THERMAL_VOID_AURA", "CLOTH_ARMOR", "SNOWSTORM", "SNOWSTORM_HIT", "CLAD_IN_FROST", "FROST_BLAST"):
            self.assertRegex(header, rf"SPELL_{name}\s+= {getattr(P, 'SPELL_' + name)},")

    def test_the_numbers_are_the_scripts(self):
        header = HEADER.read_text()
        for name, value in (("CLOTH_ARMOR_PCT", P.CLOTH_ARMOR_PCT), ("CLAD_CUT_MS", P.CLAD_CUT_S * 1000),
                            ("BLAST_CUT_MS", P.BLAST_CUT_S * 1000), ("BLAST_STONESKIN", P.BLAST_STONESKIN)):
            self.assertRegex(header, rf"{name}\s+= {value},")

    def test_the_cloth_armor_is_item_armor(self):
        # Aura 143 writes BASE_VALUE, which Rockbiter Weapon multiplies; 22 and 83 write TOTAL_VALUE.
        effect = self.cloth["_spell"].effects[0]
        self.assertEqual((int(effect.apply_aura), int(effect.misc_value)), (AURA_MOD_RESISTANCE_EXCLUSIVE, 1))
        self.assertTrue(self.cloth["attributes"] & ATTR0_PASSIVE)

    def test_the_storm(self):
        effect = self.storm["_spell"].effects[0]
        self.assertEqual((int(effect.apply_aura), effect.amplitude), (int(AuraType.PERIODIC_DUMMY), 1000))
        self.assertEqual(self.storm["duration_ms"], 12000)
        hit = self.hit["_spell"].effects[0]
        self.assertEqual((hit.sp_potency, hit.ap_potency, hit.radius_yards), (10.0, 2.5, 8.0))
        self.assertEqual(self.hit["school"], self.shock["school"])

    def test_clad_in_frost(self):
        taken, threat = self.clad["_spell"].effects
        self.assertEqual((int(taken.apply_aura), taken.base_points + 1, int(taken.misc_value)),
                         (int(AuraType.MOD_DAMAGE_PERCENT_TAKEN), -20, 127))
        self.assertEqual((int(threat.apply_aura), threat.base_points + 1, int(threat.misc_value)),
                         (int(AuraType.MOD_THREAT), 50, FROST))
        self.assertEqual(self.clad["duration_ms"], 12000)

    def test_only_frost_blast_has_a_family(self):
        for spell_id, spell in self.spells.items():
            if spell_id != P.SPELL_FROST_BLAST:
                self.assertEqual(self.raw(spell, "SpellClassSet"), 0, spell_id)
                self.assertEqual(words(spell), (0, 0, 0), spell_id)
            for letter in "ABC":
                self.assertEqual(words(spell, f"EffectSpellClassMask{letter}_"), (0, 0, 0), spell_id)
            self.assertFalse(self.raw(spell, "ProcTypeMask"), spell_id)
        self.assertEqual(list(self.reg.spell_procs), [])

    def test_frost_blast_is_frost_shock(self):
        for column in ("attributes", "school", "cast_time_ms", "cooldown_ms", "category_cooldown_ms", "mana_cost",
                       "mana_cost_pct", "range_yards", "duration_ms", "dispel"):
            self.assertEqual(self.blast[column], self.shock[column], column)
        for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "DefenseType",
                       "PreventionType", "SpellLevel", "BaseLevel", "EquippedItemClass", "StartRecoveryCategory",
                       "StartRecoveryTime", "FacingCasterFlags"):
            self.assertEqual(self.raw(self.blast, column), self.raw(self.shock, column), column)
        self.assertEqual((self.blast["cooldown_ms"], self.blast["mana_cost_pct"]), (6000, 4))
        self.assertFalse(self.blast.get("category"))
        # The same effect layout: a talent on "effect 2" is one on the damage.
        twin, original = self.blast["_spell"].effects, self.shock["_spell"].effects
        self.assertEqual([(int(e.type), int(e.apply_aura), e.base_points) for e in twin[:1]],
                         [(int(e.type), int(e.apply_aura), e.base_points) for e in original[:1]])
        self.assertEqual(int(twin[1].type), int(original[1].type))
        self.assertEqual((twin[1].sp_potency, twin[1].ap_potency), (60.0, 15.0))
        self.assertTrue(self.raw(self.blast, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)
        self.assertEqual(self.raw(self.blast, "CasterAuraSpell"), P.ROCKBITER_WEAPON)

    def test_frost_blast_is_hasted_like_frost_shock(self):
        def row(spell):
            return {"Attributes": spell["attributes"], **spell["raw_overrides"]}
        self.assertEqual(gcd_haste.hasted_by_core(row(self.blast)), gcd_haste.hasted_by_core(row(self.shock)))
        self.assertNotIn(P.SPELL_FROST_BLAST, gcd_haste.load_policy().exclude)

    def test_the_threat_rows(self):
        rows = {(r["entry"], r["flatMod"], r["pctMod"], r["apPctMod"]) for r in self.reg.spell_threats}
        self.assertEqual(rows, {(P.SPELL_FROST_BLAST, 0, 2.0, 0.0), (P.SPELL_SNOWSTORM_HIT, 0, 1.5, 0.0)})

    def test_the_bindings(self):
        bound = {(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names}
        own = {(P.SPELL_THERMAL_VOID_AURA, "spell_custom_thermal_void"),
               (P.SPELL_CLOTH_ARMOR, "spell_custom_thermal_void_armor"),
               (P.SPELL_SNOWSTORM, "spell_custom_thermal_void_snowstorm"),
               (P.SPELL_SNOWSTORM_HIT, "spell_custom_thermal_void_snowstorm_hit"),
               (P.SPELL_FROST_BLAST, "spell_custom_thermal_void_frost_blast"),
               (P.ICE_BARRIER, "spell_custom_thermal_void_ice_barrier")}
        shocks = {(P.SPELL_FROST_BLAST, "spell_sha_ele_spell_hooks"),
                  (P.SPELL_FROST_BLAST, "spell_custom_elemental_assassin_shock")}
        self.assertEqual(bound, own | shocks)
        self.assertEqual(set(re.findall(r"RegisterSpellScript\((\w+)\);", SCRIPT.read_text())), {n for _, n in own})

    def test_the_exact_id_sites_of_frost_shock_take_the_twin(self):
        # Every raw check of Frost Shock's id reads OriginalOf first, or Frost Blast misses a talent.
        spells = CORE / "scripts" / "Spells"
        for name in ("spell_shaman_enhancement.cpp", "spell_shaman_elemental.cpp"):
            text = (spells / name).read_text()
            self.assertNotRegex(text, r"->Id == ShamanData::SPELL_FROST_SHOCK", name)
            # What each switch with a Frost Shock case reads: OriginalOf, or a plain variable filled from it.
            switches = re.findall(r"switch \(([^\n]+?)\)(?: //[^\n]*)?\n(?:(?!switch \()[^\n]*\n)*?"
                                  r"\s+case ShamanData::SPELL_FROST_SHOCK:", text)
            self.assertTrue(switches, name)
            for read in switches:
                self.assertTrue("OriginalOf(" in read or read in ("id", "spellId"), f"{name}: switch ({read})")

    def test_the_taught_spell(self):
        (added,) = P.ADDED_SPELLS
        self.assertEqual((added.spell, added.original, added.taught, added.class_id),
                         (P.SPELL_FROST_BLAST, P.FROST_SHOCK, True, P.SHAMAN))
        rows = [r for r in self.reg.skill_line_abilities if r["spell_id"] == P.SPELL_FROST_BLAST]
        self.assertEqual({(r["skill_line"], r["class_mask"]) for r in rows}, {(373, 64), (1007, 512)})

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        cloth, storm, blast = enchant.clauses
        self.assertEqual(cloth.requires, T.all_of(P.ICE_ARMOR, P.ROCKBITER_WEAPON, T.CLOTH_CHEST))
        self.assertEqual(storm.requires, T.all_of(P.ICE_BARRIER, P.ROCKBITER_WEAPON, T.CLOTH_CHEST))
        self.assertEqual(blast.requires, T.all_of(P.ROCKBITER_WEAPON, T.CLOTH_CHEST))
        # A spell requirement only asks that the player knows it, so the text says what must be up and worn.
        for clause in enchant.clauses:
            self.assertIn("Rockbiter Weapon", clause.text)
            self.assertIn("cloth chest piece", clause.text)
        self.assertIn("Ice Armor", cloth.text)
        self.assertIn("300%", cloth.text)
        # The forms that multiply item armor themselves.
        for text in (cloth.text, self.raw(self.cloth, "AuraDescription_Lang_enUS")):
            self.assertIn("Does not work in Bear, Moonkin or Tree of Life Form, Metamorphosis or Dark Apotheosis.", text)
        for clause in (storm, blast):
            self.assertNotIn("Metamorphosis", clause.text)
        self.assertIn("Counts as Frost Shock", blast.text)
        tooltip = self.raw(self.blast, "Description_Lang_enUS")
        for part in ("Rockbiter Weapon", "cloth chest piece", "Counts as Frost Shock", "Stoneskin"):
            self.assertIn(part, tooltip)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])


if __name__ == "__main__":
    unittest.main()
