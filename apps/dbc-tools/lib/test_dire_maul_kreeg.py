"""
Dire Maul build WP-D11, Stomper Kreeg: source/npcs/dire_maul/stomper_kreeg.py (his binding, helpers 301695-301696 and
spells 218020-218040), data/sql/updates/pending_db_world/rev_stomper_kreeg_dire_maul.sql (his texts, the SmartAI rows,
the five mugs) and the C++ they must agree with (modules/mod-dungeon-bosses src/DireMaul/KreegLogic.h,
boss_stomper_kreeg_rework.cpp and kreeg_court_move.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_kreeg.py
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
LOGIC = MDB / "KreegLogic.h"
SCRIPT = MDB / "boss_stomper_kreeg_rework.cpp"
COURT = MDB / "kreeg_court_move.cpp"
REWORK = MDB / "DireMaulRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_stomper_kreeg_dire_maul.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "stomper_kreeg.py"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
COMMON = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "_common.py"
VISUALS = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "_visuals.py"

SPELLS = ("SPELL_STOMP_HIT", "SPELL_STOMP_LOOK", "SPELL_DRUNK", "SPELL_SLOSHED", "SPELL_STAGGER_LOOK",
          "SPELL_BOOZE_SPIT", "SPELL_BOOZE_SPIT_HIT", "SPELL_WHIRLWIND", "SPELL_WHIRLWIND_HIT", "SPELL_RUM_BURST",
          "SPELL_RUM_FUSE", "SPELL_RUM_BURST_LOOK", "SPELL_FIREWATER_BURN", "SPELL_FIREWATER_LOOK",
          "SPELL_LIT_SPIT_HIT", "SPELL_LIT_SPIT_BURN", "SPELL_LIT_SPIT_LOOK", "SPELL_EVERMURKY",
          "SPELL_EVERMURKY_HEAL", "SPELL_COURT_WHIRL_HIT", "SPELL_COURT_WHIRL_LOOK")
FIRST = 218020
MUGS = ("Gordok Green Grog", "Kreeg''s Stout Beatdown", "Volatile Rum", "Molasses Firewater", "Evermurky")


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


RESOLVE = "spell_boss_mechanics_resolve"
EFFECT_SCHOOL_DAMAGE, EFFECT_HEAL = 2, 10
AURA_DUMMY, AURA_DAMAGE_DONE, AURA_HEALING_PCT, AURA_HEALING_DONE = 4, 79, 118, 136
AURA_INTERRUPT_CHANGE_MAP = 0x00080000


def _load():
    """The package with only this WP's file beside the shared modules (the Fengus D12 pattern: the sibling WPs' files
    are theirs to test, and may be mid-edit)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "stomper_kreeg.py"):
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
        raise AssertionError(f"{name} not in KreegLogic.h")
    return match.group(1).rstrip("f").strip()


