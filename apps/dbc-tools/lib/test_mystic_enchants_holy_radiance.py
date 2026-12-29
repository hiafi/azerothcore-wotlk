"""
Classless enchants W8, Holy Radiance: the spells `source/world/mystic_enchants_holy_radiance.py` declares and the
definition `lib/mystic_enchants_w8/holy_radiance.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w8 import holy_radiance as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_holy_radiance.py"
FIRST, LAST = 227880, 227899
REPO_ROOT = TOOL_ROOT.parent.parent
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantHolyRadiance.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_holy_radiance.cpp"
AURA_DUMMY, AURA_ADD_PCT_MODIFIER = 4, 108
SPELLMOD_COST = 14


def value(effect: dict) -> int:
    return effect["base_points"] + effect["die_sides"]


class HolyRadianceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (84, FIRST, 79297))
        self.assertEqual(P.SPELL_HOLY_RADIANCE_AURA, FIRST)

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

    def test_the_header_ids(self):
        header = HEADER.read_text()
        for name, spell in (("SPELL_HOLY_RADIANCE_AURA", 227880), ("SPELL_HOLY_RADIANCE_HEAL", 227881),
                            ("SPELL_HOLY_RADIANCE_COST", 227882)):
            self.assertEqual(getattr(P, name), spell)
            self.assertRegex(header, rf"{name}\s*= {spell},")
        self.assertEqual(sorted(self.spells), [227880, 227881, 227882])

    def test_the_numbers(self):
        aura = self.spells[P.SPELL_HOLY_RADIANCE_AURA]
        self.assertEqual([(aura[e]["apply_aura"], value(aura[e])) for e in ("effect1", "effect2")],
                         [(AURA_DUMMY, 15), (AURA_DUMMY, 10)])
        self.assertIsNone(aura["effect3"])
        self.assertFalse(aura["raw_overrides"].get("SpellClassSet"))

    def test_the_proc_row(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SchoolMask"], row["ProcFlags"], row["SpellTypeMask"],
                          row["SpellPhaseMask"], row["AttributesMask"], row["Chance"], row["Cooldown"]),
                         (227880, 2, 0x4000, 2, 2, 2, 100.0, 0))
        self.assertEqual([row[k] for k in ("SpellFamilyName", "SpellFamilyMask0", "SpellFamilyMask1",
                                           "SpellFamilyMask2")], [0, 0, 0, 0])

    def test_the_cost_cut_reaches_renew_only(self):
        cost = self.spells[P.SPELL_HOLY_RADIANCE_COST]
        effect = cost["effect1"]
        self.assertEqual((effect["apply_aura"], effect["misc_value"], value(effect)),
                         (AURA_ADD_PCT_MODIFIER, SPELLMOD_COST, -30))
        raw = cost["raw_overrides"]
        self.assertEqual(raw["SpellClassSet"], 6)
        self.assertEqual({k: v for k, v in raw.items() if k.startswith("EffectSpellClassMask") and v},
                         {"EffectSpellClassMaskA_1": 0x40})

    def test_the_scripts(self):
        self.assertEqual(self.scripts, {(227880, "spell_custom_holy_radiance"),
                                        (139, "spell_custom_holy_radiance_renew")})

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([c.requires for c in enchant.clauses],
                         [T.all_of(139, T.any_of(2060, 2061)), T.all_of(139), T.all_of(47540, 139)])
        self.assertEqual([c.aura for c in enchant.clauses], [0, P.SPELL_HOLY_RADIANCE_COST, 0])
        self.assertEqual(P.ADDED_SPELLS, ())


if __name__ == "__main__":
    unittest.main()
