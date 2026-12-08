"""
Dire Maul build WP-D13, Guard Slip'kik: source/npcs/dire_maul/guard_slipkik.py against its C++
(modules/mod-dungeon-bosses src/DireMaul/SlipkikLogic.h, boss_guard_slipkik_rework.cpp, slipkik_court_move.cpp) and
its SQL rev.

Checks:
  - the spells sit in Slip'kik's slice (218140-218165 of 218140-218199) and SlipkikLogic.h names the same ids; the
    stock Shield Charge 15749, Shield Bash 11972, Strike 15580, Frenzy 8269, Ice Lock 22856 and his gossip buff 22820
    are never declared;
  - the bars (Yank 1.5 s, Gotcha 3 s) are not kickable and match the header; the disarm is the header's 3 s, broken by
    moving, and triggers its marker; the registry hits are resolve copies; the script hits take the script's exact
    amount; the root is the header's 6 s Magic root; Trap Parts stacks to the header's ceiling; the Frenzy numbers
    match the header; the looks carry WP-V's GS_ ids;
  - the boss's binding: boss_guard_slipkik_rework, SmartAI off, immunity set -251, 160,000 on the base row; the
    Burning Patch stalker 301705;
  - the SQL rev drops his fifteen SmartAI rows, turns the Broken Trap's three rows into its set data alone, writes
    text groups 2-9 (stock 0 and 1 kept) and Knot's 1-3, and the three trap objects as the kit's job objects.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_slipkik.py
"""

from __future__ import annotations

import math
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = MODULE_DIR / "SlipkikLogic.h"
SCRIPT = MODULE_DIR / "boss_guard_slipkik_rework.cpp"
COURT = MODULE_DIR / "slipkik_court_move.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_guard_slipkik_dire_maul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(218140, 218200)
(THROW_LOOK, ICE_HIT, ICE_ROOT, FIRE_HIT, PATCH_HIT, PATCH_LOOK, SPRING_HIT, ICE_SCRIPT, FIRE_SCRIPT, SPRING_SCRIPT,
 CHARGE_MARK, CHARGE_HIT, CHARGE_LOOK, YANK_CAST, YANK_HIT, GOTCHA_CAST, GOTCHA_HIT, TRAP_PARTS, DISARM, DISARMED,
 CAUGHT, FRENZY, FRENZY_HEROIC, COURT_TRAP_HIT, COURT_SPRUNG_HIT, COURT_WIRE_HIT) = range(218140, 218166)
SLIPKIK = 14323
BURNING_PATCH = 301705
BASE_HP = 2961
IMMUNITY = -251

AURA_DUMMY, AURA_ROOT, AURA_DAMAGE_DONE, AURA_MELEE_HASTE = 4, 26, 79, 138
EFFECT_SCHOOL_DAMAGE, EFFECT_TRIGGER_SPELL = 2, 64
RESOLVE = "spell_boss_mechanics_resolve"
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
MECHANIC_ROOT = 7


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the wing builds in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "guard_slipkik.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
        return _load_package(package)


