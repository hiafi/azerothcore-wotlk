"""
Classless enchants W1, Lingering Chaos (the Chaos Bolt amplifier; working name): the spells
`source/world/mystic_enchants_amp_chaos_bolt.py` declares and the definition
`lib/mystic_enchants_w1/amp_chaos_bolt.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w1 import amp_chaos_bolt as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_chaos_bolt.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpChaosBolt.h"
DESTRUCTION = REPO_ROOT / "src/server/scripts/Spells/spell_warlock_destruction.cpp"
FIRST, LAST = 226930, 226939


class AmpChaosBoltTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (24, FIRST, 79237))
        self.assertEqual(P.SPELL_AMP_CHAOS_BOLT_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(set(self.spells), {FIRST})

    def test_one_clause_that_needs_only_chaos_bolt_and_states_the_share(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.CHAOS_BOLT))
        self.assertIn(f"{P.BURN_PCT}%", clause.text)
        self.assertFalse(P.ADDED_SPELLS)

    def test_the_header_holds_the_same_shares(self):
        header = HEADER.read_text()
        self.assertRegex(header, rf"STOCK_BURN_PCT = {P.STOCK_BURN_PCT};")
        self.assertRegex(header, rf"BURN_PCT = {P.BURN_PCT};")

    def test_the_stock_share_is_still_a_quarter(self):
        # The hook doubles the stock burn: it is only right while ApplyChaoticBurn casts 25%.
        code = DESTRUCTION.read_text()
        self.assertIn("int32(float(hitDamage) * 0.25f / 3.0f / taken)", code)
        self.assertEqual(len(re.findall(r"MysticEnchants::AmpChaosBolt::(BurnLeft|OnBurnCast)\(", code)), 2)

    def test_no_script_or_proc_row(self):
        self.assertFalse(list(self.reg.spell_script_names))
        self.assertFalse(list(self.reg.spell_procs))


if __name__ == "__main__":
    unittest.main()
