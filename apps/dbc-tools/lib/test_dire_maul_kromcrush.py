"""
Dire Maul build WP-D14, Captain Kromcrush: source/npcs/dire_maul/captain_kromcrush.py (his binding, the squad copies
301710-301715 and spells 218200-218251), data/sql/updates/pending_db_world/rev_captain_kromcrush_dire_maul.sql (his
SmartAI rows, texts and the hidden garrison) and the C++ they must agree with (modules/mod-dungeon-bosses
src/DireMaul/KromcrushLogic.h, boss_captain_kromcrush_rework.cpp and kromcrush_court_move.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_kromcrush.py
"""

from __future__ import annotations

import ast
import math
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
LOGIC = MDB / "KromcrushLogic.h"
SCRIPT = MDB / "boss_captain_kromcrush_rework.cpp"
COURT = MDB / "kromcrush_court_move.cpp"
REWORK = MDB / "DireMaulRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_captain_kromcrush_dire_maul.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "captain_kromcrush.py"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
COMMON = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "_common.py"

FIRST, LAST_OWN, COURT_FIRST, LAST = 218200, 218237, 218240, 218251
CREATURES = (("NPC_SQUAD_CAPTAIN", "SQUAD_CAPTAIN"), ("NPC_SQUAD_REAVER", "SQUAD_REAVER"),
             ("NPC_SQUAD_MASTIFF", "SQUAD_MASTIFF"), ("NPC_SQUAD_MAGE_LORD", "SQUAD_MAGE_LORD"),
             ("NPC_COURT_REAVER", "COURT_REAVER"), ("NPC_BURNING_PATCH", "BURNING_PATCH"))
TEXTS = (("SAY_SHIELDS", 5), ("SAY_CHASE", 6), ("SAY_SMASH", 7), ("SAY_STOPPED", 8), ("SAY_GOOD_ONE", 9),
         ("SAY_JUST_A_DOG", 10), ("SAY_NOT_CALLED", 11), ("SAY_NOBODY", 12), ("SAY_YIELD", 13), ("SAY_DEATH", 14),
         ("SAY_SUIT_JOKE", 15), ("SAY_COURT_AGAIN", 16), ("SAY_COURT_BACKWARDS", 17), ("SAY_COURT_STOMP", 18),
         ("SAY_COURT_CLOSE_IN", 19), ("SAY_COURT_SPLIT", 20), ("SAY_COURT_CHARGE", 21))

RESOLVE = "spell_boss_mechanics_resolve"
REFFLAT_PERIODIC = "spell_dungeon_refflat_periodic"
EFFECT_SCHOOL_DAMAGE = 2
AURA_MOD_RESISTANCE, AURA_HEALING_PCT = 22, 118
INTERRUPT_KICK = 0x08


def _constants(path: Path) -> SimpleNamespace:
    """A DT file's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(path.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


def _load():
    """The package with only this WP's file beside the shared modules (the Fengus D12 pattern)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "captain_kromcrush.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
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


def _header_value(text: str, name: str) -> str:
    match = re.search(rf"\b{name}\s*=\s*([^,;/]+?)\s*[,;]", text)
    if not match:
        raise AssertionError(f"{name} not in KromcrushLogic.h")
    return match.group(1).rstrip("f").strip()


def _header_spells(text: str) -> dict[str, int]:
    return {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z0-9_]+)\s*=\s*(2182\d\d)\b", text)}


class KromcrushTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.court = COURT.read_text(encoding="utf-8")
        cls.rework = REWORK.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.dt_text = DT_FILE.read_text(encoding="utf-8")
        cls.dt = _constants(DT_FILE)
        cls.common = _constants(COMMON)

    def test_spell_ids_match_the_header(self):
        header = _header_spells(self.logic)
        expected = list(range(FIRST, LAST_OWN + 1)) + list(range(COURT_FIRST, LAST + 1))
        self.assertEqual(sorted(header.values()), expected)
        for name, value in header.items():
            self.assertEqual(getattr(self.dt, name), value, name)
            self.assertRegex(self.dt_text, rf"\n\w+_{value} = ", f"{name} declared in captain_kromcrush.py")
        self.assertIn("kSpellCount = 50", self.logic)
        self.assertEqual(self.dt.SPELLS_USED, len(expected))

    def test_slice(self):
        lo, hi = self.common.SPELL_SLICES["kromcrush"]
        self.assertEqual((lo, hi), (218200, 218269))
        self.assertIn("kSpellsKromcrush", self.rework)
        for spell_id in map(int, re.findall(r"\n\w+_(\d{6}) = ", self.dt_text)):
            if spell_id >= 300000:
                continue    # creatures
            self.assertTrue(lo <= spell_id <= hi, spell_id)

    def test_creatures_match_the_header(self):
        lo, hi = self.common.CREATURE_RESERVATION
        for offset, (header_name, dt_name) in enumerate(CREATURES):
            entry = getattr(self.dt, dt_name)
            self.assertEqual(int(_header_value(self.logic, header_name)), entry, header_name)
            self.assertEqual(entry, 301710 + offset, dt_name)
            self.assertTrue(lo <= entry <= hi, entry)
        self.assertEqual(self.dt.KROMCRUSH, 14325)
        self.assertIn("NPC_KROMCRUSH", self.rework)

    def test_timers_match_tune(self):
        for dt_name, tune in (("ORDER_CAST_MS", "kOrderCastNormalMs"), ("ORDER_CAST_HEROIC_MS", "kOrderCastHeroicMs"),
                              ("CLEAVE_CAST_MS", "kCleaveCastMs"), ("WOUND_MS", "kWoundMs"),
                              ("TEMPER_MAX_STACKS", "kTemperMaxStacks"), ("SHIELDS_MS", "kShieldsMs"),
                              ("CHASE_MS", "kChaseMs"), ("SMASH_WIND_UP_MS", "kSmashWindUpMs"),
                              ("REND_MS", "kRendMs"), ("REND_STACK_CEILING", "kRendStackCeiling"),
                              ("SHOUT_CAST_MS", "kShoutCastMs"), ("REAVER_CLEAVE_CAST_MS", "kReaverCleaveCastMs"),
                              ("PATCH_MS", "kPatchMs"), ("STANDING_MS", "kStandingMs"),
                              ("COURT_SIGN_MS", "kCallMs")):
            self.assertEqual(int(_header_value(self.logic, tune)), getattr(self.dt, dt_name), dt_name)
        for dt_name, tune in (("TEMPER_PCT", "kTemperPct"), ("SHIELDS_PCT", "kShieldsPct"),
                              ("CHASE_SPEED_PCT", "kChaseSpeedPct"), ("PACK_PCT", "kPackPct"),
                              ("PATCH_PCT", "kPatchPct")):
            if hasattr(self.dt, dt_name):
                self.assertEqual(float(_header_value(self.logic, tune)), getattr(self.dt, dt_name), dt_name)
        self.assertEqual(self.dt.REND_HUNDREDTHS, (int(float(_header_value(self.logic, "kRendNormalPct")) * 100),
                                                   int(float(_header_value(self.logic, "kRendHeroicPct")) * 100)))
        # The 1.5 s warning floor (rule 53) on every bar.
        for ms in (self.dt.ORDER_CAST_HEROIC_MS, self.dt.CLEAVE_CAST_MS, self.dt.SMASH_WIND_UP_MS,
                   self.dt.SHOUT_CAST_MS, self.dt.REAVER_CLEAVE_CAST_MS):
            self.assertGreaterEqual(ms, 1500)

    def test_health(self):
        # s3.6: 140,000 on the level 61 elite base 3,144 (class 1).
        self.assertEqual(self.dt.BASE_HP_61_ELITE, 3144)
        self.assertEqual(self.dt.BOSS_HEALTH, 140000)
        self.assertEqual(int(_header_value(self.logic, "kBossHealthNormal")), self.dt.BOSS_HEALTH)
        self.assertEqual(self.dt.STOCK_IMMUNITY_SET, -251)

    def test_script_names(self):
        self.assertIn("'boss_captain_kromcrush_rework'", self.dt_text)
        self.assertIn("'npc_kromcrush_squad_rework'", self.dt_text)
        self.assertIn("struct boss_captain_kromcrush_rework", self.script)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_kromcrush_squad_rework,", self.script)
        self.assertIn("RegisterKromcrushCourtMove();", self.script)
        self.assertIn("RegisterHenchmanMove(DireMaulHenchmen::MOVE_KROMCRUSH_ORDERS", self.court)

    def test_sql(self):
        self.assertIn("`entryorguid` = 14325 AND `source_type` = 0 AND `id` BETWEEN 0 AND 22;", self.sql)
        self.assertIn("`SourceTypeOrReferenceId` = 22 AND `SourceEntry` = 14325 AND `SourceGroup` IN (20, 21);",
                      self.sql)
        self.assertIn("`CreatureID` = 14325 AND `GroupID` BETWEEN 5 AND 21;", self.sql)
        groups = re.findall(r"\(14325, (\d+), 0, '", self.sql)
        self.assertEqual(groups, [str(g) for g in range(5, 22)])
        for name, group in TEXTS:
            self.assertEqual(int(_header_value(self.logic, name)), group, name)
        for line in re.findall(r"\(14325, \d+, 0, '(?:[^']|'')*', (\d+),", self.sql):
            self.assertEqual(line, "14")    # every new line a yell
        # The hidden garrison: 17 guids, each with its stock entry, on map 429 only.
        self.assertEqual(self.sql.count("UPDATE `creature` SET `spawnMask` = 0 WHERE `map` = 429 AND `id` = "), 4)
        self.assertNotIn(" OR", self.sql.split("UPDATE `creature`", 1)[1])
        hidden = re.findall(r"\b(24\d{4})\b", self.sql.split("UPDATE `creature`", 1)[1])
        self.assertEqual(len(hidden), 17)
        self.assertEqual(len(set(hidden)), 17)
        for kept in ("248089", "248091"):
            self.assertNotIn(kept, hidden)
        self.assertNotIn("\t", self.sql)
        self.assertNotIn("DELETE FROM `creature` ", self.sql)

    def test_registry_rows(self):
        reg = _load()
        spells = {int(e["id"]): e for e in reg.spells if 218200 <= int(e["id"]) <= 218269}
        scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names}
        expected = list(range(FIRST, LAST_OWN + 1)) + list(range(COURT_FIRST, LAST + 1))
        self.assertEqual(sorted(spells), expected)
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": sorted(spells)}), [])
        d = self.dt
        for resolve in (d.SPELL_MORTAL_CLEAVE_HIT, d.SPELL_FLAMESTRIKE_HIT, d.SPELL_FLAMESTRIKE_PATCH,
                        d.SPELL_REAVER_CLEAVE_HIT, d.SPELL_COURT_STOMP_HIT, d.SPELL_COURT_CLOSE_IN_HIT,
                        d.SPELL_COURT_SPLIT_HIT, d.SPELL_COURT_CHARGE_HIT):
            self.assertIn((resolve, RESOLVE), scripts, resolve)
        for hit in (d.SPELL_SMASH_HIT, d.SPELL_DARK_STRIKE, d.SPELL_CHASE_BLOW, d.SPELL_FIRE_BLAST):
            row = spells[hit]
            self.assertEqual(row["effect1"]["type"], EFFECT_SCHOOL_DAMAGE, hit)
            self.assertEqual(row["effect1"]["base_points"], 0, hit)
            self.assertTrue(_raw(row, "AttributesEx3") & 0x20000000, hit)     # ignores modifiers (rule 2)
            self.assertNotIn((hit, RESOLVE), scripts)
        # The orders are kickable; every other bar must land.
        for bar, ms in ((d.SPELL_ORDER_SHIELDS, d.ORDER_CAST_MS), (d.SPELL_ORDER_SHIELDS_H, d.ORDER_CAST_HEROIC_MS),
                        (d.SPELL_ORDER_CHASE, d.ORDER_CAST_MS), (d.SPELL_ORDER_CHASE_H, d.ORDER_CAST_HEROIC_MS),
                        (d.SPELL_ORDER_SMASH, d.ORDER_CAST_MS), (d.SPELL_ORDER_SMASH_H, d.ORDER_CAST_HEROIC_MS)):
            self.assertEqual(spells[bar]["cast_time_ms"], ms, bar)
            self.assertEqual(_raw(spells[bar], "InterruptFlags"), INTERRUPT_KICK, bar)
        for bar, ms in ((d.SPELL_MORTAL_CLEAVE, d.CLEAVE_CAST_MS), (d.SPELL_SMASH_BAR, d.SMASH_WIND_UP_MS),
                        (d.SPELL_SHOUT_BAR, d.SHOUT_CAST_MS), (d.SPELL_REAVER_CLEAVE_BAR, d.REAVER_CLEAVE_CAST_MS)):
            self.assertEqual(spells[bar]["cast_time_ms"], ms, bar)
            self.assertEqual(_raw(spells[bar], "InterruptFlags"), 0, bar)
            self.assertEqual(_raw(spells[bar], "PreventionType"), 0, bar)
        for kick in (d.SPELL_FROSTBOLT, d.SPELL_FROSTBOLT_H, d.SPELL_SHADOW_SHOCK):
            self.assertEqual(_raw(spells[kick], "InterruptFlags"), INTERRUPT_KICK, kick)
        # Rend: the kit's percent-of-reference bleed, hundredths in base points.
        self.assertIn((d.SPELL_REND, REFFLAT_PERIODIC), scripts)
        self.assertEqual(spells[d.SPELL_REND]["duration_ms"], d.REND_MS)
        # The wound: 50% less healing taken for 5 s.
        wound = spells[d.SPELL_MORTAL_WOUND]
        self.assertEqual(wound["effect1"]["apply_aura"], AURA_HEALING_PCT)
        self.assertEqual(wound["effect1"]["base_points"] + 1, -d.WOUND_HEALING_PCT)
        self.assertEqual(wound["duration_ms"], d.WOUND_MS)
        # Sunder: stock 16145's -1,440 armor an application.
        sunder = spells[d.SPELL_SUNDER_ARMOR]
        self.assertEqual(sunder["effect1"]["apply_aura"], AURA_MOD_RESISTANCE)
        self.assertEqual(sunder["effect1"]["base_points"] + 1, -d.SUNDER_ARMOR)
        self.assertEqual(_raw(sunder, "CumulativeAura"), d.SUNDER_STACKS)
        edits = {}
        for e in reg.creature_template_edits:
            if int(e["entry"]) == d.KROMCRUSH:
                edits.update(e)
        self.assertEqual(edits["ScriptName"], "boss_captain_kromcrush_rework")
        self.assertEqual(edits["AIName"], "")
        self.assertEqual(int(edits["CreatureImmunitiesId"]), d.STOCK_IMMUNITY_SET)
        self.assertEqual(math.ceil(d.BASE_HP_61_ELITE * float(edits["HealthModifier"])), d.BOSS_HEALTH)
        squad = {int(e["entry"]): e for e in reg.creature_templates if 301710 <= int(e["entry"]) <= 301715}
        self.assertEqual(sorted(squad), list(range(301710, 301716)))
        for entry in (d.SQUAD_CAPTAIN, d.SQUAD_REAVER, d.SQUAD_MASTIFF, d.SQUAD_MAGE_LORD):
            self.assertEqual(squad[entry]["ScriptName"], "npc_kromcrush_squad_rework", entry)
            self.assertEqual(int(squad[entry]["faction"]), 45, entry)
        # The template gives the normal squad health the script sets (Tune::kSquadHealthNormal, Kind order).
        normal = re.search(r"kSquadHealthNormal\{\s*\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\s*\}", self.logic)
        self.assertIsNotNone(normal)
        # The stock rows' base health at the top level (the DT file's _SQUAD base_hp column).
        bases = {d.SQUAD_CAPTAIN: 2442, d.SQUAD_REAVER: 2961, d.SQUAD_MASTIFF: 2961, d.SQUAD_MAGE_LORD: 2010}
        for entry, health in zip(bases, normal.groups()):
            self.assertAlmostEqual(bases[entry] * float(squad[entry]["HealthModifier"]), int(health), delta=1,
                                   msg=entry)

    def test_style(self):
        for path in (DT_FILE, SQL, Path(__file__)):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
                self.assertNotIn(chr(0x2014), line, f"{path.name}:{number} em dash")


if __name__ == "__main__":
    unittest.main()
