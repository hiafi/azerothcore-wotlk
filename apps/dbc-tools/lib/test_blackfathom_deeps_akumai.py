"""
Blackfathom Deeps build WP-D8, Aku'mai: source/npcs/blackfathom_deeps/akumai.py against its C++ (modules/
mod-dungeon-bosses src/BlackfathomDeeps/AkumaiLogic.h, boss_akumai_rework.cpp) and its SQL rev
(data/sql/updates/pending_db_world/rev_akumai_blackfathom_deeps.sql).
Checks:
  - the spells sit in Aku'mai's slice (221420-221434 of 221420-221479) and AkumaiLogic.h names the same ids at the same
    offsets and the same count; the creatures are 301950, 301951 and 301954 on every side;
  - the kick table: nothing of hers is kickable (the Blast and the Cloud bars are InterruptFlags 0 and PreventionType
    0), the bar lengths are the header's; nothing is dispellable (Corrosion is washed only);
  - the registry hits are resolve copies; the Corrosion tick is a script hit that ignores caster modifiers; the looks
    carry WP-V's AK_ ids; the lob is the Gnomeregan destination missile at the header's speed;
  - Corrosion stacks to 255, lasts until washed, cannot be canceled, ends with a map change;
  - the boss's binding is S0's (one edit, no faction, no DamageModifier); the pool and the puddle are kit helpers with
    no XP; the pool's disc is V's at the header's radius; the globule is bound to the script the .cpp registers, at
    the normal health, slow; the dark pool display is the same on both sides;
  - the texts: four boss emotes, number-free, the groups the header names; the rev is creature_text_sql's, whitespace
    aside, and counts its values against the live 13 columns.
Run directly:
    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_akumai.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
HEADER = MODULE_DIR / "AkumaiLogic.h"
SHARED_HEADER = MODULE_DIR / "BlackfathomDeepsRework.h"
SOURCE = MODULE_DIR / "boss_akumai_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_akumai_blackfathom_deeps.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps"
DT_FILE = PACKAGE / "akumai.py"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(221420, 221480)
(BLAST, BLAST_HIT, BLAST_LOOK, CORROSION, CORROSION_TICK, BITE, CLOUD, CLOUD_LOOK, SPIT_LOB, SPIT_HIT, PUDDLE_HIT,
 PUDDLE_LOOK, BURST_HIT, BLAST_MARK, BURST_LOOK) = range(221420, 221435)
AKUMAI = 4829
POOL = 301950
GLOBULE = 301951
PUDDLE = 301954

SCHOOL_NATURE = 8                   # the spell row keeps the school mask
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
EFFECT_DUMMY = 3
RESOLVE = "spell_boss_mechanics_resolve"
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR0_CANT_CANCEL = 0x80000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
TARGET_DEST_DEST = 87
TARGET_FLAG_DEST_LOCATION = 0x40
WARRIOR_24_BASE = 651               # creature_classlevelstats basehp0 (SELECT 2026-12-11)
CREATURE_TEXT_COLUMNS = 13          # the live table (SELECT 2026-12-10, S0)


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "blackfathom_deeps"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", DT_FILE.name):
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
    spec = importlib.util.spec_from_file_location("bfd_common_akumai", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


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
    while not value.isdigit():          # an alias (AK_SPIT = SHIPPED_ARCING_GLOB)
        value = values[value]
    return int(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _school(spell: dict) -> int:
    return int(spell["school"])


def _statements(text: str) -> list[str]:
    text = re.sub(r"^--.*$", "", text, flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class AkumaiDeclarationTest(unittest.TestCase):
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
        cls.dt = DT_FILE.read_text(encoding="utf-8")
        cls.source = SOURCE.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(BLAST, BURST_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("blackfathom_deeps",
                                                      {"spell": mine, "creature": [POOL, GLOBULE, PUDDLE]}), [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({BLAST + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for name, offset in names.items():
            self.assertRegex(self.dt, rf"\b{name} = {BLAST + int(offset)}\b", name)
        self.assertRegex(self.dt, rf"\bSPELLS_USED = {len(mine)}\b")
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsAkumai{ 221420, 221479 }", shared)
        self.assertIn("kCreaturesAkumai{ 301950, 301956 }", shared)
        offsets = dict(re.findall(r"(NPC_\w+)\s*=\s*BlackfathomDeepsRework::kCreaturesAkumai\.first \+ (\d+)",
                                  _header()))
        self.assertEqual(int(offsets["NPC_CLEANSING_POOL"]), POOL - 301950)
        self.assertEqual(int(offsets["NPC_CORROSIVE_GLOBULE"]), GLOBULE - 301950)
        self.assertEqual(int(offsets["NPC_SPIT_PUDDLE"]), PUDDLE - 301950)
        for name, entry in (("NPC_CLEANSING_POOL", POOL), ("NPC_CORROSIVE_GLOBULE", GLOBULE),
                            ("NPC_SPIT_PUDDLE", PUDDLE)):
            self.assertIn(f"{name} = {entry}", self.dt)

    def test_kick_table(self):
        for spell_id, cast in ((BLAST, "kBlastMarkMs"), (CLOUD, "kCloudCastMs")):
            s = self.spells[spell_id]
            self.assertEqual(_school(s), SCHOOL_NATURE, spell_id)
            self.assertEqual(_raw(s, "InterruptFlags"), 0, spell_id)
            self.assertEqual(_raw(s, "PreventionType"), 0, spell_id)
            self.assertEqual(int(s["cast_time_ms"]), int(_header_number(cast)), spell_id)
        self.assertEqual([i for i, s in self.spells.items() if _raw(s, "InterruptFlags")], [])
        self.assertEqual([i for i, s in self.spells.items() if int(s.get("dispel") or 0)], [])

    def test_hits(self):
        for spell_id in (BLAST_HIT, SPIT_HIT, PUDDLE_HIT, BURST_HIT):
            self.assertIn((spell_id, RESOLVE), self.scripts)
            self.assertEqual(_school(self.spells[spell_id]), SCHOOL_NATURE, spell_id)
        tick = self.spells[CORROSION_TICK]
        self.assertEqual(_school(tick), SCHOOL_NATURE)
        self.assertEqual(int(_effect(tick)["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(int(_effect(tick).get("base_points") or 0), 0)
        self.assertTrue(_raw(tick, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertNotIn((CORROSION_TICK, RESOLVE), self.scripts)

    def test_looks(self):
        for spell_id, name in ((BLAST_LOOK, "AK_BLAST"), (CORROSION, "AK_CORROSION"), (BITE, "AK_CORROSION"),
                               (CLOUD_LOOK, "AK_CLOUD"), (SPIT_LOB, "AK_SPIT"), (PUDDLE_LOOK, "AK_PUDDLE_STATE"),
                               (BURST_LOOK, "AK_CLOUD")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)
        self.assertEqual(_visual("AK_BLAST"), 94052)        # never Razorfen Downs's SV 2619
        lob = self.spells[SPIT_LOB]
        self.assertEqual(int(_effect(lob)["implicit_target_a"]), TARGET_DEST_DEST)
        self.assertEqual(_raw(lob, "Targets"), TARGET_FLAG_DEST_LOCATION)
        self.assertAlmostEqual(float(lob["raw_overrides"]["Speed"]), _header_number("kGlobSpeed"))
        mark = self.spells[BLAST_MARK]
        self.assertEqual(int(mark["duration_ms"]), int(_header_number("kBlastMarkMs")))

    def test_corrosion_stacks(self):
        c = self.spells[CORROSION]
        self.assertEqual(_raw(c, "CumulativeAura"), 255)
        self.assertEqual(int(c["duration_ms"]), -1)
        self.assertEqual(int(c.get("dispel") or 0), 0)
        attrs = int(c.get("attributes") or 0)
        self.assertTrue(attrs & ATTR0_CANT_CANCEL and attrs & ATTR0_NO_IMMUNITIES and attrs & ATTR0_AURA_IS_DEBUFF)
        self.assertTrue(_raw(c, "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP)
        self.assertEqual(int(_effect(c)["type"]), EFFECT_APPLY_AURA)
        # rule 48: the script's ceiling is under the counter's 255
        self.assertLess(_header_number("kStackCeiling"), 255)
        self.assertFalse(re.search(r"[0-9$]", c["raw_overrides"]["AuraDescription_Lang_enUS"]))

    def test_the_file_ends_with_one_newline(self):
        self.assertTrue(self.dt.endswith("\n") and not self.dt.endswith("\n\n"))

    def test_bindings(self):
        self.assertEqual(len(self.edits[AKUMAI]), 1)
        self.assertEqual(self.dt.count("creature_template_columns("), 1)
        boss = self.edits[AKUMAI][0]
        self.assertEqual(boss.get("ScriptName"), "boss_akumai_rework")
        self.assertEqual(boss.get("AIName"), "")
        for column in ("faction", "DamageModifier", "minlevel", "maxlevel", "rank"):
            self.assertNotIn(column, boss)
        for entry in (POOL, PUDDLE):
            helper = self.creatures[entry]
            self.assertEqual(int(helper["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
            self.assertTrue(int(helper["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(int(helper["minlevel"]), 24)
            self.assertEqual(helper.get("ScriptName") or "", "")
        radius = _header_number("kPoolRadiusYd")
        self.assertEqual(int(self.models[POOL]["CreatureDisplayID"]), _visual("DISPLAY_POOL_DISC"))
        self.assertAlmostEqual(float(self.models[POOL]["DisplayScale"]), round(radius / 4.8, 4), places=3)
        self.assertEqual(int(self.models[PUDDLE]["CreatureDisplayID"]), _visual("DISPLAY_INVISIBLE_STALKER"))
        # The globule: the script the .cpp registers, the normal health, slow, no XP, never selectable-flagged.
        globule = self.creatures[GLOBULE]
        self.assertEqual(globule["ScriptName"], "npc_corrosive_globule_rework")
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_corrosive_globule_rework,", self.source)
        self.assertEqual(int(globule["unit_flags"]) & UNIT_FLAGS_HELPER, 0)
        self.assertTrue(int(globule["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        health = math.ceil(WARRIOR_24_BASE * float(globule["HealthModifier"]))
        normal = re.search(r"kGlobuleHealth\{ (\d+), (\d+) \}", _header())
        self.assertTrue(normal)
        self.assertGreaterEqual(health, int(normal.group(1)))
        self.assertLessEqual(health, int(normal.group(1)) + 5)
        self.assertEqual(int(normal.group(2)), 1500)
        self.assertLess(float(globule["speed_run"]), 1.0)
        self.assertEqual(int(self.models[GLOBULE]["CreatureDisplayID"]), _visual("DISPLAY_ACID_GLOBULE"))
        # The dark pool's display: the script's constant is V's void disc.
        found = re.search(r"uint32 constexpr kDisplayDarkPool = (\d+);", self.source)
        self.assertTrue(found)
        self.assertEqual(int(found.group(1)), _visual("DISPLAY_DARK_POOL_DISC"))


class AkumaiTextsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.common = _common()
        cls.dt = DT_FILE.read_text(encoding="utf-8")
        cls.lines = [cls.common.boss_emote(int(g), t)
                     for g, t in re.findall(r"^\s*boss_emote\((\d+), '(.*?)'\),", cls.dt, re.M)]
        cls.comment = re.search(r'^TEXT_COMMENT = "(.*)"$', cls.dt, re.M).group(1)

    def test_the_texts(self):
        self.assertEqual([line["group"] for line in self.lines], [0, 1, 2, 3])
        groups = {int(g) for g in re.findall(r"TEXT_\w+\s*=\s*(\d+),", _header())}
        self.assertEqual(groups, {0, 1, 2, 3})
        for line in self.lines:
            self.assertEqual(line["type"], self.common.TEXT_TYPE_BOSS_EMOTE)
            self.assertTrue(line["text"].startswith("%s "))
            self.assertFalse(re.search(r"[0-9]", line["text"]), line["text"])     # rule 99
            self.assertNotIn("cancel", line["text"].lower())

    def test_the_rev_is_the_rendered_texts(self):
        want = _statements(self.common.creature_text_sql(AKUMAI, self.lines, self.comment))
        got = _statements(SQL_REV.read_text(encoding="utf-8"))
        self.assertEqual(got, want)
        insert = [s for s in got if s.startswith("INSERT")]
        self.assertEqual(len(insert), 1)
        columns = re.search(r"\((.*?)\) VALUES", insert[0]).group(1).split(",")
        self.assertEqual(len(columns), CREATURE_TEXT_COLUMNS)
        for row in re.findall(r"\((4829, .*?)\)(?:,|$)", insert[0]):
            fields = re.findall(r"'(?:[^']|'')*'|[^,\s][^,]*", row)
            self.assertEqual(len(fields), CREATURE_TEXT_COLUMNS, row)
        for line in SQL_REV.read_text(encoding="utf-8").splitlines():
            self.assertLessEqual(len(line), 120)


if __name__ == "__main__":
    unittest.main()
