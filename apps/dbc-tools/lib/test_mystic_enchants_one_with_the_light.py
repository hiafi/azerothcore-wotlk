"""
Classless enchants W6, One With The Light: the spells `source/world/mystic_enchants_one_with_the_light.py` declares and
the definition `lib/mystic_enchants_w6/one_with_the_light.py`. The rules every enchant keeps are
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
from lib.mystic_enchants_w6 import one_with_the_light as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_one_with_the_light.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantOneWithTheLight.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_one_with_the_light.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227450, 227469

HOLY = 0x2
AURA_ADD_PCT_MODIFIER, SPELLMOD_CASTING_TIME = 108, 10
ICE_LANCE_ICON = 186


class OneWithTheLightTest(unittest.TestCase):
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
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (70, FIRST, 79268))
        self.assertEqual(P.SPELL_ONE_WITH_THE_LIGHT_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2])
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_matches_the_ids(self):
        header = HEADER.read_text()
        for name in ("SPELL_ONE_WITH_THE_LIGHT_AURA", "SPELL_HOLY_HIT", "SPELL_EMPOWERED_LIGHT"):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), getattr(P, name), name)
        match = re.search(r"EMPOWERED_LIGHT_MAX_STACKS\s*=\s*(\d+)", header)
        self.assertEqual(int(match.group(1)), P.EMPOWERED_LIGHT_MAX_STACKS)
        match = re.search(r"EMPOWERED_LIGHT_PCT\s*=\s*(\d+)", header)
        self.assertEqual(int(match.group(1)), P.EMPOWERED_LIGHT_PCT)
        self.assertRegex(header, rf"SPELL_KINDLED_FAITH_BUFF\s*=\s*{P.KINDLED_FAITH_BUFF}\b")

    def test_two_clauses_each_works_alone(self):
        (enchant,) = P.ENCHANTS
        hit, light = enchant.clauses
        strikes = T.any_of(P.CRUSADER_STRIKE, P.DIVINE_STORM)
        self.assertEqual(hit.requires, (strikes,))
        self.assertEqual(light.requires, (strikes, T.any_of(P.HOLY_FIRE)))
        for clause in enchant.clauses:
            self.assertLessEqual(len(clause.text), 550)
            self.assertNotIn("Requires", clause.text)
        for part in ("Crusader Strike and Divine Storm", "Holy damage", "each target", "attack power and spell power",
                     "critical strike", "The Art of War", "Divine Storm's healing"):
            self.assertIn(part, hit.text)
        for part in ("Empowered Light", "30 sec", "up to 4", "25% shorter", "Holy Fire spends them",
                     "Kindled Faith"):
            self.assertIn(part, light.text)
        self.assertNotIn("Physical", hit.text + light.text)    # decision 10 A: no halving

    def test_nothing_is_taught(self):
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_no_proc_rows(self):
        self.assertEqual(list(self.reg.spell_procs), [])

    def test_the_holy_hit_is_a_strike_hit_with_no_class_bit(self):
        hit = P.SPELL_HOLY_HIT
        spell = self.spells[hit]
        self.assertEqual(int(spell["school"]), HOLY)
        self.assertEqual(self.raw(hit, "SpellClassSet"), 0)
        for key in ("SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3"):
            self.assertFalse(self.raw(hit, key), key)
        self.assertEqual(self.raw(hit, "DefenseType"), kit.DEFENSE_MAGIC)
        self.assertEqual(self.raw(hit, "AttributesEx3"), kit.ATTR3_ALWAYS_HIT | kit.ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertEqual(self.raw(hit, "SpellLevel"), 1)
        self.assertEqual(self.raw(hit, "SpellVisualID_1"), P.VISUAL_HOLY_HIT)
        damage = spell["_spell"].effects[0]
        self.assertEqual((damage.ap_potency, damage.sp_potency), (40.0, 10.0))

    def test_empowered_light_cuts_only_holy_fire(self):
        buff = self.spells[P.SPELL_EMPOWERED_LIGHT]
        effect = buff["effect1"]
        self.assertIsNone(buff["effect2"])
        amount = effect["base_points"] + effect["die_sides"]
        self.assertEqual((effect["apply_aura"], effect["misc_value"], amount),
                         (AURA_ADD_PCT_MODIFIER, SPELLMOD_CASTING_TIME, -P.EMPOWERED_LIGHT_PCT))
        # Family 6, effect 1 dword 1 bit 0x100000: Holy Fire's ranks only (the mask audit in the report).
        self.assertEqual(self.raw(P.SPELL_EMPOWERED_LIGHT, "SpellClassSet"), 6)
        self.assertEqual(self.raw(P.SPELL_EMPOWERED_LIGHT, "EffectSpellClassMaskA_1"), 0x100000)
        for key in ("EffectSpellClassMaskA_2", "EffectSpellClassMaskA_3", "EffectSpellClassMaskB_1",
                    "EffectSpellClassMaskB_2", "EffectSpellClassMaskB_3", "EffectSpellClassMaskC_1",
                    "EffectSpellClassMaskC_2", "EffectSpellClassMaskC_3"):
            self.assertFalse(self.raw(P.SPELL_EMPOWERED_LIGHT, key), key)
        # Four stacks, no charges (C++ spends it), never saved.
        self.assertEqual(self.raw(P.SPELL_EMPOWERED_LIGHT, "CumulativeAura"), 4)
        self.assertFalse(self.raw(P.SPELL_EMPOWERED_LIGHT, "ProcCharges"))
        self.assertEqual(buff["duration_ms"], 30000)
        self.assertIn(P.SPELL_EMPOWERED_LIGHT, self.unsaved)
        self.assertIn("$s1%", self.raw(P.SPELL_EMPOWERED_LIGHT, "AuraDescription_Lang_enUS"))

    def test_only_the_buff_carries_a_class_mask(self):
        for spell_id in (FIRST, P.SPELL_HOLY_HIT):
            for letter in "ABC":
                for dword in (1, 2, 3):
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{letter}_{dword}"), spell_id)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (FIRST, "spell_custom_one_with_the_light_enchant"),
            (P.SPELL_HOLY_HIT, kit.STRIKE_HIT_SCRIPT),
            (P.CRUSADER_STRIKE, "spell_custom_one_with_the_light_strike"),
            (P.DIVINE_STORM, "spell_custom_one_with_the_light_strike"),
            (P.HOLY_FIRE, "spell_custom_one_with_the_light_holy_fire"),
        })
        text = SCRIPT.read_text()
        for _spell, name in self.scripts:
            if name != kit.STRIKE_HIT_SCRIPT:
                self.assertIn(f"RegisterSpellScript({name});", text)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])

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
