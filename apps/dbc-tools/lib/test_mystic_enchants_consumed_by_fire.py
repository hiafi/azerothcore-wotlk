"""
Classless enchants W1, Consumed by Fire: the spells `source/world/mystic_enchants_consumed_by_fire.py` declares and the
definition `lib/mystic_enchants_w1/consumed_by_fire.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import lint, source  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w1 import consumed_by_fire as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_consumed_by_fire.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantConsumedByFire.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_consumed_by_fire.cpp"
FIRST, LAST = 226500, 226519

ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000


class ConsumedByFireTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.procs = {row["SpellId"]: row for row in cls.reg.spell_procs}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (16, FIRST, 79214))
        self.assertEqual(P.SPELL_CONSUMED_BY_FIRE_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_ids_match_the_header(self):
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})
        backdraft = {s for s, name in self.scripts if name == "spell_custom_consumed_by_fire_backdraft"}
        self.assertEqual(backdraft, set(P.BACKDRAFT_BUFFS))
        pyroblast = {s for s, name in self.scripts if name == "spell_custom_consumed_by_fire_pyroblast"}
        self.assertEqual(pyroblast, {11366})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_the_proc_rows(self):
        self.assertEqual(set(self.procs),
                         {P.SPELL_CONSUMED_BY_FIRE_HOT_STREAK_AURA, P.SPELL_CONSUMED_BY_FIRE_KEEP_AURA})
        for row in self.procs.values():
            # Family Warlock, Soul Fire's bit (dword 1) only; triggered casts stay out.
            self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                              row["SpellFamilyMask2"], row["AttributesMask"]), (5, 0, 0x80, 0, 0))
            self.assertEqual(row["ProcFlags"], 0x10000)
        hot = self.procs[P.SPELL_CONSUMED_BY_FIRE_HOT_STREAK_AURA]
        self.assertEqual((hot["SpellTypeMask"], hot["SpellPhaseMask"], hot["HitMask"], hot["Chance"]), (1, 2, 0, 100))
        keep = self.procs[P.SPELL_CONSUMED_BY_FIRE_KEEP_AURA]
        self.assertEqual((keep["SpellPhaseMask"], keep["Chance"]), (1, 20))

    def test_the_keep_buff(self):
        buff = self.spells[P.SPELL_CONSUMED_BY_FIRE_KEEP]
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE)     # a passive aura is never sent
        self.assertEqual(buff["duration_ms"], 8000)
        self.assertIn(P.SPELL_CONSUMED_BY_FIRE_KEEP, self.unsaved)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        clauses = enchant.clauses
        self.assertEqual([c.requires for c in clauses], [
            T.all_of(348, 47258), T.all_of(6353, 44445), T.all_of(11366, 172), T.all_of(6353, 47258)])
        self.assertEqual([c.aura for c in clauses],
                         [0, P.SPELL_CONSUMED_BY_FIRE_HOT_STREAK_AURA, 0, P.SPELL_CONSUMED_BY_FIRE_KEEP_AURA])
        header = HEADER.read_text()
        for index, name in enumerate(("CLAUSE_IMMOLATE_BACKDRAFT", "CLAUSE_HOT_STREAK", "CLAUSE_CORRUPTION",
                                      "CLAUSE_KEEP_BACKDRAFT"), start=1):
            self.assertRegex(header, rf"\b{name}\s*=\s*{index},")


if __name__ == "__main__":
    unittest.main()
