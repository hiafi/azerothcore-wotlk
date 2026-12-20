"""
Maraudon's heroic declaration (Maraudon build, WP-H): source/world/dungeons/maraudon.py as generate.py loads it, the
heroic Finder entries 338-340 and the Purple end of source/world/lfg_classic_heroic.py, and the four conf lines (the
content gate's `349:N,H`, BM's `MapLevels` pin `349h:60`, DD's `Heroic.Maps` += 349).

Covered: the heroic() arguments (MapDifficulty 1018 with MaxPlayers 5, dungeon_access 140, DungeonEncounter 1185-1192,
spawn masks, no event spawns, the Quest WP's dryads pinned normal-only), the Rotgrip re-point (428 to OrderIndex 3500),
the roles / extra / skip declarations (Meshlok a boss body, the four adds, the three Khans the extraction does not reach
and D9H's three ghosts as extras, the critters and the two friendly summons out), the boss overrides against
MaraudonRework.h's `Health` table (handoff 3.6, 7 #3 A: the spec's own heroic numbers), the heroic melee of decision
4 B, the add numbers against the Logic headers, the five manifested Khans (25,000 health, the normal share of the
tank row, 7 #28 A) and the core code path that gives an `update_template` unit the heroic body (Creature::InitEntry),
the boss columns the heroic copy reads from the edited normal rows (immunity set, assist flags, detection range;
never a ScriptName or AIName), the kit units' overrides following their `creature_template()` declarations (a docstring
or comment naming the entry does not count; the text scan agrees with the real npc package), the predicted heroic ids
(`_HEROIC_ID`, `HEROIC_PREDICTED`), and the expansion against the live replay: no ERROR or WARNING (but the ghosts'
own `difficulty_entry_1`, which D9H's rows name), the eight heroic encounters paired with the normal rows in
(OrderIndex, Bit, ID) order and their credits, the three Finder ends (the heroic Razorlash 1186 ends 338, Celebras 1188
339, Theradras 1192 340), the creature set and the predicted heroic_ids.lock lines (310877 on), the bosses'
INSTANCE_BIND,
immunity, assist flags and detection range, the tier's trash, the spawn masks by guid (every hidden spawn stays hidden,
the normal-only entries stay normal-only, the named boss spawns carry the bit) and the client MapDifficulty.dbc /
DungeonEncounter.dbc rows (the patch-Z merge). Heroic predictions hold until the write run mints heroic_ids.lock: every
test that reads a predicted id accepts the state before it (a prediction) and after it (the lock's lines, the same
numbers).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_heroic.py
"""

from __future__ import annotations

import ast
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import generate  # noqa: E402
from lib import dbcfile, dbcfmt, dungeon_checks, dungeon_encounters, dungeon_heroic, heroic_templates  # noqa: E402
from lib import lfg_dungeons, source, spawn_state, spell_tables, sqlcorpus, state  # noqa: E402
from lib.dsl import registry  # noqa: E402

DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "maraudon.py"
LFG_HEROIC_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_heroic.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "maraudon"
LOGIC_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = LOGIC_DIR / "MaraudonRework.h"
CONTENT_GATE_DIST = REPO_ROOT / "modules" / "mod-content-gate" / "conf" / "content_gate.conf.dist"
CREATURE_CPP = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Creature" / "Creature.cpp"
SMART_SCRIPT_CPP = REPO_ROOT / "src" / "server" / "game" / "AI" / "SmartScripts" / "SmartScript.cpp"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

# The BM and DD modules are separate repositories with their own worktrees: the conf dists are read from the build's
# worktrees first (its own edit), else from the module directories of this checkout when they are present there.
_WORKTREES = Path("/home/plex/wow_server/worktrees")


def _first_existing(*paths: Path) -> Path | None:
    return next((p for p in paths if p.exists()), None)


BM_CONF_DIST = _first_existing(
    _WORKTREES / "boss-mechanics-maraudon" / "conf" / "mod_boss_mechanics.conf.dist",
    REPO_ROOT / "modules" / "mod-boss-mechanics" / "conf" / "mod_boss_mechanics.conf.dist",
)
DD_CONF_DIST = _first_existing(
    _WORKTREES / "mod-dungeon-difficulties-maraudon" / "conf" / "mod_dungeon_difficulties.conf.dist",
    REPO_ROOT / "modules" / "mod-dungeon-difficulties" / "conf" / "mod_dungeon_difficulties.conf.dist",
)

MAP_ID = 349
MAP_DIFFICULTY_ID, ACCESS_ID = 1018, 140
HEROIC_ENCOUNTER_IDS = tuple(range(1185, 1193))
# normal id -> (heroic id, OrderIndex, Bit, name, creature credit): the pairing is (OrderIndex, Bit, ID), the ROUTE
# order after the Rotgrip re-point (428 moves from 6000 to 3500: Rotgrip is the first Pristine boss, handoff 7 #10 A)
ENCOUNTERS = {
    422: (1185, 0, 0, "Noxxion", 13282),
    423: (1186, 1000, 1, "Razorlash", 12258),
    424: (1187, 2000, 2, "Lord Vyletongue", 12236),
    425: (1188, 3000, 3, "Celebras the Cursed", 12225),
    428: (1189, 3500, 6, "Rotgrip", 13596),
    426: (1190, 4000, 4, "Landslide", 12203),
    427: (1191, 5000, 5, "Tinkerer Gizlock", 13601),
    429: (1192, 7000, 7, "Princess Theradras", 12201),
}
STOCK_ENCOUNTERS = tuple(range(422, 430))
# the three Finder sections: heroic entry -> (normal entry, the heroic final encounter)
FINDER = {338: (26, 1186), 339: (272, 1188), 340: (273, 1192)}
FINDER_NORMAL_ENTRIES = (26, 272, 273)
# the stock link of each normal entry before the build (lastEncounterDungeon) and after it: the Purple end moves from
# Lord Vyletongue (424) to Celebras the Cursed (425), `lfg_override(272, last_encounter=425)`
STOCK_LINKS = {423: 26, 424: 272, 429: 273}
BUILD_LINKS = {423: 26, 425: 272, 429: 273}

# Heroic boss health: MaraudonRework.h `Health` (handoff 3.6, 7 #3 A: the spec's own heroic numbers, no +25% and no
# x1.5; the single source every boss WP reads). entry -> (the `k<Boss>{ normal, heroic }` constant, heroic health).
BOSSES = {
    13282: ("kNoxxion", 225_000),
    12258: ("kRazorlash", 400_000),
    12236: ("kVyletongue", 375_000),
    12237: ("kMeshlok", 240_000),
    12225: ("kCelebras", 630_000),
    13596: ("kRotgrip", 350_000),
    12203: ("kLandslide", 300_000),
    13601: ("kGizlock", 480_000),
    12201: ("kTheradras", 370_000),
}
# the heroic bosses' melee: about 10% of the `349h:60` tank row (4,110) a 2.0 s swing (Uldaman decision 4 B)
BOSS_MELEE = 411
NO_MELEE = 1
TIER_MELEE = {"normal": 200, "elite": 550, "rare": 900}
# kit adds: entry -> (heroic health, melee, the Logic header and constant that carry the number). None of the four
# swings (their scripts never melee), so they keep a heroic copy that does not hit.
KIT_ADDS = {
    302038: (9_000, NO_MELEE, "RazorlashLogic.h", "kRootHealth"),      # Hedgeroot
    302046: (3_000, NO_MELEE, "VyletongueLogic.h", "kImageHealth"),    # Lord Vyletongue's image
    302054: (6_000, NO_MELEE, "MeshlokLogic.h", "kPodHealth"),         # Bog Pod
    302076: (3_000, NO_MELEE, "LandslideLogic.h", "kShardHealth"),     # Theradrim Shardling
}
# stock adds the scripts size at summon: entry -> (heroic health, melee, header file, constant)
STOCK_ADDS = {
    13456: (4_500, NO_MELEE, "NoxxionLogic.h", "kSpawnHealth"),       # Noxxion's Spawn
    13743: (7_000, 326, "CelebrasLogic.h", "kTreantHealth"),          # Corrupt Force of Nature: the guards swing
}
# the five manifested Khans (7 #28 A): entry -> (name, level, melee share of the normal tank row)
KHANS = {
    13741: ("Gelk", 42, 916), 13740: ("Magra", 43, 950), 13742: ("Kolk", 43, 950), 13739: ("Maraudos", 46, 1_019),
    13738: ("Veng", 47, 1_015),
}
KHAN_HEALTH = 25_000
KHAN_SPIRITS = (12242, 12243)  # Maraudos and Veng's stock spirits: the same health so the update lands at full
GHOSTS = (302108, 302109, 302110)  # D9H's inside ghosts of Gelk, Kolk and Magra (extras; a body once declared)
# units that never get a heroic body: Noxxion's puddle, Razorlash's hedge and lash stalkers, Vyletongue's smoke
# carriers, Meshlok's nothing more, Celebras's spirit and heroic-only Shade, Rotgrip's slick and heroic-only Young
# Rotjaw, Landslide's boulder and dust, Gizlock's mine and blast, Theradras's bonds and Dust Devil, the hard mode's
# seven units (D9H: 302100-302106, heroic only), the spare quest ids 302116-302117 (Q declares the dryads
# 302112-302115 as normal only npcs); D9H's Bound Spirit 302107 is a declared friendly npc (no body)
NO_HEROIC = (302030, 302039, 302040, 302047, 302048, 302060, 302061, 302070, 302071, 302077, 302078, 302084, 302085,
             302092, 302093, 302094, 302095, *range(302100, 302107), 302116, 302117)
