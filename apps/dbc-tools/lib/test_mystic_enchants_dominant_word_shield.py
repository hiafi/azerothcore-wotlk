"""
Classless enchants W8, Dominant Word: Shield: the spells `source/world/mystic_enchants_dominant_word_shield.py`
declares and the definition `lib/mystic_enchants_w8/dominant_word_shield.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w8 import dominant_word_shield as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_dominant_word_shield.py"
FIRST, LAST = 227900, 227919
REPO_ROOT = TOOL_ROOT.parent.parent
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantDominantWordShield.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_dominant_word_shield.cpp"
PRIEST_SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Spells" / "spell_priest.cpp"
AURA_DUMMY = 4


class DominantWordShieldTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (85, FIRST, 79298))
        self.assertEqual(P.SPELL_DOMINANT_WORD_SHIELD_AURA, FIRST)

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
        names = {name for _, name in self.scripts}
        script = SCRIPT.read_text()
        for name in names:
            self.assertIn(name, script)

    def test_the_numbers(self):
        self.assertEqual(sorted(self.spells), [FIRST])
        aura = self.spells[FIRST]
        effects = [aura[f"effect{i}"] for i in (1, 2, 3)]
        self.assertEqual([e["apply_aura"] for e in effects], [AURA_DUMMY] * 3)
        self.assertEqual([e["base_points"] + e["die_sides"] for e in effects], [250, 75, 200])
        header = HEADER.read_text()
        self.assertIn(f"SHIELD_DURATION_MS = {P.DURATION_S * 1000};", header)
        self.assertIn(f"COOLDOWN_CUT_MS = {P.COOLDOWN_CUT_S * 1000};", header)

    def test_no_proc_and_no_modifier(self):
        self.assertEqual(self.reg.spell_procs, [])
        self.assertFalse(self.spells[FIRST]["raw_overrides"].get("SpellClassSet"))

    def test_the_scripts(self):
        self.assertEqual(self.scripts, {(17, "spell_custom_dominant_word_shield")})

    def test_the_lines_in_the_stock_script(self):
        text = PRIEST_SCRIPT.read_text()
        self.assertEqual(text.count("MysticEnchants::DominantWordShield::Absorb("), 2)
        self.assertEqual(text.count("MysticEnchants::DominantWordShield::RaptureMana("), 2)
        # The absorb is raised after the Mastery step of Improved Power Word: Shield.
        step = text.index("AddPct(amount, player->GetMasteryPercentage());")
        self.assertLess(step, text.index("DominantWordShield::Absorb(caster, GetUnitOwner(), GetId(), amount)"))

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([c.requires for c in enchant.clauses], [T.all_of(17), T.all_of(47535, 17)])
        self.assertEqual([c.aura for c in enchant.clauses], [0, 0])
        self.assertEqual(P.ADDED_SPELLS, ())


if __name__ == "__main__":
    unittest.main()
