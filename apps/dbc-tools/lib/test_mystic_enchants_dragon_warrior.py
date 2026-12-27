"""
Classless enchants W4, Dragon Warrior: the spells `source/world/mystic_enchants_dragon_warrior.py` declares and the
definition `lib/mystic_enchants_w4/dragon_warrior.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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

from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w4 import dragon_warrior as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_dragon_warrior.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantDragonWarrior.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_dragon_warrior.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227110, 227129

SCHOOL_DAMAGE, APPLY_AURA = 2, 6
AURA_DUMMY, AURA_MOD_DECREASE_SPEED = 4, 33
TARGET_SRC_CASTER, TARGET_UNIT_SRC_AREA_ENEMY = 22, 15
ATTR0_PASSIVE = 0x40
ATTR0_NO_ACTIVE_DEFENSE = 0x00200000
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ATTR0_CU_IGNORE_ARMOR = 0x8000
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
ICE_LANCE_ICON = 186
MASK_COLUMNS = tuple(f"SpellClassMask_{w}" for w in "123") + tuple(
    f"EffectSpellClassMask{e}_{w}" for e in "ABC" for w in "123")


class DragonWarriorTest(unittest.TestCase):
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
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (53, FIRST, 79251))
        self.assertEqual(P.SPELL_DRAGON_WARRIOR_AURA, FIRST)
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2])

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name, value in (("SPELL_DRAGON_WARRIOR_AURA", P.SPELL_DRAGON_WARRIOR_AURA),
                            ("SPELL_DRAGON_WARRIOR_BUFF", P.SPELL_DRAGON_WARRIOR_BUFF),
                            ("SPELL_DRAGON_FURY", P.SPELL_DRAGON_FURY), ("SPELL_SLAM", P.SLAM),
                            ("SPELL_BLOODTHIRST", P.BLOODTHIRST), ("SPELL_EXECUTE_DAMAGE", P.EXECUTE_DAMAGE),
                            ("SLAM_BONUS_PCT", P.SLAM_BONUS_PCT)):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)

    def test_one_clause_slam_first(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.SLAM, T.any_of(P.BLOODTHIRST, P.EXECUTE)))
        self.assertEqual(clause.aura, 0)
        self.assertFalse(P.ADDED_SPELLS)

    def test_the_buff_is_visible_unsaved_and_reaches_no_spell(self):
        buff = self.spells[P.SPELL_DRAGON_WARRIOR_BUFF]
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE)
        self.assertEqual(buff["duration_ms"], 15000)
        (effect,) = self.effects(P.SPELL_DRAGON_WARRIOR_BUFF)
        self.assertEqual((effect["type"], effect["apply_aura"]), (APPLY_AURA, AURA_DUMMY))
        self.assertEqual(effect["base_points"] + effect["die_sides"], P.SLAM_BONUS_PCT)
        self.assertIn("$s1%", self.raw(P.SPELL_DRAGON_WARRIOR_BUFF, "AuraDescription_Lang_enUS"))
        self.assertTrue(self.custom_attrs[P.SPELL_DRAGON_WARRIOR_BUFF] & ATTR0_CU_AURA_CANNOT_BE_SAVED)
        # The Bloodsurge trap: its d0 0x600000 also reaches Cleave. This buff carries no spell modifier and no class
        # mask at all; only the Slam binding reads and spends it.
        self.assertFalse(self.raw(P.SPELL_DRAGON_WARRIOR_BUFF, "ProcTypeMask"))
        self.assertEqual(self.raw(P.SPELL_DRAGON_WARRIOR_BUFF, "ProcCharges"), 0)
        for spell_id in self.spells:
            for column in MASK_COLUMNS:
                self.assertFalse(self.raw(spell_id, column), (spell_id, column))
        self.assertFalse(self.reg.spell_procs)

    def test_dragon_fury_is_40_percent_attack_power_that_ignores_armor_and_slows(self):
        fury = self.spells[P.SPELL_DRAGON_FURY]
        damage, slow = self.effects(P.SPELL_DRAGON_FURY)
        self.assertEqual(damage["type"], SCHOOL_DAMAGE)
        self.assertEqual(damage["_potency"]["total_potency"], 40.0)
        # Decision 2: attack power only.
        self.assertEqual(damage["_potency"]["sp_coefficient"], 0.0)
        self.assertGreater(damage["_potency"]["ap_coefficient"], 0.0)
        self.assertEqual((slow["type"], slow["apply_aura"]), (APPLY_AURA, AURA_MOD_DECREASE_SPEED))
        self.assertEqual(slow["base_points"] + slow["die_sides"], -50)
        for effect in (damage, slow):
            self.assertEqual((effect["implicit_target_a"], effect["implicit_target_b"]),
                             (TARGET_SRC_CASTER, TARGET_UNIT_SRC_AREA_ENEMY))
            self.assertEqual(effect["radius_yards"], 8.0)
        self.assertEqual(fury["duration_ms"], 4000)
        self.assertEqual(fury["school"], 1)
        self.assertTrue(self.custom_attrs[P.SPELL_DRAGON_FURY] & ATTR0_CU_IGNORE_ARMOR)
        self.assertTrue(fury["attributes"] & ATTR0_NO_ACTIVE_DEFENSE)
        self.assertTrue(self.raw(P.SPELL_DRAGON_FURY, "AttributesEx3") & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertEqual(self.raw(P.SPELL_DRAGON_FURY, "SpellClassSet"), 0)
        self.assertEqual(self.raw(P.SPELL_DRAGON_FURY, "SpellLevel"), P.SPELL_LEVEL_SLAM)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_DRAGON_WARRIOR_AURA, "spell_custom_dragon_warrior_enchant"),
            (P.BLOODTHIRST, "spell_custom_dragon_warrior_grant"),
            (P.EXECUTE_DAMAGE, "spell_custom_dragon_warrior_grant"),
            (P.SLAM, "spell_custom_dragon_warrior_slam"),
        })
        text = SCRIPT.read_text()
        for name in ("spell_custom_dragon_warrior_enchant", "spell_custom_dragon_warrior_grant",
                     "spell_custom_dragon_warrior_slam"):
            self.assertIn(f"RegisterSpellScript({name});", text)

    def test_the_texts(self):
        (enchant,) = P.ENCHANTS
        text = enchant.clauses[0].text
        for part in ("Bloodthirst and Execute", "15 sec", "50% more", "Dragon Fury", "ignores armor", "8 yards",
                     "50% for 4 sec"):
            self.assertIn(part, text)
        self.assertNotIn("Requires", text)
        aura = self.raw(FIRST, "AuraDescription_Lang_enUS")
        self.assertIn(f"${P.SPELL_DRAGON_WARRIOR_BUFF}s1%", aura)
        self.assertNotIn("deals Physical damage", aura)     # the roar's damage is written out
        self.assertLessEqual(len(aura), 550)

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
