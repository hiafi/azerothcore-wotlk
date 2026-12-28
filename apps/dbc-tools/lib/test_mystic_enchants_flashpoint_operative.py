"""
Classless enchants W5, Flashpoint Operative: the spells `source/world/mystic_enchants_flashpoint_operative.py` declares
and the definition `lib/mystic_enchants_w5/flashpoint_operative.py`. The rules every enchant keeps are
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
from lib.mystic_enchants_w5 import flashpoint_operative as P  # noqa: E402
from source.classes.hunter import _masks as m  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_flashpoint_operative.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantFlashpointOperative.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_flashpoint_operative.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227230, 227249

FIRE = 0x4
FAMILY_MAGE, FAMILY_HUNTER = 3, 9
EFFECT_WEAPON_PERCENT_DAMAGE = 31
AURA_DUMMY, AURA_ADD_FLAT_MODIFIER, AURA_ADD_PCT_MODIFIER = 4, 107, 108
SPELLMOD_DAMAGE, SPELLMOD_CRITICAL_CHANCE, SPELLMOD_DOT = 0, 7, 22
ATTR0_USES_RANGED_SLOT = 0x2
ATTR0_DO_NOT_DISPLAY = 0x80
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ICE_LANCE_ICON = 186
PET_ABILITY = 0x10000000                       # d1 b28, never in a reader mask


def req(*spells):
    return tuple(Requirement(KIND_SPELL, s) for s in spells)


def amount(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


def effect_mask(raw: dict, effect: str) -> tuple[int, int, int]:
    return tuple(raw.get(f"EffectSpellClassMask{effect}_{dword}", 0) for dword in (1, 2, 3))


class FlashpointOperativeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (59, FIRST, 79257))
        self.assertEqual(P.SPELL_FLASHPOINT_OPERATIVE_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 5)))
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_has_the_same_ids_and_numbers(self):
        text = HEADER.read_text()
        for name in ("SPELL_FLASHPOINT_OPERATIVE_AURA", "SPELL_BURST_SHOT", "SPELL_POWDER_BURN",
                     "SPELL_FLASHPOINT_HUNTER", "SPELL_FLASHPOINT_MAGE", "EXPLOSIVE_SHOT", "AIMED_SHOT", "PYROBLAST"):
            value = getattr(P, name)
            cpp = name if name.startswith("SPELL_") else f"SPELL_{name}"
            self.assertRegex(text, rf"{cpp}\s*=\s*{value},", name)
        self.assertIn(f"POWDER_BURN_MAX_STACKS = {P.POWDER_BURN_MAX_STACKS};", text)
        self.assertIn(f"POWDER_BURN_PCT = {P.POWDER_BURN_PYROBLAST_PCT};", text)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        burst, powder = enchant.clauses
        self.assertEqual(burst.requires, (req(P.EXPLOSIVE_SHOT, P.AIMED_SHOT),))
        self.assertEqual(powder.requires, (req(P.EXPLOSIVE_SHOT, P.AIMED_SHOT), req(P.PYROBLAST)))
        self.assertEqual(enchant.icon, P.TEXTURE)
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_burst_shot_is_a_hunter_shot_on_its_own_bit(self):
        shot = self.spells[P.SPELL_BURST_SHOT]
        raw = shot["raw_overrides"]
        self.assertEqual(shot["school"], FIRE)
        self.assertEqual(raw["SpellClassSet"], FAMILY_HUNTER)
        self.assertEqual((raw.get("SpellClassMask_1", 0), raw.get("SpellClassMask_2", 0),
                          raw.get("SpellClassMask_3", 0)), m.BURST_SHOT_MASK)
        # The bit is in the hunter shot masks (Mortal Shots, Ranged Weapon Specialization) and in no proc composite.
        for mask in (m.HUNTER_SHOTS, m.RWS_SHOTS, m.MORTAL_SHOTS_MASK):
            self.assertTrue(mask[0] & m.BURST_SHOT)
        for mask in (m.THRILL_PROC, m.HUNTING_PARTY_PROC, m.WILD_QUIVER_PROC, m.STEADY_SHOT_MASK,
                     m.LOCK_AND_LOAD_PROC, m.RAPID_KILLING_BUFF):
            self.assertFalse(mask[0] & m.BURST_SHOT, mask)
        # Ranged weapon damage on ranged attack power: the ranged weapon class, the ranged slot, a ranged defense.
        self.assertEqual((raw["EquippedItemClass"], raw["EquippedItemSubclass"], raw["DefenseType"]), (2, 262156, 3))
        self.assertTrue(shot["attributes"] & ATTR0_USES_RANGED_SLOT)
        (damage,) = [e for e in (shot["effect1"], shot["effect2"], shot["effect3"]) if e]
        self.assertEqual((damage["type"], amount(damage)), (EFFECT_WEAPON_PERCENT_DAMAGE, P.BURST_SHOT_WEAPON_PCT))
        self.assertEqual(damage["_potency"]["kind"], "weapon")
        self.assertTrue(raw["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertGreater(shot["range_yards"], 100)
        self.assertGreater(raw["Speed"], 0)
        self.assertEqual(shot["category"], 0)

    def test_powder_burn(self):
        burn = self.spells[P.SPELL_POWDER_BURN]
        self.assertEqual(burn["raw_overrides"]["CumulativeAura"], P.POWDER_BURN_MAX_STACKS)
        self.assertEqual(burn["duration_ms"], P.POWDER_BURN_DURATION_S * 1000)
        self.assertEqual((burn["effect1"]["apply_aura"], amount(burn["effect1"])),
                         (AURA_DUMMY, P.POWDER_BURN_PYROBLAST_PCT))
        self.assertEqual(burn["raw_overrides"].get("SpellClassSet", 0), 0)

    def test_the_buff_halves(self):
        hunter_mask = (m.MORTAL_SHOTS_MASK[0] | m.AUTO_SHOT | m.SERPENT_STING, m.MORTAL_SHOTS_MASK[1],
                       m.MORTAL_SHOTS_MASK[2])
        for spell_id, family, mask in ((P.SPELL_FLASHPOINT_HUNTER, FAMILY_HUNTER, hunter_mask),
                                       (P.SPELL_FLASHPOINT_MAGE, FAMILY_MAGE, (0, 0x30000, 0))):
            buff = self.spells[spell_id]
            raw = buff["raw_overrides"]
            self.assertEqual(raw["SpellClassSet"], family, spell_id)
            self.assertEqual(buff["duration_ms"], P.FLASHPOINT_DURATION_S * 1000)
            damage, dot, crit = buff["effect1"], buff["effect2"], buff["effect3"]
            self.assertEqual((damage["apply_aura"], damage["misc_value"], amount(damage)),
                             (AURA_ADD_PCT_MODIFIER, SPELLMOD_DAMAGE, P.FLASHPOINT_DAMAGE_PCT))
            self.assertEqual((dot["apply_aura"], dot["misc_value"], amount(dot)),
                             (AURA_ADD_PCT_MODIFIER, SPELLMOD_DOT, P.FLASHPOINT_DAMAGE_PCT))
            self.assertEqual((crit["apply_aura"], crit["misc_value"], amount(crit)),
                             (AURA_ADD_FLAT_MODIFIER, SPELLMOD_CRITICAL_CHANCE, P.FLASHPOINT_CRIT_PCT))
            for effect in "ABC":
                self.assertEqual(effect_mask(raw, effect), mask, (spell_id, effect))
        # The hunter half: every hunter shot (the three W5 shots included), no trap, strike, bomb or pet bit.
        self.assertEqual(hunter_mask, (0xA0067801, 0x80800004, 0x78000A41))
        self.assertFalse(hunter_mask[1] & PET_ABILITY)
        for bit, dword in ((m.TRAP, 0), (m.EXPLOSIVE_TRAP_EFFECT, 0), (m.MONGOOSE_BITE, 0), (m.MANTIS_STRIKE, 1),
                           (m.WILDFIRE_BOMB, 1), (m.RAPTOR_STRIKE, 2), (m.PET_BASIC_ATTACK, 2),
                           (m.COMMANDED_PET_SPELL, 2), (m.IMMOLATION_TRAP_EFFECT, 2), (m.KILL_COMMAND, 1)):
            self.assertFalse(hunter_mask[dword] & bit, hex(bit))
        for shot_mask in (m.ARCANE_BULLET_MASK, m.BURST_SHOT_MASK, m.LOCUST_SHOT_MASK):
            self.assertTrue(any(a & b for a, b in zip(hunter_mask, shot_mask)))
        # The Living Bomb half is hidden and not cancelable; the visible half is cancelable (its removal takes the
        # hidden one, spell_custom_flashpoint_operative_buff).
        self.assertTrue(self.spells[P.SPELL_FLASHPOINT_MAGE]["attributes"] & ATTR0_DO_NOT_DISPLAY)
        self.assertFalse(self.spells[P.SPELL_FLASHPOINT_HUNTER]["attributes"] & ATTR0_DO_NOT_DISPLAY)

    def test_no_triple_damage_icon_and_the_texts_fit(self):
        for spell in self.spells.values():
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON)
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
            (FIRST, "spell_custom_flashpoint_operative_enchant"),
            (P.SPELL_BURST_SHOT, "spell_custom_burst_shot"),
            (P.SPELL_FLASHPOINT_HUNTER, "spell_custom_flashpoint_operative_buff"),
            (P.EXPLOSIVE_SHOT, "spell_custom_flashpoint_operative_trigger"),
            (P.AIMED_SHOT, "spell_custom_flashpoint_operative_trigger"),
            (P.PYROBLAST, "spell_custom_flashpoint_operative_pyroblast"),
        })
        text = SCRIPT.read_text()
        for _spell, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", text)


if __name__ == "__main__":
    unittest.main()
