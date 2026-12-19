"""
Sunken Temple build D2, Weaver: source/npcs/sunken_temple/weaver.py against its C++ (modules/mod-dungeon-bosses
src/SunkenTemple/WeaverLogic.h, boss_weaver_rework.cpp) and its SQL rev (rev_weaver_sunken_temple.sql).

Checks:
  - the stub's rules: the file binds 5720 once through boss_binding (S0's binding alone), every id it names in the
    reservation's spell or creature range sits in its slice (223680-223759, 302130-302134), _common.py names its
    entry;
  - the fourteen spells sit in the slice and WeaverLogic.h names the same ids at the same count;
  - the bars at the header's lengths, not kickable; the Spreads' and the pools' hits resolve copies (Nature); the
    script hits exact amounts (Nature); Bound Fates and Lanced number-free debuffs at the header's lengths, not
    dispellable; the beams channels wearing V's picks; the pool's look a lasting self aura;
  - the two helpers: invisible, not selectable, no script, no heroic entry;
  - the texts the spec's, in the header's groups; the SQL rev the smart_scripts and condition deletes and
    creature_text_sql's output, nothing else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_weaver.py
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

FILE = PACKAGE / "weaver.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "WeaverLogic.h"
CPP = MODULE_DIR / "boss_weaver_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_weaver_sunken_temple.sql"

ENTRIES = {"WEAVER": 5720}
ENTRY = 5720
SPELLS = (223680, 223759)
CREATURES = (302130, 302134)
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
(BOUND_FATES, FATE_THREAD, SPIT_BAR, SPIT, SPIT_SPLASH, SPIT_POOL, SPIT_POOL_LOOK, LANCE_BAR, LANCE_BEAM, LANCE,
 LANCED, BUFFET_BAR, BUFFET, BUFFET_SPLASH) = range(223680, 223694)
ACID_POOL, FATE_STALKER = 302130, 302131

SCHOOL_NATURE = 8
EFFECT_DUMMY = 3
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
AURA_DUMMY = 4
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR1_IS_CHANNELED = 0x00000004
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_TARGET_ANY = 25
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAG_NOT_SELECTABLE = 0x02000000
UNIT_FLAG_NON_ATTACKABLE = 0x2
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"

# The spec's lines (S:725-729); the Bound Fates emote names two players, so the script builds it (BindEmote).
SPEC_TEXTS = {
    0: ("Hold still. I am not finished with you.", 14),
    1: ("%s draws a Dream Lance. Share it with one other, and only once!", 41),
    2: ("One thread, pulled twice.", 14),
    3: ("The cloth... unravels...", 14),
}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "weaver.py"):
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
    spec = importlib.util.spec_from_file_location("sunk_d2_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """The DT file's text list, read from its source (the file needs the registry to import)."""
    common = _common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXTS = [")
    end = src.index("\n\n", src.index("TEXT_COMMENT ="))
    namespace = {"yell": common.yell, "boss_emote": common.boss_emote}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    """A constant of the package's _visuals.py (no relative imports), the names this boss file imports."""
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d2", PACKAGE / "_visuals.py")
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
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class SunkWeaverStubTest(unittest.TestCase):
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
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)
            self.assertFalse(RESERVATION_GAMEOBJECTS[0] <= value <= RESERVATION_GAMEOBJECTS[1], value)


