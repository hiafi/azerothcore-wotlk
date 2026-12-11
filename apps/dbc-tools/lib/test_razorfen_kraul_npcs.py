"""
Razorfen Kraul build WP-S0, the data skeleton: source/npcs/razorfen_kraul/ against the skeleton's C++
(modules/mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h, the instance and the WPs' files) and the S0 SQL
rev.

Checks:
  - the eight stock bosses (Roogug 6168, Jargba 4428, Aggem 4424, Ramtusk 4420, Halmgar 4842, Agathelos 4422, the
    Blind Hunter 4425, Charlga 4421) are bound by a creature_template_columns() edit to their script name, with
    SmartAI off, immunity 1977 (Charlga 1978, s7 #8), INSTANCE_BIND with both assist flags, detection range 12, the
    stock DamageModifier and faction (not set) and the normal health of handoff s3.6 (the header's Health table, on
    the class and level base); the Boar Spirit 6021 and the Spearhides 4438 carry their scripts with SmartAI off;
  - The Tainted Blood 301898 is a full new row with the same boss columns, its display and the header's numbers;
  - a registered name is always bound, and a bound name is registered (a registered, unbound name logs "is not
    assigned" at boot, R-1-FW m-4; a bound, unregistered one runs no AI);
  - the S0 rev drops the SmartAI of exactly the nine entries (rule 9), keeps the ward door's, and inserts the
    immunity set 1978: 1977's mask without SNARE, nothing else;
  - the header's spell slices tile the `razorfen_kraul` spell reservation, and its creature ids sit in the creature
    reservation;
  - the _common.py text helpers render the live creature_text columns and refuse a number in aura text.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_npcs.py
"""

from __future__ import annotations

import importlib.util
import math
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
HEADER = MODULE_DIR / "RazorfenKraulRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
S0_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_skeleton_razorfen_kraul.sql"

IMMUNITY_RFK_BOSS = 1977
IMMUNITY_CHARLGA = 1978
IMMUNITY_1977_MECHANICS = 1234599078   # creature_immunities 1977 MechanicsMask (SELECT 2026-12-10)
MECHANIC_FEAR, MECHANIC_SNARE, MECHANIC_STUN, MECHANIC_HORROR = 5, 11, 12, 24   # SharedDefines.h
BOSS_FLAGS_EXTRA = 0x1 | 0x02000000 | 0x04000000
BOSS_DETECTION_RANGE = 12.0

# creature_classlevelstats basehp0 (SELECT 2026-12-10): (class, level)
BASE_HEALTH = {(2, 26): 651, (1, 27): 800, (2, 27): 690}

# entry: (script name, the header's Health / HealthModifier name, (class, level))
BOSSES = {
    6168: ("boss_roogug_rework", "kRoogug", (2, 26)),
    4428: ("boss_death_speaker_jargba_rework", "kJargba", (2, 27)),
    4424: ("boss_aggem_thorncurse_rework", "kAggem", (2, 27)),
    4420: ("boss_overlord_ramtusk_rework", "kRamtusk", (1, 27)),
    4842: ("boss_earthcaller_halmgar_rework", "kHalmgar", (2, 27)),
    4422: ("boss_agathelos_the_raging_rework", "kAgathelos", (1, 27)),
    4425: ("boss_blind_hunter_rework", "kBlindHunter", (1, 27)),
    4421: ("boss_charlga_razorflank_rework", "kCharlga", (2, 27)),
}
TAINTED_BLOOD = 301898
ADDS = {6021: "npc_rfk_boar_spirit_rework", 4438: "npc_rfk_spearhide_rework"}

# the stock SmartAI rows the S0 rev drops (SELECT 2026-12-10: 30 rows); the ward door GO keeps its own
SMART_DROPPED = (6168, 4428, 4424, 4420, 4842, 4422, 4425, 4421, 4438)


