"""
Classless enchants W5, Arcane Gunslinger: the spells `source/world/mystic_enchants_arcane_gunslinger.py` declares, the
definition `lib/mystic_enchants_w5/arcane_gunslinger.py`, and that Arcane Bullet is a hunter shot on WP1's bit (d0 b29)
that no other enchant source carries. The rules every enchant keeps are `lib/test_mystic_enchants.py`; the bit's place
in the hunter masks is `lib/test_hunter_w5_shot_bits.py`.
"""

from __future__ import annotations

import importlib.util
import re
import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import hero_abilities, source, spell_tables  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w5 import arcane_gunslinger as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_arcane_gunslinger.py"
WORLD = TOOL_ROOT / "source" / "world"
MASKS_PY = TOOL_ROOT / "source" / "classes" / "hunter" / "_masks.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantArcaneGunslinger.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_arcane_gunslinger.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227210, 227229

ARCANE = 64
APPLY_AURA, WEAPON_PERCENT_DAMAGE, NORMALIZED_WEAPON_DMG = 6, 31, 121
AURA_ADD_PCT_MODIFIER = 108
SPELLMOD_DAMAGE = 0
TARGET_UNIT_TARGET_ENEMY = 6
ATTR0_PASSIVE = 0x40
ATTR0_USES_RANGED_SLOT = 0x2
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
ICE_LANCE_ICON = 186
FAMILY_HUNTER = 9
MASK_COLUMNS = tuple(f"SpellClassMask_{w}" for w in "123") + tuple(
    f"EffectSpellClassMask{e}_{w}" for e in "ABC" for w in "123")


