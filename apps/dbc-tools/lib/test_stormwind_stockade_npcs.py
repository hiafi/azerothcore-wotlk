"""
Stormwind Stockade build WP-S0, the data skeleton: source/npcs/stormwind_stockade/ against the Stockade skeleton's C++
(modules/mod-dungeon-bosses src/Stockade/StockadeRework.h, the instance and the WPs' files) and the S0 SQL rev.

Checks:
  - the six bosses (Targorr 1696, Bruegal 1720, Dextren 1663, Kam 1666, Hamhock 1717, Bazil 1716) are bound by a
    creature_template_columns() edit to a script name a src/Stockade/*.cpp registers, with SmartAI off, immunity 1972,
    INSTANCE_BIND with both assist flags, detection range 12, the stock DamageModifier (not set) and the normal health
    of handoff s3.6 (the header's Health table, on the class and level base);
  - every script name bound is registered and every registered name is bound (a registered, unbound name logs "is not
    assigned" at boot, R-1-FW m-4); the instance's three guard AIs are bound by instance.py's rows;
  - the S0 rev drops the SmartAI of exactly those six, deletes the five ruled spawns, moves the Inmate 79054 to the
    header's spot, and writes the dialogue guard's npc_text and creature_text the C++ names;
  - the header's spell slices tile the `stormwind_stockade` spell reservation; every WP's spells sit in its file's
    slice; the shared spells and creatures are the header's numbers; every new creature sits in the reservation,
    never in the gear's.

Only the skeleton's columns are looked at: the WPs add their own declarations to the same package.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_npcs.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade"
HEADER = MODULE_DIR / "StockadeRework.h"
INSTANCE_CPP = MODULE_DIR / "instance_the_stockade_rework.cpp"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade"
S0_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_skeleton_stormwind_stockade.sql"

IMMUNITY_BOSS_STUN = 1972
BOSS_FLAGS_EXTRA = 0x1 | 0x02000000 | 0x04000000
BOSS_DETECTION_RANGE = 12.0

# creature_classlevelstats basehp0 (SELECT 2026-12-06): (class, level)
BASE_HEALTH = {(1, 24): 651, (1, 25): 699, (2, 25): 610}

# entry: (script name, the header's Health name, the header's HealthModifier name, (class, level))
BOSSES = {
    1696: ("boss_targorr_rework", "kTargorr", (1, 24)),
    1720: ("boss_bruegal_ironknuckle_rework", "kBruegal", (1, 25)),
    1663: ("boss_dextren_ward_rework", "kDextren", (1, 25)),
    1666: ("boss_kam_deepfury_rework", "kKam", (1, 25)),
    1717: ("boss_hamhock_rework", "kHamhock", (2, 25)),
    1716: ("boss_bazil_thredd_rework", "kBazil", (1, 25)),
}

# The instance's guards and their AIs (instance.py rows, instance_the_stockade_rework.cpp registrations).
GUARD_SCRIPTS = {
    301520: "npc_stockade_captured_guard",
    301527: "npc_stockade_rescued_guard",
    301528: "npc_stockade_dialogue_guard",
}

# The spell slices (StockadeRework.h) by the declaration file that owns them.
SLICES = {
    "instance.py": (216540, 216579),
    "targorr.py": (216580, 216639),
    "bruegal_ironknuckle.py": (216640, 216689),
    "dextren_ward.py": (216690, 216749),
    "kam_deepfury.py": (216750, 216809),
    "hamhock.py": (216810, 216869),
    "bazil_thredd.py": (216870, 216929),
    "bazil_hard_mode.py": (216930, 217009),
    "dungeon_quests.py": (217010, 217039),
}

DELETED = {1716: (79124,), 1715: (79125, 79099, 79101), 1711: (79126,)}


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
    """The names a src/Stockade/*.cpp registers at boot (no `kBound` switches here: every stub is bound by S0)."""
    names = set()
    for path in MODULE_DIR.glob("*.cpp"):
        names.update(re.findall(rf"^\s*{macro}\((\w+),", path.read_text(), re.M))
    return names


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class StockadeSkeletonTest(unittest.TestCase):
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
        cls.instance_cpp = INSTANCE_CPP.read_text()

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

    def _header_enum(self, name: str) -> int:
        found = re.findall(rf"\b{name}\s*=\s*(\d+),", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def test_the_six_bosses_are_bound(self):
        for entry, (script, name, base_key) in BOSSES.items():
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
                self.assertAlmostEqual(float(row["HealthModifier"]), self._header_modifier(name), places=4)
                # the engine's rounding (CreatureData.h GenerateHealth: ceil of base x float(mod))
                self.assertEqual(math.ceil(BASE_HEALTH[base_key] * float(row["HealthModifier"])),
                                 self._header_health(name))

    def test_the_instances_creatures(self):
        for entry, script in GUARD_SCRIPTS.items():
            with self.subTest(entry=entry):
                row = self.rows.get(entry)
                self.assertIsNotNone(row)
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(int(row["faction"]), 35, "s7 #10 A: bound and standing guards are faction 35")
                self.assertEqual(float(row["DamageModifier"]), 0.0, "the scripts deal the guards' damage")
        self.assertTrue(int(self.rows[301520]["unit_flags"]) & 0x02000000, "hostages are not selectable")
        self.assertEqual(int(self.rows[301528]["npcflag"]) & 1, 1, "the dialogue guard has gossip")
        for name, entry in (("NPC_CAPTURED_GUARD", 301520), ("NPC_RESCUED_GUARD", 301527),
                            ("NPC_DIALOGUE_GUARD", 301528), ("NPC_CHAIN_ANCHOR", 301536),
                            ("NPC_CLOUD_STALKER", 301537), ("NPC_FIRE_STALKER", 301538),
                            ("NPC_ROOM_SMOKE_STALKER", 301539)):
            with self.subTest(name=name):
                self.assertEqual(self._header_enum(name), entry)
                self.assertIn(entry, self.rows)
        # the stalkers are helpers nobody targets, visible to the client (no trigger flag: the chain needs its caster)
        for entry in (301536, 301537, 301538, 301539):
            self.assertEqual(int(self.rows[entry]["flags_extra"]) & 0x80, 0)
            self.assertTrue(int(self.rows[entry]["unit_flags"]) & 0x02000000)

    def test_the_shared_spells(self):
        for name, sid in (("SPELL_SHACKLED", 216541), ("SPELL_BROKEN_CHAINS", 216542), ("SPELL_CHAINED", 216543)):
            with self.subTest(name=name):
                found = re.findall(rf"std::uint32_t constexpr {name} = (\d+);", self.header)
                self.assertEqual(found, [str(sid)])
                self.assertEqual(self.spell_files.get(sid), "instance.py")

    def test_the_skeleton_rev(self):
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (1663, 1666, 1696, "
                      "1716, 1717, 1720)", self.rev)
        self.assertEqual(len([s for s in self.rev if "smart_scripts" in s]), 1)
        for entry, guids in DELETED.items():
            listed = ", ".join(str(g) for g in guids)
            statement = (f"DELETE FROM `creature` WHERE `id` = {entry} AND `guid` = {listed}" if len(guids) == 1
                         else f"DELETE FROM `creature` WHERE `id` = {entry} AND `guid` IN ({listed})")
            self.assertIn(statement, self.rev)
        # the header's lists agree
        found = re.findall(r"kDeletedSpawns\{ \{ ([\d, ]+) \} \}", self.header)
        self.assertEqual(sorted(int(v) for v in found[0].split(",")), sorted(g for gs in DELETED.values() for g in gs))
        moved = re.findall(r"Point3 constexpr kMovedInmateSpot\{ ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f,", self.header)
        x, y, z = moved[0]
        self.assertIn(f"UPDATE `creature` SET `position_x` = {x}, `position_y` = {y}, `position_z` = {z} WHERE `id` = "
                      "1708 AND `guid` = 79054", self.rev)
        # nothing spawned; no other creature row touched
        self.assertFalse([s for s in self.rev if s.startswith("INSERT INTO `creature` ")])
        creature_writes = [s for s in self.rev if re.match(r"(UPDATE|DELETE FROM) `creature` ", s)]
        self.assertEqual(len(creature_writes), 4)

    def test_the_dialogue_guards_texts(self):
        texts = {int(v) for v in re.findall(r"uint32 constexpr kText\w+ = (\d+);", self.instance_cpp)}
        self.assertEqual(texts, {900031, 900032, 900033})
        sql = S0_REV.read_text(encoding="utf-8")
        for text_id in texts:
            self.assertRegex(sql, rf"\({text_id}, '")
        groups = {int(v) for v in re.findall(r"uint8 constexpr kSay\w+ = (\d+);", self.instance_cpp)}
        self.assertEqual(groups, {1, 2})
        for group in groups:
            self.assertRegex(sql, rf"\(301528, {group}, 0, '")

    def test_bound_and_registered_scripts_agree(self):
        bound = {r.get("ScriptName") for r in (*self.edits.values(), *self.rows.values())} - {None, ""}
        # the gear's Whistle guard registers through RegisterCreatureAI in stockade_items.cpp (not the build's)
        bound = {name for name in bound if not name.startswith("npc_stockade_item_")}
        self.assertLessEqual(bound, self.creature_scripts, "a bound name no C++ registers")
        self.assertEqual(self.creature_scripts - bound, set(),
                         "a registered name nothing binds: a boot \"is not assigned\" line (R-1-FW m-4)")

    def test_spells_sit_in_their_files_slice(self):
        for sid, name in self.spell_files.items():
            with self.subTest(spell=sid):
                self.assertTrue(name, "a declaration file")
                if name in SLICES:
                    first, last = SLICES[name]
                    self.assertTrue(first <= sid <= last, f"{name} declares {sid}")

    def test_slices_tile_the_reservation(self):
        spell = id_blocks.RESERVATIONS["stormwind_stockade"]["spell"]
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
        res = id_blocks.RESERVATIONS["stormwind_stockade"]
        start = self.header.index("// The build's own (section 3.3")
        block = self.header[start:self.header.index("};", start)]
        creatures = [int(v) for v in re.findall(r"NPC_\w+\s*=\s*(\d+)", block)]
        self.assertEqual(len(creatures), 21)
        for value in creatures:
            self.assertTrue(res["creature"]["start"] <= value <= res["creature"]["end"], value)
        gear = id_blocks.RESERVATIONS["stormwind_stockade_items"]
        self.assertFalse([v for v in creatures if gear["creature"]["start"] <= v <= gear["creature"]["end"]])
        for entry in self.rows:
            if 301350 <= entry <= 301354:
                continue    # the gear's Whistle guard (hard_mode_items.py)
            self.assertTrue(res["creature"]["start"] <= entry <= res["creature"]["end"], entry)


if __name__ == "__main__":
    unittest.main()
