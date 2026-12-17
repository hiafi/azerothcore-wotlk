"""
Class Advancement UI H4 enchants (Evoker pilot): the spells `source/world/mystic_enchants.py` declares, the one table
`lib/mystic_enchants_data.py`, its copies (the items.csv row, the writer's world SQL and client Lua) and the ids the core
names (`MysticEnchants.h`, the scroll's script binding in `custom_mystic_enchants.cpp`).
"""

from __future__ import annotations

import csv
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

import write_mystic_enchants as W  # noqa: E402
from lib import mystic_enchants_data as M  # noqa: E402
from lib import scope, source  # noqa: E402
from lib.dsl import registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "MysticEnchants.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_mystic_enchants.cpp"

APPLY_AURA = 6
SCRIPT_EFFECT = 77
AURA_DUMMY = 4
AURA_HASTE_ALL = 193
AURA_MOD_CRIT_PCT = 290
ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000


class MysticEnchantSpellsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in reg.spells}
        cls.scripts = [(row["spell_id"], row["ScriptName"]) for row in reg.spell_script_names]
        cls.custom_attrs = reg.custom_attrs

    def test_every_spell_is_inside_the_reservation(self):
        block = IDS["reservations"]["mystic_enchants"]["spell"]
        self.assertEqual(sorted(self.spells), [M.SPELL_EVOKER_AURA, M.SPELL_EVOKER_CRIT, M.SPELL_EVOKER_HASTE,
                                               M.SPELL_MYSTIC_SCROLL])
        for spell_id in self.spells:
            self.assertTrue(block["start"] <= spell_id <= block["end"], spell_id)

    def test_the_enchant_aura_is_a_hidden_unsaved_passive_holding_the_bonus(self):
        aura = self.spells[M.SPELL_EVOKER_AURA]
        self.assertTrue(aura["attributes"] & ATTR0_PASSIVE)
        effect = aura["effect1"]
        self.assertEqual((effect["type"], effect["apply_aura"]), (APPLY_AURA, AURA_DUMMY))
        self.assertEqual(effect["base_points"] + effect["die_sides"], M.EVOKER_PROC_BONUS_PCT)  # read as EFFECT_0
        self.assertIsNone(aura["effect2"])
        attrs = [row for row in self.custom_attrs if row["spell_id"] == M.SPELL_EVOKER_AURA]
        self.assertEqual(len(attrs), 1)
        self.assertTrue(attrs[0]["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED)

    def test_the_buffs_are_visible_stacks(self):
        for spell_id, aura_type in ((M.SPELL_EVOKER_CRIT, AURA_MOD_CRIT_PCT), (M.SPELL_EVOKER_HASTE, AURA_HASTE_ALL)):
            buff = self.spells[spell_id]
            self.assertFalse(buff["attributes"] & ATTR0_PASSIVE, spell_id)  # a passive aura is never sent
            effect = buff["effect1"]
            self.assertEqual((effect["type"], effect["apply_aura"]), (APPLY_AURA, aura_type))
            self.assertEqual(effect["base_points"] + effect["die_sides"], M.EVOKER_STACK_PCT)
            self.assertEqual(buff["duration_ms"], M.EVOKER_STACK_DURATION_S * 1000)
            self.assertEqual(buff["raw_overrides"]["CumulativeAura"], M.EVOKER_MAX_STACKS)
            self.assertIn("$s1%", buff["raw_overrides"]["AuraDescription_Lang_enUS"])

    def test_the_scroll_use_is_a_scripted_effect_on_self(self):
        use = self.spells[M.SPELL_MYSTIC_SCROLL]
        self.assertEqual(use["effect1"]["type"], SCRIPT_EFFECT)
        self.assertEqual(use["effect1"]["implicit_target_a"], 1)
        self.assertEqual(self.scripts, [(M.SPELL_MYSTIC_SCROLL, "spell_custom_mystic_scroll")])
        self.assertIn('RegisterSpellScript(spell_custom_mystic_scroll)', SCRIPT.read_text())

    def test_the_scope_owns_the_file_and_the_reservation(self):
        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertEqual(scopes.source_scope("world/mystic_enchants.py"), "mystic_enchants")
        self.assertIn("mystic_enchants", scope.scope_reservations(scopes, IDS)["mystic_enchants"])


class MysticEnchantTableTest(unittest.TestCase):
    def test_the_table_ships(self):
        self.assertEqual(W.check(), [])

    def test_check_finds_a_missing_scroll_and_duplicates(self):
        evoker = M.ENCHANTS[0]
        self.assertTrue(W.check((evoker, evoker)))
        self.assertTrue(W.check(M.ENCHANTS, ()))

    def test_evoker_is_the_contract(self):
        (evoker,) = M.ENCHANTS
        self.assertEqual((evoker.id, evoker.name, evoker.item, evoker.aura), (1, "Evoker", 70930, 222220))
        self.assertEqual([c.requires for c in evoker.clauses],
                         [(M.MISSILE_BARRAGE, M.BRAIN_FREEZE), (M.BRAIN_FREEZE,), (M.MISSILE_BARRAGE,)])
        self.assertIn("by 25%", evoker.clauses[0].text)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()

        def constant(name: str) -> int:
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, name)
            return int(match.group(1))

        self.assertEqual(constant("ENCHANT_EVOKER"), M.ENCHANT_EVOKER)
        self.assertEqual(constant("SPELL_EVOKER_AURA"), M.SPELL_EVOKER_AURA)
        self.assertEqual(constant("SPELL_EVOKER_CRIT"), M.SPELL_EVOKER_CRIT)
        self.assertEqual(constant("SPELL_EVOKER_HASTE"), M.SPELL_EVOKER_HASTE)
        self.assertEqual(constant("SPELL_MYSTIC_SCROLL"), M.SPELL_MYSTIC_SCROLL)
        self.assertEqual(constant("SPELL_MISSILE_BARRAGE_R1"), M.MISSILE_BARRAGE)
        self.assertEqual(constant("SPELL_BRAIN_FREEZE_R1"), M.BRAIN_FREEZE)
        self.assertEqual(constant("EVOKER_CLAUSE_PROC_CHANCE"), 1)
        self.assertEqual(constant("EVOKER_CLAUSE_CRIT"), 2)
        self.assertEqual(constant("EVOKER_CLAUSE_HASTE"), 3)

    def test_the_scroll_is_in_the_item_reservation_and_items_csv(self):
        block = IDS["reservations"]["mystic_enchants"]["item"]
        with (TOOL_ROOT / "source" / "items.csv").open(newline="") as f:
            rows = {int(row["id"]): row for row in csv.DictReader(f)}
        for scroll in M.SCROLLS:
            self.assertTrue(block["start"] <= scroll["entry"] <= block["end"])
            row = rows[scroll["entry"]]
            self.assertEqual(
                (int(row["class_id"]), int(row["subclass_id"]), int(row["material"]), int(row["display_info_id"]),
                 int(row["inventory_type"]), int(row["sheathe_type"])),
                (scroll["class"], scroll["subclass"], scroll["material"], scroll["display"],
                 scroll["inventory_type"], scroll["sheath"]))
            self.assertEqual((scroll["quality"], scroll["bonding"], scroll["spell"]), (4, 1, M.SPELL_MYSTIC_SCROLL))
            self.assertGreater(scroll["sell_price"], 0)

    def test_the_world_sql_is_current(self):
        self.assertEqual(W.SQL_PATH.read_text(encoding="utf-8"), W.render_sql())

    def test_the_sql_rows(self):
        sql = W.render_sql()
        self.assertIn("(1, 'Evoker', 70930, 222220, 3);", sql)
        for row in ("(1, 1, 44404)", "(1, 1, 44546)", "(1, 2, 44546)", "(1, 3, 44404);"):
            self.assertIn(row, sql)
        self.assertIn("(70930, 0, 4, -1, 'Mystic Scroll: Evoker', 3331, 4,", sql)
        self.assertTrue(all(len(line) <= 120 for line in sql.splitlines()))

    def test_the_lua(self):
        lua = W.render_lua()
        self.assertIn("MYSTIC_ENCHANTS = {", lua)
        self.assertIn("    [1] = {", lua)
        self.assertIn('name = "Evoker",', lua)
        self.assertIn("item = 70930,", lua)
        self.assertIn('icon = "Interface\\\\Icons\\\\Ability_Mage_MissileBarrage",', lua)
        self.assertIn("requires = { { 44404, 44546 }, { 44546 }, { 44404 } },", lua)
        self.assertEqual(W.lua_string('a"b\\c'), '"a\\"b\\\\c"')


if __name__ == "__main__":
    unittest.main()
