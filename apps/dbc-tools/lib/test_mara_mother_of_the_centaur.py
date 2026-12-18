"""
Maraudon build D9H, Mother of the Centaur: source/npcs/maraudon/theradras_hard_mode.py against its C++
(modules/mod-dungeon-bosses src/Maraudon/MotherOfTheCentaurLogic.h, MaraudonRework.h) and its SQL rev
(data/sql/updates/pending_db_world/rev_theradras_hard_mode_maraudon.sql). WP-S0's stub checks are kept (the ids in the
slices, the Bound Spirit's entry and script).

Checks:
  - the 14 spells sit in D9H's slice (222910-223009) at the header's ids and count; every id the file names in the
    spell or creature reservation sits in its slices;
  - the header's Tune agrees with the file's numbers (the bars, the heals, Blood, the haste, the root, the gossip ids);
  - the bars: Mending kickable (InterruptFlags 15, PreventionType 1, 3 s), Stampede and Sweep not (2 s); the hits are
    resolve copies (Physical); Blood and the haste stacking self auras; the root a Root-mechanic debuff that honors
    immunities; the heals HEAL_PCT 4 and 5; the looks on V's ids; number-free aura lines;
  - the creatures: the five Khans (level 60 elites, faction 134, the stock type and looks, 1972, 50,000 at level 60,
    no loot, XP or instance bind, the Khan script), the War Standard (15,000), Zaetar freed and the Bound Spirit
    (faction 35, immune to players and creatures, the Bound Spirit's gossip menu and S0's script name), the ghosts
    (copies of 12239-12241 with the gossip menu and the ghost script, standing still);
  - the SQL rev: the texts (creature_text_sql of TEXTS, ZAETAR_TEXTS, BOUND_TEXTS, whitespace aside), the two npc_text
    rows and the gossip menus, the four spawns at the header's points (spawnMask 3, deleted by guid and id, the live
    table's 25 columns).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_mother_of_the_centaur.py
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
from lib.test_mara_npcs import HEADER, PACKAGE, load_common  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
LOGIC = MODULE_DIR / "MotherOfTheCentaurLogic.h"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_theradras_hard_mode_maraudon.sql"
FILE = PACKAGE / "theradras_hard_mode.py"
SPELLS = (222910, 223009)
CREATURES = (302100, 302111)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)

ORDER = ("BLOOD_OF_THE_KHANS", "MENDING_BAR", "MENDING_HEAL", "STAMPEDE_BAR", "STAMPEDE_HIT", "STAMPEDE_LOOK",
         "SWEEP_BAR", "SWEEP_HIT", "WAR_STANDARD_HASTE", "VOLLEY_LOOK", "VOLLEY_HIT", "ZAETAR_ROOT", "ZAETAR_HEAL",
         "BOUND_CALM")
IDS = {name: SPELLS[0] + i for i, name in enumerate(ORDER)}
KHANS = {302100: ("Gelk", 0), 302101: ("Kolk", 1), 302102: ("Magra", 2), 302103: ("Maraudos", 3),
         302104: ("Veng", 4)}
GHOSTS = {302108: ("Spirit of Gelk", "The Second Kahn", 42, 0), 302109: ("Spirit of Kolk", "The First Kahn", 43, 1),
          302110: ("Spirit of Magra", "The Third Kahn", 43, 2)}
WAR_STANDARD = 302105
ZAETAR_FREED = 302106
BOUND_SPIRIT = 302107
SPAWNS = {3021070: (302107, "kBoundSpiritSpot"), 3021080: (302108, "kGelkGhostSpot"),
          3021090: (302109, "kKolkGhostSpot"), 3021100: (302110, "kMagraGhostSpot")}
BASEHP_WARRIOR_60 = 3052            # creature_classlevelstats level 60 class 1 basehp0 (SELECT 2026-12-17)

SCHOOL_NORMAL = 1
SCHOOL_NATURE = 8
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
EFFECT_HEAL_PCT = 136
AURA_MOD_ROOT = 26
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_MELEE_HASTE = 138
MECHANIC_ROOT = 7
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_NO_XP = 0x00000040
UNIT_FLAG_NON_ATTACKABLE = 0x2
UNIT_FLAG_IMMUNE_TO_PC = 0x100
UNIT_FLAG_IMMUNE_TO_NPC = 0x200
NPCFLAG_GOSSIP = 0x1
TEXT_TYPE_WHISPER = 15


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "theradras_hard_mode.py"):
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


def _module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """The file's text declarations, read from its source (the file needs the registry to import)."""
    common = _module("mara_d9h_common", PACKAGE / "_common.py")
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_TYPE_WHISPER =")
    end = src.index("# --- helpers")
    namespace = {"boss_emote": common.boss_emote, "yell": common.yell, "say": common.say,
                 "BOUND_SPIRIT_TEXT": 900192, "GHOST_TEXT": 900193}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _logic() -> str:
    return LOGIC.read_text(encoding="utf-8")


