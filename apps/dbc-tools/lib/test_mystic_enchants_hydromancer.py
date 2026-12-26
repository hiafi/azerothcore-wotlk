"""
Classless enchants W3, Hydromancer: the spells `source/world/mystic_enchants_hydromancer.py` declares, the definition
`lib/mystic_enchants_w3/hydromancer.py`, and what Water Bolt must share with Frostbolt (`source/classes/mage/`). The
rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w3 import hydromancer as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_hydromancer.py"
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantHydromancer.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_hydromancer.cpp"
FROZEN_CHAOS = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_frozen_chaos.cpp"
FIRST, LAST = 226760, 226779

FROST, NATURE = 16, 8
ICE_LANCE_ICON = 186        # the Frost triple damage is keyed on it
FROSTBOLT_ICON = 188
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ATTR3_DOT_STACKING_RULE = 0x80
RANGE_ANY = 50000.0


class HydromancerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        mage = {s["id"]: s for s in registry.load_class_package(
            CLASSES / "mage", ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
            existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
            shapeshift_index=id_blocks.state.load_stock_rows(id_blocks.dbcfmt.SPELLSHAPESHIFTFORM),
            creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS).spells}
        cls.frostbolt = mage[P.FROSTBOLT]

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (40, FIRST, 79227))
        self.assertEqual(P.SPELL_HYDROMANCER_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 5)))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_water_bolt_is_frostbolt(self):
        bolt = self.spells[P.SPELL_WATER_BOLT]
        self.assertEqual(bolt["school"], FROST)
        for column in ("attributes", "dispel", "cast_time_ms", "cooldown_ms", "category_cooldown_ms", "mana_cost",
                       "mana_cost_pct", "range_yards", "duration_ms"):
            self.assertEqual(bolt[column], self.frostbolt[column], column)
        for column in ("AttributesEx", "AttributesEx2", "AttributesEx3", "AttributesEx6", "DefenseType",
                       "PreventionType", "InterruptFlags", "FacingCasterFlags", "SpellClassSet", "SpellClassMask_1",
                       "SpellClassMask_2", "SpellClassMask_3", "BaseLevel", "SpellLevel", "MaxLevel", "Speed",
                       "StartRecoveryCategory", "StartRecoveryTime"):
            self.assertEqual(self.raw(P.SPELL_WATER_BOLT, column), self.frostbolt["raw_overrides"].get(column, 0),
                             column)
        for index in ("effect1", "effect2", "effect3"):
            mine, theirs = bolt[index], self.frostbolt[index]
            for key in ("type", "apply_aura", "base_points", "implicit_target_a", "misc_value", "_potency"):
                self.assertEqual(mine.get(key), theirs.get(key), (index, key))
        self.assertEqual((self.raw(P.SPELL_WATER_BOLT, "SpellClassSet"),
                          self.raw(P.SPELL_WATER_BOLT, "SpellClassMask_1")), (3, 0x20))

    def test_water_nova(self):
        nova = self.spells[P.SPELL_WATER_NOVA]
        self.assertEqual(nova["school"], FROST)
        self.assertEqual((nova["cast_time_ms"], nova["cooldown_ms"], nova["duration_ms"]), (0, 20000, 6000))
        blast, pool, pulse = nova["effect1"], nova["effect2"], nova["effect3"]
        self.assertEqual((blast["implicit_target_a"], blast["implicit_target_b"], blast["radius_yards"]), (53, 16, 8.0))
        self.assertEqual(blast["_potency"]["total_potency"], P.NOVA_POTENCY)
        self.assertEqual((pool["implicit_target_a"], pool["radius_yards"]), (28, 8.0))
        self.assertEqual((pulse["implicit_target_a"], pulse["amplitude"]), (1, 1000))
        # Mage class set with no class bit (Frost Bomb's shape): no Mage modifier or class-bit row reaches it.
        self.assertEqual(self.raw(P.SPELL_WATER_NOVA, "SpellClassSet"), 3)
        for word in ("SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3"):
            self.assertFalse(self.raw(P.SPELL_WATER_NOVA, word), word)

    def test_douse_is_one_per_caster(self):
        douse = self.spells[P.SPELL_DOUSE]
        self.assertEqual(douse["duration_ms"], 10000)
        self.assertEqual(douse["range_yards"], RANGE_ANY)
        self.assertTrue(self.raw(P.SPELL_DOUSE, "AttributesEx3") & ATTR3_DOT_STACKING_RULE)
        self.assertEqual(self.raw(P.SPELL_DOUSE, "SpellClassSet"), 0)

    def test_electrocute_reaches_no_proc(self):
        hit = self.spells[P.SPELL_ELECTROCUTE]
        self.assertEqual(hit["school"], NATURE)
        self.assertEqual(hit["range_yards"], RANGE_ANY)
        self.assertEqual(hit["effect1"]["_potency"]["total_potency"], P.ELECTROCUTE_POTENCY)
        self.assertTrue(self.raw(P.SPELL_ELECTROCUTE, "AttributesEx3") & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertEqual(self.raw(P.SPELL_ELECTROCUTE, "SpellClassSet"), 0)     # no Lightning Bolt bit: no overload

    def test_the_numbers(self):
        self.assertEqual((P.NOVA_POTENCY, P.NOVA_RADIUS, P.NOVA_COOLDOWN_S, P.POOL_DURATION_S), (60.0, 8.0, 20, 6))
        self.assertEqual((P.DOUSE_DURATION_S, P.ELECTROCUTE_POTENCY, P.POOL_PULSE_MS), (10, 40.0, 1000))

    def test_the_taught_spells(self):
        added = {a.spell: a for a in P.ADDED_SPELLS}
        self.assertEqual(added[P.SPELL_WATER_BOLT], T.taught_spell(40, P.SPELL_WATER_BOLT, 8, P.FROSTBOLT))
        self.assertEqual(added[P.SPELL_WATER_NOVA], T.taught_spell(40, P.SPELL_WATER_NOVA, 8))
        self.assertEqual(set(added), {P.SPELL_WATER_BOLT, P.SPELL_WATER_NOVA})

    def test_the_icons_are_their_own(self):
        icons = [self.spells[spell_id]["spell_icon_id"] for spell_id in self.spells]
        for spell_id in (P.SPELL_WATER_BOLT, P.SPELL_WATER_NOVA, P.SPELL_DOUSE, P.SPELL_ELECTROCUTE):
            self.assertNotIn(self.spells[spell_id]["spell_icon_id"], (ICE_LANCE_ICON, FROSTBOLT_ICON), spell_id)
        self.assertEqual(len(set(icons)), len(icons))

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_WATER_BOLT, "spell_mage_frostbolt_icicles"),
            (P.SPELL_WATER_BOLT, "spell_enchant_frost_bomb_wave"),
            (P.SPELL_WATER_BOLT, "spell_custom_hydromancer_water_bolt"),
            (P.SPELL_WATER_NOVA, "spell_custom_hydromancer_water_nova"),
            (P.SPELL_WATER_NOVA, "spell_custom_hydromancer_water_nova_pool"),
            (P.SPELL_HYDROMANCER_AURA, "spell_custom_hydromancer_electrocute"),
        })
        text = SCRIPT.read_text()
        for _spell, name in self.scripts:
            if name.startswith("spell_custom_hydromancer"):
                self.assertIn(f"RegisterSpellScript({name});", text)

    def test_frozen_chaos_counts_water_bolt(self):
        self.assertIn("FrozenChaos::GrantsCharge(OriginalOf(spellInfo->Id))", FROZEN_CHAOS.read_text())

    def test_the_lightning_row_is_every_direct_nature_hit(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], P.SPELL_HYDROMANCER_AURA)
        self.assertEqual((row["SchoolMask"], row["SpellFamilyName"]), (NATURE, 0))   # family 0: any class
        self.assertEqual((row["SpellFamilyMask0"], row["SpellFamilyMask1"], row["SpellFamilyMask2"]), (0, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"]), (0x10000, 1, 2))
        self.assertEqual((row["AttributesMask"], row["Chance"]), (0, 100))       # no triggered copy, every hit

    def test_no_spell_modifies_other_spells(self):
        for spell_id in self.spells:
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        bolt, nova, douse = enchant.clauses
        self.assertEqual(bolt.requires, T.all_of(P.FROSTBOLT))
        self.assertEqual(nova.requires, ())
        self.assertEqual(douse.requires, T.all_of(T.any_of(P.LIGHTNING_BOLT, P.CHAIN_LIGHTNING)))
        for clause in enchant.clauses:
            self.assertNotIn("Requires", clause.text)
            self.assertEqual(clause.aura, 0)

    def test_the_header_agrees(self):
        text = HEADER.read_text()
        expected = {
            "SPELL_HYDROMANCER_AURA": P.SPELL_HYDROMANCER_AURA, "SPELL_WATER_BOLT": P.SPELL_WATER_BOLT,
            "SPELL_WATER_NOVA": P.SPELL_WATER_NOVA, "SPELL_DOUSE": P.SPELL_DOUSE,
            "SPELL_ELECTROCUTE": P.SPELL_ELECTROCUTE, "SPELL_LIGHTNING_BOLT": P.LIGHTNING_BOLT,
            "SPELL_CHAIN_LIGHTNING": P.CHAIN_LIGHTNING,
        }
        for name, value in expected.items():
            match = re.search(rf"\b{name}\s*=\s*(\d+)", text)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)
        for index, name in enumerate(("CLAUSE_WATER_BOLT", "CLAUSE_WATER_NOVA", "CLAUSE_DOUSE"), start=1):
            self.assertRegex(text, rf"\b{name} = {index};")
            self.assertEqual(getattr(P, name), index)


if __name__ == "__main__":
    unittest.main()
