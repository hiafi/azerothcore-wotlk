"""
Classless enchants W7, Crimson Champion: the spells `source/world/mystic_enchants_crimson_champion.py` declares and
the definition `lib/mystic_enchants_w7/crimson_champion.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w7 import crimson_champion as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_crimson_champion.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantCrimsonChampion.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_crimson_champion.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227720, 227739
HOLY = 0x2
ICE_LANCE_ICON = 186


class CrimsonChampionTest(unittest.TestCase):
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
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (76, FIRST, 79289))
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2, FIRST + 3])
        self.assertLessEqual(max(self.spells), LAST)

    def test_the_header_matches_the_ids(self):
        header = HEADER.read_text()
        for name in ("SPELL_CRIMSON_CHAMPION_AURA", "SPELL_BLOCK_DAMAGE", "SPELL_CHARGE", "SPELL_CRIMSON_BURST"):
            self.assertRegex(header, rf"\b{name}\s*=\s*{getattr(P, name)}\b")
        self.assertRegex(header, rf"SPELL_SHIELD_SLAM\s*=\s*{P.SHIELD_SLAM}\b")
        self.assertRegex(header, rf"SPELL_SHIELD_OF_RIGHTEOUSNESS\s*=\s*{P.SHIELD_OF_RIGHTEOUSNESS}\b")
        self.assertRegex(header, rf"\bCHARGES\s*=\s*{P.CHARGES}\b")

    def test_two_clauses_with_their_own_requirements(self):
        (enchant,) = P.ENCHANTS
        block, burst = enchant.clauses
        self.assertEqual(block.requires, ((T.SHIELD,),))
        self.assertEqual(burst.requires, ((T.SHIELD,), T.any_of(23922, 53600)))
        for clause in enchant.clauses:
            self.assertFalse(clause.aura)
            self.assertLessEqual(len(clause.text), 550)
            self.assertNotIn("Requires", clause.text)
        for part in ("Holy damage to the attacker", "30 sec", "up to 3 times", "once per second"):
            self.assertIn(part, block.text)
        for part in ("Shield Slam or Shield of Righteousness", "3 charges", "up to 5 enemies", "8 yards", "threat"):
            self.assertIn(part, burst.text)

    def test_nothing_is_taught(self):
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_only_the_enchant_aura_answers_blocks(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["ProcFlags"], row["HitMask"], row["Cooldown"], row["Chance"]),
                         (FIRST, 680, 0x40, 1000, 100))

    def test_the_hits(self):
        for spell_id, potency, level in ((P.SPELL_BLOCK_DAMAGE, 20.0, 30), (P.SPELL_CRIMSON_BURST, 60.0, 40)):
            spell = self.spells[spell_id]
            damage = spell["_spell"].effects[0]
            self.assertEqual((damage.sp_potency, damage.ap_potency), (potency, potency), spell_id)
            self.assertEqual(int(spell["school"]), HOLY)
            self.assertEqual(self.raw(spell_id, "SpellLevel"), level)
            # Magic class: no one blocks it, so it cannot set off a block hook. The caster's procs stay quiet.
            self.assertEqual(self.raw(spell_id, "DefenseType"), kit.DEFENSE_MAGIC)
            self.assertTrue(self.raw(spell_id, "AttributesEx3") & kit.ATTR3_SUPPRESS_CASTER_PROCS)
            self.assertFalse(self.raw(spell_id, "AttributesEx") & kit.ATTR1_NO_THREAT)
        self.assertEqual(self.spells[P.SPELL_BLOCK_DAMAGE]["range_yards"], kit.RANGE_ANY)

    def test_the_burst_area(self):
        effect = self.spells[P.SPELL_CRIMSON_BURST]["_spell"].effects[0]
        self.assertEqual((effect.implicit_target_a, effect.implicit_target_b, effect.radius_yards), (22, 15, 8.0))
        self.assertEqual(self.raw(P.SPELL_CRIMSON_BURST, "MaxTargets"), 5)

    def test_only_the_burst_has_a_threat_row(self):
        (row,) = self.reg.spell_threats
        self.assertEqual((row["entry"], row["flatMod"], row["pctMod"]), (P.SPELL_CRIMSON_BURST, 0, 2.0))

    def test_the_charges_are_visible_stacks(self):
        charge = self.spells[P.SPELL_CHARGE]
        self.assertEqual(self.raw(P.SPELL_CHARGE, "CumulativeAura"), 3)
        self.assertEqual(charge["duration_ms"], 30000)
        self.assertFalse(charge["attributes"] & kit.ATTR0_PASSIVE)
        self.assertFalse(self.raw(P.SPELL_CHARGE, "ProcCharges"))
        self.assertEqual(self.unsaved, {FIRST, P.SPELL_CHARGE})

    def test_no_class_mask_anywhere(self):
        for spell_id in self.spells:
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0)
            for key in self.spells[spell_id]["raw_overrides"]:
                self.assertFalse("ClassMask" in key and self.raw(spell_id, key), (spell_id, key))

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (FIRST, kit.BLOCK_HOOK_SCRIPT),
            (FIRST, "spell_custom_crimson_champion_enchant"),
            (P.SPELL_CRIMSON_BURST, "spell_custom_crimson_burst"),
            (P.SHIELD_SLAM, "spell_custom_crimson_champion_spender"),
            (P.SHIELD_OF_RIGHTEOUSNESS, "spell_custom_crimson_champion_spender"),
        })
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", SCRIPT.read_text()))
        self.assertEqual({name for _spell, name in self.scripts} - {kit.BLOCK_HOOK_SCRIPT}, registered)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])

    def test_the_texts_fit(self):
        for spell in self.spells.values():
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS", "")), 550, spell["id"])

    def test_the_icons(self):
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON)
        for spell_id in self.spells:
            self.assertNotIn(self.spells[spell_id]["spell_icon_id"], (ICE_LANCE_ICON, kit.ICON_PLACEHOLDER), spell_id)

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
