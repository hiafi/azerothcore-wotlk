"""
Maraudon build WP-S0, the data skeleton: source/npcs/maraudon/ (the build's files; the gear's items.py and
hard_mode_items.py are not checked here) and the S0 row of source/world/dungeons/maraudon.py against the skeleton's
C++ (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h, the instance and the stubs) and the S0 SQL rev.

Checks:
  - the nine stock bosses (Noxxion 13282, Razorlash 12258, Lord Vyletongue 12236, Meshlok 12237, Celebras 12225,
    Rotgrip 13596, Landslide 12203, Tinkerer Gizlock 13601, Princess Theradras 12201) are bound by a
    creature_template_columns() edit to their script name, with SmartAI off, their immunity set (1972 for five, the
    stock -66, -65, -231 and -326 for the rest), INSTANCE_BIND with both assist flags, detection range 12, the stock
    DamageModifier, faction, level and rank (not set) and the normal health of handoff s3.6 (the header's Health table,
    on the class and level base);
  - a registered creature name is always bound, and a bound name is registered, but for npc_zaetar_bound_spirit (D9H's
    template, not written yet);
  - the _common.py tables agree with the header (health modifiers, script names, immunities, the Bound Spirit);
  - the S0 rev: Noxxion's split rows and their condition out, Meshlok's despawn row out, Meshlok, Rotgrip and Gizlock
    moved to the header's spots, the paths out, the Diemetradons hidden by guid and id, no spawn deleted, no INSERT,
    no creature_template UPDATE;
  - the world file's Meshlok role;
  - the header's spell and creature slices tile the `maraudon` reservation;
  - the _common.py text helpers render the live creature_text columns and refuse a number in aura text.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_npcs.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = MODULE_DIR / "MaraudonRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "maraudon"
WORLD_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "maraudon.py"
S0_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_skeleton_maraudon.sql"

IMMUNITY_MARA_BOSS = 1972
IMMUNITY_1972_MECHANICS = 1217821862   # creature_immunities 1972 MechanicsMask (SELECT 2026-12-17)
BOSS_FLAGS_EXTRA = 0x1 | 0x02000000 | 0x04000000
BOSS_DETECTION_RANGE = 12.0

# creature_classlevelstats basehp0 (SELECT 2026-12-17): (class, level) -> base
BASE_HEALTH = {(1, 44): 1782, (1, 46): 1919, (2, 46): 1535, (1, 48): 2062}

# entry: (script name, the header's Health / HealthModifier name, (class, level), immunity)
BOSSES = {
    13282: ("boss_noxxion_rework", "kNoxxion", (1, 46), -66),
    12258: ("boss_razorlash_rework", "kRazorlash", (1, 46), IMMUNITY_MARA_BOSS),
    12236: ("boss_lord_vyletongue_rework", "kVyletongue", (1, 44), IMMUNITY_MARA_BOSS),
    12237: ("boss_meshlok_rework", "kMeshlok", (1, 46), -231),
    12225: ("boss_celebras_the_cursed_rework", "kCelebras", (2, 46), IMMUNITY_MARA_BOSS),
    13596: ("boss_rotgrip_rework", "kRotgrip", (1, 48), IMMUNITY_MARA_BOSS),
    12203: ("boss_landslide_rework", "kLandslide", (1, 48), IMMUNITY_MARA_BOSS),
    13601: ("boss_tinkerer_gizlock_rework", "kGizlock", (1, 48), -65),
    12201: ("boss_princess_theradras_rework", "kTheradras", (1, 48), -326),
}
BOUND_SPIRIT_SCRIPT = "npc_zaetar_bound_spirit"     # D9H's template (302107), registered by S0's stub

# The gear's declaration files in the same package (never checked or edited here).
GEAR_FILES = ("items.py", "hard_mode_items.py")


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


def load_common():
    spec = importlib.util.spec_from_file_location("mara_common", PACKAGE / "_common.py")
    common = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(common)
    return common


class MaraudonSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.rows = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.creature_scripts = _registered("RegisterDungeonReworkCreatureAI")
        cls.go_scripts = _registered("RegisterDungeonReworkGameObjectAI")
        cls.rev = _statements(S0_REV)
        cls.header = HEADER.read_text()
        cls.common = load_common()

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
        found = re.findall(rf"\b{name}\s*=\s*(-?\d+)u?[,;]", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def _header_point(self, name: str) -> tuple[float, ...]:
        found = re.findall(rf"Point3 constexpr {name}\{{ ([-\d.f, ]+) \}};", self.header)
        self.assertEqual(len(found), 1, name)
        return tuple(float(v.strip().rstrip("f")) for v in found[0].split(","))

    def test_the_nine_bosses_are_bound(self):
        for entry, (script, name, base, immunity) in BOSSES.items():
            with self.subTest(entry=entry):
                row = self.edits.get(entry)
                self.assertIsNotNone(row, "no creature_template_columns() edit")
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(row["AIName"], "")
                self.assertEqual(int(row["CreatureImmunitiesId"]), immunity)
                self.assertEqual(int(row["flags_extra"]), BOSS_FLAGS_EXTRA)
                self.assertEqual(float(row["detection_range"]), BOSS_DETECTION_RANGE)
                self.assertAlmostEqual(float(row["HealthModifier"]), self._header_modifier(name), places=4)
                # the engine's rounding (ceil of base x float(mod)): at least the built health, within 5
                health = math.ceil(BASE_HEALTH[base] * float(row["HealthModifier"]))
                self.assertGreaterEqual(health, self._header_health(name))
                self.assertLessEqual(health, self._header_health(name) + 5)
                for column in ("DamageModifier", "faction", "minlevel", "maxlevel", "rank"):
                    self.assertNotIn(column, row, "s3.6: stock")
                self.assertRegex(self.header, rf'\{{ NPC_\w+, "{script}" \}}')

    def test_registered_names_are_bound(self):
        bound = {r.get("ScriptName") for r in (*self.edits.values(), *self.rows.values())} - {None, ""}
        self.assertEqual(self.creature_scripts - bound, {BOUND_SPIRIT_SCRIPT},
                         "a registered name nothing binds (R-1-FW m-4); the Bound Spirit's template is D9H's")
        self.assertEqual(bound - self.creature_scripts, set(), "a bound name nothing registers")
        self.assertEqual(self.go_scripts, set())
        self.assertIn(f'kBoundSpiritScriptName[] = "{BOUND_SPIRIT_SCRIPT}"', self.header)

    def test_the_common_tables_agree(self):
        c = self.common
        self.assertEqual(set(c.HEALTH_MODIFIER), set(BOSSES))
        self.assertEqual(c.SCRIPT_NAMES, {e: s for e, (s, _n, _b, _i) in BOSSES.items()})
        self.assertEqual(c.IMMUNITY, {e: i for e, (_s, _n, _b, i) in BOSSES.items()})
        self.assertEqual(c.IMMUNITY_MARA_BOSS, IMMUNITY_MARA_BOSS)
        self.assertEqual(c.IMMUNITY_MARA_BOSS_MECHANICS, IMMUNITY_1972_MECHANICS)
        self.assertEqual(self._header_number("kImmunityStunBoss"), IMMUNITY_MARA_BOSS)
        self.assertEqual(self._header_number("kImmunityNoxxion"), -66)
        self.assertEqual(self._header_number("kImmunityGizlock"), -65)
        self.assertEqual(self._header_number("kImmunityMeshlokStock"), -231)
        self.assertEqual(self._header_number("kImmunityTheradrasStock"), -326)
        self.assertEqual(c.IMMUNITY_MESHLOK, self._header_number("kImmunityMeshlok"))
        self.assertEqual(c.IMMUNITY_THERADRAS, self._header_number("kImmunityTheradras"))
        self.assertEqual(c.ZAETAR_BOUND_SPIRIT, self._header_number("NPC_ZAETAR_BOUND_SPIRIT"))
        self.assertEqual(c.ZAETAR_BOUND_SPIRIT_SCRIPT, BOUND_SPIRIT_SCRIPT)
        for entry, (_s, name, _b, _i) in BOSSES.items():
            self.assertAlmostEqual(c.HEALTH_MODIFIER[entry], self._header_modifier(name), places=4)

    def test_the_gear_files_never_import_common(self):
        for name in GEAR_FILES:
            self.assertNotIn("_common", (PACKAGE / name).read_text())

    def test_the_skeleton_rev(self):
        rev = self.rev
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13282 AND `id` "
                      "BETWEEN 2 AND 11", rev)
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceEntry` = 13282 AND "
                      "`SourceId` = 0 AND `SourceGroup` = 7", rev)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12237 AND `id` = 0", rev)
        # Celebras's and Theradras's stock rows stay (inert; the instance carries their summons)
        self.assertFalse([s for s in rev if "smart_scripts" in s and ("12225" in s or "12201" in s)])
        self.assertFalse([s for s in rev if "creature_template`" in s], "the bindings are dbc-tools rows")
        self.assertFalse([s for s in rev if s.startswith("INSERT")])
        self.assertFalse([s for s in rev if s.startswith("DELETE FROM `creature` ")], "rule 95: hide, never delete")
        # the moved spawns at the header's spots, standing still
        for point, entry, guid, still in (("kMeshlokSpot", 12237, 203506, True), ("kRotgripSpot", 13596, 89002, True),
                                          ("kGizlockSpot", 13601, 56538, False)):
            x, y, z, o = self._header_point(point)
            tail = ", `MovementType` = 0" if still else ""
            self.assertIn(f"UPDATE `creature` SET `position_x` = {x:g}, `position_y` = {y:g}, `position_z` = {z:g}, "
                          f"`orientation` = {o:g}{tail} WHERE `id` = {entry} AND `guid` = {guid}", rev)
        self.assertEqual(self._header_number("kMeshlokSpawnGuid"), 203506)
        # the paths out
        for entry, guid in ((12237, 203506), (13596, 89002), (12201, 55342), (12243, 53970), (12242, 54684)):
            self.assertIn(f"UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = {guid}", rev)
            self.assertIn(f"DELETE FROM `waypoint_data` WHERE `id` = {guid * 10}", rev)
        for entry, guid in ((12201, 55342), (12243, 53970), (12242, 54684)):
            self.assertIn(f"UPDATE `creature` SET `MovementType` = 0 WHERE `id` = {entry} AND `guid` = {guid}", rev)
        # Theradras keeps her stock spawn (s7 #24 B)
        self.assertFalse([s for s in rev if "55342" in s and "position_x" in s])
        # the Diemetradons hidden by guid and id
        self.assertIn("UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 13323 AND `guid` IN (56539, 56540, 56541, "
                      "56542)", rev)
        for s in rev:
            if s.startswith("UPDATE `creature` "):
                self.assertRegex(
                    s, r"WHERE `id` = \d+ AND `guid` (= \d+|IN \([\d, ]+\))$", "spawn updates name id and guid"
                )

    def test_the_world_file(self):
        world = WORLD_FILE.read_text()
        self.assertIn('roles={12237: "boss"}', world)
        self.assertIn('creature(12237, "Meshlok the Harvester", "trash", spawns=1)', world)

    def test_slices_tile_the_reservation(self):
        for table, prefix in (("spell", "kSpells"), ("creature", "kCreatures")):
            res = id_blocks.RESERVATIONS["maraudon"][table]
            found = re.findall(rf"IdSlice constexpr {prefix}(\w+)\{{ (\d+), (\d+) \}}", self.header)
            slices = {name: (int(a), int(b)) for name, a, b in found}
            self.assertEqual(slices.pop("Reservation"), (res["start"], res["end"]))
            parts = sorted(slices.values())
            self.assertEqual(parts[0][0], res["start"], table)
            self.assertEqual(parts[-1][1], res["end"], table)
            for (_a0, a1), (b0, _b1) in zip(parts, parts[1:]):
                self.assertEqual(b0, a1 + 1, table)
        creature = id_blocks.RESERVATIONS["maraudon"]["creature"]
        new = [int(e) for e in re.findall(r"NPC_\w+\s*=\s*(30(?:20[2-9]\d|21[01]\d)),", self.header)]
        self.assertGreaterEqual(len(new), 12)
        for entry in new:
            self.assertTrue(creature["start"] <= entry <= creature["end"], entry)
        gameobject = id_blocks.RESERVATIONS["maraudon"]["gameobject"]
        self.assertTrue(gameobject["start"] <= self._header_number("GO_ZAETARS_REMAINS") <= gameobject["end"])

    def test_text_helpers(self):
        c = self.common
        self.assertEqual(c.CREATURE_TEXT_COLUMNS, (
            "CreatureID", "GroupID", "ID", "Text", "Type", "Language", "Probability", "Emote", "Duration", "Sound",
            "BroadcastTextId", "TextRange", "comment"))
        lines = [c.yell(0, "The earth answers!"), c.boss_emote(1, "calls the stone!")]
        self.assertEqual(lines[0]["type"], 14)
        self.assertEqual(lines[1]["type"], 41)
        self.assertEqual(lines[1]["text"], "%s calls the stone!")
        sql = c.creature_text_sql(12201, lines, "Theradras's text")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 12201 AND `GroupID` IN (0, 1);", sql)
        self.assertIn("'Theradras''s text'", sql)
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


if __name__ == "__main__":
    unittest.main()
