"""
Classless enchants W3, Surging Echoes (stem echoing_light): the spells `source/world/mystic_enchants_echoing_light.py`
declares and the definition `lib/mystic_enchants_w3/echoing_light.py`. The rules every enchant keeps are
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
from lib.mystic_enchants_w3 import echoing_light as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_echoing_light.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantEchoingLight.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_echoing_light.cpp"
OVERLOAD = REPO_ROOT / "src/server/scripts/Spells/spell_shaman_elemental.cpp"
FIRST, LAST = 226840, 226859


def header_value(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", HEADER.read_text())
    assert match, name
    return int(match.group(1))


class EchoingLightTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (44, FIRST, 79231))
        self.assertEqual(P.SPELL_ECHOING_LIGHT_AURA, FIRST)

    def test_the_name_is_not_the_ret_spell(self):
        # Echoing Light is a live Retribution spell (201408); the enchant is called Surging Echoes.
        (enchant,) = P.ENCHANTS
        self.assertEqual(enchant.name, "Surging Echoes")
        self.assertEqual(self.spells[FIRST]["name"], "Surging Echoes")

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_ids_match_the_header(self):
        self.assertEqual(header_value("SPELL_ECHOING_LIGHT_AURA"), P.SPELL_ECHOING_LIGHT_AURA)
        for name, value in (("SPELL_SURGE_OF_LIGHT_R1", P.SURGE_OF_LIGHT),
                            ("SPELL_SURGE_OF_LIGHT", P.SURGE_OF_LIGHT_BUFF),
                            ("SPELL_SMITE", P.SMITE), ("SPELL_BOOMING_ECHOES_R3", P.BOOMING_ECHOES_R3),
                            ("ECHO_PER_SURGE_SMITE", P.ECHO_PER_SURGE_SMITE)):
            self.assertEqual(header_value(name), value, name)

    def test_clauses(self):
        (enchant,) = P.ENCHANTS
        surge, echo = enchant.clauses
        # Lightning Overload first (the key ability), then the talent whose chance it rolls.
        self.assertEqual(surge.requires, T.all_of(30675, 33150))
        # Smite first; Booming Echoes by its rank 3 id, so ranks 1 and 2 leave the clause off.
        self.assertEqual(echo.requires, T.all_of(585, 33150, 202535))
        self.assertEqual((surge.aura, echo.aura), (0, 0))
        self.assertEqual((header_value("CLAUSE_SURGE"), header_value("CLAUSE_ECHO")), (1, 2))

    def test_the_bindings(self):
        # The enchant aura's proc (overload copies' crits) and a second script on Smite. The overload script itself
        # no longer calls the enchant.
        self.assertEqual(self.scripts, {(FIRST, "spell_custom_echoing_light_enchant"),
                                        (P.SMITE, "spell_custom_echoing_light_smite")})
        code = SCRIPT.read_text()
        self.assertEqual(set(re.findall(r"RegisterSpellScript\((\w+)\);", code)),
                         {"spell_custom_echoing_light_enchant", "spell_custom_echoing_light_smite"})
        self.assertNotIn("EchoingLight", OVERLOAD.read_text())

    def test_the_proc_row(self):
        # Every critical harmful spell hit, triggered included (the copies are triggered); family 0, the script
        # keeps the copies (Shaman::IsOverloadCopy).
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual(row["SpellFamilyName"], 0)
        self.assertEqual(row["ProcFlags"], 0x10000)
        self.assertEqual(row["SpellPhaseMask"], 0x2)
        self.assertEqual(row["HitMask"], 0x2)
        self.assertEqual(row["AttributesMask"], 0x2)
        self.assertIn("Shaman::IsOverloadCopy(spellInfo->Id)", SCRIPT.read_text())

    def test_lints(self):
        built = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(built), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(built), [])

    def test_nothing_is_an_added_spell(self):
        self.assertEqual(P.ADDED_SPELLS, ())


if __name__ == "__main__":
    unittest.main()
