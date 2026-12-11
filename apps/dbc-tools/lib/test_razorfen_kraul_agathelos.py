"""
Razorfen Kraul build WP-D6, Agathelos the Raging: source/npcs/razorfen_kraul/agathelos_the_raging.py against its C++
(modules/mod-dungeon-bosses src/RazorfenKraul/AgathelosLogic.h, boss_agathelos_the_raging_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Agathelos's slice (220670-220683 of 220670-220709) and AgathelosLogic.h names the same ids at
    the same offsets and the same count;
  - both bars are the header's 3 s and 2.5 s, never kickable, and leave his swing timer alone;
  - the hits (Seething, Rampage, Gore, Tusk Sweep) are Nature script hits that ignore caster modifiers and are not
    resolve-bound; the bleed is the kit's refflat periodic (a bleed, 300 hundredths both difficulties, the header's
    6 s and 1 s tick);
  - Rampage is the header's 10 s of 50% melee haste on him; the Frenzy is a permanent dummy; the marks are dummies
    (normal the header's 25 s, heroic permanent with the header's stack ceiling), never dispellable; the knockdown is
    the header's 2 s stun; the looks carry WP-V's AT_ ids;
  - the boss's binding is S0's (one call, no faction, no DamageModifier);
  - the SQL rev writes creature_text_sql(4422, TEXTS, TEXT_COMMENT) (whitespace aside), keeps the stock group 0, and
    touches no spawn, path or SmartAI.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_agathelos.py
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
HEADER = MODULE_DIR / "AgathelosLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenKraulRework.h"
SCRIPT = MODULE_DIR / "boss_agathelos_the_raging_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_agathelos_the_raging_razorfen_kraul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
DT_FILE = PACKAGE / "agathelos_the_raging.py"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(220670, 220710)
(SEETHING, RAMPAGE, RAMPAGE_HIT, FRENZY, GORE_BAR, GORE_HIT, GORE_BLEED, LUNGE_LOOK, SWEEP_BAR, SWEEP_HIT, SWEEP_LOOK,
 LEFT_FOR_DEAD, LEFT_FOR_DEAD_H, KNOCKDOWN) = range(220670, 220684)
AGATHELOS = 4422

AURA_DUMMY = 4
AURA_MOD_STUN = 12
AURA_PERIODIC_DAMAGE = 3
AURA_MOD_MELEE_HASTE = 138
EFFECT_SCHOOL_DAMAGE = 2
SCHOOL_MASK_NATURE = 8
MECHANIC_STUN = 12
MECHANIC_BLEED = 15
RESOLVE = "spell_boss_mechanics_resolve"
REFFLAT_PERIODIC = "spell_dungeon_refflat_periodic"
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_kraul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "agathelos_the_raging.py"):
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
    """A file of the package with its relative imports, as a throwaway package `rfk_d6`."""
    if "rfk_d6" not in sys.modules:
        pkg = types.ModuleType("rfk_d6")
        pkg.__path__ = [str(PACKAGE)]
        sys.modules["rfk_d6"] = pkg
    return importlib.import_module(f"rfk_d6.{name}")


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
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name not in values:
        name = aliases[name]
    return int(values[name])


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class AgathelosDeclarationTest(unittest.TestCase):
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
        self.assertEqual(mine, list(range(SEETHING, KNOCKDOWN + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul", {"spell": mine}), [])
        names = dict(re.findall(r"(SPELL_AT_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual(len(names), len(mine))
        self.assertEqual({SEETHING + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = DT_FILE.read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {SEETHING + int(offset)}\b", name)
        self.assertIn("kSpellsAgathelos{ 220670, 220709 }", SHARED_HEADER.read_text(encoding="utf-8"))

    def test_bars(self):
        for spell_id, header in ((GORE_BAR, "kGoreWarnMs"), (SWEEP_BAR, "kSweepWarnMs")):
            bar = self.spells[spell_id]
            self.assertEqual(int(bar["cast_time_ms"]), int(_header_number(header)))
            self.assertGreaterEqual(int(bar["cast_time_ms"]), 2000)
            self.assertEqual(_raw(bar, "InterruptFlags"), 0)
            self.assertTrue(_raw(bar, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)

    def test_hits(self):
        for spell_id in (SEETHING, RAMPAGE_HIT, GORE_HIT, SWEEP_HIT):
            s = self.spells[spell_id]
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(int(s["school"]), SCHOOL_MASK_NATURE)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertNotIn((spell_id, RESOLVE), self.scripts)
        self.assertEqual(_raw(self.spells[GORE_HIT], "SpellVisualID_1"), _visual("AT_GORE_HIT"))

    def test_bleed(self):
        bleed = self.spells[GORE_BLEED]
        self.assertIn((GORE_BLEED, REFFLAT_PERIODIC), self.scripts)
        effect = _effect(bleed)
        self.assertEqual(int(effect["apply_aura"]), AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(bleed["mechanic"]), MECHANIC_BLEED)
        self.assertEqual(int(effect["mechanic"]), MECHANIC_BLEED)
        pct = _header_number("kBleedPctPerSec")
        self.assertEqual(int(effect["base_points"]), round(pct * 100))
        self.assertEqual(_raw(bleed, "EffectMiscValueB_1"), round(pct * 100))
        self.assertEqual(int(effect["amplitude"]), int(_header_number("kBleedTickMs")))
        self.assertEqual(int(bleed["duration_ms"]), int(_header_number("kBleedMs")))
        self.assertTrue(_raw(bleed, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertEqual(_raw(bleed, "SpellVisualID_1"), _visual("AT_GORE_BLEED"))

    def test_auras(self):
        rampage = self.spells[RAMPAGE]
        self.assertEqual(int(rampage["duration_ms"]), int(_header_number("kRampageHasteMs")))
        effect = _effect(rampage)
        self.assertEqual(int(effect["apply_aura"]), AURA_MOD_MELEE_HASTE)
        self.assertEqual(int(effect["base_points"]) + int(effect["die_sides"]),
                         int(_header_number("kRampageHastePct")))
        self.assertEqual(_raw(rampage, "SpellVisualID_1"), _visual("AT_RAMPAGE"))
        self.assertEqual(_raw(rampage, "SpellVisualID_2"), _visual("AT_RAGE_GLOW"))
        frenzy = self.spells[FRENZY]
        self.assertEqual(int(frenzy["duration_ms"]), -1)
        self.assertEqual(int(_effect(frenzy)["apply_aura"]), AURA_DUMMY)
        self.assertEqual(_raw(frenzy, "SpellVisualID_1"), _visual("AT_RAGE_GLOW"))
        for spell_id, duration in ((LEFT_FOR_DEAD, int(_header_number("kMarkMs"))), (LEFT_FOR_DEAD_H, -1)):
            mark = self.spells[spell_id]
            self.assertEqual(int(mark["duration_ms"]), duration)
            self.assertEqual(int(mark.get("dispel") or 0), 0)
            self.assertEqual(int(_effect(mark)["apply_aura"]), AURA_DUMMY)
            self.assertEqual(_raw(mark, "SpellVisualID_1"), _visual("AT_LFD"))
        self.assertEqual(_raw(self.spells[LEFT_FOR_DEAD_H], "CumulativeAura"), int(_header_number("kStackCeiling")))
        self.assertEqual(_raw(self.spells[LEFT_FOR_DEAD], "CumulativeAura"), 0)
        knockdown = self.spells[KNOCKDOWN]
        self.assertEqual(int(knockdown["duration_ms"]), int(_header_number("kKnockdownMs")))
        self.assertEqual(int(_effect(knockdown)["apply_aura"]), AURA_MOD_STUN)
        self.assertEqual(int(knockdown["mechanic"]), MECHANIC_STUN)

    def test_looks(self):
        for spell_id, name in ((LUNGE_LOOK, "AT_GORE_LUNGE"), (SWEEP_LOOK, "AT_SWEEP")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)

    def test_binding(self):
        self.assertEqual(len(self.edits[AGATHELOS]), 1)
        boss = self.edits[AGATHELOS][0]
        self.assertEqual(boss.get("ScriptName"), "boss_agathelos_the_raging_rework")
        self.assertEqual(boss.get("AIName"), "")
        self.assertNotIn("faction", boss)
        self.assertNotIn("DamageModifier", boss)
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_agathelos_the_raging_rework,",
                      SCRIPT.read_text(encoding="utf-8"))


class AgathelosSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)

    def test_texts_are_the_rendered_block(self):
        # The DT file builds creature rows at import (it needs generate's column list), so its TEXTS are read back
        # from the source and rendered with the shared helper.
        common = _module("_common")
        source = DT_FILE.read_text(encoding="utf-8")
        block = re.search(r"^TEXTS = \[\n(.*?)^\]", source, re.M | re.S).group(1)
        lines = [getattr(common, kind)(int(group), text.replace("\\'", "'"))
                 for kind, group, text in re.findall(r"^\s+(yell|boss_emote|say)\((\d+), '((?:[^'\\]|\\.)*)'\),",
                                                     block, re.M)]
        self.assertEqual(len(lines), len(re.findall(r"^\s+\w+\(\d+,", block, re.M)))
        self.assertEqual(sorted(line["group"] for line in lines), [1, 2, 3])     # group 0 is the stock frenzy line
        groups = dict(re.findall(r"\b(EMOTE_AT_\w+)\s*=\s*(\d+)", _header()))
        self.assertEqual(sorted(int(g) for g in groups.values()), [0, 1, 2, 3])
        comment = re.search(r"^TEXT_COMMENT = '(.*)'$", source, re.M).group(1)
        rendered = [" ".join(s.split()) for s in
                    common.creature_text_sql(AGATHELOS, lines, comment).split(";") if s.strip()]
        texts = [s for s in self.statements if "creature_text" in s]
        self.assertEqual(texts, rendered)
        self.assertNotIn("`GroupID` IN (0", " ".join(texts))

    def test_touches_nothing_else(self):
        body = " ".join(self.statements).lower()
        for word in ("faction", "smart_scripts", "creature_addon", "waypoint", "movementtype", "creature_template",
                     "`creature` "):
            self.assertNotIn(word, body, word)
        self.assertEqual(len(self.statements), 2)


if __name__ == "__main__":
    unittest.main()
