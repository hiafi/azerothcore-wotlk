"""
Sunken Temple build D7H, The Wardens Return: source/npcs/sunken_temple/atalalarion_hard_mode.py against its C++
(modules/mod-dungeon-bosses src/SunkenTemple/WardensReturnLogic.h, atalalarion_hard_mode.cpp) and its SQL rev
(rev_atalalarion_hard_mode_sunken_temple.sql).

Checks:
  - the stub's rules: the file binds no stock entry (the hard mode's units are its WP's), every id it names in the
    reservation's spell, creature or GameObject range sits in its slice (spells 224370-224449, creatures
    302195-302209, GOs none);
  - the six feathers sit in the slice at the header's ids and count: self auras through his immunity row, no
    dispel, number-free text, each wearing its power's feather (V's AT_MARKERS, the header's kFeatherVisuals);
  - the six pit Defenders at the header's ids: the stock looks and classes, level 49 elite of the Defenders' faction,
    the pit script, immunity 1982, no XP, no loot, a HealthModifier that lands on 40,000 (the header's);
  - the texts the spec's, in the header's groups (10-13), each spoken by the script; the SQL rev creature_text_sql's
    output for them, nothing else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_atalalarion_hard_mode.py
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
from lib.test_sunk_npcs import PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "atalalarion_hard_mode.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "WardensReturnLogic.h"
REWORK_HEADER = MODULE_DIR / "SunkenTempleRework.h"
CPP = MODULE_DIR / "atalalarion_hard_mode.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_atalalarion_hard_mode_sunken_temple.sql"

ENTRIES = {}
ENTRY = 8580
SPELLS = (224370, 224449)
CREATURES = (302195, 302209)
GAMEOBJECTS = None
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
FEATHERS = tuple(range(224370, 224376))
PITS = tuple(range(302195, 302201))
PIT_SCRIPT = "npc_sunk_pit_defender_rework"

# The pit Defenders in the chain order: name, class, the stock look (SELECT 2026-12-19 of 5713, 5716, 5712, 5714,
# 5715, 5717), the header's HealthModifier constant.
PIT_ROWS = {
    302195: ("Gasher", 1, 6698, "kPitModifierWarrior"),
    302196: ("Zul'Lor", 1, 6701, "kPitModifierWarrior"),
    302197: ("Zolo", 2, 6699, "kPitModifierPaladin"),
    302198: ("Loro", 1, 6700, "kPitModifierWarrior"),
    302199: ("Hukku", 8, 6702, "kPitModifierMage"),
    302200: ("Mijan", 2, 6707, "kPitModifierPaladin"),
}
BASE_HEALTH = {1: "kBaseHealthWarrior49", 2: "kBaseHealthPaladin49", 8: "kBaseHealthMage49"}

EFFECT_APPLY_AURA = 6
AURA_DUMMY = 4
ATTR0_NO_IMMUNITIES = 0x20000000
TARGET_UNIT_CASTER = 1
FLAGS_EXTRA_NO_XP = 0x40
IMMUNITY_DEFENDER = 1982
FACTION_DEFENDER = 37
TYPE_UNDEAD = 6

# The spec's lines (S:1764-1768); group 0 (the banishment yell) is stock and the arming's.
SPEC_TEXTS = {
    10: ("My jailers. Come down and die with them.", 14),
    11: ("%s takes the fallen Defender's power!", 41),
    12: ("Break them faster!", 14),
    13: ("Six jailers, six chains, all spent.", 14),
}
HEADER_GROUPS = {"YELL_HM_LANDS": 10, "EMOTE_HM_TAKES": 11, "YELL_HM_FAST": 12, "YELL_HM_LAST": 13}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "atalalarion_hard_mode.py"):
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
    """_common.py alone (its imports are absolute), for the text helpers."""
    spec = importlib.util.spec_from_file_location("sunk_d7h_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """The DT file's text list, read from its source (the file needs the registry to import)."""
    common = _common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXTS = [")
    end = src.index("\n\n", src.index("TEXT_COMMENT ="))
    namespace = {"yell": common.yell, "boss_emote": common.boss_emote, "say": common.say, "_line": common._line,
                 "TEXT_TYPE_BOSS_EMOTE": common.TEXT_TYPE_BOSS_EMOTE}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _number(text: str, name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", text)
    assert match, name
    return float(match.group(1))


def _visual(name: str):
    """A constant of the package's _visuals.py (no relative imports)."""
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d7h", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _dt_number(name: str) -> float:
    match = re.search(rf"^{name} = (-?[\d.]+)", FILE.read_text(encoding="utf-8"), flags=re.M)
    assert match, name
    return float(match.group(1))


def _raw(spell: dict, column: str):
    return (spell.get("raw_overrides") or {}).get(column, 0) or 0


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";\n") if s.strip()]


class SunkAtalalarionHardModeStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_its_entries_once(self):
        self.assertEqual(len(re.findall(r"creature_template_columns\(", self.text)), len(ENTRIES))
        for const, entry in ENTRIES.items():
            with self.subTest(entry=entry):
                self.assertIn(f"{const} = {entry}", self.text)
                self.assertEqual(len(re.findall(rf"creature_template_columns\({const},", self.text)), 1)
                self.assertIn(f"boss_binding({const}", self.text)
                self.assertIn(entry, self.common.SCRIPT_NAMES)
                self.assertIn(entry, self.common.HEALTH_MODIFIER)
                self.assertIn(entry, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if value in S0_UNITS:
                continue
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)
            if RESERVATION_GAMEOBJECTS[0] <= value <= RESERVATION_GAMEOBJECTS[1]:
                self.assertIsNotNone(GAMEOBJECTS, value)
                self.assertTrue(GAMEOBJECTS[0] <= value <= GAMEOBJECTS[1], value)


class WardensReturnDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.edits = {int(e["entry"]) for e in reg.creature_template_edits}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {}
        for e in reg.creature_template_models:
            cls.models.setdefault(int(e["CreatureID"]), []).append(e)

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(FEATHERS))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple", {"spell": mine}), [])
        offsets = {int(v) for v in re.findall(r"\bSPELL_\w+\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}
        self.assertEqual({SPELLS[0] + n for n in offsets}, set(mine))
        self.assertEqual(int(_number(_header(), "kSpellsUsed")), len(mine))
        self.assertEqual(int(_dt_number("SPELLS_USED")), len(mine))

    def test_the_feathers(self):
        markers = _visual("AT_MARKERS")
        header_visuals = [int(v) for v in re.search(r"kFeatherVisuals\{ \{ ([\d,\s]+) \} \}", _header())
                          .group(1).replace("\n", " ").split(",")]
        self.assertEqual(list(markers), header_visuals)
        for index, spell_id in enumerate(FEATHERS):
            with self.subTest(spell=spell_id):
                aura = self.spells[spell_id]
                self.assertTrue(int(aura["attributes"]) & ATTR0_NO_IMMUNITIES)   # through his immunity row
                self.assertEqual(int(aura["dispel"]), 0)
                self.assertEqual(int(aura["duration_ms"]), -1)
                effect = _effect(aura)
                self.assertEqual(int(effect["type"]), EFFECT_APPLY_AURA)
                self.assertEqual(int(effect["apply_aura"]), AURA_DUMMY)
                self.assertEqual(int(effect["implicit_target_a"]), TARGET_UNIT_CASTER)
                self.assertEqual(_raw(aura, "SpellVisualID_1"), markers[index])
                self.assertFalse(re.search(r"[0-9$]", _raw(aura, "AuraDescription_Lang_enUS")))  # rule 99
                self.assertTrue(_raw(aura, "AuraDescription_Lang_enUS"))

    def test_the_pit_defenders(self):
        self.assertEqual(set(self.creatures), set(PITS))
        self.assertEqual(self.edits, set())                         # no stock row is touched
        offsets = {int(v) for v in re.findall(r"\bNPC_PIT_\w+\s*=\s*kCreatureSlice\.first \+ (\d+),", _header())}
        self.assertEqual({CREATURES[0] + n for n in offsets}, set(PITS))
        self.assertIn(f'kPitScriptName[] = "{PIT_SCRIPT}"', _header())
        self.assertIn(f"struct {PIT_SCRIPT} : public ScriptedAI", CPP.read_text(encoding="utf-8"))
        rework = REWORK_HEADER.read_text(encoding="utf-8")
        pit_health = _number(rework, "kPitDefender")
        for entry, (name, unit_class, cdi, modifier) in PIT_ROWS.items():
            with self.subTest(entry=entry):
                c = self.creatures[entry]
                self.assertEqual(c["name"], name)
                self.assertEqual(int(c["unit_class"]), unit_class)
                self.assertEqual(c["ScriptName"], PIT_SCRIPT)
                self.assertEqual(c["AIName"], "")
                self.assertEqual(int(c["minlevel"]), 49)
                self.assertEqual(int(c["maxlevel"]), 49)
                self.assertEqual(int(c["rank"]), 1)
                self.assertEqual(int(c["faction"]), FACTION_DEFENDER)
                self.assertEqual(int(c["type"]), TYPE_UNDEAD)
                self.assertEqual(int(c["CreatureImmunitiesId"]), IMMUNITY_DEFENDER)
                self.assertTrue(int(c["flags_extra"]) & FLAGS_EXTRA_NO_XP)
                self.assertEqual(int(c["lootid"]), 0)
                self.assertEqual(int(c["mingold"]), 0)
                self.assertAlmostEqual(float(c["HealthModifier"]), _number(_header(), modifier), places=3)
                base = _number(rework, BASE_HEALTH[unit_class])
                self.assertLess(abs(float(c["HealthModifier"]) * base - pit_health), 5.0)
                self.assertEqual([int(m["CreatureDisplayID"]) for m in self.models.get(entry, [])], [cdi])
                self.assertIn(cdi, _visual("AT_DEFENDER_CDI"))


class WardensReturnTextTest(unittest.TestCase):
    def test_the_texts_are_the_specs_in_the_headers_groups(self):
        _, ns = _texts()
        groups = {k: int(v) for k, v in re.findall(r"\b((?:YELL|EMOTE|SAY)_HM_\w+)\s*=\s*(\d+),", _header())}
        self.assertEqual(groups, HEADER_GROUPS)
        got = {t["group"]: (t["text"], t["type"]) for t in ns["TEXTS"]}
        self.assertEqual(got, SPEC_TEXTS)

    def test_the_script_says_each_group(self):
        cpp = CPP.read_text(encoding="utf-8")
        for name in HEADER_GROUPS:
            self.assertIn(f"fight.Say({name}", cpp)


class WardensReturnSqlTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_texts_are_the_helpers_output(self):
        common, ns = _texts()
        sql = common.creature_text_sql(ENTRY, ns["TEXTS"], ns["TEXT_COMMENT"])
        rendered = [" ".join(s.split()) for s in sql.split(";\n") if s.strip()]
        self.assertEqual([s.rstrip(";") for s in self.statements], [s.rstrip(";") for s in rendered])
        self.assertIn("`GroupID` IN (10, 11, 12, 13)", self.statements[0])      # 0 to 9 are D7's

    def test_the_insert_counts_its_columns(self):
        insert = self.statements[1]
        match = re.match(r"INSERT INTO `creature_text` \(([^)]*)\) VALUES (.*)$", insert)
        self.assertTrue(match)
        columns = [c.strip(" `") for c in match.group(1).split(",")]
        self.assertEqual(columns, list(_common().CREATURE_TEXT_COLUMNS))
        self.assertEqual(len(columns), 13)
        for row in re.findall(r"\((8580, .*?')\)", match.group(2)):
            values = re.findall(r"\s*('(?:[^']|'')*'|[^,]+)", row)
            self.assertEqual(len(values), 13, row)

    def test_nothing_else_is_touched(self):
        for s in self.statements:
            self.assertTrue(s.startswith(("DELETE FROM `creature_text` ", "INSERT INTO `creature_text` ")), s[:60])
        self.assertNotIn("\t", self.text)
        self.assertTrue(self.text.endswith("\n"))
        for line in self.text.splitlines():
            self.assertLessEqual(len(line), 120, line)
            self.assertEqual(line, line.rstrip(), line)


if __name__ == "__main__":
    unittest.main()
