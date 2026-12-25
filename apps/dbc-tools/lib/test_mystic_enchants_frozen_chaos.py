"""
Classless enchants P1, Frozen Chaos: the spells, the proc row, bindings and the clause.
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
from lib.mystic_enchants_p1 import frozen_chaos as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_frozen_chaos.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantFrozenChaos.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_frozen_chaos.cpp"

ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000


def amount(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


class FrozenChaosTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.unsaved = {row["spell_id"] for row in cls.reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}

    def check_stack_buff(self, spell_id: int, stacks: int, seconds: int):
        buff = self.spells[spell_id]
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE, spell_id)      # a passive aura is never sent
        self.assertEqual(buff["raw_overrides"]["CumulativeAura"], stacks)
        self.assertEqual(buff["duration_ms"], seconds * 1000)
        self.assertIn(spell_id, self.unsaved)

    def test_ids_are_in_the_block_and_match_the_header(self):
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertTrue(226300 <= value <= 226319, name)
                self.assertIn(value, self.spells)
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        for spell_id, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", code)
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_the_charges(self):
        self.check_stack_buff(P.SPELL_FROZEN_CHAOS_CHARGE, 4, 20)

    def test_one_charge_per_cast_that_crit(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], P.SPELL_FROZEN_CHAOS_AURA)
        # Phase CAST (once per cast) and an explicit crit mask, which the CAST phase ignores when it is 0.
        self.assertEqual((row["ProcFlags"], row["SpellPhaseMask"], row["HitMask"], row["Chance"]), (0x10000, 1, 2, 100))
        # Family 0 (Mage and Shaman); triggered casts stay out (AttributesMask 0x2 would let them in).
        self.assertEqual((row["SpellFamilyName"], row["SchoolMask"], row["AttributesMask"]), (0, 16, 0))

    def test_only_the_player_chaos_bolt_is_bound(self):
        self.assertEqual({s for s, name in self.scripts if name == "spell_custom_frozen_chaos_bolt"}, {50796})

    def test_the_script_accepts_the_named_spells(self):
        body = re.search(r"GrantsCharge\(uint32 spellId\)\s*{(.*?)}", HEADER.read_text(), re.S).group(1)
        names = re.findall(r"== (SPELL_\w+)", body)
        ids = {int(re.search(rf"\b{name}\s*=\s*(\d+)", HEADER.read_text()).group(1)) for name in names}
        self.assertEqual(ids, set(P.CHARGE_SPELLS))

    def test_clauses(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(50796, T.any_of(116, 30455, 120, 8056)))


if __name__ == "__main__":
    unittest.main()
