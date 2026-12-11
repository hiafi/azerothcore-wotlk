"""
Razorfen Kraul build WP-D3, Aggem Thorncurse: source/npcs/razorfen_kraul/aggem_thorncurse.py against its C++
(modules/mod-dungeon-bosses src/RazorfenKraul/AggemLogic.h, boss_aggem_thorncurse_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Aggem's slice (220550-220563 of 220550-220589) and AggemLogic.h names the same ids at the same
    offsets and the same count;
  - the curse is a Curse (dispel 2) at the header's 12 s on normal and endless on heroic, the heroic counter capped at
    the header's aura ceiling; its looks are WP-V's AG_THORN_STATE and AG_THORN_TINT;
  - the summon bar is the header's 1.5 s and never kickable; the lane hit is a resolve copy; the thorns and Hoofbeats
    are script hits that ignore caster modifiers and are not resolve-bound; Dazed is the header's 3 s with no
    mechanic; the looks carry WP-V's AG_ ids;
  - the boss's binding is S0's (no faction, no DamageModifier); the Boar Spirit carries S0's script, HealthModifier
    5.0 (the shared header's 4,000 on the level 27 warrior base 800), no XP and both assist flags;
  - the SQL rev writes creature_text_sql(4424, TEXTS, TEXT_COMMENT) (whitespace aside), moves guid 87357 by guid AND
    id, hides the five room guids by guid AND id, and touches no faction, path or SmartAI.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_aggem.py
"""

from __future__ import annotations

import importlib
import re
import shutil
import sys
import tempfile
import types
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
HEADER = MODULE_DIR / "AggemLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenKraulRework.h"
SCRIPT = MODULE_DIR / "boss_aggem_thorncurse_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_aggem_thorncurse_razorfen_kraul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(220550, 220590)
(CURSE, CURSE_H, THORNS_FRIEND, THORNS_SELF, THORNS_BOAR, SUMMON_CAST, WINDUP_LOOK, CHARGE_HIT, CHARGE_LOOK, DAZED,
 HOOFBEATS, HOOF_LOOK, FREED_LOOK, SPIRIT_HIDE) = range(220550, 220564)
AGGEM = 4424
BOAR_SPIRIT = 6021
BOAR_BASE_HEALTH = 800              # creature_classlevelstats warrior 27 basehp0 (SELECT 2026-12-10)

AURA_DUMMY = 4
EFFECT_SCHOOL_DAMAGE = 2
DISPEL_CURSE = 2
RESOLVE = "spell_boss_mechanics_resolve"
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_NO_XP = 0x40
FLAGS_EXTRA_ASSIST = 0x02000000 | 0x04000000

AGGEM_MOVE = ("UPDATE `creature` SET `position_x` = 2170.9, `position_y` = 1543.5, `position_z` = 71.3, "
              "`orientation` = 4.69 WHERE `id` = 4424 AND `guid` = 87357")
HIDDEN = {4516: (87363,), 4523: (87352, 87353), 4442: (87362, 87374)}
KEPT = (87355, 87411, 87412)


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_kraul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "aggem_thorncurse.py"):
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


