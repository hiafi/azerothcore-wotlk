"""
Razorfen Kraul build WP-D1, Roogug: source/npcs/razorfen_kraul/roogug.py against its C++ (modules/mod-dungeon-bosses
src/RazorfenKraul/RoogugLogic.h, boss_roogug_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Roogug's slice (220440-220454 of 220440-220489) and RoogugLogic.h names the same ids at the same
    offsets and the same count; the stalker is 301880 on both sides;
  - the kick table: Spark is the one kickable cast (Nature, InterruptFlags 15, silence); Swig, the Belch and Lightning
    Bolt are InterruptFlags 0 and PreventionType 0; the bar lengths are the header's;
  - the registry hits are resolve copies; Flash Fire, Heartburn and the bolt's hit are script hits that ignore caster
    modifiers and are not resolve-bound; the looks carry WP-V's RO_ ids; Fire-Belly is not dispellable;
  - the boss's binding is S0's (no faction, no DamageModifier); the stalker is a not-selectable, not-attackable helper
    with no XP and the invisible stalker display;
  - the SQL rev writes creature_text_sql(6168, TEXTS, TEXT_COMMENT) (whitespace aside), moves guid 87346 by guid AND
    id, hides the four room guids by guid AND id, and touches no faction, path, SmartAI or template.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_roogug.py
"""

from __future__ import annotations

import importlib.util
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
HEADER = MODULE_DIR / "RoogugLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenKraulRework.h"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_roogug_razorfen_kraul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(220440, 220490)
(POUR, SLICK_LOOK, SPARK, SPARK_HIT, FLASH, BURN, BURN_LOOK, SWIG, FIRE_BELLY, HEARTBURN, BELCH, BELCH_HIT, BOLT,
 BOLT_HIT, EVAPORATE_LOOK) = range(220440, 220455)
ROOGUG = 6168
STALKER = 301880
DISPLAY_INVISIBLE_STALKER = 30844

SCHOOL_NATURE = 8                   # the spell row keeps the school mask
SCHOOL_FIRE = 4
SCHOOL_PHYSICAL = 1
EFFECT_SCHOOL_DAMAGE = 2
RESOLVE = "spell_boss_mechanics_resolve"
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAGS_HELPER = 0x2 | 0x02000000

ROOGUG_MOVE = ("UPDATE `creature` SET `position_x` = 2018.5, `position_y` = 1508.9, `position_z` = 78.62, "
               "`orientation` = 1.93 WHERE `id` = 6168 AND `guid` = 87346")
HIDDEN = {4520: (87289,), 4530: (87286,), 4442: (87294, 87351)}
KEPT = (87288, 87291, 87284)


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_kraul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "roogug.py"):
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


