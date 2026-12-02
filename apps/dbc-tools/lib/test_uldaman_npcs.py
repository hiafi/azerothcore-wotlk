"""
Uldaman build WP-S0, the data skeleton: source/npcs/uldaman/ against the Uldaman skeleton's C++
(modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h and the WPs' files), the S0 SQL rev and the checkpoint rows.

Checks:
  - section 1's bosses (Revelosh 6910, Baelog 6906, Eric 6907, Olaf 6908, Ironaya 7228) are bound by a
    creature_template_columns() edit to a script name a src/Uldaman/*.cpp registers, with SmartAI off, immunity 1972,
    INSTANCE_BIND with both assist flags, detection range 12, the stock DamageModifier (not set) and the normal health
    of handoff s3.6 (the header's Health table, on the class and level base);
  - the S0 rev drops the SmartAI of exactly those five, the Keystone's walk row 6 only, and stops the four patrols;
  - every script name bound is registered and every registered name is bound (a registered, unbound name logs "is not
    assigned" at boot, R-1-FW m-4); the section 2 / 3 bosses' stubs register behind a `kBound` switch that stays false
    until their own WP binds them (user ruling 2026-11-27);
  - the header's spell slices tile the `uldaman` spell reservation; every WP's spells sit in its file's slice; its new
    creature and gameobject ids sit in the reservation's blocks;
  - mod-dungeon-checkpoint's six rows (s7 #20 A; the Keepers' hall row, user decision 5 A) and the header's
    checkpoint points are one set of spots, in order: Ironaya 1, Galgann 2, the Keepers' hall 3, the descent 4.

Only the skeleton's columns are looked at: the WPs add their own declarations to the same package.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_npcs.py
"""

from __future__ import annotations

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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Uldaman"
HEADER = MODULE_DIR / "UldamanRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "uldaman"
S0_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_skeleton_uldaman.sql"
CHECKPOINT_SQL = (REPO_ROOT / "modules" / "mod-dungeon-checkpoint" / "data" / "sql" / "db-world"
                  / "u_dungeon_checkpoint_2026_11_27_00.sql")
ADVANCES_SQL = CHECKPOINT_SQL.with_name("u_dungeon_checkpoint_2026_11_27_01.sql")

IMMUNITY_BOSS_STUN = 1972
BOSS_FLAGS_EXTRA = 0x1 | 0x02000000 | 0x04000000
BOSS_DETECTION_RANGE = 12.0

# creature_classlevelstats basehp0 (SELECT 2026-11-27): (class, level)
BASE_HEALTH = {(1, 39): 1459, (2, 39): 1180, (1, 40): 1524, (2, 40): 1226, (1, 37): 1336}

# entry: (script name, the header's Health name, (class, level))
SECTION1_BOSSES = {
    6910: ("boss_revelosh_rework", "kRevelosh", (2, 39)),
    6906: ("boss_baelog_rework", "kLostDwarvesPool", (1, 39)),
    6907: ("boss_eric_rework", "kLostDwarvesPool", (1, 39)),
    6908: ("boss_olaf_rework", "kLostDwarvesPool", (1, 39)),
    7228: ("boss_ironaya_rework", "kIronaya", (1, 39)),
}
# S0's stubs, registered (kBound true) and bound by their own WPs in the second half (user ruling 2026-11-27).
SECOND_HALF_SCRIPTS = {
    "boss_obsidian_sentinel_rework", "boss_ancient_stone_keeper_rework", "boss_galgann_firehammer_rework",
    "boss_grimlok_rework", "boss_stone_keeper_rework", "boss_archaedas_rework",
}

# The spell slices (UldamanRework.h) by the declaration file that owns them.
SLICES = {
    "instance.py": (214720, 214739),
    "revelosh.py": (214740, 214779),
    "lost_dwarves.py": (214780, 214819),
    "ironaya.py": (214820, 214869),
    "obsidian_sentinel.py": (214870, 214909),
    "ancient_stone_keeper.py": (214910, 214949),
    "galgann_firehammer.py": (214950, 214989),
    "grimlok.py": (214990, 215029),
    "stone_keepers.py": (215030, 215069),
    "archaedas.py": (215070, 215119),
    "archaedas_hard_mode.py": (215120, 215159),
    "dungeon_quests.py": (215160, 215199),
}

PATROLS = {7175: (27535, 27536), 4860: (27471, 27473)}

NUM = r"(-?\d+(?:\.\d*)?)"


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
    """The names a src/Uldaman/*.cpp registers at boot: a registration behind `if (kBound)` counts only while the
    file's `bool constexpr kBound` is true."""
    names = set()
    for path in MODULE_DIR.glob("*.cpp"):
        text = path.read_text()
        switch = re.findall(r"bool constexpr kBound = (true|false);", text)
        off = switch == ["false"]
        for gated, name in re.findall(rf"^\s*(if \(kBound\)\s*)?{macro}\((\w+),", text, re.M):
            if not (gated and off):
                names.add(name)
    return names


