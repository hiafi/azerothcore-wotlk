"""
Blackfathom Deeps build WP-S0, the data skeleton: source/npcs/blackfathom_deeps/ and the S0 rows of
source/world/dungeons/blackfathom_deeps.py against the skeleton's C++ (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h, the instance and the stubs) and the S0 SQL rev.

Checks:
  - the eight stock bosses (Baron Aquanis 12876, Ghamoo-ra 4887, Lady Sarevess 4831, Gelihast 6243, Lorgus Jett 12902,
    Twilight Lord Kelris 4832, Old Serra'kis 4830, Aku'mai 4829) are bound by a creature_template_columns() edit to
    their script name, with SmartAI off, immunity 1977, INSTANCE_BIND with both assist flags, detection range 12, the
    stock DamageModifier (not set; Baron alone 1.7, D1 Q5) and faction (not set) and the normal health of handoff
    s3.6 (the header's Health table, on the class and level base); Baron alone is set to level 23 rank 1;
  - the wave copies 301920 and 301921 are full rows copying 4825 and 4823 (SELECT 2026-12-11), with their displays and
    the Snapjaw's Ravage, and the S0 rev points the fires' summon groups at them;
  - a registered creature name is always bound, and a bound name is registered (R-1-FW m-4);
  - the S0 rev: the bosses' SmartAI out (Serra'kis had none), the Fathom Stone's summon out, Baron's spawn at the
    header's spot and guid, Sarevess moved, the s7 #18 neighbors hidden by guid and id, the four fire conditions, the
    Reliquary's template (the header's script name) and spawn (the header's spot and guid), and every INSERT's value
    count equal to its column list;
  - Baron's encounter row 1170 (bit = his slot) and Serra'kis's repoint in the world file;
  - the header's spell slices tile the `blackfathom_deeps` spell reservation, and its creature ids sit in the creature
    reservation;
  - the _common.py text helpers render the live creature_text columns and refuse a number in aura text.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_npcs.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
HEADER = MODULE_DIR / "BlackfathomDeepsRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps"
WORLD_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "blackfathom_deeps.py"
S0_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_skeleton_blackfathom_deeps.sql"

IMMUNITY_BFD_BOSS = 1977
IMMUNITY_1977_MECHANICS = 1234599078   # creature_immunities 1977 MechanicsMask (SELECT 2026-12-11)
BOSS_FLAGS_EXTRA = 0x1 | 0x02000000 | 0x04000000
BOSS_DETECTION_RANGE = 12.0

# creature_classlevelstats basehp0 (SELECT 2026-12-11): (class, level)
BASE_HEALTH = {(1, 23): 605, (2, 23): 533, (1, 24): 651, (2, 24): 571}

# entry: (script name, the header's Health / HealthModifier name, (class, level))
BOSSES = {
    12876: ("boss_baron_aquanis_rework", "kBaron", (2, 23)),
    4887: ("boss_ghamoora_rework", "kGhamoora", (1, 23)),
    4831: ("boss_lady_sarevess_rework", "kSarevess", (2, 23)),
    6243: ("boss_gelihast_rework", "kGelihast", (1, 24)),
    12902: ("boss_lorgus_jett_rework", "kLorgus", (2, 24)),
    4832: ("boss_kelris_rework", "kKelris", (2, 24)),
    4830: ("boss_old_serrakis_rework", "kSerrakis", (1, 24)),
    4829: ("boss_akumai_rework", "kAkumai", (1, 24)),
}
BARON = 12876
LORGUS = 12902

# The stock SmartAI rows the S0 rev drops (SELECT 2026-12-11: 25 rows); Serra'kis 4830 has none.
SMART_DROPPED = (12876, 4887, 4831, 6243, 12902, 4832, 4829)

# The wave copies: (copy, stock, name, display, the columns that differ between the two stock rows)
WAVES = {
    301920: (4825, "Aku'mai Snapjaw", 5026, {"DamageModifier": 1.7, "unit_flags": 32832, "family": 21,
                                             "lootid": 4825, "skinloot": 100012, "PetSpellDataId": 5930,
                                             "HealthModifier": 3.0}),
    301921: (4823, "Barbed Crustacean", 9565, {"DamageModifier": 0.75, "unit_flags": 64, "family": 8,
                                               "lootid": 4823, "skinloot": 0, "PetSpellDataId": 5844,
                                               "HealthModifier": 2.3}),
}
# The columns both stock rows share (SELECT 2026-12-11).
WAVE_COMMON = {
    "minlevel": 23, "maxlevel": 23, "exp": 0, "faction": 128, "npcflag": 0, "speed_walk": 1.0, "speed_run": 1.14286,
    "speed_swim": 1.0, "speed_flight": 1.0, "detection_range": 20.0, "rank": 1, "dmgschool": 0,
    "BaseAttackTime": 2000, "RangeAttackTime": 2000, "BaseVariance": 1.0, "RangeVariance": 1.0, "unit_class": 1,
    "unit_flags2": 2048, "dynamicflags": 0, "type": 1, "type_flags": 1, "pickpocketloot": 0, "VehicleId": 0,
    "mingold": 0, "maxgold": 0, "AIName": "SmartAI", "MovementType": 1, "HoverHeight": 1.0, "ManaModifier": 1.0,
    "ArmorModifier": 1.0, "ExperienceModifier": 1.25, "RacialLeader": 0, "movementId": 0, "RegenHealth": 1,
    "CreatureImmunitiesId": 0, "flags_extra": 0, "ScriptName": "", "difficulty_entry_1": 0, "gossip_menu_id": 0,
}

# s7 #18 A: the hidden neighbors, (entry, guids)
HIDDEN = {4805: (26120, 26119), 4819: (18740, 18742, 18745), 4820: (18741, 18748), 4799: (26288,), 4807: (26287,),
          4827: (27416,)}

# The live column lists of the tables the rev inserts into (SELECT 2026-12-11, information_schema)
LIVE_COLUMNS = {
    "creature": 25, "gameobject": 21, "conditions": 15, "smart_scripts": 31, "gameobject_template": 35,
    "gameobject_template_addon": 9, "creature_template_addon": 8,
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


class BlackfathomDeepsSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.rows = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in cls.reg.creature_template_models}
        cls.spells = {(int(r["CreatureID"]), int(r["Index"])): r for r in cls.reg.creature_template_spells}
        cls.creature_scripts = _registered("RegisterDungeonReworkCreatureAI")
        cls.go_scripts = _registered("RegisterDungeonReworkGameObjectAI")
        cls.rev = _statements(S0_REV)
        cls.inserts = _inserts(cls.rev)
        cls.header = HEADER.read_text()
        spec = importlib.util.spec_from_file_location("bfd_common", PACKAGE / "_common.py")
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

    def _check_boss_columns(self, row: dict, name: str, base: int):
        self.assertEqual(row["AIName"], "")
        self.assertEqual(int(row["CreatureImmunitiesId"]), IMMUNITY_BFD_BOSS)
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
                self._check_boss_columns(row, name, BASE_HEALTH[base_key])
                if entry == BARON:
                    # D1 Q5 (user 2026-12-11, HANDOFF s10 "Boss-wave tuning"): his melee 1.7, not the stock 7.5
                    self.assertEqual(float(row["DamageModifier"]), 1.7)
                else:
                    self.assertNotIn("DamageModifier", row, "s3.6: stock boss melee on normal")
                self.assertNotIn("faction", row, "the factions stay stock")
                self.assertIn(f"{script}.cpp", self.header[self.header.index("kBossFiles"):])
                if entry == BARON:
                    self.assertEqual((row["minlevel"], row["maxlevel"], row["rank"]), (23, 23, 1))
                elif entry == LORGUS:
                    # Q9 B (user 2026-12-11): Lorgus Jett is a boss, rank 3; his level stays the stock one
                    self.assertEqual(row["rank"], 3)
                    for column in ("minlevel", "maxlevel"):
                        self.assertNotIn(column, row)
                else:
                    for column in ("minlevel", "maxlevel", "rank"):
                        self.assertNotIn(column, row)

    def test_the_header_levels_match_the_bases(self):
        levels = re.search(r"kBossLevels\{ \{ ([\d, ]+) \} \}", self.header).group(1)
        by_slot = [int(v) for v in levels.split(",")]
        names = re.search(r"kBossScriptNames\{ \{(.*?)\} \};", self.header, re.S).group(1)
        scripts = re.findall(r'"(\w+)"', names)
        self.assertEqual(len(scripts), 8)
        for entry, (script, _name, (_cls, level)) in BOSSES.items():
            self.assertEqual(by_slot[scripts.index(script)], level, script)

    def test_the_wave_copies(self):
        for entry, (stock, name, display, own) in WAVES.items():
            with self.subTest(entry=entry):
                self.assertNotIn(entry, self.edits)
                row = self.rows[entry]
                self.assertEqual(row["name"], name)
                self.assertEqual(int(row["KillCredit1"]), stock)
                # difficulty_entry_1 is WP-H's heroic link (the predicted heroic id; lib/test_blackfathom_deeps_heroic.py
                # pins the number): every other column is the stock row's
                for column, value in {**WAVE_COMMON, **own}.items():
                    if column != "difficulty_entry_1":
                        self.assertEqual(row[column], value, column)
                self.assertGreaterEqual(int(row["difficulty_entry_1"]), 310000)
                self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), display)
        self.assertEqual(int(self.spells[(301920, 0)]["Spell"]), 8391)
        self.assertNotIn((301921, 0), self.spells)
        self.assertEqual(self._header_number("NPC_WAVE_SNAPJAW"), 301920)
        self.assertEqual(self._header_number("NPC_WAVE_CRUSTACEAN"), 301921)

    def test_the_fires_summon_the_copies(self):
        for copy, fire, stock in ((301920, 21118, 4825), (301921, 21120, 4823)):
            self.assertIn(f"UPDATE `creature_summon_groups` SET `entry` = {copy} WHERE `summonerId` = {fire} AND "
                          f"`summonerType` = 1 AND `groupId` = 1 AND `entry` = {stock}", self.rev)
        smart = self._rows("smart_scripts")
        self.assertEqual(sorted((int(r["entryorguid"]), int(r["id"])) for r in smart),
                         [(301920, 0), (301920, 1), (301921, 0)])
        for r in smart:
            if r["event_type"] == "54":
                self.assertEqual((r["action_type"], r["target_type"], r["event_flags"]), ("38", "1", "512"))
        addons = {int(r["entry"]): r for r in self._rows("creature_template_addon")}
        self.assertEqual(addons[301921]["auras"], "'9464'")
        self.assertEqual(addons[301920]["auras"], "NULL")

    def test_the_fire_conditions(self):
        rows = self._rows("conditions")
        self.assertEqual(len(rows), 4)
        for n, r in enumerate(sorted(rows, key=lambda r: int(r["SourceEntry"])), start=1):
            self.assertEqual(int(r["SourceEntry"]), 21117 + n)
            self.assertEqual((r["SourceTypeOrReferenceId"], r["SourceGroup"], r["SourceId"]), ("22", "1", "1"))
            self.assertEqual((r["ConditionTypeOrReference"], r["ConditionValue1"], r["ConditionValue2"],
                              r["ConditionValue3"], r["NegativeCondition"]), ("13", str(n), "3", "0", "1"))
            self.assertEqual(self._header_number(f"DATA_FIRE_{n}"), n)

    def test_registered_names_are_bound(self):
        bound = {r.get("ScriptName") for r in (*self.edits.values(), *self.rows.values())} - {None, ""}
        self.assertEqual(self.creature_scripts - bound, set(), "a registered name nothing binds (R-1-FW m-4)")
        self.assertEqual(bound - self.creature_scripts, set(), "a bound name nothing registers")
        self.assertEqual(self.go_scripts, {"go_twilight_reliquary"})

    def test_the_common_tables_agree(self):
        c = self.common
        self.assertEqual(set(c.HEALTH_MODIFIER), set(BOSSES))
        self.assertEqual(c.SCRIPT_NAMES, {e: s for e, (s, _n, _b) in BOSSES.items()})
        self.assertEqual(c.IMMUNITY_BFD_BOSS, IMMUNITY_BFD_BOSS)
        self.assertEqual(c.IMMUNITY_BFD_BOSS_MECHANICS, IMMUNITY_1977_MECHANICS)
        self.assertEqual(self._header_number("kImmunityBoss"), IMMUNITY_BFD_BOSS)
        self.assertEqual(self._header_number("kImmunityBossMask"), IMMUNITY_1977_MECHANICS)

    def test_the_skeleton_rev(self):
        listed = ", ".join(str(e) for e in SMART_DROPPED)
        self.assertIn(f"DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN ({listed})", self.rev)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` = 177964", self.rev)
        self.assertIn("UPDATE `gameobject_template` SET `AIName` = '' WHERE `entry` = 177964", self.rev)
        self.assertFalse([s for s in self.rev if "creature_template`" in s and "UPDATE" in s],
                         "the bindings are dbc-tools rows")
        # Baron's spawn: the header's guid and spot, both difficulties
        baron = self._rows("creature")
        self.assertEqual(len(baron), 1)
        b = baron[0]
        self.assertEqual((int(b["guid"]), int(b["id"]), int(b["map"]), int(b["spawnMask"])),
                         (self._header_number("kBaronSpawnGuid"), BARON, 48, 3))
        spot = self._header_point("kBaronSpot")
        for column, value in zip(("position_x", "position_y", "position_z", "orientation"), spot):
            self.assertAlmostEqual(float(b[column]), value, places=3)
        self.assertIn(f"DELETE FROM `creature` WHERE `guid` = {b['guid']} AND `id` = {BARON}", self.rev)
        # Sarevess moved to the header's spot
        x, y, z, o = self._header_point("kSarevessSpot")
        self.assertIn(f"UPDATE `creature` SET `position_x` = {x:g}, `position_y` = {y:g}, `position_z` = {z:g}, "
                      f"`orientation` = {o:g} WHERE `id` = 4831 AND `guid` = 26129", self.rev)
        # the hidden neighbors: guid and id, never deleted
        for entry, guids in HIDDEN.items():
            where = f"`guid` = {guids[0]}" if len(guids) == 1 else f"`guid` IN ({', '.join(map(str, guids))})"
            self.assertIn(f"UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = {entry} AND {where}", self.rev)
        for s in self.rev:
            if s.startswith("DELETE FROM `creature` ") or s.startswith("DELETE FROM `gameobject` "):
                self.assertRegex(s, r"`guid` = \d+ AND `id` = \d+$", "spawn deletes name guid and id")

    def test_the_reliquary(self):
        templates = self._rows("gameobject_template")
        self.assertEqual(len(templates), 1)
        t = templates[0]
        self.assertEqual(int(t["entry"]), self._header_number("GO_TWILIGHT_RELIQUARY"))
        self.assertEqual((t["type"], t["displayId"], t["name"]), ("10", "6419", "'Twilight Reliquary'"))
        script = re.search(r'kReliquaryScriptName\[\] = "(\w+)"', self.header).group(1)
        self.assertEqual(t["ScriptName"], f"'{script}'")
        spawns = self._rows("gameobject")
        self.assertEqual(len(spawns), 1)
        g = spawns[0]
        self.assertEqual((int(g["guid"]), int(g["id"]), int(g["map"]), int(g["spawnMask"])),
                         (self._header_number("kReliquarySpawnGuid"), 301580, 48, 2))
        spot = self._header_point("kTwilightReliquary")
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

    def test_the_encounter_rows(self):
        world = WORLD_FILE.read_text()
        slot = self._header_number("SLOT_BARON")
        encounter = self._header_number("kEncounterBaron")
        self.assertRegex(world, rf"dungeon_encounter\(\s*{encounter}, map_id=48, order_index=-1000, bit={slot}, "
                                r"name=\"Baron Aquanis\", credit=credit_creature\(12876\),\s*\)")
        self.assertIn("repoint_encounter(224, order_index=6500)", world)
        self.assertEqual(self._header_number("SLOT_SERRAKIS"), 5)

    def test_slices_tile_the_reservation(self):
        spell = id_blocks.RESERVATIONS["blackfathom_deeps"]["spell"]
        found = re.findall(r"IdSlice constexpr kSpells(\w+)\{ (\d+), (\d+) \}", self.header)
        slices = {name: (int(a), int(b)) for name, a, b in found}
        self.assertEqual(slices.pop("Reservation"), (spell["start"], spell["end"]))
        parts = sorted(slices.values())
        self.assertEqual(parts[0][0], spell["start"])
        self.assertEqual(parts[-1][1], spell["end"])
        for (_a0, a1), (b0, _b1) in zip(parts, parts[1:]):
            self.assertEqual(b0, a1 + 1)
        creature = id_blocks.RESERVATIONS["blackfathom_deeps"]["creature"]
        new = [int(e) for e in re.findall(r"NPC_\w+\s*=\s*(3019[2-6]\d),", self.header)]
        self.assertGreaterEqual(len(new), 3)
        for entry in (*new, *WAVES):
            self.assertTrue(creature["start"] <= entry <= creature["end"], entry)
        gameobject = id_blocks.RESERVATIONS["blackfathom_deeps"]["gameobject"]
        self.assertTrue(gameobject["start"] <= 301580 <= gameobject["end"])

    def test_text_helpers(self):
        c = self.common
        self.assertEqual(c.CREATURE_TEXT_COLUMNS, (
            "CreatureID", "GroupID", "ID", "Text", "Type", "Language", "Probability", "Emote", "Duration", "Sound",
            "BroadcastTextId", "TextRange", "comment"))
        lines = [c.yell(0, "The deeps rise!"), c.boss_emote(1, "calls the tide!")]
        self.assertEqual(lines[0]["type"], 14)
        self.assertEqual(lines[1]["type"], 41)
        self.assertEqual(lines[1]["text"], "%s calls the tide!")
        self.assertEqual(c.boss_emote(2, "%s roars.")["text"], "%s roars.")
        sql = c.creature_text_sql(4829, lines, "Aku'mai")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 4829 AND `GroupID` IN (0, 1);", sql)
        self.assertIn("'Aku''mai'", sql)
        values = re.findall(r"^\((.*)\)[,;]$", sql, re.M)
        self.assertEqual(len(values), 2)
        for value in values:
            self.assertEqual(len(re.findall(r"'(?:[^']|'')*'|-?\d+", value)), len(c.CREATURE_TEXT_COLUMNS))
        self.assertEqual(c.aura_text("Damage taken increased."), "Damage taken increased.")
        for bad in ("Damage taken increased by 10%.", "Deals $s1 damage."):
            with self.assertRaises(ValueError):
                c.aura_text(bad)
        with self.assertRaises(ValueError):
            c.creature_text_sql(1, [c.yell(0, "a"), c.yell(0, "b")], "x")
        with self.assertRaises(ValueError):
            c.yell(0, " padded")


if __name__ == "__main__":
    unittest.main()
