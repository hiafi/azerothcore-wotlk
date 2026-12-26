"""
Classless enchants W3, Elemental Destruction: the spells `source/world/mystic_enchants_elemental_destruction.py`
declares, the definition `lib/mystic_enchants_w3/elemental_destruction.py`, and what the twins must share with
Lightning Bolt and Immolate (`source/classes/`). The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, source, spell_tables, state  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w3 import elemental_destruction as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_elemental_destruction.py"
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantElementalDestruction.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_elemental_destruction.cpp"
STOCK_GROUP_SQL = REPO_ROOT / "data" / "sql" / "archive" / "db_world" / "2025_11_28_05.sql"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 226780, 226799

FIRE, NATURE = 4, 8
SCHOOL_DAMAGE, APPLY_AURA, ADD_COMBO_POINTS = 2, 6, 80
AURA_PERIODIC_DAMAGE, AURA_MOD_DAMAGE_FROM_CASTER = 3, 271
TARGET_UNIT_TARGET_ENEMY = 6
ATTR1_FINISHING_MOVE_DAMAGE = 0x00100000
ATTR1_FINISHING_MOVE_DURATION = 0x00400000
ICE_LANCE_ICON = 186        # the Frost triple damage is keyed on it
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))


def load_package(name: str) -> dict[int, dict]:
    return {s["id"]: s for s in registry.load_class_package(
        CLASSES / name, ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
        existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
        shapeshift_index=state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM), live_data=LIVE,
        creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS).spells}


class ElementalDestructionTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS, existing_group_ids={P.GROUP_IMMOLATE})
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.bolt = load_package("shaman")[P.LIGHTNING_BOLT]
        cls.immolate = load_package("warlock")[P.IMMOLATE]

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def effects(self, spell: dict) -> list[dict]:
        return [spell[f"effect{i}"] for i in (1, 2, 3) if spell.get(f"effect{i}")]

    def assert_copies(self, twin_id: int, original: dict, spell_columns: tuple[str, ...],
                      raw_columns: tuple[str, ...]):
        twin = self.spells[twin_id]
        for column in spell_columns:
            self.assertEqual(twin[column], original[column], column)
        for column in raw_columns:
            self.assertEqual(self.raw(twin_id, column), original["raw_overrides"].get(column, 0), column)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (41, FIRST, 79228))
        self.assertEqual(P.SPELL_ELEMENTAL_DESTRUCTION_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 3)))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_energy_bolt_is_lightning_bolt(self):
        # The family and Lightning Bolt's class bit reach the Lightning Overload row -30675 (census-w3 WP1).
        self.assert_copies(
            P.SPELL_ENERGY_BOLT, self.bolt,
            ("school", "attributes", "cast_time_ms", "cooldown_ms", "mana_cost", "mana_cost_pct", "range_yards"),
            ("DefenseType", "FacingCasterFlags", "InterruptFlags", "PreventionType", "SpellClassSet",
             "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "Speed", "SpellVisualID_1",
             "StartRecoveryCategory", "StartRecoveryTime", "AttributesEx", "AttributesEx2", "AttributesEx3"))
        self.assertEqual((self.raw(P.SPELL_ENERGY_BOLT, "SpellClassSet"), self.raw(P.SPELL_ENERGY_BOLT,
                                                                                  "SpellClassMask_1")), (11, 0x1))
        self.assertEqual(self.bolt["cast_time_ms"], 2000)

    def test_energy_bolt_deals_60_percent_and_awards_one_point(self):
        damage, points = self.effects(self.spells[P.SPELL_ENERGY_BOLT])
        # Its damage is its first SCHOOL_DAMAGE effect: Lightning Overload's copy scales to it.
        self.assertEqual(damage["type"], SCHOOL_DAMAGE)
        self.assertEqual(damage["_potency"]["total_potency"], P.ENERGY_BOLT_POTENCY)
        self.assertEqual(P.ENERGY_BOLT_POTENCY, 60.0)
        self.assertEqual((points["type"], points["implicit_target_a"]), (ADD_COMBO_POINTS, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual(points["base_points"] + points["die_sides"], 1)     # the value: 1 point
        self.assertNotIn("_potency", points)

    def test_elemental_immolation_is_immolate_as_an_instant_finisher(self):
        self.assert_copies(
            P.SPELL_ELEMENTAL_IMMOLATION, self.immolate,
            ("attributes", "dispel", "cooldown_ms", "mana_cost", "mana_cost_pct", "range_yards", "duration_ms"),
            ("AttributesEx4", "DefenseType", "FacingCasterFlags", "PreventionType", "SpellClassSet",
             "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "SpellVisualID_1", "StartRecoveryCategory",
             "StartRecoveryTime", "EffectSpellClassMaskC_1", "EffectSpellClassMaskC_2", "EffectSpellClassMaskC_3"))
        twin = self.spells[P.SPELL_ELEMENTAL_IMMOLATION]
        self.assertEqual(twin["school"], FIRE | NATURE)     # a real two-school spell (the two-school trap)
        self.assertEqual(twin["cast_time_ms"], 0)
        self.assertEqual(self.raw(P.SPELL_ELEMENTAL_IMMOLATION, "CastingTimeIndex"), 1)
        attr1 = self.raw(P.SPELL_ELEMENTAL_IMMOLATION, "AttributesEx")
        self.assertTrue(attr1 & ATTR1_FINISHING_MOVE_DAMAGE)
        self.assertFalse(attr1 & ATTR1_FINISHING_MOVE_DURATION)     # its duration is never stretched by points
        self.assertEqual((self.raw(P.SPELL_ELEMENTAL_IMMOLATION, "SpellClassSet"),
                          self.raw(P.SPELL_ELEMENTAL_IMMOLATION, "SpellClassMask_1")), (5, 0x4))

    def test_elemental_immolation_deals_20_percent_per_point_now_and_over_15_sec(self):
        dot, hit, fnb = self.effects(self.spells[P.SPELL_ELEMENTAL_IMMOLATION])
        original = self.effects(self.immolate)
        # The DoT is EFFECT_0, as Conflagrate and the Improved Immolate eruption read it.
        self.assertEqual((dot["type"], dot["apply_aura"]), (APPLY_AURA, AURA_PERIODIC_DAMAGE))
        self.assertEqual(dot["amplitude"], original[0]["amplitude"])
        self.assertEqual(dot["_potency"]["ticks"], 5)
        self.assertAlmostEqual(dot["_potency"]["total_potency"] * dot["_potency"]["ticks"], 20.0)
        self.assertEqual(hit["type"], SCHOOL_DAMAGE)
        self.assertEqual(hit["_potency"]["total_potency"], 20.0)
        self.assertEqual((fnb["type"], fnb["apply_aura"]), (APPLY_AURA, AURA_MOD_DAMAGE_FROM_CASTER))
        self.assertEqual((fnb["base_points"], original[2]["base_points"]), (-1, -1))
        for effect in (dot, hit):
            self.assertEqual(effect.get("points_per_combo_point", 0), 0)

    def test_elemental_immolation_shares_immolates_place(self):
        self.assertEqual([(row["id"], row["spell_id"]) for row in self.reg.spell_groups],
                         [(P.GROUP_IMMOLATE, P.SPELL_ELEMENTAL_IMMOLATION)])
        self.assertFalse(self.reg.spell_group_rules)       # the stock rule row is kept
        text = STOCK_GROUP_SQL.read_text()
        self.assertIn(f"({P.GROUP_IMMOLATE}, {P.IMMOLATE})", text)
        self.assertIn(f"({P.GROUP_IMMOLATE}, 2, 'Immolate and Unstable Affliction')", text)

    def test_the_twins_count_as_their_originals(self):
        added = {a.spell: a for a in P.ADDED_SPELLS}
        self.assertEqual(added[P.SPELL_ENERGY_BOLT], T.taught_spell(41, P.SPELL_ENERGY_BOLT, 7, P.LIGHTNING_BOLT))
        self.assertEqual(added[P.SPELL_ELEMENTAL_IMMOLATION],
                         T.taught_spell(41, P.SPELL_ELEMENTAL_IMMOLATION, 9, P.IMMOLATE))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        self.assertIn((P.SPELL_ENERGY_BOLT, 375), lines)            # shaman Elemental
        self.assertIn((P.SPELL_ELEMENTAL_IMMOLATION, 593), lines)   # warlock Destruction

    def test_the_icons_are_their_own(self):
        icons = {self.spells[s]["spell_icon_id"] for s in (P.SPELL_ENERGY_BOLT, P.SPELL_ELEMENTAL_IMMOLATION)}
        self.assertEqual(len(icons), 2)
        for icon in icons:
            self.assertNotIn(icon, (ICE_LANCE_ICON, self.bolt["spell_icon_id"], self.immolate["spell_icon_id"]))

    @unittest.skipUnless(SPELL_ICON_DBC.exists(), "the full SpellIcon.dbc is in the main checkout")
    def test_the_enchant_texture_is_its_icon(self):
        data = SPELL_ICON_DBC.read_bytes()
        _magic, count, _fields, size, _strings = struct.unpack("<4s4I", data[:20])
        strings = data[20 + count * size:]
        names = {}
        for index in range(count):
            icon_id, offset = struct.unpack("<2I", data[20 + index * size:28 + index * size])
            names[icon_id] = strings[offset:strings.index(b"\0", offset)].decode()
        self.assertEqual(names[P.ICON_ENCHANT].lower(), P.TEXTURE.lower())
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON_ENCHANT)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_ENERGY_BOLT, "spell_sha_ele_spell_hooks"), (P.SPELL_ENERGY_BOLT, "spell_custom_energy_bolt"),
            (P.SPELL_ELEMENTAL_IMMOLATION, "spell_custom_elemental_immolation"),
        })
        text = SCRIPT.read_text()
        self.assertIn("RegisterSpellScript(spell_custom_energy_bolt);", text)
        self.assertIn("RegisterSpellAndAuraScriptPair(spell_custom_elemental_immolation, "
                      "spell_custom_elemental_immolation_aura);", text)

    def test_no_proc_rows_and_no_spell_modifiers(self):
        self.assertFalse(self.reg.spell_procs)
        for spell_id in self.spells:
            for slot in "AB":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        bolt, immolation = enchant.clauses
        self.assertEqual(bolt.requires, T.all_of(P.LIGHTNING_BOLT))
        self.assertEqual(immolation.requires, T.all_of(P.IMMOLATE))
        for clause in enchant.clauses:
            self.assertFalse(clause.aura)
            self.assertNotIn("Requires", clause.text)
        self.assertNotEqual(enchant.icon, 'Interface\\Icons\\INV_Misc_QuestionMark')

    def test_the_tooltips_name_the_originals(self):
        self.assertTrue(self.raw(P.SPELL_ENERGY_BOLT, "Description_Lang_enUS").endswith("Counts as Lightning Bolt."))
        self.assertTrue(self.raw(P.SPELL_ELEMENTAL_IMMOLATION, "Description_Lang_enUS").endswith(
            "Counts as Immolate."))

    def test_the_header_agrees(self):
        text = HEADER.read_text()
        expected = {
            "SPELL_ELEMENTAL_DESTRUCTION_AURA": P.SPELL_ELEMENTAL_DESTRUCTION_AURA,
            "SPELL_ENERGY_BOLT": P.SPELL_ENERGY_BOLT, "SPELL_ELEMENTAL_IMMOLATION": P.SPELL_ELEMENTAL_IMMOLATION,
            "SPELL_LIGHTNING_BOLT": P.LIGHTNING_BOLT, "SPELL_IMMOLATE": P.IMMOLATE,
        }
        for name, value in expected.items():
            match = re.search(rf"\b{name}\s*=\s*(\d+)", text)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)
        for index, name in enumerate(("CLAUSE_ENERGY_BOLT", "CLAUSE_IMMOLATION"), start=1):
            self.assertRegex(text, rf"\b{name} = {index};")
        self.assertRegex(text, rf"\bMAX_COMBO_POINTS = {P.MAX_COMBO_POINTS};")


if __name__ == "__main__":
    unittest.main()
