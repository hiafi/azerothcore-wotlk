"""
Razorfen Downs build WP-D3, Mordresh Fire Eye: source/npcs/razorfen_downs/mordresh_fire_eye.py against its C++
(modules/mod-dungeon-bosses src/RazorfenDowns/MordreshLogic.h, RazorfenDownsRework.h) and its SQL rev.

Checks:
  - the eleven spells sit in his slice (221760-221819), MordreshLogic.h names the same ids at the same count;
  - Fireball: a 2.5 s Fire cast at the header's length, kickable (InterruptFlags 15, silence prevention), no line of
    sight needed, the swing timer left alone; the mark a clock that outlasts the bar; the own hit an exact script
    amount that ignores caster modifiers; the splash the resolve copy (Fire);
  - Fire Nova: the 2 s bar at the header's length, not kickable and Physical (never the Fireball's school, rule 124);
    the nova the resolve copy (Fire) wearing V's SV 963; no stock spell (12466, 12470) is redeclared;
  - Bone Burst: the resolve copy (Fire); the look V's SV 94143; On Fire a lasting dummy aura with V's SV 4101; Rise
    and the step V's looks;
  - the flock's templates: undead, faction 152, level 37, KillCredit1 7343 (s7 #40 A), no XP, both assist flags, the
    script names the C++ registers, the normal health the header's (warrior 37 base 1,336), the looks V's; the
    stalker a helper with the invisible look;
  - the boss row is S0's binding alone;
  - the SQL rev writes creature_text_sql for 7357 and 301980 (whitespace aside) and touches nothing else; the groups
    are the header's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_mordresh_fire_eye.py
"""

from __future__ import annotations

import importlib.util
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
HEADER = MODULE_DIR / "MordreshLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenDownsRework.h"
CPP = MODULE_DIR / "boss_mordresh_fire_eye_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_mordresh_fire_eye_razorfen_downs.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_downs"
DT_FILE = PACKAGE / "mordresh_fire_eye.py"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(221760, 221820)
FIREBALL, MARK, HIT, SPLASH, NOVA_BAR, NOVA, STEP, ON_FIRE, BURST, BURST_LOOK, RISE = range(221760, 221771)
BOSS = 7357
FAITHFUL, FLAMING, STALKER = 301979, 301980, 301981
SPLINTERBONE = 7343
WARRIOR_37_BASE_HEALTH = 1336

