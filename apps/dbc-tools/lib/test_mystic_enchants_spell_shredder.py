"""
Classless enchants W6, Spell Shredder: the spells `source/world/mystic_enchants_spell_shredder.py` declares and the
definition `lib/mystic_enchants_w6/spell_shredder.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import lint  # noqa: E402
from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w6 import spell_shredder as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_spell_shredder.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantSpellShredder.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_spell_shredder.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227430, 227449

FIRE, NATURE, FROST = 0x4, 0x8, 0x10
AURA_DUMMY = 4
ICE_LANCE_ICON = 186


class SpellShredderTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & kit.ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def raw(self, spell_id, key, default=0):
        return self.spells[spell_id]["raw_overrides"].get(key, default)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (69, FIRST, 79267))
        self.assertEqual(P.SPELL_SPELL_SHREDDER_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 7)))
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_matches_the_ids(self):
        header = HEADER.read_text()
        for name in ("SPELL_SPELL_SHREDDER_AURA", "SPELL_FIRE_SHREDDER", "SPELL_FROST_SHREDDER",
                     "SPELL_NATURE_SHREDDER", "SPELL_FIRE_SHRED", "SPELL_FROST_SHRED", "SPELL_NATURE_SHRED"):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), getattr(P, name), name)

    def test_one_clause_mortal_strike_first(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.MORTAL_STRIKE, T.any_of(P.FIREBALL, P.FROSTBOLT,
                                                                            P.LIGHTNING_BOLT)))
        self.assertLessEqual(len(clause.text), 550)
        self.assertNotIn("Requires", clause.text)
        for part in ("Fireball, Frostbolt and Lightning Bolt", "20 sec", "All three", "Mortal Strike",
                     "attack power and spell power", "critical strike", "Lightning Overload"):
            self.assertIn(part, clause.text)

    def test_nothing_is_taught(self):
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_proc_row_is_one_per_cast_and_never_sees_triggered_casts(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["SpellFamilyName"], row["SchoolMask"], row["AttributesMask"]), (0, 0, 0))
        self.assertEqual((row["SpellFamilyMask0"], row["SpellFamilyMask1"], row["SpellFamilyMask2"]), (0, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellPhaseMask"], row["Chance"]), (0x10000, 1, 100))
        self.assertTrue(row["HitMask"] & 1)

    def test_three_buffs_twenty_seconds_dummies_never_saved(self):
        for (_bolt, buff, _hit, element, icon, _visual), school in zip(P.ELEMENTS, (FIRE, FROST, NATURE)):
            spell = self.spells[buff]
            self.assertEqual(spell["name"], f"{element} Shredder")
            self.assertEqual(int(spell["school"]), school)
            self.assertEqual(spell["duration_ms"], 20000)
            self.assertEqual(int(spell["effect1"]["apply_aura"]), AURA_DUMMY)
            self.assertIsNone(spell["effect2"])
            self.assertFalse(self.raw(buff, "CumulativeAura"))
            self.assertEqual(spell["spell_icon_id"], icon)
            self.assertIn(buff, self.unsaved)

    def test_the_hits_are_strike_hits_with_no_class_bit(self):
        for (_bolt, _buff, hit, _element, _icon, visual), school in zip(P.ELEMENTS, (FIRE, FROST, NATURE)):
            spell = self.spells[hit]
            self.assertEqual(int(spell["school"]), school)
            self.assertEqual(self.raw(hit, "SpellClassSet"), 0)
            for key in ("SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3"):
                self.assertFalse(self.raw(hit, key), key)
            self.assertEqual(self.raw(hit, "DefenseType"), kit.DEFENSE_MAGIC)
            self.assertFalse(self.raw(hit, "Mechanic"))
            self.assertEqual(self.raw(hit, "SpellLevel"), 20)
            self.assertEqual(self.raw(hit, "SpellVisualID_1"), visual)
            damage = spell["_spell"].effects[0]
            self.assertEqual((damage.ap_potency, damage.sp_potency), (30.0, 7.5))
            self.assertIn((hit, kit.STRIKE_HIT_SCRIPT), self.scripts)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (FIRST, "spell_custom_spell_shredder_enchant"),
            (P.MORTAL_STRIKE, "spell_custom_spell_shredder_mortal_strike"),
            (P.SPELL_FIRE_SHRED, kit.STRIKE_HIT_SCRIPT),
            (P.SPELL_FROST_SHRED, kit.STRIKE_HIT_SCRIPT),
            (P.SPELL_NATURE_SHRED, kit.STRIKE_HIT_SCRIPT),
        })
        text = SCRIPT.read_text()
        for _spell, name in self.scripts:
            if name != kit.STRIKE_HIT_SCRIPT:
                self.assertIn(f"RegisterSpellScript({name});", text)

    def test_no_class_mask_anywhere(self):
        # Nothing here modifies another spell: no aura carries a family or an effect class mask.
        for spell_id in self.spells:
            for letter in "ABC":
                for dword in (1, 2, 3):
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{letter}_{dword}"), spell_id)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_the_texts_fit(self):
        for spell in self.spells.values():
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS", "")), 550, spell["id"])

    def test_the_icons(self):
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON_ENCHANT)
        for spell_id in self.spells:
            self.assertNotEqual(self.spells[spell_id]["spell_icon_id"], ICE_LANCE_ICON, spell_id)
            self.assertNotEqual(self.spells[spell_id]["spell_icon_id"], kit.ICON_PLACEHOLDER, spell_id)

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


if __name__ == "__main__":
    unittest.main()
