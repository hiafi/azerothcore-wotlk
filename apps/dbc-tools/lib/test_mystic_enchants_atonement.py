"""
Classless enchants P1, Atonement: the spells of `source/world/mystic_enchants_atonement.py`, the definitions of
`lib/mystic_enchants_p1/atonement.py`, the priest spells they count on, and the ids of `EnchantAtonement.h`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_data as M  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_p1 import atonement as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_atonement.py"
PRIEST = TOOL_ROOT / "source" / "classes" / "priest"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantAtonement.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_atonement.cpp"

AURA_DUMMY = 4
EFFECT_DUMMY = 3
ATTR5_LIMIT_N = 0x20
GRACE_BUFFS = (200164, 200165, 47930)
PENANCE_BOLT = 47666
PENANCE_HEAL_BOLT = 47750


class AnyTrainer:
    """Lets the priest package load without the trainer tables: only its spell rows are read here."""
    existing_trainer_spells: dict = {}

    def trainer_problems(self, trainer_id: int) -> list[str]:
        return []


def amount(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


def class_mask(spell: dict) -> tuple[int, ...]:
    return tuple(spell["raw_overrides"].get(f"SpellClassMask_{i}", 0) for i in (1, 2, 3))


class AtonementTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in reg.spells}
        cls.procs = reg.spell_procs
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in reg.spell_script_names}
        cls.priest = {s["id"]: s for s in registry.load_class_package(
            PRIEST, ids_cfg=IDS, trainer_index=AnyTrainer(), existing_group_ids=set()).spells}

    def test_the_file_declares_two_spells_of_its_block(self):
        self.assertEqual(sorted(self.spells), [P.SPELL_ATONEMENT_AURA, P.SPELL_ATONEMENT_HEAL])
        self.assertTrue(all(226380 <= spell_id <= 226399 for spell_id in self.spells))
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_aura_holds_the_numbers_the_script_reads(self):
        aura = self.spells[P.SPELL_ATONEMENT_AURA]
        self.assertEqual([(aura[e]["apply_aura"], amount(aura[e])) for e in ("effect1", "effect2")],
                         [(AURA_DUMMY, P.HEAL_PCT), (AURA_DUMMY, P.FULL_ALLIES)])
        self.assertIsNone(aura["effect3"])

    def test_the_heal_row_takes_no_modifier_and_does_nothing(self):
        heal = self.spells[P.SPELL_ATONEMENT_HEAL]
        self.assertEqual(heal["effect1"]["type"], EFFECT_DUMMY)
        self.assertEqual(heal["raw_overrides"]["SpellClassSet"], 0)
        self.assertEqual(class_mask(heal), (0, 0, 0))
        self.assertFalse(heal["raw_overrides"].get("DefenseType", 0))

    def test_the_proc_row_matches_the_three_damage_spells_and_no_heal(self):
        self.assertEqual(len(self.procs), 1)
        row = self.procs[0]
        self.assertEqual((row["SpellId"], row["SpellFamilyName"], row["ProcFlags"], row["SpellTypeMask"],
                          row["SpellPhaseMask"], row["AttributesMask"], row["Chance"], row["Cooldown"]),
                         (P.SPELL_ATONEMENT_AURA, 6, 0x50000, 1, 2, 2, 100.0, 0))
        mask = tuple(row[f"SpellFamilyMask{i}"] for i in range(3))
        matched = {spell_id for spell_id, spell in self.priest.items()
                   if any(a & b for a, b in zip(mask, class_mask(spell)))}
        self.assertLessEqual({P.SMITE, P.HOLY_FIRE, PENANCE_BOLT}, matched)
        self.assertFalse(matched & {PENANCE_HEAL_BOLT, P.RENEW, P.PRAYER_OF_HEALING, P.CIRCLE_OF_HEALING})

    def test_the_clauses(self):
        enchant = P.ENCHANTS[0]
        self.assertEqual([clause.requires for clause in enchant.clauses],
                         [M.all_of(P.GRACE), M.all_of(P.GRACE, M.any_of(P.SMITE, P.HOLY_FIRE, P.PENANCE))])
        self.assertIn("50% of the damage", enchant.clauses[1].text)
        self.assertNotIn("$", "".join(clause.text for clause in enchant.clauses))
        tooltip = self.spells[P.SPELL_ATONEMENT_AURA]["raw_overrides"]["Description_Lang_enUS"]
        self.assertEqual(tooltip.replace("$s1", str(P.HEAL_PCT)).replace("$s2", str(P.FULL_ALLIES)),
                         " ".join(clause.text for clause in enchant.clauses))

    def test_the_scripts_are_bound_and_registered(self):
        self.assertEqual(self.scripts, {(P.SPELL_ATONEMENT_AURA, "spell_custom_atonement")} | {
            (spell, "spell_custom_atonement_grace") for spell in (P.RENEW, P.PRAYER_OF_HEALING, P.CIRCLE_OF_HEALING)})
        script = SCRIPT.read_text()
        for name in ("spell_custom_atonement", "spell_custom_atonement_grace"):
            self.assertIn(f"RegisterSpellScript({name});", script)

    def test_grace_keeps_its_limit_in_the_data(self):
        for buff in GRACE_BUFFS:
            self.assertTrue(self.priest[buff]["raw_overrides"]["AttributesEx5"] & ATTR5_LIMIT_N, buff)

    def test_each_talent_rank_triggers_a_buff_the_header_names(self):
        triggered = [self.priest[rank]["effect1"]["trigger_spell"] for rank in (47516, 47517, 200163)]
        self.assertEqual(tuple(triggered), GRACE_BUFFS)

    def test_the_header_names_the_same_ids(self):
        ids = {name: int(value) for name, value in re.findall(r"\b(SPELL_\w+)\s*=\s*(\d+)", HEADER.read_text())}
        self.assertEqual(ids, {
            "SPELL_ATONEMENT_AURA": P.SPELL_ATONEMENT_AURA, "SPELL_ATONEMENT_HEAL": P.SPELL_ATONEMENT_HEAL,
            "SPELL_GRACE_R1": P.GRACE, "SPELL_GRACE_R2": 47517, "SPELL_GRACE_R3": 200163,
            "SPELL_GRACE_BUFF_R1": GRACE_BUFFS[0], "SPELL_GRACE_BUFF_R2": GRACE_BUFFS[1],
            "SPELL_GRACE_BUFF_R3": GRACE_BUFFS[2], "SPELL_SMITE": P.SMITE, "SPELL_HOLY_FIRE": P.HOLY_FIRE,
            "SPELL_PENANCE_BOLT": PENANCE_BOLT})
        self.assertIn(f"HEAL_RANGE = {P.HEAL_RANGE_YARDS}.0f", HEADER.read_text())


if __name__ == "__main__":
    unittest.main()
