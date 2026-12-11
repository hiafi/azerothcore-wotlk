"""
Razorfen Kraul build WP-D9, The Tainted Blood: source/npcs/razorfen_kraul/the_tainted_blood.py against its C++
(modules/mod-dungeon-bosses src/RazorfenKraul/TaintedBloodLogic.h, boss_the_tainted_blood_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in the Tainted Blood's slice (220850-220853 of 220850-220879), TaintedBloodLogic.h names the same ids
    at the same count, and its creature ids (301898 the boss, 301899 the Clot, 301900 the puddle stalker) are the
    shared header's and sit in the creature reservation;
  - Curse of Blood: a 2 s cast at the header's length (at least the 1.5 s warning floor), a Curse (dispel 2), the
    header's percent of Physical damage taken for the header's 2 min, never kickable, wearing stock 8282's SV 876
    (V's TB_CURSE), its aura text number-free;
  - the Clot's heal is an exact script amount (base point 0, DieSides 0) that ignores caster modifiers; the puddle's
    tick is the kit's spell_dungeon_refflat_damage at 2000 hundredths (20%) on both difficulties; the puddle look is a
    hidden, non-passive endless DUMMY aura wearing V's TB_PUDDLE (SV 90601);
  - the boss row is S0's with faction 16 and creature type 10; the Clot is a no-melee, no-loot, no-XP add whose
    HealthModifier on the warrior base 800 is the shared header's 3,000, both assist flags set; the stalker is a
    not-selectable, not-attackable helper on the invisible stalker display; the registered scripts are bound; the
    heroic link is set exactly when WP-H's prediction (or the write run's lock) names it;
  - the SQL rev writes creature_text_sql(301898, TEXTS, TEXT_COMMENT) (whitespace aside), inserts the spawn under guid
    3018980 at the shared header's spot (17 columns, 17 values, spawnMask 3), hides the two room guids by guid AND id
    (spawnMask 0) and touches no template, faction, path or SmartAI;
  - the texts are boss emotes (type 41, "%s ..."), the groups the header names.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_tainted_blood.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
HEADER = MODULE_DIR / "TaintedBloodLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenKraulRework.h"
CPP = MODULE_DIR / "boss_the_tainted_blood_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_the_tainted_blood_razorfen_kraul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(220850, 220880)
CURSE, ABSORBED, TICK, LOOK = range(220850, 220854)
BOSS, CLOT, STALKER = 301898, 301899, 301900
DISPLAY_INVISIBLE_STALKER = 30844
SPAWN_GUID = 3018980

SCHOOL_SHADOW = 32                   # the school mask (School.SHADOW)
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_HEAL = 10
AURA_DUMMY = 4
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
DISPEL_CURSE = 2
SCHOOL_MASK_PHYSICAL = 1
ATTR0_PASSIVE = 0x00000040
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FACTION_MONSTER = 16
TYPE_NOT_SPECIFIED = 10
FLAGS_EXTRA_NO_XP = 0x40
FLAGS_EXTRA_ASSIST = 0x02000000 | 0x04000000
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
BASE_HEALTH_WARRIOR_27 = 800

HIDDEN = ((4541, 87429), (4514, 87319))     # Blood of Agamaggan (s7 #15), Raging Agam'ar (s7 #16)
INSERT_COLUMNS = ("guid", "id", "map", "zoneId", "areaId", "spawnMask", "phaseMask", "equipment_id", "position_x",
                  "position_y", "position_z", "orientation", "spawntimesecs", "MovementType", "VerifiedBuild",
                  "CreateObject", "Comment")


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_kraul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "the_tainted_blood.py"):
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
    """_common.py alone (no relative imports), for creature_text_sql, aura_text and heroic_entry."""
    spec = importlib.util.spec_from_file_location("rfk_d9_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """the_tainted_blood.py's TEXTS and TEXT_COMMENT, read from its source (the file needs the registry to import)."""
    common = _common()
    src = (PACKAGE / "the_tainted_blood.py").read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    end = src.index("]\n", start) + 2
    namespace = {"boss_emote": common.boss_emote}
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