NORMAL_ONLY = (302112, 302113, 302114, 302115)  # the section dryads and the Orange end dryad (Q adds them)
SKIPPED = (2914, 4076, 6145, 12238, 13321, 13716)
BOSS_SPAWN_GUIDS = {  # entry -> spawn guid: every one is spawnMask 1 live and must carry the heroic bit
    13282: 54445, 12258: 54474, 12236: 54579, 12237: 203506, 12225: 55104, 13596: 89002, 12203: 89018, 13601: 56538,
    12201: 55342,
}
CELEBRAS_GUARDS = (55107, 55108, 55109)
FIRST_HEROIC_ID = 310877  # the lock ends at 310876 (Razorfen Downs' Flaming Skeleton)
KIT_RANGE = range(302020, 302120)
# the stock set (every non-skipped, non-npc creature of the extraction and the Khans' extras): minted in entry order
STOCK_SET = (11783, 11784, 11789, 11790, 11791, 11792, 11793, 11794, 12201, 12203, 12206, 12207, 12216, 12217, 12218,
             12219, 12220, 12221, 12222, 12223, 12224, 12225, 12236, 12237, 12242, 12243, 12258, 13141, 13142, 13282,
             13323, 13456, 13533, 13596, 13599, 13601, 13696, 13738, 13739, 13740, 13741, 13742, 13743)
BOSS_IMMUNITY = {13282: -66, 13601: -65, 12237: 1979, 12201: 1980}  # the rest: 1972 (S0's kick table)
# the proc and kick flags the boss kit binds (source/npcs/maraudon/_common.py boss_columns)
BOSS_FLAGS_EXTRA = 0x00000001 | 0x02000000 | 0x04000000

# creature_classlevelstats, SELECT 2026-12-17: (level, class 1 warrior) -> (damage_base, attackpower); the live
# DamageModifier of the Khans (7.5) and of Corrupt Force of Nature (2.4); BM's ReferenceHealth.Rows 40 and 52 tank
# columns (2,307 and 3,126), interpolated
WARRIOR_STATS = {42: (20.3431, 152), 43: (21.7088, 162), 46: (25.1735, 188), 47: (25.7137, 192)}
KHAN_DAMAGE_MODIFIER = 7.5
TREANT_DAMAGE_MODIFIER, TREANT_LEVEL = 2.4, 46


def _header_numbers(constant: str, file: str = "MaraudonRework.h") -> tuple[int, ...]:
    """The numbers of `<constant>{ a, b }` in a header of src/Maraudon."""
    text = (LOGIC_DIR / file).read_text(encoding="utf-8")
    m = re.search(rf"\b{constant}\{{\s*(\d+),\s*(\d+)\s*\}}", text)
    assert m, f"{file}: {constant}"
    return tuple(int(v) for v in m.groups())


def _source_table(name: str) -> dict:
    """A module-level literal dict of maraudon.py (`_HEROIC_ID`)."""
    text = DUNGEON_FILE.read_text(encoding="utf-8")
    found = re.search(rf"^{name}(?:: [^=]+)? = (\{{.*?^\}}|\{{[^\n]*\}})", text, re.M | re.S)
    assert found, name
    return ast.literal_eval(found[1])


def _own_heroic_loot() -> bool:
    m = re.search(r"^_HEROIC_BOSS_OWN_LOOT\s*=\s*(True|False)\s*$", DUNGEON_FILE.read_text(encoding="utf-8"), re.M)
    return bool(m) and m.group(1) == "True"


def _own_loot_entries() -> tuple[int, ...]:
    m = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*(\(.*?\))\s*$", DUNGEON_FILE.read_text(encoding="utf-8"),
                  re.M | re.S)
    assert m, "_HEROIC_LOOTID"
    return tuple(ast.literal_eval(m[1]))


OWN_LOOT = _own_heroic_loot()


def _kit_declared() -> set[int]:
    """The entries source/npcs/maraudon/*.py declares with creature_template(<entry>, ...) or a private helper taking
    the entry first (a literal or a module constant), outside docstrings and comments."""
    pattern = re.compile(r"\b(?:creature_template|_\w+)\(\s*(\d{6}|[A-Z][A-Z0-9_]*)\s*,")
    constant = re.compile(r"^([A-Z][A-Z0-9_]*)\s*=\s*(\d{6})[ \t]*(?:#.*)?$", re.M)
    docstring = re.compile(r'"""(?:.|\n)*?"""|\'\'\'(?:.|\n)*?\'\'\'')
    found: set[int] = set()
    for path in KIT_DIR.glob("*.py"):
        text = docstring.sub("", path.read_text(encoding="utf-8"))
        text = "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("#"))
        names = {name: int(value) for name, value in constant.findall(text)}
        for arg in pattern.findall(text):
            if arg.isdigit():
                found.add(int(arg))
            elif arg in names:
                found.add(names[arg])
    return found & set(KIT_RANGE)  # spell helpers take a 6-digit id first too


def _entry(root: Path | None = None) -> tuple[dict, object]:
    reg = registry.load_class_package((root or TOOL_ROOT / "source") / "world" / "dungeons", ids_cfg=IDS)
    return {e["map_id"]: e for e in reg.dungeons}[MAP_ID], reg


