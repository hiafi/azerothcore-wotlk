"""
Classless enchants W1, Gathering Dread (the Haunt amplifier; working name): the spells
`source/world/mystic_enchants_amp_haunt.py` declares and the definition `lib/mystic_enchants_w1/amp_haunt.py`. The
rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w1 import amp_haunt as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_haunt.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpHaunt.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_amp_haunt.cpp"
FIRST, LAST = 226940, 226949

ATTR0_PASSIVE = 0x40
ATTR0_DO_NOT_DISPLAY = 0x80
ATTR2_CANT_CRIT = 0x20000000
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ATTR3_ALWAYS_HIT = 0x40000
ATTR3_ALLOW_AURA_WHILE_DEAD = 0x100000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
ATTR4_NO_CAST_LOG = 0x1
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
PROC_FLAG_DONE_PERIODIC = 0x40000


class AmpHauntTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (25, FIRST, 79238))

    def test_every_spell_is_in_the_block_and_matches_the_header(self):
        header = HEADER.read_text()
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells)
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)
        self.assertRegex(header, rf"STORE_PCT = {P.STORE_PCT};")

    def test_one_clause_that_needs_only_haunt(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.HAUNT))
        self.assertIn(f"{P.STORE_PCT}%", clause.text)

    def test_the_store_proc_sees_every_periodic_tick_of_any_class(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual(row["ProcFlags"], PROC_FLAG_DONE_PERIODIC)
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (0, 0, 0, 0))
        self.assertEqual(row["SpellTypeMask"], 1)
        self.assertEqual(row["SpellPhaseMask"], 2)

    def test_the_store_is_hidden_unsaved_and_lost_on_death(self):
        store = self.spells[P.SPELL_AMP_HAUNT_STORE]
        self.assertTrue(store["attributes"] & ATTR0_DO_NOT_DISPLAY)
        self.assertFalse(store["attributes"] & ATTR0_PASSIVE)
        self.assertFalse(store["raw_overrides"].get("AttributesEx3", 0) & ATTR3_ALLOW_AURA_WHILE_DEAD)
        self.assertIn(P.SPELL_AMP_HAUNT_STORE, self.unsaved)

    def test_the_release_is_raised_by_nothing(self):
        release = self.spells[P.SPELL_AMP_HAUNT_RELEASE]
        raw = release["raw_overrides"]
        self.assertTrue(raw["AttributesEx2"] & ATTR2_CANT_CRIT)
        for bit in (ATTR3_ALWAYS_HIT, ATTR3_IGNORE_CASTER_MODIFIERS, ATTR3_SUPPRESS_CASTER_PROCS):
            self.assertTrue(raw["AttributesEx3"] & bit, hex(bit))
        self.assertTrue(raw["AttributesEx4"] & ATTR4_NO_CAST_LOG)
        self.assertEqual(raw["SpellClassSet"], 0)
        effect = release["effect1"]
        self.assertEqual((effect["base_points"], effect["die_sides"]), (0, 0))   # the cast value is the damage
        self.assertFalse(release["effect2"])
        self.assertGreater(release["range_yards"], 100)

    def test_bindings(self):
        self.assertEqual(self.scripts, {(FIRST, "spell_enchant_amp_haunt_aura"),
                                        (P.SPELL_AMP_HAUNT_RELEASE, "spell_enchant_amp_haunt_release"),
                                        (P.HAUNT, "spell_enchant_amp_haunt")})
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        registered |= set(re.findall(r"RegisterSpellAndAuraScriptPair\((\w+),", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])


if __name__ == "__main__":
    unittest.main()
