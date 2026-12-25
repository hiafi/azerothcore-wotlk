"""
Classless enchants W1, Harbinger of Flame: the spells `source/world/mystic_enchants_harbinger_of_flame.py` declares and
the definition `lib/mystic_enchants_w1/harbinger_of_flame.py`. The rules every enchant keeps are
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
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w1 import harbinger_of_flame as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_harbinger_of_flame.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantHarbingerOfFlame.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_harbinger_of_flame.cpp"
FIRST, LAST = 226580, 226599

FIRE = 4
SCHOOL_DAMAGE, PERIODIC_DAMAGE, MOD_DAMAGE_PERCENT_DONE, DUMMY = 2, 3, 79, 4
PROC_FLAG_DONE_PERIODIC = 0x40000
ATTR3_DOT_STACKING_RULE = 0x80


class HarbingerOfFlameTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (20, FIRST, 79218))
        self.assertEqual(P.SPELL_HARBINGER_OF_FLAME_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(226580, 226584)))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_header_ids_match(self):
        header = HEADER.read_text()
        for name in ("SPELL_HARBINGER_OF_FLAME_AURA", "SPELL_HARBINGER_IGNITE", "SPELL_HARBINGER_KINDLE",
                     "SPELL_HARBINGER_MARK"):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), getattr(P, name), name)

    def test_one_clause_that_needs_nothing(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([c.requires for c in enchant.clauses], [()])
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_proc_row_is_family_0_and_every_direct_damaging_hit(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], P.SPELL_HARBINGER_OF_FLAME_AURA)
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (0, 0, 0, 0))
        self.assertEqual(row["ProcFlags"], 0x4 | 0x10 | 0x40 | 0x100 | 0x1000 | 0x10000)
        self.assertFalse(row["ProcFlags"] & PROC_FLAG_DONE_PERIODIC)                     # its own DoT never procs
        self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]), (1, 2, 0))
        self.assertEqual((row["Chance"], row["Cooldown"], row["SchoolMask"]), (15.0, 0, 0))
        self.assertEqual(row["AttributesMask"], 0)                                     # triggered spells never proc

    def test_the_ignite_is_hybrid_and_its_dot_totals_the_hit(self):
        ignite = self.spells[P.SPELL_HARBINGER_IGNITE]
        self.assertEqual((ignite["school"], ignite["duration_ms"]), (FIRE, 4000))
        hit, dot = ignite["effect1"]["_potency"], ignite["effect2"]["_potency"]
        self.assertEqual((ignite["effect1"]["type"], ignite["effect2"]["apply_aura"]), (SCHOOL_DAMAGE, PERIODIC_DAMAGE))
        self.assertGreater(hit["sp_coefficient"], 0)
        self.assertGreater(hit["ap_coefficient"], 0)
        self.assertEqual(dot["ticks"], 2)
        self.assertAlmostEqual(dot["sp_coefficient"] * 2, hit["sp_coefficient"])
        self.assertAlmostEqual(dot["ap_coefficient"] * 2, hit["ap_coefficient"])
        bonus = {row["entry"]: row for row in self.reg.spell_bonus_data}[P.SPELL_HARBINGER_IGNITE]
        self.assertGreater(bonus["ap_bonus"], 0)
        self.assertGreater(bonus["ap_dot_bonus"], 0)
        self.assertGreater(ignite["range_yards"], 0)                                     # else its cast fails silently
        self.assertEqual(self.raw(P.SPELL_HARBINGER_IGNITE, "SpellClassSet"), 0)
        attrs3 = self.raw(P.SPELL_HARBINGER_IGNITE, "AttributesEx3")
        self.assertTrue(attrs3 & ATTR3_DOT_STACKING_RULE)
        self.assertTrue(attrs3 & kit.ATTR3_SUPPRESS_CASTER_PROCS)

    def test_the_buff(self):
        kindle = self.spells[P.SPELL_HARBINGER_KINDLE]
        effect = kindle["effect1"]
        self.assertEqual((effect["apply_aura"], effect["misc_value"], effect["base_points"] + 1),
                         (MOD_DAMAGE_PERCENT_DONE, FIRE, 5))
        self.assertEqual(kindle["duration_ms"], 4000)
        unsaved = {r["spell_id"] for r in self.reg.custom_attrs if r["attributes"] & kit.ATTR0_CU_AURA_CANNOT_BE_SAVED}
        self.assertIn(P.SPELL_HARBINGER_KINDLE, unsaved)

    def test_the_mark_is_hidden_and_per_caster(self):
        mark = self.spells[P.SPELL_HARBINGER_MARK]
        self.assertEqual((mark["duration_ms"], mark["effect1"]["apply_aura"]), (4000, DUMMY))
        self.assertTrue(mark["attributes"] & kit.ATTR0_DO_NOT_DISPLAY)
        self.assertTrue(self.raw(P.SPELL_HARBINGER_MARK, "AttributesEx3") & ATTR3_DOT_STACKING_RULE)
        self.assertGreater(mark["range_yards"], 0)

    def test_no_spell_modifier_or_class_mask(self):
        for spell_id in self.spells:
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {(P.SPELL_HARBINGER_OF_FLAME_AURA, "spell_enchant_harbinger_of_flame")})
        self.assertIn("RegisterSpellScript(spell_enchant_harbinger_of_flame);", SCRIPT.read_text())


if __name__ == "__main__":
    unittest.main()