class KreegTest(unittest.TestCase):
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
        cls.visuals = _constants(VISUALS)

    def test_spell_ids_match_the_header(self):
        for offset, name in enumerate(SPELLS):
            self.assertEqual(int(_header_value(self.logic, name)), FIRST + offset, name)
            self.assertEqual(getattr(self.dt, name), FIRST + offset, name)
            self.assertRegex(self.dt_text, rf"\n\w+_{FIRST + offset} = ", f"{name} declared in stomper_kreeg.py")
        self.assertIn("kSpellCount = 21", self.logic)
        self.assertEqual(self.dt.SPELLS_USED, len(SPELLS))

    def test_slice(self):
        lo, hi = self.common.SPELL_SLICES["kreeg"]
        self.assertEqual((lo, hi), (218020, 218079))
        self.assertIn("kSpellsKreeg", self.rework)
        for spell_id in map(int, re.findall(r"\n\w+_(\d{6}) = ", self.dt_text)):
            if spell_id >= 300000:
                continue    # creatures
            self.assertTrue(lo <= spell_id <= hi, spell_id)

    def test_creatures_and_objects_match_the_header(self):
        self.assertEqual(int(_header_value(self.logic, "NPC_FIREWATER_PUDDLE")), self.dt.FIREWATER_PUDDLE)
        self.assertEqual(int(_header_value(self.logic, "NPC_MUG_DISC")), self.dt.MUG_DISC)
        lo, hi = self.common.CREATURE_RESERVATION
        for entry in (self.dt.FIREWATER_PUDDLE, self.dt.MUG_DISC):
            self.assertTrue(lo <= entry <= hi, entry)
        self.assertIn("GO_KREEG_MUG_FIRST      = 301512", self.rework)
        glo, ghi = self.common.GAMEOBJECT_RESERVATION
        for offset, name in enumerate(MUGS):
            entry = 301512 + offset
            self.assertTrue(glo <= entry <= ghi, entry)
            self.assertIn(f"({entry}, 5, 6153, '{name}', ", self.sql)
            self.assertIn(f"({entry}, 0, 16, ", self.sql)
            self.assertIn(f'"{name.replace(chr(39) * 2, chr(39))}"', self.logic)
        self.assertEqual(self.visuals.GODI_MUG, 6153)

    def test_timers_match_tune(self):
        for dt_name, tune in (("DRUNK_MS", "kDrunkMs"), ("SPIT_CAST_MS", "kSpitCastMs"),
                              ("WHIRL_CAST_MS", "kWhirlCastMs"), ("RUM_FUSE_MS", "kRumFuseMs"),
                              ("FIREWATER_MS", "kFirewaterMs"), ("EVERMURKY_MS", "kEvermurkyMs"),
                              ("STACK_CEILING", "kStackCeiling")):
            self.assertEqual(int(_header_value(self.logic, tune)), getattr(self.dt, dt_name), dt_name)
        for dt_name, tune in (("DRUNK_PCT", "kDrunkPctPerStack"), ("SLOSHED_PCT", "kSloshedPctPerStack"),
                              ("EVERMURKY_HEALING_PCT", "kEvermurkyHealingPct")):
            self.assertEqual(float(_header_value(self.logic, tune)), getattr(self.dt, dt_name), dt_name)
        self.assertEqual(self.dt.COURT_ROUND_MS, 5 * int(_header_value(self.logic, "kCourtBeatMs")))
        self.assertGreater(self.dt.COURT_LOOK_MS, self.dt.COURT_ROUND_MS)
        # The 1.5 s warning floor (rule 53) on every bar.
        for ms in (self.dt.SPIT_CAST_MS, self.dt.WHIRL_CAST_MS, self.dt.RUM_FUSE_MS):
            self.assertGreaterEqual(ms, 1500)

    def test_health(self):
        # s3.6: 140,000 on the level 59 elite base 2,961 (class 1).
        self.assertEqual(self.dt.BASE_HP_59_ELITE, 2961)
        self.assertEqual(self.dt.BOSS_HEALTH, 140000)
        self.assertEqual(self.dt.STOCK_IMMUNITY_SET, -251)

    def test_script_names(self):
        self.assertIn("'boss_stomper_kreeg_rework'", self.dt_text)
        self.assertIn("struct boss_stomper_kreeg_rework", self.script)
        self.assertIn("RegisterKreegCourtMove();", self.script)
        self.assertIn("RegisterHenchmanMove(DireMaulHenchmen::MOVE_KREEG_ROUND", self.court)

    def test_sql(self):
        self.assertIn("`entryorguid` = 14322 AND `source_type` = 0 AND `id` BETWEEN 0 AND 7;", self.sql)
        self.assertIn("`entryorguid` BETWEEN 1432200 AND 1432202 AND `source_type` = 9", self.sql)
        self.assertIn("`CreatureID` = 14322 AND `GroupID` BETWEEN 1 AND 8;", self.sql)
        groups = re.findall(r"\(14322, (\d), 0, '", self.sql)
        self.assertEqual(groups, [str(g) for g in range(1, 9)])
        for name, group in (("SAY_AGGRO", 1), ("SAY_ANOTHER_ROUND", 2), ("SAY_KREEGS", 3), ("SAY_HEY", 4),
                            ("EMOTE_TALLY", 5), ("SAY_KREEG_WINS", 6), ("SAY_YIELD", 7), ("SAY_DEATH", 8)):
            self.assertEqual(int(_header_value(self.logic, name)), group, name)
        self.assertIn("'ANOTHER ROUND!', 14,", self.sql)
        self.assertIn("'Kreeg %d, strangers %d.', 16,", self.sql)
        self.assertNotIn("\t", self.sql)
        self.assertNotIn("DELETE FROM `gameobject_template` ", self.sql)

    def test_registry_rows(self):
        reg = _load()
        spells = {int(e["id"]): e for e in reg.spells if 218020 <= int(e["id"]) <= 218079}
        scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names}
        self.assertEqual(sorted(spells), list(range(FIRST, FIRST + len(SPELLS))))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": sorted(spells)}), [])
        d = self.dt
        for resolve in (d.SPELL_BOOZE_SPIT_HIT, d.SPELL_WHIRLWIND_HIT, d.SPELL_RUM_BURST, d.SPELL_FIREWATER_BURN,
                        d.SPELL_LIT_SPIT_HIT, d.SPELL_LIT_SPIT_BURN, d.SPELL_COURT_WHIRL_HIT):
            self.assertIn((resolve, RESOLVE), scripts, resolve)
        stomp = spells[d.SPELL_STOMP_HIT]
        self.assertEqual(stomp["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(stomp["effect1"]["base_points"], 0)
        self.assertTrue(_raw(stomp, "AttributesEx3") & 0x20000000)         # ignores his modifiers (rule 2)
        self.assertNotIn((d.SPELL_STOMP_HIT, RESOLVE), scripts)
        heal = spells[d.SPELL_EVERMURKY_HEAL]
        self.assertEqual(heal["effect1"]["type"], EFFECT_HEAL)
        for bar, ms in ((d.SPELL_BOOZE_SPIT, d.SPIT_CAST_MS), (d.SPELL_WHIRLWIND, d.WHIRL_CAST_MS)):
            self.assertEqual(spells[bar]["cast_time_ms"], ms)
            self.assertEqual(_raw(spells[bar], "InterruptFlags"), 0, bar)
            self.assertEqual(_raw(spells[bar], "PreventionType"), 0, bar)
        drunk = spells[d.SPELL_DRUNK]
        self.assertEqual(drunk["effect1"]["apply_aura"], AURA_DAMAGE_DONE)
        self.assertEqual(drunk["effect1"]["base_points"] + 1, -d.DRUNK_PCT)
        self.assertEqual(drunk["effect2"]["apply_aura"], AURA_HEALING_DONE)
        self.assertEqual(drunk["effect2"]["base_points"] + 1, -d.DRUNK_PCT)
        self.assertEqual(drunk["duration_ms"], d.DRUNK_MS)
        self.assertEqual(drunk["dispel"], 0)
        self.assertEqual(_raw(drunk, "CumulativeAura"), d.STACK_CEILING)
        self.assertTrue(_raw(drunk, "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP)
        sloshed = spells[d.SPELL_SLOSHED]
        self.assertEqual(sloshed["effect1"]["apply_aura"], AURA_DAMAGE_DONE)
        self.assertEqual(sloshed["effect1"]["base_points"] + 1, d.SLOSHED_PCT)
        self.assertEqual(_raw(sloshed, "CumulativeAura"), d.STACK_CEILING)
        murk = spells[d.SPELL_EVERMURKY]
        self.assertEqual(murk["effect1"]["apply_aura"], AURA_HEALING_PCT)
        self.assertEqual(murk["effect1"]["base_points"] + 1, -d.EVERMURKY_HEALING_PCT)
        self.assertEqual(murk["duration_ms"], d.EVERMURKY_MS)
        self.assertEqual(spells[d.SPELL_RUM_FUSE]["duration_ms"], d.RUM_FUSE_MS)
        self.assertEqual(spells[d.SPELL_FIREWATER_LOOK]["duration_ms"], d.FIREWATER_MS)
        edits = {}
        for e in reg.creature_template_edits:
            if int(e["entry"]) == d.KREEG:
                edits.update(e)
        self.assertEqual(edits["ScriptName"], "boss_stomper_kreeg_rework")
        self.assertEqual(edits["AIName"], "")
        self.assertEqual(int(edits["CreatureImmunitiesId"]), d.STOCK_IMMUNITY_SET)
        self.assertNotIn("DamageModifier", edits)                           # the stock 5
        self.assertEqual(math.ceil(d.BASE_HP_59_ELITE * float(edits["HealthModifier"])), d.BOSS_HEALTH)

    def test_style(self):
        for path in (DT_FILE, SQL, Path(__file__)):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
                self.assertNotIn(chr(0x2014), line, f"{path.name}:{number} em dash")


if __name__ == "__main__":
    unittest.main()
