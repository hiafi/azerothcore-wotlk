"""
Maraudon build WP-D8, Tinkerer Gizlock: source/npcs/maraudon/tinkerer_gizlock.py against its C++
(modules/mod-dungeon-bosses src/Maraudon/GizlockLogic.h, MaraudonRework.h) and its SQL rev
(data/sql/updates/pending_db_world/rev_tinkerer_gizlock_maraudon.sql).

Checks:
  - the file binds 13601 once through boss_binding (S0's stock immunity -65 kept);
  - the sixteen spells sit in his slice (222760-222829) at the header's ids and count; every id the file names in the
    spell or creature reservation sits in his slices;
  - the header's Tune numbers agree with the file's (the three bars, the glow and sight, the channel, the beacon, the
    sight's type and value);
  - the bars are not interruptible dummies; the hits are Fire resolve copies or exact script hits; the sight is an
    invisibility detection aura; the channel look is a channeled dummy; no WRONG look (148, 12861, 2857, 10873) is
    wired;
  - the helpers 302084 and 302085: not selectable, no loot or XP, the mine's and the invisible display;
  - the SQL rev deletes the stock smart_scripts rows 0-4 and writes creature_text_sql(13601, TEXTS, TEXT_COMMENT)
    (whitespace aside), never touching group 0; the texts match the header's groups and types.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_gizlock.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = MODULE_DIR / "GizlockLogic.h"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_tinkerer_gizlock_maraudon.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "maraudon"
FILE = PACKAGE / "tinkerer_gizlock.py"

ENTRY = 13601
SLICE = range(222760, 222830)
CREATURE_SLICE = range(302084, 302092)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)
ORDER = ("BOMB_BAR", "BOMB_HIT", "BOMB_LOOK", "MINE_HIT", "MINE_BLAST_LOOK", "MINE_GLOW", "MINE_SELF_HIT", "FLASH_BAR",
         "FLASH_HIT", "FLASH_SIGHT", "GUN_WINDUP", "GUN_CHANNEL", "GUN_FLAME", "BEACON", "FURROW", "SHOOT_LOOK")
(BOMB_BAR, BOMB_HIT, BOMB_LOOK, MINE_HIT, MINE_BLAST_LOOK, MINE_GLOW, MINE_SELF_HIT, FLASH_BAR, FLASH_HIT, FLASH_SIGHT,
 GUN_WINDUP, GUN_CHANNEL, GUN_FLAME, BEACON, FURROW, SHOOT_LOOK) = range(222760, 222776)
MINE, BLAST = 302084, 302085

SCHOOL_FIRE = 4
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
EFFECT_APPLY_AURA = 6
AURA_DUMMY = 4
AURA_MOD_INVISIBILITY_DETECT = 19
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR1_IS_CHANNELED = 0x00000004
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_NO_XP = 0x00000040
UNIT_FLAG_NOT_SELECTABLE = 0x02000000
TEXT_TYPE_YELL = 14
TEXT_TYPE_BOSS_EMOTE = 41
WRONG_LOOKS = {148, 12861, 2857, 10873}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "tinkerer_gizlock.py"):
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
    """_common.py alone (no relative imports), for creature_text_sql and the tables."""
    spec = importlib.util.spec_from_file_location("mara_d8_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """tinkerer_gizlock.py's TEXTS and TEXT_COMMENT, read from its source (the file needs the registry to import)."""
    common = _common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    end = src.index("# --- helpers")
    namespace = {"boss_emote": common.boss_emote, "yell": common.yell}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace["TEXTS"], namespace["TEXT_COMMENT"]


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    """A constant of the header: `kName = 3000;` or `kName = 8.f;`."""
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _file_number(name: str) -> float:
    """A module-level `NAME = <number>` of tinkerer_gizlock.py."""
    match = re.search(rf"^{name}\s*=\s*(-?[\d.]+)", FILE.read_text(encoding="utf-8"), flags=re.M)
    assert match, name
    return float(match.group(1))


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class MaraGizlockStubTest(unittest.TestCase):
    """S0's stub checks (text only), kept."""

    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = _common()

    def test_binds_the_boss_once(self):
        self.assertIn("GIZLOCK = 13601", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(GIZLOCK,", self.text)), 1)
        self.assertIn("boss_binding(GIZLOCK", self.text)
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        self.assertIn(ENTRY, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertIn(value, SLICE, value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertIn(value, CREATURE_SLICE, value)


class GizlockDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.scripts = {}
        for row in reg.spell_script_names:
            cls.scripts.setdefault(int(row["spell_id"]), set()).add(row["ScriptName"])
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.text = FILE.read_text(encoding="utf-8")

    def test_the_binding_keeps_the_stock_immunity(self):
        self.assertIn("boss_binding(GIZLOCK))", self.text)
        immunity = [int(r["CreatureImmunitiesId"]) for r in self.edits.get(ENTRY, []) if "CreatureImmunitiesId" in r]
        self.assertEqual(immunity, [-65])
        script = [r["ScriptName"] for r in self.edits.get(ENTRY, []) if "ScriptName" in r]
        self.assertEqual(script, ["boss_tinkerer_gizlock_rework"])

    def test_spells_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(BOMB_BAR, SHOOT_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("maraudon", {"spell": mine}), [])
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        self.assertEqual(int(_file_number("SPELLS_USED")), len(mine))
        for offset, name in enumerate(ORDER):
            self.assertIsNotNone(re.search(rf"\bSPELL_{name}\s*=\s*kSpellSlice\.first \+ {offset},", _header()),
                                 name)
            self.assertEqual(int(_file_number(f"SPELL_{name}")), BOMB_BAR + offset, name)
        self.assertIsNotNone(re.search(r"NPC_HYPERTECH_MINE\s*=\s*kCreatureSlice\.first \+ 0,", _header()))
        self.assertIsNotNone(re.search(r"NPC_BOMB_BLAST\s*=\s*kCreatureSlice\.first \+ 1,", _header()))
        self.assertEqual(int(_file_number("HYPERTECH_MINE")), MINE)
        self.assertEqual(int(_file_number("BOMB_BLAST")), BLAST)

    def test_tune_numbers_agree(self):
        for header, file in (("kBombCastMs", "BOMB_CAST_MS"), ("kFlashCastMs", "FLASH_CAST_MS"),
                             ("kFlashGlowMs", "FLASH_GLOW_MS"), ("kGunWindupMs", "GUN_WINDUP_MS"),
                             ("kGunChannelMs", "GUN_CHANNEL_MS"), ("kBeaconMs", "BEACON_MS"),
                             ("kSightType", "SIGHT_TYPE"), ("kSightDetect", "SIGHT_DETECT")):
            self.assertEqual(_header_number(header), _file_number(file), header)
        self.assertEqual(int(self.spells[BOMB_BAR]["cast_time_ms"]), int(_header_number("kBombCastMs")))
        self.assertEqual(int(self.spells[FLASH_BAR]["cast_time_ms"]), int(_header_number("kFlashCastMs")))
        self.assertEqual(int(self.spells[GUN_WINDUP]["cast_time_ms"]), int(_header_number("kGunWindupMs")))
        self.assertEqual(int(self.spells[MINE_GLOW]["duration_ms"]), int(_header_number("kFlashGlowMs")))
        self.assertEqual(int(self.spells[FLASH_SIGHT]["duration_ms"]), int(_header_number("kFlashGlowMs")))
        self.assertEqual(int(self.spells[BEACON]["duration_ms"]), int(_header_number("kBeaconMs")))

    def test_the_bars(self):
        for spell_id in (BOMB_BAR, FLASH_BAR, GUN_WINDUP):
            s = self.spells[spell_id]
            self.assertGreaterEqual(int(s["cast_time_ms"]), 1500, spell_id)       # rule 7
            self.assertEqual(_raw(s, "InterruptFlags"), 0, spell_id)               # the kick table: none for him
            self.assertEqual(_raw(s, "PreventionType"), 0, spell_id)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_DUMMY, spell_id)

    def test_the_hits(self):
        for spell_id in (BOMB_HIT, MINE_HIT, GUN_FLAME):
            s = self.spells[spell_id]
            self.assertEqual(int(s["school"]), SCHOOL_FIRE, spell_id)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertIn("spell_boss_mechanics_resolve", self.scripts.get(spell_id, set()), spell_id)
        for spell_id in (FLASH_HIT, MINE_SELF_HIT):
            s = self.spells[spell_id]
            self.assertEqual(int(s["school"]), SCHOOL_FIRE, spell_id)
            e = _effect(s)
            self.assertEqual(int(e["type"]), EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertEqual(int(e.get("base_points", 0) or 0), 0, spell_id)
            self.assertEqual(int(e.get("die_sides", 0) or 0), 0, spell_id)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)
        self.assertEqual(int(_effect(self.spells[MINE_SELF_HIT])["implicit_target_a"]), 1)   # himself
        self.assertEqual(_raw(self.spells[FLASH_HIT], "SpellVisualID_1"), 94181)
        for spell_id in (FLASH_HIT, MINE_SELF_HIT):
            self.assertNotIn(spell_id, self.scripts)        # the script's own amount, no resolve filter

    def test_the_sight(self):
        s = self.spells[FLASH_SIGHT]
        e = _effect(s)
        self.assertEqual(int(e["type"]), EFFECT_APPLY_AURA)
        self.assertEqual(int(e["apply_aura"]), AURA_MOD_INVISIBILITY_DETECT)
        self.assertEqual(int(e["misc_value"]), 11)
        self.assertEqual(int(e["base_points"]), 10)
        self.assertTrue(int(s["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(int(s.get("dispel", 0) or 0), 0)

    def test_the_looks(self):
        self.assertEqual(_raw(self.spells[BOMB_LOOK], "SpellVisualID_1"), 94180)
        self.assertEqual(_raw(self.spells[MINE_BLAST_LOOK], "SpellVisualID_1"), 889)
        self.assertEqual(_raw(self.spells[MINE_GLOW], "SpellVisualID_1"), 94183)
        self.assertEqual(_raw(self.spells[GUN_CHANNEL], "SpellVisualID_1"), 94182)
        self.assertEqual(_raw(self.spells[BEACON], "SpellVisualID_1"), 94014)
        self.assertEqual(_raw(self.spells[FURROW], "SpellVisualID_1"), 94184)
        self.assertEqual(_raw(self.spells[SHOOT_LOOK], "SpellVisualID_1"), 567)
        self.assertGreater(float((self.spells[SHOOT_LOOK].get("raw_overrides") or {}).get("Speed", 0)), 0)
        self.assertTrue(_raw(self.spells[GUN_CHANNEL], "AttributesEx") & ATTR1_IS_CHANNELED)
        self.assertEqual(int(self.spells[FURROW]["duration_ms"]), -1)
        for spell_id, s in self.spells.items():
            self.assertNotIn(_raw(s, "SpellVisualID_1"), WRONG_LOOKS, spell_id)
        for spell_id in (BEACON, FLASH_SIGHT):
            aura = str((self.spells[spell_id].get("raw_overrides") or {}).get("AuraDescription_Lang_enUS", ""))
            self.assertTrue(aura, spell_id)
            self.assertFalse(re.search(r"[0-9$]", aura), spell_id)

    def test_the_helpers(self):
        for entry, name in ((MINE, "Hypertech Mine"), (BLAST, "Bomb Blast")):
            self.assertIn(entry, self.creatures)
            c = self.creatures[entry]
            self.assertEqual(c["name"], name)
            self.assertTrue(int(c["unit_flags"]) & UNIT_FLAG_NOT_SELECTABLE, entry)
            self.assertEqual(int(c["lootid"]), 0, entry)
            self.assertEqual(int(c["minlevel"]), 48, entry)
            flags = int(c["flags_extra"])
            self.assertFalse(flags & FLAGS_EXTRA_INSTANCE_BIND, entry)
            self.assertTrue(flags & FLAGS_EXTRA_NO_XP, entry)
            self.assertFalse(c.get("ScriptName"), entry)
            self.assertNotIn("difficulty_entry_1", {k for k, v in c.items() if v})
        self.assertIn("creature_model(HYPERTECH_MINE, display_id=GZ_MINE_CDI)", self.text)
        self.assertIn("creature_model(BOMB_BLAST, display_id=DISPLAY_INVISIBLE_STALKER)", self.text)


class GizlockRevTest(unittest.TestCase):
    def test_the_sql_rev(self):
        common, texts, comment = _texts()
        statements = _statements(SQL_REV)
        joined = " ".join(statements)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13601 AND `id` IN "
                      "(0, 1, 2, 3, 4)", joined)
        rendered = [" ".join(s.split()) for s in common.creature_text_sql(ENTRY, texts, comment).split(";")
                    if s.strip()]
        self.assertTrue(rendered)
        for statement in rendered:
            self.assertIn(statement, statements)
        touched = {re.search(r"(?:DELETE FROM|INSERT INTO) `(\w+)`", s).group(1) for s in statements}
        self.assertEqual(touched, {"smart_scripts", "creature_text"})
        self.assertNotIn("`GroupID` IN (0", joined)          # his stock aggro yell stays
        for statement in statements:
            if statement.startswith("INSERT INTO `creature_text`"):
                columns = re.search(r"\(([^)]*)\) VALUES", statement).group(1).split(",")
                self.assertEqual(len(columns), 13)

    def test_the_texts(self):
        _, texts, _ = _texts()
        header = _header()
        groups = {name: int(v) for name, v in re.findall(r"\b(TEXT_\w+)\s*=\s*(\d+),", header)}
        self.assertEqual(groups, {"TEXT_AGGRO": 0, "TEXT_MINE_TRIPPED": 1, "TEXT_GUN": 2, "TEXT_BEACON": 3})
        self.assertEqual({int(t["group"]) for t in texts}, {1, 2, 3})
        by_group = {int(t["group"]): t for t in texts}
        self.assertEqual(int(by_group[1]["type"]), TEXT_TYPE_YELL)
        for group in (2, 3):
            self.assertEqual(int(by_group[group]["type"]), TEXT_TYPE_BOSS_EMOTE)
            self.assertTrue(str(by_group[group]["text"]).startswith("%s "))
        self.assertIn("$n", str(by_group[3]["text"]))   # Talk(TEXT_BEACON, marked)


if __name__ == "__main__":
    unittest.main()