class WeaverDeclarationTest(unittest.TestCase):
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
        self.assertEqual(mine, list(range(BOUND_FATES, BUFFET_SPLASH + 1)))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple", {"spell": mine}), [])
        offsets = {int(v) for v in re.findall(r"\bSPELL_\w+\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}
        self.assertEqual({SPELLS[0] + n for n in offsets}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        self.assertEqual(int(_dt_number("SPELLS_USED")), len(mine))
        for stock in (12882, 12884, 18500, 31628, 62589, 8940):
            self.assertNotIn(stock, self.all_spells)                    # the stock spells stay stock

    def test_the_bars(self):
        for spell_id, py, cpp in ((SPIT_BAR, "SPIT_CAST_MS", "kSpitCastMs"),
                                  (LANCE_BAR, "LANCE_CAST_MS", "kLanceCastMs"),
                                  (BUFFET_BAR, "BUFFET_CAST_MS", "kBuffetCastMs")):
            with self.subTest(spell=spell_id):
                bar = self.spells[spell_id]
                self.assertEqual(int(bar["cast_time_ms"]), int(_header_number(cpp)))
                self.assertEqual(int(bar["cast_time_ms"]), int(_dt_number(py)))
                self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)  # rule 7
                self.assertEqual(_raw(bar, "InterruptFlags"), 0)
                self.assertEqual(_raw(bar, "PreventionType"), 0)
                self.assertEqual(int(_effect(bar)["type"]), EFFECT_DUMMY)
        self.assertEqual(_raw(self.spells[BUFFET_BAR], "SpellVisualID_1"), _visual("WV_WING_BUFFET"))

    def test_the_registry_hits(self):
        for spell_id in (SPIT, SPIT_POOL, BUFFET):
            with self.subTest(spell=spell_id):
                self.assertEqual(int(self.spells[spell_id]["school"]), SCHOOL_NATURE)
                self.assertIn((spell_id, RESOLVE_SCRIPT), self.scripts)

    def test_the_script_hits(self):
        for spell_id in (SPIT_SPLASH, LANCE, BUFFET_SPLASH):
            with self.subTest(spell=spell_id):
                hit = self.spells[spell_id]
                self.assertEqual(int(hit["school"]), SCHOOL_NATURE)
                effect = _effect(hit)
                self.assertEqual(int(effect["type"]), EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(int(effect["base_points"]), 0)
                self.assertEqual(int(effect["implicit_target_a"]), TARGET_UNIT_TARGET_ENEMY)
                self.assertNotIn((spell_id, RESOLVE_SCRIPT), self.scripts)
                self.assertEqual(_raw(hit, "CastingTimeIndex"), 0)

    def test_the_debuffs(self):
        for spell_id, py, cpp in ((BOUND_FATES, "BOUND_AURA_MS", None), (LANCED, "LANCED_MS", "kLancedMs")):
            with self.subTest(spell=spell_id):
                debuff = self.spells[spell_id]
                self.assertEqual(int(debuff["duration_ms"]), int(_dt_number(py)) if py == "LANCED_MS"
                                 else int(_dt_number("THREAD_MS")) + 1000)
                if cpp:
                    self.assertEqual(int(debuff["duration_ms"]), int(_header_number(cpp)))
                self.assertTrue(int(debuff["attributes"]) & ATTR0_AURA_IS_DEBUFF)
                self.assertEqual(int(debuff["dispel"]), 0)
                self.assertEqual(int(_effect(debuff)["apply_aura"]), AURA_DUMMY)
                self.assertFalse(re.search(r"[0-9$]", _raw(debuff, "AuraDescription_Lang_enUS")))
        self.assertEqual(int(_dt_number("THREAD_MS")), int(_header_number("kThreadMs")))
        self.assertGreater(int(self.spells[BOUND_FATES]["duration_ms"]), int(_header_number("kThreadMs")))

    def test_the_looks_are_the_report_picks(self):
        for spell_id, name in ((FATE_THREAD, "WV_BEAM"), (LANCE_BEAM, "WV_LANCE")):
            with self.subTest(spell=spell_id):
                beam = self.spells[spell_id]
                self.assertEqual(_raw(beam, "SpellVisualID_1"), _visual(name))
                self.assertTrue(_raw(beam, "AttributesEx") & ATTR1_IS_CHANNELED)
                self.assertEqual(int(_effect(beam)["implicit_target_a"]), TARGET_UNIT_TARGET_ANY)
        self.assertEqual(_visual("WV_BEAM"), int(_header_number("WV_BEAM")))
        self.assertEqual(_visual("WV_LANCE"), int(_header_number("WV_LANCE")))
        self.assertEqual(_visual("WV_SPIT_STATE"), int(_header_number("WV_SPIT_STATE")))
        self.assertEqual(_visual("WV_WING_BUFFET"), int(_header_number("WV_WING_BUFFET")))
        look = self.spells[SPIT_POOL_LOOK]
        self.assertEqual(_raw(look, "SpellVisualID_1"), _visual("WV_SPIT_STATE"))
        self.assertEqual(int(look["duration_ms"]), -1)
        self.assertEqual(int(_effect(look)["type"]), EFFECT_APPLY_AURA)
        self.assertEqual(int(_effect(look)["implicit_target_a"]), TARGET_UNIT_CASTER)
        self.assertEqual(_raw(self.spells[BUFFET_SPLASH], "SpellVisualID_1"), _visual("WV_WING_BUFFET"))

    def test_the_helpers(self):
        self.assertEqual(set(self.creatures), {ACID_POOL, FATE_STALKER})
        for entry, name in ((ACID_POOL, "Acid Pool"), (FATE_STALKER, "Fate Stalker")):
            with self.subTest(entry=entry):
                c = self.creatures[entry]
                self.assertEqual(c["name"], name)
                self.assertEqual(c["ScriptName"], "")
                self.assertEqual(c["AIName"], "")
                self.assertEqual(int(c["unit_flags"]) & (UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE),
                                 UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE)
                self.assertTrue(int(c["flags_extra"]) & FLAGS_EXTRA_NO_XP)
                self.assertEqual(int(c["lootid"]), 0)
                self.assertNotIn("difficulty_entry_1", {k for k, v in c.items() if v not in (0, "0", None)})
                self.assertEqual([int(m["CreatureDisplayID"]) for m in self.models.get(entry, [])],
                                 [_visual("DISPLAY_INVISIBLE_STALKER")])
        header = _header()
        self.assertRegex(header, r"NPC_ACID_POOL\s*=\s*kCreatureSlice\.first \+ 0,")
        self.assertRegex(header, r"NPC_FATE_STALKER\s*=\s*kCreatureSlice\.first \+ 1,")

    def test_the_boss_row_is_s0s_binding_alone(self):
        edits = self.edits[ENTRY]
        self.assertEqual(len(edits), 1, "one creature_template_columns call per entry")
        e = edits[0]
        self.assertEqual(e["ScriptName"], "boss_weaver_rework")
        self.assertEqual(e["AIName"], "")
        self.assertEqual(int(e["CreatureImmunitiesId"]), -325)
        self.assertNotIn(ENTRY, self.creatures)
        for column in ("faction", "DamageModifier", "minlevel", "maxlevel", "rank"):
            self.assertNotIn(column, e)


class WeaverTextTest(unittest.TestCase):
    def test_the_texts_are_the_specs_in_the_headers_groups(self):
        _, ns = _texts()
        groups = dict(re.findall(r"\b((?:YELL|EMOTE)_WV_\w+)\s*=\s*(\d+),", _header()))
        self.assertEqual(sorted(int(g) for g in groups.values()), [0, 1, 2, 3])
        got = {t["group"]: (t["text"], t["type"]) for t in ns["TEXTS"]}
        self.assertEqual(got, SPEC_TEXTS)
        self.assertEqual(int(groups["YELL_WV_AGGRO"]), 0)
        self.assertEqual(int(groups["EMOTE_WV_LANCE"]), 1)
        self.assertEqual(int(groups["YELL_WV_LANCED_DEATH"]), 2)
        self.assertEqual(int(groups["YELL_WV_DEATH"]), 3)

    def test_the_script_talks_each_group(self):
        cpp = CPP.read_text(encoding="utf-8")
        for name in ("YELL_WV_AGGRO", "EMOTE_WV_LANCE", "YELL_WV_LANCED_DEATH", "YELL_WV_DEATH"):
            self.assertIn(f"Talk({name})", cpp)
        self.assertIn("binds the fates of", _header())                 # the Bound Fates emote, built (BindEmote)


class WeaverSqlTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_the_stock_smartai_goes(self):
        self.assertEqual(self.statements[0], "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = "
                                             "5720 AND `id` BETWEEN 0 AND 3")
        self.assertEqual(self.statements[1], "DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND "
                                             "`SourceGroup` = 3 AND `SourceEntry` = 5720 AND `SourceId` = 0")

    def test_texts_are_the_helpers_output(self):
        common, ns = _texts()
        sql = common.creature_text_sql(ENTRY, ns["TEXTS"], ns["TEXT_COMMENT"])
        rendered = [" ".join(s.split()) for s in sql.split(";\n") if s.strip()]
        self.assertEqual(self.statements[2:], rendered)

    def test_nothing_else_is_touched(self):
        for s in self.statements[2:]:
            self.assertTrue(s.startswith(("DELETE FROM `creature_text` ", "INSERT INTO `creature_text` ")), s[:60])
        body = " ".join(self.statements)
        for forbidden in ("creature_template", "waypoint", "creature_addon", "`creature` ", "INSERT INTO `conditions`"):
            self.assertNotIn(forbidden, body)
        self.assertNotIn("\t", self.text)
        self.assertTrue(self.text.endswith("\n"))
        for line in self.text.splitlines():
            self.assertLessEqual(len(line), 120, line)
            self.assertEqual(line, line.rstrip(), line)

    def test_the_insert_column_count(self):
        inserts = [s for s in self.statements if s.startswith("INSERT INTO `creature_text` ")]
        self.assertEqual(len(inserts), 1)
        match = re.match(r"INSERT INTO `creature_text` \(([^)]*)\) VALUES (.*)$", inserts[0])
        self.assertTrue(match)
        self.assertEqual(len(match.group(1).split(",")), 13)                   # the live table's 13 columns
        rows = re.findall(r"\((5720, .*?'Weaver \(Sunken Temple build D2\)')\)", match.group(2))
        self.assertEqual(len(rows), 4)
        for row in rows:
            self.assertEqual(len(re.findall(r"\s*(?:'(?:[^']|'')*'|[^,]+)", row)), 13)  # a comma inside a text


if __name__ == "__main__":
    unittest.main()
