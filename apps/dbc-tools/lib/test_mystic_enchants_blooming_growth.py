"""
Classless enchants W9, Blooming Growth: the spells `source/world/mystic_enchants_blooming_growth.py` declares and the
definition `lib/mystic_enchants_w9/blooming_growth.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w9 import blooming_growth as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_blooming_growth.py"
REPO_ROOT = TOOL_ROOT.parent.parent
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantBloomingGrowth.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_blooming_growth.cpp"
FIRST, LAST = 228020, 228039
SPELLS = ("SPELL_BLOOMING_GROWTH_AURA", "SPELL_BLOOMING_GROWTH_CRIT")
SCRIPTS = {(228020, "spell_custom_blooming_growth")}
ROW = ("SpellFamilyName", "SpellFamilyMask0", "SpellFamilyMask1", "SpellFamilyMask2", "SchoolMask", "ProcFlags",
       "SpellTypeMask", "SpellPhaseMask", "HitMask", "AttributesMask", "Chance", "Charges")


def value(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


class BloomingGrowthTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (91, FIRST, 79304))
        self.assertEqual(P.SPELL_BLOOMING_GROWTH_AURA, FIRST)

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

    def test_the_enchant_row_sees_swiftmend_and_regrowth_hits(self):
        self.assertEqual(self.proc_row(228020), (7, 0x40, 0x2, 0, 0, 0x4000, 0, 2, 0, 0, 100.0, 0))

    def test_the_crit_is_spent_in_the_cast_phase(self):
        # In the HIT phase, or without a row, the heal over time would take the 100% as well.
        self.assertEqual(self.proc_row(228021), (7, 0x40, 0, 0, 0, 0x4000, 7, 1, 0, 8, 100.0, 1))

    def test_the_crit_reaches_regrowth_only(self):
        buff = self.spells[228021]
        effect, raw = buff["effect1"], buff["raw_overrides"]
        self.assertEqual((effect["apply_aura"], effect["misc_value"], value(effect)), (107, 7, 100))
        self.assertEqual((raw["SpellClassSet"], raw["ProcCharges"], buff["duration_ms"]), (7, 1, 15000))
        self.assertEqual({k: v for k, v in raw.items() if k.startswith("EffectSpellClassMask") and v},
                         {"EffectSpellClassMaskA_1": 0x40})
        self.assertFalse(buff["attributes"] & 0x40)     # a passive aura is never sent to the client

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([c.requires for c in enchant.clauses], [T.all_of(18562, 8936), T.all_of(8936)])
        self.assertEqual([c.aura for c in enchant.clauses], [0, 0])
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_header_numbers(self):
        header = HEADER.read_text()
        self.assertIn(f"SPREAD_ALLIES = {P.SPREAD_ALLIES};", header)
        self.assertIn(f"SPREAD_RANGE = {P.SPREAD_RANGE_YARDS}.0f;", header)


if __name__ == "__main__":
    unittest.main()
