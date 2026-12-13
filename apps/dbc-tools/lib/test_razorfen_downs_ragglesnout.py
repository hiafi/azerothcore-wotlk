"""
Razorfen Downs build WP-D5, Ragglesnout (the rare): source/npcs/razorfen_downs/ragglesnout.py against its C++
(modules/mod-dungeon-bosses src/RazorfenDowns/RagglesnoutLogic.h, RazorfenDownsRework.h) and its SQL rev.

Checks:
  - the seven spells sit in his slice (221880-221899), RagglesnoutLogic.h names the same ids at the same count, and the
    slice and the unused creature id are the shared header's;
  - Shadow Bolt: a 3 s Shadow cast at the header's length, 40 yd, kickable (InterruptFlags 15, silence prevention), an
    exact script amount (base point 0, DieSides 0) that ignores caster modifiers;
  - Heal: a 3 s Holy HEAL_PCT on himself at the header's percent (10, the script's base point), kickable; Heal and
    Shadow Bolt are different schools (rule 124);
  - Shadow Word: Pain: a Magic periodic Shadow damage aura of the header's length and tick, 2% normal and 4% heroic in
    hundredths through the kit's spell_dungeon_refflat_periodic, number-free aura text;
  - Dominate Mind: the mark is a Magic dummy debuff that outlasts the ring's warning (and still holds when it
    lands), V's SV 7645, not kickable, number-free text; the seizure is a 2 s stun; the burst is the resolve
    copy (Shadow); the look wears V's shadow burst;
  - the boss row is S0's binding alone (the one creature_template_columns call);
  - the SQL rev writes creature_text_sql(7354, TEXTS, TEXT_COMMENT) (whitespace aside) and touches nothing else;
  - the text is a boss emote (type 41, "%s ...") for the group the header names.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_ragglesnout.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
HEADER = MODULE_DIR / "RagglesnoutLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenDownsRework.h"
CPP = MODULE_DIR / "boss_ragglesnout_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_ragglesnout_razorfen_downs.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_downs"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(221880, 221900)
BOLT, HEAL, PAIN, MARK, SEIZED, BURST, LOOK = range(221880, 221887)
BOSS = 7354

SCHOOL_HOLY = 2
SCHOOL_SHADOW = 32
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
EFFECT_HEAL_PCT = 136
AURA_PERIODIC_DAMAGE = 3
AURA_DUMMY = 4
AURA_MOD_STUN = 12
DISPEL_MAGIC = 1
MECHANIC_STUN = 12
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ANY = 25


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_downs"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "ragglesnout.py"):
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
    """_common.py alone (no relative imports), for creature_text_sql and aura_text."""
    spec = importlib.util.spec_from_file_location("rfd_d5_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """ragglesnout.py's TEXTS and TEXT_COMMENT, read from its source (the file needs the registry to import)."""
    common = _common()
    src = (PACKAGE / "ragglesnout.py").read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    namespace = {"boss_emote": common.boss_emote}
    exec(src[start:], namespace)  # noqa: S102 - our own declaration file
    return common, namespace["TEXTS"], namespace["TEXT_COMMENT"]


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _raw_text(spell: dict, column: str) -> str:
    return str((spell.get("raw_overrides") or {}).get(column, "") or "")


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    """A constant of the header's Tune namespace: `kName = 3000;` or `kName = 8.f;`."""
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _header_pair(name: str) -> tuple[float, float]:
    """An NH constant: `kName{ 10.f, 20.f }`."""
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


