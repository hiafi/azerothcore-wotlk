"""
Wailing Caverns build WP-D2, Kresh: source/npcs/wailing_caverns/kresh.py against its C++
(modules/mod-dungeon-bosses src/WailingCaverns/KreshLogic.h, boss_kresh_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Kresh's slice (219520-219533 of 219520-219559) and KreshLogic.h names the same ids at the same
    offsets and the same count;
  - the shell is -50% / -75% taken and the window +100%, both with no mechanic and no dispel (his stun immunity set
    1977 never strips them, s10 #26 B amended), at the header's numbers; the window's look is V's stun stars;
  - the bars (the 2.5 s wind-up, the 1.5 s leg, the 2 s spin) are the header's times, not kickable, and the spin is
    usable while he is held stunned; the lane, spin and churn hits are resolve copies; the quake and the bite are
    script hits that ignore caster modifiers, the bite melee class;
  - Unbroken stacks to the header's aura limit; the looks carry WP-V's KR_ ids;
  - the boss's binding is S0's (boss_kresh_rework, SmartAI off, immunity 1977, no faction: he stays 7, s10 #14 B, no
    DamageModifier);
  - the SQL rev writes his four boss emotes (groups 0-3, type 41, 13 values a row) and touches no faction, path or
    SmartAI.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_kresh.py
"""

from __future__ import annotations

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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
HEADER = MODULE_DIR / "KreshLogic.h"
SCRIPT = MODULE_DIR / "boss_kresh_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_kresh_wailing_caverns.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(219520, 219560)
(SHELL, SHELL_H, SLIDE_CAST, RICOCHET_CAST, SLIDE_HIT, SLIDE_LOOK, FLIPPED, QUAKE, QUAKE_LOOK, SPIN_CAST, SPIN_HIT,
 BITE, CHURN, UNBROKEN) = range(219520, 219534)
KRESH = 3653

AURA_TAKEN = 87
AURA_DUMMY = 4
EFFECT_SCHOOL_DAMAGE = 2
RESOLVE = "spell_boss_mechanics_resolve"
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
ATTR5_ALLOW_WHILE_STUNNED = 0x00000008
IMMUNITY_BOSS_STUN = 1977
CREATURE_TEXT_COLUMNS = 13          # SELECT 2026-12-08 (information_schema)


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the section builds in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "wailing_caverns"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "kresh.py"):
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


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _value(effect: dict, key: str):
    return effect.get(key)


class KreshDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == KRESH]
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(SHELL, UNBROKEN + 1)))
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns", {"spell": mine}), [])
        offsets = {int(v) for v in re.findall(r"SPELL_KR_\w+\s*=\s*kSpellSlice\.first \+ (\d+)", _header())}
        self.assertEqual({SHELL + n for n in offsets}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        names = dict(re.findall(r"(SPELL_KR_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        dt = PACKAGE.joinpath("kresh.py").read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {SHELL + int(offset)}\b", name)

    def test_shell_and_window(self):
        n, h = _header_nh("kShellTakenPct")
        for spell_id, pct in ((SHELL, n), (SHELL_H, h)):
            s = self.spells[spell_id]
            e = _effect(s)
            self.assertEqual(int(_value(e, "apply_aura")), AURA_TAKEN)
            self.assertEqual(int(_value(e, "base_points")) + int(_value(e, "die_sides")), int(pct))
            self.assertEqual(int(s.get("dispel") or 0), 0)
            self.assertEqual(int(s.get("mechanic") or 0), 0)
            self.assertEqual(_raw(s, "SpellVisualID_1"), _visual("KR_SHELL"))
        flipped = self.spells[FLIPPED]
        e = _effect(flipped)
        self.assertEqual(int(_value(e, "apply_aura")), AURA_TAKEN)
        self.assertEqual(int(_value(e, "base_points")) + int(_value(e, "die_sides")),
                         int(_header_number("kFlippedTakenPct")))
        self.assertEqual(int(flipped["duration_ms"]), int(_header_number("kFlipMs")))
        self.assertEqual(int(flipped.get("mechanic") or 0), 0)        # never a stun: set 1977 would strip it
        self.assertEqual(int(flipped.get("dispel") or 0), 0)
        self.assertEqual(_raw(flipped, "SpellVisualID_1"), _visual("KR_STUN"))

    def test_bars(self):
        for spell_id, name in ((SLIDE_CAST, "kSlideWindupMs"), (RICOCHET_CAST, "kLegWarnMs"),
                               (SPIN_CAST, "kSpinWarnMs")):
            bar = self.spells[spell_id]
            self.assertEqual(int(bar["cast_time_ms"]), int(_header_number(name)), name)
            self.assertEqual(_raw(bar, "InterruptFlags"), 0)
            self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)
        self.assertTrue(_raw(self.spells[SPIN_CAST], "AttributesEx5") & ATTR5_ALLOW_WHILE_STUNNED)

    def test_hits(self):
        for spell_id in (SLIDE_HIT, SPIN_HIT, CHURN):
            self.assertIn((spell_id, RESOLVE), self.scripts)
        for spell_id in (QUAKE, BITE):
            s = self.spells[spell_id]
            self.assertEqual(int(_value(_effect(s), "type")), EFFECT_SCHOOL_DAMAGE)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertNotIn((spell_id, RESOLVE), self.scripts)
        self.assertEqual(_raw(self.spells[BITE], "DefenseType"), 2)       # melee class
        self.assertEqual(_raw(self.spells[SPIN_HIT], "SpellVisualID_1"), _visual("KR_SPIN_SPLASH"))
        self.assertEqual(_raw(self.spells[SLIDE_LOOK], "SpellVisualID_1"), _visual("KR_SLIDE"))
        self.assertEqual(_raw(self.spells[QUAKE_LOOK], "SpellVisualID_1"), _visual("KR_QUAKE"))

    def test_unbroken(self):
        s = self.spells[UNBROKEN]
        self.assertEqual(int(_value(_effect(s), "apply_aura")), AURA_DUMMY)
        self.assertEqual(_raw(s, "CumulativeAura"), int(_header_number("kUnbrokenAuraMax")))
        self.assertEqual(int(s["duration_ms"]), -1)

    def test_binding(self):
        self.assertEqual(len(self.edits), 1)
        cols = self.edits[0]
        self.assertEqual(cols.get("ScriptName"), "boss_kresh_rework")
        self.assertEqual(cols.get("AIName"), "")
        self.assertEqual(int(cols.get("CreatureImmunitiesId")), IMMUNITY_BOSS_STUN)
        self.assertNotIn("faction", cols)               # s10 #14 B: he stays 7
        self.assertNotIn("DamageModifier", cols)        # his swing is the scripted bite
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_kresh_rework", self.cpp)

    def test_sql_rev(self):
        text = SQL_REV.read_text(encoding="utf-8")
        rows = re.findall(r"^\((3653, \d+, \d+, '(?:[^']|'')*', \d+, .*)\)[,;]$", text, re.M)
        self.assertEqual(len(rows), 4)
        groups = []
        for row in rows:
            values = re.findall(r"'(?:[^']|'')*'|-?\d+", row)
            self.assertEqual(len(values), CREATURE_TEXT_COLUMNS, row)
            groups.append(int(values[1]))
            self.assertEqual(int(values[4]), 41)            # boss emote
        self.assertEqual(groups, [0, 1, 2, 3])
        header_texts = dict(re.findall(r"(EMOTE_KR_\w+)\s*=\s*(\d+)", _header()))
        self.assertEqual(sorted(int(v) for v in header_texts.values()), groups)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 3653;\nINSERT INTO `creature_text`", text)
        for forbidden in ("`faction`", "waypoint", "smart_scripts", "creature_addon", "spawnMask"):
            self.assertNotIn(forbidden, text)


if __name__ == "__main__":
    unittest.main()
