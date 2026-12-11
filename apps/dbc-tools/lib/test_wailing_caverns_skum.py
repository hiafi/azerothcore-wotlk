"""
Wailing Caverns build WP-D5, Skum: source/npcs/wailing_caverns/skum.py (his S0 binding, the Skum Stalker 301780, the
Sparking Pool disc 301781 and the spells 219670-219688), data/sql/updates/pending_db_world/rev_skum_wailing_caverns.sql
(the stalagmite GOs 301551 and 301552), and the C++ they must agree with (modules/mod-dungeon-bosses
src/WailingCaverns/SkumLogic.h and boss_skum_rework.cpp).

With BM_SRC set to mod-boss-mechanics' src, the Logic header's drill tag table is diffed against MechanicDrill.h once
G1-B has added row 6's constants (B15, rule 29); without them that test is skipped.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_skum.py
"""

from __future__ import annotations

import ast
import importlib.util
import os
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

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
LOGIC = MDB / "SkumLogic.h"
SCRIPT = MDB / "boss_skum_rework.cpp"
HEADER = MDB / "WailingCavernsRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_skum_wailing_caverns.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
DT_FILE = PACKAGE / "skum.py"


def _visuals():
    """V's _visuals.py, loaded alone (it imports nothing of the package)."""
    spec = importlib.util.spec_from_file_location("wc_visuals_skum", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


visuals = _visuals()


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the section builds in parallel; the test_wailing_caverns_kresh.py recipe)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "wailing_caverns"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "skum.py"):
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


