"""
Classless enchants W9, Mending Tide: the spells `source/world/mystic_enchants_mending_tide.py` declares and the
definition `lib/mystic_enchants_w9/mending_tide.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w9 import mending_tide as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_mending_tide.py"
HEADER = TOOL_ROOT.parents[1] / "src/server/game/Entities/Player/EnchantMendingTide.h"
FIRST, LAST = 228040, 228059


class MendingTideTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (92, FIRST, 79305))
        self.assertEqual(P.SPELL_MENDING_TIDE_AURA, FIRST)

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_header(self):
        header = HEADER.read_text()
        for name in ("SPELL_MENDING_TIDE_AURA", "SPELL_MENDING_TIDES", "SPELL_MENDING_TIDES_HEAL",
                     "SPELL_MENDING_CHAINS"):
            self.assertRegex(header, rf"{name}\s*=\s*{getattr(P, name)},", name)
        self.assertIn(f"TIDES_ALLIES = {P.TIDES_ALLIES};", header)
        self.assertIn(f"TIDES_RANGE = {P.TIDES_RANGE_YARDS}.0f;", header)
        for number, name in enumerate(("CLAUSE_TIDES", "CLAUSE_CHAINS", "CLAUSE_KEEP_RIPTIDE"), 1):
            self.assertEqual(getattr(P, name), number)
            self.assertRegex(header, rf"{name}\s*=\s*{number},")

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([[[need.value for need in group] for group in clause.requires] for clause in enchant.clauses],
                         [[[P.RIPTIDE]], [[P.RIPTIDE], [P.CHAIN_HEAL]], [[P.RIPTIDE], [P.CHAIN_HEAL]]])

    def test_the_proc_row_is_the_players_own_riptide(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["ProcFlags"], row["SpellPhaseMask"]), (FIRST, 0x4000, 2))
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (11, 0, 0, 0x10))
        self.assertEqual((row["AttributesMask"], row["Chance"]), (0, 100))      # 0: no triggered copy
        self.assertEqual({(r["spell_id"], r["ScriptName"]) for r in self.reg.spell_script_names},
                         {(FIRST, "spell_custom_mending_tide"),
                          (P.SPELL_MENDING_TIDES, "spell_custom_mending_tides")})

    def test_the_waves(self):
        tides = self.spells[P.SPELL_MENDING_TIDES]
        self.assertEqual((tides["duration_ms"], tides["effect1"]["amplitude"]), (6000, 2000))
        self.assertEqual(self.raw(tides["id"], "AttributesEx5"), 0x20)      # one ally at a time, not hasted
        heal = self.spells[P.SPELL_MENDING_TIDES_HEAL]
        self.assertEqual(self.raw(heal["id"], "DefenseType"), 1)            # 0 cannot crit
        self.assertFalse(self.raw(heal["id"], "AttributesEx2") & 0x20000000)
        for spell_id in (P.SPELL_MENDING_TIDES, P.SPELL_MENDING_TIDES_HEAL, P.SPELL_MENDING_CHAINS):
            self.assertEqual(self.spells[spell_id]["range_yards"], 50000.0)
            self.assertEqual(self.spells[spell_id]["effect1"]["implicit_target_a"], 21)

    def test_mending_chains_raises_chain_heal_only(self):
        chains = self.spells[P.SPELL_MENDING_CHAINS]
        self.assertEqual((chains["effect1"]["apply_aura"], chains["effect1"]["base_points"] + 1), (283, P.CHAINS_PCT))
        self.assertEqual((self.raw(chains["id"], "SpellClassSet"), self.raw(chains["id"], "EffectSpellClassMaskA_1"),
                          self.raw(chains["id"], "EffectSpellClassMaskA_2"),
                          self.raw(chains["id"], "EffectSpellClassMaskA_3")), (11, 0x100, 0, 0))
        self.assertEqual(chains["duration_ms"], P.CHAINS_DURATION_S * 1000)

    def test_no_row_has_a_class_bit(self):
        for spell_id in self.spells:    # Chain Heal consumes any heal with Riptide's
            for column in ("SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3"):
                self.assertFalse(self.raw(spell_id, column), (spell_id, column))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)


if __name__ == "__main__":
    unittest.main()
