"""
Sunken Temple build WP-S0, the data skeleton: source/npcs/sunken_temple/ (the build's files; the gear's items.py and
hard_mode_items.py are not checked here), the S0 rows of source/world/dungeons/sunken_temple.py and
source/world/lfg_classic_sections.py, against the skeleton's C++ (modules/mod-dungeon-bosses
src/SunkenTemple/SunkenTempleRework.h, the instance and the stubs) and the two S0 SQL revs.

Checks:
  - the fifteen stock bosses (Dreamscythe 5721, Weaver 5720, Morphaz 5719, Hazzas 5722, Jammal'an 5710, Ogom 5711,
    the Avatar 8443, the Shade 5709, Atal'alarion 8580, the six Defenders 5712-5717) are bound by a
    creature_template_columns() edit to their script name, with SmartAI off, their immunity set (-325, 1981 or 1982),
    INSTANCE_BIND with both assist flags, detection range 12, the stock DamageModifier, faction, level and rank (not
    set) and the normal health of handoff s3.6 (the header's Health table, on the class and level base);
  - a registered creature or GameObject script name is always bound, and a bound name is registered;
  - the _common.py tables agree with the header (health modifiers, script names, immunities, the instance's units);
  - instance.py's credit spell 224500 and the dreamers' stand-in 302124;
  - the skeleton rev: the immunity rows 1981 and 1982, the statue and font ScriptNames, the statue SmartAI and its
    conditions out, the Altar's order, the trash couplings out, the forcefield hidden, the bosses at the header's spots,
    their paths and formations out; the trash rev: the cut hidden by id and guid, the re-homes at kRingRehomes, the
    kept Witch Doctors in phase 1; neither rev deletes or inserts a spawn;
  - the world file's roles and the lockout order against kOrderIndex; the two Finder rows;
  - the header's spell, creature and GameObject slices tile the `sunken_temple` reservation;
  - the _common.py text helpers render the live creature_text columns and refuse a number in aura text.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_npcs.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "SunkenTempleRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "sunken_temple"
WORLD_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "sunken_temple.py"
LFG_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_sections.py"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
S0_REV = PENDING / "rev_skeleton_sunken_temple.sql"
AVATAR_REV = PENDING / "rev_avatar_of_hakkar_sunken_temple.sql"  # D5 inserts its own start object 301620
TRASH_REV = PENDING / "rev_trash_sunken_temple.sql"

IMMUNITY_STOCK_BOSS = -325
IMMUNITY_KICKABLE = 1981
IMMUNITY_DEFENDER = 1982
IMMUNITY_ATALALARION = 1977   # CLEAR2: the Wailing Caverns row (1972 + HORROR), snare and root immune
IMMUNITY_KICKABLE_MECHANICS = 1293319870 - (1 << 9) - (1 << 26)    # -325 (SELECT 2026-12-19) less SILENCE, INTERRUPT
IMMUNITY_DEFENDER_MECHANICS = 16777248 + (1 << 12)                 # -93 (SELECT 2026-12-19) plus STUN
BOSS_FLAGS_EXTRA = 0x1 | 0x02000000 | 0x04000000
BOSS_DETECTION_RANGE = 12.0

# creature_classlevelstats basehp0 (SELECT 2026-12-19): (class, level) -> base
BASE_HEALTH = {(1, 49): 2138, (1, 50): 2215, (2, 49): 1710, (2, 50): 1772, (8, 49): 1497}

DEFENDER = "boss_atalai_defender_rework"
# entry: (script name, the header's Health name, its HealthModifier name, (class, level), immunity)
BOSSES = {
    5721: ("boss_dreamscythe_rework", "kDreamscythe", "kDreamscythe", (1, 50), IMMUNITY_STOCK_BOSS),
    5720: ("boss_weaver_rework", "kWeaver", "kWeaver", (1, 50), IMMUNITY_STOCK_BOSS),
    5719: ("boss_morphaz_rework", "kPairPool", "kMorphaz", (1, 50), IMMUNITY_STOCK_BOSS),
    5722: ("boss_hazzas_rework", "kPairPool", "kHazzas", (1, 50), IMMUNITY_STOCK_BOSS),
    5710: ("boss_jammalan_rework", "kJammalanOgomEach", "kJammalan", (2, 50), IMMUNITY_KICKABLE),
    5711: ("boss_ogom_rework", "kJammalanOgomEach", "kOgom", (2, 49), IMMUNITY_KICKABLE),
    8443: ("boss_avatar_of_hakkar_rework", "kAvatar", "kAvatar", (1, 50), IMMUNITY_STOCK_BOSS),
    5709: ("boss_shade_of_eranikus_rework", "kShade", "kShade", (1, 50), IMMUNITY_KICKABLE),
    8580: ("boss_atalalarion_rework", "kAtalalarion", "kAtalalarion", (1, 49), IMMUNITY_ATALALARION),
    5713: (DEFENDER, "kStatueDefender", "kDefenderWarrior", (1, 49), IMMUNITY_DEFENDER),     # Gasher
    5716: (DEFENDER, "kStatueDefender", "kDefenderWarrior", (1, 49), IMMUNITY_DEFENDER),     # Zul'Lor
    5712: (DEFENDER, "kStatueDefender", "kDefenderPaladin", (2, 49), IMMUNITY_DEFENDER),     # Zolo
    5714: (DEFENDER, "kStatueDefender", "kDefenderWarrior", (1, 49), IMMUNITY_DEFENDER),     # Loro
    5715: (DEFENDER, "kStatueDefender", "kDefenderMage", (8, 49), IMMUNITY_DEFENDER),        # Hukku
    5717: (DEFENDER, "kStatueDefender", "kDefenderPaladin", (2, 49), IMMUNITY_DEFENDER),     # Mijan
}
GO_SCRIPTS = {148830: "go_sunk_atalai_statue", 148831: "go_sunk_atalai_statue", 148832: "go_sunk_atalai_statue",
              148833: "go_sunk_atalai_statue", 148834: "go_sunk_atalai_statue", 148835: "go_sunk_atalai_statue",
              148512: "go_essence_font_wake", 301620: "go_sunk_avatar_focus"}
STATUES = (148830, 148831, 148832, 148833, 148834, 148835)

# The gear's declaration files in the same package (never checked or edited here) and its script prefix.
GEAR_FILES = ("items.py", "hard_mode_items.py")
GEAR_PREFIXES = ("npc_sunk_item_", "spell_sunk_item_")

# The rev's moves: (header point, entry, guid, phase 1 set, still set)
BOSS_MOVES = (
    ("kDreamscytheSpot", 5721, 239020, True, True),
    ("kWeaverSpot", 5720, 239021, True, True),
    ("kMorphazSpawn", 5719, 33657, False, True),
    ("kHazzasSpawn", 5722, 33658, False, True),
)
PATHS = ((239020, 2390200), (33658, 336580), (34521, 345210))
FORMATION_MEMBERS = (239020, 239021, 33657, 33658)

# The trash rev's ten donors by kRingRehomes index (entry, guid) and the other moved or re-phased keeps.
DONORS = {
    0: ((5277, 33653), (5280, 33654)),
    1: ((5283, 33655), (5283, 33656)),
    2: ((5283, 39796), (5283, 39736)),
    3: ((5277, 39734), (5283, 39812), (8319, 39823), (8319, 39824)),
}
REHOME_RADIUS = 4.0
# The stock DungeonEncounter OrderIndex of the rows S0 leaves undeclared (DungeonEncounter.dbc, read 2026-12-19).
STOCK_ORDER_KEPT = {486: 1000, 487: 2000, 492: 7000, 493: 8000}
CUT_COUNT = 179
KEPT_WITCH_DOCTORS = (33644, 34524)
MOVED_KEEPS = {33652: (5291, (-399.0, 204.4, -90.8, 3.345)),     # P071 beside P072
               33649: (5291, (-526.2, 272.0, -90.8, 0.0)),       # P076 outside the south door
               33650: (5291, (-526.2, 280.0, -90.83, 0.0))}      # P077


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
    spec = importlib.util.spec_from_file_location("sunk_common", PACKAGE / "_common.py")
    common = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(common)
    return common


def _guids(statement: str) -> list[int]:
    found = re.search(r"`guid` (?:= (\d+)|IN \(([\d, ]+)\))$", statement)
    if not found:
        return []
    return [int(found.group(1))] if found.group(1) else [int(g) for g in found.group(2).split(",")]


class SunkenTempleSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.rows = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.creature_scripts = _registered("RegisterDungeonReworkCreatureAI")
        cls.go_scripts = _registered("RegisterDungeonReworkGameObjectAI")
        cls.rev = _statements(S0_REV)
        cls.trash = _statements(TRASH_REV)
        cls.header = HEADER.read_text()
        cls.common = load_common()

    # --- header readers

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

    def _header_string(self, name: str) -> str:
        found = re.findall(rf'char constexpr {name}\[\] = "(\w+)";', self.header)
        self.assertEqual(len(found), 1, name)
        return found[0]

    def _header_point(self, name: str) -> tuple[float, ...]:
        found = re.findall(rf"Point3 constexpr {name}\{{ ([-\d.f, ]+) \}};", self.header)
        self.assertEqual(len(found), 1, name)
        return tuple(float(v.strip().rstrip("f")) for v in found[0].split(","))

    def _header_points(self, name: str) -> list[tuple[float, ...]]:
        start = self.header.index(f"constexpr {name}{{")
        block = self.header[start:self.header.index("} };", start)]
        return [tuple(float(v.strip().rstrip("f")) for v in p.split(","))
                for p in re.findall(r"\{ ([-\d.f, ]+) \}", block)]

    def _header_uints(self, name: str) -> list[int]:
        start = self.header.index(f"constexpr {name}{{")
        block = self.header[start:self.header.index("} };", start)]
        return [int(v) for v in re.findall(r"\b(\d+)\b", block.split("{", 1)[1])]

    # --- bindings

    def test_the_fifteen_bosses_are_bound(self):
        for entry, (script, health, modifier, base, immunity) in BOSSES.items():
            with self.subTest(entry=entry):
                row = self.edits.get(entry)
                self.assertIsNotNone(row, "no creature_template_columns() edit")
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(row["AIName"], "")
                self.assertEqual(int(row["CreatureImmunitiesId"]), immunity)
                self.assertEqual(int(row["flags_extra"]), BOSS_FLAGS_EXTRA)
                self.assertEqual(float(row["detection_range"]), BOSS_DETECTION_RANGE)
                self.assertAlmostEqual(float(row["HealthModifier"]), self._header_modifier(modifier), places=4)
                # the engine's rounding (ceil of base x float(mod)): at least the built health, within 5
                built = math.ceil(BASE_HEALTH[base] * float(row["HealthModifier"]))
                self.assertGreaterEqual(built, self._header_health(health))
                self.assertLessEqual(built, self._header_health(health) + 5)
                for column in ("DamageModifier", "faction", "minlevel", "maxlevel", "rank"):
                    self.assertNotIn(column, row, "s3.6: stock")

    def test_the_header_binds_the_same_scripts(self):
        start = self.header.index("kScriptBindings{")
        block = self.header[start:self.header.index("} };", start)]
        pairs = re.findall(r"\{ (NPC_\w+), (\"\w+\"|kDefenderScriptName) \}", block)
        self.assertEqual(len(pairs), len(BOSSES))
        got = {}
        for npc, script in pairs:
            entry = self._header_number(npc)
            got[entry] = script.strip('"') if script.startswith('"') else self._header_string("kDefenderScriptName")
        self.assertEqual(got, {e: s for e, (s, *_rest) in BOSSES.items()})
        self.assertEqual(self._header_string("kStatueScriptName"), "go_sunk_atalai_statue")
        self.assertEqual(self._header_string("kEssenceFontScriptName"), "go_essence_font_wake")
        self.assertEqual(self._header_string("kInstanceScriptName"), "instance_sunken_temple")

    def test_registered_names_are_bound(self):
        bound = {r.get("ScriptName") for r in (*self.edits.values(), *self.rows.values())} - {None, ""}
        bound = {n for n in bound if not n.startswith(GEAR_PREFIXES)}
        registered = {n for n in self.creature_scripts if not n.startswith(GEAR_PREFIXES)}
        self.assertEqual(registered - bound, set(), "a registered name nothing binds (R-1-FW m-4)")
        self.assertEqual(bound - registered, set(), "a bound name nothing registers")
        # the GameObject scripts are the S0 rev's gameobject_template rows (dbc-tools has no GO template edit)
        self.assertEqual(self.go_scripts, set(GO_SCRIPTS.values()))
        avatar = AVATAR_REV.read_text()
        self.assertIn("go_sunk_avatar_focus", avatar)
        self.assertIn("INSERT INTO `gameobject_template`", avatar)
        for entry, script in GO_SCRIPTS.items():
            if entry == 301620:
                continue
            self.assertTrue([s for s in self.rev if s.startswith("UPDATE `gameobject_template`")
                             and f"`ScriptName` = '{script}'" in s and str(entry) in s], entry)

    def test_the_common_tables_agree(self):
        c = self.common
        self.assertEqual(c.SCRIPT_NAMES, {e: s for e, (s, *_rest) in BOSSES.items()})
        self.assertEqual(c.IMMUNITY, {e: i for e, (*_rest, i) in BOSSES.items()})
        self.assertEqual(set(c.HEALTH_MODIFIER), set(BOSSES))
        for entry, (_s, _h, modifier, _b, _i) in BOSSES.items():
            self.assertAlmostEqual(c.HEALTH_MODIFIER[entry], self._header_modifier(modifier), places=4)
        self.assertEqual(c.DEFENDER_SCRIPT, DEFENDER)
        self.assertEqual(c.GO_SCRIPT_NAMES, GO_SCRIPTS)
        self.assertEqual((c.IMMUNITY_STOCK_BOSS, c.IMMUNITY_KICKABLE, c.IMMUNITY_DEFENDER),
                         (IMMUNITY_STOCK_BOSS, IMMUNITY_KICKABLE, IMMUNITY_DEFENDER))
        self.assertEqual(self._header_number("kImmunityStockBoss"), IMMUNITY_STOCK_BOSS)
        self.assertEqual(self._header_number("kImmunityKickable"), IMMUNITY_KICKABLE)
        self.assertEqual(self._header_number("kImmunityDefender"), IMMUNITY_DEFENDER)
        self.assertEqual(c.IMMUNITY_KICKABLE_MECHANICS, IMMUNITY_KICKABLE_MECHANICS)
        self.assertEqual(c.IMMUNITY_DEFENDER_MECHANICS, IMMUNITY_DEFENDER_MECHANICS)
        self.assertEqual(c.SPELL_JAMMALAN_CREDIT, self._header_number("SPELL_JAMMALAN_CREDIT"))
        self.assertEqual(c.NPC_SLEEPING_DREAMER, self._header_number("NPC_SLEEPING_DREAMER"))
        self.assertEqual(c.BOSS_FLAGS_EXTRA, BOSS_FLAGS_EXTRA)

    def test_the_gear_files_never_import_common(self):
        for name in GEAR_FILES:
            self.assertNotIn("_common", (PACKAGE / name).read_text())

    def test_the_instance_units(self):
        text = (PACKAGE / "instance.py").read_text(encoding="utf-8")
        self.assertIn("id=SPELL_JAMMALAN_CREDIT", text)
        self.assertIn("EffectType.DUMMY", text)
        stand_in = self.rows.get(302124)
        self.assertIsNotNone(stand_in, "the dreamers' stand-in 302124")
        self.assertEqual(stand_in["name"], "Sleeping Dreamer")
        self.assertEqual(int(stand_in["faction"]), 35)
        self.assertEqual(stand_in.get("ScriptName", ""), "")
        creature = id_blocks.RESERVATIONS["sunken_temple"]["creature"]
        self.assertTrue(creature["start"] <= 302124 <= creature["end"])
        spell = id_blocks.RESERVATIONS["sunken_temple"]["spell"]
        self.assertTrue(spell["start"] <= 224500 <= spell["end"])

    # --- the revs

    def test_the_immunity_rows(self):
        rows = [s for s in self.rev if "creature_immunities" in s]
        self.assertEqual(rows[0], "DELETE FROM `creature_immunities` WHERE `ID` IN (1981, 1982)")
        insert = rows[1]
        self.assertIn(f"(1981, 0, 0, {IMMUNITY_KICKABLE_MECHANICS}, '', '', 0, 0, ", insert)
        self.assertIn(f"(1982, 0, 0, {IMMUNITY_DEFENDER_MECHANICS}, '', '', 0, 0, ", insert)
        self.assertEqual(len(re.findall(r"`\w+`", insert.split("VALUES")[0])) - 1, 9, "9 columns (live)")
        self.assertEqual(len(rows), 2)

    def test_the_statues_and_the_altar(self):
        rev = self.rev
        ids = ", ".join(str(e) for e in STATUES)
        self.assertIn(f"UPDATE `gameobject_template` SET `AIName` = '', `ScriptName` = 'go_sunk_atalai_statue' "
                      f"WHERE `entry` IN ({ids})", rev)
        self.assertIn(f"DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` IN ({ids}) AND `id` "
                      "BETWEEN 0 AND 3", rev)
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` IN (1, 4) AND "
                      f"`SourceId` = 1 AND `SourceEntry` IN ({ids})", rev)
        statues = self._header_points("kStatues")
        order = self._header_uints("kStatueOrder")
        self.assertEqual(order, [2, 5, 3, 1, 4, 6])
        for row, statue in enumerate(order, 1):
            x, y = statues[statue - 1][:2]
            self.assertIn(f"UPDATE `smart_scripts` SET `target_x` = {x:g}, `target_y` = {y:g} WHERE `source_type` = 9 "
                          f"AND `entryorguid` = 14883600 AND `id` = {row}", rev)
        self.assertIn(f"UPDATE `gameobject` SET `spawnMask` = 0 WHERE `id` = 149431 AND `guid` = "
                      f"{self._header_number('kForcefieldSpawnGuid')}", rev)

    def test_the_trash_couplings(self):
        rev = self.rev
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5271 AND `id` = 3", rev)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5273 AND `id` = 5", rev)
        for group, entry in ((4, 5271), (6, 5273)):
            self.assertIn(f"DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = {group} "
                          f"AND `SourceEntry` = {entry} AND `SourceId` = 0", rev)
        # the bosses' own SmartAI rows are their WPs' (rule 151)
        for entry in BOSSES:
            self.assertFalse([s for s in rev if "smart_scripts" in s and f"`entryorguid` = {entry} " in s], entry)

    def test_the_boss_spawns(self):
        rev = self.rev
        for point, entry, guid, phase, still in BOSS_MOVES:
            x, y, z, o = self._header_point(point)
            tail = (", `phaseMask` = 1" if phase else "") + (", `MovementType` = 0" if still else "")
            self.assertIn(f"UPDATE `creature` SET `position_x` = {x:g}, `position_y` = {y:g}, `position_z` = {z:g}, "
                          f"`orientation` = {o:g}{tail} WHERE `id` = {entry} AND `guid` = {guid}", rev)
        self.assertIn("UPDATE `creature` SET `phaseMask` = 1, `MovementType` = 0 WHERE `id` = 8580 AND `guid` = 34521",
                      rev)
        self.assertFalse([s for s in rev if "34521" in s and "position_x" in s], "Atal'alarion keeps his spawn")
        for guid, path in PATHS:
            self.assertIn(f"UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = {guid}", rev)
            self.assertIn(f"DELETE FROM `waypoint_data` WHERE `id` = {path}", rev)
        members = [g for s in rev if s.startswith("DELETE FROM `creature_formations`")
                   for g in re.findall(r"\d+", s)]
        self.assertEqual(sorted(int(g) for g in members), sorted(FORMATION_MEMBERS))
        spots = self._header_points("kDefenderSpots")
        entries = [self._header_number(n) for n in re.findall(
            r"NPC_\w+", self.header[self.header.index("kDefenderEntries{"):self.header.index("kDefenderSpawnGuids")])]
        guids = self._header_uints("kDefenderSpawnGuids")
        self.assertEqual(len(spots), 6)
        for (x, y, z, o), entry, guid in zip(spots, entries, guids):
            self.assertIn(f"UPDATE `creature` SET `position_x` = {x:g}, `position_y` = {y:g}, `position_z` = {z:g}, "
                          f"`orientation` = {o:g} WHERE `id` = {entry} AND `guid` = {guid}", rev)

    def test_no_spawn_is_inserted_or_deleted(self):
        for name, rev in (("skeleton", self.rev), ("trash", self.trash)):
            with self.subTest(rev=name):
                self.assertFalse([s for s in rev if s.startswith("INSERT") and "creature_immunities" not in s])
                self.assertFalse([s for s in rev if re.match(r"DELETE FROM `(creature|gameobject)` ", s)],
                                 "rule 95: hide, never delete")
                self.assertFalse([s for s in rev if "creature_template`" in s], "the bindings are dbc-tools rows")
                for s in rev:
                    if s.startswith(("UPDATE `creature` ", "UPDATE `gameobject` ")):
                        self.assertRegex(s, r"WHERE `id` = \d+ AND `guid` (= \d+|IN \([\d, ]+\))$",
                                         "spawn updates name id and guid")
        self.assertFalse([s for s in self.trash if not s.startswith("UPDATE `creature` ")], "the trash rev moves only")

    def test_the_trash_rev(self):
        cut = [g for s in self.trash if "`spawnMask` = 0" in s for g in _guids(s)]
        self.assertEqual(len(cut), CUT_COUNT)
        self.assertEqual(len(set(cut)), CUT_COUNT)
        protected = {g for _p, _e, g, _ph, _st in BOSS_MOVES} | {34521, 39737, 39827, 39842, 34522, 39843, 39844,
                                                                   39845, 39846, 39847}
        protected |= {g for donors in DONORS.values() for _e, g in donors} | set(MOVED_KEEPS) | set(KEPT_WITCH_DOCTORS)
        self.assertEqual(set(cut) & protected, set())
        rehomes = self._header_points("kRingRehomes")
        self.assertEqual(len(rehomes), len(DONORS))
        for index, donors in DONORS.items():
            cx, cy, _cz, co = rehomes[index]
            for entry, guid in donors:
                with self.subTest(guid=guid):
                    found = [s for s in self.trash if s.endswith(f"WHERE `id` = {entry} AND `guid` = {guid}")]
                    self.assertEqual(len(found), 1)
                    x, y, _z, o = (float(v) for v in re.findall(
                        r"`(?:position_[xyz]|orientation)` = (-?[\d.]+)", found[0]))
                    self.assertLessEqual(math.hypot(x - cx, y - cy), REHOME_RADIUS)
                    self.assertAlmostEqual(o, co, places=3)
        self.assertIn("UPDATE `creature` SET `phaseMask` = 1 WHERE `id` = 5259 AND `guid` IN (33644, 34524)",
                      self.trash)
        for guid, (entry, (x, y, z, o)) in MOVED_KEEPS.items():
            self.assertIn(f"UPDATE `creature` SET `position_x` = {x:g}, `position_y` = {y:g}, `position_z` = {z:g}, "
                          f"`orientation` = {o:g} WHERE `id` = {entry} AND `guid` = {guid}", self.trash)

    # --- the world and Finder rows

    def test_the_world_file(self):
        world = WORLD_FILE.read_text()
        roles = re.search(r"roles=\{([^}]*)\}", world).group(1)
        self.assertEqual({int(e) for e in re.findall(r"(\d+): \"boss\"", roles)},
                         {5711, 5712, 5713, 5714, 5715, 5716, 5717})
        order = self._header_uints("kOrderIndex")
        encounters = self._header_uints("kEncounterNormal")
        repointed = {int(i): int(o) for i, o in re.findall(r"repoint_encounter\((\d+), order_index=(\d+)", world)}
        wanted = {e: o for e, o in zip(encounters, order) if e}
        # undeclared rows keep their stock OrderIndex (DungeonEncounter.dbc) and must already be in walking order
        self.assertEqual({e: wanted[e] for e in wanted if e not in repointed}, STOCK_ORDER_KEPT)
        self.assertEqual(repointed, {e: o for e, o in wanted.items() if e not in STOCK_ORDER_KEPT})
        # Weaver's row stays undeclared: lfg_dungeon(341, last_encounter=487) is refused on a declared encounter
        self.assertNotIn(487, repointed)
        self.assertIn("repoint_encounter(488, order_index=3000, credit=credit_spell(224500))", world)
        self.assertEqual(len(re.findall(r"credit=", world)), 1)

    def test_the_finder_rows(self):
        lfg = LFG_FILE.read_text()
        self.assertIn("lfg_override(28, position=(-319.24, 99.9, -131.85, 3.19))", lfg)
        flat = " ".join(lfg.split())
        self.assertIn('lfg_dungeon( 341, "Sunken Temple - The Ring", map_id=109, like=28, min_level=45, max_level=55, '
                      'target_level=49, last_encounter=487, position=(-319.24, 99.9, -131.85, 3.19), )', flat)
        x, y, z, o = self._header_point("kZoneIn")
        self.assertEqual((x, y, z, o), (-319.24, 99.9, -131.85, 3.19))

    def test_slices_tile_the_reservation(self):
        for table, prefix in (("spell", "kSpells"), ("creature", "kCreatures"), ("gameobject", "kGameObjects")):
            res = id_blocks.RESERVATIONS["sunken_temple"][table]
            found = re.findall(rf"IdSlice constexpr {prefix}(\w+)\{{ (\d+), (\d+) \}}", self.header)
            slices = {name: (int(a), int(b)) for name, a, b in found}
            self.assertEqual(slices.pop("Reservation"), (res["start"], res["end"]))
            parts = sorted(slices.values())
            self.assertEqual(parts[0][0], res["start"], table)
            self.assertEqual(parts[-1][1], res["end"], table)
            for (_a0, a1), (b0, _b1) in zip(parts, parts[1:]):
                self.assertEqual(b0, a1 + 1, table)

    def test_text_helpers(self):
        c = self.common
        self.assertEqual(c.CREATURE_TEXT_COLUMNS, (
            "CreatureID", "GroupID", "ID", "Text", "Type", "Language", "Probability", "Emote", "Duration", "Sound",
            "BroadcastTextId", "TextRange", "comment"))
        lines = [c.yell(0, "The dream ends!"), c.boss_emote(1, "stirs the dreamers!")]
        self.assertEqual(lines[0]["type"], 14)
        self.assertEqual(lines[1]["type"], 41)
        self.assertEqual(lines[1]["text"], "%s stirs the dreamers!")
        sql = c.creature_text_sql(5709, lines, "the Shade's text")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 5709 AND `GroupID` IN (0, 1);", sql)
        self.assertIn("'the Shade''s text'", sql)
        values = re.findall(r"^\((.*)\)[,;]$", sql, re.M)
        self.assertEqual(len(values), 2)
        for value in values:
            self.assertEqual(len(re.findall(r"'(?:[^']|'')*'|-?\d+", value)), len(c.CREATURE_TEXT_COLUMNS))
        self.assertEqual(c.aura_text("Asleep."), "Asleep.")
        for bad in ("Movement slowed by 3%.", "Deals $s1 damage."):
            with self.assertRaises(ValueError):
                c.aura_text(bad)
        with self.assertRaises(ValueError):
            c.creature_text_sql(1, [c.yell(0, "a"), c.yell(0, "b")], "x")


if __name__ == "__main__":
    unittest.main()
