"""
Razorfen Downs build WP-S0, the data skeleton: source/npcs/razorfen_downs/ and the S0 rows of
source/world/dungeons/razorfen_downs.py against the skeleton's C++ (modules/mod-dungeon-bosses
src/RazorfenDowns/RazorfenDownsRework.h, the instance and the stubs) and the S0 SQL rev.

Checks:
  - the six stock bosses (Tuten'kash 7355, Mordresh Fire Eye 7357, Glutton 8567, Amnennar the Coldbringer 7358,
    Plaguemaw the Rotting 7356, Ragglesnout 7354) are bound by a creature_template_columns() edit to their script name,
    with SmartAI off, immunity 1977, INSTANCE_BIND with both assist flags, detection range 12, the stock
    DamageModifier, faction, level and rank (not set) and the normal health of handoff s3.6 (the header's Health table,
    on the class base at level 37);
  - Belnistrasz 8516 is bound to the controller's script with SmartAI off, npcflag 1 (gossip only, Q: he gives no
    quest) and the gossip menu 5300066;
  - a registered creature name is always bound, and a bound name is registered (R-1-FW m-4);
  - the S0 rev: the bosses' SmartAI out, the gong's one ring (its rows, conditions, counters and summon group),
    Belnistrasz and Malcin moved, Glutton's path out, the s7 #18 and #23 neighbors hidden by guid and id, the
    Phylactery's template (the header's script name) and spawn (the header's spot and guid), and every INSERT's value
    count equal to its column list;
  - the Idol's encounter row 1179 (bit = its slot, credit Plaguemaw) and the world file's roles and extra creatures;
  - the header's spell slices tile the `razorfen_downs` spell reservation, and its creature ids sit in the creature
    reservation;
  - the _common.py text helpers render the live creature_text columns and refuse a number in aura text.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_npcs.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
HEADER = MODULE_DIR / "RazorfenDownsRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_downs"
WORLD_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "razorfen_downs.py"
S0_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_skeleton_razorfen_downs.sql"

IMMUNITY_RFD_BOSS = 1977
IMMUNITY_1977_MECHANICS = 1234599078   # creature_immunities 1977 MechanicsMask (SELECT 2026-12-12)
BOSS_FLAGS_EXTRA = 0x1 | 0x02000000 | 0x04000000
BOSS_DETECTION_RANGE = 12.0

# creature_classlevelstats basehp0 at level 37 (SELECT 2026-12-12): class -> base
BASE_HEALTH = {1: 1336, 2: 1093, 8: 970}

# entry: (script name, the header's Health / HealthModifier name, class)
BOSSES = {
    7355: ("boss_tutenkash_rework", "kTutenkash", 1),
    7357: ("boss_mordresh_fire_eye_rework", "kMordresh", 8),
    8567: ("boss_glutton_rework", "kGlutton", 1),
    7358: ("boss_amnennar_the_coldbringer_rework", "kAmnennar", 2),
    7356: ("boss_plaguemaw_rework", "kPlaguemaw", 1),
    7354: ("boss_ragglesnout_rework", "kRagglesnout", 8),
}
BELNISTRASZ = 8516

# s7 #18 A and #23 A: the hidden neighbors, (entry, guids)
HIDDEN = {
    7334: (31980, 42787), 7328: (31979,), 7329: (31978,),
    7352: (42678, 87197), 7341: (42681, 87226), 7348: (87227, 87196), 7344: (87224, 87198, 87199), 4076: (87200,),
}
HIDDEN_38B = (7344, 87221)  # s10 #38 B: the Warrior 2.8 yd from Glutton's corpse cell 2
MORDRESH_SKELETONS = tuple(g for g in range(87172, 87196) if g not in (87176, 87187))
HIDDEN_7343 = (42709, 42710, 87207, 87208)

# The live column lists of the tables the rev inserts into (SELECT 2026-12-12, information_schema)
LIVE_COLUMNS = {
    "creature_summon_groups": 11, "gameobject": 21, "gameobject_template": 35, "gameobject_template_addon": 9,
}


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


def _tuples(values: str) -> list[list[str]]:
    """The value tuples of an INSERT's VALUES part, each split into its top-level fields (quoted strings kept)."""
    rows, fields, depth, field, quoted, i = [], [], 0, "", False, 0
    while i < len(values):
        ch = values[i]
        if quoted:
            field += ch
            if ch == "'":
                if i + 1 < len(values) and values[i + 1] == "'":
                    field += "'"
                    i += 1
                else:
                    quoted = False
        elif ch == "'":
            quoted = True
            field += ch
        elif ch == "(":
            depth += 1
            if depth == 1:
                fields, field = [], ""
            else:
                field += ch
        elif ch == ")":
            depth -= 1
            if depth == 0:
                fields.append(field.strip())
                rows.append(fields)
            else:
                field += ch
        elif ch == "," and depth == 1:
            fields.append(field.strip())
            field = ""
        elif depth >= 1:
            field += ch
        i += 1
    return rows


