"""
Classless enchants W6, Templar of Flame: the spells `source/world/mystic_enchants_templar_of_flame.py` declares and the
definition `lib/mystic_enchants_w6/templar_of_flame.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import lint, source  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w6 import templar_of_flame as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_templar_of_flame.py"
FIRST, LAST = 227350, 227369
CORE = TOOL_ROOT.parents[1]
HEADER = CORE / "src/server/game/Entities/Player/EnchantTemplarOfFlame.h"
SCRIPT = CORE / "src/server/scripts/Custom/custom_enchant_templar_of_flame.cpp"
SEAL_SOURCE = TOOL_ROOT / "source" / "classes" / "paladin" / "paladin_seal_spells.py"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ICE_LANCE_ICON, SOR_ICON = 186, 25
FERVOR = {   # the seventh seal type (W6 WP1): id -> (family, d0, d1, d2)
    227351: (10, 0x8000000, 0x20000000, 0),   # Seal of Fervor: Seal of Righteousness 21084's bits
    227352: (10, 0, 0, 0x200),                # passive (P)
    227353: (10, 0, 0, 0x200),                # passive, ability form (P)
    227354: (0, 0, 0, 0),                     # Primed: Fervor
    227355: (10, 0x800000, 0, 0),             # unleash (U)
    227356: (10, 0x800000, 0, 0),             # Deliverance unleash (U)
    227357: (10, 0x800000, 0, 0),             # burn (U)
    227358: (10, 0, 0, 0x200),                # Blade of Justice echo (P)
}
# The six stock entries of each seal table in PaladinMechanics.cpp, in SealType order, then Fervor's.
SEAL_TABLES = {
    "SEAL_SPELLS": "SPELL_SEAL_OF_{}", "PRIMED_SPELLS": "SPELL_PRIMED_{}", "UNLEASH_SPELLS": "SPELL_UNLEASH_{}",
    "UNLEASH_AOE_SPELLS": "SPELL_UNLEASH_{}_AOE", "PASSIVE_SPELLS": "SPELL_SEAL_OF_{}_HIT",
    "PASSIVE_NORMALIZED_SPELLS": "SPELL_SEAL_OF_{}_HIT_NORMALIZED",
}
FERVOR_ENTRY = {
    "SEAL_SPELLS": "SPELL_SEAL_OF_FERVOR", "PRIMED_SPELLS": "SPELL_PRIMED_FERVOR",
    "UNLEASH_SPELLS": "SPELL_UNLEASH_FERVOR", "UNLEASH_AOE_SPELLS": "SPELL_UNLEASH_FERVOR_AOE",
    "PASSIVE_SPELLS": "SPELL_SEAL_OF_FERVOR_HIT", "PASSIVE_NORMALIZED_SPELLS": "SPELL_SEAL_OF_FERVOR_HIT_NORMALIZED",
}
STOCK_SEALS = ("RIGHTEOUSNESS", "COMMAND", "VENGEANCE", "JUSTICE", "LIGHT", "WISDOM")


class TemplarOfFlameTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (65, FIRST, 79263))
        self.assertEqual(P.SPELL_TEMPLAR_OF_FLAME_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)


    def test_the_fervor_rows_carry_their_seal_bits(self):
        for spell_id, (family, d0, d1, d2) in FERVOR.items():
            raw = self.spells[spell_id]["raw_overrides"]
            self.assertEqual(int(raw.get("SpellClassSet", 0)), family, spell_id)
            self.assertEqual(tuple(int(raw.get(f"SpellClassMask_{n}", 0)) for n in (1, 2, 3)), (d0, d1, d2),
                             spell_id)

    def test_the_fervor_rows_name_their_scripts(self):
        names = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertIn((227351, "spell_pal_seal_aura"), names)
        self.assertIn((227354, "spell_pal_primed_aura"), names)
        self.assertIn((227355, "spell_pal_seal_unleash"), names)
        self.assertIn((227356, "spell_pal_seal_unleash"), names)

    def test_the_seal_procs_like_the_stock_seals_and_primed_is_one_at_a_time(self):
        (row,) = [r for r in self.reg.spell_procs if int(r["SpellId"]) == 227351]
        self.assertEqual(int(row["ProcFlags"]), 0x10014)
        self.assertEqual(int(row["SpellPhaseMask"]), 2)
        self.assertIn({"id": 1211, "spell_id": 227354}, [{"id": g["id"], "spell_id": g["spell_id"]}
                                                          for g in self.reg.spell_groups])

    def test_the_seal_tables_keep_the_six_stock_seals_and_add_fervor(self):
        # Classic: the six stock entries are unchanged and first; Fervor is the seventh (SealType::Fervor = 6).
        text = (CORE / "src/server/game/Entities/Unit/PaladinMechanics.cpp").read_text(encoding="utf-8")
        for table, pattern in SEAL_TABLES.items():
            body = re.search(rf"{table} =\s*\{{([^}}]*)\}}", text)
            self.assertIsNotNone(body, table)
            names = re.findall(r"(?:PaladinData|MysticEnchants::TemplarOfFlame)::(\w+)", body.group(1))
            self.assertEqual(names, [pattern.format(seal) for seal in STOCK_SEALS] + [FERVOR_ENTRY[table]], table)
        header = (CORE / "src/server/game/Entities/Unit/PaladinMechanics.h").read_text(encoding="utf-8")
        self.assertRegex(header, r"Righteousness = 0, Command, Vengeance, Justice, Light, Wisdom, Fervor, Count")

    def test_the_seal_is_out_of_cooldown_haste(self):
        player = (CORE / "src/server/game/Entities/Player/Player.cpp").read_text(encoding="utf-8")
        deny = re.search(r"CUSTOM_COOLDOWN_HASTE_DENY_LIST =\s*\{([^}]*)\}", player)
        self.assertIn(227351, [int(v) for v in re.findall(r"\d+", deny.group(1))])

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_seal_is_taught_and_counts_as_seal_of_righteousness(self):
        self.assertEqual(P.ADDED_SPELLS, (T.taught_spell(65, P.SPELL_SEAL_OF_FERVOR, 2, 21084),))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        self.assertIn((P.SPELL_SEAL_OF_FERVOR, 184), lines)    # Retribution
        # A taught spell that is not an auto attack keeps the swing timers (W5 review L1).
        self.assertTrue(self.raw(P.SPELL_SEAL_OF_FERVOR, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)

    def effect(self, spell_id: int, index: int = 0):
        return self.spells[spell_id]["_spell"].effects[index]

    def test_the_numbers(self):
        seal = self.spells[P.SPELL_SEAL_OF_FERVOR]
        self.assertEqual((seal["cooldown_ms"], seal["duration_ms"]), (30000, 10000))
        self.assertEqual(self.raw(P.SPELL_SEAL_OF_FERVOR, "CumulativeAura"), 10)
        for passive in (P.SPELL_SEAL_OF_FERVOR_HIT, P.SPELL_SEAL_OF_FERVOR_HIT_NORMALIZED):
            weapon = [e.weapon_potency for e in self.spells[passive]["_spell"].effects if e.weapon_potency]
            self.assertEqual(weapon, [20.0], passive)
        direct = self.effect(P.SPELL_UNLEASH_FERVOR)
        self.assertEqual((direct.sp_potency, direct.ap_potency), (80.0, 80.0))     # half and half
        burn = self.spells[P.SPELL_FERVOR_BURN]
        self.assertEqual(burn["duration_ms"], 3000)
        tick = self.effect(P.SPELL_FERVOR_BURN)
        self.assertEqual(tick.amplitude, 1000)
        self.assertAlmostEqual(tick.sp_potency * 3, 30.0)
        self.assertAlmostEqual(tick.ap_potency * 3, 30.0)
        aoe = self.effect(P.SPELL_UNLEASH_FERVOR_AOE)
        self.assertAlmostEqual(aoe.sp_potency, 80.0 * 30.0 / 81.2175, places=3)
        self.assertEqual(aoe.sp_potency, aoe.ap_potency)

    def test_the_aoe_share_is_the_stock_one(self):
        # Default 3: Deliverance's share is Deliverance of Righteousness 201075 over Judgement of Righteousness 201069,
        # in the data (the AoE unleash's potency) and in the C++ (the burn's script).
        stock = SEAL_SOURCE.read_text(encoding="utf-8")
        for name, value in (("unleash_righteousness_201069", P.STOCK_UNLEASH_POTENCY),
                            ("unleash_righteousness_aoe_201075", P.STOCK_UNLEASH_AOE_POTENCY)):
            found = re.search(rf"{name} = spell\([\s\S]*?_unleash_direct\(([\d.]+)\)", stock)
            self.assertIsNotNone(found, name)
            self.assertEqual(float(found.group(1)), value, name)
        header = HEADER.read_text(encoding="utf-8")
        self.assertIn(f"STOCK_UNLEASH_POTENCY = {P.STOCK_UNLEASH_POTENCY}f;", header)
        self.assertIn(f"STOCK_UNLEASH_AOE_POTENCY = {P.STOCK_UNLEASH_AOE_POTENCY}f;", header)
        self.assertIn(f"SPREAD_RADIUS = {P.SPREAD_RADIUS_YARDS}.0f;", header)

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        seal, spread = enchant.clauses
        self.assertEqual(seal.requires, T.all_of(21084, T.any_of(201060, 201061)))
        self.assertEqual(spread.requires, T.all_of(21084, T.any_of(201060, 201061), 2120))
        self.assertRegex(HEADER.read_text(), r"CLAUSE_SEAL\s*= 1,[\s\S]*CLAUSE_SPREAD\s*= 2,")

    def test_the_bindings(self):
        names = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(names, {
            (FIRST, "spell_custom_templar_of_flame_enchant"),
            (227351, "spell_pal_seal_aura"), (227351, "spell_custom_templar_of_flame_seal"),
            (227354, "spell_pal_primed_aura"),
            (227355, "spell_pal_seal_unleash"), (227356, "spell_pal_seal_unleash"),
            (227357, "spell_custom_templar_of_flame_burn"),
        })
        text = SCRIPT.read_text()
        for name in ("spell_custom_templar_of_flame_enchant", "spell_custom_templar_of_flame_seal"):
            self.assertIn(f"RegisterSpellScript({name});", text)
        self.assertIn("RegisterSpellAndAuraScriptPair(spell_custom_templar_of_flame_burn, "
                      "spell_custom_templar_of_flame_burn_aura);", text)

    def test_no_spell_modifiers(self):
        for spell_id in self.spells:
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_icons(self):
        for spell_id in self.spells:
            self.assertNotIn(self.spells[spell_id]["spell_icon_id"], (1, ICE_LANCE_ICON, SOR_ICON), spell_id)
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON_ENCHANT)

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

    def test_the_texts_fit_and_use_us_spelling(self):
        for spell_id in self.spells:
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                text = self.raw(spell_id, column) or ""
                self.assertLessEqual(len(text), 550 if column.startswith("Aura") else 10000, (spell_id, column))
                self.assertIsNone(re.search(r"colour|armour|defence", text, re.I), spell_id)
                self.assertNotIn("|", text)
        for clause in P.ENCHANTS[0].clauses:
            self.assertIsNone(re.search(r"colour|armour|defence", clause.text, re.I))

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])


if __name__ == "__main__":
    unittest.main()
