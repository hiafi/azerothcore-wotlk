"""
Classless enchants W5, Fire Watch: the spells `source/world/mystic_enchants_fire_watch.py` declares and the definition
`lib/mystic_enchants_w5/fire_watch.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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

from lib import mystic_enchants_data as D  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w5 import fire_watch as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_fire_watch.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantFireWatch.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_fire_watch.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227310, 227329

SCHOOL_DAMAGE, APPLY_AURA = 2, 6
AURA_DUMMY = 4
TARGET_UNIT_TARGET_ENEMY, TARGET_UNIT_DEST_AREA_ENEMY, TARGET_DEST_DEST = 6, 16, 87
SCHOOL_FIRE = 4
ATTR0_PASSIVE = 0x40
ATTR0_NO_ACTIVE_DEFENSE = 0x00200000
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
ICE_LANCE_ICON = 186
MASK_COLUMNS = tuple(f"SpellClassMask_{w}" for w in "123") + tuple(
    f"EffectSpellClassMask{e}_{w}" for e in "ABC" for w in "123")


class FireWatchTest(unittest.TestCase):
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
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (63, FIRST, 79261))
        self.assertEqual(P.SPELL_FIRE_WATCH_AURA, FIRST)
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2, FIRST + 3])

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name, value in (("SPELL_FIRE_WATCH_AURA", P.SPELL_FIRE_WATCH_AURA),
                            ("SPELL_EXPLOSIVE_CHARGE", P.SPELL_EXPLOSIVE_CHARGE),
                            ("SPELL_EXPLOSIVE_CHARGE_BLAST", P.SPELL_EXPLOSIVE_CHARGE_BLAST),
                            ("SPELL_FIRE_WATCH_BUFF", P.SPELL_FIRE_WATCH_BUFF), ("SPELL_LAVA_LASH", P.LAVA_LASH),
                            ("STACK_MAX", P.STACK_MAX), ("STACK_PCT", P.STACK_PCT),
                            ("STACK_GAP_MS", P.STACK_GAP_MS)):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)

    def test_two_clauses_lava_lash_first_each_alone(self):
        (enchant,) = P.ENCHANTS
        charge, stacks = enchant.clauses
        self.assertEqual(charge.requires, T.all_of(P.LAVA_LASH))
        self.assertEqual(stacks.requires, T.all_of(T.any_of(P.IMMOLATION_TRAP, P.EXPLOSIVE_TRAP)))
        self.assertEqual((charge.aura, stacks.aura), (0, 0))
        self.assertFalse(P.ADDED_SPELLS)
        header = HEADER.read_text()
        self.assertRegex(header, r"\bCLAUSE_CHARGE\s*=\s*1\b")
        self.assertRegex(header, r"\bCLAUSE_STACKS\s*=\s*2\b")

    def test_the_charge_is_a_3_second_fire_dummy_on_the_enemy(self):
        charge = self.spells[P.SPELL_EXPLOSIVE_CHARGE]
        (effect,) = self.effects(P.SPELL_EXPLOSIVE_CHARGE)
        self.assertEqual((effect["type"], effect["apply_aura"], effect["implicit_target_a"]),
                         (APPLY_AURA, AURA_DUMMY, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual(charge["duration_ms"], 3000)
        self.assertEqual(charge["school"], SCHOOL_FIRE)
        self.assertFalse(charge.get("dispel"))
        self.assertEqual(self.raw(P.SPELL_EXPLOSIVE_CHARGE, "DefenseType"), 0)
        self.assertGreater(charge["range_yards"], 100)      # script-cast: a spell without a range gets almost none
        self.assertTrue(self.custom_attrs[P.SPELL_EXPLOSIVE_CHARGE] & ATTR0_CU_AURA_CANNOT_BE_SAVED)

    def test_the_blast_is_40_percent_melee_attack_power_fire_in_8_yards(self):
        blast = self.spells[P.SPELL_EXPLOSIVE_CHARGE_BLAST]
        (damage,) = self.effects(P.SPELL_EXPLOSIVE_CHARGE_BLAST)
        self.assertEqual(damage["type"], SCHOOL_DAMAGE)
        self.assertEqual(damage["_potency"]["total_potency"], 40.0)
        # Ruled A: melee attack power only (melee class, no ranged weapon class, no spell power).
        self.assertEqual(damage["_potency"]["sp_coefficient"], 0.0)
        self.assertGreater(damage["_potency"]["ap_coefficient"], 0.0)
        self.assertEqual(self.raw(P.SPELL_EXPLOSIVE_CHARGE_BLAST, "EquippedItemClass"), -1)
        self.assertEqual((damage["implicit_target_a"], damage["implicit_target_b"]),
                         (TARGET_DEST_DEST, TARGET_UNIT_DEST_AREA_ENEMY))
        self.assertEqual(damage["radius_yards"], 8.0)
        self.assertEqual(blast["school"], SCHOOL_FIRE)
        # Each target rolls its own hit: melee class, but never dodged or parried; no caster procs.
        self.assertEqual(self.raw(P.SPELL_EXPLOSIVE_CHARGE_BLAST, "DefenseType"), 2)
        self.assertTrue(blast["attributes"] & ATTR0_NO_ACTIVE_DEFENSE)
        self.assertTrue(self.raw(P.SPELL_EXPLOSIVE_CHARGE_BLAST, "AttributesEx3") & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertEqual(self.raw(P.SPELL_EXPLOSIVE_CHARGE_BLAST, "SpellLevel"), P.SPELL_LEVEL_LAVA_LASH)
        self.assertGreater(blast["range_yards"], 100)

    def test_fire_watch_stacks_five_for_15_seconds_and_reaches_no_spell(self):
        buff = self.spells[P.SPELL_FIRE_WATCH_BUFF]
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE)
        self.assertEqual(buff["duration_ms"], 15000)
        self.assertEqual(self.raw(P.SPELL_FIRE_WATCH_BUFF, "CumulativeAura"), 5)
        (effect,) = self.effects(P.SPELL_FIRE_WATCH_BUFF)
        self.assertEqual((effect["type"], effect["apply_aura"]), (APPLY_AURA, AURA_DUMMY))
        self.assertEqual(effect["base_points"] + effect["die_sides"], P.STACK_PCT)
        self.assertIn("$s1% per stack", self.raw(P.SPELL_FIRE_WATCH_BUFF, "AuraDescription_Lang_enUS"))
        self.assertTrue(self.custom_attrs[P.SPELL_FIRE_WATCH_BUFF] & ATTR0_CU_AURA_CANNOT_BE_SAVED)

    def test_no_class_mask_proc_row_or_class_set(self):
        for spell_id in self.spells:
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0, spell_id)
            self.assertFalse(self.raw(spell_id, "ProcTypeMask"), spell_id)
            for column in MASK_COLUMNS:
                self.assertFalse(self.raw(spell_id, column), (spell_id, column))
        self.assertFalse(self.reg.spell_procs)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_FIRE_WATCH_AURA, "spell_custom_fire_watch_enchant"),
            (P.SPELL_EXPLOSIVE_CHARGE, "spell_custom_fire_watch_charge"),
            (P.SPELL_EXPLOSIVE_CHARGE_BLAST, "spell_custom_fire_watch_blast"),
            (P.LAVA_LASH, "spell_custom_fire_watch_lash"),
            (P.ICE_LASH, "spell_custom_fire_watch_lash"),
            (P.LAVA_SWEEP, "spell_custom_fire_watch_lash"),
        })
        text = SCRIPT.read_text()
        for name in ("spell_custom_fire_watch_enchant", "spell_custom_fire_watch_lash",
                     "spell_custom_fire_watch_charge", "spell_custom_fire_watch_blast"):
            self.assertIn(f"RegisterSpellScript({name});", text)
        self.assertIn("MysticEnchants::TrapDamage::Register(listener);", text)

    def test_the_stock_lava_lash_bindings_stay(self):
        shaman = (TOOL_ROOT / "source" / "classes" / "shaman" / "shaman_spells.py").read_text()
        self.assertNotIn("unbind_script(60103, 'spell_sha_stoneskin_grant')", shaman)
        ice_lash = (TOOL_ROOT / "source" / "world" / "mystic_enchants_ice_lash.py").read_text()
        self.assertIn("scripted_by(ice_lash_226361, 'spell_sha_stoneskin_grant', 'spell_custom_ice_lash')", ice_lash)

    def test_every_lava_lash_twin_leaves_a_charge(self):
        # Every twin of Lava Lash (Ice Lash, Lava Sweep) needs the binding too: add it to LAVA_LASH_SPELLS.
        twins = {added.spell for added in D.ADDED_SPELLS if added.original == P.LAVA_LASH}
        self.assertIn(P.ICE_LASH, twins)
        self.assertEqual(twins, set(P.LAVA_LASH_SPELLS) - {P.LAVA_LASH})

    def test_the_texts(self):
        (enchant,) = P.ENCHANTS
        charge, stacks = (clause.text for clause in enchant.clauses)
        for part in ("Lava Lash", "Explosive Charge", "3 sec", "Fire damage", "8 yards",
                     "Ice Lash and Lava Sweep count as Lava Lash"):
            self.assertIn(part, charge)
        for part in ("Immolation Trap and Explosive Trap", "15 sec", "up to 5 times", "5%"):
            self.assertIn(part, stacks)
        for text in (charge, stacks):
            self.assertNotIn("Requires", text)
            self.assertNotIn("colour", text.lower())
        aura = self.raw(FIRST, "AuraDescription_Lang_enUS")
        self.assertIn(f"${P.SPELL_FIRE_WATCH_BUFF}s1%", aura)
        self.assertNotIn("dealing Fire damage", aura)       # the explosion's damage is written out
        self.assertLessEqual(len(aura), 550)

    def test_the_icons(self):
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON)
        for spell_id in self.spells:
            self.assertNotEqual(self.spells[spell_id]["spell_icon_id"], ICE_LANCE_ICON, spell_id)

    def test_the_enchant_texture_is_unique(self):
        others = [e for e in D.ENCHANTS if e.id != P.ENCHANT_FIRE_WATCH]
        self.assertNotIn(P.TEXTURE.lower(), {e.icon.lower() for e in others})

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
