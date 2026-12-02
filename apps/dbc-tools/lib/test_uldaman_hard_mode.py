"""
Uldaman build WP-D9H: The Makers' Lights, source/npcs/uldaman/archaedas_hard_mode.py against the C++
(modules/mod-dungeon-bosses src/Uldaman/ArchaedasHardModeLogic.h, archaedas_hard_mode.cpp, UldamanRework.h) and the
core SQL rev rev_archaedas_hard_mode_uldaman.sql (handoff s3.5 row D9H, s3.7, rules 2, 4, 10, 16, 27, 33; s7 #9 A,
#10 A; s3.10).

Checks: the spells sit in D9H's slice and the C++ names the same ids; the wall's hit is a resolve copy that ignores
the caster's modifiers; nothing of the hard mode can be kicked or dispelled; the looks are V's hard mode picks (the
Infusion tint and ring pair) and never a WRONG one; the wall stalker is a helper on the Custodian's look with no script
(the kit summons it) and no heroic template; the package registers from its AddSC_ and the hammer takes the drill's
tags; the rev writes texts 7-10 only, in the spec's words and colors.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_hard_mode.py
"""

from __future__ import annotations

import ast
import re
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib import test_uldaman_npcs as skeleton  # noqa: E402
from source.npcs.uldaman import _visuals as visuals  # noqa: E402

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Uldaman"
LOGIC = MDB / "ArchaedasHardModeLogic.h"
SCRIPT = MDB / "archaedas_hard_mode.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_archaedas_hard_mode_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "archaedas_hard_mode.py"
HEROIC_ROLLOUT = TOOL_ROOT / "source" / "world" / "dungeons" / "uldaman.py"