def _fixture(root: Path, *, kit_text: dict[str, str] | None = None) -> Path:
    """A copy of the dungeon file beside a fake npc package (so `_KIT_NPCS` points into `root`)."""
    (root / "world" / "dungeons").mkdir(parents=True)
    (root / "npcs" / "maraudon").mkdir(parents=True)
    (root / "world" / "dungeons" / "maraudon.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
    for name, text in (kit_text or {}).items():
        (root / "npcs" / "maraudon" / name).write_text(text)
    return root


def _overrides(heroic: dict) -> dict:
    return {entry: {k: (dict(v) if k == "columns" else v) for k, v in dict(pairs).items()}
            for entry, pairs in heroic["overrides"]}


def _conf_value(path: Path | None, key: str) -> str:
    assert path is not None, "the conf dist is in none of the build worktrees"
    m = re.search(rf'^{re.escape(key)}\s*=\s*"([^"]*)"', path.read_text(encoding="utf-8"), re.M)
    assert m, key
    return m[1]


def _load_common():
    """source/npcs/maraudon/_common.py as a module (the dungeon files never import the npc packages)."""
    import importlib.util  # noqa: PLC0415

    spec = importlib.util.spec_from_file_location("mara_common_for_heroic_test", KIT_DIR / "_common.py",
                                                  submodule_search_locations=[str(KIT_DIR)])
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _tank_row(level: int) -> float:
    """The normal tank column of BM's ReferenceHealth.Rows between rows 40 (2,307) and 52 (3,126)."""
    return 2307 + (3126 - 2307) * (level - 40) / 12


def _normal_share(level: int, modifier: float) -> int:
    """round(hit / the level's tank row x 4,110): the hit is DamageModifier x (1.25 x damage_base + attackpower / 14)
    x 2.0 on the warrior row of the level."""
    damage_base, attack_power = WARRIOR_STATS[level]
    return round(modifier * (1.25 * damage_base + attack_power / 14) * 2.0 / _tank_row(level) * 4110)


class DeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # taken right before the declaration loads: another WP may land its files at any time (the other WPs run in
        # this worktree), and both must see the same set
        cls.declared = _kit_declared()
        cls.entry, cls.reg = _entry()
        cls.heroic = cls.entry["heroic"]

    def test_the_ids_are_the_next_of_their_blocks(self):
        self.assertEqual((self.heroic["map_difficulty_id"], self.heroic["access_id"]), (MAP_DIFFICULTY_ID, ACCESS_ID))
        self.assertEqual(self.heroic["encounter_ids"], HEROIC_ENCOUNTER_IDS)
        self.assertEqual(self.heroic["min_level"], 60)
        # 1193-1199 stay free for Sunken Temple (LS F2)
        self.assertEqual(max(self.heroic["encounter_ids"]), 1192)

    def test_the_heroic_row_is_a_five_player_row_not_flex(self):
        self.assertEqual(self.heroic["max_players"], 5)
        md = {r["ID"]: r for r in self.reg.map_difficulties}[MAP_DIFFICULTY_ID]
        self.assertEqual((md["MapID"], md["Difficulty"], md["RaidDuration"], md["MaxPlayers"]), (MAP_ID, 1, 86400, 5))
        self.assertEqual(md["Message_Lang_enUS"], "Heroic Difficulty requires you to be level 60.")
        self.assertEqual(md["Difficultystring"], "DUNGEON_DIFFICULTY_5PLAYER_HEROIC")
        access = {r["id"]: r for r in self.reg.dungeon_access}[ACCESS_ID]
        self.assertEqual((access["map_id"], access["difficulty"], access["min_level"]), (MAP_ID, 1, 60))
        # one row and one access row for the map: nothing else of it
        self.assertEqual([r["ID"] for r in self.reg.map_difficulties if r["MapID"] == MAP_ID], [MAP_DIFFICULTY_ID])

    def test_spawns_go_to_heroic_and_the_dryads_are_pinned_to_normal(self):
        self.assertTrue(self.heroic["spawn_mask"])
        self.assertFalse(self.heroic["event_spawns"])
        # the section dryads and the Orange end dryad (Q adds them, rule 142): the Quest WP may add more givers to
        # `_NORMAL_ONLY_CREATURES`, so the pin must hold at least these four; the end NPCs 12238 and 13716 are
        # enders on both difficulties and are NOT pinned
        self.assertTrue(set(NORMAL_ONLY) <= set(self.heroic["normal_only_creatures"]))
        self.assertTrue({12238, 13716}.isdisjoint(self.heroic["normal_only_creatures"]))
        self.assertEqual(self.heroic["normal_only_spawns"], ())

    def test_rotgrips_row_is_the_only_declared_encounter(self):
        """Handoff 7 #10 A: the client's boss list matches the Pristine walk, Rotgrip first (the stock 428 moves from
        OrderIndex 6000 to 3500, between Celebras's 3000 and Landslide's 4000). No new normal row: Meshlok has none
        (7 #13 A) and the eight stock rows are the encounters."""
        declared = {d["id"]: d for d in self.reg.encounter_declarations if d["id"] in STOCK_ENCOUNTERS}
        self.assertEqual(sorted(declared), [428])
        self.assertEqual((declared[428]["kind"], declared[428]["order_index"]), ("repoint", 3500))
        for column in ("name", "bit", "credit", "last_encounter"):
            self.assertIsNone(declared[428][column], column)  # id, bit, credit and Finder end stay the stock ones

    def test_the_header_names_the_same_ids(self):
        text = HEADER.read_text(encoding="utf-8")
        normal = re.search(r"kEncounterNormal\{ \{\s*([\d,\s]+?)\s*\} \}", text)
        self.assertIsNotNone(normal)
        self.assertEqual(sorted(int(x) for x in normal[1].replace("\n", " ").split(",")), sorted(STOCK_ENCOUNTERS))
        self.assertEqual(int(re.search(r"kEncounterHeroicFirst = (\d+);", text)[1]), HEROIC_ENCOUNTER_IDS[0])
        self.assertEqual(int(re.search(r"kEncounterHeroicLast = (\d+);", text)[1]), HEROIC_ENCOUNTER_IDS[-1])
        self.assertEqual(int(re.search(r"kMapDifficultyHeroic = (\d+);", text)[1]), MAP_DIFFICULTY_ID)
        self.assertEqual(int(re.search(r"kAccessRequirementHeroic = (\d+);", text)[1]), ACCESS_ID)
        self.assertEqual(int(re.search(r"kGhostKhanHeroic = (\d+);", text)[1]), KHAN_HEALTH)

    def test_roles_extras_and_skips(self):
        by_entry = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in BOSSES:
            self.assertEqual(by_entry[entry]["role"], "boss", entry)
        # Meshlok: the extraction tags him trash (the 15% rare, no slot); roles= makes him a boss body
        self.assertEqual((by_entry[12237]["source"], by_entry[12237]["spawns"]), ("extracted", 1))
        self.assertEqual(self.entry["skip"], SKIPPED)
        for npc in (12238, 13716):
            self.assertEqual(by_entry[npc]["role"], "npc", npc)  # the friendly summons: no heroic id
        for critter in (2914, 4076, 6145, 13321):
            self.assertEqual(by_entry[critter]["role"], "critter", critter)
        self.assertEqual(by_entry[15556]["role"], "npc")  # Elder Splitrock, a game event NPC
        # the add units are extras: a summon, no spawns, free text names who
        for extra in (*KIT_ADDS, 13740, 13741, 13742, *GHOSTS):
            self.assertEqual(by_entry[extra]["source"], "extra", extra)
            self.assertEqual(by_entry[extra]["role"], "trash", extra)
            self.assertTrue(by_entry[extra]["summoned_by"], extra)
            self.assertEqual(by_entry[extra]["spawns"], 0, extra)
        # the stock adds and Veng and Maraudos are in the extraction (summoned by the stock SmartAI)
        for stock in (*STOCK_ADDS, 13738, 13739):
            self.assertEqual(by_entry[stock]["source"], "extracted", stock)
            self.assertTrue(by_entry[stock]["summoned_by"] or by_entry[stock]["spawns"], stock)
        for not_declared in NO_HEROIC:
            self.assertNotIn(not_declared, by_entry)  # run on their normal entry or have no body at all
        self.assertEqual((by_entry[302107]["role"], by_entry[302107]["source"]), ("npc", "extra"))
        for dryad in NORMAL_ONLY:  # Q's dryads: npc extras, normal only through `normal_only_creatures`
            self.assertEqual((by_entry[dryad]["role"], by_entry[dryad]["source"]), ("npc", "extra"), dryad)

    def test_the_boss_overrides_are_the_headers_heroic_health_and_decision_4b_melee(self):
        overrides = _overrides(self.heroic)
        loot = _own_loot_entries()
        for entry, (constant, expected) in BOSSES.items():
            with self.subTest(entry=entry):
                self.assertEqual(_header_numbers(constant)[1], expected)
                self.assertEqual(overrides[entry]["health"], expected)
                self.assertEqual(overrides[entry]["melee"], BOSS_MELEE)
                self.assertNotIn("tier", overrides[entry])
                # the heroic number is never below the normal one (rule 136)
                self.assertGreaterEqual(_header_numbers(constant)[1], _header_numbers(constant)[0])
                if OWN_LOOT and entry in loot:
                    self.assertEqual(overrides[entry]["columns"], {"lootid": _source_table("_HEROIC_ID")[entry]})
                else:
                    self.assertNotIn("columns", overrides[entry])  # the normal row's columns come across by themselves

    def test_the_heroic_loot_scaffold_is_consistent(self):
        """Off until the loot WP (L) declares the groups: the flag, the tuple and the loot file go together."""
        loot = _own_loot_entries()
        self.assertTrue(set(loot) <= set(BOSSES), "a heroic lootid names a non-boss")
        if not OWN_LOOT:
            self.assertEqual(loot, (), "heroic lootids are listed while the own-loot flag is off")

    def test_the_heroic_boss_melee_is_ten_percent_of_the_heroic_tank_reference(self):
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows")
        heroic_row = next(r for r in rows.split() if r.startswith("60h:")).split(":")
        self.assertEqual(round(int(heroic_row[2]) * 0.10), BOSS_MELEE)  # the tank column

    def test_the_add_numbers_follow_the_scripts_headers(self):
        overrides = _overrides(self.heroic)
        for entry, (health, melee, file, constant) in KIT_ADDS.items():
            with self.subTest(entry=entry):
                self.assertEqual(entry in overrides, entry in self.declared, entry)
                if entry in overrides:
                    self.assertEqual(overrides[entry], {"health": health, "melee": melee})
                self.assertEqual(_header_numbers(constant, file)[1], health)
        for entry, (health, melee, file, constant) in STOCK_ADDS.items():
            with self.subTest(entry=entry):
                self.assertEqual(overrides[entry], {"health": health, "melee": melee})
                self.assertEqual(_header_numbers(constant, file)[1], health)

    def test_the_khans_and_their_spirits(self):
        """Handoff 7 #28 A: the five manifested Khans are level 60 elite bodies of 25,000 health; the melee is the
        normal share of the normal tank row (derived in the file's comment, recomputed here). The two stock spirits take
        the same health because `Creature::UpdateEntry` keeps the unit's current health (clamped to the new maximum)."""
        overrides = _overrides(self.heroic)
        for entry, (name, level, melee) in KHANS.items():
            with self.subTest(khan=name):
                self.assertEqual(overrides[entry], {"health": KHAN_HEALTH, "melee": melee})
                self.assertEqual(_normal_share(level, KHAN_DAMAGE_MODIFIER), melee)
        for entry in KHAN_SPIRITS:
            # tier melee: they never fight as spirits
            self.assertEqual(overrides[entry], {"health": KHAN_HEALTH}, entry)
        for ghost in GHOSTS:
            self.assertEqual(ghost in overrides, ghost in self.declared, ghost)
            if ghost in overrides:
                self.assertEqual(overrides[ghost], {"health": KHAN_HEALTH}, ghost)
        # the treant's number (the guards swing)
        self.assertEqual(_normal_share(TREANT_LEVEL, TREANT_DAMAGE_MODIFIER), STOCK_ADDS[13743][1])

    def test_the_core_gives_an_update_template_unit_the_heroic_body(self):
        """FF flag 18, read from the core source (no host run can start a Creature): SMART_ACTION_UPDATE_TEMPLATE calls
        `Creature::UpdateEntry`, which goes through `InitEntry`, which reads the normal entry's
        `DifficultyEntry[<spawn mode> - 1]`; `SetEntry(Entry)` keeps the normal entry, so the SmartAI rows keep
        working. Unverified on a heroic map (the playtest list)."""
        smart = SMART_SCRIPT_CPP.read_text(encoding="utf-8")
        m = re.search(r"case SMART_ACTION_UPDATE_TEMPLATE:(.*?)break;", smart, re.S)
        self.assertIsNotNone(m)
        self.assertIn("->UpdateEntry(e.action.updateTemplate.creature,", m[1])
        self.assertIn("updateTemplate.updateLevel != 0", m[1])
        creature_cpp = CREATURE_CPP.read_text(encoding="utf-8")
        init = creature_cpp[creature_cpp.index("bool Creature::InitEntry"):]
        init = init[:init.index("SetEntry(Entry);")]
        self.assertIn("GetMap()->GetSpawnMode()", init)
        self.assertIn("normalInfo->DifficultyEntry[diff - 1]", init)
        update = creature_cpp[creature_cpp.index("bool Creature::UpdateEntry"):]
        update = update[:update.index("SelectLevel(changelevel);")]
        self.assertIn("if (!InitEntry(Entry, data))", update)
        # the health stays what it was (a spirit below the Khan's maximum is born wounded)
        self.assertIn("SetHealth(previousHealth);", creature_cpp)

    def test_the_predicted_ids_in_the_source_are_the_lock_mint_order(self):
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(ids), sorted(ids, key=ids.get))  # ids follow the entry order
        self.assertEqual(min(ids.values()), FIRST_HEROIC_ID)
        self.assertEqual(sorted(ids.values()), list(range(FIRST_HEROIC_ID, FIRST_HEROIC_ID + len(ids))))
        self.assertEqual(sorted(e for e in ids if e < 300000), list(STOCK_SET))
        self.assertEqual(sorted(e for e in ids if e >= 300000), sorted((*KIT_ADDS, *GHOSTS)))
        self.assertTrue(set(BOSSES) <= set(ids))
        self.assertTrue(set(STOCK_ADDS) <= set(ids))
        self.assertTrue(set(KHANS) <= set(ids))
        self.assertFalse(set(ids) & set(NO_HEROIC))
        self.assertFalse(set(ids) & set(NORMAL_ONLY))
        self.assertFalse(set(ids) & set(SKIPPED))
        self.assertEqual(len([e for e in ids if e < 300000]), 43)

    def test_the_npc_package_predictions_are_the_same_numbers(self):
        """HEROIC_PREDICTED of source/npcs/maraudon/_common.py is the kit part of `_HEROIC_ID`."""
        text = (KIT_DIR / "_common.py").read_text(encoding="utf-8")
        m = re.search(r"^HEROIC_PREDICTED: dict\[int, int\] = (\{.*?^\})", text, re.M | re.S)
        self.assertIsNotNone(m)
        predicted = ast.literal_eval(m[1])
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(predicted, {e: h for e, h in ids.items() if e >= 300000})

    def test_the_text_scan_agrees_with_the_real_npc_package(self):
        """Whatever creature_template() rows the real package declares, the scan sees (a miss would leave a declared
        unit on the tier's body: R1-KIT M-4 of the Scarlet Monastery build)."""
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "world" / "dungeons").mkdir(parents=True)
            shutil.copytree(KIT_DIR, root / "npcs" / "maraudon", ignore=shutil.ignore_patterns("__pycache__"))
            (root / "world" / "dungeons" / "maraudon.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
            entry, _reg = _entry(root)
        overrides = _overrides(entry["heroic"])
        for unit in (*KIT_ADDS, *GHOSTS):
            self.assertEqual(unit in overrides, unit in self.declared, unit)
        self.assertEqual(self.declared & set(KIT_ADDS), set(KIT_ADDS), "a kit add is not declared by any npc file")

    def test_a_kit_override_appears_when_a_source_file_declares_the_template(self):
        cases = {
            "literal": ("g = creature_template(302038, 'Hedgeroot', **{})\n", True),
            "constant": ("ROOT = 302038\ng = creature_template(ROOT, 'Hedgeroot')\n", True),
            "constant with a comment": ("ROOT = 302038  # D2\ng = creature_template(ROOT, 'Hedgeroot')\n", True),
            "helper": ("def _unit(entry, name):\n    return creature_template(entry, name)\n"
                       "g = _unit(302038, 'Hedgeroot')\n", True),
            "docstring": ('''"""creature_template(302038, ...) is named here and is not a declaration."""\n''', False),
            "comment": ("# creature_template(302038, 'Hedgeroot')\n", False),
            "columns edit": ("creature_template_columns(302038, x=1)\n", False),
            "other unit": ("w = creature_template(302030, 'Slime Puddle')\n", False),
        }
        for label, (text, expected) in cases.items():
            with self.subTest(case=label), tempfile.TemporaryDirectory() as d:
                root = _fixture(Path(d), kit_text={"razorlash.py": text})
                entry, _reg = _entry(root)
                self.assertEqual(302038 in _overrides(entry["heroic"]), expected)

    def test_a_ghost_gets_the_khan_health_once_d9h_declares_it(self):
        with tempfile.TemporaryDirectory() as d:
            root = _fixture(Path(d), kit_text={"theradras_hard_mode.py":
                                               "g = creature_template(302108, 'Spirit of Gelk')\n"})
            entry, _reg = _entry(root)
        self.assertEqual(_overrides(entry["heroic"])[302108], {"health": KHAN_HEALTH})
        self.assertNotIn(302109, _overrides(entry["heroic"]))

    def test_an_added_kit_unit_that_never_lands_gets_no_override(self):
        with tempfile.TemporaryDirectory() as d:
            root = _fixture(Path(d))  # an empty npc package: no kit unit declared at all
            entry, _reg = _entry(root)
        self.assertTrue({*KIT_ADDS, *GHOSTS}.isdisjoint(_overrides(entry["heroic"])))

    def test_the_declared_kit_rows_name_their_heroic_entry(self):
        """Each heroic-bodied kit unit's full `creature_template()` row carries `difficulty_entry_1` =
        heroic_entry(<its entry>): the predicted id, or the lock's line after the write run (the same number). The
        boss files name it through their tolerant `_heroic_column` helper (it only drops it while no prediction
        exists, and the prediction is there)."""
        text = {path.name: path.read_text(encoding="utf-8") for path in KIT_DIR.glob("*.py")}
        for entry, name in ((302038, "NPC_HEDGEROOT"), (302046, "VYLE_IMAGE"), (302054, "BOG_POD"),
                            (302076, "NPC_THERADRIM_SHARDLING")):
            with self.subTest(entry=entry):
                self.assertTrue(any(re.search(rf"\*\*_heroic_column\({name}\)", body) for body in text.values()))

    def test_the_boss_columns_are_the_normal_rows_the_kits_build_on(self):
        """The heroic copy reads the normal row after the run's creature_template_columns() edits: the immunity set,
        INSTANCE_BIND with both assist flags and detection range 12 are the kit's (_common.boss_columns), so a boss that
        stops carrying them would lose them on heroic too."""
        common = _load_common()
        self.assertEqual(common.BOSS_FLAGS_EXTRA, BOSS_FLAGS_EXTRA)
        self.assertEqual(common.BOSS_DETECTION_RANGE, 12.0)
        self.assertEqual(common.IMMUNITY[12237], 1979)
        self.assertEqual(common.IMMUNITY[12201], 1980)

    def test_the_conf_dists(self):
        gate = CONTENT_GATE_DIST.read_text(encoding="utf-8")
        kalimdor = re.search(r'^ContentGate\.Open\.Instances\.Kalimdor\s*=\s*"([^"]*)"', gate, re.M)
        self.assertIsNotNone(kalimdor)
        self.assertIn("349:N,H", kalimdor[1].split())
        self.assertNotIn("349:N", kalimdor[1].split())
        bm_levels = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.MapLevels").split()
        self.assertIn("349h:60", bm_levels)  # the heroic (all level 60 bodies) and the hard mode read the 60h row
        # normal stays unpinned (handoff 3.6): the level 44-48 bosses and adds read the interpolated rows 40 and 52
        self.assertFalse([p for p in bm_levels if p.startswith("349:")], "normal Maraudon must stay unpinned")
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows").split()
        self.assertIn("40:2278:2307", rows)
        self.assertIn("52:3032:3126", rows)
        self.assertIn("60h:4120:4110", rows)
        dd = _conf_value(DD_CONF_DIST, "DungeonDifficulties.Heroic.Maps").split()
        self.assertIn("349", dd)
        self.assertTrue({"36", "209", "90", "70", "34", "429", "43", "47", "48", "129"} <= set(dd))
        # both modules' text and the shipped value agree on the string that grew
        bm_text = BM_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(bm_text.count("129h:60 349h:60"), 1)  # the value; the text wraps the same pin
        self.assertRegex(bm_text, r'349h:60( \d+h:60)*":')  # the last pin of the text (Sunken Temple's follows)
        dd_text = DD_CONF_DIST.read_text(encoding="utf-8")
        # the example, the shipped list in the text and the value
        self.assertEqual(dd_text.count("43 47 48 129 349"), 3)


class ExpansionTest(unittest.TestCase):
    """The declaration against the live replay (warm cache: about a minute; cold: a few minutes)."""

    @classmethod
    def setUpClass(cls):
        sqlcorpus.activate(generate.CACHE_DIR, generate.cache_code_version())
        try:
            creature_index = spell_tables.load_creature_table_index()
            existing = {int(r["entry"]): r for r in creature_index.live_rows("creature_template")}
            cls.dsl = {
                k: list(v) if isinstance(v, list) else v for k, v in registry.load_classes_dir(
                    generate.SOURCE_DIR / "world" / "dungeons", ids_cfg=IDS, existing_creature_rows=existing,
                    creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS, live_data={},
                ).items()
            }
            # The npc package declares the build's units (source/npcs/maraudon/) as they land
            kit = registry.load_class_package(
                KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
            )
            for key in ("creature_templates", "creature_template_models", "creature_template_edits",
                        "creature_template_spells"):
                cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
            # only Maraudon's heroic is expanded here (the other dungeons have their own tests)
            cls.dsl["dungeons"] = [e if e["map_id"] == MAP_ID else dict(e, heroic=None) for e in cls.dsl["dungeons"]]
            cls.dsl["encounter_declarations"] = [d for d in cls.dsl["encounter_declarations"]
                                                 if d["id"] in STOCK_ENCOUNTERS]
            cls.index = spell_tables.load_spell_table_index()
            cls.encounters = dungeon_encounters.expand(cls.dsl, lambda: dungeon_encounters.load_inputs(
                cls.index, {*existing, *(int(r["entry"]) for r in cls.dsl.get("creature_templates", []))},
                spell_ids=set(), ids_cfg=IDS))
            cls.credits = {int(r["entry"]): r for r in cls.index.live_rows("instance_encounters")}
            cls.live = dungeon_heroic.load_live_world(existing, cls.index)
            cls.out = dungeon_heroic.expand(cls.dsl, lambda: cls.live, ids_cfg=IDS)
            cls.out_live_spawns = {
                table: {int(guid): row for guid, row in cls.live.spawns.get(table, {}).items()
                        if int(row.get("map") or 0) == MAP_ID} for table in spawn_state.SPAWN_TABLES
            }
            cls.existing = existing
            # generate.py's next step: the finder (source/world/lfg_classic_*.py) with only this map's entries
            heroic = registry.load_class_file(LFG_HEROIC_FILE, ids_cfg=IDS)
            cls.dsl["lfg_group_declarations"] = list(heroic.lfg_group_declarations)
            cls.dsl["lfg_dungeon_declarations"] = [
                d for d in heroic.lfg_dungeon_declarations
                if d["kind"] == "random" or d.get("normal") in FINDER_NORMAL_ENTRIES or d.get("id") == 272
            ]
            cls.lfg_inputs = lfg_dungeons.load_inputs(cls.index)
            cls.lfg_out = lfg_dungeons.expand(cls.dsl, lambda: cls.lfg_inputs)
        finally:
            sqlcorpus.deactivate()
        cls.entry = next(e for e in cls.dsl["dungeons"] if e["map_id"] == MAP_ID)
        cls.reports = {r.normal: r for r in cls.out.heroic_reports}
        cls.declared = _kit_declared()

    def _heroic_link_errors(self) -> list[str]:
        """The ERRORs that ask a declared kit unit to name its heroic entry in difficulty_entry_1
        (lib/dungeon_heroic.py: 'declares the full row - set difficulty_entry_1', or 'already has
        difficulty_entry_1 = <the predicted id>' while a lower unit has not landed yet). The four landed adds name
        theirs (`test_declared_kit_units_carry_their_heroic_entry`); D9H's ghosts name theirs when its rows land (its
        report and INT's reconcile), so a ghost's own error is the only one tolerated here."""
        ghosts = {str(g) for g in GHOSTS}
        return [e for e in self.out.errors
                if ("declares the full row - set difficulty_entry_1" in e
                    or ("the normal row already has difficulty_entry_1 = " in e
                        and re.search(r"creature 30\d{4} ->", e)))
                and any(f"creature {g} ->" in e for g in ghosts)]

    def test_it_is_clean(self):
        self.assertEqual((self.encounters.errors, self.encounters.warnings), ([], []))
        self.assertEqual([e for e in self.out.errors if e not in self._heroic_link_errors()], [])
        self.assertEqual(self.out.warnings, [])
        self.assertEqual((self.lfg_out.errors, self.lfg_out.warnings), ([], []))

    def test_declared_kit_units_carry_their_heroic_entry(self):
        """A heroic-bodied kit unit names its heroic id in its own `creature_template()` row: the one of the predicted
        table once every lower-numbered unit is declared too (a missing lower unit shifts the later ones down). A row
        that names none yet is the run's own ERROR (filtered above for D9H's ghosts only)."""
        predicted = _source_table("_HEROIC_ID")
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        units = sorted(e for e in predicted if e >= 300000)
        for entry in units:
            if entry not in rows:
                continue
            with self.subTest(entry=entry):
                linked = int(rows[entry].get("difficulty_entry_1") or 0)
                if entry in GHOSTS and not linked:
                    continue  # D9H's rows name it when they land (its report): `_heroic_link_errors` says so
                self.assertTrue(linked, f"{entry} names no difficulty_entry_1")
                if all(lower in rows for lower in units if lower < entry):
                    self.assertEqual(linked, predicted[entry])
                else:
                    self.assertLessEqual(linked, predicted[entry])
        ghosts_named = all(int(rows[g].get("difficulty_entry_1") or 0) for g in GHOSTS if g in rows)
        if set(units) <= set(rows) and ghosts_named:
            self.assertEqual(self._heroic_link_errors(), [])  # every unit landed and names its id: nothing left

    def test_eight_heroic_encounters_pair_with_the_normal_rows(self):
        rows = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 1 and r["MapID"] == MAP_ID}
        self.assertEqual(sorted(rows), list(HEROIC_ENCOUNTER_IDS))
        stock = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename,
                                                      dbcfmt.DUNGEONENCOUNTER) if r["MapID"] == MAP_ID}
        self.assertEqual(sorted(stock), sorted(STOCK_ENCOUNTERS))
        edited = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 0 and r["MapID"] == MAP_ID}
        normal = {**stock, **edited}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))
        self.assertEqual(normal[428]["OrderIndex"], 3500)  # the re-point reached the row the heroic copy reads
        for normal_id, (heroic_id, order, bit, name, _credit) in ENCOUNTERS.items():
            with self.subTest(encounter=normal_id):
                row, source_row = rows[heroic_id], normal[normal_id]
                self.assertEqual((row["MapID"], row["Difficulty"]), (MAP_ID, 1))
                self.assertEqual((row["Bit"], row["OrderIndex"], row["Name_Lang_enUS"]),
                                 (source_row["Bit"], source_row["OrderIndex"], source_row["Name_Lang_enUS"]))
                self.assertEqual((row["Bit"], row["OrderIndex"]), (bit, order))
                self.assertEqual(source_row["Name_Lang_enUS"], name)
        self.assertEqual([r["OrderIndex"] for _i, r in sorted(rows.items())],
                         sorted(r["OrderIndex"] for r in rows.values()))  # ids in OrderIndex order (Rotgrip 1189)
        self.assertEqual(sorted(r["Bit"] for r in rows.values()), list(range(8)))
        # Meshlok has no row (7 #13 A): eight bosses, nine with the rare
        self.assertNotIn("Meshlok the Harvester", {r["Name_Lang_enUS"] for r in rows.values()})

    def test_the_credits_are_the_normal_creatures(self):
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        for normal_id, (heroic_id, _order, _bit, _name, credit) in ENCOUNTERS.items():
            for entry in (normal_id, heroic_id):
                self.assertEqual((int(by_entry[entry]["creditType"]), int(by_entry[entry]["creditEntry"])),
                                 (0, credit), entry)  # a heroic body credits the NORMAL entry

    def test_the_finder_entries_end_on_the_heroic_razorlash_celebras_and_theradras(self):
        """338 completes on the heroic Razorlash (1186), 339 on the heroic Celebras the Cursed (1188; the stock Purple
        end Lord Vyletongue 424 gives the link to 425, `lfg_override(272, last_encounter=425)`, so his heroic copy 1187
        ends nothing) and 340 on the heroic Theradras (1192); the five other heroic rows end nothing."""
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in HEROIC_ENCOUNTER_IDS},
                         {e: next((h for h, (_n, end) in FINDER.items() if end == e), 0) for e in HEROIC_ENCOUNTER_IDS})
        normal = {e: int(by_entry[e]["lastEncounterDungeon"]) for e in ENCOUNTERS}
        self.assertEqual(normal, {**{e: 0 for e in ENCOUNTERS}, **BUILD_LINKS})
        # the stock links the override moves: Vyletongue 424 held 272 before the build, 0 after the write run
        # (RB-109: passes in both write states)
        live = {e: int(self.credits[e]["lastEncounterDungeon"]) for e in STOCK_LINKS}
        self.assertIn(live, (STOCK_LINKS, {**STOCK_LINKS, 424: 0}))

    def test_the_heroic_entries_copy_the_normal_names_and_starts(self):
        rows = {r["ID"]: r for r in self.dsl["lfg_dungeons"]}
        stock = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename,
                                                      dbcfmt.LFGDUNGEONS)}
        starts = {int(r["dungeonId"]): r for r in self.dsl["lfg_dungeon_templates"]}
        live_starts = {int(k): r for k, r in self.lfg_inputs.positions.items()}
        for heroic_id, (normal_id, _end) in FINDER.items():
            with self.subTest(entry=heroic_id):
                row = rows[heroic_id]
                self.assertEqual(row["Name_Lang_enUS"], stock[normal_id]["Name_Lang_enUS"])
                self.assertEqual((row["TypeID"], row["Difficulty"], row["Group_Id"], row["MapID"], row["Flags"]),
                                 (5, 1, 12, MAP_ID, 3))
                self.assertEqual((row["MinLevel"], row["MaxLevel"]), (60, 62))
                self.assertIn(heroic_id, starts)  # each section has a start row to copy
                for column in ("position_x", "position_y", "position_z", "orientation"):
                    self.assertEqual(starts[heroic_id][column], live_starts[normal_id][column], column)
        self.assertEqual({26, 272, 273} & set(starts), set())  # the stock starts are not rewritten
        self.assertEqual({int(stock[e]["MapID"]) for e in FINDER_NORMAL_ENTRIES}, {MAP_ID})

    def test_the_creature_set(self):
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        self.assertEqual({e for e in mapping if e < 300000}, {e for e in ids if e < 300000})
        for skipped in SKIPPED:  # no heroic body: shared critters and the two friendly summons
            self.assertNotIn(skipped, mapping, skipped)
        for out in NO_HEROIC:
            self.assertNotIn(out, mapping)
        for boss in BOSSES:
            self.assertIn(boss, mapping)
        for khan in KHANS:
            self.assertIn(khan, mapping)
        for spirit in KHAN_SPIRITS:
            self.assertIn(spirit, mapping)
        declared_rows = {int(r["entry"]) for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for unit in (*KIT_ADDS, *GHOSTS):
            self.assertEqual(unit in mapping, unit in declared_rows, unit)
        for ghost in GHOSTS:
            if ghost in mapping:
                self.assertEqual(self.reports[ghost].solved.health, KHAN_HEALTH, ghost)
        self.assertNotIn(302107, mapping)  # D9H's Bound Spirit: a friendly gossip npc, one row for both difficulties
        block = IDS["creature_heroic"]
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        for normal, heroic in mapping.items():
            self.assertTrue(block["start"] <= heroic <= block["end"], (normal, heroic))
        self.assertEqual(len(set(mapping.values())), len(mapping))
        self.assertFalse(set(mapping.values()) & {h for n, h in locked.items() if n not in mapping})
        # the extraction's non-hostile creatures never get a body
        for entry in (c["entry"] for c in self.entry["creatures"] if c["role"] in ("npc", "critter", "trigger")):
            self.assertNotIn(entry, mapping, entry)

    def test_the_predicted_lock_lines(self):
        """The ids the first write run mints: normal-entry order from 310877 for the stock set, the kit units after
        them in entry order, each unit's creature_template naming its id in difficulty_entry_1. After the write run the
        lines are committed: the same numbers."""
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        fresh = {n: mapping[n] for n in ids if n in mapping}  # before the run: the prediction; after it: the lock
        stock = {n: h for n, h in fresh.items() if n < 300000}
        self.assertEqual(stock, {n: h for n, h in ids.items() if n < 300000})
        kit = sorted(e for e in fresh if e >= 300000)
        for rank, entry in enumerate(kit):  # consecutive after the stock set; a missing lower unit shifts down only
            self.assertEqual(fresh[entry], FIRST_HEROIC_ID + len(stock) + rank, entry)
            self.assertLessEqual(fresh[entry], ids[entry], entry)
        if {e for e in ids if e >= 300000} <= set(fresh):
            for entry in (e for e in ids if e >= 300000):
                self.assertEqual(fresh[entry], ids[entry], entry)
        # nothing of this map is committed before the write run: the run appends one line per template (or none after)
        self.assertIn(len(self.out.lock_appended), (0, len(fresh)))
        self.assertFalse([line for line in self.out.lock_appended if int(line.split()[0]) in SKIPPED])

    def _rows(self):
        return ({int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)},
                {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)})

    def test_bosses(self):
        rows, normal_rows = self._rows()
        edited = dungeon_heroic.with_declared_templates(self.live, self.dsl).creature_templates
        heroic_entry = self.entry["heroic_entries"]
        for boss, (_constant, health) in BOSSES.items():
            with self.subTest(boss=boss):
                report = self.reports[boss]
                self.assertEqual(report.role, "boss")
                self.assertEqual(report.solved.health, health)
                self.assertEqual(report.solved.tier_row, "boss")
                row, normal = rows[heroic_entry[boss]], edited.get(boss) or normal_rows[boss]
                self.assertEqual((row["minlevel"], row["maxlevel"], row["exp"]), (60, 60, 0))
                # the copy carries the edited normal row's immunity set, assist flags and detection range
                self.assertEqual(int(row["CreatureImmunitiesId"]), int(normal["CreatureImmunitiesId"]))
                self.assertEqual(int(row["flags_extra"]), int(normal["flags_extra"]) | 1)
                self.assertEqual(int(row["flags_extra"]) & 1, 1)  # INSTANCE_BIND
                self.assertEqual(float(row["detection_range"]), float(normal["detection_range"]))
                self.assertEqual((row["AIName"], row["ScriptName"]), ("", ""))  # the normal entry's script runs
                lootid = _source_table("_HEROIC_ID")[boss] if OWN_LOOT and boss in _own_loot_entries() else \
                    int(normal["lootid"])
                self.assertEqual(int(row["lootid"]), lootid)
                self.assertEqual(int(row["KillCredit1"]), 0)
                self.assertEqual(int(row["rank"]), int(normal["rank"]))
                self.assertNotIn(boss, normal_rows)  # a stock row: edited by creature_template_columns() only
        # every reworked boss keeps the kit's columns on heroic: its immunity set, both assist flags and detection
        # range 12 (S0's boss_columns)
        common = _load_common()
        for boss in BOSSES:
            row = rows[heroic_entry[boss]]
            self.assertEqual(int(row["flags_extra"]) & common.BOSS_FLAGS_EXTRA, common.BOSS_FLAGS_EXTRA, boss)
            self.assertEqual(float(row["detection_range"]), common.BOSS_DETECTION_RANGE, boss)
            self.assertEqual(int(row["CreatureImmunitiesId"]), common.IMMUNITY[boss], boss)
            if boss in BOSS_IMMUNITY:
                self.assertEqual(common.IMMUNITY[boss], BOSS_IMMUNITY[boss], boss)

    def test_meshlok_is_a_boss_body_on_heroic_with_his_spawn(self):
        """The 15% rare has no slot and no encounter row (a kill sets no bit), but his heroic copy is a boss body (S0's
        role and the kit's INSTANCE_BIND): 240,000 and the boss melee; his one spawn (guid 203506, spawnMask 1) gets
        the heroic bit."""
        self.assertIn(12237, self.entry["heroic_entries"])
        self.assertEqual(self.reports[12237].role, "boss")
        self.assertRegex("\n".join(self.out.notes), r"boss role without an encounter row: 12237 Meshlok")
        spawn = self.out_live_spawns["creature"][BOSS_SPAWN_GUIDS[12237]]
        self.assertEqual(spawn_state.spawn_entry(spawn), 12237)
        blocks = [b for b in self.out.spawn_blocks if "UPDATE `creature` " in b]
        guids = {int(g) for block in blocks for g in re.findall(r"\d+", block.split("`guid` IN (")[1])}
        self.assertTrue(BOSS_SPAWN_GUIDS[12237] in guids or spawn_state.spawn_mask(spawn) & 2)

    def test_the_boss_melee_is_decision_4b(self):
        for boss in BOSSES:
            solved = self.reports[boss].solved
            swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
            self.assertAlmostEqual(swing, BOSS_MELEE, delta=5, msg=boss)

    def test_the_heroic_rows_carry_no_script(self):
        """The heroic row never carries a ScriptName or AIName (the engine runs the NORMAL entry's script on heroic, and
        a script name on the heroic row would make it drop the difficulty link: `refusal_errors`)."""
        rows, _normal = self._rows()
        heroic_entry = self.entry["heroic_entries"]
        for entry in (*BOSSES, *STOCK_ADDS, *KHANS, *KHAN_SPIRITS):
            self.assertEqual((rows[heroic_entry[entry]]["AIName"], rows[heroic_entry[entry]]["ScriptName"]), ("", ""),
                             entry)

    def test_the_kit_adds_and_the_stock_adds(self):
        heroic_entry = self.entry["heroic_entries"]
        rows, _normal_rows = self._rows()
        cases = {**{e: (h, m) for e, (h, m, _f, _c) in KIT_ADDS.items()},
                 **{e: (h, m) for e, (h, m, _f, _c) in STOCK_ADDS.items()}}
        for entry, (health, melee) in cases.items():
            if entry not in heroic_entry:
                continue
            with self.subTest(entry=entry):
                report = self.reports[entry]
                self.assertEqual(report.solved.health, health)
                solved = report.solved
                swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
                row = rows[heroic_entry[entry]]
                self.assertEqual((row["minlevel"], row["maxlevel"]), (60, 60))
                self.assertEqual(int(row["flags_extra"]) & 1, 0)  # none binds: not a boss role
                if melee == NO_MELEE:
                    self.assertLess(swing, 2)  # a heroic copy that does not hit, as the normal row
                else:
                    self.assertAlmostEqual(swing, melee, delta=2)  # the normal share of the normal tank row
                predicted = _source_table("_HEROIC_ID")[entry]
                self.assertLessEqual(heroic_entry[entry], predicted)  # the run mints it, lower while units are missing

    def test_the_khans_are_level_60_elite_bodies_of_25000(self):
        heroic_entry = self.entry["heroic_entries"]
        rows, _normal = self._rows()
        for entry, (name, _level, melee) in KHANS.items():
            with self.subTest(khan=name):
                report = self.reports[entry]
                self.assertEqual((report.role, report.rank, report.solved.tier_row, report.solved.health),
                                 ("trash", 1, "elite", KHAN_HEALTH))
                swing = (report.solved.min_damage + report.solved.max_damage) / 2 * 2000 / report.solved.swing_ms
                self.assertAlmostEqual(swing, melee, delta=2)
                row = rows[heroic_entry[entry]]
                self.assertEqual((row["minlevel"], row["maxlevel"], row["exp"]), (60, 60, 0))
                self.assertEqual(int(row["flags_extra"]) & 1, 0)  # a Khan does not bind
                # the normal row gets the link the engine's InitEntry reads
                link = [r for r in self.dsl.get("creature_template_edits", [])
                        if int(r["entry"]) == entry and "difficulty_entry_1" in r]
                self.assertEqual({int(r["difficulty_entry_1"]) for r in link}, {heroic_entry[entry]})
        for spirit in KHAN_SPIRITS:
            with self.subTest(spirit=spirit):
                self.assertEqual(self.reports[spirit].solved.health, KHAN_HEALTH)  # born whole when it manifests

    def test_the_manifest_spirits_update_the_template_with_the_level(self):
        """The five spirits' SmartAI turns them into the Khans on the Manifest Spirit spellhit with the update-level
        flag set (action_param2 1), so the unit takes the heroic body's level 60 too. Read from the stock
        `smart_scripts` dump; the three inside ghosts are D9H's copies of the stock spirits 12239-12241 (stock rows 0,
        same action)."""
        rows = [r for r in self.live.smart_scripts
                if int(r.get("source_type") or 0) == 0 and int(r.get("action_type") or 0) == 36]
        by_spirit = {int(r["entryorguid"]): r for r in rows if int(r["entryorguid"]) in
                     (12239, 12240, 12241, 12242, 12243)}
        self.assertEqual({e: int(r["action_param1"]) for e, r in by_spirit.items()},
                         {12239: 13741, 12240: 13742, 12241: 13740, 12242: 13739, 12243: 13738})
        for entry, row in by_spirit.items():
            self.assertEqual(int(row["action_param2"]), 1, entry)

    def test_the_trash_takes_the_tier_as_it_is(self):
        rows, _normal = self._rows()
        heroic_entry = self.entry["heroic_entries"]
        tier = {0: ("normal", 15_000, 200), 1: ("elite", 46_250, 550), 2: ("rare", 92_500, 900),
                4: ("rare", 92_500, 900)}
        resized = {*BOSSES, *KIT_ADDS, *STOCK_ADDS, *KHANS, *KHAN_SPIRITS, *GHOSTS}
        trash = [e for e in heroic_entry if e not in resized]
        self.assertGreater(len(trash), 10)
        for entry in trash:
            with self.subTest(entry=entry):
                report = self.reports[entry]
                row_name, health, melee = tier[report.rank]
                self.assertEqual((report.role, report.solved.tier_row, report.solved.health),
                                 ("trash", row_name, health))
                swing = (report.solved.min_damage + report.solved.max_damage) / 2 * 2000 / report.solved.swing_ms
                self.assertAlmostEqual(swing, melee, delta=melee * 0.01)
                row = rows[heroic_entry[entry]]
                self.assertEqual((row["minlevel"], row["maxlevel"]), (60, 60))
                self.assertEqual(int(row["flags_extra"]) & 1, 0)  # no bind on trash

    def test_the_stock_normal_rows_only_gain_difficulty_entry_1(self):
        """The bosses' normal rows are edited by creature_template_columns() of the boss files, not here: this
        expansion adds only `difficulty_entry_1` (the engine link) to the stock rows."""
        mapping = self.entry["heroic_entries"]
        stock = {e: h for e, h in mapping.items() if e < 300000}
        edits = [r for r in self.dsl.get("creature_template_edits", [])
                 if int(r["entry"]) in stock and "difficulty_entry_1" in r]
        self.assertEqual({int(r["entry"]): int(r["difficulty_entry_1"]) for r in edits}, stock)

    def test_the_friendly_summons_get_no_heroic_entry(self):
        for entry in (12238, 13716):
            links = [r for r in self.dsl.get("creature_template_edits", [])
                     if int(r["entry"]) == entry and "difficulty_entry_1" in r]
            self.assertEqual(links, [], entry)
            self.assertNotIn(entry, self.entry["heroic_entries"])

    def test_the_smart_ai_widening_touches_no_script_the_rework_replaces(self):
        """The skeleton rev drops the SmartAI of the nine bosses; whatever is widened is SmartAI that stays."""
        replaced = set(BOSSES)
        blocks = [b for b in self.out.smart_blocks if "UPDATE `smart_scripts` " in b]
        widened = {int(g) for b in blocks for g in re.findall(r"`entryorguid` = (\d+)", b)}
        self.assertFalse(widened & replaced, sorted(widened & replaced))

    def test_every_spawn_goes_to_heroic_except_the_hidden_and_the_normal_only(self):
        """By guid, not by a note's count: a later hand spawn changes the counts, and after the write run there is
        nothing left to set. A spawnMask 0 spawn (a boss WP's rev retiring a stock spawn) stays hidden: `0 | 2` would
        make it heroic-only (lib/dungeon_heroic.py leaves a mask 0 spawn alone). The dryads are never in the UPDATE."""
        for table in ("creature", "gameobject"):
            events = self.live.event_guids.get(table, set())
            blocks = [b for b in self.out.spawn_blocks if f"UPDATE `{table}` " in b]
            guids = {int(g) for block in blocks for g in re.findall(r"\d+", block.split("`guid` IN (")[1])} \
                if blocks else set()
            for guid, row in self.out_live_spawns[table].items():
                if guid in events:
                    self.assertNotIn(guid, guids, (table, guid))
                    continue
                if spawn_state.spawn_mask(row) == 0:
                    self.assertNotIn(guid, guids, (table, guid))  # hidden stays hidden
                    continue
                if table == "creature" and spawn_state.spawn_entry(row) in NORMAL_ONLY:
                    self.assertNotIn(guid, guids, (table, guid))  # a dryad: the emitter never adds the bit
                    continue
                # set by these blocks or carrying the bit already (the hand spawns of the boss WPs' revs)
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT,
                                (table, guid))
        creatures = self.out_live_spawns["creature"]
        self.assertTrue(creatures, "no live creature spawn of map 349: the replay is empty")
        hidden = {g for g, r in creatures.items() if spawn_state.spawn_mask(r) == 0}
        self.assertGreaterEqual(len(hidden), 4)  # S0's four Diemetradons (13323) at Gizlock's new ledge
        self.assertRegex("\n".join(self.out.notes), r"\d+ hidden \(spawnMask 0\) spawn\(s\) left hidden")

    def test_the_named_boss_spawns_carry_the_heroic_bit(self):
        """The D reports' requests by guid: Noxxion 54445, Razorlash 54474, Vyletongue 54579, Meshlok 203506, Celebras
        55104 and his three guards 55107-55109, Rotgrip 89002, Landslide 89018, Gizlock 56538 and Theradras 55342 are
        spawnMask 1 live: the generated UPDATE reaches each, or the live mask has the bit already."""
        blocks = [b for b in self.out.spawn_blocks if "UPDATE `creature` " in b]
        guids = {int(g) for block in blocks for g in re.findall(r"\d+", block.split("`guid` IN (")[1])}
        creatures = self.out_live_spawns["creature"]
        for entry, guid in {**BOSS_SPAWN_GUIDS, **{g: g for g in CELEBRAS_GUARDS}}.items():
            with self.subTest(guid=guid):
                row = creatures[guid]
                self.assertNotEqual(spawn_state.spawn_mask(row), 0)  # never hidden
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & 2, guid)
        for guid in CELEBRAS_GUARDS:
            self.assertEqual(spawn_state.spawn_entry(creatures[guid]), 13743)

    def test_the_patch_z_rows_merge_beside_the_stock_rows(self):
        md_path = state.BASE_DBC_DIR / dbcfmt.MAPDIFFICULTY.dbc_filename
        base = dbcfile.read_dbc(md_path, dbcfmt.MAPDIFFICULTY)
        merged = {r["ID"]: r for r in base}
        merged.update(dungeon_checks.map_difficulty_client_rows(self.dsl["map_difficulties"]))
        packed = dbcfile.pack_client_dbc(dbcfmt.MAPDIFFICULTY, list(merged.values()), base)
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / dbcfmt.MAPDIFFICULTY.dbc_filename
            path.write_bytes(packed)
            back = dbcfile.read_dbc(path, dbcfmt.MAPDIFFICULTY)
        by_id = {r["ID"]: r for r in back}
        self.assertEqual((by_id[MAP_DIFFICULTY_ID]["MapID"], by_id[MAP_DIFFICULTY_ID]["Difficulty"],
                          by_id[MAP_DIFFICULTY_ID]["MaxPlayers"]), (MAP_ID, 1, 5))
        edited = {r["ID"] for r in self.dsl["map_difficulties"] if r["ID"] < 1000}
        self.assertEqual({k: v for k, v in by_id.items() if k < 1000 and k not in edited},
                         {r["ID"]: r for r in base if r["ID"] not in edited})
        order = [(r["MapID"], r["Difficulty"]) for r in back]
        self.assertEqual(order, sorted(order))
        self.assertEqual(sum(1 for r in back if r["MapID"] == MAP_ID and r["Difficulty"] == 1), 1)

        de_path = state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename
        base_de = dbcfile.read_dbc(de_path, dbcfmt.DUNGEONENCOUNTER)
        merged_de = {r["ID"]: r for r in base_de}
        merged_de.update(dungeon_heroic.client_encounter_rows(self.dsl["dungeon_encounters"]))
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / dbcfmt.DUNGEONENCOUNTER.dbc_filename
            path.write_bytes(dbcfile.pack_client_dbc(dbcfmt.DUNGEONENCOUNTER, list(merged_de.values()), base_de))
            back_de = dbcfile.read_dbc(path, dbcfmt.DUNGEONENCOUNTER)
        self.assertEqual(sorted(r["ID"] for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 1),
                         list(HEROIC_ENCOUNTER_IDS))
        normal = {r["ID"]: r for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 0}
        self.assertTrue(set(STOCK_ENCOUNTERS) <= set(normal))
        self.assertEqual({i: normal[i]["Bit"] for i in STOCK_ENCOUNTERS},
                         {i: ENCOUNTERS[i][2] for i in STOCK_ENCOUNTERS})
        self.assertEqual(normal[428]["OrderIndex"], 3500)  # the client's boss list: Rotgrip before Landslide


if __name__ == "__main__":
    unittest.main()
