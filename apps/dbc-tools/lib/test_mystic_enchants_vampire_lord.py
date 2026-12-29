"""
Classless enchants W8, Vampire Lord: the spells `source/world/mystic_enchants_vampire_lord.py` declares and the
definition `lib/mystic_enchants_w8/vampire_lord.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w8 import vampire_lord as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_vampire_lord.py"
HEADER = TOOL_ROOT.parent.parent / "src" / "server" / "game" / "Entities" / "Player" / "EnchantVampireLord.h"
FIRST, LAST = 227820, 227839


class VampireLordTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (81, FIRST, 79294))
        self.assertEqual(P.SPELL_VAMPIRE_LORD_AURA, FIRST)

        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 4)))
        header = HEADER.read_text()
        for name in ("SPELL_VAMPIRE_LORD_AURA", "SPELL_VAMPIRE_LORD_HEAL", "SPELL_BEACON_OF_SHADOW",
                     "SPELL_BEACON_OF_SHADOW_HEAL"):
            self.assertRegex(header, rf"{name}\s*=\s*{getattr(P, name)},", name)

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        leech, beacon = enchant.clauses
        (group,) = leech.requires
        self.assertEqual(group[0].value, P.SHADOW_BOLT)
        self.assertEqual({need.value for need in group}, set(P.SHADOW_SPELLS))
        self.assertEqual([[need.value for need in g] for g in beacon.requires], [[P.SHADOW_BOLT]])
        for number in (P.LEECH_PCT, P.LEECH_PERIODIC_PCT):
            self.assertIn(f"{number}%", leech.text)
        self.assertIn(f"{P.BEACON_PCT}%", beacon.text)

    def test_the_numbers_of_the_header(self):
        header = HEADER.read_text()
        self.assertIn(f"LEECH_ALLIES = {P.LEECH_ALLIES};", header)
        self.assertIn(f"BEACON_HEAL_RANGE = {P.BEACON_HEAL_RANGE_YARDS}.0f;", header)
        ally_heal = (HEADER.parent / "EnchantAllyHeal.h").read_text()
        self.assertIn(f"RANGE_NEAR_CASTER = {P.LEECH_RANGE_YARDS}.0f;", ally_heal)

    def test_the_aura_holds_the_percents_and_sees_every_shadow_hit(self):
        aura = self.spells[FIRST]
        self.assertEqual([aura[f"effect{i}"]["base_points"] + 1 for i in (1, 2, 3)],
                         [P.LEECH_PCT, P.LEECH_PERIODIC_PCT, P.BEACON_PCT])
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SchoolMask"], row["ProcFlags"]), (FIRST, 0x20, 0x50000))
        self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"], row["AttributesMask"]), (1, 2, 2))
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (0, 0, 0, 0))
        self.assertEqual(row["Chance"], 100)
        self.assertEqual({(r["spell_id"], r["ScriptName"]) for r in self.reg.spell_script_names},
                         {(FIRST, "spell_custom_vampire_lord"),
                          (P.SPELL_BEACON_OF_SHADOW, "spell_custom_beacon_of_shadow")})     # none on Shadow Bolt 686

    def test_the_beacon(self):
        beacon = self.spells[P.SPELL_BEACON_OF_SHADOW]
        self.assertEqual(self.raw(beacon["id"], "AttributesEx"), 0x80000)       # not on the caster
        self.assertEqual(self.raw(beacon["id"], "AttributesEx5"), 0x20)         # one at a time
        self.assertEqual(beacon["effect1"]["implicit_target_a"], 21)            # any ally: pets and NPCs too
        self.assertEqual((beacon["range_yards"], beacon["duration_ms"], beacon["cooldown_ms"]), (40, 60000, 0))
        (added,) = P.ADDED_SPELLS
        self.assertEqual((added.spell, added.original, added.taught, added.class_id),
                         (beacon["id"], 0, True, 9))

    def test_no_row_has_a_class_set_or_is_blocked_in_shadowform(self):
        for spell_id in self.spells:
            for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3",
                           "ShapeshiftExclude"):
                self.assertFalse(self.raw(spell_id, column), (spell_id, column))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)


if __name__ == "__main__":
    unittest.main()