def _defined(macro: str) -> set[str]:
    """Every name a src/Uldaman/*.cpp hands to the macro, switched on or not."""
    names = set()
    for path in MODULE_DIR.glob("*.cpp"):
        names.update(re.findall(rf"^\s*(?:if \(kBound\)\s*)?{macro}\((\w+),", path.read_text(), re.M))
    return names


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class UldamanSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        registry.record_provenance()
        try:
            cls.reg = _load()
            cls.spell_files = {int(s["id"]): Path(registry.declared_in(s) or "").name for s in cls.reg.spells}
        finally:
            registry.stop_provenance()
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.rows = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.creature_scripts = _registered("RegisterDungeonReworkCreatureAI")
        cls.rev = _statements(S0_REV)
        cls.header = HEADER.read_text()

    def _header_health(self, name: str) -> int:
        found = re.findall(rf"NH<std::uint32_t> constexpr {name}\{{ (\d+), (\d+) \}};", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0][0])

    def _header_point(self, name: str) -> list[float]:
        found = re.findall(rf"Point3 constexpr {name}\{{ {NUM}f, {NUM}f, {NUM}f, {NUM}f \}};", self.header)
        self.assertEqual(len(found), 1, name)
        return [float(v) for v in found[0]]

    def _header_float(self, name: str) -> float:
        found = re.findall(rf"float constexpr {name} = {NUM}f;", self.header)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def test_section1_bosses_are_bound(self):
        for entry, (script, name, base_key) in SECTION1_BOSSES.items():
            with self.subTest(entry=entry):
                self.assertIn(script, self.creature_scripts, "no C++ registers this name")
                row = self.edits.get(entry)
                self.assertIsNotNone(row, "no creature_template_columns() edit")
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(row["AIName"], "")
                self.assertEqual(row["CreatureImmunitiesId"], IMMUNITY_BOSS_STUN)
                self.assertEqual(int(row["flags_extra"]), BOSS_FLAGS_EXTRA)
                self.assertEqual(float(row["detection_range"]), BOSS_DETECTION_RANGE)
                self.assertNotIn("DamageModifier", row, "s3.6: the stock tank hits until T")
                # the engine's rounding (CreatureData.h GenerateHealth: ceil of base x float(mod))
                self.assertEqual(math.ceil(BASE_HEALTH[base_key] * float(row["HealthModifier"])),
                                 self._header_health(name))

    def test_the_skeleton_rev(self):
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (6910, 6906, 6907, "
                      "6908, 7228)", self.rev)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` = 124371 AND `id` = 6",
                      self.rev)
        smart = [s for s in self.rev if "smart_scripts" in s]
        self.assertEqual(len(smart), 2, "sections 2 and 3 keep their stock SmartAI this half")
        self.assertIn("UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` IN (27535, 27536, 27471, 27473)",
                      self.rev)
        for entry, guids in PATROLS.items():
            self.assertIn(f"UPDATE `creature` SET `MovementType` = 0, `wander_distance` = 0 WHERE `id` = {entry} AND "
                          f"`guid` IN ({guids[0]}, {guids[1]})", self.rev)
        # no spawn, no waypoint, no other unit touched
        self.assertFalse([s for s in self.rev if s.startswith("INSERT")])
        self.assertFalse([s for s in self.rev if "waypoint" in s or "28365" in s])

    def test_bound_and_registered_scripts_agree(self):
        bound = {r.get("ScriptName") for r in (*self.edits.values(), *self.rows.values())} - {None, ""}
        self.assertLessEqual(bound, self.creature_scripts, "a bound name no C++ registers")
        self.assertEqual(self.creature_scripts - bound, set(),
                         "a registered name nothing binds: a boot \"is not assigned\" line (R-1-FW m-4)")
        # the second half's stubs are written and switched off until their WP binds them (then the name is bound)
        self.assertLessEqual(SECOND_HALF_SCRIPTS, _defined("RegisterDungeonReworkCreatureAI"))
        for name in SECOND_HALF_SCRIPTS:
            with self.subTest(script=name):
                self.assertEqual(name in self.creature_scripts, name in bound)

    def test_spells_sit_in_their_files_slice(self):
        for sid, name in self.spell_files.items():
            with self.subTest(spell=sid):
                self.assertTrue(name, "a declaration file")
                if name in SLICES:
                    first, last = SLICES[name]
                    self.assertTrue(first <= sid <= last, f"{name} declares {sid}")

    def test_slices_tile_the_reservation(self):
        spell = id_blocks.RESERVATIONS["uldaman"]["spell"]
        found = re.findall(r"IdSlice constexpr kSpells(\w+)\{ (\d+), (\d+) \}", self.header)
        slices = {name: (int(a), int(b)) for name, a, b in found}
        self.assertEqual(slices.pop("Reservation"), (spell["start"], spell["end"]))
        parts = sorted(slices.values())
        self.assertEqual(parts[0][0], spell["start"])
        self.assertEqual(parts[-1][1], spell["end"])
        for (_a0, a1), (b0, _b1) in zip(parts, parts[1:]):
            self.assertEqual(b0, a1 + 1)
        self.assertEqual(sorted(SLICES.values()), parts)

    def test_new_ids_sit_in_the_reservation(self):
        res = id_blocks.RESERVATIONS["uldaman"]
        start = self.header.index("// The build's own (section 3.3")
        block = self.header[start:self.header.index("};", start)]
        creatures = [int(v) for v in re.findall(r"NPC_\w+\s*=\s*(\d+)", block)]
        gameobjects = [int(v) for v in re.findall(r"GO_\w+\s*=\s*(30\d{4})", self.header)]
        self.assertEqual(len(creatures), 20)
        self.assertEqual(sorted(gameobjects), [301400, 301401])
        for value in creatures:
            self.assertTrue(res["creature"]["start"] <= value <= res["creature"]["end"], value)
        for value in gameobjects:
            self.assertTrue(res["gameobject"]["start"] <= value <= res["gameobject"]["end"], value)
        # never the gear's 301200-301204 or 214680-214719
        gear = id_blocks.RESERVATIONS["uldaman_items"]
        self.assertFalse([v for v in creatures if gear["creature"]["start"] <= v <= gear["creature"]["end"]])

    def test_the_checkpoint_rows_are_the_headers_spots(self):
        sql = CHECKPOINT_SQL.read_text(encoding="utf-8")
        rows = re.findall(rf"\(70, (\d+), (\d+), (\d+), {NUM}, {NUM}, {NUM}, {NUM}, {NUM},", sql)
        got = {(int(r[0]), int(r[1])): (int(r[2]), [float(v) for v in r[3:7]], float(r[7])) for r in rows}
        self.assertEqual(set(got), {(0, 1), (0, 2), (0, 3), (0, 4), (7228, 0), (7291, 0)})
        reach = self._header_float("kCheckpointStartReachYd")
        self.assertEqual(got[(0, 1)], (0, self._header_point("kCheckpointSection2"), reach))
        self.assertEqual(got[(0, 2)], (0, self._header_point("kCheckpointSection3"), reach))
        # order 3: the top of the Keepers' hall (decision 5 A), order 4: the descent; both advance the checkpoint once
        # reached (Q1 B; _2026_11_27_01.sql sets reach_advances on both)
        hall = self._header_point("kCheckpointKeepersHall")
        hall_reach = self._header_float("kCheckpointKeepersHallReachYd")
        self.assertEqual(got[(0, 4)], (3, hall, hall_reach))
        self.assertEqual(got[(0, 3)], (4, self._header_point("kCheckpointDescent"),
                                       self._header_float("kCheckpointDescentReachYd")))
        self.assertEqual(got[(7228, 0)], (1, self._header_point("kCheckpointIronaya"), 0.0))
        self.assertEqual(got[(7291, 0)], (2, self._header_point("kCheckpointGalgann"), 0.0))
        # the route's order: Ironaya, Galgann, the Keepers' hall, the descent (the module never moves back)
        orders = [got[k][0] for k in ((7228, 0), (7291, 0), (0, 4), (0, 3))]
        self.assertEqual(orders, sorted(set(orders)))
        advances = re.search(r"SET `reach_advances` = 1\s+WHERE `map_id` = 70 AND `creature_entry` = 0 AND "
                             r"`location_index` IN \((\d+(?:, \d+)*)\);", ADVANCES_SQL.read_text(encoding="utf-8"))
        self.assertIsNotNone(advances)
        self.assertEqual({int(v) for v in advances.group(1).split(", ")}, {3, 4})
        # the hall row (decision 5 A): on the hall's floor between the West Temple Door and the trial's 33 yd hall, so
        # a released player never lands in the fight; the door (Finder 324's landing, row 2) is within its reach and
        # the hall is not; its 12 yd spans the doorway (walls 7 to 10 yd either side, NAVMESH D3)
        altar = self._header_point("kAltarKeepersSpot")
        door = self._header_point("kCheckpointSection3")
        radius = self._header_float("kKeepersHallRadius")
        z_min, z_max = self._header_float("kKeepersHallZMin"), self._header_float("kKeepersHallZMax")
        to_altar = math.dist(hall[:2], altar[:2])
        self.assertGreater(to_altar - hall_reach, radius)     # its reach is crossed before the hall
        self.assertLess(to_altar, math.dist(door[:2], altar[:2]))
        self.assertLessEqual(math.dist(hall[:2], door[:2]), hall_reach)
        self.assertTrue(z_min <= hall[2] <= z_max)
        self.assertGreaterEqual(hall_reach, 10.0)
        self.assertAlmostEqual(hall[3], math.atan2(altar[1] - hall[1], altar[0] - hall[0]) % (2 * math.pi),
                               delta=0.01)
        # the entrance row (location index 0) is not touched
        statements = re.sub(r"^--.*$", "", sql, flags=re.M)
        self.assertNotIn("UPDATE", statements)
        self.assertNotRegex(statements, r"`location_index` IN \(0")


if __name__ == "__main__":
    unittest.main()