def _module(name: str):
    """aggem_thorncurse.py with its relative imports, as a throwaway package `rfk_d3`."""
    if "rfk_d3" not in sys.modules:
        pkg = types.ModuleType("rfk_d3")
        pkg.__path__ = [str(PACKAGE)]
        sys.modules["rfk_d3"] = pkg
    return importlib.import_module(f"rfk_d3.{name}")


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
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    return int(values[name])


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class AggemDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(CURSE, SPIRIT_HIDE + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul", {"spell": mine}), [])
        names = dict(re.findall(r"(SPELL_AG_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({CURSE + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = PACKAGE.joinpath("aggem_thorncurse.py").read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {CURSE + int(offset)}\b", name)
        self.assertIn("kSpellsAggem{ 220550, 220589 }", SHARED_HEADER.read_text(encoding="utf-8"))

    def test_curse(self):
        for spell_id, duration in ((CURSE, int(_header_number("kCurseNormalMs"))), (CURSE_H, -1)):
            s = self.spells[spell_id]
            self.assertEqual(int(s["dispel"]), DISPEL_CURSE)
            self.assertEqual(int(s.get("mechanic") or 0), 0)
            self.assertEqual(int(s["duration_ms"]), duration)
            self.assertEqual(int(_effect(s)["apply_aura"]), AURA_DUMMY)
            self.assertEqual(_raw(s, "SpellVisualID_1"), _visual("AG_THORN_STATE"))
            self.assertEqual(_raw(s, "SpellVisualID_2"), _visual("AG_THORN_TINT"))
        self.assertEqual(_raw(self.spells[CURSE_H], "CumulativeAura"), int(_header_number("kAuraStackCeiling")))
        self.assertEqual(_raw(self.spells[CURSE], "CumulativeAura"), 0)

    def test_summon_bar(self):
        bar = self.spells[SUMMON_CAST]
        self.assertEqual(int(bar["cast_time_ms"]), int(_header_number("kSummonCastMs")))
        self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)
        self.assertEqual(_raw(bar, "SpellVisualID_1"), _visual("AG_SUMMON"))

    def test_hits(self):
        self.assertIn((CHARGE_HIT, RESOLVE), self.scripts)
        for spell_id in (THORNS_FRIEND, THORNS_SELF, THORNS_BOAR, HOOFBEATS):
            s = self.spells[spell_id]
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertNotIn((spell_id, RESOLVE), self.scripts)

    def test_auras_and_looks(self):
        dazed = self.spells[DAZED]
        self.assertEqual(int(dazed["duration_ms"]), int(_header_number("kDazeMs")))
        self.assertEqual(int(dazed.get("mechanic") or 0), 0)        # never a stun the boar's immunity strips
        self.assertEqual(_raw(dazed, "SpellVisualID_1"), _visual("AG_DAZE"))
        hide = self.spells[SPIRIT_HIDE]
        self.assertEqual(int(hide["duration_ms"]), -1)
        self.assertEqual(int(_effect(hide)["apply_aura"]), AURA_DUMMY)
        for spell_id, name in ((WINDUP_LOOK, "AG_WINDUP"), (CHARGE_LOOK, "AG_CHARGE"), (HOOF_LOOK, "AG_HOOF"),
                               (FREED_LOOK, "AG_FREED")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)

    def test_bindings(self):
        self.assertEqual(len(self.edits[AGGEM]), 1)
        boss = self.edits[AGGEM][0]
        self.assertEqual(boss.get("ScriptName"), "boss_aggem_thorncurse_rework")
        self.assertEqual(boss.get("AIName"), "")
        self.assertNotIn("faction", boss)
        self.assertNotIn("DamageModifier", boss)
        self.assertEqual(len(self.edits[BOAR_SPIRIT]), 1)
        boar = self.edits[BOAR_SPIRIT][0]
        self.assertEqual(boar.get("ScriptName"), "npc_rfk_boar_spirit_rework")
        self.assertEqual(boar.get("AIName"), "")
        self.assertNotIn("faction", boar)
        normal = int(re.search(r"kBoarSpirit\{ (\d+), \d+ \}", SHARED_HEADER.read_text(encoding="utf-8")).group(1))
        self.assertEqual(round(float(boar["HealthModifier"]) * BOAR_BASE_HEALTH), normal)
        flags = int(boar["flags_extra"])
        self.assertTrue(flags & FLAGS_EXTRA_NO_XP)
        self.assertEqual(flags & FLAGS_EXTRA_ASSIST, FLAGS_EXTRA_ASSIST)


class AggemSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = SQL_REV.read_text(encoding="utf-8")
        cls.statements = _statements(SQL_REV)

    def test_texts_are_the_rendered_block(self):
        # The DT file builds creature rows at import (it needs generate's column list), so its TEXTS are read back
        # from the source and rendered with the shared helper.
        common = _module("_common")
        source = PACKAGE.joinpath("aggem_thorncurse.py").read_text(encoding="utf-8")
        block = re.search(r"^TEXTS = \[\n(.*?)^\]", source, re.M | re.S).group(1)
        lines = [getattr(common, kind)(int(group), text.replace("\\'", "'"))
                 for kind, group, text in re.findall(r"^\s+(yell|boss_emote|say)\((\d+), '((?:[^'\\]|\\.)*)'\),",
                                                     block, re.M)]
        self.assertEqual(len(lines), len(re.findall(r"^\s+\w+\(\d+,", block, re.M)))
        comment = re.search(r"^TEXT_COMMENT = '(.*)'$", source, re.M).group(1)
        rendered = [" ".join(s.split()) for s in
                    common.creature_text_sql(AGGEM, lines, comment).split(";") if s.strip()]
        for statement in rendered:
            self.assertIn(statement, self.statements)
        texts = [s for s in self.statements if "creature_text" in s]
        self.assertEqual(texts, rendered)

    def test_spawn_move_and_hides(self):
        self.assertIn(AGGEM_MOVE, self.statements)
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