def _inserts(statements: list[str]) -> list[tuple[str, list[str], list[list[str]]]]:
    found = []
    for s in statements:
        m = re.match(r"INSERT INTO `(\w+)` \((.*?)\) VALUES (.*?)(?: ON DUPLICATE KEY UPDATE .*)?$", s)
        if m:
            columns = [c.strip().strip("`") for c in m.group(2).split(",")]
            found.append((m.group(1), columns, _tuples(m.group(3))))
    return found


class RazorfenDownsSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.rows = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.creature_scripts = _registered("RegisterDungeonReworkCreatureAI")
        cls.go_scripts = _registered("RegisterDungeonReworkGameObjectAI")
        cls.rev = _statements(S0_REV)
        cls.inserts = _inserts(cls.rev)
        cls.header = HEADER.read_text()
        spec = importlib.util.spec_from_file_location("rfd_common", PACKAGE / "_common.py")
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
        found = re.findall(rf"\b{name}\s*=\s*(\d+)u?[,;]", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def _header_point(self, name: str) -> tuple[float, ...]:
        found = re.findall(rf"Point3 constexpr {name}\{{ ([-\d.f, ]+) \}};", self.header)
        self.assertEqual(len(found), 1, name)
        return tuple(float(v.strip().rstrip("f")) for v in found[0].split(","))

    def _rows(self, table: str) -> list[dict]:
        return [dict(zip(columns, values)) for name, columns, tuples in self.inserts if name == table
                for values in tuples]

    def test_the_six_bosses_are_bound(self):
        for entry, (script, name, cls_) in BOSSES.items():
            with self.subTest(entry=entry):
                row = self.edits.get(entry)
                self.assertIsNotNone(row, "no creature_template_columns() edit")
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(row["AIName"], "")
                self.assertEqual(int(row["CreatureImmunitiesId"]), IMMUNITY_RFD_BOSS)
                self.assertEqual(int(row["flags_extra"]), BOSS_FLAGS_EXTRA)
                self.assertEqual(float(row["detection_range"]), BOSS_DETECTION_RANGE)
                self.assertAlmostEqual(float(row["HealthModifier"]), self._header_modifier(name), places=4)
                # the engine's rounding (ceil of base x float(mod)): at least the built health, within 5
                health = math.ceil(BASE_HEALTH[cls_] * float(row["HealthModifier"]))
                self.assertGreaterEqual(health, self._header_health(name))
                self.assertLessEqual(health, self._header_health(name) + 5)
                for column in ("DamageModifier", "faction", "minlevel", "maxlevel", "rank"):
                    self.assertNotIn(column, row, "s3.6: stock")
                self.assertRegex(self.header, rf'\{{ NPC_\w+, "{script}" \}}')

    def test_belnistrasz_is_the_controller(self):
        row = self.edits.get(BELNISTRASZ)
        self.assertIsNotNone(row)
        self.assertEqual((row["ScriptName"], row["AIName"]), ("npc_belnistrasz_rework", ""))
        self.assertEqual((int(row["npcflag"]), int(row["gossip_menu_id"])), (1, 5300066))  # Q: no quest flag
        for column in ("faction", "HealthModifier", "flags_extra", "CreatureImmunitiesId"):
            self.assertNotIn(column, row)
        self.assertRegex(self.header, r'\{ NPC_BELNISTRASZ, "npc_belnistrasz_rework" \}')

    def test_registered_names_are_bound(self):
        bound = {r.get("ScriptName") for r in (*self.edits.values(), *self.rows.values())} - {None, ""}
        self.assertEqual(self.creature_scripts - bound, set(), "a registered name nothing binds (R-1-FW m-4)")
        self.assertEqual(bound - self.creature_scripts, set(), "a bound name nothing registers")
        script = re.search(r'kPhylacteryScriptName\[\] = "(\w+)"', self.header).group(1)
        self.assertEqual(self.go_scripts, {script})

    def test_the_common_tables_agree(self):
        c = self.common
        self.assertEqual(set(c.HEALTH_MODIFIER), set(BOSSES))
        self.assertEqual(c.SCRIPT_NAMES, {e: s for e, (s, _n, _c) in BOSSES.items()})
        self.assertEqual(c.IMMUNITY_RFD_BOSS, IMMUNITY_RFD_BOSS)
        self.assertEqual(c.IMMUNITY_RFD_BOSS_MECHANICS, IMMUNITY_1977_MECHANICS)
        self.assertEqual(self._header_number("kImmunityBoss"), IMMUNITY_RFD_BOSS)
        self.assertEqual(self._header_number("kImmunityBossMask"), IMMUNITY_1977_MECHANICS)
        self.assertEqual(c.BELNISTRASZ, self._header_number("NPC_BELNISTRASZ"))

    def test_the_skeleton_rev(self):
        listed = ", ".join(str(e) for e in sorted(BOSSES))
        self.assertIn(f"DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN ({listed})", self.rev)
        self.assertFalse([s for s in self.rev if "creature_template`" in s and "UPDATE" in s],
                         "the bindings are dbc-tools rows")
        # Belnistrasz moved to the channel point, Malcin into the instance
        x, y, z, o = self._header_point("kChannelPoint")
        self.assertIn(f"UPDATE `creature` SET `position_x` = {x:g}, `position_y` = {y:g}, `position_z` = {z:g}, "
                      f"`orientation` = {o:g} WHERE `id` = 8516 AND `guid` = "
                      f"{self._header_number('kBelnistraszSpawnGuid')}", self.rev)
        # normal only (spawnMask 1: HANDOFF 7 #41 A, WP-H request 1)
        x, y, z, o = self._header_point("kMalcinSpot")
        self.assertIn(f"UPDATE `creature` SET `map` = 129, `zoneId` = 0, `areaId` = 0, `spawnMask` = 1, "
                      f"`position_x` = {x:g}, `position_y` = {y:g}, `position_z` = {z:g}, `orientation` = {o:g}, "
                      f"`spawntimesecs` = 86400 WHERE `id` = 12865 AND `guid` = "
                      f"{self._header_number('kMalcinSpawnGuid')}", self.rev)
        # Glutton's path out
        self.assertIn("UPDATE `creature` SET `MovementType` = 0 WHERE `id` = 8567 AND `guid` = 87242", self.rev)
        self.assertIn("UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 87242", self.rev)
        self.assertIn("DELETE FROM `waypoint_data` WHERE `id` = 872420", self.rev)
        # the hidden neighbors: guid and id, never deleted
        for entry, guids in HIDDEN.items():
            where = f"`guid` = {guids[0]}" if len(guids) == 1 else f"`guid` IN ({', '.join(map(str, guids))})"
            self.assertIn(f"UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = {entry} AND {where}", self.rev)
        entry, guid = HIDDEN_38B
        self.assertIn(f"UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = {entry} AND `guid` = {guid}", self.rev)
        for guids in (MORDRESH_SKELETONS, HIDDEN_7343):
            self.assertEqual(len(guids), len(set(guids)))
            self.assertIn(f"UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7343 AND `guid` IN "
                          f"({', '.join(map(str, guids))})", self.rev)
        self.assertEqual(len(MORDRESH_SKELETONS), 22)
        for s in self.rev:
            if s.startswith("DELETE FROM `creature` ") or s.startswith("DELETE FROM `gameobject` "):
                self.assertRegex(s, r"`guid` = \d+ AND `id` = \d+$", "spawn deletes name guid and id")

    def test_the_gong_rings_once(self):
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` = 148917 AND `id` IN "
                      "(1, 2, 5, 6, 7)", self.rev)
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceEntry` = 148917 AND "
                      "`SourceId` = 1 AND `SourceGroup` IN (2, 3)", self.rev)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7349 AND `id` = 1",
                      self.rev)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7351 AND `id` = 2",
                      self.rev)
        self.assertEqual(self._header_number("DATA_GONG"), 148917)
        rows = self._rows("creature_summon_groups")
        self.assertEqual(sorted(int(r["entry"]) for r in rows), [7349] * 4 + [7351] * 2 + [7355])
        for r in rows:
            self.assertEqual((r["summonerId"], r["summonerType"], r["groupId"], r["summonType"], r["summonTime"]),
                             ("148917", "1", "1", "8", "0"))
        x, y, z, o = self._header_point("kWebFightSpot")
        tutenkash = [r for r in rows if r["entry"] == "7355"][0]
        for column, value in zip(("position_x", "position_y", "position_z", "orientation"), (x, y, z, o)):
            self.assertAlmostEqual(float(tutenkash[column]), value, places=3)
        # every web unit within 10 yd of the fight spot
        for r in rows:
            self.assertLessEqual(math.hypot(float(r["position_x"]) - x, float(r["position_y"]) - y), 10.0)

    def test_the_phylactery(self):
        templates = self._rows("gameobject_template")
        self.assertEqual(len(templates), 1)
        t = templates[0]
        self.assertEqual(int(t["entry"]), self._header_number("GO_COLDBRINGERS_PHYLACTERY"))
        self.assertEqual((t["type"], t["displayId"], t["name"]), ("10", "8365", "'Coldbringer''s Phylactery'"))
        script = re.search(r'kPhylacteryScriptName\[\] = "(\w+)"', self.header).group(1)
        self.assertEqual(t["ScriptName"], f"'{script}'")
        spawns = self._rows("gameobject")
        self.assertEqual(len(spawns), 1)
        g = spawns[0]
        self.assertEqual((int(g["guid"]), int(g["id"]), int(g["map"]), int(g["spawnMask"])),
                         (self._header_number("kPhylacterySpawnGuid"), 301590, 129, 2))
        spot = self._header_point("kLanding2")
        for column, value in zip(("position_x", "position_y", "position_z", "orientation"), spot):
            self.assertAlmostEqual(float(g[column]), value, places=3)
        self.assertAlmostEqual(float(g["rotation2"]), math.sin(spot[3] / 2), places=4)
        self.assertAlmostEqual(float(g["rotation3"]), math.cos(spot[3] / 2), places=4)

    def test_every_insert_counts_its_values(self):
        self.assertEqual({name for name, _c, _t in self.inserts}, set(LIVE_COLUMNS))
        for name, columns, tuples in self.inserts:
            with self.subTest(table=name):
                self.assertEqual(len(columns), LIVE_COLUMNS[name], "the live column count")
                self.assertTrue(tuples)
                for values in tuples:
                    self.assertEqual(len(values), len(columns), values)

    def test_the_world_file(self):
        world = WORLD_FILE.read_text()
        slot = self._header_number("SLOT_IDOL")
        encounter = self._header_number("kEncounterIdol")
        self.assertRegex(world, rf"dungeon_encounter\(\s*{encounter}, map_id=129, order_index=-1000, bit={slot}, "
                                r"name=\"The Idol\", credit=credit_creature\(7356\),\s*\)")
        self.assertIn('roles={7354: "boss"}', world)
        self.assertIn('creature(7356, "Plaguemaw the Rotting", "boss", summoned_by=(', world)
        self.assertIn('creature(8611, "Idol Room Spawner", "trigger", summoned_by=(', world)

    def test_slices_tile_the_reservation(self):
        spell = id_blocks.RESERVATIONS["razorfen_downs"]["spell"]
        found = re.findall(r"IdSlice constexpr kSpells(\w+)\{ (\d+), (\d+) \}", self.header)
        slices = {name: (int(a), int(b)) for name, a, b in found}
        self.assertEqual(slices.pop("Reservation"), (spell["start"], spell["end"]))
        parts = sorted(slices.values())
        self.assertEqual(parts[0][0], spell["start"])
        self.assertEqual(parts[-1][1], spell["end"])
        for (_a0, a1), (b0, _b1) in zip(parts, parts[1:]):
            self.assertEqual(b0, a1 + 1)
        creature = id_blocks.RESERVATIONS["razorfen_downs"]["creature"]
        new = [int(e) for e in re.findall(r"NPC_\w+\s*=\s*(30(?:19[7-9]\d|20[01]\d)),", self.header)]
        self.assertGreaterEqual(len(new), 20)
        for entry in new:
            self.assertTrue(creature["start"] <= entry <= creature["end"], entry)
        gameobject = id_blocks.RESERVATIONS["razorfen_downs"]["gameobject"]
        self.assertTrue(gameobject["start"] <= 301590 <= gameobject["end"])

    def test_text_helpers(self):
        c = self.common
        self.assertEqual(c.CREATURE_TEXT_COLUMNS, (
            "CreatureID", "GroupID", "ID", "Text", "Type", "Language", "Probability", "Emote", "Duration", "Sound",
            "BroadcastTextId", "TextRange", "comment"))
        lines = [c.yell(0, "The cold takes all!"), c.boss_emote(1, "calls the frost!")]
        self.assertEqual(lines[0]["type"], 14)
        self.assertEqual(lines[1]["type"], 41)
        self.assertEqual(lines[1]["text"], "%s calls the frost!")
        self.assertEqual(c.boss_emote(2, "%s roars.")["text"], "%s roars.")
        self.assertEqual(c.boss_emote(3, "%s's Frost Nova gathers.")["text"], "%s's Frost Nova gathers.")
        sql = c.creature_text_sql(7358, lines, "Amnennar's text")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 7358 AND `GroupID` IN (0, 1);", sql)
        self.assertIn("'Amnennar''s text'", sql)
        values = re.findall(r"^\((.*)\)[,;]$", sql, re.M)
        self.assertEqual(len(values), 2)
        for value in values:
            self.assertEqual(len(re.findall(r"'(?:[^']|'')*'|-?\d+", value)), len(c.CREATURE_TEXT_COLUMNS))
        self.assertEqual(c.aura_text("Movement slowed."), "Movement slowed.")
        for bad in ("Movement slowed by 3%.", "Deals $s1 damage."):
            with self.assertRaises(ValueError):
                c.aura_text(bad)
        with self.assertRaises(ValueError):
            c.creature_text_sql(1, [c.yell(0, "a"), c.yell(0, "b")], "x")
        with self.assertRaises(ValueError):
            c.yell(0, " padded")


if __name__ == "__main__":
    unittest.main()
