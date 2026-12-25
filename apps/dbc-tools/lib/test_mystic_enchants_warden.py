"""
Classless enchants W1, Warden of Demonreach: the spells `source/world/mystic_enchants_warden.py` declares and the
definition `lib/mystic_enchants_w1/warden.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, source, state  # noqa: E402
from lib import mystic_enchants_kit as kit  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w1 import warden as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_warden.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantWarden.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_warden.cpp"
FIRST, LAST = 226440, 226459

FROST, FIRE = 16, 4
SCHOOL_DAMAGE, APPLY_AURA = 2, 6
PERIODIC_DAMAGE, ADD_FLAT_MODIFIER, ADD_PCT_MODIFIER = 3, 107, 108
SPELLMOD_DAMAGE, SPELLMOD_CRITICAL_CHANCE, SPELLMOD_COST = 0, 7, 14
ICE_LANCE_ICON = 186                # Ice Lance's triple damage is keyed on it (MageMechanics.cpp)
MASK_COLUMNS = [f"EffectSpellClassMask{slot}_{word}" for slot in "ABC" for word in "123"]
CLASS_MASK_COLUMNS = ("SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3")


class WardenTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (13, FIRST, 79211))
        self.assertEqual(P.SPELL_WARDEN_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(226440, 226445)))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_ids_match(self):
        header = HEADER.read_text()
        for name in ("SPELL_WARDEN_AURA", "SPELL_ARCTIS", "SPELL_FUEGO", "SPELL_EMPOWERED_ARCTIS",
                     "SPELL_EMPOWERED_FUEGO"):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), getattr(P, name), name)
        self.assertRegex(header, r"CLAUSE_NO_HOT_STREAK\s*=\s*2,")

    def test_the_clauses_need_nothing_and_the_engine_comes_first(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([c.requires for c in enchant.clauses], [(), ()])
        self.assertIn("Arctis", enchant.clauses[0].text)
        self.assertIn("Hot Streak", enchant.clauses[1].text)

    def test_both_bolts_are_taught_mage_spells_that_count_as_nothing(self):
        self.assertEqual({(a.spell, a.taught, a.class_id, a.original) for a in P.ADDED_SPELLS},
                         {(P.SPELL_ARCTIS, True, P.MAGE, 0), (P.SPELL_FUEGO, True, P.MAGE, 0)})
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        self.assertIn((P.SPELL_ARCTIS, kit.LINE_MAGE_FROST), lines)
        self.assertIn((P.SPELL_FUEGO, kit.LINE_MAGE_FIRE), lines)
        self.assertEqual(len(self.reg.skill_line_abilities), 4)

    def test_the_bolts(self):
        for spell_id, school in ((P.SPELL_ARCTIS, FROST), (P.SPELL_FUEGO, FIRE)):
            bolt = self.spells[spell_id]
            self.assertEqual(bolt["school"], school)
            self.assertEqual((bolt["cast_time_ms"], bolt["cooldown_ms"], bolt["duration_ms"]), (2000, 10000, 6000))
            self.assertEqual(bolt["range_yards"], P.RANGE_YARDS)
            self.assertNotEqual(bolt["spell_icon_id"], ICE_LANCE_ICON)
            # family 0 and no class bit: no mage family row (Ignite, Master of Elements, Hot Streak) reaches it
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0)
            for column in CLASS_MASK_COLUMNS:
                self.assertFalse(self.raw(spell_id, column), (spell_id, column))
            self.assertEqual(self.raw(spell_id, "DefenseType"), 1)                       # else no spell power
            self.assertEqual((self.raw(spell_id, "StartRecoveryCategory"), self.raw(spell_id, "StartRecoveryTime")),
                             (133, 1500))
            self.assertTrue(self.raw(spell_id, "SpellVisualID_1"))
            self.assertEqual(self.raw(spell_id, "AttributesEx3") & 0x80, 0x80)          # one DoT per caster

    def test_the_bolt_damage(self):
        for spell_id in (P.SPELL_ARCTIS, P.SPELL_FUEGO):
            hit, dot = self.spells[spell_id]["effect1"], self.spells[spell_id]["effect2"]
            self.assertEqual((hit["type"], dot["apply_aura"], dot["amplitude"]), (SCHOOL_DAMAGE, PERIODIC_DAMAGE, 2000))
            self.assertEqual(hit["_potency"]["total_potency"], 100.0)
            self.assertEqual(dot["_potency"]["ticks"], 3)
            # the three ticks are half the hit, coefficient for coefficient
            self.assertAlmostEqual(dot["_potency"]["sp_coefficient"] * 3, hit["_potency"]["sp_coefficient"] / 2)

    def test_the_empowers_reach_only_the_free_bit(self):
        for spell_id, name in ((P.SPELL_EMPOWERED_ARCTIS, "Arctis"), (P.SPELL_EMPOWERED_FUEGO, "Fuego")):
            buff = self.spells[spell_id]
            self.assertEqual(buff["duration_ms"], 15000)
            self.assertIn(name, buff["name"])
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), P.FAMILY_MAGE)
            effects = [buff["effect1"], buff["effect2"], buff["effect3"]]
            self.assertEqual([(e["apply_aura"], e["misc_value"], e["base_points"] + 1) for e in effects],
                             [(ADD_PCT_MODIFIER, SPELLMOD_DAMAGE, 25),
                              (ADD_FLAT_MODIFIER, SPELLMOD_CRITICAL_CHANCE, 10),
                              (ADD_PCT_MODIFIER, SPELLMOD_COST, -50)])
            for column in MASK_COLUMNS:
                expected = P.EMPOWER_MASK_3 if column.endswith("_3") else 0
                self.assertEqual(self.raw(spell_id, column), expected, (spell_id, column))
        unsaved = {r["spell_id"] for r in self.reg.custom_attrs if r["attributes"] & kit.ATTR0_CU_AURA_CANNOT_BE_SAVED}
        self.assertTrue({P.SPELL_EMPOWERED_ARCTIS, P.SPELL_EMPOWERED_FUEGO} <= unsaved)

    def test_no_stock_mage_spell_holds_the_empower_bit(self):
        try:
            rows = state.load_stock_rows(dbcfmt.SPELL)
        except (FileNotFoundError, OSError) as error:
            self.skipTest(f"no stock Spell.dbc: {error}")
        holders = [i for i, r in rows.items()
                   if int(r.get("SpellClassSet") or 0) == P.FAMILY_MAGE
                   and int(r.get("SpellClassMask_3") or 0) & P.EMPOWER_MASK_3]
        self.assertEqual(holders, [])

    def test_no_proc_rows(self):
        self.assertEqual(self.reg.spell_procs, [])

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_WARDEN_AURA, "spell_enchant_warden_aura"),
            (P.SPELL_ARCTIS, "spell_enchant_warden_bolt"), (P.SPELL_FUEGO, "spell_enchant_warden_bolt")})
        script = SCRIPT.read_text()
        self.assertIn("RegisterSpellScript(spell_enchant_warden_aura);", script)
        self.assertIn("RegisterSpellAndAuraScriptPair(spell_enchant_warden_bolt, spell_enchant_warden_bolt_aura);",
                      script)


if __name__ == "__main__":
    unittest.main()