def _dt_constants() -> SimpleNamespace:
    """archaedas_hard_mode.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


hm = _dt_constants()

SLICE = range(215120, 215160)
# id: (the C++ name, the spell's name)
SPELLS = {
    215120: ("SPELL_MARCHER_GLOW_HOLY", "Light of the Makers"),
    215121: ("SPELL_MARCHER_GLOW_ARCANE", "Light of the Makers"),
    215122: ("SPELL_MAKERS_RING_HOLY", "Light of the Makers"),
    215123: ("SPELL_MAKERS_RING_ARCANE", "Light of the Makers"),
    215124: ("SPELL_WALL_HIT", "Wall of Stone"),
}
LOOKS = {
    215120: visuals.AR_GLOW_HOLY,
    215121: visuals.AR_GLOW_ARCANE,
    215122: visuals.AR_RING_HOLY,
    215123: visuals.AR_RING_ARCANE,
}
RESOLVE_COPIES = {215124: 1}        # id: school mask
EFFECT_APPLY_AURA, AURA_DUMMY = 6, 4
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_IMMUNITIES = 0x20000000
NON_ATTACKABLE, NOT_SELECTABLE = 0x2, 0x02000000
WALL_STALKER = 301256
# s3.10: never wired (Consecration, Rune of Power, Hammer of Righteousness: the Ironaya family's WRONG looks)
WRONG_VISUALS = {5600, 13069, 10942, 13341, 861}


class MakersLightsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = skeleton._load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// RB-29: a cadence")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+?)\s*;", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d9h_slice(self):
        self.assertEqual(sorted(self.spells), sorted(SPELLS))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsHardMode{ 215120, 215159 }", self.header)

    def test_the_cpp_names_the_same_ids_and_the_names_match(self):
        for spell_id, (name, label) in SPELLS.items():
            with self.subTest(spell=spell_id):
                self.assertRegex(self.logic, rf"\b{name}\s*=\s*{spell_id},")
                self.assertEqual(self.spells[spell_id]["name"], label)

    def test_the_wall_hit_is_a_resolve_copy(self):
        for spell_id, school in RESOLVE_COPIES.items():
            with self.subTest(spell=spell_id):
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                self.assertTrue(self.spells[spell_id]["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertEqual(self.spells[spell_id]["school"], school)
        self.assertEqual(self._tune("kWallHitPct"), f"{hm.WALL_HIT_PCT}.f")
        # rule 17: the wall reaches the tank by the tank row too
        self.assertIn(".Damage(Tune::kWallHitPct).TankDamage(Tune::kWallHitPct)", self.script)

    def test_nothing_kicks_or_dispels(self):
        # s7 #9 A, #10 A: no bar (the hammers fall with none, ruling 33), nothing dispellable
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
                self.assertEqual(spell["dispel"], 0)
                self.assertEqual(spell["cast_time_ms"], 0)
        self.assertIn("hammer.castSpell = 0;", self.script)
        self.assertIn("hammer.fallOverOwnerCast = true;", self.script)
        self.assertNotIn("d.interrupts", self.script)
        self.assertNotIn("d.dispels", self.script)

    def test_the_looks_are_the_hard_mode_picks(self):
        for spell_id, visual in LOOKS.items():
            with self.subTest(spell=spell_id):
                spell = self.spells[spell_id]
                self.assertEqual(spell["raw_overrides"]["SpellVisualID_1"], visual)
                self.assertEqual(spell["effect1"]["type"], EFFECT_APPLY_AURA)
                self.assertEqual(spell["effect1"]["apply_aura"], AURA_DUMMY)
                self.assertTrue(int(spell["attributes"]) & NO_IMMUNITIES)
                self.assertEqual(spell["duration_ms"], -1)
        self.assertEqual(visuals.AR_GLOW_HOLY, visuals.SV_INFUSION_GLOW_HOLY)
        self.assertEqual(visuals.AR_RING_ARCANE, visuals.SHIPPED_RING_ARCANE)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)

    # --- the creature -------------------------------------------------------------------------------------------------

    def test_the_wall_stalker(self):
        row = self.creatures[WALL_STALKER]
        self.assertEqual(row["name"], "Wall of Stone")
        self.assertEqual(int(row["unit_flags"]), NON_ATTACKABLE | NOT_SELECTABLE)
        self.assertFalse(row.get("ScriptName"), "the kit's FrontDirector summons and moves it: no script")
        self.assertEqual(int(row["minlevel"]), 60)
        self.assertEqual(self.models[WALL_STALKER]["CreatureDisplayID"], visuals.DISPLAY_CUSTODIAN)
        self.assertIn("NPC_WALL_STALKER            = 301256", self.header)
        self.assertEqual(hm.WALL_STALKER, WALL_STALKER)
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"creature": [WALL_STALKER]}), [])
        # a helper: no heroic template (WP-H's `extra=` never lists it)
        self.assertNotRegex(HEROIC_ROLLOUT.read_text(encoding="utf-8"), rf"creature\({WALL_STALKER}\b|{WALL_STALKER}:")

    # --- the C++ ------------------------------------------------------------------------------------------------------

    def test_the_package_registers_and_reads_the_flag(self):
        self.assertIn("UldamanArchaedas::RegisterArchaedasHardMode(", self.script)
        self.assertIn('UldamanTest::RegisterBoss("makers", TestCommands());', self.script)
        # the flag is S0's and D3's: read, never set (and no loot touched: the instance lights it at the verdict)
        self.assertIn("instance->GetData(DATA_HARD_MODE)", self.script)
        self.assertNotRegex(self.script, r"SetData\(\s*DATA_HARD_MODE")
        self.assertNotIn("SetHardModeLoot", self.script)
        self.assertNotIn("JustDied", self.script)
        # the drill's tags (STAGE-G2 row 11) reach the hammer through its spec
        self.assertIn("hammer.soakTag = TAG_HM_HAMMER;", self.script)
        self.assertIn("hammer.zoneTag = TAG_HM_WRONG_COLOR;", self.script)
        for name, tag in (("TAG_HM_LANE", 120), ("TAG_HM_HAMMER", 121), ("TAG_HM_WRONG_COLOR", 122),
                          ("TAG_HM_WALL", 123)):
            self.assertRegex(self.logic, rf"\b{name}\s*=\s*{tag},")

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_texts(self):
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 2748 AND `GroupID` IN (7, 8, 9, 10);",
                      self.sql)
        rows = re.findall(r"\(2748, (\d+), 0, '((?:[^'\\]|\\.)*)', (\d+),", self.sql)
        self.assertEqual([int(g) for g, _, _ in rows], [7, 8, 9, 10])
        types = {int(g): int(t) for g, _, t in rows}
        self.assertEqual({g for g, t in types.items() if t == 41}, {7, 8, 9})      # boss emotes (rule 2)
        self.assertEqual({g for g, t in types.items() if t == 14}, {10})           # the yell
        texts = {int(g): text for g, text, _ in rows}
        self.assertIn(f"|cFF{visuals.HOLY_TEXT_COLOR:06X}Holy|r", texts[8])
        self.assertIn(f"|cFF{visuals.ARCANE_TEXT_COLOR:06X}Arcane|r", texts[9])
        for name, group in (("EMOTE_RESHUFFLE", 7), ("EMOTE_HAMMER_HOLY", 8), ("EMOTE_HAMMER_ARCANE", 9),
                            ("YELL_WALL", 10)):
            self.assertRegex(self.logic, rf"\b{name}\s*=\s*{group},")
        # D9's lines and the stock lines are never written here
        for group in (0, 1, 2, 3, 4, 5, 6, 11):
            self.assertNotRegex(self.sql, rf"\(2748, {group}, ")
        self.assertNotIn("smart_scripts", self.sql)


if __name__ == "__main__":
    unittest.main()
