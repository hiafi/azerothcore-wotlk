"""
Razorfen Downs build WP-D4, Glutton: source/npcs/razorfen_downs/glutton.py against its C++
(modules/mod-dungeon-bosses src/RazorfenDowns/GluttonLogic.h, boss_glutton_rework.cpp) and its SQL rev.

Checks:
  - the nineteen spells sit in his slice (221820-221838 of 221820-221879) and GluttonLogic.h names the same ids at
    the same offsets and the same count; the corpses and the Bile stalker are 301982-301987 on both sides;
  - the kick table (none): Frost Breath is the one bar, Frost, InterruptFlags 0 and PreventionType 0, the header's
    length; nothing in the slice is kickable or dispellable;
  - the registry hits are resolve copies of the right school; Disease Cloud and the bite are script hits that ignore
    caster modifiers and are not resolve-bound; Fattened, Ravenous and Thick Hide carry the header's values and
    stack; the marks outlast the header's warnings; the looks carry WP-V's ids and never Slime Pool's SV 118;
  - the boss row is S0's binding alone; the corpses and the stalker are not-selectable, not-attackable, no-XP
    helpers at level 37 with V's displays;
  - the SQL rev writes creature_text_sql(8567, TEXTS, TEXT_COMMENT) (whitespace aside) and nothing else; the groups
    are the header's; no text says "cancel" (LS N21).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_glutton.py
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
HEADER = MODULE_DIR / "GluttonLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenDownsRework.h"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_glutton_razorfen_downs.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_downs"
DT_FILE = PACKAGE / "glutton.py"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(221820, 221880)
(CLOUD_LOOK, CLOUD_HIT, MEAL_LOOK, ON_THE_MENU, BITE, FATTENED, BILE_LOOK, BILE_HIT, POOL_HIT, POOL_LOOK, GORE_HIT,
 GORE_LOOK, BREATH, BREATH_HIT, SPIT_LOOK, SPIT_HIT, RAVENOUS, THICK_HIDE, BILE_MARK) = range(221820, 221839)
GLUTTON = 8567
CORPSES = range(301982, 301987)
STALKER = 301987
DISPLAY_INVISIBLE_STALKER = 30844
CORPSE_DISPLAYS = {301982: 11383, 301983: 9783, 301984: 6842, 301985: 1065, 301986: 6121}

SCHOOL_PHYSICAL = 1                 # the spell row keeps the school mask
SCHOOL_NATURE = 8
SCHOOL_FROST = 16
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
AURA_MOD_MELEE_HASTE = 138
RESOLVE = "spell_boss_mechanics_resolve"
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
SLIME_POOL_SV = 118


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_downs"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "glutton.py"):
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
    spec = importlib.util.spec_from_file_location("rfd_d4_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """glutton.py's TEXTS and TEXT_COMMENT, read from its source (importing the file needs the registry's columns)."""
    common = _common()
    src = DT_FILE.read_text(encoding="utf-8")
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
    while not value.isdigit():          # an alias (GL_CLOUD = SHIPPED_DREAM_MIST_6)
        value = values[value]
    return int(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _school(spell: dict) -> int:
    return int(spell["school"])


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class GluttonDeclarationTest(unittest.TestCase):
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
        self.assertEqual(mine, list(range(CLOUD_LOOK, BILE_MARK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_downs",
                                                      {"spell": mine, "creature": [*CORPSES, STALKER]}), [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({CLOUD_LOOK + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = DT_FILE.read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {CLOUD_LOOK + int(offset)}\b", name)
        self.assertRegex(dt, rf"\bSPELLS_USED = {len(mine)}\b")
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsGlutton{ 221820, 221879 }", shared)
        self.assertIn("kCreaturesGlutton{ 301982, 301987 }", shared)
        helpers = dict(re.findall(r"(NPC_\w+)\s*=\s*RazorfenDownsRework::kCreaturesGlutton\.first \+ (\d+)",
                                  _header()))
        self.assertEqual({CORPSES[0] + int(n) for n in helpers.values()}, {*CORPSES, STALKER})
        for name, offset in helpers.items():
            self.assertRegex(dt, rf"\b{name} = {CORPSES[0] + int(offset)}\b", name)

    def test_kick_table(self):
        bar = self.spells[BREATH]
        self.assertEqual(_school(bar), SCHOOL_FROST)
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)
        self.assertEqual(_raw(bar, "PreventionType"), 0)
        self.assertEqual(int(bar["cast_time_ms"]), int(_header_number("kAbilityWarnMs")))
        self.assertIn("kBreathCastMs = kAbilityWarnMs;", _header())
        self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)
        self.assertEqual(_raw(bar, "SpellVisualID_1"), _visual("GL_BREATH"))
        # s3.5: no kick and no dispel in the whole slice, and Frost Breath is the only bar.
        self.assertEqual([i for i, s in self.spells.items() if _raw(s, "InterruptFlags")], [])
        self.assertEqual([i for i, s in self.spells.items() if int(s.get("cast_time_ms") or 0)], [BREATH])
        self.assertEqual([i for i, s in self.spells.items() if int(s.get("dispel") or 0)], [])

    def test_hits(self):
        for spell_id, school in ((BILE_HIT, SCHOOL_NATURE), (POOL_HIT, SCHOOL_NATURE), (GORE_HIT, SCHOOL_PHYSICAL),
                                 (BREATH_HIT, SCHOOL_FROST), (SPIT_HIT, SCHOOL_NATURE)):
            self.assertIn((spell_id, RESOLVE), self.scripts)
            self.assertEqual(_school(self.spells[spell_id]), school, spell_id)
        for spell_id, school in ((CLOUD_HIT, SCHOOL_NATURE), (BITE, SCHOOL_PHYSICAL)):
            s = self.spells[spell_id]
            self.assertEqual(_school(s), school)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(int(_effect(s).get("base_points") or 0), 0)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertNotIn((spell_id, RESOLVE), self.scripts)
        self.assertEqual({i for i, name in self.scripts if name == RESOLVE},
                         {BILE_HIT, POOL_HIT, GORE_HIT, BREATH_HIT, SPIT_HIT})

    def test_buffs(self):
        for spell_id, aura, value in ((FATTENED, AURA_MOD_DAMAGE_PERCENT_DONE, _header_number("kFattenedPct")),
                                      (RAVENOUS, AURA_MOD_MELEE_HASTE, _header_number("kRavenousPct")),
                                      (THICK_HIDE, AURA_MOD_DAMAGE_PERCENT_TAKEN, -_header_number("kThickHidePct"))):
            s = self.spells[spell_id]
            e = _effect(s)
            self.assertEqual((int(e["type"]), int(e["apply_aura"])), (EFFECT_APPLY_AURA, aura), spell_id)
            self.assertEqual(int(e["base_points"]), int(value), spell_id)
            self.assertEqual(int(s["duration_ms"]), -1)
            self.assertEqual(_raw(s, "CumulativeAura"), 255)      # ruling 20: no cap (the client's counter)
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                self.assertNotRegex(str((s.get("raw_overrides") or {}).get(column, "")), r"[0-9$]")
        self.assertEqual(int(_header_number("kFattenedPct")), 10)
        self.assertEqual(int(_header_number("kRavenousPct")), 30)
        self.assertEqual(int(_header_number("kThickHidePct")), 15)

    def test_marks(self):
        menu = self.spells[ON_THE_MENU]
        self.assertGreater(int(menu["duration_ms"]), int(_header_number("kFeedWarnMs")))
        mark = self.spells[BILE_MARK]
        self.assertGreater(int(mark["duration_ms"]), int(_header_number("kBileCarryMs")))
        for s in (menu, mark):
            self.assertEqual(int(_effect(s)["apply_aura"]), 4)         # DUMMY: harmless
            self.assertEqual(int(s.get("dispel") or 0), 0)

    def test_looks(self):
        for spell_id, name in ((CLOUD_LOOK, "GL_CLOUD"), (MEAL_LOOK, "GL_MEAL"), (BILE_LOOK, "ID_BILE"),
                               (POOL_LOOK, "ID_BILE_POOL_STATE"), (GORE_LOOK, "TK_CHARGE"), (SPIT_LOOK, "GL_SPIT"),
                               (RAVENOUS, "GL_RAVENOUS"), (THICK_HIDE, "GL_THICK_HIDE")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)
        for spell_id in (CLOUD_LOOK, MEAL_LOOK, POOL_LOOK):
            self.assertEqual(int(self.spells[spell_id]["duration_ms"]), -1)
        # Slime Pool's SV 118 is a one-shot cloud (V): never wired.
        for s in self.spells.values():
            self.assertNotEqual(_raw(s, "SpellVisualID_1"), SLIME_POOL_SV)

    def test_no_cancel_text(self):
        # LS N21: player-facing text never says "cancel".
        for s in self.spells.values():
            raw = s.get("raw_overrides") or {}
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                self.assertNotIn("cancel", str(raw.get(column, "")).lower())
        _, texts, _ = _texts()
        for line in texts:
            self.assertNotIn("cancel", line["text"].lower())

    def test_bindings(self):
        self.assertEqual(len(self.edits[GLUTTON]), 1)
        boss = self.edits[GLUTTON][0]
        self.assertEqual(boss.get("ScriptName"), "boss_glutton_rework")
        self.assertEqual(boss.get("AIName"), "")
        for column in ("faction", "DamageModifier", "BaseAttackTime", "minlevel", "rank"):
            self.assertNotIn(column, boss)
        for entry in (*CORPSES, STALKER):
            helper = self.creatures[entry]
            self.assertEqual(int(helper["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
            self.assertTrue(int(helper["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(int(helper["minlevel"]), 37)
            self.assertEqual(int(helper.get("lootid") or 0), 0)
        for entry, display in CORPSE_DISPLAYS.items():
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), display)
        self.assertEqual(int(self.models[STALKER]["CreatureDisplayID"]), DISPLAY_INVISIBLE_STALKER)
        for name, display in (("DISPLAY_CORPSE_QUILGUARD", 11383), ("DISPLAY_CORPSE_BOAR", 6121)):
            self.assertEqual(_visual(name), display)


class GluttonSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)

    def test_texts_are_the_rendered_block(self):
        common, texts, comment = _texts()
        rendered = [" ".join(s.split()) for s in common.creature_text_sql(GLUTTON, texts, comment).split(";")
                    if s.strip()]
        found = [s for s in self.statements if "creature_text" in s]
        self.assertEqual(found, rendered)
        # The header's groups 2-11 (0 and 1 are the stock yells, untouched).
        groups = [int(g) for name, g in re.findall(r"(TEXT_\w+)\s*=\s*(\d+),", _header())]
        self.assertEqual(sorted(g for g in groups if g >= 2), sorted(line["group"] for line in texts))
        self.assertNotIn(0, [line["group"] for line in texts])
        self.assertNotIn(1, [line["group"] for line in texts])
        by_group = {line["group"]: line for line in texts}
        self.assertEqual(by_group[10]["type"], 14)                  # the bite's yell
        self.assertTrue(all(line["type"] == 41 for g, line in by_group.items() if g != 10))
        self.assertEqual(by_group[2]["text"], "%s is getting hungry!")             # the stock text, kept
        self.assertEqual(by_group[3]["text"], "%s is getting VERY hungry!")

    def test_touches_nothing_else(self):
        self.assertEqual(len(self.statements), 2)
        body = " ".join(self.statements).lower()
        for word in ("faction", "smart_scripts", "creature_addon", "waypoint", "creature_template", "update"):
            self.assertNotIn(word, body, word)


if __name__ == "__main__":
    unittest.main()
