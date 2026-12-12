"""
Blackfathom Deeps build WP-D2, Ghamoo-ra: source/npcs/blackfathom_deeps/ghamoora.py against its C++
(modules/mod-dungeon-bosses src/BlackfathomDeeps/GhamooraLogic.h, boss_ghamoora_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Ghamoo-ra's slice (221060-221072 of 221060-221119) and GhamooraLogic.h names the same ids at the
    same offsets and the same count; the helpers are 301926-301928 on both sides;
  - the kick table (none): the wind-up is the one bar, Frost, InterruptFlags 0 and PreventionType 0, the header's
    length; nothing in the slice is kickable;
  - the registry hits are resolve copies of the right school; Spray and the splash are script hits that ignore caster
    modifiers and are not resolve-bound; Drenched stacks, lasts 60 s and is not dispellable; the looks carry WP-V's
    GH_ ids;
  - the boss's binding is S0's plus BaseAttackTime 2400 (no faction, no DamageModifier); his model is display 5027 at
    scale 3; the helpers are not-selectable, not-attackable, no-XP helpers with the invisible stalker display (the orb:
    20782 at 1.5);
  - the SQL rev writes creature_text_sql(4887, TEXTS, TEXT_COMMENT) (whitespace aside) and nothing else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_ghamoora.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
HEADER = MODULE_DIR / "GhamooraLogic.h"
SHARED_HEADER = MODULE_DIR / "BlackfathomDeepsRework.h"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_ghamoora_blackfathom_deeps.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(221060, 221120)
(WINDUP, SPOUT_LOOK, SPOUT_HIT, DRENCHED, SHELL_LOOK, SHELL_SPIN_HIT, SPRAY, ORB_BUBBLE, ORB_SPLASH, ORB_BURST_HIT,
 GEYSER_HIT, GEYSER_LOOK, ORB_PATCH_LOOK) = range(221060, 221073)
GHAMOORA = 4887
JET, ORB, GEYSER = 301926, 301927, 301928
DISPLAY_INVISIBLE_STALKER = 30844
DISPLAY_GHAMOORA = 5027
DISPLAY_WATER_ORB = 20782

SCHOOL_PHYSICAL = 1                 # the spell row keeps the school mask
SCHOOL_FROST = 16
EFFECT_SCHOOL_DAMAGE = 2
RESOLVE = "spell_boss_mechanics_resolve"
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAGS_HELPER = 0x2 | 0x02000000


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "blackfathom_deeps"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "ghamoora.py"):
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
    spec = importlib.util.spec_from_file_location("bfd_d2_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """ghamoora.py's TEXTS and TEXT_COMMENT, read from its source (importing the file needs the registry's columns)."""
    common = _common()
    src = (PACKAGE / "ghamoora.py").read_text(encoding="utf-8")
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
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_0-9.]+)", text, re.M))
    value = values[name]
    while not value.isdigit():          # an alias (GH_SPOUT = SV_SPOUT)
        value = values[value]
    return int(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _school(spell: dict) -> int:
    return int(spell["school"])


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class GhamooraDeclarationTest(unittest.TestCase):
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
        self.assertEqual(mine, list(range(WINDUP, ORB_PATCH_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("blackfathom_deeps",
                                                      {"spell": mine, "creature": [JET, ORB, GEYSER]}), [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({WINDUP + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = PACKAGE.joinpath("ghamoora.py").read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {WINDUP + int(offset)}\b", name)
        self.assertRegex(dt, rf"\bSPELLS_USED = {len(mine)}\b")
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsGhamoora{ 221060, 221119 }", shared)
        self.assertIn("kCreaturesGhamoora{ 301926, 301929 }", shared)
        helpers = dict(re.findall(r"(NPC_\w+)\s*=\s*BlackfathomDeepsRework::kCreaturesGhamoora\.first \+ (\d+)",
                                  _header()))
        self.assertEqual({JET + int(n) for n in helpers.values()}, {JET, ORB, GEYSER})
        for name, offset in helpers.items():
            self.assertRegex(dt, rf"\b{name} = {JET + int(offset)}\b", name)

    def test_kick_table(self):
        windup = self.spells[WINDUP]
        self.assertEqual(_school(windup), SCHOOL_FROST)
        self.assertEqual(_raw(windup, "InterruptFlags"), 0)
        self.assertEqual(_raw(windup, "PreventionType"), 0)
        self.assertEqual(int(windup["cast_time_ms"]), int(_header_number("kWindupMs")))
        self.assertGreaterEqual(int(windup["cast_time_ms"]), 1500)
        # s3.5: no kick in the whole slice, and the wind-up is the only bar.
        self.assertEqual([i for i, s in self.spells.items() if _raw(s, "InterruptFlags")], [])
        self.assertEqual([i for i, s in self.spells.items() if int(s.get("cast_time_ms") or 0)], [WINDUP])

    def test_hits(self):
        for spell_id, school in ((SPOUT_HIT, SCHOOL_FROST), (SHELL_SPIN_HIT, SCHOOL_PHYSICAL),
                                 (ORB_BURST_HIT, SCHOOL_FROST), (GEYSER_HIT, SCHOOL_FROST)):
            self.assertIn((spell_id, RESOLVE), self.scripts)
            self.assertEqual(_school(self.spells[spell_id]), school, spell_id)
        for spell_id in (SPRAY, ORB_SPLASH):
            s = self.spells[spell_id]
            self.assertEqual(_school(s), SCHOOL_FROST)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(int(_effect(s).get("base_points") or 0), 0)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertNotIn((spell_id, RESOLVE), self.scripts)
        # Only the four resolve copies are resolve-bound.
        self.assertEqual({i for i, name in self.scripts if name == RESOLVE},
                         {SPOUT_HIT, SHELL_SPIN_HIT, ORB_BURST_HIT, GEYSER_HIT})

    def test_drenched(self):
        d = self.spells[DRENCHED]
        self.assertEqual(int(d["duration_ms"]), int(_header_number("kDrenchedMs")))
        self.assertEqual(int(d["duration_ms"]), 60000)
        self.assertGreater(_raw(d, "CumulativeAura"), 1)        # heroic: no cap (normal's cap is the script's)
        self.assertEqual(int(d.get("dispel") or 0), 0)
        self.assertEqual(int(d.get("mechanic") or 0), 0)
        for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
            self.assertNotRegex(str((d.get("raw_overrides") or {}).get(column, "")), r"[0-9$]")

    def test_looks(self):
        for spell_id, name in ((SPOUT_LOOK, "GH_SPOUT"), (SHELL_LOOK, "GH_SHELL"), (ORB_BUBBLE, "GH_BUBBLE_HEAD"),
                               (GEYSER_LOOK, "GH_GEYSER"), (ORB_PATCH_LOOK, "GH_PATCH")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)
        for spell_id in (SPOUT_LOOK, SHELL_LOOK, ORB_PATCH_LOOK):
            self.assertEqual(int(self.spells[spell_id]["duration_ms"]), -1)
        self.assertEqual(int(self.spells[ORB_BUBBLE]["duration_ms"]), int(_header_number("kOrbWarnMs")))
        # The stock look at stock size is wrong (V): never wired.
        for s in self.spells.values():
            self.assertNotEqual(_raw(s, "SpellVisualID_1"), 8669)

    def test_bindings(self):
        self.assertEqual(len(self.edits[GHAMOORA]), 1)
        boss = self.edits[GHAMOORA][0]
        self.assertEqual(boss.get("ScriptName"), "boss_ghamoora_rework")
        self.assertEqual(boss.get("AIName"), "")
        self.assertEqual(int(boss.get("BaseAttackTime")), 2400)
        self.assertNotIn("faction", boss)
        self.assertNotIn("DamageModifier", boss)
        model = self.models[GHAMOORA]
        self.assertEqual(int(model["CreatureDisplayID"]), DISPLAY_GHAMOORA)
        self.assertEqual(float(model["DisplayScale"]), 3.0)
        for entry in (JET, ORB, GEYSER):
            helper = self.creatures[entry]
            self.assertEqual(int(helper["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
            self.assertTrue(int(helper["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(int(helper["minlevel"]), 23)
        self.assertEqual(int(self.models[JET]["CreatureDisplayID"]), DISPLAY_INVISIBLE_STALKER)
        self.assertEqual(int(self.models[GEYSER]["CreatureDisplayID"]), DISPLAY_INVISIBLE_STALKER)
        self.assertEqual(int(self.models[ORB]["CreatureDisplayID"]), DISPLAY_WATER_ORB)
        self.assertEqual(float(self.models[ORB]["DisplayScale"]), 1.5)


class GhamooraSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)

    def test_texts_are_the_rendered_block(self):
        common, texts, comment = _texts()
        rendered = [" ".join(s.split()) for s in common.creature_text_sql(GHAMOORA, texts, comment).split(";")
                    if s.strip()]
        found = [s for s in self.statements if "creature_text" in s]
        self.assertEqual(found, rendered)
        groups = re.findall(r"TEXT_\w+\s*=\s*(\d+),", _header())
        self.assertEqual(sorted(int(g) for g in groups), sorted(line["group"] for line in texts))
        self.assertTrue(all(line["type"] == 41 for line in texts))

    def test_touches_nothing_else(self):
        self.assertEqual(len(self.statements), 2)
        body = " ".join(self.statements).lower()
        for word in ("faction", "smart_scripts", "creature_addon", "waypoint", "creature_template", "update"):
            self.assertNotIn(word, body, word)


if __name__ == "__main__":
    unittest.main()