def _load():
    t = id_blocks
    return registry.load_class_package(
        PACKAGE, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _registered(macro: str) -> set[str]:
    names = set()
    for path in MODULE_DIR.glob("*.cpp"):
        names.update(re.findall(rf"^\s*{macro}\((\w+),", path.read_text(), re.M))
    return names


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class RazorfenKraulSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.rows = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in cls.reg.creature_template_models}
        cls.creature_scripts = _registered("RegisterDungeonReworkCreatureAI")
        cls.rev = _statements(S0_REV)
        cls.header = HEADER.read_text()
        spec = importlib.util.spec_from_file_location("rfk_common", PACKAGE / "_common.py")
        cls.common = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(cls.common)

    def _header_health(self, name: str) -> int:
        found = re.findall(rf"NH<std::uint32_t> constexpr {name}\{{ (\d+), (\d+) \}};", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0][0])

    def _header_modifier(self, name: str) -> float:
        start = self.header.index("namespace HealthModifier")
        block = self.header[start:self.header.index("}", start)]
        found = re.findall(rf"float constexpr {name} = (\d+\.\d+)f;", block)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def _header_number(self, name: str) -> int:
        found = re.findall(rf"\b{name}\s*=\s*(\d+)[,;]", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def _check_boss_columns(self, row: dict, name: str, base: int, immunity: int):
        self.assertEqual(row["AIName"], "")
        self.assertEqual(int(row["CreatureImmunitiesId"]), immunity)
        self.assertEqual(int(row["flags_extra"]), BOSS_FLAGS_EXTRA)
        self.assertEqual(float(row["detection_range"]), BOSS_DETECTION_RANGE)
        self.assertAlmostEqual(float(row["HealthModifier"]), self._header_modifier(name), places=4)
        # the engine's rounding (ceil of base x float(mod)): at least the built health, within 5
        health = math.ceil(base * float(row["HealthModifier"]))
        self.assertGreaterEqual(health, self._header_health(name))
        self.assertLessEqual(health, self._header_health(name) + 5)

    def test_the_eight_bosses_are_bound(self):
        for entry, (script, name, base_key) in BOSSES.items():
            with self.subTest(entry=entry):
                row = self.edits.get(entry)
                self.assertIsNotNone(row, "no creature_template_columns() edit")
                self.assertEqual(row["ScriptName"], script)
                immunity = IMMUNITY_CHARLGA if entry == 4421 else IMMUNITY_RFK_BOSS
                self._check_boss_columns(row, name, BASE_HEALTH[base_key], immunity)
                self.assertNotIn("DamageModifier", row, "s3.6: stock boss melee on normal")
                self.assertNotIn("faction", row, "the factions stay stock")
                self.assertIn(f"{script}.cpp", self.header[self.header.index("kBossFiles"):])

    def test_the_adds_are_bound(self):
        for entry, script in ADDS.items():
            with self.subTest(entry=entry):
                row = self.edits[entry]
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(row["AIName"], "")
                self.assertNotIn("HealthModifier", row, "the add's WP sets its numbers")

    def test_the_tainted_blood(self):
        self.assertEqual(self._header_number("NPC_TAINTED_BLOOD"), TAINTED_BLOOD)
        self.assertNotIn(TAINTED_BLOOD, self.edits)
        row = self.rows[TAINTED_BLOOD]
        self.assertEqual(row["name"], "The Tainted Blood")
        self.assertEqual(row["ScriptName"], "boss_the_tainted_blood_rework")
        self.assertEqual((int(row["minlevel"]), int(row["maxlevel"]), int(row["unit_class"])), (27, 27, 1))
        self.assertEqual(int(row["rank"]), 1)
        self._check_boss_columns(row, "kTaintedBlood", BASE_HEALTH[(1, 27)], IMMUNITY_RFK_BOSS)
        self.assertEqual(int(row["lootid"]), 0, "L's list group")
        self.assertEqual(int(self.models[TAINTED_BLOOD]["CreatureDisplayID"]), 11140)
        self.assertIn("boss_the_tainted_blood_rework.cpp", self.header[self.header.index("kBossFiles"):])

    def test_registered_names_are_bound(self):
        bound = {r.get("ScriptName") for r in (*self.edits.values(), *self.rows.values())} - {None, ""}
        self.assertEqual(self.creature_scripts - bound, set(), "a registered name nothing binds (R-1-FW m-4)")
        self.assertEqual(bound - self.creature_scripts, set(), "a bound name nothing registers")
        self.assertNotIn("npc_willix_defense_rework", self.creature_scripts, "Q registers and binds Willix together")

    def test_the_common_tables_agree(self):
        c = self.common
        self.assertEqual(set(c.HEALTH_MODIFIER), {*BOSSES, TAINTED_BLOOD})
        self.assertEqual(set(c.SCRIPT_NAMES), {*BOSSES, TAINTED_BLOOD, *ADDS})
        self.assertEqual(c.IMMUNITY_RFK_BOSS, IMMUNITY_RFK_BOSS)
        self.assertEqual(c.IMMUNITY_CHARLGA, IMMUNITY_CHARLGA)
        self.assertEqual(self._header_number("kImmunityBoss"), IMMUNITY_RFK_BOSS)
        self.assertEqual(self._header_number("kImmunityCharlga"), IMMUNITY_CHARLGA)
        self.assertIn(f"kImmunityBossMask = {IMMUNITY_1977_MECHANICS}u;", self.header)

    def test_the_skeleton_rev(self):
        listed = ", ".join(str(e) for e in SMART_DROPPED)
        self.assertIn(f"DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN ({listed})", self.rev)
        self.assertEqual(len([s for s in self.rev if "smart_scripts" in s]), 1, "the ward door's SmartAI stays")
        self.assertFalse([s for s in self.rev if "`conditions`" in s], "the door's condition stays (s7 #14)")
        self.assertFalse([s for s in self.rev if re.match(r"(INSERT INTO|UPDATE|DELETE FROM) `creature` ", s)])
        self.assertFalse([s for s in self.rev if "creature_template" in s], "the bindings are dbc-tools rows")

    def test_the_charlga_immunity_set(self):
        mask = IMMUNITY_1977_MECHANICS & ~(1 << MECHANIC_SNARE)
        self.assertEqual(self.common.IMMUNITY_CHARLGA_MECHANICS, mask)
        for mechanic in (MECHANIC_FEAR, MECHANIC_HORROR, MECHANIC_STUN):
            self.assertTrue(mask >> mechanic & 1, mechanic)
        self.assertFalse(mask >> MECHANIC_SNARE & 1)
        self.assertTrue(IMMUNITY_1977_MECHANICS >> MECHANIC_SNARE & 1)
        self.assertIn(f"DELETE FROM `creature_immunities` WHERE `ID` = {IMMUNITY_CHARLGA}", self.rev)
        rows = [s for s in self.rev if s.startswith("INSERT INTO `creature_immunities`")]
        self.assertEqual(len(rows), 1)
        self.assertIn(f"({IMMUNITY_CHARLGA}, 0, 0, {mask}, '', '', 0, 0, '", rows[0])
        self.assertFalse([s for s in self.rev if "creature_immunities" in s and f"= {IMMUNITY_RFK_BOSS}" in s],
                         "1977 is Wailing Caverns' row: reused, never rewritten")

    def test_slices_tile_the_reservation(self):
        spell = id_blocks.RESERVATIONS["razorfen_kraul"]["spell"]
        found = re.findall(r"IdSlice constexpr kSpells(\w+)\{ (\d+), (\d+) \}", self.header)
        slices = {name: (int(a), int(b)) for name, a, b in found}
        self.assertEqual(slices.pop("Reservation"), (spell["start"], spell["end"]))
        parts = sorted(slices.values())
        self.assertEqual(parts[0][0], spell["start"])
        self.assertEqual(parts[-1][1], spell["end"])
        for (_a0, a1), (b0, _b1) in zip(parts, parts[1:]):
            self.assertEqual(b0, a1 + 1)
        creature = id_blocks.RESERVATIONS["razorfen_kraul"]["creature"]
        new = [int(e) for e in re.findall(r"NPC_\w+\s*=\s*(3018\d\d|3019\d\d),", self.header)]
        self.assertGreaterEqual(len(new), 15)
        for entry in new:
            self.assertTrue(creature["start"] <= entry <= creature["end"], entry)

    def test_text_helpers(self):
        c = self.common
        self.assertEqual(c.CREATURE_TEXT_COLUMNS, (
            "CreatureID", "GroupID", "ID", "Text", "Type", "Language", "Probability", "Emote", "Duration", "Sound",
            "BroadcastTextId", "TextRange", "comment"))
        lines = [c.yell(0, "The Kraul is ours!"), c.boss_emote(1, "begins to churn the blood!")]
        self.assertEqual(lines[0]["type"], 14)
        self.assertEqual(lines[1]["type"], 41)
        self.assertEqual(lines[1]["text"], "%s begins to churn the blood!")
        self.assertEqual(c.boss_emote(2, "%s roars.")["text"], "%s roars.")
        sql = c.creature_text_sql(301898, lines, "The Tainted Blood")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 301898 AND `GroupID` IN (0, 1);", sql)
        values = re.findall(r"^\((.*)\)[,;]$", sql, re.M)
        self.assertEqual(len(values), 2)
        for value in values:
            self.assertEqual(len(re.findall(r"'(?:[^']|'')*'|-?\d+", value)), len(c.CREATURE_TEXT_COLUMNS))
        self.assertIn("''", c.creature_text_sql(4421, [c.say(0, "Don't.")], "x"))
        self.assertEqual(c.aura_text("Damage taken increased."), "Damage taken increased.")
        for bad in ("Damage taken increased by 10%.", "Deals $s1 damage."):
            with self.assertRaises(ValueError):
                c.aura_text(bad)
        with self.assertRaises(ValueError):
            c.creature_text_sql(1, [c.yell(0, "a"), c.yell(0, "b")], "x")


if __name__ == "__main__":
    unittest.main()
