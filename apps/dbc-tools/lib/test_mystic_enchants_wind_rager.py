"""
Classless enchants W4, Wind Rager: the spells `source/world/mystic_enchants_wind_rager.py` declares, the definition
`lib/mystic_enchants_w4/wind_rager.py`, and that the strikes' fresh warrior bits are read or carried by nothing else
(`source/classes/warrior`, the other enchant sources). The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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

from lib import dbcfmt, hero_abilities, source, spell_tables, state  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w4 import wind_rager as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_wind_rager.py"
WORLD = TOOL_ROOT / "source" / "world"
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantWindRager.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_wind_rager.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227130, 227149

PHYSICAL, NATURE = 1, 8
SCHOOL_DAMAGE, APPLY_AURA, WEAPON_PERCENT_DAMAGE = 2, 6, 31
AURA_DUMMY, AURA_PERIODIC_TRIGGER_SPELL = 4, 23
TARGET_UNIT_TARGET_ENEMY, TARGET_SRC_CASTER, TARGET_UNIT_SRC_AREA_ENEMY = 6, 22, 15
ATTR0_PASSIVE = 0x40
ATTR0_DO_NOT_DISPLAY = 0x80
ATTR0_NO_ACTIVE_DEFENSE = 0x00200000
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ATTR3_REQUIRES_OFF_HAND_WEAPON = 0x1000000
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
ICE_LANCE_ICON = 186
DAMAGING_ABILITY_GROUP_D2 = 0x8
FORBIDDEN = (0x01020003, 0x60, 0x80000000)      # warrior _masks.py FORBIDDEN_D0 / D1 / D2
NEW_BITS = P.WIND_STRIKE_D2 | P.HURRICANE_STRIKE_D2
STRIKES = (P.SPELL_WIND_STRIKE, P.SPELL_WIND_STRIKE_OFF_HAND, P.SPELL_HURRICANE_STRIKE,
           P.SPELL_HURRICANE_STRIKE_OFF_HAND)
MASK_COLUMNS = tuple(f"SpellClassMask_{w}" for w in "123") + tuple(
    f"EffectSpellClassMask{e}_{w}" for e in "ABC" for w in "123")


class WindRagerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.custom_attrs = {row["spell_id"]: row["attributes"] for row in cls.reg.custom_attrs}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def effects(self, spell_id: int) -> list[dict]:
        spell = self.spells[spell_id]
        return [spell[f"effect{i}"] for i in (1, 2, 3) if spell.get(f"effect{i}")]

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (54, FIRST, 79252))
        self.assertEqual(P.SPELL_WIND_RAGER_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 9)))

    def test_every_spell_is_in_the_block(self):
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name in ("SPELL_WIND_RAGER_AURA", "SPELL_WIND_STRIKE", "SPELL_WIND_STRIKE_OFF_HAND",
                     "SPELL_HURRICANE_STRIKE", "SPELL_HURRICANE_STRIKE_OFF_HAND", "SPELL_CALM_BEFORE_THE_STORM",
                     "SPELL_RISING_WINDS", "SPELL_RAMPANT_TORNADO", "SPELL_RAMPANT_TORNADO_DAMAGE", "CALM_MAX",
                     "RISING_WINDS_PER_WHIRLWIND", "RISING_WINDS_PER_STRIKE_HIT", "RISING_WINDS_AT",
                     "CLAUSE_WIND_STRIKE", "CLAUSE_HURRICANE_STRIKE", "CLAUSE_RISING_WINDS"):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), getattr(P, name), name)
        self.assertIn(f"SPELL_WHIRLWIND                 = {P.WHIRLWIND}", header)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        wind, hurricane, rising = enchant.clauses
        self.assertEqual((wind.requires, hurricane.requires), ((), ()))     # the taught strikes need nothing
        self.assertEqual(rising.requires, T.all_of(P.WHIRLWIND))
        self.assertIn("Wind Strike", wind.text)
        self.assertIn("Hurricane Strike", hurricane.text)
        self.assertIn("Calm Before the Storm", hurricane.text)
        self.assertIn("Rampant Tornado", rising.text)
        for clause in enchant.clauses:
            self.assertEqual(clause.aura, 0)
        for clause in (wind, hurricane):
            self.assertIn("off hand", clause.text)      # the tooltips say which weapons they need

    def test_the_two_buttons_are_taught_on_the_warrior_fury_tab(self):
        self.assertEqual(P.ADDED_SPELLS, (T.taught_spell(54, P.SPELL_WIND_STRIKE, 1),
                                          T.taught_spell(54, P.SPELL_HURRICANE_STRIKE, 1)))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        for spell_id in (P.SPELL_WIND_STRIKE, P.SPELL_HURRICANE_STRIKE):
            self.assertIn((spell_id, 256), lines)
            self.assertIn((spell_id, hero_abilities.skill_line_id(1)), lines)

    def test_each_strike_is_a_weapon_strike_as_nature(self):
        for spell_id, pct in ((P.SPELL_WIND_STRIKE, 60), (P.SPELL_WIND_STRIKE_OFF_HAND, 60),
                              (P.SPELL_HURRICANE_STRIKE, 90), (P.SPELL_HURRICANE_STRIKE_OFF_HAND, 90)):
            (hit,) = self.effects(spell_id)
            self.assertEqual((hit["type"], hit["implicit_target_a"]), (WEAPON_PERCENT_DAMAGE, TARGET_UNIT_TARGET_ENEMY))
            self.assertEqual(hit["_potency"]["weapon_percent"] if "weapon_percent" in hit.get("_potency", {})
                             else hit["base_points"] + hit["die_sides"], pct, spell_id)
            self.assertEqual(self.spells[spell_id]["school"], NATURE)
            self.assertEqual(self.raw(spell_id, "DefenseType"), 2)      # melee: weapon crit and avoidance

    def test_the_buttons(self):
        wind, hurricane = self.spells[P.SPELL_WIND_STRIKE], self.spells[P.SPELL_HURRICANE_STRIKE]
        self.assertEqual((wind["mana_cost"], wind["cooldown_ms"]), (200, 6000))      # 20 rage, 6 sec
        self.assertEqual((hurricane["mana_cost"], hurricane["cooldown_ms"]), (0, 0))
        self.assertEqual(self.raw(P.SPELL_HURRICANE_STRIKE, "CasterAuraSpell"), P.SPELL_CALM_BEFORE_THE_STORM)
        self.assertEqual(self.raw(P.SPELL_WIND_STRIKE, "CasterAuraSpell"), 0)
        for spell_id in (P.SPELL_WIND_STRIKE, P.SPELL_HURRICANE_STRIKE):
            self.assertFalse(self.spells[spell_id]["attributes"] & (ATTR0_PASSIVE | ATTR0_DO_NOT_DISPLAY))
            self.assertEqual((self.raw(spell_id, "EquippedItemClass"), self.raw(spell_id, "EquippedItemSubclass")),
                             (2, 173555))
            self.assertEqual((self.raw(spell_id, "StartRecoveryCategory"), self.raw(spell_id, "StartRecoveryTime")),
                             (133, 1500))
            self.assertFalse(self.raw(spell_id, "AttributesEx3") & ATTR3_REQUIRES_OFF_HAND_WEAPON)
            self.assertIn("off hand", self.raw(spell_id, "Description_Lang_enUS"))
            self.assertEqual(self.spells[spell_id]["range_yards"], 5.0)

    def test_the_off_hands(self):
        for spell_id in (P.SPELL_WIND_STRIKE_OFF_HAND, P.SPELL_HURRICANE_STRIKE_OFF_HAND):
            spell = self.spells[spell_id]
            self.assertTrue(spell["attributes"] & ATTR0_DO_NOT_DISPLAY)
            self.assertTrue(self.raw(spell_id, "AttributesEx3") & ATTR3_REQUIRES_OFF_HAND_WEAPON)
            self.assertEqual(self.raw(spell_id, "EquippedItemClass"), -1)   # the script's off-hand check gates it
            self.assertEqual(spell["mana_cost"], 0)
            self.assertGreater(spell["range_yards"], 100)                   # a script cast needs a real range

    def test_the_strikes_carry_only_their_fresh_bits(self):
        self.assertEqual((P.WIND_STRIKE_D2, P.HURRICANE_STRIKE_D2), (1 << 30, 1 << 29))
        for spell_id, bit in ((P.SPELL_WIND_STRIKE, P.WIND_STRIKE_D2), (P.SPELL_WIND_STRIKE_OFF_HAND, P.WIND_STRIKE_D2),
                              (P.SPELL_HURRICANE_STRIKE, P.HURRICANE_STRIKE_D2),
                              (P.SPELL_HURRICANE_STRIKE_OFF_HAND, P.HURRICANE_STRIKE_D2)):
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 4)
            self.assertEqual((self.raw(spell_id, "SpellClassMask_1"), self.raw(spell_id, "SpellClassMask_2"),
                              self.raw(spell_id, "SpellClassMask_3")), (0, 0, bit), spell_id)
            self.assertFalse(bit & (DAMAGING_ABILITY_GROUP_D2 | FORBIDDEN[2]))
        # Nothing else here carries or reads a class mask.
        for spell_id in set(self.spells) - set(STRIKES):
            for column in MASK_COLUMNS:
                self.assertFalse(self.raw(spell_id, column), (spell_id, column))

    def test_no_other_warrior_spell_carries_or_reads_the_new_bits(self):
        live = spell_tables.dsl_live_data(
            state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
            lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
            lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))
        warrior = registry.load_class_package(
            CLASSES / "warrior", ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
            existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
            shapeshift_index=state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM), live_data=live,
            creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)
        for spell in warrior.spells:
            raw = spell.get("raw_overrides") or {}
            if raw.get("SpellClassSet") != 4:
                continue
            for column in ("SpellClassMask_3", "EffectSpellClassMaskA_3", "EffectSpellClassMaskB_3",
                           "EffectSpellClassMaskC_3"):
                self.assertFalse(int(raw.get(column, 0) or 0) & NEW_BITS, (spell["id"], column))
        for row in warrior.spell_procs:
            if row["SpellFamilyName"] == 4:
                self.assertFalse(row["SpellFamilyMask2"] & NEW_BITS, row["SpellId"])

    def test_no_other_enchant_takes_the_new_bits(self):
        # The other W4 packages (Titanic Strike) take their own bits from d2 b9-b30.
        for path in sorted(WORLD.glob("mystic_enchants_*.py")):
            if path == SOURCE:
                continue
            reg = registry.load_class_file(
                path, ids_cfg=IDS, existing_group_ids=id_blocks._AnySet(),
                existing_creature_rows=id_blocks._AnyRows(),
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)
            for spell in reg.spells:
                raw = spell.get("raw_overrides") or {}
                if raw.get("SpellClassSet") != 4:
                    continue
                for column in MASK_COLUMNS:
                    if column.endswith("_3"):
                        self.assertFalse(int(raw.get(column, 0) or 0) & NEW_BITS, (path.name, spell["id"], column))

    def test_calm_before_the_storm_holds_two_charges(self):
        calm = self.spells[P.SPELL_CALM_BEFORE_THE_STORM]
        self.assertFalse(calm["attributes"] & ATTR0_PASSIVE)
        self.assertEqual(self.raw(P.SPELL_CALM_BEFORE_THE_STORM, "CumulativeAura"), P.CALM_MAX)
        self.assertEqual(P.CALM_MAX, 2)
        self.assertTrue(self.custom_attrs[P.SPELL_CALM_BEFORE_THE_STORM] & ATTR0_CU_AURA_CANNOT_BE_SAVED)

    def test_the_calm_proc_row_is_direct_physical_hits_with_a_6_sec_cooldown(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (0, 0, 0, 0))     # cross-class: family 0 plus the C++ check
        self.assertEqual(row["SchoolMask"], PHYSICAL)
        self.assertEqual(row["ProcFlags"], 0x4 | 0x10)                # melee swings, melee-class spells
        self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]), (0x1, 0x2, 0x3))
        self.assertEqual(row["AttributesMask"], 0x2)                  # triggered hits too (Execute's 20647)
        self.assertEqual((row["Chance"], row["Cooldown"]), (10.0, 6000))

    def test_rising_winds_and_the_tornado(self):
        rising = self.spells[P.SPELL_RISING_WINDS]
        self.assertEqual(self.raw(P.SPELL_RISING_WINDS, "CumulativeAura"), P.RISING_WINDS_AT)
        self.assertFalse(rising["attributes"] & ATTR0_PASSIVE)
        tornado = self.spells[P.SPELL_RAMPANT_TORNADO]
        (periodic,) = self.effects(P.SPELL_RAMPANT_TORNADO)
        self.assertEqual((periodic["type"], periodic["apply_aura"], periodic["amplitude"], periodic["trigger_spell"]),
                         (APPLY_AURA, AURA_PERIODIC_TRIGGER_SPELL, 1000, P.SPELL_RAMPANT_TORNADO_DAMAGE))
        self.assertEqual(tornado["duration_ms"], 6000)
        for spell_id in (P.SPELL_CALM_BEFORE_THE_STORM, P.SPELL_RISING_WINDS, P.SPELL_RAMPANT_TORNADO):
            self.assertTrue(self.custom_attrs[spell_id] & ATTR0_CU_AURA_CANNOT_BE_SAVED, spell_id)

    def test_the_tornado_tick_is_20_percent_attack_power_per_second(self):
        tick = self.spells[P.SPELL_RAMPANT_TORNADO_DAMAGE]
        (damage,) = self.effects(P.SPELL_RAMPANT_TORNADO_DAMAGE)
        self.assertEqual(damage["type"], SCHOOL_DAMAGE)
        self.assertEqual(damage["_potency"]["total_potency"], 20.0)
        self.assertEqual(damage["_potency"]["t_seconds"], 1.0)
        self.assertEqual(damage["_potency"]["sp_coefficient"], 0.0)   # decision 2: attack power only
        self.assertEqual((damage["implicit_target_a"], damage["implicit_target_b"], damage["radius_yards"]),
                         (TARGET_SRC_CASTER, TARGET_UNIT_SRC_AREA_ENEMY, 8.0))
        self.assertEqual(tick["school"], PHYSICAL)
        self.assertTrue(tick["attributes"] & ATTR0_NO_ACTIVE_DEFENSE)
        self.assertTrue(self.raw(P.SPELL_RAMPANT_TORNADO_DAMAGE, "AttributesEx3") & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertEqual(self.raw(P.SPELL_RAMPANT_TORNADO_DAMAGE, "SpellClassSet"), 0)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (FIRST, "spell_custom_wind_rager_enchant"),
            (P.SPELL_WIND_STRIKE, "spell_custom_wind_rager_strike"),
            (P.SPELL_HURRICANE_STRIKE, "spell_custom_wind_rager_strike"),
            (P.SPELL_WIND_STRIKE_OFF_HAND, "spell_custom_wind_rager_off_hand"),
            (P.SPELL_HURRICANE_STRIKE_OFF_HAND, "spell_custom_wind_rager_off_hand"),
            (P.WHIRLWIND, "spell_custom_wind_rager_whirlwind"),    # 1680 only, never its off hand 44949
        })
        text = SCRIPT.read_text()
        for name in ("spell_custom_wind_rager_enchant", "spell_custom_wind_rager_strike",
                     "spell_custom_wind_rager_off_hand", "spell_custom_wind_rager_whirlwind"):
            self.assertIn(f"RegisterSpellScript({name});", text)

    def test_the_aura_text_fits(self):
        text = self.raw(FIRST, "AuraDescription_Lang_enUS")
        self.assertLessEqual(len(text), 550)
        for part in (f"${P.SPELL_WIND_STRIKE}s1%", f"${P.SPELL_HURRICANE_STRIKE}s1%", "Calm Before the Storm",
                     "Rising Winds", "Rampant Tornado"):
            self.assertIn(part, text)

    def test_the_icons(self):
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON)
        for spell_id in self.spells:
            self.assertNotEqual(self.spells[spell_id]["spell_icon_id"], ICE_LANCE_ICON, spell_id)

    @unittest.skipUnless(SPELL_ICON_DBC.exists(), "the full SpellIcon.dbc is in the main checkout")
    def test_the_enchant_texture_is_its_icon(self):
        data = SPELL_ICON_DBC.read_bytes()
        _magic, count, _fields, size, _strings = struct.unpack("<4s4I", data[:20])
        strings = data[20 + count * size:]
        names = {}
        for index in range(count):
            icon_id, offset = struct.unpack("<2I", data[20 + index * size:28 + index * size])
            names[icon_id] = strings[offset:strings.index(b"\0", offset)].decode()
        self.assertEqual(names[P.ICON].lower(), P.TEXTURE.lower())


if __name__ == "__main__":
    unittest.main()
