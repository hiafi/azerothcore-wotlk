"""
Classless enchants W6, Elemental Assassin: the spells `source/world/mystic_enchants_elemental_assassin.py` declares and
the definition `lib/mystic_enchants_w6/elemental_assassin.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_types import KIND_SPELL, Requirement  # noqa: E402
from lib.mystic_enchants_w6 import elemental_assassin as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_elemental_assassin.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantElementalAssassin.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_elemental_assassin.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227370, 227389

AURA_DUMMY, AURA_ADD_PCT_MODIFIER = 4, 108
SPELLMOD_DAMAGE = 0
ICE_LANCE_ICON = 186
MASK_COLUMNS = tuple(f"EffectSpellClassMask{letter}_{n}" for letter in "ABC" for n in (1, 2, 3))
SHOCKS = (P.EARTH_SHOCK, P.FLAME_SHOCK, P.FROST_SHOCK)


def req(*spells):
    return tuple(Requirement(KIND_SPELL, s) for s in spells)


def amount(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


class ElementalAssassinTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (66, FIRST, 79264))
        self.assertEqual(P.SPELL_ELEMENTAL_ASSASSIN_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 8)))
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_has_the_same_ids(self):
        text = HEADER.read_text()
        for name in ("SPELL_ELEMENTAL_ASSASSIN_AURA", "SPELL_BLADE_NATURE", "SPELL_BLADE_FIRE", "SPELL_BLADE_FROST",
                     "SPELL_BLADE_NATURE_BACKSTAB", "SPELL_BLADE_FIRE_BACKSTAB", "SPELL_BLADE_FROST_BACKSTAB",
                     "SPELL_ELEMENTAL_ASSASSIN_BUFF", "BACKSTAB", "EARTH_SHOCK", "FLAME_SHOCK", "FROST_SHOCK"):
            value = getattr(P, name)
            cpp = name if name.startswith("SPELL_") else f"SPELL_{name}"
            self.assertRegex(text, rf"{cpp}\s*=\s*{value},", name)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        blades, assassin = enchant.clauses
        self.assertEqual(blades.requires, (req(P.BACKSTAB, P.STORMSTRIKE), req(*SHOCKS)))
        self.assertEqual(assassin.requires, (req(P.BACKSTAB), req(*SHOCKS)))
        self.assertEqual(P.ADDED_SPELLS, ())
        self.assertEqual(enchant.icon, P.TEXTURE)

    def test_each_blade_raises_only_stormstrike(self):
        # Family 11 d2 0x1400: Stormstrike's strikes 32175 / 32176 and the Ascendance cleaves 202413 / 202415, no other
        # spell (stock DBC and live spell_dbc, census-w6/WP3-REPORT.md "Mask audit").
        for _shock, blade_id, _half in P.BLADES:
            blade = self.spells[blade_id]
            raw = blade["raw_overrides"]
            effect = blade["effect1"]
            self.assertEqual((effect["apply_aura"], effect["misc_value"], amount(effect)),
                             (AURA_ADD_PCT_MODIFIER, SPELLMOD_DAMAGE, P.BLADE_DAMAGE_PCT))
            self.assertEqual(raw["SpellClassSet"], P.FAMILY_SHAMAN)
            masks = {key: raw.get(key, 0) for key in MASK_COLUMNS if raw.get(key, 0)}
            self.assertEqual(masks, {"EffectSpellClassMaskA_3": P.STORMSTRIKE_STRIKES_D2})
            self.assertEqual(blade["duration_ms"], P.BLADE_DURATION_S * 1000)
            self.assertFalse(blade.get("effect2"))

    def test_each_backstab_half_raises_only_backstab(self):
        for _shock, blade_id, half_id in P.BLADES:
            half = self.spells[half_id]
            raw = half["raw_overrides"]
            effect = half["effect1"]
            self.assertEqual((effect["apply_aura"], effect["misc_value"], amount(effect)),
                             (AURA_ADD_PCT_MODIFIER, SPELLMOD_DAMAGE, P.BLADE_DAMAGE_PCT))
            self.assertEqual(raw["SpellClassSet"], P.FAMILY_ROGUE)
            masks = {key: raw.get(key, 0) for key in MASK_COLUMNS if raw.get(key, 0)}
            self.assertEqual(masks, {"EffectSpellClassMaskA_1": P.BACKSTAB_D0})
            self.assertEqual(half["duration_ms"], -1)       # lives exactly as long as its blade
            self.assertIn((blade_id, "spell_custom_elemental_blade"), self.scripts)

    def test_the_buff_is_a_dummy_without_charges_or_masks(self):
        buff = self.spells[P.SPELL_ELEMENTAL_ASSASSIN_BUFF]
        raw = buff["raw_overrides"]
        damage, extra = buff["effect1"], buff["effect2"]
        self.assertEqual((damage["apply_aura"], amount(damage)), (AURA_DUMMY, P.ASSASSIN_DAMAGE_PCT))
        self.assertEqual((extra["apply_aura"], amount(extra)), (AURA_DUMMY, P.ASSASSIN_EXTRA_S))
        self.assertEqual(raw.get("SpellClassSet", 0), 0)
        self.assertFalse(raw.get("ProcCharges", 0))
        for key in MASK_COLUMNS:
            self.assertEqual(raw.get(key, 0), 0, key)
        self.assertEqual(buff["duration_ms"], P.ASSASSIN_DURATION_S * 1000)

    def test_no_spell_carries_a_class_bit(self):
        for spell in self.spells.values():
            raw = spell["raw_overrides"]
            for dword in (1, 2, 3):
                self.assertEqual(raw.get(f"SpellClassMask_{dword}", 0), 0, spell["id"])
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON)
            self.assertNotEqual(spell["spell_icon_id"], 1)    # no placeholder

    def test_the_texts_fit(self):
        for spell in self.spells.values():
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS", "")), 550, spell["id"])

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
            (FIRST, "spell_custom_elemental_assassin_enchant"),
            (P.SPELL_BLADE_NATURE, "spell_custom_elemental_blade"),
            (P.SPELL_BLADE_FIRE, "spell_custom_elemental_blade"),
            (P.SPELL_BLADE_FROST, "spell_custom_elemental_blade"),
            *((shock, "spell_custom_elemental_assassin_shock") for shock in SHOCKS),
            (P.BACKSTAB, "spell_custom_elemental_assassin_backstab"),
        })
        text = SCRIPT.read_text()
        for _spell, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", text)


if __name__ == "__main__":
    unittest.main()
