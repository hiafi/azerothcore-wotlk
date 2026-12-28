"""
Classless enchants W6, Stormborn: the spells `source/world/mystic_enchants_stormborn.py` declares and the definition
`lib/mystic_enchants_w6/stormborn.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w6 import stormborn as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_stormborn.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantStormborn.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_stormborn.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227490, 227509

SCHOOL_DAMAGE, APPLY_AURA = 2, 6
AURA_DUMMY, AURA_ADD_FLAT_MODIFIER, AURA_MOD_MELEE_HASTE = 4, 107, 138
SPELLMOD_COOLDOWN = 11
TARGET_UNIT_CONE_ENEMY_104 = 104
ATTR0_PASSIVE = 0x40
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
ICE_LANCE_ICON = 186
NATURE = 8
MASK_COLUMNS = tuple(f"SpellClassMask_{w}" for w in "123") + tuple(
    f"EffectSpellClassMask{e}_{w}" for e in "ABC" for w in "123")


class StormbornTest(unittest.TestCase):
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
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (72, FIRST, 79270))
        self.assertEqual(P.SPELL_STORMBORN_AURA, FIRST)
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2, FIRST + 3])

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name, value in (("SPELL_STORMBORN_AURA", P.SPELL_STORMBORN_AURA),
                            ("SPELL_STORMBORN_COOLDOWN", P.SPELL_STORMBORN_COOLDOWN),
                            ("SPELL_STORMBORN_HASTE", P.SPELL_STORMBORN_HASTE),
                            ("SPELL_RAGING_GALE", P.SPELL_RAGING_GALE),
                            ("SPELL_SHAMANISTIC_RAGE", P.SHAMANISTIC_RAGE),
                            ("CLAUSE_COOLDOWN", P.CLAUSE_COOLDOWN), ("CLAUSE_HASTE", P.CLAUSE_HASTE),
                            ("CLAUSE_CONE", P.CLAUSE_CONE), ("CLAUSE_SHIELD_CUT", P.CLAUSE_SHIELD_CUT),
                            ("CLAUSE_MAELSTROM_CUT", P.CLAUSE_MAELSTROM_CUT),
                            ("CLAUSE_MAELSTROM_DAMAGE", P.CLAUSE_MAELSTROM_DAMAGE),
                            ("CONE_FULL_TARGETS", P.CONE_FULL_TARGETS), ("SHIELD_CUT_MS", P.SHIELD_CUT_MS),
                            ("SHIELD_CUT_LIMIT_MS", P.SHIELD_CUT_LIMIT_S * 1000),
                            ("MAELSTROM_CUT_MS", P.MAELSTROM_CUT_MS),
                            ("MAELSTROM_CUT_STACKS", P.MAELSTROM_CUT_STACKS),
                            ("MAELSTROM_PCT_PER_STACK", P.MAELSTROM_PCT_PER_STACK)):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)

    def test_the_clauses_key_first_and_decision_8_a(self):
        (enchant,) = P.ENCHANTS
        bolts = T.any_of(P.LIGHTNING_BOLT, P.CHAIN_LIGHTNING)
        self.assertEqual([c.requires for c in enchant.clauses], [
            T.all_of(P.STORMSTRIKE),
            T.all_of(P.SHAMANISTIC_RAGE),
            T.all_of(P.STORMSTRIKE, P.SHAMANISTIC_RAGE),
            T.all_of(P.SHAMANISTIC_RAGE, P.LIGHTNING_SHIELD),
            T.all_of(P.SHAMANISTIC_RAGE, P.MAELSTROM_WEAPON, bolts),
            T.all_of(P.MAELSTROM_WEAPON, bolts),
        ])
        self.assertEqual([c.aura for c in enchant.clauses], [P.SPELL_STORMBORN_COOLDOWN, 0, 0, 0, 0, 0])
        self.assertFalse(P.ADDED_SPELLS)
        # No Elemental Mastery (16166) or Shamanism anywhere (decision 8 A).
        needs = {need.value for clause in enchant.clauses for group in clause.requires for need in group}
        self.assertNotIn(16166, needs)

    def test_the_cooldown_aura_reaches_stormstrike_alone(self):
        (effect,) = self.effects(P.SPELL_STORMBORN_COOLDOWN)
        self.assertEqual((effect["type"], effect["apply_aura"], effect["misc_value"]),
                         (APPLY_AURA, AURA_ADD_FLAT_MODIFIER, SPELLMOD_COOLDOWN))
        self.assertEqual(effect["base_points"] + effect["die_sides"], -3000)
        self.assertEqual(self.raw(P.SPELL_STORMBORN_COOLDOWN, "SpellClassSet"), P.FAMILY_SHAMAN)
        # Effect 1, dword 1: Stormstrike 17364's own d1 0x1000000; never d1 0x10 (the strikes 32175/32176 share it).
        for column in MASK_COLUMNS:
            expected = 0x1000000 if column == "EffectSpellClassMaskA_2" else 0
            self.assertEqual(self.raw(P.SPELL_STORMBORN_COOLDOWN, column), expected, column)
        self.assertTrue(self.spells[P.SPELL_STORMBORN_COOLDOWN]["attributes"] & ATTR0_PASSIVE)

    def test_no_other_spell_carries_a_class_mask_or_a_proc_row(self):
        for spell_id in self.spells:
            if spell_id == P.SPELL_STORMBORN_COOLDOWN:
                continue
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0, spell_id)
            self.assertFalse(self.raw(spell_id, "ProcTypeMask"), spell_id)
            for column in MASK_COLUMNS:
                self.assertFalse(self.raw(spell_id, column), (spell_id, column))
        self.assertFalse(self.reg.spell_procs)

    def test_the_haste_buff(self):
        buff = self.spells[P.SPELL_STORMBORN_HASTE]
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE)
        self.assertEqual(buff["duration_ms"], 15000)
        (effect,) = self.effects(P.SPELL_STORMBORN_HASTE)
        self.assertEqual((effect["type"], effect["apply_aura"]), (APPLY_AURA, AURA_MOD_MELEE_HASTE))
        self.assertEqual(effect["base_points"] + effect["die_sides"], 15)
        self.assertIn("$s1%", self.raw(P.SPELL_STORMBORN_HASTE, "AuraDescription_Lang_enUS"))
        self.assertTrue(self.custom_attrs[P.SPELL_STORMBORN_HASTE] & ATTR0_CU_AURA_CANNOT_BE_SAVED)
        self.assertEqual(self.raw(P.SPELL_STORMBORN_HASTE, "StartRecoveryCategory"), 0)

    def test_the_cone_is_40_attack_power_nature_per_target(self):
        gale = self.spells[P.SPELL_RAGING_GALE]
        (damage,) = self.effects(P.SPELL_RAGING_GALE)
        self.assertEqual(damage["type"], SCHOOL_DAMAGE)
        self.assertEqual(damage["_potency"]["total_potency"], 40.0)
        # Decision 2: attack power only.
        self.assertEqual(damage["_potency"]["sp_coefficient"], 0.0)
        self.assertGreater(damage["_potency"]["ap_coefficient"], 0.0)
        self.assertEqual(damage["implicit_target_a"], TARGET_UNIT_CONE_ENEMY_104)
        self.assertEqual(damage["radius_yards"], 8.0)
        self.assertEqual(gale["school"], NATURE)
        # Magic: each target rolls its own spell hit and crit (no ALWAYS_HIT).
        self.assertEqual(self.raw(P.SPELL_RAGING_GALE, "DefenseType"), 1)
        self.assertFalse(self.raw(P.SPELL_RAGING_GALE, "AttributesEx3") & 0x40000)
        self.assertTrue(self.raw(P.SPELL_RAGING_GALE, "AttributesEx3") & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertEqual(self.raw(P.SPELL_RAGING_GALE, "SpellLevel"), P.SPELL_LEVEL)
        self.assertEqual(self.raw(P.SPELL_RAGING_GALE, "StartRecoveryCategory"), 0)
        self.assertGreater(gale["range_yards"], 0)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_STORMBORN_AURA, "spell_custom_stormborn_enchant"),
            (P.SPELL_RAGING_GALE, "spell_custom_stormborn_gale"),
            (P.SHAMANISTIC_RAGE, "spell_custom_stormborn_rage"),
            (P.LIGHTNING_SHIELD_ORB, "spell_custom_stormborn_orb"),
            (P.LIGHTNING_BOLT, "spell_custom_stormborn_bolt"),
            (P.CHAIN_LIGHTNING, "spell_custom_stormborn_bolt"),
            (P.ENERGY_BOLT, "spell_custom_stormborn_bolt"),
        })
        text = SCRIPT.read_text()
        for name in ("spell_custom_stormborn_enchant", "spell_custom_stormborn_gale", "spell_custom_stormborn_rage",
                     "spell_custom_stormborn_orb", "spell_custom_stormborn_bolt"):
            self.assertIn(f"RegisterSpellScript({name});", text)
        self.assertIn("MysticEnchants::Stormstrike::Register(listener);", text)

    def test_every_lightning_bolt_and_chain_lightning_twin_is_bound(self):
        from lib import mystic_enchants_data as D
        twins = {added.spell for added in D.ADDED_SPELLS
                 if added.original in (P.LIGHTNING_BOLT, P.CHAIN_LIGHTNING)}
        self.assertEqual(twins, set(P.BOLT_SPELLS) - {P.LIGHTNING_BOLT, P.CHAIN_LIGHTNING})

    def test_the_texts(self):
        (enchant,) = P.ENCHANTS
        texts = [clause.text for clause in enchant.clauses]
        for text, parts in zip(texts, (("Stormstrike", "3 sec shorter"), ("Shamanistic Rage", "15%", "melee haste"),
                                       ("Shamanistic Rage", "Nature damage", "cone", "more than 5"),
                                       ("Lightning Shield", "5 sec", "once every 5 sec"),
                                       ("Lightning Bolt or Chain Lightning", "3 or more", "3 sec"),
                                       ("10% more", "each stack", "spend"))):
            for part in parts:
                self.assertIn(part, text)
            self.assertNotIn("Requires", text)
        aura = self.raw(FIRST, "AuraDescription_Lang_enUS")
        self.assertIn("$AP", aura)                     # the cone's damage is written out
        self.assertNotIn("deals Nature damage", aura)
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
