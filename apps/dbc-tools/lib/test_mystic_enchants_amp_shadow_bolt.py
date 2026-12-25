"""
Classless enchants W1, Relentless Shadow (the Shadow Bolt amplifier; working name): the spells
`source/world/mystic_enchants_amp_shadow_bolt.py` declares and the definition
`lib/mystic_enchants_w1/amp_shadow_bolt.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w1 import amp_shadow_bolt as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_shadow_bolt.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpShadowBolt.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_amp_shadow_bolt.cpp"
FIRST, LAST = 226900, 226909
ATTR0_PASSIVE = 0x40
ATTR3_ALLOW_AURA_WHILE_DEAD = 0x100000
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000


class AmpShadowBoltTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (21, FIRST, 79234))
        self.assertEqual(P.SPELL_AMP_SHADOW_BOLT_AURA, FIRST)

    def test_every_spell_is_in_the_block_and_matches_the_header(self):
        header = HEADER.read_text()
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells)
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)
        self.assertRegex(header, rf"PCT_PER_STACK = {P.PCT_PER_STACK};")
        self.assertRegex(header, rf"MAX_STACKS = {P.MAX_STACKS};")

    def test_one_clause_that_needs_only_shadow_bolt(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.SHADOW_BOLT))
        self.assertIn("25%", clause.text)
        self.assertFalse(P.ADDED_SPELLS)

    def test_the_stacks_are_a_visible_buff_lost_on_death(self):
        buff = self.spells[P.SPELL_AMP_SHADOW_BOLT_BUFF]
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE)
        self.assertEqual(buff["raw_overrides"]["CumulativeAura"], P.MAX_STACKS)
        self.assertEqual(buff["duration_ms"], P.BUFF_DURATION_S * 1000)
        self.assertFalse(buff["raw_overrides"].get("AttributesEx3", 0) & ATTR3_ALLOW_AURA_WHILE_DEAD)
        self.assertIn(P.SPELL_AMP_SHADOW_BOLT_BUFF, self.unsaved)
        self.assertEqual(buff["raw_overrides"]["SpellClassSet"], 0)     # a DUMMY: no class mask to leak

    def test_bindings_and_no_proc_rows(self):
        self.assertEqual(self.scripts, {(FIRST, "spell_enchant_amp_shadow_bolt_aura"),
                                        (P.SHADOW_BOLT, "spell_enchant_amp_shadow_bolt")})
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})
        self.assertFalse(list(self.reg.spell_procs))

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])


if __name__ == "__main__":
    unittest.main()
