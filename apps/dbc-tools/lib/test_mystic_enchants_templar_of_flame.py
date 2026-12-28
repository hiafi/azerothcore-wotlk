"""
Classless enchants W6, Templar of Flame: the spells `source/world/mystic_enchants_templar_of_flame.py` declares and the
definition `lib/mystic_enchants_w6/templar_of_flame.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w6 import templar_of_flame as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_templar_of_flame.py"
FIRST, LAST = 227350, 227369
CORE = TOOL_ROOT.parents[1]
FERVOR = {   # the seventh seal type (W6 WP1): id -> (family, d0, d1, d2)
    227351: (10, 0x8000000, 0x20000000, 0),   # Seal of Fervor: Seal of Righteousness 21084's bits
    227352: (10, 0, 0, 0x200),                # passive (P)
    227353: (10, 0, 0, 0x200),                # passive, ability form (P)
    227354: (0, 0, 0, 0),                     # Primed: Fervor
    227355: (10, 0x800000, 0, 0),             # unleash (U)
    227356: (10, 0x800000, 0, 0),             # Deliverance unleash (U)
    227357: (10, 0x800000, 0, 0),             # burn (U)
    227358: (10, 0, 0, 0x200),                # Blade of Justice echo (P)
}
# The six stock entries of each seal table in PaladinMechanics.cpp, in SealType order, then Fervor's.
SEAL_TABLES = {
    "SEAL_SPELLS": "SPELL_SEAL_OF_{}", "PRIMED_SPELLS": "SPELL_PRIMED_{}", "UNLEASH_SPELLS": "SPELL_UNLEASH_{}",
    "UNLEASH_AOE_SPELLS": "SPELL_UNLEASH_{}_AOE", "PASSIVE_SPELLS": "SPELL_SEAL_OF_{}_HIT",
    "PASSIVE_NORMALIZED_SPELLS": "SPELL_SEAL_OF_{}_HIT_NORMALIZED",
}
FERVOR_ENTRY = {
    "SEAL_SPELLS": "SPELL_SEAL_OF_FERVOR", "PRIMED_SPELLS": "SPELL_PRIMED_FERVOR",
    "UNLEASH_SPELLS": "SPELL_UNLEASH_FERVOR", "UNLEASH_AOE_SPELLS": "SPELL_UNLEASH_FERVOR_AOE",
    "PASSIVE_SPELLS": "SPELL_SEAL_OF_FERVOR_HIT", "PASSIVE_NORMALIZED_SPELLS": "SPELL_SEAL_OF_FERVOR_HIT_NORMALIZED",
}
STOCK_SEALS = ("RIGHTEOUSNESS", "COMMAND", "VENGEANCE", "JUSTICE", "LIGHT", "WISDOM")


class TemplarOfFlameTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (65, FIRST, 79263))
        self.assertEqual(P.SPELL_TEMPLAR_OF_FLAME_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)


    def test_the_fervor_rows_carry_their_seal_bits(self):
        for spell_id, (family, d0, d1, d2) in FERVOR.items():
            raw = self.spells[spell_id]["raw_overrides"]
            self.assertEqual(int(raw.get("SpellClassSet", 0)), family, spell_id)
            self.assertEqual(tuple(int(raw.get(f"SpellClassMask_{n}", 0)) for n in (1, 2, 3)), (d0, d1, d2),
                             spell_id)

    def test_the_fervor_rows_name_their_scripts(self):
        names = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertIn((227351, "spell_pal_seal_aura"), names)
        self.assertIn((227354, "spell_pal_primed_aura"), names)
        self.assertIn((227355, "spell_pal_seal_unleash"), names)
        self.assertIn((227356, "spell_pal_seal_unleash"), names)

    def test_the_seal_procs_like_the_stock_seals_and_primed_is_one_at_a_time(self):
        (row,) = [r for r in self.reg.spell_procs if int(r["SpellId"]) == 227351]
        self.assertEqual(int(row["ProcFlags"]), 0x10014)
        self.assertEqual(int(row["SpellPhaseMask"]), 2)
        self.assertIn({"id": 1211, "spell_id": 227354}, [{"id": g["id"], "spell_id": g["spell_id"]}
                                                          for g in self.reg.spell_groups])

    def test_the_seal_tables_keep_the_six_stock_seals_and_add_fervor(self):
        # Classic: the six stock entries are unchanged and first; Fervor is the seventh (SealType::Fervor = 6).
        text = (CORE / "src/server/game/Entities/Unit/PaladinMechanics.cpp").read_text(encoding="utf-8")
        for table, pattern in SEAL_TABLES.items():
            body = re.search(rf"{table} =\s*\{{([^}}]*)\}}", text)
            self.assertIsNotNone(body, table)
            names = re.findall(r"(?:PaladinData|MysticEnchants::TemplarOfFlame)::(\w+)", body.group(1))
            self.assertEqual(names, [pattern.format(seal) for seal in STOCK_SEALS] + [FERVOR_ENTRY[table]], table)
        header = (CORE / "src/server/game/Entities/Unit/PaladinMechanics.h").read_text(encoding="utf-8")
        self.assertRegex(header, r"Righteousness = 0, Command, Vengeance, Justice, Light, Wisdom, Fervor, Count")

    def test_the_seal_is_out_of_cooldown_haste(self):
        player = (CORE / "src/server/game/Entities/Player/Player.cpp").read_text(encoding="utf-8")
        deny = re.search(r"CUSTOM_COOLDOWN_HASTE_DENY_LIST =\s*\{([^}]*)\}", player)
        self.assertIn(227351, [int(v) for v in re.findall(r"\d+", deny.group(1))])


if __name__ == "__main__":
    unittest.main()
