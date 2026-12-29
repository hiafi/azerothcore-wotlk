"""
Classless enchants W9, Tidecaller: the spells `source/world/mystic_enchants_tidecaller.py` declares and the definition
`lib/mystic_enchants_w9/tidecaller.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w9 import tidecaller as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_tidecaller.py"
REPO_ROOT = TOOL_ROOT.parent.parent
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantTidecaller.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_tidecaller.cpp"
FIRST, LAST = 228060, 228079
SPELLS = ("SPELL_TIDECALLER_AURA", "SPELL_TIDECALLER_TICKS", "SPELL_TIDECALLER_WAVE", "SPELL_TIDECALLER_REJUVENATION",
          "SPELL_TIDECALLERS_BOON", "SPELL_TIDECALLERS_GIFT")
SCRIPTS = {(228060, "spell_custom_tidecaller"), (228061, "spell_custom_tidecaller_ticks"),
           (228062, "spell_custom_tidecaller_wave"), (228063, "spell_custom_tidecaller_rejuvenation")}
ROW = ("SpellFamilyName", "SpellFamilyMask0", "SpellFamilyMask1", "SpellFamilyMask2", "SchoolMask", "ProcFlags",
       "SpellTypeMask", "SpellPhaseMask", "HitMask", "AttributesMask", "Chance", "Charges")


def value(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


class TidecallerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (93, FIRST, 79306))
        self.assertEqual(P.SPELL_TIDECALLER_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_texts(self):
        (enchant,) = P.ENCHANTS
        for clause in enchant.clauses:
            self.assertNotIn("placeholder", clause.text)
            self.assertNotIn("Requires", clause.text)
        for spell in self.spells.values():
            raw = spell["raw_overrides"]
            self.assertLessEqual(len(raw.get("AuraDescription_Lang_enUS") or ""), 550)
            self.assertNotIn("placeholder", raw["Description_Lang_enUS"])

    def test_the_scripts_are_registered(self):
        cpp = SCRIPT.read_text()
        scripts = {(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names}
        self.assertEqual(scripts, SCRIPTS)
        for _, name in scripts:
            self.assertIn(f"RegisterSpellScript({name})", cpp)

    def test_the_header_ids(self):
        header = HEADER.read_text()
        for name in SPELLS:
            self.assertRegex(header, rf"{name}\s*= {getattr(P, name)},")
        self.assertEqual(sorted(self.spells), [getattr(P, name) for name in SPELLS])

    def proc_row(self, spell_id):
        (row,) = [r for r in self.reg.spell_procs if r["SpellId"] == spell_id]
        return tuple(row[key] for key in ROW)

    def test_the_proc_rows(self):
        self.assertEqual(self.proc_row(228060), (11, 0, 0, 0x200000, 0, 0x4000, 2, 2, 0, 2, 100.0, 0))   # rain pulses
        self.assertEqual(self.proc_row(228061), (0, 0, 0, 0, 8, 0x40000, 2, 2, 0, 0, 5.0, 0))   # Nature ticks
        self.assertEqual(self.proc_row(228062), (11, 0x40, 0, 0, 0, 0x4000, 2, 2, 2, 0, 100.0, 0))   # wave crits
        self.assertEqual(self.proc_row(228063), (7, 0x10, 0, 0, 0, 0x4000, 0, 1, 0, 0, 100.0, 0))   # Rejuvenation casts
        self.assertEqual(len(self.reg.spell_procs), 4)

    def test_the_stacks_are_dummies(self):
        for spell_id, pct, stacks, seconds in ((228064, 5, 4, 10), (228065, 4, 5, 15)):
            buff = self.spells[spell_id]
            raw = buff["raw_overrides"]
            self.assertEqual((buff["effect1"]["apply_aura"], value(buff["effect1"])), (4, pct))
            self.assertIsNone(buff["effect2"])
            self.assertEqual((raw["CumulativeAura"], buff["duration_ms"]), (stacks, seconds * 1000))
            self.assertFalse(buff["attributes"] & 0x40)     # a passive aura is never sent to the client
            self.assertFalse(raw.get("SpellClassSet"))

    def test_two_players_boons_stay_side_by_side(self):
        self.assertTrue(self.spells[228064]["raw_overrides"]["AttributesEx3"] & 0x80)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([c.requires for c in enchant.clauses],
                         [T.all_of(202283), T.all_of(202283), T.all_of(331), T.all_of(774, T.any_of(331, 8004))])
        self.assertEqual([c.aura for c in enchant.clauses], [0, 228061, 228062, 228063])
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_header_numbers(self):
        header = HEADER.read_text()
        self.assertIn(f"EXTEND_MS = {P.EXTEND_S * 1000};", header)
        self.assertIn(f"EXTEND_LIMIT_MS = {P.EXTEND_LIMIT_S * 1000};", header)
        self.assertIn(f"TIDAL_WAVES_CHARGES = {P.TIDAL_WAVES_CHARGES};", header)


if __name__ == "__main__":
    unittest.main()