def _logic_number(name: str) -> float:
    """A constant of the header: `kName = 3000;` or `kName = 8.f;`."""
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _logic())
    assert match, name
    return float(match.group(1))


def _file_number(name: str) -> float:
    match = re.search(rf"^{name}\s*=\s*(-?[\d.]+)", FILE.read_text(encoding="utf-8"), flags=re.M)
    assert match, name
    return float(match.group(1))


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    joined = re.sub(r"'\s*\n\s*'", "", text)        # the rev's long strings are split across lines
    return [" ".join(s.split()) for s in joined.split(";") if s.strip()]


def _point(name: str) -> tuple[float, float, float, float]:
    match = re.search(rf"Point3 constexpr {name}\{{ ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f \}};",
                      HEADER.read_text(encoding="utf-8"))
    assert match, name
    return tuple(float(v) for v in match.groups())


class MaraMotherOfTheCentaurTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if SPELLS[0] <= int(e["id"]) <= SPELLS[1]}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(m["CreatureID"]): m for m in reg.creature_template_models}
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()
        cls.header = HEADER.read_text()
        cls.visuals = _module("mara_d9h_visuals", PACKAGE / "_visuals.py")
        cls.sql = _statements(SQL_REV)

    # ---- S0's stub checks ------------------------------------------------------------------------------------------

    def test_the_bound_spirit(self):
        self.assertEqual(self.common.ZAETAR_BOUND_SPIRIT, BOUND_SPIRIT)
        self.assertTrue(CREATURES[0] <= self.common.ZAETAR_BOUND_SPIRIT <= CREATURES[1])
        self.assertIn(f'kBoundSpiritScriptName[] = "{self.common.ZAETAR_BOUND_SPIRIT_SCRIPT}"', self.header)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)

    # ---- spells ----------------------------------------------------------------------------------------------------

    def test_spells_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(SPELLS[0], SPELLS[0] + len(ORDER))))
        self.assertEqual(id_blocks.out_of_reservation("maraudon", {"spell": mine}), [])
        self.assertEqual(int(_logic_number("kSpellsUsed")), len(mine))
        self.assertEqual(int(_file_number("SPELLS_USED")), len(mine))
        for offset, name in enumerate(ORDER):
            self.assertIsNotNone(re.search(rf"\bSPELL_{name}\s*=\s*kSpellSlice\.first \+ {offset},", _logic()), name)
            self.assertEqual(int(_file_number(f"SPELL_{name}")), IDS[name], name)

    def test_tune_numbers_agree(self):
        for header, local in (("kBloodPct", "BLOOD_PCT"), ("kMendingCastMs", "MENDING_CAST_MS"),
                              ("kMendingHealPct", "MENDING_HEAL_PCT"), ("kStampedeCastMs", "STAMPEDE_CAST_MS"),
                              ("kSweepCastMs", "SWEEP_CAST_MS"), ("kStandardHastePct", "STANDARD_HASTE_PCT"),
                              ("kZaetarRootMs", "ZAETAR_ROOT_MS"), ("kZaetarHealPct", "ZAETAR_HEAL_PCT")):
            self.assertEqual(_logic_number(header), _file_number(local), header)
        for header, local in (("kBoundSpiritMenu", "BOUND_SPIRIT_MENU"), ("kBoundSpiritText", "BOUND_SPIRIT_TEXT"),
                              ("kGhostMenu", "GHOST_MENU"), ("kGhostText", "GHOST_TEXT")):
            self.assertEqual(_logic_number(header), _file_number(local), header)

    def test_the_bars(self):
        mending = self.spells[IDS["MENDING_BAR"]]
        self.assertEqual(int(mending["cast_time_ms"]), 3000)
        self.assertEqual(_raw(mending, "InterruptFlags"), 15)       # the kick table: Gelk (HM), Mother's Mending
        self.assertEqual(_raw(mending, "PreventionType"), 1)
        self.assertEqual(int(_effect(mending)["type"]), EFFECT_DUMMY)
        for name in ("STAMPEDE_BAR", "SWEEP_BAR"):
            s = self.spells[IDS[name]]
            self.assertEqual(int(s["cast_time_ms"]), 2000, name)
            self.assertEqual(_raw(s, "InterruptFlags"), 0, name)    # must land
            self.assertEqual(_raw(s, "PreventionType"), 0, name)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_DUMMY, name)

    def test_the_hits(self):
        for name in ("STAMPEDE_HIT", "SWEEP_HIT", "VOLLEY_HIT"):
            s = self.spells[IDS[name]]
            self.assertEqual(int(s["school"]), SCHOOL_NORMAL, name)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE, name)
        for name, pct in (("MENDING_HEAL", 4), ("ZAETAR_HEAL", 5)):
            s = self.spells[IDS[name]]
            self.assertEqual(int(_effect(s)["type"]), EFFECT_HEAL_PCT, name)
            self.assertEqual(int(_effect(s)["base_points"]), pct, name)
            self.assertEqual(int(s["school"]), SCHOOL_NATURE, name)

    def test_the_auras(self):
        for name, aura, pct in (("BLOOD_OF_THE_KHANS", AURA_MOD_DAMAGE_PERCENT_DONE, 20),
                                ("WAR_STANDARD_HASTE", AURA_MOD_MELEE_HASTE, 5)):
            s = self.spells[IDS[name]]
            self.assertEqual(int(_effect(s)["apply_aura"]), aura, name)
            self.assertEqual(int(_effect(s)["base_points"]), pct, name)
            self.assertEqual(_raw(s, "CumulativeAura"), 255, name)
            self.assertEqual(int(s["duration_ms"]), -1, name)
            self.assertTrue(int(s["attributes"]) & ATTR0_NO_IMMUNITIES, name)
        root = self.spells[IDS["ZAETAR_ROOT"]]
        self.assertEqual(int(_effect(root)["apply_aura"]), AURA_MOD_ROOT)
        self.assertEqual(int(root["mechanic"]), MECHANIC_ROOT)
        self.assertEqual(int(root["duration_ms"]), 3000)
        self.assertTrue(int(root["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertFalse(int(root["attributes"]) & ATTR0_NO_IMMUNITIES)     # s10 #5 A: 1980 lacks ROOT
        self.assertEqual(int(root.get("dispel", 0) or 0), 0)
        self.assertEqual(int(self.spells[IDS["BOUND_CALM"]]["duration_ms"]), -1)

    def test_the_looks(self):
        v = self.visuals
        for name, look in (("MENDING_HEAL", v.TH_HEAL), ("ZAETAR_HEAL", v.TH_HEAL), ("STAMPEDE_LOOK", v.TH_STAMPEDE),
                           ("VOLLEY_LOOK", v.TH_VOLLEY), ("ZAETAR_ROOT", v.SV_ROOTS),
                           ("BOUND_CALM", v.SHIPPED_CALM)):
            self.assertEqual(_raw(self.spells[IDS[name]], "SpellVisualID_1"), look, name)
        for spell_id, s in self.spells.items():
            for column, value in (s.get("raw_overrides") or {}).items():
                if column.startswith("AuraDescription") and isinstance(value, str):
                    self.assertFalse(re.search(r"\d", value), (spell_id, column))

    # ---- creatures -------------------------------------------------------------------------------------------------

    def test_the_khans(self):
        for entry, (name, index) in KHANS.items():
            c = self.creatures[entry]
            self.assertEqual(c["name"], name)
            self.assertEqual(c["ScriptName"], "npc_mara_mother_khan_rework")
            self.assertEqual(int(c["faction"]), 134)
            self.assertEqual((int(c["minlevel"]), int(c["maxlevel"]), int(c["rank"])), (60, 60, 1))
            self.assertEqual(int(c["type"]), 6)
            self.assertEqual(int(c["CreatureImmunitiesId"]), self.common.IMMUNITY_MARA_BOSS)
            self.assertAlmostEqual(float(c["HealthModifier"]) * BASEHP_WARRIOR_60, 50000, delta=5)
            self.assertEqual(int(c["lootid"]), 0)
            flags = int(c["flags_extra"])
            self.assertFalse(flags & FLAGS_EXTRA_INSTANCE_BIND)
            self.assertTrue(flags & FLAGS_EXTRA_NO_XP)
            self.assertEqual(c.get("AIName", ""), "")
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), self.visuals.HM_KHAN_CDI[index])
        self.assertIn('kKhanScriptName[] = "npc_mara_mother_khan_rework"', _logic())

    def test_the_standard_and_zaetar(self):
        banner = self.creatures[WAR_STANDARD]
        self.assertEqual(banner["ScriptName"], "npc_mara_war_standard_rework")
        self.assertAlmostEqual(float(banner["HealthModifier"]) * BASEHP_WARRIOR_60, 15000, delta=5)
        self.assertEqual(float(banner["DamageModifier"]), 0.0)
        self.assertEqual(int(banner["faction"]), 134)
        self.assertEqual(int(self.models[WAR_STANDARD]["CreatureDisplayID"]), self.visuals.TH_BANNER_CDI)
        for entry, script in ((ZAETAR_FREED, "npc_mara_zaetar_freed_rework"),
                              (BOUND_SPIRIT, self.common.ZAETAR_BOUND_SPIRIT_SCRIPT)):
            c = self.creatures[entry]
            self.assertEqual(c["ScriptName"], script)
            self.assertEqual(int(c["faction"]), 35)                 # rule 141
            flags = int(c["unit_flags"])
            self.assertTrue(flags & UNIT_FLAG_IMMUNE_TO_PC and flags & UNIT_FLAG_IMMUNE_TO_NPC, entry)
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), self.visuals.HM_SPIRIT_CDI)
        self.assertTrue(int(self.creatures[ZAETAR_FREED]["unit_flags"]) & UNIT_FLAG_NON_ATTACKABLE)
        bound = self.creatures[BOUND_SPIRIT]
        self.assertEqual(bound["name"], "Zaetar's Bound Spirit")
        self.assertTrue(int(bound["npcflag"]) & NPCFLAG_GOSSIP)
        self.assertEqual(int(bound["gossip_menu_id"]), 5300068)

    def test_the_ghosts(self):
        for entry, (name, subname, level, index) in GHOSTS.items():
            c = self.creatures[entry]
            self.assertEqual(c["name"], name)
            self.assertEqual(c["subname"], subname)
            self.assertEqual((int(c["minlevel"]), int(c["maxlevel"])), (level, level))
            self.assertEqual(int(c["faction"]), 35)
            self.assertEqual(c["ScriptName"], "npc_mara_khan_ghost_rework")
            self.assertEqual(c.get("AIName", ""), "")
            self.assertTrue(int(c["npcflag"]) & NPCFLAG_GOSSIP)
            self.assertEqual(int(c["gossip_menu_id"]), 5300069)
            self.assertEqual(int(c["MovementType"]), 0)
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), self.visuals.HM_GHOST_CDI[index])

    # ---- the SQL rev -----------------------------------------------------------------------------------------------

    def test_the_rev_texts(self):
        common, ns = _texts()
        for entry, lines, comment in ((12201, ns["TEXTS"], ns["TEXT_COMMENT"]),
                                      (ZAETAR_FREED, ns["ZAETAR_TEXTS"], ns["ZAETAR_TEXT_COMMENT"]),
                                      (BOUND_SPIRIT, ns["BOUND_TEXTS"], ns["BOUND_TEXT_COMMENT"])):
            rendered = [" ".join(s.split()) for s in common.creature_text_sql(entry, lines, comment).split(";")
                        if s.strip()]
            for statement in rendered:
                self.assertIn(statement, self.sql, entry)
        self.assertEqual(sorted(line["group"] for line in ns["TEXTS"]), [10, 11, 12])     # D9H's groups 10-19
        self.assertEqual(ns["BOUND_TEXTS"][0]["type"], TEXT_TYPE_WHISPER)
        for name, group in (("YELL_MOTHER_START", 10), ("EMOTE_KHAN_ARRIVES", 11), ("EMOTE_MENDING", 12)):
            self.assertRegex(_logic(), rf"{name}\s*=\s*Theradras::kTextGroupHardModeFirst \+ {group - 10},")

    def test_the_rev_gossip(self):
        _common, ns = _texts()
        for text_id, line in ns["NPC_TEXTS"].items():
            sql_line = line.replace("'", "''")
            self.assertTrue(any(f"({text_id}, '{sql_line}', '{sql_line}', 0, 0, 1)" in s for s in self.sql), text_id)
        self.assertIn("DELETE FROM `npc_text` WHERE `ID` IN (900192, 900193)", self.sql)
        self.assertIn("DELETE FROM `gossip_menu` WHERE `MenuID` IN (5300068, 5300069)", self.sql)
        self.assertTrue(any("(5300068, 900192)" in s and "(5300069, 900193)" in s for s in self.sql))

    def test_the_rev_spawns(self):
        insert = next(s for s in self.sql if s.startswith("INSERT INTO `creature` ("))
        columns = re.search(r"\(([^)]*)\) VALUES", insert).group(1)
        self.assertEqual(len(columns.split(",")), 25)               # RB-94: the live table's columns
        for guid, (entry, point) in SPAWNS.items():
            self.assertIn(f"DELETE FROM `creature` WHERE `guid` = {guid} AND `id` = {entry}", self.sql)
            x, y, z, o = _point(point)
            row = re.search(rf"\({guid}, {entry}, 349, 0, 0, (\d+), 1, 0, ([-\d.]+), ([-\d.]+), ([-\d.]+), ([-\d.]+),",
                            insert)
            self.assertIsNotNone(row, guid)
            self.assertEqual(int(row.group(1)), 3, guid)            # rule 142: both difficulties
            for got, want in zip(row.groups()[1:], (x, y, z, o)):
                self.assertAlmostEqual(float(got), want, places=2)


if __name__ == "__main__":
    unittest.main()