class RagglesnoutDeclarationTest(unittest.TestCase):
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
        cls.common = _common()

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(BOLT, LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_downs", {"spell": mine}), [])
        ids = {int(v) for v in re.findall(r"\bSPELL_RG_\w+\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}
        self.assertEqual({221880 + n for n in ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsRagglesnout{ 221880, 221899 }", shared)
        self.assertRegex(shared, r"NPC_RAGGLESNOUT\s*=\s*7354")
        dt = PACKAGE.joinpath("ragglesnout.py").read_text(encoding="utf-8")
        for name, value in (("shadow_bolt", BOLT), ("heal", HEAL), ("pain", PAIN), ("mark", MARK),
                            ("seized", SEIZED), ("burst", BURST), ("burst_look", LOOK)):
            self.assertRegex(dt, rf"\b{name}_{value}\s*=", name)
        order = [("SPELL_RG_SHADOW_BOLT", 0), ("SPELL_RG_HEAL", 1), ("SPELL_RG_PAIN", 2), ("SPELL_RG_MARK", 3),
                 ("SPELL_RG_SEIZED", 4), ("SPELL_RG_BURST", 5), ("SPELL_RG_BURST_LOOK", 6)]
        for name, offset in order:
            self.assertRegex(_header(), rf"\b{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)

    def test_shadow_bolt(self):
        s = self.spells[BOLT]
        self.assertEqual(int(s["school"]), SCHOOL_SHADOW)
        self.assertEqual(int(s["cast_time_ms"]), int(_header_number("kBoltCastMs")))
        self.assertGreaterEqual(int(s["cast_time_ms"]), 1500)               # rule 7
        self.assertEqual(float(s["range_yards"]), 40.0)
        self.assertEqual(_raw(s, "InterruptFlags"), 15)                     # kickable
        self.assertEqual(_raw(s, "PreventionType"), 1)
        e = _effect(s)
        self.assertEqual(int(e["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual((int(e["base_points"]), int(e["die_sides"])), (0, 0))      # the script's exact amount
        self.assertTrue(e.get("_potency_excluded"))
        self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertEqual(_raw(s, "SpellVisualID_1"), 64)

    def test_heal(self):
        s = self.spells[HEAL]
        self.assertEqual(int(s["school"]), SCHOOL_HOLY)
        self.assertEqual(int(s["cast_time_ms"]), int(_header_number("kHealCastMs")))
        self.assertGreaterEqual(int(s["cast_time_ms"]), 1500)
        self.assertEqual(_raw(s, "InterruptFlags"), 15)
        self.assertEqual(_raw(s, "PreventionType"), 1)
        e = _effect(s)
        self.assertEqual(int(e["type"]), EFFECT_HEAL_PCT)
        self.assertEqual(int(e["base_points"]), int(_header_pair("kHealPct")[0]))
        self.assertEqual(int(e["die_sides"]), 0)
        self.assertEqual(int(e["implicit_target_a"]), TARGET_UNIT_CASTER)    # on himself
        self.assertTrue(e.get("_potency_excluded"))
        # rule 124: his two bars are in different schools, so one kick never locks the other.
        self.assertNotEqual(int(s["school"]), int(self.spells[BOLT]["school"]))
        self.assertEqual(_raw(s, "SpellVisualID_1"), 135)

    def test_pain(self):
        s = self.spells[PAIN]
        self.assertEqual(int(s["school"]), SCHOOL_SHADOW)
        self.assertEqual(int(s["dispel"]), DISPEL_MAGIC)
        self.assertTrue(int(s["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(int(s["duration_ms"]), int(_header_number("kPainDurationMs")))
        e = _effect(s)
        self.assertEqual(int(e["type"]), EFFECT_APPLY_AURA)
        self.assertEqual(int(e["apply_aura"]), AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(e["amplitude"]), int(_header_number("kPainTickMs")))
        normal, heroic = _header_pair("kPainPct")
        # The kit's tick: the shown value on normal (BasePoints + 1 as stored), EffectMiscValueB on heroic.
        self.assertEqual(int(e["base_points"]) + int(e["die_sides"]), int(normal * 100))
        self.assertEqual(_raw(s, "EffectMiscValueB_1"), int(heroic * 100))
        self.assertIn((PAIN, "spell_dungeon_refflat_periodic"), self.scripts)
        self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertEqual(_raw(s, "InterruptFlags"), 0)
        self.assertEqual(_raw(s, "SpellVisualID_1"), 71)
        self.common.aura_text(_raw_text(s, "AuraDescription_Lang_enUS"))

    def test_the_mark(self):
        s = self.spells[MARK]
        self.assertEqual(int(s["school"]), SCHOOL_SHADOW)
        self.assertEqual(int(s["dispel"]), DISPEL_MAGIC)                     # a dispel inside the warning is the reward
        self.assertTrue(int(s["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertTrue(int(s["attributes"]) & ATTR0_NO_IMMUNITIES)
        self.assertEqual(int(s["duration_ms"]), int(_header_number("kMarkAuraMs")))
        # The carrier still holds the aura when the ring lands.
        self.assertGreater(int(s["duration_ms"]), int(_header_number("kMarkWarnMs")))
        self.assertGreaterEqual(int(_header_number("kMarkWarnMs")), 1500)    # rule 7
        e = _effect(s)
        self.assertEqual(int(e["apply_aura"]), AURA_DUMMY)
        self.assertEqual(int(e["implicit_target_a"]), TARGET_UNIT_TARGET_ANY)
        self.assertEqual(_raw(s, "InterruptFlags"), 0)                       # an emote and a debuff, never a bar
        self.assertEqual(int(s["cast_time_ms"]), 0)
        self.assertEqual(_raw(s, "SpellVisualID_1"), _visual_value("RG_DOMINATE"))
        self.common.aura_text(_raw_text(s, "AuraDescription_Lang_enUS"))
        self.assertFalse(re.search(r"[0-9$]", _raw_text(s, "AuraDescription_Lang_enUS")))

    def test_the_seizure(self):
        s = self.spells[SEIZED]
        self.assertEqual(int(s["duration_ms"]), int(_header_number("kSeizeMs")))
        self.assertLessEqual(int(s["duration_ms"]), 2000)                    # the loss-of-control limit
        self.assertEqual(int(s["mechanic"]), MECHANIC_STUN)
        self.assertEqual(int(s["dispel"]), 0)
        e = _effect(s)
        self.assertEqual(int(e["apply_aura"]), AURA_MOD_STUN)
        self.assertEqual(int(e["mechanic"]), MECHANIC_STUN)
        self.assertEqual(_raw(s, "SpellVisualID_1"), _visual_value("RG_DOMINATE"))
        self.common.aura_text(_raw_text(s, "AuraDescription_Lang_enUS"))

    def test_the_burst_and_its_look(self):
        burst = self.spells[BURST]
        self.assertEqual(int(burst["school"]), SCHOOL_SHADOW)
        self.assertEqual(int(_effect(burst)["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertIn((BURST, "spell_boss_mechanics_resolve"), self.scripts)
        look = self.spells[LOOK]
        self.assertEqual(_raw(look, "SpellVisualID_1"), _visual_value("RG_SHADOW_BURST"))
        self.assertEqual(int(_effect(look)["implicit_target_a"]), TARGET_UNIT_CASTER)
        self.assertEqual(int(_effect(look)["type"]), 3)                      # DUMMY
        self.assertEqual(_visual_value("RG_SHADOW_BURST"), 94150)

    def test_the_boss_row_is_s0s_binding_alone(self):
        edits = self.edits[BOSS]
        self.assertEqual(len(edits), 1, "one creature_template_columns call per entry")
        e = edits[0]
        self.assertEqual(e["ScriptName"], "boss_ragglesnout_rework")
        self.assertEqual(e["AIName"], "")
        self.assertEqual(float(e["HealthModifier"]), 82.475)
        self.assertEqual(int(e["CreatureImmunitiesId"]), 1977)
        self.assertEqual(float(e["detection_range"]), 12.0)
        self.assertNotIn(BOSS, self.creatures)                               # no new row: his stock template stays
        self.assertNotIn("faction", e)
        self.assertNotIn("DamageModifier", e)

    def test_nothing_outside_the_slice(self):
        dt = PACKAGE.joinpath("ragglesnout.py").read_text(encoding="utf-8")
        for spell_id in re.findall(r"\bid=(\d+)", dt):
            self.assertIn(int(spell_id), SLICE)
        for spell_id in re.findall(r"\b(22\d{4})\b", dt):       # every 22xxxx id the file names is his
            self.assertIn(int(spell_id), SLICE)


class RagglesnoutCppTest(unittest.TestCase):
    def test_the_header_and_the_dt_file_agree(self):
        dt = PACKAGE.joinpath("ragglesnout.py").read_text(encoding="utf-8")
        pairs = (("BOLT_CAST_MS", "kBoltCastMs"), ("HEAL_CAST_MS", "kHealCastMs"), ("PAIN_MS", "kPainDurationMs"),
                 ("PAIN_TICK_MS", "kPainTickMs"), ("MARK_MS", "kMarkAuraMs"), ("SEIZE_MS", "kSeizeMs"))
        for py, cpp in pairs:
            match = re.search(rf"^{py} = (\d+)", dt, flags=re.M)
            self.assertTrue(match, py)
            self.assertEqual(int(match.group(1)), int(_header_number(cpp)), py)
        match = re.search(r"^HEAL_PCT = (\d+)", dt, flags=re.M)
        self.assertEqual(int(match.group(1)), int(_header_pair("kHealPct")[0]))
        match = re.search(r"^PAIN_PCT_HUNDREDTHS = (\d+)", dt, flags=re.M)
        self.assertEqual(int(match.group(1)), int(_header_pair("kPainPct")[0] * 100))
        match = re.search(r"^PAIN_PCT_HUNDREDTHS_HEROIC = (\d+)", dt, flags=re.M)
        self.assertEqual(int(match.group(1)), int(_header_pair("kPainPct")[1] * 100))

    def test_the_script_sets_the_amounts_the_dt_file_leaves_to_it(self):
        text = CPP.read_text(encoding="utf-8")
        # The bolt and the heal carry their base point from the bar latch; the kit's script prices Pain's tick.
        self.assertIn("DungeonKit::RefFlatOn(me, victim, Tune::kBoltPct(_heroic))", text)
        self.assertIn("int32 const pct = int32(Tune::kHealPct(_heroic));", text)
        self.assertIn("SPELL_RG_PAIN, true", text)


class RagglesnoutTextTest(unittest.TestCase):
    def test_the_text_is_a_boss_emote(self):
        common, texts, comment = _texts()
        self.assertEqual(len(texts), 1)
        t = texts[0]
        self.assertEqual(t["type"], 41)
        self.assertTrue(t["text"].startswith("%s "))
        self.assertIn("$N", t["text"])
        groups = dict(re.findall(r"(EMOTE_\w+)\s*=\s*(\d+),", _header()))
        self.assertEqual(sorted(int(v) for v in groups.values()), [t["group"]])
        self.assertEqual(comment, "Ragglesnout (Razorfen Downs build D5)")
        self.assertEqual(int(_header_number("kTextCount")), len(texts))


class RagglesnoutSqlTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_texts_are_the_helpers_output(self):
        common, texts, comment = _texts()
        sql = common.creature_text_sql(BOSS, texts, comment)
        rendered = [" ".join(s.split()) for s in sql.split(";\n") if s.strip()]
        mine = [s for s in self.statements if "`creature_text`" in s]
        self.assertEqual(mine, rendered)

    def test_nothing_else_is_touched(self):
        for s in self.statements:
            self.assertTrue(s.startswith(("DELETE FROM `creature_text` ", "INSERT INTO `creature_text` ")), s[:60])
        body = " ".join(self.statements)
        for forbidden in ("creature_template", "smart_scripts", "waypoint", "creature_addon", "faction",
                          "`creature` ", "spawnMask"):
            self.assertNotIn(forbidden, body)
        self.assertNotIn("\t", self.text)
        self.assertTrue(self.text.endswith("\n"))
        for line in self.text.splitlines():
            self.assertLessEqual(len(line), 120, line)
            self.assertEqual(line, line.rstrip(), line)

    def test_the_insert_column_count(self):
        insert = next(s for s in self.statements if s.startswith("INSERT INTO `creature_text` "))
        match = re.match(r"INSERT INTO `creature_text` \(([^)]*)\) VALUES \((.*)\)$", insert)
        self.assertTrue(match)
        self.assertEqual(len(match.group(1).split(",")), 13)                  # the live table's 13 columns


if __name__ == "__main__":
    unittest.main()
