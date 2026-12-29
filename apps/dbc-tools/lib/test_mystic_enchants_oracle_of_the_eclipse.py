"""
Classless enchants W9, Oracle of the Eclipse: the spells `source/world/mystic_enchants_oracle_of_the_eclipse.py`
declares and the definition `lib/mystic_enchants_w9/oracle_of_the_eclipse.py`. The rules every enchant keeps are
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

from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w9 import oracle_of_the_eclipse as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_oracle_of_the_eclipse.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantOracleOfTheEclipse.h"
FIRST, LAST = 227920, 227939
SIDES = (P.SPELL_LUNAR_ORACLE, P.SPELL_SOLAR_ORACLE)


class OracleOfTheEclipseTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (86, FIRST, 79299))
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 3)))
        header = HEADER.read_text(encoding="utf-8")
        for name in ("SPELL_ORACLE_OF_THE_ECLIPSE_AURA", "SPELL_LUNAR_ORACLE", "SPELL_SOLAR_ORACLE"):
            self.assertRegex(header, rf"{name}\s*=\s*{getattr(P, name)},", name)
        self.assertRegex(header, rf"SPELL_HOLY_LIGHT\s*=\s*{P.HOLY_LIGHT},")
        self.assertRegex(header, rf"SPELL_HEALING_WAVE\s*=\s*{P.HEALING_WAVE},")
        self.assertIn(f"TIDAL_WAVES_CHARGES = {P.TIDAL_WAVES_CHARGES};", header)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_one_clause_needs_both_spells(self):
        (clause,) = P.ENCHANTS[0].clauses
        self.assertEqual(clause.requires, T.all_of(P.HOLY_LIGHT, P.HEALING_WAVE))
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_text_names_the_numbers_the_buffs_have(self):
        text = P.ENCHANTS[0].clauses[0].text
        classes = TOOL_ROOT / "source" / "classes"
        paladin = (classes / "paladin" / "paladin_holy_spells.py").read_text(encoding="utf-8")
        shaman = (classes / "shaman" / "shaman_restoration.py").read_text(encoding="utf-8")
        for spell, pct in ((201223, P.LIGHTS_GRACE_FLASH_PCT), (201226, P.LIGHTS_GRACE_HOLY_LIGHT_PCT)):
            self.assertRegex(paladin, rf"{spell}, \"Light's Grace\", \[_mod\(SpellModOp.DAMAGE, True, {pct - 1}\)")
            self.assertIn(f"{pct}% more", text)
        waves = re.search(r"202669, 'Tidal Waves',\n\s*\[_mod\(SpellModOp.CASTING_TIME, True, -(\d+)\), "
                          r"_mod\(SpellModOp.CRITICAL_CHANCE, False, (\d+)\)", shaman)
        self.assertEqual((int(waves[1]) - 1, int(waves[2]) + 1), (P.TIDAL_WAVES_PCT, P.TIDAL_WAVES_PCT))
        self.assertIn(f"{P.TIDAL_WAVES_CHARGES} charges", text)

    def test_the_row_is_the_players_own_beneficial_casts(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["ProcFlags"], row["SpellPhaseMask"], row["Chance"]), (0x4000, 1, 100))
        # Two families, so none in the row (the script checks the ids); no attribute lets a triggered cast in.
        for column in ("SpellFamilyName", "SpellFamilyMask0", "SpellFamilyMask1", "SpellFamilyMask2", "SchoolMask",
                       "SpellTypeMask", "HitMask", "AttributesMask", "Charges", "Cooldown"):
            self.assertEqual(row[column], 0, column)

    def test_the_sides_are_markers(self):
        for spell_id in SIDES:
            side = self.spells[spell_id]
            self.assertEqual(side["duration_ms"], P.SIDE_DURATION_S * 1000)
            self.assertEqual(side["effect1"]["apply_aura"], 4)      # DUMMY
            self.assertFalse(side.get("effect2") or side.get("effect3"))
            self.assertTrue(side["attributes"] & 0x80000000)        # not cancelable
            self.assertFalse(side["attributes"] & 0x40)             # visible
            raw = side["raw_overrides"]
            self.assertEqual(raw["SpellClassSet"], 0)
            self.assertFalse([column for column in raw if column.startswith("SpellClassMask")])
        unsaved = {row["spell_id"] for row in self.reg.custom_attrs if row["attributes"] & 0x01000000}
        self.assertLessEqual({FIRST, *SIDES}, unsaved)


if __name__ == "__main__":
    unittest.main()
