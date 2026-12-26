"""
Classless enchants W2, Solar Flare (Fire Mage x Balance; working name): the spells
`source/world/mystic_enchants_solar_flare.py` declares and the definition `lib/mystic_enchants_w2/solar_flare.py`. The
rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w2 import solar_flare as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_solar_flare.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantSolarFlare.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_solar_flare.cpp"
HOOK = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Unit" / "DruidMechanics.cpp"
FIRST, LAST = 226700, 226719


class SolarFlareTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (34, FIRST, 79224))
        self.assertEqual(P.SPELL_SOLAR_FLARE_AURA, FIRST)
        self.assertEqual(sorted(self.spells), [FIRST])
        self.assertEqual(P.ADDED_SPELLS, ())

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_wrath_row(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], P.SPELL_SOLAR_FLARE_AURA)
        # Wrath's druid class bit, direct magic damage, phase HIT, crits and normal hits alike
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (7, 0x1, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]),
                         (0x10000, 1, 2, 0))
        self.assertEqual((row["AttributesMask"], row["Chance"]), (0, 100))       # no triggered Wrath
        self.assertEqual(self.scripts, {(P.SPELL_SOLAR_FLARE_AURA, "spell_custom_solar_flare_wrath")})
        self.assertIn("RegisterSpellScript(spell_custom_solar_flare_wrath);", SCRIPT.read_text())
        self.assertIn("HotStreak::CountHit", SCRIPT.read_text())

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        hot_streak, solar = enchant.clauses
        self.assertEqual(hot_streak.requires, T.all_of(P.WRATH, P.HOT_STREAK))
        self.assertEqual(solar.requires, T.all_of(P.ECLIPSE))   # the talent alone: Earth Shock enters Solar too
        self.assertIn("clears Heating Up", hot_streak.text)     # the talent's rule, said
        for clause in enchant.clauses:
            self.assertNotIn("Requires", clause.text)

    def test_the_header_agrees(self):
        text = HEADER.read_text()
        self.assertRegex(text, rf"\bSPELL_SOLAR_FLARE_AURA\s*=\s*{P.SPELL_SOLAR_FLARE_AURA}\b")
        self.assertRegex(text, rf"\bSPELL_WRATH\s*=\s*{P.WRATH}\b")
        self.assertRegex(text, r"\bCLAUSE_HOT_STREAK = 1;")
        self.assertRegex(text, r"\bCLAUSE_SOLAR_FIRE = 2;")

    def test_the_fire_hook_sits_above_the_eclipse_early_out(self):
        text = HOOK.read_text()
        hook = text.index("MysticEnchants::SolarFlare::ApplySolarFire(player, spellProto, doneTotalMod);")
        early_out = re.search(r"if \(!nature && !arcane\)\s*return;", text)
        self.assertIsNotNone(early_out)
        self.assertLess(hook, early_out.start())


if __name__ == "__main__":
    unittest.main()
