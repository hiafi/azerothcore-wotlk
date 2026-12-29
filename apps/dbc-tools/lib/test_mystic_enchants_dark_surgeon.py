"""
Classless enchants W8, Dark Surgeon: the spells `source/world/mystic_enchants_dark_surgeon.py` declares and the
definition `lib/mystic_enchants_w8/dark_surgeon.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w8 import dark_surgeon as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_dark_surgeon.py"
HEADER = TOOL_ROOT.parents[1] / "src/server/game/Entities/Player/EnchantDarkSurgeon.h"
PRIEST = TOOL_ROOT / "source" / "classes" / "priest"
FIRST, LAST = 227860, 227879


class AnyTrainer:
    """Lets the priest package load without the trainer tables: only its spell rows are read here."""
    existing_trainer_spells: dict = {}

    def trainer_problems(self, trainer_id: int) -> list[str]:
        return []


class DarkSurgeonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (83, FIRST, 79296))
        self.assertEqual(P.SPELL_DARK_SURGEON_AURA, FIRST)

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_spells(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 7)))
        self.assertLessEqual(max(self.spells), LAST)
        header = HEADER.read_text(encoding="utf-8")
        for name in ("SPELL_DARK_SURGEON_AURA", "SPELL_DARK_SURGEON_FOCUS", "SPELL_DARK_SURGEON_BUFF",
                     "SPELL_DARK_TRANSFUSION", "SPELL_DARK_TRANSFUSION_HEAL", "SPELL_TRANSFUSION",
                     "SPELL_TRANSFUSION_TIMER"):
            self.assertRegex(header, rf"{name}\s*=\s*{getattr(P, name)},", name)

    def test_the_numbers_of_the_header(self):
        header = HEADER.read_text(encoding="utf-8")
        for line in (f"TRANSFUSION_MAX = {P.TRANSFUSION_MAX};", f"HEAL_ALLIES = {P.HEAL_ALLIES};",
                     f"ENERGY = {P.ENERGY};", f"COMBO_POINT_RANGE = {P.COMBO_POINT_RANGE}.0f;",
                     f"CLAUSE_CONVERSION       = {P.CLAUSE_CONVERSION},",
                     f"CLAUSE_DARK_TRANSFUSION = {P.CLAUSE_DARK_TRANSFUSION},"):
            self.assertIn(line, header)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        conversion, transfusion = enchant.clauses
        self.assertEqual(conversion.requires, ((P.SPIRIT_FOCUS,),))
        self.assertEqual(conversion.aura, P.SPELL_DARK_SURGEON_FOCUS)
        self.assertEqual([[need.value for need in g] for g in transfusion.requires],
                         [[P.MUTILATE], [P.HOLY_NOVA]])
        self.assertEqual(transfusion.aura, 0)

    def test_the_conversion(self):
        buff = self.spells[P.SPELL_DARK_SURGEON_BUFF]
        effect = buff["effect1"]
        self.assertEqual((effect["apply_aura"], effect["base_points"] + 1, effect["misc_value"]), (238, 25, 127))
        self.assertEqual(buff["duration_ms"], 20000)

    def test_the_twins_have_holy_novas_frame(self):
        priest = {s["id"]: s for s in registry.load_class_package(
            PRIEST, ids_cfg=IDS, trainer_index=AnyTrainer(), existing_group_ids=set()).spells}
        same = ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "ShapeshiftExclude",
                "DefenseType", "PreventionType", "InterruptFlags", "SpellLevel", "BaseLevel", "MaxLevel",
                "AttributesEx", "SpellVisualID_1", "StartRecoveryCategory", "StartRecoveryTime", "RangeIndex")
        for twin, original in ((P.SPELL_DARK_TRANSFUSION, P.HOLY_NOVA),
                               (P.SPELL_DARK_TRANSFUSION_HEAL, P.HOLY_NOVA_HEAL)):
            for column in same:
                self.assertEqual(self.raw(twin, column), priest[original]["raw_overrides"].get(column, 0), column)
            for column in ("school", "attributes", "mana_cost_pct", "cooldown_ms", "category_cooldown_ms"):
                self.assertEqual(self.spells[twin][column], priest[original][column], column)
        self.assertEqual({(a.spell, a.original, a.taught) for a in P.ADDED_SPELLS},
                         {(P.SPELL_DARK_TRANSFUSION, P.HOLY_NOVA, True),
                          (P.SPELL_DARK_TRANSFUSION_HEAL, P.HOLY_NOVA_HEAL, False)})

    def test_the_halves(self):
        for spell_id, targets, radius, potency in ((P.SPELL_DARK_TRANSFUSION, (22, 15), 10, 40),
                                                   (P.SPELL_DARK_TRANSFUSION_HEAL, (22, 30), 15, 50)):
            effect = self.spells[spell_id]["effect1"]
            self.assertEqual((effect["implicit_target_a"], effect["implicit_target_b"]), targets)
            self.assertEqual(effect["radius_yards"], radius)
            self.assertEqual(effect["_potency"]["total_potency"], potency)
        threat = {row["entry"]: (row["flatMod"], row["pctMod"]) for row in self.reg.spell_threats}
        self.assertEqual(threat, {P.SPELL_DARK_TRANSFUSION: (0, 0), P.SPELL_DARK_TRANSFUSION_HEAL: (0, 0)})

    def test_the_stacks(self):
        self.assertEqual(self.raw(P.SPELL_DARK_TRANSFUSION, "CasterAuraSpell"), P.SPELL_TRANSFUSION)
        self.assertEqual(self.raw(P.SPELL_TRANSFUSION, "CumulativeAura"), P.TRANSFUSION_MAX)
        self.assertEqual(self.spells[P.SPELL_TRANSFUSION_TIMER]["duration_ms"], 8000)

    def test_one_proc_row_on_mutilates_hands(self):
        # No row on the stacks: Holy Nova shares the button's family bit and would spend one.
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (FIRST, 8, 0, 0, 0x100000))
        self.assertEqual((row["ProcFlags"], row["AttributesMask"], row["Cooldown"]), (0x10, 2, 0))


if __name__ == "__main__":
    unittest.main()
