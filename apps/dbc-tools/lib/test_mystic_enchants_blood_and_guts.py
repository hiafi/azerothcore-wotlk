"""
Classless enchants W4, Blood and Guts: the spells `source/world/mystic_enchants_blood_and_guts.py` declares, the
definition `lib/mystic_enchants_w4/blood_and_guts.py`, Disembowel against Rupture, and Disembowel's class bit in the
rogue package (`source/classes/rogue/`). The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib import hero_abilities  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w4 import blood_and_guts as P  # noqa: E402
from lib.mystic_enchants_w4 import blood_for_the_blood_god as BB  # noqa: E402
from source.classes.rogue import _masks as m  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_blood_and_guts.py"
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantBloodAndGuts.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_blood_and_guts.cpp"
ROGUE_MECHANICS = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Unit" / "RogueMechanics.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227050, 227069

PHYSICAL = 1
SCHOOL_DAMAGE, APPLY_AURA = 2, 6
AURA_PERIODIC_DAMAGE = 3
TARGET_UNIT_TARGET_ENEMY = 6
MECHANIC_BLEED = 15
POWER_ENERGY = 3
ATTR1_FINISHING_MOVE_DAMAGE = 0x00100000
ATTR1_FINISHING_MOVE_DURATION = 0x00400000
ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
ICE_LANCE_ICON = 186
DISEMBOWEL_BIT_D2 = 0x2000000           # d2 b25
FINISHER_GROUP_D2 = 0x40000             # d2 b18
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


def raw_of(spell: dict, column: str) -> int:
    return int(spell["raw_overrides"].get(column, 0) or 0)


class BloodAndGutsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.rogue = load_package("rogue")
        cls.rupture = cls.rogue[P.RUPTURE]

    def raw(self, spell_id: int, column: str) -> int:
        return raw_of(self.spells[spell_id], column)

    def effects(self, spell: dict) -> list[dict]:
        return [spell[f"effect{i}"] for i in (1, 2, 3) if spell.get(f"effect{i}")]

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (50, FIRST, 79248))
        self.assertEqual(P.SPELL_BLOOD_AND_GUTS_AURA, FIRST)
        self.assertEqual(P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, FIRST + 1)     # IsRogueBleed names it (W4 WP1)
        self.assertEqual(P.SPELL_BLOOD_AND_GUTS_SPLASH, FIRST + 2)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 3)))

    def test_every_spell_is_in_the_block(self):
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name in ("SPELL_BLOOD_AND_GUTS_AURA", "SPELL_BLOOD_AND_GUTS_DISEMBOWEL", "SPELL_BLOOD_AND_GUTS_SPLASH"):
            found = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(found, name)
            self.assertEqual(int(found.group(1)), getattr(P, name), name)
        self.assertRegex(header, rf"SPELL_EXECUTE_DAMAGE\s*=\s*{P.EXECUTE_DAMAGE}\b")
        self.assertRegex(header, rf"SPLASH_PCT = {P.SPLASH_PCT};")
        self.assertRegex(header, rf"SPLASH_TARGETS = {P.SPLASH_TARGETS};")
        self.assertRegex(header, rf"SPLASH_RADIUS = {P.SPLASH_RADIUS}\.0f;")
        self.assertIn("case MysticEnchants::BloodAndGuts::SPELL_BLOOD_AND_GUTS_DISEMBOWEL:",
                      ROGUE_MECHANICS.read_text())

    def test_disembowel_is_a_rogue_finisher_like_rupture(self):
        spell = self.spells[P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL]
        for column in ("school", "attributes", "power_type", "range_yards"):
            self.assertEqual(spell[column], self.rupture[column], column)
        for column in ("AttributesEx", "AttributesEx3", "AttributesEx4", "AttributesEx6", "DefenseType",
                       "PreventionType", "FacingCasterFlags", "EquippedItemClass", "EquippedItemSubclass",
                       "SpellClassSet", "SpellVisualID_1", "StartRecoveryCategory", "StartRecoveryTime"):
            self.assertEqual(self.raw(P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, column), raw_of(self.rupture, column),
                             column)
        attr1 = self.raw(P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, "AttributesEx")
        self.assertTrue(attr1 & ATTR1_FINISHING_MOVE_DAMAGE)
        self.assertFalse(attr1 & ATTR1_FINISHING_MOVE_DURATION)       # 6 sec at every point count
        self.assertEqual(self.raw(P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, "SpellClassSet"), 8)
        self.assertEqual((spell["mana_cost"], spell["power_type"]), (25, POWER_ENERGY))
        self.assertEqual(spell["cast_time_ms"], 0)
        self.assertEqual(spell["duration_ms"], 6000)
        self.assertIn(spell.get("max_duration_ms") or 6000, (6000,))
        self.assertEqual(spell["mechanic"], MECHANIC_BLEED)

    def test_disembowel_bleeds_20_per_point_over_6_sec(self):
        (dot,) = self.effects(self.spells[P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL])
        self.assertEqual((dot["type"], dot["apply_aura"]), (APPLY_AURA, AURA_PERIODIC_DAMAGE))
        self.assertEqual((dot["implicit_target_a"], dot["mechanic"]), (TARGET_UNIT_TARGET_ENEMY, MECHANIC_BLEED))
        self.assertEqual(dot["amplitude"], 2000)
        self.assertEqual(dot["_potency"]["ticks"], 3)
        self.assertAlmostEqual(dot["_potency"]["total_potency"] * dot["_potency"]["ticks"], 20.0)
        self.assertEqual(P.DISEMBOWEL_AP_PER_POINT, 20.0)
        # Attack power only (decision 2): one point's worth; the script multiplies by the points spent.
        self.assertFalse(dot.get("sp_potency"))
        self.assertEqual(dot.get("points_per_combo_point", 0), 0)

    def test_disembowels_class_bits(self):
        self.assertEqual(m.DISEMBOWEL, DISEMBOWEL_BIT_D2)
        self.assertEqual(m.DISEMBOWEL_CLASS, (0, 0, DISEMBOWEL_BIT_D2 | FINISHER_GROUP_D2))
        self.assertEqual(tuple(self.raw(P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, f"SpellClassMask_{n}") for n in (1, 2, 3)),
                         (0, 0, DISEMBOWEL_BIT_D2 | FINISHER_GROUP_D2))
        # Hunger for Blood's ticks and Wound Poison's bleed bonus read it: their S2 masks plus d2 b25.
        self.assertEqual(m.HUNGER_FOR_BLOOD_READ_W4, (0x110100, 0, 0x1A00 | DISEMBOWEL_BIT_D2))
        self.assertEqual(m.WOUND_BLEED_READ_W4, (0x100100, 0, 0x1800 | DISEMBOWEL_BIT_D2))

    def test_only_disembowel_carries_its_bit_and_only_two_spells_read_it(self):
        carriers, readers = [], []
        for spell_id, spell in self.rogue.items():
            if raw_of(spell, "SpellClassMask_3") & DISEMBOWEL_BIT_D2:
                carriers.append(spell_id)
            for letter in "ABC":
                if raw_of(spell, f"EffectSpellClassMask{letter}_3") & DISEMBOWEL_BIT_D2:
                    readers.append((spell_id, letter))
        self.assertEqual(carriers, [])
        self.assertEqual(sorted(readers), [(P.WOUND_POISON, "A"), (P.HUNGER_FOR_BLOOD, "A")])
        for spell_id in (P.HUNGER_FOR_BLOOD, P.WOUND_POISON):
            self.assertEqual(raw_of(self.rogue[spell_id], "SpellClassSet"), 8, spell_id)
        for spell_id, spell in self.spells.items():
            if spell_id != P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL:
                for n in (1, 2, 3):
                    self.assertFalse(raw_of(spell, f"SpellClassMask_{n}"), spell_id)
            for letter in "ABC":
                for n in (1, 2, 3):
                    self.assertFalse(raw_of(spell, f"EffectSpellClassMask{letter}_{n}"), spell_id)

    def test_the_splash(self):
        splash = self.spells[P.SPELL_BLOOD_AND_GUTS_SPLASH]
        (damage,) = self.effects(splash)
        self.assertEqual(splash["school"], PHYSICAL)
        self.assertEqual((damage["type"], damage["implicit_target_a"]), (SCHOOL_DAMAGE, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual((damage["base_points"], damage["die_sides"]), (0, 0))     # the cast value arrives as passed
        self.assertNotIn("_potency", damage)
        self.assertGreaterEqual(splash["range_yards"], 1000.0)       # script-cast: a spell without range gets none
        self.assertEqual(self.raw(P.SPELL_BLOOD_AND_GUTS_SPLASH, "SpellClassSet"), 0)
        self.assertEqual(self.raw(P.SPELL_BLOOD_AND_GUTS_SPLASH, "DefenseType"), 2)     # melee crit
        self.assertTrue(self.raw(P.SPELL_BLOOD_AND_GUTS_SPLASH, "AttributesEx3") & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertEqual((P.SPLASH_PCT, P.SPLASH_TARGETS, P.SPLASH_RADIUS), (50, 5, 8))

    def test_the_icons(self):
        icons = [self.spells[s]["spell_icon_id"] for s in sorted(self.spells)]
        self.assertEqual(len(set(icons)), 3)
        self.assertNotIn(ICE_LANCE_ICON, icons)
        self.assertNotIn(self.rupture["spell_icon_id"], icons)
        # no W4 enchant's icon and not Bathe in Blood's (Blood for the Blood God's 2774 and 2957)
        for other in (BB.ICON_ENCHANT, BB.ICON_BATHE_IN_BLOOD, BB.ICON_FAVOR):
            self.assertNotIn(other, (P.ICON_DISEMBOWEL, P.ICON_SPLASH))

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
        for icon in (P.ICON_DISEMBOWEL, P.ICON_SPLASH):
            self.assertIn(icon, names)

    def test_disembowel_is_taught_on_the_assassination_tab(self):
        (added,) = P.ADDED_SPELLS
        self.assertEqual(added, T.taught_spell(50, P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, 4))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        self.assertEqual(lines, {(P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, 253),
                                 (P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, hero_abilities.skill_line_id(4))})

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, "spell_custom_disembowel"),
            (P.SPELL_BLOOD_AND_GUTS_SPLASH, "spell_custom_blood_and_guts_splash"),
            (P.EXECUTE_DAMAGE, "spell_custom_blood_and_guts_execute"),
        })
        text = SCRIPT.read_text()
        self.assertIn("RegisterSpellAndAuraScriptPair(spell_custom_disembowel, spell_custom_disembowel_aura);", text)
        self.assertIn("RegisterSpellScript(spell_custom_blood_and_guts_execute);", text)
        self.assertIn("RegisterSpellScript(spell_custom_blood_and_guts_splash);", text)
        self.assertFalse(self.reg.spell_procs)

    def test_the_clause_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        # ruling B: a warrior's points count too (Fury of the Titans 51 or Warrior's Edge 52 slotted)
        self.assertEqual(clause.requires, T.all_of(P.EXECUTE, T.any_of(P.SINISTER_STRIKE, P.BACKSTAB, P.MUTILATE,
                                                                       T.enchant_on(51), T.enchant_on(52))))
        self.assertEqual(P.CLAUSE, 1)
        self.assertNotIn("Requires", clause.text)
        for number in ("50%", "5 other enemies", "8 yards", "6 sec"):
            self.assertIn(number, clause.text)

    def test_the_texts_fit(self):
        for spell in self.spells.values():
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS") or ""), 550)
        self.assertNotIn("colour", P.TEXT.lower())


if __name__ == "__main__":
    unittest.main()
