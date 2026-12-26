"""
Classless enchants W2, Prophet of Wrath: the spells `source/world/mystic_enchants_prophet_of_wrath.py` declares and the
definition `lib/mystic_enchants_w2/prophet_of_wrath.py`. The rules every enchant keeps are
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

from lib import lint, source  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w2 import prophet_of_wrath as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_prophet_of_wrath.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantProphetOfWrath.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_prophet_of_wrath.cpp"
FIRST, LAST = 226660, 226679

AURA_MOD_CRIT_DAMAGE_BONUS = 163
AURA_PERIODIC_DUMMY = 226
ATTR0_NO_AURA_CANCEL = 0x80000000
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
ICON_ICE_LANCE_TRIPLE = 186


def header_value(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", HEADER.read_text())
    assert match, name
    return int(match.group(1))


class ProphetOfWrathTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.procs = {row["SpellId"]: row for row in cls.reg.spell_procs}
        cls.attrs = {row["spell_id"]: row["attributes"] for row in cls.reg.custom_attrs}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (32, FIRST, 79222))
        self.assertEqual(P.SPELL_PROPHET_OF_WRATH_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_ids_match_the_header(self):
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                self.assertEqual(header_value(name), value, name)
        for name in ("SPELL_DIVINE_ILLUMINATION", "SPELL_SMITE", "SPELL_HOLY_FIRE", "SPELL_ARCANE_BLAST",
                     "SPELL_ARCANE_MISSILE"):
            self.assertEqual(header_value(name), getattr(P, name.removeprefix("SPELL_")), name)
        self.assertEqual(header_value("EXTEND_MS"), P.EXTEND_MS)
        self.assertEqual(header_value("CAP_MS"), P.CAP_S * 1000)

    def test_every_binding_has_its_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", SCRIPT.read_text()))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_the_stock_spells_it_scripts(self):
        bound = {spell_id for spell_id, _ in self.scripts if not FIRST <= spell_id <= LAST}
        self.assertEqual(bound, {P.DIVINE_ILLUMINATION, P.ARCANE_BLAST, P.ARCANE_MISSILE, P.SHADOW_MISSILE})

    def test_the_cut_row_is_every_finished_cast(self):
        row = self.procs[P.SPELL_PROPHET_OF_WRATH_AURA]
        # Family 0 and no class bits: Smite and Holy Fire are priest spells; the script checks OriginalOf.
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"], row["SchoolMask"]), (0, 0, 0, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellPhaseMask"], row["HitMask"], row["AttributesMask"]),
                         (0x10000, 1, 3, 0))
        (effect,) = self.spells[P.SPELL_PROPHET_OF_WRATH_AURA]["_spell"].effects
        self.assertEqual(effect.base_points + 1, P.COOLDOWN_CUT_S)
        self.assertEqual(set(self.procs), {P.SPELL_PROPHET_OF_WRATH_AURA})

    def test_the_window_is_thirty_percent_arcane_and_holy_crit_damage(self):
        window = self.spells[P.SPELL_PROPHET_OF_WRATH_WINDOW]
        raw = window["raw_overrides"]
        self.assertEqual(raw.get("SpellClassSet", 0), 0)
        crit, tick = window["_spell"].effects
        self.assertEqual((crit.apply_aura, crit.base_points + 1, crit.misc_value),
                         (AURA_MOD_CRIT_DAMAGE_BONUS, P.CRIT_DAMAGE_PCT, P.SCHOOL_MASK_ARCANE_HOLY))
        self.assertEqual((tick.apply_aura, tick.amplitude), (AURA_PERIODIC_DUMMY, 1000))
        self.assertTrue(window["_spell"].attributes & ATTR0_NO_AURA_CANCEL)
        self.assertTrue(self.attrs[P.SPELL_PROPHET_OF_WRATH_WINDOW] & ATTR0_CU_AURA_CANNOT_BE_SAVED)

    def test_no_spell_uses_the_ice_lance_icon(self):
        for spell_id, spell in self.spells.items():
            self.assertNotEqual(spell["spell_icon_id"], ICON_ICE_LANCE_TRIPLE, spell_id)

    def test_lints(self):
        built = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(built), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(built), [])
        self.assertEqual(lint.check_custom_equipped_item_class(built), [])
        self.assertEqual(lint.check_potency_defense_type(built, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_clauses(self):
        (enchant,) = P.ENCHANTS
        cut, window = enchant.clauses
        # The key ability first in each, then what the clause itself needs.
        self.assertEqual(cut.requires, T.all_of(31842, T.any_of(585, 14914)))
        self.assertEqual(window.requires, T.all_of(31842, T.any_of(30451, 5143, T.enchant_on(7))))  # 7: Arugal
        self.assertEqual((cut.aura, window.aura), (0, P.SPELL_PROPHET_OF_WRATH_WINDOW_AURA))
        self.assertEqual(P.ADDED_SPELLS, ())


if __name__ == "__main__":
    unittest.main()
