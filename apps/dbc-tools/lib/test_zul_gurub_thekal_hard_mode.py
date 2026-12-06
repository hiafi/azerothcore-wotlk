"""
Zul'Gurub build WP-D4H, High Priest Thekal's hard mode (Tigers): source/npcs/zul_gurub/thekal_hard_mode.py (the spells
215770-215775) and the D4H rev (the yell) against the C++ they must agree with (modules/mod-dungeon-bosses
src/ZulGurub/ThekalHardModeLogic.h and thekal_hard_mode.cpp), plus the tiger displays against WP-V's _visuals.py.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_thekal_hard_mode.py
"""

from __future__ import annotations

import ast
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_zul_gurub_kit as kit  # noqa: E402

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "ThekalHardModeLogic.h"
D4_LOGIC = MDB / "ThekalLogic.h"
SCRIPT = MDB / "thekal_hard_mode.cpp"
PACKAGE_DIR = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE_DIR / "thekal_hard_mode.py"
VISUALS = PACKAGE_DIR / "_visuals.py"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_thekal_hard_mode_zul_gurub.sql"

SLICE = range(215770, 215800)
D4H_SPELLS = range(215770, 215776)

EFFECT_SCHOOL_DAMAGE, EFFECT_HEAL, EFFECT_APPLY_AURA = 2, 10, 6
IGNORE_CASTER_MODIFIERS = 0x20000000
SCHOOL_MASK_NATURE = 8
REFFLAT = "spell_dungeon_refflat_damage"
RESOLVE = "spell_boss_mechanics_resolve"


def _constants(path: Path) -> dict[str, object]:
    tree = ast.parse(path.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return values


def _header_number(text: str, name: str) -> float:
    found = re.findall(rf"constexpr {name} = ([\d.]+)f?;", text)
    if len(found) != 1:
        raise AssertionError(f"{name}: {found}")
    return float(found[0])


class ThekalHardModeDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = kit._load()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells}
        cls.scripts = {(int(r["spell_id"]), r["ScriptName"]) for r in cls.reg.spell_script_names}
        cls.dt = _constants(DT_FILE)
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.header_spells = {name: int(value) for name, value in
                             re.findall(r"\b(SPELL_\w+)\s*=\s*(\d+),", cls.logic)}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spell_ids_agree_with_the_header(self):
        self.assertEqual(sorted(self.header_spells.values()), list(D4H_SPELLS), "215770-215775, each named once")
        for name, value in self.header_spells.items():
            with self.subTest(name=name):
                self.assertEqual(self.dt.get(name), value, "thekal_hard_mode.py names the same id")
                self.assertIn(value, self.spells, "declared")

    def test_nothing_else_in_the_slice(self):
        for spell_id in self.spells:
            if spell_id in SLICE:
                self.assertIn(spell_id, D4H_SPELLS, "215776-215799 stay spare")

    def test_bindings(self):
        rake = self.spells[215775]
        self.assertIn((215775, REFFLAT), self.scripts)
        self.assertEqual(int(rake["effect1"]["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(int(rake["effect1"]["base_points"]) + 1, self.dt["RAKE_HUNDREDTHS"])
        self.assertEqual(self.dt["RAKE_HUNDREDTHS"], round(_header_number(self.logic, "kRakePct") * 100))
        self.assertIn((215774, RESOLVE), self.scripts)
        # The Roar's amount is the script's: no percent script may overwrite it.
        self.assertNotIn((215770, REFFLAT), self.scripts)
        roar = self.spells[215770]
        self.assertEqual(int(roar["effect1"]["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual((int(roar["effect1"]["base_points"]), int(roar["effect1"]["die_sides"])), (0, 0))
        for spell_id in (215770, 215775):
            with self.subTest(spell=spell_id):
                self.assertTrue(int(self.spells[spell_id]["raw_overrides"]["AttributesEx3"]) & IGNORE_CASTER_MODIFIERS)
        # R-PRI-B M1: the Physical percents ignore armor (exact on cloth and plate, as D4's and D5-D7's).
        custom = {int(r["spell_id"]): int(r["attributes"]) for r in self.reg.custom_attrs}
        for spell_id in (215770, 215774, 215775):
            with self.subTest(spell=spell_id):
                self.assertTrue(custom.get(spell_id, 0) & 0x00008000)

    def test_lick_wounds_is_a_kick(self):
        lick = self.spells[215771]
        self.assertEqual(int(lick["effect1"]["type"]), EFFECT_HEAL)
        self.assertEqual(int(lick["cast_time_ms"]), round(_header_number(self.logic, "kLickCastMs")))
        self.assertEqual(int(lick["raw_overrides"]["InterruptFlags"]), 15)
        self.assertEqual(int(lick["raw_overrides"]["PreventionType"]), 1)
        # Rule 20: not Holy (the spirits' Prayer is the other must-kick; different casters, no shared lockout anyway).
        self.assertEqual(int(lick["school"]), SCHOOL_MASK_NATURE)
        self.assertNotEqual(int(lick["school"]), int(self.spells[215708]["school"]), "not the Prayer's Holy")
        self.assertIn("SPELL_LICK_WOUNDS", self.cpp)

    def test_tells(self):
        self.assertEqual(int(self.spells[215772]["duration_ms"]),
                         round(_header_number(self.logic, "kBloodlettingMs")) + 500)
        self.assertEqual(int(self.spells[215773]["duration_ms"]),
                         round(_header_number(self.logic, "kScentWarnMs")) + 500)
        for spell_id in (215772, 215773):
            with self.subTest(spell=spell_id):
                self.assertEqual(int(self.spells[spell_id]["dispel"]), 0)
                self.assertEqual(int(self.spells[spell_id]["effect1"]["type"]), EFFECT_APPLY_AURA)

    def test_tiger_displays_match_visuals(self):
        visuals = _constants(VISUALS)
        lorkhan = re.findall(r"kDisplayLorkhanTiger = (\d+);", self.cpp)
        zath = re.findall(r"kDisplayZathTiger = (\d+);", self.cpp)
        self.assertEqual([int(x) for x in lorkhan], [visuals["DISPLAY_LORKHAN_TIGER"]])
        self.assertEqual([int(x) for x in zath], [visuals["DISPLAY_ZATH_TIGER"]])

    def test_spirits_are_d4s(self):
        d4 = D4_LOGIC.read_text(encoding="utf-8")
        self.assertIn("NPC_SPIRIT_THEKAL       = 301435", d4)
        templates = {int(r["entry"]): r for r in self.reg.creature_templates}
        self.assertEqual(templates[301435]["ScriptName"], "npc_thekal_spirit_rework")

    def test_registered(self):
        self.assertIn("RegisterThekalHardMode(", self.cpp)
        self.assertIn("ZgTest::RegisterBoss(HM::kKey", self.cpp)
        self.assertIn('char constexpr kKey[] = "thekalhm";', self.logic)

    def test_text(self):
        text = SQL.read_text(encoding="utf-8")
        rows = re.findall(r"^\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+), 0, 100, 0, 0, 0, 0, (\d+), ", text, re.M)
        self.assertEqual(len(rows), 1)
        entry, group, line, kind, rng = rows[0]
        found = re.findall(r"\bSAY_THREE_TIGERS\s*=\s*(\d+),", self.logic)
        self.assertEqual((int(entry), int(group)), (14509, int(found[0])))
        self.assertEqual(line, "RISE, brothers! The tiger takes us all!")
        self.assertEqual((int(kind), int(rng)), (14, 3))
        self.assertIn("`GroupID` = 8;", text, "the rev deletes only its own group")


if __name__ == "__main__":
    unittest.main()
