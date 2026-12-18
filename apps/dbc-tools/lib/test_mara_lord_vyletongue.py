"""
Maraudon build D3, Lord Vyletongue: source/npcs/maraudon/lord_vyletongue.py against its C++ (modules/mod-dungeon-bosses
src/Maraudon/VyletongueLogic.h, boss_lord_vyletongue_rework.cpp, MaraudonRework.h) and its SQL rev
(rev_lord_vyletongue_maraudon.sql).

Checks:
  - the stub's rules: the file binds 12236 once through boss_binding (S0's binding alone), every id it names in the
    spell or creature range sits in its slice (222440-222509, 302046-302053), _common.py names its script;
  - the fourteen spells sit in the slice and VyletongueLogic.h names the same ids at the same count;
  - Barrage: the bar at the header's length, not kickable; the hit the resolve copy (Arcane) wearing Volley's SV;
  - Multi-Shot and the images' Shoot: exact script amounts (Arcane) on Multi-Shot's missile;
  - Choking: a debuff that clears at the header's 5 s, stacking to the header's cap, the debuff text the spec's; its hit
    Nature (rule 2); Unseen a buff at the header's length; the pop stun a 2 s stun (Mechanic 12);
  - Ambush and Backstab: resolve copies (Physical); the looks the VISUALS-REPORT picks, the same numbers as the
    header's Visuals;
  - the creatures: the image an elite copy of his look with the script the C++ registers and the header's health; the
    cloud carrier a helper with the invisible look; the stalker a helper with 11792's look and its script;
  - the texts the spec's, in the header's groups; the SQL rev the smart_scripts delete and creature_text_sql's output,
    nothing else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_lord_vyletongue.py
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
from lib.test_mara_npcs import PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "lord_vyletongue.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = MODULE_DIR / "VyletongueLogic.h"
SHARED_HEADER = MODULE_DIR / "MaraudonRework.h"
CPP = MODULE_DIR / "boss_lord_vyletongue_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_lord_vyletongue_maraudon.sql"

ENTRY = 12236
SPELLS = (222440, 222509)
CREATURES = (302046, 302053)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
(BARRAGE_BAR, BARRAGE, MULTI_SHOT, IMAGE_SHOT, CHOKING, CHOKING_HIT, UNSEEN, POP_STUN, AMBUSH, BACKSTAB, SMOKE_BURST,
 SMOKE_CLOUD, VANISH, GLINT) = range(222440, 222454)
IMAGE, CLOUD, STALKER = 302046, 302047, 302048
WARRIOR_44_BASE_HEALTH = 1782

SCHOOL_NORMAL = 1
SCHOOL_NATURE = 8
SCHOOL_ARCANE = 64
EFFECT_DUMMY = 3
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
AURA_DUMMY = 4
AURA_MOD_STUN = 12
MECHANIC_STUN = 12
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
FLAGS_EXTRA_NO_XP = 0x40
FLAGS_EXTRA_ASSIST = 0x02000000 | 0x04000000
UNIT_FLAG_NOT_SELECTABLE = 0x02000000
UNIT_FLAG_NON_ATTACKABLE = 0x2
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"

# The spec's lines (S:712-719), word for word.
SPEC_TEXTS = {
    0: ("You will not find me. You will only find my arrows.", 14),
    1: ("%s nocks a fistful of arrows. Get out of sight!", 41),
    2: ("%s vanishes in a burst of smoke.", 41),
    3: ("Something moves inside the smoke.", 41),
}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "lord_vyletongue.py"):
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
    spec = importlib.util.spec_from_file_location("mara_d3_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """The DT file's text list, read from its source (the file needs the registry to import)."""
    common = _common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    namespace = {"yell": common.yell, "boss_emote": common.boss_emote,
                 "TEXT_TYPE_BOSS_EMOTE": common.TEXT_TYPE_BOSS_EMOTE}
    exec(src[start:], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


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


def _visual(name: str) -> int:
    """A constant of the package's _visuals.py (no relative imports), the names this boss file imports."""
    spec = importlib.util.spec_from_file_location("mara_visuals_for_d3", PACKAGE / "_visuals.py")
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


class MaraLordVyletongueStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_the_boss_once(self):
        self.assertIn("VYLETONGUE = 12236", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(VYLETONGUE,", self.text)), 1)
        self.assertIn("boss_binding(VYLETONGUE", self.text)
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        self.assertIn(ENTRY, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)


class VyletongueDeclarationTest(unittest.TestCase):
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
        self.assertEqual(mine, list(range(BARRAGE_BAR, GLINT + 1)))
        self.assertEqual(id_blocks.out_of_reservation("maraudon", {"spell": mine}), [])
        ids = {int(v) for v in re.findall(r"\bSPELL_VY_\w+\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}
        self.assertEqual({SPELLS[0] + n for n in ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for stock in (16100, 21390, 21655, 7964, 1856, 1510, 9458, 45204, 30831, 42459):
            self.assertNotIn(stock, self.all_spells)                    # the stock spells stay stock

    def test_barrage(self):
        bar = self.spells[BARRAGE_BAR]
        self.assertEqual(int(bar["cast_time_ms"]), int(_header_number("kBarrageCastMs")))
        self.assertEqual(int(bar["cast_time_ms"]), int(_dt_number("BARRAGE_CAST_MS")))
        self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)          # rule 7
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)
        self.assertEqual(_raw(bar, "PreventionType"), 0)
        self.assertEqual(int(_effect(bar)["type"]), EFFECT_DUMMY)
        hit = self.spells[BARRAGE]
        self.assertEqual(int(hit["school"]), SCHOOL_ARCANE)
        self.assertIn((BARRAGE, RESOLVE_SCRIPT), self.scripts)
        self.assertEqual(_raw(hit, "SpellVisualID_1"), 10384)

    def test_the_shots(self):
        for spell_id in (MULTI_SHOT, IMAGE_SHOT):
            shot = self.spells[spell_id]
            self.assertEqual(int(shot["school"]), SCHOOL_ARCANE)
            self.assertEqual(int(_effect(shot)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(int(_effect(shot)["base_points"]), 0)
            self.assertEqual(int(_effect(shot)["implicit_target_a"]), TARGET_UNIT_TARGET_ENEMY)
            self.assertTrue(int(_raw(shot, "AttributesEx3")) & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertEqual(_raw(shot, "SpellVisualID_1"), 567)
            self.assertEqual(float(_raw(shot, "Speed")), 30.0)
            self.assertEqual(_raw(shot, "InterruptFlags"), 0)
        self.assertEqual(self.spells[MULTI_SHOT]["name"], "Multi-Shot")
        self.assertEqual(self.spells[IMAGE_SHOT]["name"], "Shoot")

    def test_smoke(self):
        choking = self.spells[CHOKING]
        self.assertTrue(int(choking["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(int(choking["duration_ms"]), int(_header_number("kChokingClearMs")))
        self.assertEqual(int(_raw(choking, "CumulativeAura")), int(_header_number("kChokingStackCap")))
        self.assertEqual(_raw(choking, "AuraDescription_Lang_enUS"), "Choking on smoke.")
        self.assertEqual(int(choking["dispel"]), 0)
        hit = self.spells[CHOKING_HIT]
        self.assertEqual(int(hit["school"]), SCHOOL_NATURE)                      # rule 2: never Physical
        self.assertEqual(int(_effect(hit)["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertTrue(int(_raw(hit, "AttributesEx3")) & ATTR3_IGNORE_CASTER_MODIFIERS)
        unseen = self.spells[UNSEEN]
        self.assertFalse(int(unseen["attributes"]) & ATTR0_AURA_IS_DEBUFF)       # a buff
        self.assertEqual(int(unseen["duration_ms"]), int(_header_number("kUnseenAuraMs")))
        for spell_id in (CHOKING, UNSEEN, POP_STUN):
            self.assertIsNone(re.search(r"[0-9$]", str(_raw(self.spells[spell_id], "AuraDescription_Lang_enUS"))))

    def test_the_pop_stun(self):
        stun = self.spells[POP_STUN]
        self.assertEqual(int(stun["duration_ms"]), int(_header_number("kPopStunMs")))
        self.assertLessEqual(int(stun["duration_ms"]), 2000)                      # the loss of control limit
        self.assertEqual(int(stun["mechanic"]), MECHANIC_STUN)
        self.assertEqual(int(_effect(stun)["apply_aura"]), AURA_MOD_STUN)
        self.assertEqual(int(stun["dispel"]), 0)

    def test_heroic_hits(self):
        for spell_id in (AMBUSH, BACKSTAB):
            self.assertEqual(int(self.spells[spell_id]["school"]), SCHOOL_NORMAL)
            self.assertIn((spell_id, RESOLVE_SCRIPT), self.scripts)
        self.assertEqual({s for s, _ in self.scripts}, {BARRAGE, AMBUSH, BACKSTAB})

    def test_the_looks_are_the_report_picks(self):
        picks = {"VY_BOMB": 804, "VY_CLOUD": 94170, "VY_GLINT": 90854, "VY_VANISH": 255, "VY_VOLLEY": 10384,
                 "VY_SHOT": 567, "DISPLAY_VYLETONGUE": 12334, "DISPLAY_SMOKE_STALKER": 2021}
        # The DT file imports V's names (the header keeps its own: DISPLAY_* are V's VY_BODY_CDI and VY_STALKER_CDI).
        v_names = {"DISPLAY_VYLETONGUE": "VY_BODY_CDI", "DISPLAY_SMOKE_STALKER": "VY_STALKER_CDI"}
        for name, value in picks.items():
            self.assertEqual(int(_visual(v_names.get(name, name))), value, name)
            self.assertRegex(FILE.read_text(encoding="utf-8"), rf"\b{v_names.get(name, name)}\b", name)
            self.assertEqual(int(_header_number(name)), value, name)
        worn = {int(_raw(s, "SpellVisualID_1")) for s in self.spells.values()}
        self.assertNotIn(1164, worn)                                    # the one-shot cloud (VISUALS-REPORT: WRONG)
        for spell_id, visual in ((SMOKE_BURST, 804), (VANISH, 255)):
            look = self.spells[spell_id]
            self.assertEqual(_raw(look, "SpellVisualID_1"), visual)
            self.assertEqual(int(_effect(look)["type"]), EFFECT_DUMMY)
            self.assertEqual(int(_effect(look)["implicit_target_a"]), TARGET_UNIT_CASTER)
        for spell_id, visual in ((SMOKE_CLOUD, 94170), (GLINT, 90854)):
            look = self.spells[spell_id]
            self.assertEqual(_raw(look, "SpellVisualID_1"), visual)
            self.assertEqual(int(look["duration_ms"]), -1)
            self.assertEqual(int(_effect(look)["type"]), EFFECT_APPLY_AURA)
            self.assertEqual(int(_effect(look)["apply_aura"]), AURA_DUMMY)
            self.assertEqual(int(_effect(look)["implicit_target_a"]), TARGET_UNIT_CASTER)

    def test_the_creatures(self):
        cpp = CPP.read_text(encoding="utf-8")
        image = self.creatures[IMAGE]
        self.assertEqual(image["ScriptName"], "npc_vyle_image_rework")
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_vyle_image_rework,", cpp)
        self.assertEqual(image["AIName"], "")
        self.assertEqual(image["name"], "Lord Vyletongue")              # the glint is the only tell
        self.assertEqual(int(image["faction"]), 90)
        self.assertEqual(int(image["type"]), 3)
        self.assertEqual((int(image["minlevel"]), int(image["maxlevel"])), (44, 44))
        self.assertEqual(int(image["rank"]), 1)
        self.assertEqual(int(image["unit_class"]), 1)
        self.assertTrue(int(image["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(image["flags_extra"]) & FLAGS_EXTRA_ASSIST, FLAGS_EXTRA_ASSIST)
        self.assertEqual(int(image["lootid"]), 0)
        self.assertFalse(int(image["unit_flags"]) & (UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE))
        built = math.ceil(WARRIOR_44_BASE_HEALTH * float(image["HealthModifier"]) - 1e-6)
        normal = _header_pair("kImageHealth")[0]
        self.assertGreaterEqual(built, normal)
        self.assertLessEqual(built, normal + 5)
        cloud = self.creatures[CLOUD]
        self.assertEqual(cloud["ScriptName"], "")
        self.assertTrue(int(cloud["unit_flags"]) & UNIT_FLAG_NOT_SELECTABLE)
        self.assertTrue(int(cloud["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        stalker = self.creatures[STALKER]
        self.assertEqual(stalker["ScriptName"], "npc_smoke_stalker_rework")
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_smoke_stalker_rework,", cpp)
        self.assertEqual(int(stalker["unit_flags"]) & (UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE),
                         UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE)
        for helper in (cloud, stalker):
            self.assertNotIn("difficulty_entry_1", {k for k, v in helper.items() if v not in (0, "0", None)})
        looks = {entry: [int(m["CreatureDisplayID"]) for m in self.models.get(entry, [])]
                 for entry in (IMAGE, CLOUD, STALKER)}
        self.assertEqual(looks, {IMAGE: [12334], CLOUD: [11686], STALKER: [2021]})
        header = _header()
        self.assertIn("NPC_VY_IMAGE    = kCreatureSlice.first + 0", header)
        self.assertIn("NPC_VY_CLOUD    = kCreatureSlice.first + 1", header)
        self.assertIn("NPC_VY_STALKER  = kCreatureSlice.first + 2", header)

    def test_the_boss_row_is_s0s_binding_alone(self):
        edits = self.edits[ENTRY]
        self.assertEqual(len(edits), 1, "one creature_template_columns call per entry")
        e = edits[0]
        self.assertEqual(e["ScriptName"], "boss_lord_vyletongue_rework")
        self.assertEqual(e["AIName"], "")
        self.assertEqual(int(e["CreatureImmunitiesId"]), 1972)
        self.assertNotIn(ENTRY, self.creatures)
        for column in ("faction", "DamageModifier", "minlevel", "maxlevel", "rank"):
            self.assertNotIn(column, e)

    def test_nothing_outside_the_slice(self):
        dt = FILE.read_text(encoding="utf-8")
        for spell_id in re.findall(r"\b(22\d{4})\b", dt):
            self.assertIn(int(spell_id), SLICE)
        for entry in re.findall(r"\b(30\d{4})\b", dt):
            self.assertTrue(CREATURES[0] <= int(entry) <= CREATURES[1], entry)
        self.assertEqual(set(self.creatures), {IMAGE, CLOUD, STALKER})


class VyletongueHeaderTest(unittest.TestCase):
    def test_the_header_and_the_dt_file_agree(self):
        for py, cpp in (("BARRAGE_CAST_MS", "kBarrageCastMs"), ("CHOKING_CLEAR_MS", "kChokingClearMs"),
                        ("CHOKING_STACK_CAP", "kChokingStackCap"), ("UNSEEN_AURA_MS", "kUnseenAuraMs"),
                        ("POP_STUN_MS", "kPopStunMs")):
            self.assertEqual(int(_dt_number(py)), int(_header_number(cpp)), py)
        self.assertEqual(int(_dt_number("LEVEL")), 44)
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kCreaturesVyletongue{ 302046, 302053 }", shared)
        self.assertIn("kSpellsVyletongue{ 222440, 222509 }", shared)
        self.assertEqual(int(re.search(r"kBaseHealthWarrior44 = (\d+);", shared).group(1)), WARRIOR_44_BASE_HEALTH)


class VyletongueTextTest(unittest.TestCase):
    def test_the_texts_are_the_specs_in_the_headers_groups(self):
        _, ns = _texts()
        groups = dict(re.findall(r"\b((?:YELL|EMOTE)_VY_\w+)\s*=\s*(\d+),", _header()))
        self.assertEqual(sorted(int(g) for g in groups.values()), [0, 1, 2, 3])
        got = {t["group"]: (t["text"], t["type"]) for t in ns["TEXTS"]}
        self.assertEqual(got, SPEC_TEXTS)
        self.assertEqual(int(groups["YELL_VY_AGGRO"]), 0)
        self.assertEqual(int(groups["EMOTE_VY_BARRAGE"]), 1)
        self.assertEqual(int(groups["EMOTE_VY_VANISH"]), 2)
        self.assertEqual(int(groups["EMOTE_VY_AMBUSH"]), 3)


class VyletongueSqlTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_the_stock_smartai_goes(self):
        self.assertEqual(self.statements[0], "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = "
                                             "12236 AND `id` BETWEEN 0 AND 4")

    def test_texts_are_the_helpers_output(self):
        common, ns = _texts()
        sql = common.creature_text_sql(ENTRY, ns["TEXTS"], ns["TEXT_COMMENT"])
        rendered = [" ".join(s.split()) for s in sql.split(";\n") if s.strip()]
        self.assertEqual(self.statements[1:], rendered)

    def test_nothing_else_is_touched(self):
        for s in self.statements[1:]:
            self.assertTrue(s.startswith(("DELETE FROM `creature_text` ", "INSERT INTO `creature_text` ")), s[:60])
        body = " ".join(self.statements)
        for forbidden in ("creature_template", "waypoint", "creature_addon", "`creature` ", "conditions"):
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
        rows = re.findall(r"\((12236, .*?'Lord Vyletongue \(Maraudon build D3\)')\)", match.group(2))
        self.assertEqual(len(rows), 4)
        for row in rows:
            self.assertEqual(len(re.findall(r"'(?:[^']|'')*'|[^,]+", row)), 13)


if __name__ == "__main__":
    unittest.main()