def _load_masks():
    spec = importlib.util.spec_from_file_location("hunter_masks_gunslinger", MASKS_PY)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class ArcaneGunslingerTest(unittest.TestCase):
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
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (58, FIRST, 79256))
        self.assertEqual(P.SPELL_ARCANE_GUNSLINGER_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 3)))

    def test_every_spell_is_in_the_block(self):
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name, value in (("SPELL_ARCANE_GUNSLINGER_AURA", P.SPELL_ARCANE_GUNSLINGER_AURA),
                            ("SPELL_ARCANE_BULLET", P.SPELL_ARCANE_BULLET), ("SPELL_GUNSLINGER", P.SPELL_GUNSLINGER),
                            ("SPELL_AUTO_SHOT", P.AUTO_SHOT), ("SPELL_ARCANE_SHOT", P.ARCANE_SHOT),
                            ("SPELL_ARCANE_SHOT_FREE", P.ARCANE_SHOT_FREE), ("SPELL_ARCANE_BARRAGE", P.ARCANE_BARRAGE),
                            ("SPELL_MISSILE_BARRAGE", P.MISSILE_BARRAGE), ("GUNSLINGER_MAX", P.GUNSLINGER_MAX),
                            ("GUNSLINGER_PCT", P.GUNSLINGER_PCT), ("CLAUSE_GUNSLINGER", P.CLAUSE_GUNSLINGER),
                            ("CLAUSE_ARCANE_BULLET", P.CLAUSE_ARCANE_BULLET)):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        stacks, bullet = enchant.clauses
        self.assertEqual(stacks.requires, T.all_of(P.ARCANE_SHOT))
        self.assertEqual(bullet.requires, T.all_of(P.ARCANE_SHOT))
        for part in ("Auto Shot", "Gunslinger", "Arcane Barrage", "Arcane Bullet", "Missile Barrage", "4%", "15 sec"):
            self.assertIn(part, stacks.text)
        for part in ("Arcane Bullet", "150% weapon damage as Arcane", "12 sec", "bow, gun or crossbow"):
            self.assertIn(part, bullet.text)
        for clause in enchant.clauses:
            self.assertEqual(clause.aura, 0)

    def test_arcane_bullet_is_taught_on_the_hunter_marksmanship_tab(self):
        self.assertEqual(P.ADDED_SPELLS, (T.taught_spell(58, P.SPELL_ARCANE_BULLET, 3),))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        self.assertIn((P.SPELL_ARCANE_BULLET, 163), lines)
        self.assertIn((P.SPELL_ARCANE_BULLET, hero_abilities.skill_line_id(3)), lines)

    def test_arcane_bullet_is_150_percent_ranged_weapon_damage_as_arcane(self):
        bullet = self.spells[P.SPELL_ARCANE_BULLET]
        normalized, weapon = self.effects(P.SPELL_ARCANE_BULLET)
        self.assertEqual((normalized["type"], normalized["base_points"]), (NORMALIZED_WEAPON_DMG, -1))
        self.assertEqual((weapon["type"], weapon["implicit_target_a"]),
                         (WEAPON_PERCENT_DAMAGE, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual(weapon["_potency"]["total_potency"], 150.0)
        self.assertEqual(weapon["_potency"]["kind"], "weapon")
        self.assertEqual(bullet["school"], ARCANE)

    def test_arcane_bullet_is_a_hunter_shot(self):
        spell_id = P.SPELL_ARCANE_BULLET
        bullet = self.spells[spell_id]
        self.assertEqual(self.raw(spell_id, "SpellClassSet"), FAMILY_HUNTER)
        self.assertEqual((self.raw(spell_id, "SpellClassMask_1"), self.raw(spell_id, "SpellClassMask_2"),
                          self.raw(spell_id, "SpellClassMask_3")), (0x20000000, 0, 0))
        self.assertEqual((self.raw(spell_id, "EquippedItemClass"), self.raw(spell_id, "EquippedItemSubclass")),
                         (2, 262156))       # bow, gun, crossbow: ranged attack power and the ranged weapon
        self.assertTrue(bullet["attributes"] & ATTR0_USES_RANGED_SLOT)
        self.assertFalse(bullet["attributes"] & ATTR0_PASSIVE)
        self.assertEqual(self.raw(spell_id, "DefenseType"), 3)
        self.assertEqual(self.raw(spell_id, "CastingTimeIndex"), 18)       # instant despite the ranged slot
        self.assertEqual((bullet["range_yards"], self.raw(spell_id, "RangeIndex")), (35.0, 114))
        self.assertEqual((bullet["cooldown_ms"], bullet["category_cooldown_ms"], bullet.get("category", 0)),
                         (12000, 0, 0))     # its own cooldown, never Arcane Shot's category 1173
        self.assertEqual((self.raw(spell_id, "StartRecoveryCategory"), self.raw(spell_id, "StartRecoveryTime")),
                         (133, 1500))
        self.assertIn("bow, gun or crossbow", self.raw(spell_id, "Description_Lang_enUS"))

    def test_the_bullet_bit_is_wp1s_hunter_shot_bit(self):
        m = _load_masks()
        self.assertEqual(m.ARCANE_BULLET, P.ARCANE_BULLET_D0)
        self.assertEqual(m.ARCANE_SHOT, P.ARCANE_SHOT_D0)
        self.assertTrue(m.HUNTER_SHOTS[0] & P.ARCANE_BULLET_D0)
        for name in ("WILD_QUIVER_PROC", "THRILL_PROC", "HUNTING_PARTY_PROC", "LOCK_AND_LOAD_PROC", "STEADY_SHOT_MASK"):
            self.assertFalse(getattr(m, name)[0] & P.ARCANE_BULLET_D0, name)

    def test_gunslinger_raises_arcane_shot_and_arcane_bullet(self):
        spell_id = P.SPELL_GUNSLINGER
        buff = self.spells[spell_id]
        (mod,) = self.effects(spell_id)
        self.assertEqual((mod["type"], mod["apply_aura"], mod["misc_value"], mod["base_points"] + mod["die_sides"]),
                         (APPLY_AURA, AURA_ADD_PCT_MODIFIER, SPELLMOD_DAMAGE, P.GUNSLINGER_PCT))
        self.assertEqual(self.raw(spell_id, "SpellClassSet"), FAMILY_HUNTER)    # never family 0 (every spell)
        self.assertEqual(self.raw(spell_id, "EffectSpellClassMaskA_1"), 0x800 | 0x20000000)
        for column in MASK_COLUMNS:
            if column != "EffectSpellClassMaskA_1":
                self.assertFalse(self.raw(spell_id, column), column)
        self.assertEqual(self.raw(spell_id, "CumulativeAura"), 5)
        self.assertEqual(buff["duration_ms"], 15000)
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE)        # the player sees the stacks
        self.assertTrue(self.custom_attrs[spell_id] & ATTR0_CU_AURA_CANNOT_BE_SAVED)

    def test_the_enchant_aura_carries_no_mask(self):
        for column in MASK_COLUMNS:
            self.assertFalse(self.raw(FIRST, column), column)

    def test_the_gunslinger_proc_row_is_landed_ranged_hits(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (0, 0, 0, 0))     # family 0 plus the C++ id check
        self.assertEqual(row["ProcFlags"], 0x40 | 0x100)              # ranged auto attack, ranged-class spells
        self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]), (0x1, 0x2, 0x3))
        self.assertEqual(row["AttributesMask"], 0x2)
        self.assertEqual((row["Chance"], row["Cooldown"]), (100.0, 0))

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (FIRST, "spell_custom_arcane_gunslinger_enchant"),
            (P.SPELL_ARCANE_BULLET, "spell_custom_arcane_gunslinger_bullet"),
            (P.ARCANE_BARRAGE, "spell_custom_arcane_gunslinger_barrage"),
            (P.MISSILE_BARRAGE, "spell_custom_arcane_gunslinger_missile_barrage"),
        })
        text = SCRIPT.read_text()
        for _spell, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", text)

    def test_the_aura_text_fits(self):
        text = self.raw(FIRST, "AuraDescription_Lang_enUS")
        self.assertLessEqual(len(text), 550)
        for part in (f"${P.SPELL_GUNSLINGER}s1%", f"${P.SPELL_ARCANE_BULLET}s2%", "Missile Barrage",
                     "bow, gun or crossbow"):
            self.assertIn(part, text)

    def test_no_other_enchant_carries_the_bullet_bit(self):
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
                if raw.get("SpellClassSet") == FAMILY_HUNTER:
                    self.assertFalse(int(raw.get("SpellClassMask_1", 0) or 0) & P.ARCANE_BULLET_D0,
                                     (path.name, spell["id"]))

    def test_the_icons(self):
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON)
        self.assertEqual(self.spells[P.SPELL_ARCANE_BULLET]["spell_icon_id"], P.ICON_ARCANE_BULLET)
        self.assertEqual(self.spells[P.SPELL_GUNSLINGER]["spell_icon_id"], P.ICON_GUNSLINGER)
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
