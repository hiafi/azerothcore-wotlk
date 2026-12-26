"""
Classless enchants W2, Verdant Convergence: the spells `source/world/mystic_enchants_verdant_convergence.py` declares
and the definition `lib/mystic_enchants_w2/verdant_convergence.py`. The rules every enchant keeps are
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

from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w2 import verdant_convergence as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_verdant_convergence.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantVerdantConvergence.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_verdant_convergence.cpp"
FIRST, LAST = 226620, 226639

NATURE = 8
SCHOOL_DAMAGE, APPLY_AURA = 2, 6
AURA_DUMMY, AURA_PERIODIC_DAMAGE, AURA_ADD_PCT_MODIFIER, AURA_PERIODIC_DUMMY = 4, 3, 108, 226
SPELLMOD_CASTING_TIME, SPELLMOD_COOLDOWN = 10, 11
TARGET_UNIT_TARGET_ENEMY, TARGET_UNIT_DEST_AREA_ENEMY, TARGET_DEST_TARGET_ENEMY = 6, 16, 53
ATTR3_DOT_STACKING_RULE = 0x80
LINE_DRUID_BALANCE = 574
ICE_LANCE_ICON = 186
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
# The families any stock or live spell has (Spell.dbc and spell_dbc, 2026-12-25): 14 is not one of them.
USED_FAMILIES = {0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 17}


class VerdantConvergenceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (30, FIRST, 79220))
        self.assertEqual(P.SPELL_VERDANT_CONVERGENCE_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 5)))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_sunburst_is_the_specs_spell(self):
        burst = self.spells[P.SPELL_SUNBURST]
        self.assertEqual((burst["school"], burst["cast_time_ms"], burst["cooldown_ms"], burst["duration_ms"],
                          burst["range_yards"]), (NATURE, 2000, 12000, 14000, 30.0))
        hit, splash, dot = burst["effect1"], burst["effect2"], burst["effect3"]
        self.assertEqual((hit["type"], hit["implicit_target_a"], hit["_potency"]["total_potency"]),
                         (SCHOOL_DAMAGE, TARGET_UNIT_TARGET_ENEMY, 50.0))
        self.assertEqual((splash["type"], splash["implicit_target_a"], splash["implicit_target_b"],
                          splash["radius_yards"], splash["_potency"]["total_potency"]),
                         (SCHOOL_DAMAGE, TARGET_DEST_TARGET_ENEMY, TARGET_UNIT_DEST_AREA_ENEMY, 8.0, 50.0))
        self.assertEqual((dot["type"], dot["apply_aura"], dot["amplitude"], dot["implicit_target_a"]),
                         (APPLY_AURA, AURA_PERIODIC_DAMAGE, 2000, TARGET_UNIT_TARGET_ENEMY))
        # seven ticks at the hit's 2 sec time basis: 60 in total
        self.assertAlmostEqual(dot["_potency"]["total_potency"] * 7, 60.0)
        self.assertTrue(self.raw(P.SPELL_SUNBURST, "AttributesEx3") & ATTR3_DOT_STACKING_RULE)
        self.assertEqual(self.raw(P.SPELL_SUNBURST, "StartRecoveryTime"), 1500)
        self.assertEqual(self.raw(P.SPELL_SUNBURST, "DefenseType"), 1)        # else no spell power
        self.assertFalse(self.raw(P.SPELL_SUNBURST, "Category"))               # its cooldown is its own

    def test_no_class_modifier_or_row_reaches_sunburst(self):
        # family 14, which no stock or live spell has, and no class bit
        self.assertEqual(self.raw(P.SPELL_SUNBURST, "SpellClassSet"), P.FAMILY_SUNBURST)
        self.assertNotIn(P.FAMILY_SUNBURST, USED_FAMILIES)
        for word in "123":
            self.assertFalse(self.raw(P.SPELL_SUNBURST, f"SpellClassMask_{word}"))
        for spell_id, spell in self.spells.items():
            self.assertNotEqual(spell["spell_icon_id"], ICE_LANCE_ICON, spell_id)

    def test_dawn_reaches_sunburst_alone(self):
        dawn = self.spells[P.SPELL_DAWN]
        self.assertFalse(dawn["attributes"] & kit.ATTR0_PASSIVE)
        mods = [(dawn[e]["apply_aura"], dawn[e]["misc_value"], dawn[e]["base_points"] + 1)
                for e in ("effect1", "effect2")]
        self.assertEqual(mods, [(AURA_ADD_PCT_MODIFIER, SPELLMOD_CASTING_TIME, -100),
                                (AURA_ADD_PCT_MODIFIER, SPELLMOD_COOLDOWN, -100)])
        # Sunburst's family, no mask: no other spell, no stock modifier packet (it has no bit)
        self.assertEqual(self.raw(P.SPELL_DAWN, "SpellClassSet"), P.FAMILY_SUNBURST)
        for slot in "ABC":
            for word in "123":
                self.assertFalse(self.raw(P.SPELL_DAWN, f"EffectSpellClassMask{slot}_{word}"))
        # charges, taken by Player::RemoveSpellMods: no proc row, no proc flags
        self.assertEqual((self.raw(P.SPELL_DAWN, "ProcCharges"), self.raw(P.SPELL_DAWN, "ProcTypeMask")), (3, 0))
        self.assertNotIn(P.SPELL_DAWN, {row["SpellId"] for row in self.reg.spell_procs})
        self.assertEqual(dawn["duration_ms"], 60000)
        unsaved = {r["spell_id"] for r in self.reg.custom_attrs if r["attributes"] & kit.ATTR0_CU_AURA_CANNOT_BE_SAVED}
        self.assertEqual(unsaved, {P.SPELL_VERDANT_CONVERGENCE_AURA, P.SPELL_VERDANT_CONVERGENCE_SOLAR,
                                   P.SPELL_VERDANT_CONVERGENCE_DAWN, P.SPELL_DAWN})

    def test_the_solar_row_is_family_zero(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], P.SPELL_VERDANT_CONVERGENCE_SOLAR)
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (0, 0, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["Chance"]),
                         (PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, 1, 2, 100.0))
        for spell_id in (P.SPELL_VERDANT_CONVERGENCE_AURA, P.SPELL_VERDANT_CONVERGENCE_SOLAR,
                         P.SPELL_VERDANT_CONVERGENCE_DAWN):
            self.assertTrue(self.spells[spell_id]["attributes"] & kit.ATTR0_PASSIVE, spell_id)
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_dawn_clock(self):
        clock = self.spells[P.SPELL_VERDANT_CONVERGENCE_DAWN]["effect1"]
        self.assertEqual((clock["apply_aura"], clock["amplitude"]), (AURA_PERIODIC_DUMMY, 500))

    def test_the_taught_spell(self):
        (burst,) = P.ADDED_SPELLS
        self.assertEqual((burst.spell, burst.original, burst.taught, burst.class_id),
                         (P.SPELL_SUNBURST, 0, True, 11))
        lines = {row["skill_line"] for row in self.reg.skill_line_abilities if row["spell_id"] == P.SPELL_SUNBURST}
        self.assertIn(LINE_DRUID_BALANCE, lines)
        self.assertEqual(len(lines), 2)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_VERDANT_CONVERGENCE_AURA, "spell_enchant_verdant_convergence_enchant"),
            (P.SPELL_VERDANT_CONVERGENCE_SOLAR, "spell_enchant_verdant_convergence_solar"),
            (P.SPELL_SUNBURST, "spell_enchant_verdant_convergence_sunburst"),
            (P.SPELL_VERDANT_CONVERGENCE_DAWN, "spell_enchant_verdant_convergence_dawn_clock"),
            (P.SPELL_DAWN, "spell_enchant_verdant_convergence_dawn")})
        script = SCRIPT.read_text()
        for _, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", script)
        # Solar only through the shared trigger, never a cast of 48517
        self.assertIn("Eclipse::TryTrigger", script)
        self.assertNotIn("48517", script)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        # the key ability first: Earth Shock, the spell the clause changes, then the Eclipse talent
        self.assertEqual([c.requires for c in enchant.clauses],
                         [T.all_of(8042, 48516), (), T.all_of(48516)])
        self.assertEqual([c.aura for c in enchant.clauses],
                         [P.SPELL_VERDANT_CONVERGENCE_SOLAR, 0, P.SPELL_VERDANT_CONVERGENCE_DAWN])
        self.assertIn("Teaches you Sunburst", enchant.clauses[1].text)
        for clause in enchant.clauses:
            self.assertNotIn("Requires", clause.text)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_") and name != "SPELL_LEVEL" or name == "EARTH_SHOCK":
                self.assertRegex(header, rf"\b(SPELL_)?{name}\s*=\s*{value},")
        self.assertRegex(header, rf"DAWN_INTERVAL_MS = {P.DAWN_INTERVAL_S * 1000};")
        self.assertRegex(header, rf"DAWN_MAX = {P.DAWN_MAX};")
        self.assertRegex(header, rf"SPLASH_TARGETS = {P.SUNBURST_SPLASH_TARGETS};")
        self.assertEqual(len(re.findall(r"\bCLAUSE_[A-Z_]+\s*=", header)), len(P.ENCHANTS[0].clauses))


if __name__ == "__main__":
    unittest.main()
