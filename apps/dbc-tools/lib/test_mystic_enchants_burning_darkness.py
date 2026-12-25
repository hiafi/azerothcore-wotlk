"""
Classless enchants W1, Burning Darkness: the spells `source/world/mystic_enchants_burning_darkness.py` declares and the
definition `lib/mystic_enchants_w1/burning_darkness.py`. The rules every enchant keeps are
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
from lib.mystic_enchants_w1 import burning_darkness as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_burning_darkness.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantBurningDarkness.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_burning_darkness.cpp"
CONFLAGRATE_SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Spells" / "spell_warlock_destruction.cpp"
FIRST, LAST = 226560, 226579

ADD_FLAT_MODIFIER, AURA_DUMMY = 107, 4
SPELLMOD_DURATION = 1
FAMILY_WARLOCK = 5
PROC_FLAG_DONE_PERIODIC = 0x40000
PROC_HIT_CRITICAL = 0x2


class BurningDarknessTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (19, FIRST, 79217))
        self.assertEqual(P.SPELL_BURNING_DARKNESS_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 4)))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_shadowflame_modifier_reaches_only_its_damage_over_time(self):
        spell_id = P.SPELL_BURNING_DARKNESS_SHADOWFLAME
        effect = self.spells[spell_id]["effect1"]
        self.assertEqual((effect["apply_aura"], effect["misc_value"], effect["base_points"] + 1),
                         (ADD_FLAT_MODIFIER, SPELLMOD_DURATION, 6000))
        self.assertEqual(self.raw(spell_id, "SpellClassSet"), FAMILY_WARLOCK)
        # effect 1's third class word: 47960 (and the unused 61291), not the cast 47897 (second word 0x10000)
        masks = {f"EffectSpellClassMask{slot}_{word}": self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}")
                 for slot in "ABC" for word in "123"}
        self.assertEqual({k: v for k, v in masks.items() if v}, {"EffectSpellClassMaskA_3": 0x2})

    def test_only_the_enchant_aura_procs(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SpellFamilyName"], row["ProcFlags"], row["HitMask"]),
                         (FIRST, 0, PROC_FLAG_DONE_PERIODIC, PROC_HIT_CRITICAL))
        for spell_id in self.spells:
            if spell_id != FIRST:
                self.assertFalse(self.raw(spell_id, "ProcTypeMask"), spell_id)

    def test_the_stacks(self):
        for spell_id in (P.SPELL_BURNING_DARKNESS_SHADOWBURN, P.SPELL_BURNING_DARKNESS_CONFLAGRATE):
            buff = self.spells[spell_id]
            self.assertFalse(buff["attributes"] & kit.ATTR0_PASSIVE, spell_id)
            self.assertEqual((buff["effect1"]["apply_aura"], buff["effect1"]["base_points"] + 1),
                             (AURA_DUMMY, P.STACK_PCT))
            self.assertEqual((buff["duration_ms"], self.raw(spell_id, "CumulativeAura")), (15000, 5))
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0)
        unsaved = {r["spell_id"] for r in self.reg.custom_attrs if r["attributes"] & kit.ATTR0_CU_AURA_CANNOT_BE_SAVED}
        self.assertEqual(unsaved, set(self.spells))

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (FIRST, "spell_enchant_burning_darkness_aura"),
            (P.SHADOW_BOLT, "spell_enchant_burning_darkness_shadow_bolt"),
            (P.SHADOWBURN, "spell_enchant_burning_darkness_shadowburn")})
        script = SCRIPT.read_text()
        for _, name in self.scripts:
            self.assertIn(f"RegisterSpellScript({name});", script)
        self.assertIn("BurningDarkness::SpendConflagrateStacks(caster)", CONFLAGRATE_SCRIPT.read_text())

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        dots = T.any_of(P.CORRUPTION, P.UNSTABLE_AFFLICTION)
        self.assertEqual([c.requires for c in enchant.clauses], [
            T.all_of(P.SHADOWFLAME), T.all_of(P.PYROCLASM),
            T.all_of(P.PYROCLASM, T.any_of(P.SHADOW_BOLT, P.UNSTABLE_AFFLICTION)),
            T.all_of(P.SHADOWBURN, dots), T.all_of(P.CONFLAGRATE, dots)])
        self.assertEqual(enchant.clauses[0].aura, P.SPELL_BURNING_DARKNESS_SHADOWFLAME)
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertRegex(header, rf"\b{name}\s*=\s*{value},")
        for value in P.PYROCLASM_BUFFS:
            self.assertRegex(header, rf"SPELL_PYROCLASM_R\d\s*=\s*{value},")
        self.assertRegex(header, rf"PYROCLASM_EXTRA_MS = {P.PYROCLASM_EXTRA_MS};")
        self.assertRegex(header, rf"PYROCLASM_BONUS_PCT = {P.PYROCLASM_BONUS_PCT};")
        self.assertRegex(header, rf"STACK_PCT = {P.STACK_PCT};")
        self.assertRegex(header, rf"MAX_STACKS = {P.MAX_STACKS};")
        self.assertEqual(len(re.findall(r"\bCLAUSE_[A-Z_]+\s*=", header)), len(P.ENCHANTS[0].clauses))


if __name__ == "__main__":
    unittest.main()
