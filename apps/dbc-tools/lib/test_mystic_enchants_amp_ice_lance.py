"""
Classless enchants W2, Splintering Ice (the Ice Lance amplifier; working name): the spells
`source/world/mystic_enchants_amp_ice_lance.py` declares, the proc row, the bindings and the definition
`lib/mystic_enchants_w2/amp_ice_lance.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w2 import amp_ice_lance as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_ice_lance.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpIceLance.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_amp_ice_lance.cpp"
FIRST, LAST = 226980, 226989


class AmpIceLanceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (36, FIRST, 79242))

    def test_every_spell_is_in_the_block_and_matches_the_header(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)
        self.assertEqual(int(re.search(r"\bCOPY_PCT\s*=\s*(\d+)", header).group(1)), P.COPY_PCT)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_the_clause_needs_only_the_spell(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.ICE_LANCE))
        self.assertLessEqual(len(clause.text), 550)
        self.assertNotIn("Requires", clause.text)

    def test_nothing_is_taught_or_a_helper(self):
        # A copy or spread registered with an original would count as the spell for every OriginalOf site.
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_proc_row_is_family_0_and_never_sees_triggered_casts(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["SpellFamilyName"], row["SchoolMask"], row["AttributesMask"]), (0, 0, 0))
        self.assertEqual((row["SpellFamilyMask0"], row["SpellFamilyMask1"], row["SpellFamilyMask2"]), (0, 0, 0))
        self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]), (1, 2, 3))

    def test_the_row_takes_every_landed_direct_hit(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["ProcFlags"], row["Chance"]), (0x10000, 100))

    def test_the_splinter_is_half_an_ice_lance(self):
        mage = (TOOL_ROOT / "source" / "classes" / "mage" / "mage_spells.py").read_text()
        block = mage[mage.index("ice_lance_30455 = spell("):]
        block = block[:block.index("\n)\n")]
        (potency,) = re.findall(r"SCHOOL_DAMAGE, sp_potency=([\d.]+)", block)
        self.assertEqual(float(potency), P.ICE_LANCE_SP_POTENCY)
        self.assertEqual(P.COPY_PCT, 50)
        self.assertAlmostEqual(P.SPLINTER_POTENCY, P.ICE_LANCE_SP_POTENCY / 2, places=4)

    def test_the_splinter_spends_and_grants_nothing(self):
        splinter = self.spells[P.SPELL_SPLINTER]
        raw = splinter.get("raw_overrides") or splinter
        # Family 0 and no class bits: Fingers of Frost's spend row 74396 (family 3, TRIGGERED_CAN_PROC) never matches,
        # nor does the Mage case of the done-damage mods (icon 186 triple, Frostbite Mastery).
        self.assertEqual(raw.get("SpellClassSet", 0), 0)
        for col in ("SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3"):
            self.assertEqual(raw.get(col, 0), 0, col)
        self.assertNotEqual(splinter.get("spell_icon_id", raw.get("SpellIconID")), 186)
        self.assertTrue(raw["AttributesEx3"] & 0x00010000)     # SUPPRESS_CASTER_PROCS: it feeds no engine
        self.assertIn((P.SPELL_SPLINTER, "spell_custom_amp_ice_lance_splinter"), self.scripts)
        # Ice Lance's hit sets the splinter's damage (50% of it before crit, without the Lance's own triple).
        self.assertIn((P.ICE_LANCE, "spell_custom_amp_ice_lance_lance"), self.scripts)


if __name__ == "__main__":
    unittest.main()