def _load_package(package: Path):
    t = id_blocks
    return registry.load_class_package(
        package, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
        shapeshift_index={}, existing_creature_rows=t._AnyRows(),
        creature_columns=t.spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=t.spell_tables.CREATURE_TEMPLATE_DEFAULTS,
        live_data=t.spell_tables.dsl_live_data(
            {}, t.spell_tables.load_live_item_template_rows,
            lambda: t.state.load_existing_rows(t.dbcfmt.SKILLLINEABILITY),
            lambda: t.state.load_stock_rows(t.dbcfmt.CHRCLASSES),
            lambda: t.state.load_stock_rows(t.dbcfmt.SKILLLINEABILITY),
        ),
    )


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _header_nh(name: str) -> tuple[float, float]:
    match = re.search(rf"\b{name}\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


class SlipkikDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == SLIPKIK]
        cls.creatures = {int(e["entry"]) for e in reg.creature_templates}
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(THROW_LOOK, COURT_WIRE_HIT + 1)))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellsSlipkik\.first \+ (\d+)", _header())}
        self.assertEqual({THROW_LOOK + n for n in header_ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for stock in (15749, 11972, 15580, 8269, 22856, 22820):
            self.assertNotIn(stock, self.all_spell_ids)

    def test_bars(self):
        self.assertEqual(self.spells[YANK_CAST]["cast_time_ms"], int(_header_number("kYankMarkMs")))
        self.assertEqual(self.spells[GOTCHA_CAST]["cast_time_ms"], int(_header_number("kGotchaCastMs")))
        for bar in (YANK_CAST, GOTCHA_CAST):
            self.assertEqual(_raw(self.spells[bar], "InterruptFlags"), 0, bar)
            self.assertEqual(_raw(self.spells[bar], "PreventionType"), 0, bar)
            self.assertGreaterEqual(self.spells[bar]["cast_time_ms"], 1500)    # the 1.5 s floor
        disarm = self.spells[DISARM]
        self.assertEqual(disarm["cast_time_ms"], int(_header_number("kDisarmMs")))
        self.assertEqual(_raw(disarm, "InterruptFlags"), 15)                   # moving breaks it
        self.assertEqual(disarm["effect1"]["type"], EFFECT_TRIGGER_SPELL)
        self.assertEqual(disarm["effect1"]["trigger_spell"], DISARMED)
        self.assertEqual(self.spells[DISARMED]["effect1"]["apply_aura"], AURA_DUMMY)

    def test_hits(self):
        for resolve in (ICE_HIT, FIRE_HIT, PATCH_HIT, SPRING_HIT, CHARGE_HIT, GOTCHA_HIT, COURT_TRAP_HIT,
                        COURT_SPRUNG_HIT):
            self.assertIn((resolve, RESOLVE), self.scripts, resolve)
        for scripted in (ICE_SCRIPT, FIRE_SCRIPT, SPRING_SCRIPT, YANK_HIT, COURT_WIRE_HIT):
            hit = self.spells[scripted]
            self.assertEqual(hit["effect1"]["type"], EFFECT_SCHOOL_DAMAGE, scripted)
            self.assertEqual(hit["effect1"]["base_points"], 0, scripted)
            self.assertTrue(_raw(hit, "AttributesEx3") & 0x20000000, scripted)  # ignores his modifiers (rule 2)
            self.assertNotIn((scripted, RESOLVE), self.scripts)

    def test_auras(self):
        root = self.spells[ICE_ROOT]
        self.assertEqual(root["effect1"]["apply_aura"], AURA_ROOT)
        self.assertEqual(root["dispel"], 1)                                     # Magic: the dispel list
        self.assertEqual(int(root["mechanic"]), MECHANIC_ROOT)
        self.assertEqual(root["duration_ms"], int(_header_number("kRootMs")))
        self.assertTrue(_raw(root, "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP)
        parts = self.spells[TRAP_PARTS]
        self.assertEqual(parts["dispel"], 0)
        self.assertEqual(_raw(parts, "CumulativeAura"), int(_header_number("kPartsCeiling")))
        self.assertEqual(parts["duration_ms"], -1)
        mark = self.spells[CHARGE_MARK]
        self.assertEqual(mark["dispel"], 0)
        self.assertEqual(mark["duration_ms"], int(_header_number("kChargeMarkMs")))
        self.assertEqual(self.spells[CAUGHT]["duration_ms"], int(_header_number("kCaughtMs")))
        self.assertEqual(self.spells[PATCH_LOOK]["duration_ms"], int(_header_number("kFirePatchMs")))
        haste = _header_nh("kFrenzyHastePct")
        damage = _header_nh("kFrenzyDamagePct")
        for spell_id, k in ((FRENZY, 0), (FRENZY_HEROIC, 1)):
            frenzy = self.spells[spell_id]
            self.assertEqual(frenzy["effect1"]["apply_aura"], AURA_MELEE_HASTE)
            self.assertEqual(frenzy["effect1"]["base_points"] + 1, int(haste[k]))
            self.assertEqual(frenzy["effect2"]["apply_aura"], AURA_DAMAGE_DONE)
            self.assertEqual(frenzy["effect2"]["base_points"] + 1, int(damage[k]))
            self.assertEqual(frenzy["duration_ms"], -1)

    def test_looks(self):
        looks = {
            ICE_ROOT: "GS_ICE", PATCH_LOOK: "GS_FIRE_PATCH", CHARGE_LOOK: "GS_CHARGE", YANK_CAST: "GS_YANK",
            GOTCHA_HIT: "GS_GOTCHA", TRAP_PARTS: "GS_PARTS", DISARM: "GS_DISARM", CAUGHT: "GS_CAUGHT",
            FRENZY: "GS_FRENZY", FRENZY_HEROIC: "GS_FRENZY",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)

    def test_template(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_guard_slipkik_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), IMMUNITY)
        self.assertNotIn("DamageModifier", cols)                         # the stock 7
        n, _ = _header_nh("kBossHealth")
        self.assertEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), int(n))
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_guard_slipkik_rework", self.cpp)
        self.assertIn(BURNING_PATCH, self.creatures)
        self.assertIn(f"NPC_FIRE_PATCH = {BURNING_PATCH}", _header())

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 14323 AND `source_type` = 0 AND `id` "
                      "BETWEEN 0 AND 14;", sql)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 179485 AND `source_type` = 1 AND `id` "
                      "BETWEEN 0 AND 2;", sql)
        broken = re.findall(r"^\(179485, 1, (\d+), 0, 20, 0, 100, 0, 1193, 0, 0, 0, 0, 0, (\d+), 1, 1, 0, 0, 0, 0, "
                            r"19, 14323, 200,", sql, re.M)
        self.assertEqual(broken, [("0", "45")])                         # one row: set data 1 1 on him, nothing else
        self.assertNotIn("179512, 300", sql)                            # no Fixed Trap summon on the turn-in
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 14323 AND `GroupID` BETWEEN 2 AND 9;", sql)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 14338 AND `GroupID` BETWEEN 1 AND 3;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        self.assertEqual({int(e) for e, _, _, _ in lines}, {SLIPKIK, 14338})
        his = {int(g): int(t) for e, g, _, t in lines if int(e) == SLIPKIK}
        self.assertEqual(his, {2: 14, 3: 14, 4: 14, 5: 14, 6: 14, 7: 14, 8: 14, 9: 12})
        knot = {int(g): int(t) for e, g, _, t in lines if int(e) == 14338}
        self.assertEqual(knot, {1: 14, 2: 14, 3: 14})
        for name, group in (("EMOTE_FRENZY", 0), ("SAY_DOH", 1), ("YELL_AGGRO", 2), ("YELL_TRAP", 3),
                            ("YELL_YANK", 4), ("YELL_GOTCHA", 5), ("YELL_SMASH", 6), ("YELL_YIELD", 7),
                            ("YELL_DEATH", 8), ("SAY_KNOW_STEP", 9), ("KNOT_YELL_PULL", 1), ("KNOT_YELL_PARTS", 2),
                            ("KNOT_YELL_DONE", 3)):
            match = re.search(rf"\b{name}\s*=\s*(\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(int(match.group(1)), group)
        traps = re.findall(r"^\((30151[789]), 10, (\d+), '[^']+', '', '', '', \d+,[\s\S]*?'go_dm_dwell_object', 0\)",
                           sql, re.M)
        self.assertEqual(traps, [("301517", str(_visual("GODI_TRAP_ICE"))),
                                 ("301518", str(_visual("GODI_TRAP_FIRE"))),
                                 ("301519", str(_visual("GODI_TRAP_SPRING")))])
        for entry in (301517, 301518, 301519):
            self.assertIn(f"({entry}, 0, 16, 0, 0, 0, 0, 0, 0)", sql)


class SlipkikCourtTest(unittest.TestCase):
    def test_court_move_numbers(self):
        court = COURT.read_text(encoding="utf-8")
        self.assertIn("RegisterHenchmanMove(DireMaulHenchmen::MOVE_SLIPKIK_WEB", court)
        self.assertIn("spec.anchorEntry = 0;", court)                   # ruling 105: no bots on the disarm
        self.assertEqual(int(_header_number("kBeatMs")), 2500)
        self.assertEqual(int(_header_number("kTrapPct")), 90)
        self.assertEqual(int(_header_number("kSprungRadiusYd")), 8)


if __name__ == "__main__":
    unittest.main()
