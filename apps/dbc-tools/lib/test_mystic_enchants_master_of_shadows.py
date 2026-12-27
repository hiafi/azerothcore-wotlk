"""
Classless enchants W4, Master of Shadows: the spells `source/world/mystic_enchants_master_of_shadows.py` declares and
the definition `lib/mystic_enchants_w4/master_of_shadows.py`. The rules every enchant keeps are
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
from lib.mystic_enchants_w4 import master_of_shadows as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_master_of_shadows.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantMasterOfShadows.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_master_of_shadows.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227030, 227049

SHADOW = 0x20
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY = 2, 3
AURA_MOD_DAMAGE_PERCENT_DONE, AURA_MOD_SPELL_CRIT_CHANCE_SCHOOL = 79, 71
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ATTR3_ALWAYS_HIT = 0x40000
ICE_LANCE_ICON = 186


def req(*spells):
    return tuple(Requirement(KIND_SPELL, s) for s in spells)


def amount(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


class MasterOfShadowsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (49, FIRST, 79247))
        self.assertEqual(P.SPELL_MASTER_OF_SHADOWS_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 4)))
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_has_the_same_ids(self):
        text = HEADER.read_text()
        for name in ("SPELL_MASTER_OF_SHADOWS_AURA", "SPELL_SHADOW_STRIKE", "SPELL_APPRENTICE_OF_SHADOWS",
                     "SPELL_MASTER_OF_SHADOWS_BUFF", "SINISTER_STRIKE", "EVISCERATE", "GARROTE", "RUPTURE"):
            value = getattr(P, name)
            cpp = name if name.startswith("SPELL_") else f"SPELL_{name}"
            self.assertRegex(text, rf"{cpp}\s*=\s*{value},", name)
        self.assertIn(f"APPRENTICE_MAX_STACKS = {P.APPRENTICE_MAX_STACKS};", text)

    def test_no_class_set_no_class_mask_and_no_triple_damage_icon(self):
        # Family 0 and no class bit: Sinister Strike's d0 0x2 would spend Blindside 203831 and the Glyph, and a rogue
        # family would let Blade Flurry, Executioner and Zoldyck read Shadow Strike.
        self.assertEqual(P.ADDED_SPELLS, ())
        for spell in self.spells.values():
            raw = spell["raw_overrides"]
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON)
            self.assertEqual(raw.get("SpellClassSet", 0), 0, spell["id"])
            for key, value in raw.items():
                if key.startswith(("SpellClassMask", "EffectSpellClassMask")):
                    self.assertEqual(value, 0, (spell["id"], key))

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        strike, master = enchant.clauses
        self.assertEqual(strike.requires, (req(P.SINISTER_STRIKE),))
        self.assertEqual(master.requires, (req(P.SINISTER_STRIKE), req(P.EVISCERATE, P.RUPTURE)))
        self.assertEqual(enchant.icon, P.TEXTURE)

    def test_shadow_strike(self):
        strike = self.spells[P.SPELL_SHADOW_STRIKE]
        self.assertEqual(strike["school"], SHADOW)
        damage, pct, crit = strike["effect1"], strike["effect2"], strike["effect3"]
        self.assertEqual(damage["type"], EFFECT_SCHOOL_DAMAGE)
        potency = damage["_potency"]
        self.assertEqual(potency["total_potency"], P.SHADOW_STRIKE_AP_POTENCY + P.SHADOW_STRIKE_SP_POTENCY)
        self.assertEqual(P.SHADOW_STRIKE_SP_POTENCY, P.SHADOW_STRIKE_AP_POTENCY / 4)   # decision 2: a quarter on SP
        self.assertEqual(potency["ap_token"], "$AP")                                 # melee attack power
        for passed in (pct, crit):
            self.assertEqual((passed["type"], passed["base_points"], passed["die_sides"]), (EFFECT_DUMMY, 0, 0))
        raw = strike["raw_overrides"]
        self.assertTrue(raw["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertTrue(raw["AttributesEx3"] & ATTR3_ALWAYS_HIT)
        self.assertEqual(raw["DefenseType"], 1)
        self.assertGreater(strike["range_yards"], 100)
        self.assertEqual(strike["category"], 0)

    def test_the_stacks_and_the_buff(self):
        apprentice = self.spells[P.SPELL_APPRENTICE_OF_SHADOWS]
        self.assertEqual(apprentice["raw_overrides"]["CumulativeAura"], P.APPRENTICE_MAX_STACKS)
        self.assertEqual(apprentice["duration_ms"], P.APPRENTICE_DURATION_S * 1000)
        buff = self.spells[P.SPELL_MASTER_OF_SHADOWS_BUFF]
        self.assertEqual(buff["duration_ms"], P.MASTER_DURATION_S * 1000)
        damage, crit = buff["effect1"], buff["effect2"]
        self.assertEqual((damage["apply_aura"], damage["misc_value"], amount(damage)),
                         (AURA_MOD_DAMAGE_PERCENT_DONE, SHADOW, P.MASTER_DAMAGE_PCT))
        self.assertEqual((crit["apply_aura"], crit["misc_value"], amount(crit)),
                         (AURA_MOD_SPELL_CRIT_CHANCE_SCHOOL, SHADOW, P.MASTER_CRIT_PCT))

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
            (FIRST, "spell_custom_master_of_shadows_enchant"),
            (P.SPELL_SHADOW_STRIKE, "spell_custom_shadow_strike"),
            (P.SINISTER_STRIKE, "spell_custom_master_of_shadows_hit"),
            (P.EVISCERATE, "spell_custom_master_of_shadows_hit"),
            (P.RUPTURE, "spell_custom_master_of_shadows_rupture"),
            (P.GARROTE, "spell_custom_master_of_shadows_bleed"),
            (P.RUPTURE, "spell_custom_master_of_shadows_bleed"),
        })
        text = SCRIPT.read_text()
        for _spell, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", text)


if __name__ == "__main__":
    unittest.main()