def _dt_constants() -> SimpleNamespace:
    """skum.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


sk = _dt_constants()

FIRST = 219670
SLICE = range(219670, 219710)
NAMES = ("SPELL_STATIC", "SPELL_SKUM_STATIC", "SPELL_CHARGED", "SPELL_DISCHARGE_HIT", "SPELL_DISCHARGE_BOLT_HIT",
         "SPELL_DISCHARGE_LOOK", "SPELL_SKUM_DISCHARGE_HIT", "SPELL_STAMPEDE_PAW", "SPELL_STAMPEDE_HIT",
         "SPELL_STAMPEDE_LOOK", "SPELL_DUST_LOOK", "SPELL_POOL_HIT", "SPELL_POOL_LINGER", "SPELL_CHAINED_BOLT",
         "SPELL_CHAINED_BOLT_HIT", "SPELL_STALACTITE_HIT", "SPELL_STALACTITE_LOOK", "SPELL_LIVE_FLOOR_HIT",
         "SPELL_LIVE_FLOOR_BURN")
(STATIC, SKUM_STATIC, CHARGED, DISCHARGE_HIT, DISCHARGE_BOLT, DISCHARGE_LOOK, SKUM_DISCHARGE, PAW, STAMPEDE_HIT,
 STAMPEDE_LOOK, DUST, POOL_HIT, POOL_LINGER, BOLT, BOLT_HIT, STALACTITE_HIT, STALACTITE_LOOK, FLOOR_HIT,
 FLOOR_BURN) = range(FIRST, FIRST + len(NAMES))
HITS = (DISCHARGE_HIT, DISCHARGE_BOLT, SKUM_DISCHARGE, STAMPEDE_HIT, POOL_HIT, POOL_LINGER, BOLT_HIT, STALACTITE_HIT,
        FLOOR_HIT, FLOOR_BURN)
LOOKS = (DISCHARGE_LOOK, STAMPEDE_LOOK, DUST, STALACTITE_LOOK)
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_DUMMY, AURA_MOD_DAMAGE_PERCENT_DONE = 4, 79
SCHOOL_PHYSICAL, SCHOOL_NATURE = 1, 8
SKUM, SKUM_STALKER, SPARK_DISC = 3674, 301780, 301781
IGNORE_CASTER_MODIFIERS = 0x20000000
DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
NO_IMMUNITIES = 0x20000000
AURA_IS_DEBUFF = 0x04000000
WRONG_VISUALS = {12437, 10713, 87, 4999, 1445, 829, 3942, 6859, 201, 15199}     # HANDOFF s3.10: never wired


class SkumTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == SKUM]
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// Beats (RB-17")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*(?:=\s*|\{{)([^;}}]+?)\s*(?:;|\}};)", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d5_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsSkum{ 219670, 219709 }", self.header)
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")

    def test_the_cpp_names_the_same_ids(self):
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)
        self.assertRegex(self.logic, rf"NPC_SKUM_STALKER\s*=\s*{SKUM_STALKER},")
        self.assertRegex(self.logic, rf"NPC_SPARK_DISC\s*=\s*{SPARK_DISC},")
        self.assertEqual((sk.SKUM_STALKER, sk.SPARK_DISC), (SKUM_STALKER, SPARK_DISC))

    def test_the_hits_are_nature_resolve_copies(self):
        for spell_id in HITS:
            with self.subTest(spell=spell_id):
                spell = self.spells[spell_id]
                self.assertEqual(spell["school"], SCHOOL_NATURE)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        # every hit reaches the registry with the tank row (rule 17)
        for name in NAMES:
            if name.endswith("_HIT") or name in ("SPELL_POOL_LINGER", "SPELL_LIVE_FLOOR_BURN"):
                self.assertIn(name, self.script, name)
        self.assertIn("spec.tankPct = pct;", self.script)
        self.assertGreaterEqual(self.script.count(".Damage(pct).TankDamage(pct)"), 4)

    def test_only_chained_bolt_can_be_kicked(self):
        # s7 #28 A: Chained Bolt is the Nature kick; the paw is a Physical bar nobody can interrupt (rule 26, RB-104).
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            with self.subTest(spell=spell_id):
                if spell_id == BOLT:
                    self.assertEqual((raw["InterruptFlags"], raw["PreventionType"]), (15, 1))
                    self.assertEqual(spell["school"], SCHOOL_NATURE)
                    self.assertEqual(spell["cast_time_ms"], sk.BOLT_CAST_MS)
                    self.assertEqual(float(spell["range_yards"]), 100.0)
                    self.assertEqual(spell["effect1"]["type"], EFFECT_DUMMY)
                else:
                    self.assertEqual(int(raw.get("InterruptFlags", 0)), 0)
        paw = self.spells[PAW]
        self.assertEqual(paw["school"], SCHOOL_PHYSICAL)
        self.assertEqual(int(paw["raw_overrides"]["PreventionType"]), 0)
        self.assertEqual(paw["cast_time_ms"], sk.PAW_MS)
        self.assertTrue(paw["raw_overrides"]["AttributesEx2"] & DO_NOT_RESET_COMBAT_TIMERS)
        self.assertTrue(self.spells[BOLT]["raw_overrides"]["AttributesEx2"] & DO_NOT_RESET_COMBAT_TIMERS)
        self.assertIn("me->CastSpell(me, SPELL_STAMPEDE_PAW, false)", self.script)
        self.assertIn("me->CastSpell(target, SPELL_CHAINED_BOLT, false)", self.script)
        self.assertIn("d.interrupts.emplace_back(0u, uint32(SPELL_CHAINED_BOLT)", self.script)
        self.assertEqual(self.script.count("d.interrupts."), 1)
        # every look is triggered (rule 26: a kick's lockout never swallows one)
        for name in ("SPELL_DUST_LOOK", "SPELL_STAMPEDE_LOOK"):
            self.assertIn(f"me->CastSpell(me, {name}, true)", self.script)
        self.assertIn("stalker->CastSpell(stalker, spellId, true)", self.script)

    def test_the_header_numbers_are_the_dts(self):
        self.assertEqual(self._tune("kPawMs"), str(sk.PAW_MS))
        self.assertEqual(self._tune("kBoltCastMs"), str(sk.BOLT_CAST_MS))
        self.assertEqual(self._tune("kStackLimit"), str(sk.STACK_LIMIT))
        self.assertEqual(self._tune("kStaticAuraMs"), str(sk.STATIC_MS))
        self.assertEqual(self._tune("kPoolRadiusYd"), f"{sk.POOL_RADIUS_YD:g}.f")
        self.assertEqual(self._tune("kChargedDamagePct"), f"{sk.CHARGED_DAMAGE_PCT}.f")
        # the spec's numbers (S Build spec 1162-1185)
        self.assertEqual(self._tune("kStampedePct"), "40.f,60.f")
        self.assertEqual(self._tune("kStampedeEveryMs"), "20000,20000")     # R-C9 B (CLEAR6): heroic was 15000
        self.assertEqual(self._tune("kPoolPct"), "20.f,50.f")
        self.assertEqual(self._tune("kPoolTickPct"), "5.f,20.f")
        self.assertEqual(self._tune("kBoltPct"), "15.f,30.f")
        self.assertEqual(self._tune("kDischargePct"), "30.f,50.f")
        self.assertEqual(self._tune("kSkumDischargePct"), "15.f,25.f")
        self.assertEqual(self._tune("kStalactitePct"), "50.f")
        self.assertEqual(self._tune("kFloorPct"), "60.f")
        self.assertEqual(self._tune("kFloorTickPct"), "30.f")
        self.assertIn("d.moveCosts.emplace_back(uint32(SPELL_STATIC), Tune::kMoveCostAbove)", self.script)
        self.assertIn("if (Tune::kMoveCostOn(_heroic))", self.script)     # R-C8 B: normal only

    def test_static_and_charged_stack_and_cannot_be_dispelled(self):
        for spell_id in (STATIC, SKUM_STATIC, CHARGED):
            spell = self.spells[spell_id]
            raw = spell["raw_overrides"]
            with self.subTest(spell=spell_id):
                self.assertEqual(spell["dispel"], 0)
                self.assertTrue(spell["attributes"] & NO_IMMUNITIES)
                self.assertEqual(raw["CumulativeAura"], sk.STACK_LIMIT)
        self.assertEqual(self.spells[STATIC]["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertTrue(self.spells[STATIC]["attributes"] & AURA_IS_DEBUFF)
        self.assertEqual(self.spells[STATIC]["duration_ms"], sk.STATIC_MS)
        self.assertEqual(self.spells[SKUM_STATIC]["duration_ms"], -1)
        charged = self.spells[CHARGED]["effect1"]
        self.assertEqual(charged["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(charged["base_points"]), sk.CHARGED_DAMAGE_PCT)
        self.assertEqual(int(charged["misc_value"]), 127)

    def test_the_looks_are_the_approved_picks(self):
        for spell_id, visual in ((STATIC, visuals.SK_STATIC), (SKUM_STATIC, visuals.SK_STATIC_BIG),
                                 (DISCHARGE_LOOK, visuals.SK_DISCHARGE), (DISCHARGE_BOLT, visuals.SK_BOLT),
                                 (BOLT, visuals.SK_BOLT), (BOLT_HIT, visuals.SK_BOLT), (STAMPEDE_LOOK, visuals.SK_LANE),
                                 (DUST, visuals.SK_DUST), (STALACTITE_LOOK, visuals.SK_QUAKE)):
            self.assertEqual(self.spells[spell_id]["raw_overrides"]["SpellVisualID_1"], visual, spell_id)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_his_binding_is_s0s_and_declared_once(self):
        self.assertEqual(len(self.edits), 1)
        row = self.edits[0]
        self.assertEqual(row["ScriptName"], "boss_skum_rework")
        self.assertEqual(int(row["CreatureImmunitiesId"]), 1977)    # U7 B: IMMUNITY_WC_BOSS (F-1a)
        self.assertNotIn("faction", row)
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_skum_rework,", self.script)
        self.assertIn('RegisterBoss("skum",', self.script)

    def test_the_helpers(self):
        for entry, display in ((SKUM_STALKER, visuals.DISPLAY_INVISIBLE_STALKER),
                               (SPARK_DISC, visuals.SHIPPED_LIGHTNING_DISC_DISPLAY)):
            with self.subTest(entry=entry):
                row = self.creatures[entry]
                self.assertEqual(row.get("ScriptName", ""), "")
                self.assertEqual(int(row["unit_flags"]), 0x2 | 0x02000000)
                self.assertEqual(int(row["flags_extra"]), 0x40)
                self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), display)
        self.assertAlmostEqual(float(self.models[SPARK_DISC]["DisplayScale"]), visuals.disc_scale(sk.POOL_RADIUS_YD))
        # the helpers never join the fight (BossAI::JustSummoned would zone them in)
        self.assertIn("void JustSummoned(Creature* summon) override", self.script)

    # --- the GOs ------------------------------------------------------------------------------------------------------

    def test_the_stalagmite_gos(self):
        rows = re.findall(r"\((30155\d), (\d+), (\d+), '([^']*)'", self.sql)
        self.assertEqual([(int(e), int(t), int(d)) for e, t, d, _ in rows],
                         [(301551, 5, visuals.GODI_STALAGMITE), (301552, 5, visuals.GODI_STALAGTITE)])
        self.assertRegex(self.logic, r"GO_STALAGMITE\s*=\s*301551,")
        self.assertRegex(self.logic, r"GO_FALLING_STALACTITE\s*=\s*301552,")
        self.assertNotIn("DELETE FROM `gameobject_template` ", self.sql)
        # RB-94: values per tuple against the live column counts (gameobject_template 35, the addon 9; 2026-12-08)
        for table, count in (("gameobject_template", 35), ("gameobject_template_addon", 9)):
            block = re.search(rf"INSERT INTO `{table}` \((.*?)\) VALUES(.*?);", self.sql, re.S)
            self.assertIsNotNone(block, table)
            self.assertEqual(len(block.group(1).split(",")), count, table)
            body = block.group(2).split("ON DUPLICATE")[0]
            for values in re.findall(r"\(([^()]*)\)", body):
                self.assertEqual(len(re.findall(r"'[^']*'|[^,]+", values)), count, (table, values[:30]))

    # --- the drill ----------------------------------------------------------------------------------------------------

    def test_the_drill_tags_match_bm(self):
        table = re.findall(r"\{ (TAG_\w+), \"(kWcTag\w+)\" \}", self.logic)
        self.assertEqual(len(table), 10)
        for tag_name, _drill in table:
            value = int(re.search(rf"\b{tag_name}\s*=\s*(\d+),", self.logic).group(1))
            self.assertTrue(690 <= value <= 699, tag_name)
        bm_src = os.environ.get("BM_SRC")
        drill = Path(bm_src) / "MechanicDrill.h" if bm_src else None
        if not drill or not drill.is_file():
            self.skipTest("BM_SRC is not set to mod-boss-mechanics' src")
        bm = dict((name, int(value)) for name, value in re.findall(
            r"constexpr std::uint32_t (kWcTagSkum\w+) = (\d+);", drill.read_text(encoding="utf-8")))
        if not bm:
            self.skipTest("G1-B has not added drill row 6's constants yet")
        for tag_name, drill_name in table:
            value = int(re.search(rf"\b{tag_name}\s*=\s*(\d+),", self.logic).group(1))
            self.assertEqual(bm.get(drill_name), value, drill_name)


if __name__ == "__main__":
    unittest.main()