def _common():
    """_common.py alone (no relative imports), for creature_text_sql."""
    spec = importlib.util.spec_from_file_location("rfk_d1_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """roogug.py's TEXTS and TEXT_COMMENT, read from its source (importing the file needs the registry's columns)."""
    common = _common()
    src = (PACKAGE / "roogug.py").read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    end = src.index("]\n", start) + 2
    namespace = {"yell": common.yell, "boss_emote": common.boss_emote}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace["TEXTS"], namespace["TEXT_COMMENT"]


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_0-9]+)", text, re.M))
    value = values[name]
    while not value.isdigit():          # an alias (RO_VIAL = SV_PHLOGISTON_VIAL)
        value = values[value]
    return int(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _school(spell: dict) -> int:
    return int(spell["school"])


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class RoogugDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(POUR, EVAPORATE_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul", {"spell": mine, "creature": [STALKER]}), [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({POUR + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = PACKAGE.joinpath("roogug.py").read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {POUR + int(offset)}\b", name)
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsRoogug{ 220440, 220489 }", shared)
        self.assertRegex(shared, r"NPC_SLICK_STALKER\s*=\s*301880")
        self.assertIn("NPC_ROOGUG_SLICK = 301880", dt)

    def test_kick_table(self):
        spark = self.spells[SPARK]
        self.assertEqual(_school(spark), SCHOOL_NATURE)
        self.assertEqual(_raw(spark, "InterruptFlags"), 15)
        self.assertEqual(_raw(spark, "PreventionType"), 1)
        self.assertEqual(int(spark["cast_time_ms"]), int(_header_number("kSparkCastMs")))
        for spell_id, school, cast in ((SWIG, SCHOOL_PHYSICAL, "kSwigCastMs"), (BELCH, SCHOOL_FIRE, "kBelchCastMs"),
                                       (BOLT, SCHOOL_NATURE, "kBoltCastMs")):
            s = self.spells[spell_id]
            self.assertEqual(_school(s), school, spell_id)
            self.assertEqual(_raw(s, "InterruptFlags"), 0, spell_id)
            self.assertEqual(_raw(s, "PreventionType"), 0, spell_id)
            self.assertEqual(int(s["cast_time_ms"]), int(_header_number(cast)), spell_id)
            self.assertGreaterEqual(int(s["cast_time_ms"]), 1500)
        # Only Spark is kickable in the whole slice.
        kickable = [i for i, s in self.spells.items() if _raw(s, "InterruptFlags")]
        self.assertEqual(kickable, [SPARK])

    def test_hits(self):
        for spell_id in (SPARK_HIT, BURN, BELCH_HIT):
            self.assertIn((spell_id, RESOLVE), self.scripts)
            self.assertEqual(_school(self.spells[spell_id]), SCHOOL_FIRE)
        for spell_id in (FLASH, HEARTBURN, BOLT_HIT):
            s = self.spells[spell_id]
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(int(_effect(s).get("base_points") or 0), 0)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertNotIn((spell_id, RESOLVE), self.scripts)
        self.assertEqual(_school(self.spells[BOLT_HIT]), SCHOOL_NATURE)

    def test_looks_and_auras(self):
        for spell_id, name in ((POUR, "RO_VIAL"), (SLICK_LOOK, "RO_SLICK_STATE"), (SPARK, "RO_SPARK"),
                               (FLASH, "RO_FLASH"), (BURN_LOOK, "RO_BURN"), (SWIG, "RO_SWIG"),
                               (FIRE_BELLY, "RO_BELLY"), (BELCH, "RO_BELCH"), (BOLT, "RO_SPARK"),
                               (EVAPORATE_LOOK, "RO_EVAP")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)
        for spell_id in (SLICK_LOOK, BURN_LOOK, FIRE_BELLY):
            self.assertEqual(int(self.spells[spell_id]["duration_ms"]), -1)
        self.assertEqual(int(self.spells[FIRE_BELLY].get("dispel") or 0), 0)
        self.assertEqual(int(self.spells[FIRE_BELLY].get("mechanic") or 0), 0)

    def test_bindings(self):
        self.assertEqual(len(self.edits[ROOGUG]), 1)
        boss = self.edits[ROOGUG][0]
        self.assertEqual(boss.get("ScriptName"), "boss_roogug_rework")
        self.assertEqual(boss.get("AIName"), "")
        self.assertNotIn("faction", boss)
        self.assertNotIn("DamageModifier", boss)
        stalker = self.creatures[STALKER]
        self.assertEqual(int(stalker["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
        self.assertTrue(int(stalker["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(stalker["minlevel"]), 26)
        self.assertEqual(int(self.models[STALKER]["CreatureDisplayID"]), DISPLAY_INVISIBLE_STALKER)


class RoogugSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)

    def test_texts_are_the_rendered_block(self):
        common, texts, comment = _texts()
        rendered = [" ".join(s.split()) for s in common.creature_text_sql(ROOGUG, texts, comment).split(";")
                    if s.strip()]
        found = [s for s in self.statements if "creature_text" in s]
        self.assertEqual(found, rendered)
        groups = re.findall(r"TEXT_\w+\s*=\s*(\d+),", _header())
        self.assertEqual(sorted(int(g) for g in groups), sorted(line["group"] for line in texts))

    def test_spawn_move_and_hides(self):
        self.assertIn(ROOGUG_MOVE, self.statements)
        for entry, guids in HIDDEN.items():
            where = (f"`guid` = {guids[0]}" if len(guids) == 1
                     else f"`guid` IN ({', '.join(str(g) for g in guids)})")
            self.assertIn(f"UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = {entry} AND {where}",
                          self.statements)
        body = " ".join(self.statements)
        for guid in KEPT:
            self.assertNotIn(str(guid), body)
        for statement in self.statements:
            if statement.startswith("UPDATE `creature`"):
                self.assertRegex(statement, r"WHERE `id` = \d+ AND `guid`")

    def test_touches_nothing_else(self):
        body = " ".join(self.statements).lower()
        for word in ("faction", "smart_scripts", "creature_addon", "waypoint", "movementtype", "creature_template"):
            self.assertNotIn(word, body, word)
        self.assertEqual(len(self.statements), 1 + 3 + 2)


if __name__ == "__main__":
    unittest.main()