SCHOOL_NORMAL = 1
SCHOOL_FIRE = 4
EFFECT_DUMMY = 3
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
AURA_DUMMY = 4
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
FLAGS_EXTRA_NO_XP = 0x40
FLAGS_EXTRA_ASSIST = 0x02000000 | 0x04000000
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_downs"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "mordresh_fire_eye.py"):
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
    spec = importlib.util.spec_from_file_location("rfd_d3_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """The DT file's text lists, read from its source (the file needs the registry to import)."""
    common = _common()
    src = DT_FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    namespace = {"yell": common.yell, "say": common.say, "TEXT_TYPE_EMOTE": common.TEXT_TYPE_EMOTE}
    exec(src[start:], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _header_pair(name: str) -> tuple[float, float]:
    match = re.search(rf"\b{name}\s*\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _visual_value(name: str) -> int:
    """V's `name = <expr>` in _visuals.py, resolved through its own simple aliases."""
    text = VISUALS.read_text(encoding="utf-8")
    values: dict[str, int] = {}
    for key, value in re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_0-9]+|\d+)\b", text, flags=re.M):
        values[key] = int(value) if value.isdigit() else value  # type: ignore[assignment]
    value = values[name]
    while isinstance(value, str):
        value = values[value]
    return int(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class MordreshDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.all_spells = {int(e["id"]) for e in reg.spells}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {}
        for e in reg.creature_template_models:
            cls.models.setdefault(int(e["CreatureID"]), []).append(e)

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(FIREBALL, RISE + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_downs", {"spell": mine}), [])
        ids = {int(v) for v in re.findall(r"\bSPELL_MO_\w+\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}
        self.assertEqual({221760 + n for n in ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        self.assertNotIn(12466, self.all_spells)                             # s7 #30: the stock spells stay stock
        self.assertNotIn(12470, self.all_spells)

    def test_fireball(self):
        bar = self.spells[FIREBALL]
        self.assertEqual(int(bar["school"]), SCHOOL_FIRE)
        self.assertEqual(int(bar["cast_time_ms"]), int(_header_number("kFireballCastMs")))
        self.assertEqual(_raw(bar, "InterruptFlags"), 15)
        self.assertEqual(_raw(bar, "PreventionType"), 1)
        self.assertTrue(_raw(bar, "AttributesEx2") & ATTR2_IGNORE_LINE_OF_SIGHT)
        self.assertTrue(_raw(bar, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)
        self.assertEqual(int(_effect(bar)["type"]), EFFECT_DUMMY)
        self.assertEqual(_raw(bar, "SpellVisualID_1"), _visual_value("MO_FIREBALL"))
        self.assertEqual(_visual_value("MO_FIREBALL"), 516)
        mark = self.spells[MARK]
        self.assertGreater(int(mark["duration_ms"]), int(_header_number("kFireballCastMs")))
        self.assertTrue(int(mark["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertIsNone(re.search(r"[0-9$]", str((mark.get("raw_overrides") or {}).get("AuraDescription_Lang_enUS",
                                                                                         ""))))
        hit = self.spells[HIT]
        self.assertEqual(int(hit["school"]), SCHOOL_FIRE)
        self.assertEqual(int(_effect(hit)["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(int(_effect(hit)["base_points"]), 0)
        self.assertEqual(int(_effect(hit)["die_sides"]), 0)
        self.assertEqual(int(_effect(hit)["implicit_target_a"]), TARGET_UNIT_TARGET_ENEMY)
        self.assertTrue(_raw(hit, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertEqual(_raw(hit, "InterruptFlags"), 0)
        splash = self.spells[SPLASH]
        self.assertEqual(int(splash["school"]), SCHOOL_FIRE)
        self.assertIn((SPLASH, RESOLVE_SCRIPT), self.scripts)

    def test_fire_nova(self):
        bar = self.spells[NOVA_BAR]
        self.assertEqual(int(bar["cast_time_ms"]), int(_header_number("kNovaCastMs")))
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)
        self.assertEqual(_raw(bar, "PreventionType"), 0)
        self.assertEqual(int(bar["school"]), SCHOOL_NORMAL)
        self.assertNotEqual(int(bar["school"]), int(self.spells[FIREBALL]["school"]))     # rule 124
        self.assertTrue(_raw(bar, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)
        self.assertEqual(int(_effect(bar)["implicit_target_a"]), TARGET_UNIT_CASTER)
        nova = self.spells[NOVA]
        self.assertEqual(int(nova["school"]), SCHOOL_FIRE)
        self.assertIn((NOVA, RESOLVE_SCRIPT), self.scripts)
        self.assertEqual(_raw(nova, "SpellVisualID_1"), _visual_value("MO_NOVA"))
        self.assertEqual(_visual_value("MO_NOVA"), 963)

    def test_bone_burst_and_the_looks(self):
        burst = self.spells[BURST]
        self.assertEqual(int(burst["school"]), SCHOOL_FIRE)
        self.assertIn((BURST, RESOLVE_SCRIPT), self.scripts)
        for spell_id, visual in ((BURST_LOOK, "MO_BONE_BURST"), (STEP, "MO_BLINK"), (RISE, "MO_RISE")):
            look = self.spells[spell_id]
            self.assertEqual(_raw(look, "SpellVisualID_1"), _visual_value(visual), visual)
            self.assertEqual(int(_effect(look)["type"]), EFFECT_DUMMY)
            self.assertEqual(int(_effect(look)["implicit_target_a"]), TARGET_UNIT_CASTER)
        self.assertEqual(_visual_value("MO_BONE_BURST"), 94143)
        fire = self.spells[ON_FIRE]
        self.assertEqual(int(fire["duration_ms"]), -1)
        self.assertEqual(int(_effect(fire)["type"]), EFFECT_APPLY_AURA)
        self.assertEqual(int(_effect(fire)["apply_aura"]), AURA_DUMMY)
        self.assertEqual(_raw(fire, "SpellVisualID_1"), _visual_value("MO_ON_FIRE"))
        # Only the three hits are resolve copies; nothing else carries a script.
        self.assertEqual({s for s, _ in self.scripts}, {SPLASH, NOVA, BURST})

    def test_the_flock(self):
        for entry, script, health in ((FAITHFUL, "npc_rfd_faithful_skeleton_rework", "kFaithfulHealth"),
                                      (FLAMING, "npc_rfd_flaming_skeleton_rework", "kFlamingHealth")):
            row = self.creatures[entry]
            self.assertEqual(row["ScriptName"], script)
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", CPP.read_text(encoding="utf-8"))
            self.assertEqual(row["AIName"], "")
            self.assertEqual(int(row["faction"]), 152)
            self.assertEqual(int(row["type"]), 6)
            self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (37, 37))
            self.assertEqual(int(row["unit_class"]), 1)
            self.assertEqual(int(row["KillCredit1"]), SPLINTERBONE)
            self.assertTrue(int(row["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(int(row["flags_extra"]) & FLAGS_EXTRA_ASSIST, FLAGS_EXTRA_ASSIST)
            self.assertEqual(int(row["lootid"]), 0)
            built = math.ceil(WARRIOR_37_BASE_HEALTH * float(row["HealthModifier"]) - 1e-6)
            normal = _header_pair(health)[0]
            self.assertGreaterEqual(built, normal)
            self.assertLessEqual(built, normal + 5)
        self.assertEqual(int(self.creatures[FLAMING]["dmgschool"]), 2)                       # Fire melee
        stalker = self.creatures[STALKER]
        self.assertEqual(stalker["ScriptName"], "")
        self.assertTrue(int(stalker["unit_flags"]) & 0x02000000)                            # not selectable
        self.assertTrue(int(stalker["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertNotIn("difficulty_entry_1", {k for k, v in stalker.items() if v not in (0, "0", None)})
        looks = {entry: [int(m["CreatureDisplayID"]) for m in self.models.get(entry, [])]
                 for entry in (FAITHFUL, FLAMING, STALKER)}
        self.assertEqual(looks[FAITHFUL], [_visual_value("DISPLAY_SKELETON_1")])
        self.assertEqual(looks[FLAMING], [_visual_value("DISPLAY_SKELETON_3")])
        self.assertEqual(looks[STALKER], [_visual_value("DISPLAY_INVISIBLE_STALKER")])

    def test_the_boss_row_is_s0s_binding_alone(self):
        edits = self.edits[BOSS]
        self.assertEqual(len(edits), 1, "one creature_template_columns call per entry")
        e = edits[0]
        self.assertEqual(e["ScriptName"], "boss_mordresh_fire_eye_rework")
        self.assertEqual(e["AIName"], "")
        self.assertEqual(float(e["HealthModifier"]), 90.722)
        self.assertEqual(int(e["CreatureImmunitiesId"]), 1977)
        self.assertNotIn(BOSS, self.creatures)
        for column in ("faction", "DamageModifier", "minlevel", "maxlevel", "rank"):
            self.assertNotIn(column, e)

    def test_nothing_outside_the_slice(self):
        dt = DT_FILE.read_text(encoding="utf-8")
        for spell_id in re.findall(r"\bid=(\d+)", dt):
            self.assertIn(int(spell_id), SLICE)
        for spell_id in re.findall(r"\b(22\d{4})\b", dt):
            self.assertIn(int(spell_id), SLICE)
        for entry in re.findall(r"\b(30\d{4})\b", dt):
            self.assertIn(int(entry), (FAITHFUL, FLAMING, STALKER))


class MordreshHeaderTest(unittest.TestCase):
    def test_the_header_and_the_dt_file_agree(self):
        dt = DT_FILE.read_text(encoding="utf-8")
        for py, cpp in (("FIREBALL_CAST_MS", "kFireballCastMs"), ("NOVA_CAST_MS", "kNovaCastMs")):
            match = re.search(rf"^{py} = (\d+)", dt, flags=re.M)
            self.assertTrue(match, py)
            self.assertEqual(int(match.group(1)), int(_header_number(cpp)), py)
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kCreaturesMordresh{ 301979, 301981 }", shared)
        self.assertIn("kSpellsMordresh{ 221760, 221819 }", shared)
        self.assertEqual(int(re.search(r"kBaseHealthWarrior37 = (\d+);", shared).group(1)), WARRIOR_37_BASE_HEALTH)


class MordreshTextTest(unittest.TestCase):
    def test_the_texts_match_the_header(self):
        _, ns = _texts()
        groups = dict(re.findall(r"\b((?:SAY|YELL)_MO_\w+)\s*=\s*(\d+),", _header()))
        self.assertEqual([t["group"] for t in ns["TEXTS"]], [int(groups["YELL_MO_DEATH"])])
        self.assertEqual(ns["TEXTS"][0]["type"], 14)
        self.assertEqual([t["group"] for t in ns["STOCK_TEXTS"]],
                         sorted(int(groups[k]) for k in groups if k != "YELL_MO_DEATH"))
        emote = int(re.search(r"EMOTE_FS_LIT = (\d+);", _header()).group(1))
        self.assertEqual([t["group"] for t in ns["FLAMING_TEXTS"]], [emote])
        self.assertEqual(ns["FLAMING_TEXTS"][0]["type"], 16)
        self.assertTrue(ns["FLAMING_TEXTS"][0]["text"].startswith("%s "))
        self.assertEqual(int(_header_number("kSermonLines")), 3)


class MordreshSqlTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_texts_are_the_helpers_output(self):
        common, ns = _texts()
        sql = (common.creature_text_sql(BOSS, ns["TEXTS"], ns["TEXT_COMMENT"])
               + common.creature_text_sql(FLAMING, ns["FLAMING_TEXTS"], ns["FLAMING_TEXT_COMMENT"]))
        rendered = [" ".join(s.split()) for s in sql.split(";\n") if s.strip()]
        self.assertEqual(self.statements, rendered)

    def test_nothing_else_is_touched(self):
        for s in self.statements:
            self.assertTrue(s.startswith(("DELETE FROM `creature_text` ", "INSERT INTO `creature_text` ")), s[:60])
        body = " ".join(self.statements)
        for forbidden in ("creature_template", "smart_scripts", "waypoint", "creature_addon", "`creature` ",
                          "GroupID` IN (0", "7357 AND `GroupID` = 0", "7357 AND `GroupID` = 3"):
            self.assertNotIn(forbidden, body)
        self.assertNotIn("\t", self.text)
        self.assertTrue(self.text.endswith("\n"))
        for line in self.text.splitlines():
            self.assertLessEqual(len(line), 120, line)
            self.assertEqual(line, line.rstrip(), line)

    def test_the_insert_column_count(self):
        for insert in (s for s in self.statements if s.startswith("INSERT INTO `creature_text` ")):
            match = re.match(r"INSERT INTO `creature_text` \(([^)]*)\) VALUES \((.*)\)$", insert)
            self.assertTrue(match)
            self.assertEqual(len(match.group(1).split(",")), 13)              # the live table's 13 columns
            self.assertEqual(len(re.findall(r"'(?:[^']|'')*'|[^,]+", match.group(2))), 13)


if __name__ == "__main__":
    unittest.main()