def _shared_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", SHARED_HEADER.read_text(encoding="utf-8"))
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_0-9]+)", text, re.M))
    value = values[name]
    while not value.isdigit():          # an alias (TB_PUDDLE = SHIPPED_SHADOW_POOL)
        value = values[value]
    return int(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class TaintedBloodDeclarationTest(unittest.TestCase):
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
        cls.common = _common()

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(CURSE, LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul",
                                                      {"spell": mine, "creature": [BOSS, CLOT, STALKER]}), [])
        ids = {int(v) for v in re.findall(r"\bSPELL_\w+\s*=\s*(\d+),", _header())}
        self.assertEqual(ids, set(mine))
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsTaintedBlood{ 220850, 220879 }", shared)
        self.assertRegex(shared, r"NPC_TAINTED_BLOOD\s*=\s*301898")
        self.assertRegex(shared, r"NPC_CLOT\s*=\s*301899")
        self.assertRegex(shared, r"NPC_TAINTED_PUDDLE_STALKER\s*=\s*301900")
        dt = PACKAGE.joinpath("the_tainted_blood.py").read_text(encoding="utf-8")
        for name, value in (("SPELL_CURSE_OF_BLOOD", CURSE), ("SPELL_CLOT_ABSORBED", ABSORBED),
                            ("SPELL_PUDDLE_TICK", TICK), ("SPELL_PUDDLE_LOOK", LOOK)):
            self.assertRegex(dt, rf"\b{name} = {value}\b", name)
            self.assertRegex(_header(), rf"\b{name}\s*=\s*{value},", name)
        self.assertIn(f"SPELLS_USED = {len(mine)}", dt)

    def test_curse_of_blood(self):
        s = self.spells[CURSE]
        self.assertEqual(int(s["school"]), SCHOOL_SHADOW)
        self.assertEqual(int(s["dispel"]), DISPEL_CURSE)
        self.assertEqual(int(s["cast_time_ms"]), int(_header_number("kCurseCastMs")))
        self.assertGreaterEqual(int(s["cast_time_ms"]), int(_shared_number("kWarningFloorMs")))
        self.assertEqual(int(s["duration_ms"]), int(_header_number("kCurseDurationMs")))
        e = _effect(s)
        self.assertEqual(int(e["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(e["base_points"]), int(_header_number("kCursePct")))
        self.assertEqual(int(e["die_sides"]), 0)
        self.assertEqual(int(e["misc_value"]), SCHOOL_MASK_PHYSICAL)
        self.assertEqual(_raw(s, "InterruptFlags"), 0)       # never a kick: the descriptor lists none
        self.assertEqual(_raw(s, "PreventionType"), 0)
        self.assertEqual(_raw(s, "SpellVisualID_1"), _visual("TB_CURSE"))
        self.assertEqual(_visual("TB_CURSE"), 876)           # stock Curse of Blood 8282's state
        for text in (_raw_text(s, "Description_Lang_enUS"), _raw_text(s, "AuraDescription_Lang_enUS")):
            self.assertTrue(text)
        self.assertEqual(self.common.aura_text(_raw_text(s, "AuraDescription_Lang_enUS")),
                         _raw_text(s, "AuraDescription_Lang_enUS"))     # number-free (rule 99)

    def test_clot_heal_and_puddle_tick(self):
        heal = self.spells[ABSORBED]
        self.assertEqual(int(_effect(heal)["type"]), EFFECT_HEAL)
        self.assertEqual(int(_effect(heal).get("base_points") or 0), 0)
        self.assertEqual(int(_effect(heal).get("die_sides") or 0), 0)
        self.assertTrue(_raw(heal, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertEqual(int(heal["cast_time_ms"]), 0)
        # 10% of his health: the cpp's heal is ClotHeal(max, kHealPct); the spell carries no number
        self.assertEqual(_header_number("kHealPct"), 10.0)

        tick = self.spells[TICK]
        hundredths = int(_header_number("kPuddleTickHundredths"))
        self.assertEqual(hundredths, int(_header_number("kPuddleTickPct")) * 100)
        self.assertEqual(int(_effect(tick)["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(int(_effect(tick)["base_points"]), hundredths - 1)     # shown value = base + 1 (die 1)
        self.assertEqual(int(_effect(tick)["die_sides"]), 1)
        self.assertEqual(_raw(tick, "EffectMiscValueB_1"), hundredths)          # heroic: the same number
        self.assertIn((TICK, "spell_dungeon_refflat_damage"), self.scripts)
        self.assertEqual(int(tick["school"]), SCHOOL_SHADOW)
        self.assertEqual(int(tick["cast_time_ms"]), 0)

    def test_puddle_look(self):
        look = self.spells[LOOK]
        self.assertEqual(int(look["duration_ms"]), -1)
        self.assertEqual(int(_effect(look)["apply_aura"]), AURA_DUMMY)
        self.assertFalse(int(look["attributes"]) & ATTR0_PASSIVE)     # a passive aura is never sent to the client
        self.assertEqual(_raw(look, "SpellVisualID_1"), _visual("TB_PUDDLE"))
        self.assertEqual(_visual("TB_PUDDLE"), 90601)
        self.assertTrue(int(look["attributes"]) & 0x00000080)         # DO_NOT_DISPLAY
        self.assertTrue(int(look["attributes"]) & 0x00000100)         # DO_NOT_LOG

    def test_creatures(self):
        boss = self.creatures[BOSS]
        self.assertEqual(boss["ScriptName"], "boss_the_tainted_blood_rework")
        self.assertEqual((int(boss["faction"]), int(boss["type"])), (FACTION_MONSTER, TYPE_NOT_SPECIFIED))
        self.assertEqual(int(self.models[BOSS]["CreatureDisplayID"]), _visual("DISPLAY_TAINTED_BLOOD"))

        clot = self.creatures[CLOT]
        self.assertEqual(clot["name"], "Clot")
        self.assertEqual(clot["ScriptName"], "npc_rfk_clot")
        self.assertEqual(clot["AIName"], "")
        self.assertEqual((int(clot["faction"]), int(clot["type"])), (FACTION_MONSTER, TYPE_NOT_SPECIFIED))
        self.assertEqual((int(clot["minlevel"]), int(clot["maxlevel"]), int(clot["unit_class"])), (27, 27, 1))
        self.assertEqual(math.ceil(float(clot["HealthModifier"]) * BASE_HEALTH_WARRIOR_27),
                         self._clot_health())
        self.assertEqual(float(clot["DamageModifier"]), 0.0)          # no melee (s7 #33)
        for column in ("lootid", "pickpocketloot", "skinloot", "mingold", "maxgold"):
            self.assertEqual(int(clot[column]), 0, column)
        flags = int(clot["flags_extra"])
        self.assertEqual(flags & FLAGS_EXTRA_ASSIST, FLAGS_EXTRA_ASSIST)    # rule 29 on the add
        self.assertTrue(flags & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(self.models[CLOT]["CreatureDisplayID"]), _visual("DISPLAY_CLOT"))
        self.assertEqual(int(clot.get("unit_flags") or 0), 0)               # attackable and selectable

        stalker = self.creatures[STALKER]
        self.assertEqual(stalker["ScriptName"], "npc_rfk_tainted_puddle")
        self.assertEqual(int(stalker["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
        self.assertTrue(int(stalker["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(self.models[STALKER]["CreatureDisplayID"]), DISPLAY_INVISIBLE_STALKER)
        self.assertEqual(stalker.get("difficulty_entry_1", 0), 0)                     # stalkers get no heroic template

    @staticmethod
    def _clot_health() -> int:
        match = re.search(r"kClot\{ (\d+), (\d+) \}", SHARED_HEADER.read_text(encoding="utf-8"))
        assert match
        return int(match.group(1))

    def test_registered_scripts_are_bound(self):
        text = CPP.read_text(encoding="utf-8")
        registered = set(re.findall(r"^\s*RegisterDungeonReworkCreatureAI\((\w+),", text, re.M))
        bound = {self.creatures[e]["ScriptName"] for e in (BOSS, CLOT, STALKER)}
        self.assertEqual(registered, bound)

    def test_heroic_link_follows_the_prediction(self):
        for entry in (BOSS, CLOT):
            row = self.creatures[entry]
            try:
                expected = self.common.heroic_entry(entry)
            except KeyError:
                self.assertEqual(row.get("difficulty_entry_1", 0), 0, entry)     # WP-H has not named it yet
            else:
                self.assertEqual(int(row["difficulty_entry_1"]), expected, entry)

    def test_texts(self):
        common, texts, comment = _texts()
        self.assertEqual([t["group"] for t in texts], [0, 1, 2])
        for t in texts:
            self.assertEqual(t["type"], common.TEXT_TYPE_BOSS_EMOTE)
            self.assertTrue(t["text"].startswith("%s "))
        groups = dict(re.findall(r"(EMOTE_\w+)\s*=\s*(\d+),", _header()))
        self.assertEqual(sorted(int(v) for v in groups.values()), [0, 1, 2])
        self.assertEqual(comment, "The Tainted Blood (Razorfen Kraul build D9)")


def _raw_text(spell: dict, column: str) -> str:
    return str((spell.get("raw_overrides") or {}).get(column, "") or "")


class TaintedBloodSqlTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_spawn(self):
        self.assertEqual(_header_shared_guid(), SPAWN_GUID)
        deletes = [s for s in self.statements if s.startswith("DELETE FROM `creature` ")]
        self.assertEqual(deletes, [f"DELETE FROM `creature` WHERE `id` = {BOSS} AND `guid` = {SPAWN_GUID}"])
        inserts = [s for s in self.statements if s.startswith("INSERT INTO `creature` ")]
        self.assertEqual(len(inserts), 1)
        match = re.match(r"INSERT INTO `creature` \(([^)]*)\) VALUES \((.*)\)$", inserts[0])
        self.assertTrue(match)
        columns = [c.strip().strip("`") for c in match.group(1).split(",")]
        self.assertEqual(tuple(columns), INSERT_COLUMNS)
        values = _split_values(match.group(2))
        self.assertEqual(len(values), len(columns))                      # RB-94: values per INSERT
        row = dict(zip(columns, values))
        x, y, z, o = _shared_spot()
        self.assertEqual((int(row["guid"]), int(row["id"]), int(row["map"])), (SPAWN_GUID, BOSS, 47))
        self.assertEqual(int(row["spawnMask"]), 3)                       # normal and heroic
        self.assertEqual(int(row["phaseMask"]), 1)
        self.assertEqual((float(row["position_x"]), float(row["position_y"]), float(row["position_z"])), (x, y, z))
        self.assertAlmostEqual(float(row["orientation"]), 2 * math.pi - 1.31, places=3)    # ruling 32: -1.31
        self.assertAlmostEqual(float(row["orientation"]), o, delta=0.01)
        self.assertEqual(int(row["spawntimesecs"]), 86400)
        self.assertEqual(int(row["MovementType"]), 0)

    def test_hides_by_guid_and_id(self):
        updates = [s for s in self.statements if s.startswith("UPDATE `creature` ")]
        expected = [f"UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = {entry} AND `guid` = {guid}"
                    for entry, guid in HIDDEN]
        self.assertEqual(updates, expected)

    def test_texts_are_the_helpers_output(self):
        common, texts, comment = _texts()
        sql = common.creature_text_sql(BOSS, texts, comment)
        rendered = [" ".join(s.split()) for s in sql.split(";\n") if s.strip()]
        mine = [s for s in self.statements if "`creature_text`" in s]
        self.assertEqual(mine, rendered)

    def test_nothing_else_is_touched(self):
        for s in self.statements:
            self.assertTrue(s.startswith(("DELETE FROM `creature` ", "INSERT INTO `creature` ",
                                          "UPDATE `creature` ", "DELETE FROM `creature_text` ",
                                          "INSERT INTO `creature_text` ")), s[:60])
        body = " ".join(self.statements)
        for forbidden in ("creature_template", "smart_scripts", "waypoint", "creature_addon", "faction"):
            self.assertNotIn(forbidden, body)
        self.assertNotIn("\t", self.text)
        for line in self.text.splitlines():
            self.assertLessEqual(len(line), 120, line)
            self.assertEqual(line, line.rstrip(), line)


def _header_shared_guid() -> int:
    match = re.search(r"kTaintedBloodSpawnGuid\s*=\s*(\d+);", SHARED_HEADER.read_text(encoding="utf-8"))
    assert match
    return int(match.group(1))


def _shared_spot() -> tuple[float, float, float, float]:
    match = re.search(r"kTaintedBloodSpot\{\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f\s*\}",
                      SHARED_HEADER.read_text(encoding="utf-8"))
    assert match
    return tuple(float(g) for g in match.groups())


def _split_values(text: str) -> list[str]:
    """The comma-separated values of one VALUES row, a quoted string kept whole."""
    values, current, quote = [], "", False
    for ch in text:
        if ch == "'":
            quote = not quote
        if ch == "," and not quote:
            values.append(current.strip())
            current = ""
        else:
            current += ch
    values.append(current.strip())
    return values


if __name__ == "__main__":
    unittest.main()
