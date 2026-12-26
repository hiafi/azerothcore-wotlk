"""
Classless enchants W3, Arcane Thunder Seer: the spells `source/world/mystic_enchants_arcane_thunder_seer.py` declares
and the definition `lib/mystic_enchants_w3/arcane_thunder_seer.py`. The rules every enchant keeps are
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
from lib.mystic_enchants_w3 import arcane_thunder_seer as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_arcane_thunder_seer.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantArcaneThunderSeer.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_arcane_thunder_seer.cpp"
FIRST, LAST = 226740, 226759

AURA_DUMMY = 4
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
ICON_ICE_LANCE_TRIPLE = 186
TEXT_LIMIT = 550


def header_value(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", HEADER.read_text())
    assert match, name
    return int(match.group(1))


class ArcaneThunderSeerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.procs = {row["SpellId"]: row for row in cls.reg.spell_procs}
        cls.attrs = {row["spell_id"]: row["attributes"] for row in cls.reg.custom_attrs}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (39, FIRST, 79226))
        self.assertEqual(P.SPELL_ARCANE_THUNDER_SEER_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(set(self.spells), {FIRST, P.SPELL_ARCANE_THUNDER, P.SPELL_THUNDER_SEER})
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_ids_match_the_header(self):
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                self.assertEqual(header_value(name), value, name)
        for name in ("SPELL_ARCANE_MISSILES", "SPELL_ARCANE_MISSILE", "SPELL_LIGHTNING_BOLT", "SPELL_CHAIN_LIGHTNING"):
            self.assertEqual(header_value(name), getattr(P, name.removeprefix("SPELL_")), name)

    def test_every_binding_has_its_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", SCRIPT.read_text()))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_the_stock_spells_it_scripts(self):
        bound = {(spell_id, name) for spell_id, name in self.scripts if not FIRST <= spell_id <= LAST}
        self.assertEqual(bound, {
            (7268, 'spell_custom_arcane_thunder_seer_missile'), (226322, 'spell_custom_arcane_thunder_seer_missile'),
            (5143, 'spell_custom_arcane_thunder_seer_channel'), (226321, 'spell_custom_arcane_thunder_seer_channel'),
        })

    def test_the_buffs_stack_and_hold_their_numbers(self):
        for spell_id, stacks, duration_s, pct in (
                (P.SPELL_ARCANE_THUNDER, 5, 15, 10), (P.SPELL_THUNDER_SEER, 3, 20, 15)):
            spell = self.spells[spell_id]
            raw = spell["raw_overrides"]
            self.assertEqual(raw["CumulativeAura"], stacks, spell_id)
            self.assertEqual(spell["_spell"].duration_ms, duration_s * 1000, spell_id)
            (effect,) = spell["_spell"].effects
            self.assertEqual((effect.apply_aura, effect.base_points + 1), (AURA_DUMMY, pct), spell_id)
            # No class mask: the bonus and the cut are C++ by OriginalOf, so no modifier can leak into another spell.
            self.assertEqual(raw.get("SpellClassSet", 0), 0, spell_id)
            self.assertTrue(raw["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS, spell_id)
            self.assertTrue(self.attrs[spell_id] & ATTR0_CU_AURA_CANNOT_BE_SAVED, spell_id)
            self.assertIn('$s1%', raw["AuraDescription_Lang_enUS"], spell_id)

    def test_the_spend_row_is_every_finished_cast(self):
        self.assertEqual(set(self.procs), {P.SPELL_ARCANE_THUNDER})
        row = self.procs[P.SPELL_ARCANE_THUNDER]
        # Family 0, no class bits, not triggered: the script keeps Lightning Bolt and Chain Lightning by OriginalOf.
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"], row["SchoolMask"]), (0, 0, 0, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellPhaseMask"], row["HitMask"], row["AttributesMask"]),
                         (0x10000, 1, 3, 0))

    def test_the_header_numbers_match(self):
        self.assertEqual(header_value("FULL_CHANNEL_PCT"), 100)

    def test_no_spell_uses_the_ice_lance_icon(self):
        for spell_id, spell in self.spells.items():
            self.assertNotEqual(spell["spell_icon_id"], ICON_ICE_LANCE_TRIPLE, spell_id)

    def test_texts_fit(self):
        for spell_id, spell in self.spells.items():
            self.assertLessEqual(len(spell["raw_overrides"]["AuraDescription_Lang_enUS"]), TEXT_LIMIT, spell_id)
        self.assertNotIn('colour', ' '.join(c.text for c in P.ENCHANTS[0].clauses).lower())

    def test_lints(self):
        built = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(built), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(built), [])
        self.assertEqual(lint.check_custom_equipped_item_class(built), [])
        self.assertEqual(lint.check_potency_defense_type(built, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_clauses(self):
        (enchant,) = P.ENCHANTS
        thunder, seer = enchant.clauses
        missiles = T.any_of(5143, T.enchant_on(7))  # 7: Disciple of Arugal (Shadow Missiles)
        # The key ability first in each, then what the clause itself needs.
        self.assertEqual(thunder.requires, T.all_of(missiles, T.any_of(403, 421)))
        self.assertEqual(seer.requires, T.all_of(missiles, 403))
        self.assertEqual((thunder.aura, seer.aura), (0, 0))
        self.assertEqual(P.ADDED_SPELLS, ())


if __name__ == "__main__":
    unittest.main()
