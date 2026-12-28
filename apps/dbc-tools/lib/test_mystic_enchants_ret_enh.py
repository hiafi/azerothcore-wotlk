"""
Classless enchants W6, Storm Crusader: the spells `source/world/mystic_enchants_ret_enh.py` declares and the definition
`lib/mystic_enchants_w6/ret_enh.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w6 import ret_enh as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_ret_enh.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantRetEnh.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_ret_enh.cpp"
ART_OF_WAR_SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Spells" / "spell_paladin_retribution.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227530, 227549
MASK_COLUMNS = tuple(f"SpellClassMask_{w}" for w in "123") + tuple(
    f"EffectSpellClassMask{e}_{w}" for e in "ABC" for w in "123")


class StormCrusaderTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.name, enchant.aura, enchant.item),
                         (74, "Storm Crusader", FIRST, 79272))
        self.assertEqual(P.SPELL_RET_ENH_AURA, FIRST)
        self.assertEqual(sorted(self.spells), [FIRST])

    def test_every_spell_is_in_the_block(self):
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name, value in (("SPELL_RET_ENH_AURA", P.SPELL_RET_ENH_AURA), ("SPELL_STORMSTRIKE", P.STORMSTRIKE),
                            ("SPELL_MAELSTROM_WEAPON_BUFF", P.MAELSTROM_WEAPON_BUFF),
                            ("CLAUSE_SEAL", P.CLAUSE_SEAL), ("CLAUSE_ART_OF_WAR", P.CLAUSE_ART_OF_WAR),
                            ("SEAL_STACKS_PER_STORMSTRIKE", P.SEAL_STACKS_PER_STORMSTRIKE),
                            ("MAELSTROM_PER_ART_OF_WAR", P.MAELSTROM_PER_ART_OF_WAR)):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)

    def test_two_clauses_key_first(self):
        (enchant,) = P.ENCHANTS
        seal, art_of_war = enchant.clauses
        self.assertEqual(seal.requires, T.all_of(P.STORMSTRIKE, T.any_of(*P.SEALS)))
        self.assertEqual(art_of_war.requires, T.all_of(P.THE_ART_OF_WAR, P.MAELSTROM_WEAPON))
        self.assertEqual((seal.aura, art_of_war.aura), (0, 0))
        self.assertFalse(P.ADDED_SPELLS)

    def test_no_binding_no_proc_row_no_class_mask(self):
        # Never spell_pal_seal_builder on Stormstrike: it would work for every Classless character.
        self.assertFalse(self.reg.spell_script_names)
        self.assertFalse(self.reg.spell_procs)
        for column in MASK_COLUMNS + ("SpellClassSet",):
            self.assertFalse(self.raw(FIRST, column), column)

    def test_the_hooks(self):
        text = SCRIPT.read_text()
        self.assertIn("MysticEnchants::Stormstrike::Register(listener);", text)
        self.assertNotIn("spell_pal_seal_builder", text.replace("spell_pal_seal_builder is never bound", ""))
        retribution = ART_OF_WAR_SCRIPT.read_text()
        self.assertEqual(retribution.count("MysticEnchants::RetEnh::OnArtOfWarProc("), 1)

    def test_the_texts(self):
        (enchant,) = P.ENCHANTS
        seal, art_of_war = (clause.text for clause in enchant.clauses)
        for part in ("Stormstrike", "1 stack", "active seal"):
            self.assertIn(part, seal)
        for part in ("The Art of War", "2 stacks", "Maelstrom Weapon"):
            self.assertIn(part, art_of_war)
        aura = self.raw(FIRST, "AuraDescription_Lang_enUS")
        self.assertNotIn("Requires", aura)
        self.assertLessEqual(len(aura), 550)

    @unittest.skipUnless(SPELL_ICON_DBC.exists(), "the full SpellIcon.dbc is in the main checkout")
    def test_the_enchant_texture_is_its_icon(self):
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON)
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
