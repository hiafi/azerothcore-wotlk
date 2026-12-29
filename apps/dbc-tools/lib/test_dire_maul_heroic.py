"""
Dire Maul's heroic declaration (Dire Maul build, WP-H): source/world/dungeons/dire_maul.py as generate.py loads it, the
three heroic Finder entries 329-331 of source/world/lfg_classic_heroic.py (with FD-DM's West credit move in
source/world/lfg_classic_sections.py) and the three conf lines (the content gate's `429:N,H`, BM's `MapLevels` pins
`429:60 429h:60`, DD's `Heroic.Maps` += 429).

Covered: the heroic() arguments (MapDifficulty 1013 with MaxPlayers 5, dungeon_access 135, DungeonEncounter 1140-1155,
spawn masks, no event spawns), the roles / skip / extra declarations, the boss overrides against the Logic headers'
heroic health (handoff 3.6 with the R1 B retune of STAGE-RT-REPORT), the heroic melee of decision 4 B, the boss columns
the heroic copy reads from the edited normal rows, the kit units' overrides following their `creature_template()`
declarations (a docstring or comment naming the entry does not count; the text scan agrees with the real npc package),
the predicted heroic ids (`_HEROIC_ID`), and the expansion against the live replay: no ERROR or WARNING beyond the two
named (the kit units' `difficulty_entry_1`, which INT reconciles, and the Doomguard's exp), the sixteen heroic
encounters paired with the stock rows in (OrderIndex, Bit, ID) order and their credits, the three Finder ends (the
heroic Alzzin 329, the heroic Immol'thar 330, the heroic King 331), the creature set and the predicted heroic_ids.lock
lines (310655 on), the bosses' INSTANCE_BIND, immunity, assist flags and detection range, the tier's trash, the spawn
masks (the 17 hidden hall spawns stay hidden), the client MapDifficulty.dbc / DungeonEncounter.dbc rows (the patch-Z
merge) and the Finder (three heroic entries, both factions).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_heroic.py
"""

from __future__ import annotations

import ast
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

import generate  # noqa: E402
from lib import dbcfile, dbcfmt, dungeon_checks, dungeon_encounters, dungeon_heroic, heroic_templates  # noqa: E402
from lib import lfg_dungeons, source, spawn_state, spell_tables, sqlcorpus, state  # noqa: E402
from lib.dsl import registry  # noqa: E402

DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "dire_maul.py"
LFG_HEROIC_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_heroic.py"
LFG_SECTIONS_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_sections.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "dire_maul"
LOGIC_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = LOGIC_DIR / "DireMaulRework.h"
CONTENT_GATE_DIST = REPO_ROOT / "modules" / "mod-content-gate" / "conf" / "content_gate.conf.dist"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

# The BM and DD modules are separate repositories with their own worktrees: the conf dists are read from the module
# directories of this checkout when they are present there (the shipped layout), else from the worktrees of the build
# (the build's own edit first: the shared checkout's modules hold the live heads).
_WORKTREES = Path("/home/plex/wow_server/worktrees")


def _first_existing(*paths: Path) -> Path | None:
    return next((p for p in paths if p.exists()), None)


BM_CONF_DIST = _first_existing(
    _WORKTREES / "boss-mechanics-dire-maul" / "conf" / "mod_boss_mechanics.conf.dist",
    REPO_ROOT / "modules" / "mod-boss-mechanics" / "conf" / "mod_boss_mechanics.conf.dist",
)
DD_CONF_DIST = _first_existing(
    _WORKTREES / "mod-dungeon-difficulties-dire-maul" / "conf" / "mod_dungeon_difficulties.conf.dist",
    REPO_ROOT / "modules" / "mod-dungeon-difficulties" / "conf" / "mod_dungeon_difficulties.conf.dist",
)

MAP_ID = 429
MAP_DIFFICULTY_ID, ACCESS_ID = 1013, 135
HEROIC_ENCOUNTER_IDS = tuple(range(1140, 1156))
# normal id -> (heroic id, OrderIndex, Bit, name, creature credit): the pairing is (OrderIndex, Bit, ID); the stock file
# has 343-350 and 361-368 (Tendris sits at OrderIndex 3500 bit 7 between Alzzin and Illyanna; Cho'Rush's 367 stays)
ENCOUNTERS = {
    343: (1140, 0, 0, "Zevrim Thornhoof", 11490),
    344: (1141, 1000, 1, "Hydrospawn", 13280),
    345: (1142, 2000, 2, "Lethtendris", 14327),
    346: (1143, 3000, 3, "Alzzin the Wildshaper", 11492),
    350: (1144, 3500, 7, "Tendris Warpwood", 11489),
    347: (1145, 4000, 4, "Illyanna Ravenoak", 11488),
    348: (1146, 5000, 5, "Magister Kalendris", 11487),
    349: (1147, 6000, 6, "Immol'thar", 11496),
    361: (1148, 7000, 8, "Prince Tortheldrin", 11486),
    362: (1149, 8000, 9, "Guard Mol'dar", 14326),
    363: (1150, 9000, 10, "Stomper Kreeg", 14322),
    364: (1151, 10000, 11, "Guard Fengus", 14321),
    365: (1152, 11000, 12, "Guard Slip'kik", 14323),
    366: (1153, 12000, 13, "Captain Kromcrush", 14325),
    367: (1154, 13000, 14, "Cho'Rush the Observer", 14324),
    368: (1155, 14000, 15, "King Gordok", 11501),
}
# the three Finder sections: heroic entry -> (normal entry, the heroic final encounter)
FINDER = {329: (34, 1143), 330: (36, 1147), 331: (38, 1155)}
FINDER_NORMAL_ENTRIES = (34, 36, 38)

# Heroic boss health: the Logic headers' heroic figure (handoff 3.6, R1 B retune applied). entry -> (header file, the
# `kName{ normal, heroic }` constant or None, heroic health). A boss with no health constant in a header (Hydrospawn,
# Kreeg: the DT file carries only the HealthModifier of the normal figure) takes the spec number (handoff 3.6).
BOSSES = {
    11490: ("ZevrimLogic.h", "kBossHealth", 250_000),
    13280: (None, None, 245_000),
    14327: ("LethtendrisLogic.h", "kHealth", 700_000),
    11492: ("AlzzinLogic.h", "kBossHealth", 400_000),
    11489: ("TendrisLogic.h", "kBossHealth", 300_000),
    11488: ("IllyannaLogic.h", "kHealth", 180_000),
    14308: ("IllyannaLogic.h", "kFerraHealth", 190_000),
    11487: ("KalendrisLogic.h", "kHealth", 380_000),
    11486: ("PrinceLogic.h", "kHealth", 460_000),
    11496: ("ImmoltharLogic.h", "kBossHealth", 340_000),
    14326: ("MoldarLogic.h", "kBossHealth", 150_000),
    14322: (None, None, 225_000),
    14321: ("FengusLogic.h", "kBossHealth", 290_000),
    14323: ("SlipkikLogic.h", "kBossHealth", 260_000),
    14325: ("KromcrushLogic.h", "kBossHealthHeroic", 225_000),
    11501: ("GordokLogic.h", "kKingHealth", 350_000),
    14324: ("GordokLogic.h", "kChoRushHealth", 65_000),
    14349: ("LethtendrisLogic.h", "kPimgibHealth", 8_000),
}
BOSS_ROLE_FROM_TRASH = (14308, 14349)  # the extraction's trash, a boss here (a boss's second half)
# the heroic bosses' melee: about 10% of the `429h:60` tank row (4,110) a 2.0 s swing (Uldaman decision 4 B)
BOSS_MELEE = 411
TIER_MELEE = {"normal": 200, "elite": 550, "rare": 900}
# stock adds the script resizes: entry -> (header file, constant, heroic health)
STOCK_ADDS = {
    14350: ("HydrospawnLogic.h", "kHydrolingHealth", 1_300),
    11460: ("AlzzinLogic.h", "kMinionHealth", 1_000),
}
# kit units with their own heroic body: entry -> (health, header file, constant or None); the melee follows
KIT_ADDS = {
    301630: (4_800, "ZevrimLogic.h", "kBindingsHealth"),
    301645: (14_000, "AlzzinLogic.h", "kNodeHealth"),
    301655: (5_000, "TendrisLogic.h", "kSaplingHealth"),
    301656: (45_000, "TendrisLogic.h", "kProtectorHealth"),
    301670: (380_000, "KalendrisLogic.h", "kHealth"),  # the Shade shares the Magister's pool
    301681: (5_000, "ImmoltharLogic.h", "kEyeHealth"),
    301730: (5_000, "GordokLogic.h", "kTotemHealth"),
}
NO_MELEE = (301630, 301645, 301655, 301681, 301730)  # DamageModifier 0 on the normal rows: a melee of 1
PROTECTOR = 301656
PROTECTOR_MELEE = 803  # the normal body's 725 on the normal tank row (3,710), scaled to the heroic one (4,110)
SHADE = 301670
# the units that never get a heroic body: helpers, stalkers, props and script copies of the kit (module docstring)
NO_HEROIC = (301620, 301621, 301631, 301635, 301636, 301646, 301647, 301650, 301651, 301652, 301653, 301657,
             301675, 301680, 301682, 301695, 301696, 301705, 301710, 301711, 301712, 301713, 301714, 301715, 301731,
             301732, 301735, 301736, 301737, 301738, 301739)
WEB_FLOW = 301640
SKIPPED = (6066, 14122, 14396)
# the 17 stock hall spawns the Kromcrush rev hides (spawnMask 0): they must stay hidden on heroic
HIDDEN_CREATURE_GUIDS = (247752, 247760, 247761, 247762, 247763, 247764, 248083, 248084, 248085, 248086, 248087,
                         248088, 248090, 248196, 248197, 248198, 248201)
EXTRA_TRASH = tuple(sorted(KIT_ADDS))
FIRST_HEROIC_ID = 310655
DOOMGUARD = 11859  # the stock summon: exp 2 on its normal row, the heroic copy is exp 0 (a boot-log WARNING only)


def _header_health(file: str, constant: str) -> tuple[int, ...]:
    """The numbers of `<constant>{ a, b[, c] }`, `<constant> = n` or the `return` of `<constant>(...)` in a header."""
    text = (LOGIC_DIR / file).read_text(encoding="utf-8")
    m = re.search(rf"\b{constant}\{{\s*(\d+),\s*(\d+)(?:,\s*(\d+))?\s*\}}", text)
    if m:
        return tuple(int(v) for v in m.groups() if v is not None)
    m = re.search(rf"\b{constant}\s*=\s*(\d+);", text)
    if m:
        return (int(m[1]),)
    m = re.search(rf"\b{constant}\([^)]*\)\s*\{{\s*return (.*?);", text, re.S)
    assert m, f"{file}: {constant}"
    return tuple(int(v) for v in re.findall(r"\d+", m[1]))


def _heroic_of(numbers: tuple[int, ...], constant: str) -> int:
    """The heroic figure of a constant's numbers: the (normal, heroic[, hard mode]) tuple's second, a `Heroic ? n`
    chain's middle one (kKingHealth: hard mode, heroic, normal), a `heroic ? 65000 : 40000` pair's first."""
    if constant == "kKingHealth":
        return numbers[1]
    if constant in ("kChoRushHealth", "kTotemHealth"):
        return numbers[0]
    if len(numbers) == 1:
        return numbers[0]
    return numbers[1]


def _load_common():
    """source/npcs/dire_maul/_common.py as a module (the dungeon files never import the npc packages)."""
    spec = importlib.util.spec_from_file_location("dm_common_for_heroic_test", KIT_DIR / "_common.py",
                                                  submodule_search_locations=[str(KIT_DIR)])
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _own_heroic_loot() -> bool:
    m = re.search(r"^_HEROIC_BOSS_OWN_LOOT\s*=\s*(True|False)\s*$", DUNGEON_FILE.read_text(encoding="utf-8"), re.M)
    return bool(m) and m.group(1) == "True"


def _own_loot_entries() -> tuple[int, ...]:
    m = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*(\(.*?\))\s*$", DUNGEON_FILE.read_text(encoding="utf-8"),
                  re.M | re.S)
    assert m, "_HEROIC_LOOTID"
    return tuple(ast.literal_eval(m[1]))


OWN_LOOT = _own_heroic_loot()


def _source_table(name: str) -> dict:
    """A module-level literal dict of dire_maul.py (`_HEROIC_ID`)."""
    text = DUNGEON_FILE.read_text(encoding="utf-8")
    found = re.search(rf"^{name} = (\{{.*?^\}}|\{{[^\n]*\}})", text, re.M | re.S)
    assert found, name
    return ast.literal_eval(found[1])


def _kit_declared() -> set[int]:
    """The entries source/npcs/dire_maul/*.py declares with creature_template(<entry>, ...) or a private helper taking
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
    return found & set(range(301620, 301750))  # spell helpers take a 6-digit id first too


def _entry(root: Path | None = None) -> tuple[dict, object]:
    reg = registry.load_class_package((root or TOOL_ROOT / "source") / "world" / "dungeons", ids_cfg=IDS)
    return {e["map_id"]: e for e in reg.dungeons}[MAP_ID], reg


def _fixture(root: Path, *, kit_text: dict[str, str] | None = None) -> Path:
    """A copy of the dungeon file beside a fake npc package (so `_KIT_NPCS` points into `root`)."""
    (root / "world" / "dungeons").mkdir(parents=True)
    (root / "npcs" / "dire_maul").mkdir(parents=True)
    (root / "world" / "dungeons" / "dire_maul.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
    for name, text in (kit_text or {}).items():
        (root / "npcs" / "dire_maul" / name).write_text(text)
    return root


def _overrides(heroic: dict) -> dict:
    return {entry: {k: (dict(v) if k == "columns" else v) for k, v in dict(pairs).items()}
            for entry, pairs in heroic["overrides"]}


def _conf_value(path: Path | None, key: str) -> str:
    assert path is not None, "the conf dist is in none of the build worktrees"
    m = re.search(rf'^{re.escape(key)}\s*=\s*"([^"]*)"', path.read_text(encoding="utf-8"), re.M)
    assert m, key
    return m[1]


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

    def test_the_heroic_row_is_a_five_player_row_not_flex(self):
        self.assertEqual(self.heroic["max_players"], 5)
        md = {r["ID"]: r for r in self.reg.map_difficulties}[MAP_DIFFICULTY_ID]
        self.assertEqual((md["MapID"], md["Difficulty"], md["RaidDuration"], md["MaxPlayers"]), (MAP_ID, 1, 86400, 5))
        self.assertEqual(md["Message_Lang_enUS"], "Heroic Difficulty requires you to be level 60.")
        self.assertEqual(md["Difficultystring"], "DUNGEON_DIFFICULTY_5PLAYER_HEROIC")
        access = {r["id"]: r for r in self.reg.dungeon_access}[ACCESS_ID]
        self.assertEqual((access["map_id"], access["difficulty"], access["min_level"]), (MAP_ID, 1, 60))
        # one row and one access row for all three sections (handoff 2.5): nothing else of the map
        self.assertEqual([r["ID"] for r in self.reg.map_difficulties if r["MapID"] == MAP_ID], [MAP_DIFFICULTY_ID])

    def test_spawns_go_to_heroic_and_only_the_quest_npcs_are_pinned_to_normal(self):
        self.assertTrue(self.heroic["spawn_mask"])
        self.assertFalse(self.heroic["event_spawns"])
        # the dungeon quest NPCs of stage Q60-B, one at each wing's entrance (lib/test_dungeon_quests_60.py)
        self.assertEqual(self.heroic["normal_only_creatures"], (302455, 302456, 302457))

    def test_no_stock_encounter_row_is_repointed(self):
        # the sixteen stock rows 343-350 and 361-368 keep their names, bits and credits (FD-DM's credit move is an
        # instance_encounters link, not a row)
        self.assertEqual([d for d in self.reg.encounter_declarations if 343 <= d["id"] <= 368], [])
        self.assertEqual([d for d in self.reg.encounter_declarations if d.get("map_id") == MAP_ID], [])

    def test_the_header_names_the_same_slots_and_finder_entries(self):
        text = HEADER.read_text(encoding="utf-8")
        normal = re.search(r"kEncounterNormal\{ \{\s*([\d, ]+) \} \}", text)
        bits = re.search(r"kSlotDbcBit\{ \{\s*([\d, ]+) \} \}", text)
        self.assertIsNotNone(normal)
        self.assertIsNotNone(bits)
        slot_normal = [int(x) for x in normal[1].split(",")]
        slot_bit = [int(x) for x in bits[1].split(",")]
        for normal_id, bit in zip(slot_normal, slot_bit):
            self.assertEqual(ENCOUNTERS[normal_id][2], bit, normal_id)
        self.assertEqual(sorted(slot_normal + [367]), sorted(ENCOUNTERS))
        sections = re.findall(r'\{ SECTION_\w+, "Dire Maul - \w+", (\d+), (\d+), ', text)
        self.assertEqual({int(h): int(n) for n, h in sections}, {h: n for h, (n, _end) in FINDER.items()})

    def test_roles_extras_and_skips(self):
        by_entry = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in BOSSES:
            self.assertEqual(by_entry[entry]["role"], "boss", entry)
        for entry in BOSS_ROLE_FROM_TRASH:
            self.assertEqual(by_entry[entry]["source"], "extracted", entry)  # the extraction lists them as trash
        self.assertEqual(self.entry["skip"], SKIPPED)
        for extra in EXTRA_TRASH:
            self.assertEqual(by_entry[extra]["source"], "extra", extra)
            self.assertEqual(by_entry[extra]["role"], "trash", extra)
            self.assertTrue(by_entry[extra]["summoned_by"], extra)  # a summon: no spawns, free text names who
            self.assertEqual(by_entry[extra]["spawns"], 0, extra)
        web = by_entry[WEB_FLOW]  # D3's hand-spawned stalker: a trigger, so the clean check sees it and no body
        self.assertEqual((web["role"], web["source"], web["spawns"]), ("trigger", "extra", 1))
        for not_declared in NO_HEROIC:
            self.assertNotIn(not_declared, by_entry)  # run on their normal entry

    def test_the_skipped_creatures_are_the_ones_nothing_summons_any_more(self):
        by_entry = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in SKIPPED:
            self.assertEqual(by_entry[entry]["spawns"], 0, entry)
            self.assertTrue(by_entry[entry]["summoned_by"], entry)  # the stale evidence of the generated block

    def test_the_boss_overrides_are_the_headers_heroic_health_and_decision_4b_melee(self):
        overrides = _overrides(self.heroic)
        loot = _own_loot_entries()
        for entry, (file, constant, expected) in BOSSES.items():
            with self.subTest(entry=entry):
                if file is not None:
                    self.assertEqual(_heroic_of(_header_health(file, constant), constant), expected)
                self.assertEqual(overrides[entry]["health"], expected)
                self.assertEqual(overrides[entry]["melee"], BOSS_MELEE)
                self.assertNotIn("tier", overrides[entry])
                if OWN_LOOT and entry in loot:
                    self.assertEqual(overrides[entry]["columns"], {"lootid": _source_table("_HEROIC_ID")[entry]})
                else:
                    self.assertNotIn("columns", overrides[entry])  # the normal row's columns come across by themselves

    def test_the_heroic_boss_melee_is_ten_percent_of_the_heroic_tank_reference(self):
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows")
        heroic_row = next(r for r in rows.split() if r.startswith("60h:")).split(":")
        self.assertEqual(round(int(heroic_row[2]) * 0.10), BOSS_MELEE)  # the tank column
        normal_row = next(r for r in rows.split() if r.startswith("60:")).split(":")
        self.assertEqual(round(725 * int(heroic_row[2]) / int(normal_row[2])), PROTECTOR_MELEE)

    def test_the_stock_adds_follow_the_headers(self):
        overrides = _overrides(self.heroic)
        for entry, (file, constant, health) in STOCK_ADDS.items():
            with self.subTest(entry=entry):
                self.assertEqual(_heroic_of(_header_health(file, constant), constant), health)
                self.assertEqual(overrides[entry], {"health": health})

    def test_the_kit_adds_follow_the_headers_once_declared(self):
        overrides = _overrides(self.heroic)
        for entry, (health, file, constant) in KIT_ADDS.items():
            with self.subTest(entry=entry):
                self.assertEqual(_heroic_of(_header_health(file, constant), constant), health)
                self.assertEqual(entry in overrides, entry in self.declared, entry)
                if entry in overrides:
                    melee = (1 if entry in NO_MELEE else PROTECTOR_MELEE if entry == PROTECTOR else BOSS_MELEE)
                    self.assertEqual(overrides[entry], {"health": health, "melee": melee}, entry)

    def test_the_predicted_ids_in_the_source_are_the_lock_mint_order(self):
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(ids), sorted(ids, key=ids.get))  # ids follow the entry order
        self.assertEqual(min(ids.values()), FIRST_HEROIC_ID)
        self.assertEqual(sorted(ids.values()), list(range(FIRST_HEROIC_ID, FIRST_HEROIC_ID + len(ids))))
        self.assertEqual(sorted(e for e in ids if e >= 300000), sorted(KIT_ADDS))
        self.assertTrue(set(BOSSES) <= set(ids))
        self.assertFalse(set(ids) & {*SKIPPED, WEB_FLOW, *NO_HEROIC})

    def test_the_text_scan_agrees_with_the_real_npc_package(self):
        """Whatever creature_template() rows the real package declares, the scan sees (a miss would leave a declared
        unit on the tier's body: R1-KIT M-4 of the Scarlet Monastery build)."""
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "world" / "dungeons").mkdir(parents=True)
            shutil.copytree(KIT_DIR, root / "npcs" / "dire_maul", ignore=shutil.ignore_patterns("__pycache__"))
            (root / "world" / "dungeons" / "dire_maul.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
            entry, _reg = _entry(root)
        overrides = _overrides(entry["heroic"])
        for unit in KIT_ADDS:
            self.assertEqual(unit in overrides, unit in self.declared, unit)
        self.assertEqual(self.declared & set(KIT_ADDS), set(KIT_ADDS), "a kit add is not declared by any npc file")

    def test_a_kit_override_appears_when_a_source_file_declares_the_template(self):
        cases = {
            "literal": ("g = creature_template(301630, 'Thorn Bindings', **{})\n", True),
            "constant": ("BINDINGS = 301630\ng = creature_template(BINDINGS, 'Thorn Bindings')\n", True),
            "constant with a comment": ("BINDINGS = 301630  # D1\ng = creature_template(BINDINGS, 'Thorn')\n", True),
            "helper": ("def _unit(entry, name):\n    return creature_template(entry, name)\n"
                       "g = _unit(301630, 'Thorn Bindings')\n", True),
            "docstring": ('"""creature_template(301630, ...) is named here and is not a declaration."""\n', False),
            "comment": ("# creature_template(301630, 'Thorn Bindings')\n", False),
            "columns edit": ("creature_template_columns(301630, x=1)\n", False),
            "other unit": ("w = creature_template(301631, 'Blood Pool')\n", False),
        }
        for label, (text, expected) in cases.items():
            with self.subTest(case=label), tempfile.TemporaryDirectory() as d:
                root = _fixture(Path(d), kit_text={"zevrim.py": text})
                entry, _reg = _entry(root)
                self.assertEqual(301630 in _overrides(entry["heroic"]), expected)

    def test_an_added_kit_unit_that_never_lands_gets_no_override(self):
        with tempfile.TemporaryDirectory() as d:
            root = _fixture(Path(d))  # an empty npc package: no kit unit declared at all
            entry, _reg = _entry(root)
        self.assertTrue(set(KIT_ADDS).isdisjoint(_overrides(entry["heroic"])))

    def test_the_boss_columns_are_the_normal_rows_the_kits_build_on(self):
        """The heroic copy reads the normal row after the run's creature_template_columns() edits: the immunity set,
        INSTANCE_BIND with both assist flags and detection range 12 are the kit's (_common.boss_columns), so a boss that
        stops carrying them would lose them on heroic too."""
        common = _load_common()
        self.assertEqual(common.BOSS_FLAGS_EXTRA, 0x00000001 | 0x02000000 | 0x04000000)
        self.assertEqual(common.BOSS_DETECTION_RANGE, 12.0)
        self.assertEqual(common.IMMUNITY_BOSS_STUN, 1972)

    def test_the_conf_dists(self):
        gate = CONTENT_GATE_DIST.read_text(encoding="utf-8")
        kalimdor = re.search(r'^ContentGate\.Open\.Instances\.Kalimdor\s*=\s*"([^"]*)"', gate, re.M)
        self.assertIsNotNone(kalimdor)
        self.assertIn("429:N,H", kalimdor[1].split())
        self.assertNotIn("429:N", kalimdor[1].split())  # the gate opens all three sections' heroic at once
        bm_levels = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.MapLevels").split()
        self.assertIn("429:60", bm_levels)  # every normal boss (levels 57 to 62) reads the level 60 row
        self.assertIn("429h:60", bm_levels)  # heroic and the three hard modes read the 60h row
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows").split()
        self.assertIn("60:3670:3710", rows)
        self.assertIn("60h:4120:4110", rows)
        dd = _conf_value(DD_CONF_DIST, "DungeonDifficulties.Heroic.Maps").split()
        self.assertIn("429", dd)
        self.assertTrue({"36", "209", "90", "70", "34"} <= set(dd))
        # both modules' text and the shipped value agree on the string that grew
        bm_text = BM_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(bm_text.count("34h:60 429:60 429h:60"), 2)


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
            # The npc package declares the build's units (source/npcs/dire_maul/) as they land
            kit = registry.load_class_package(
                KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
            )
            for key in ("creature_templates", "creature_template_models", "creature_template_edits"):
                cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
            # only Dire Maul's heroic is expanded here (the other dungeons have their own tests)
            cls.dsl["dungeons"] = [e if e["map_id"] == MAP_ID else dict(e, heroic=None) for e in cls.dsl["dungeons"]]
            cls.dsl["encounter_declarations"] = [d for d in cls.dsl["encounter_declarations"]
                                                 if 343 <= d["id"] <= 368]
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
            # generate.py's next step: the finder (source/world/lfg_classic_*.py) with only this map's entries; the
            # heroic file loads before the sections file (alphabetical), FD-DM's West credit move is in the latter
            heroic = registry.load_class_file(LFG_HEROIC_FILE, ids_cfg=IDS)
            sections = registry.load_class_file(LFG_SECTIONS_FILE, ids_cfg=IDS)
            cls.dsl["lfg_group_declarations"] = list(heroic.lfg_group_declarations)
            cls.dsl["lfg_dungeon_declarations"] = [
                d for d in heroic.lfg_dungeon_declarations
                if d["kind"] == "random" or d.get("normal") in FINDER_NORMAL_ENTRIES
            ] + [d for d in sections.lfg_dungeon_declarations if d["kind"] == "override" and d["id"] == 36]
            cls.lfg_inputs = lfg_dungeons.load_inputs(cls.index)
            cls.lfg_out = lfg_dungeons.expand(cls.dsl, lambda: cls.lfg_inputs)
        finally:
            sqlcorpus.deactivate()
        cls.entry = next(e for e in cls.dsl["dungeons"] if e["map_id"] == MAP_ID)
        cls.reports = {r.normal: r for r in cls.out.heroic_reports}
        cls.declared = _kit_declared()

    def _heroic_link_errors(self) -> list[str]:
        """The ERRORs that ask a declared kit unit to name its heroic entry in difficulty_entry_1
        (lib/dungeon_heroic.py: 'declares the full row - set difficulty_entry_1 there', or 'already has
        difficulty_entry_1 = <the predicted id>' while a lower unit has not landed yet). INT's reconcile sets them:
        `test_declared_kit_units_carry_their_heroic_entry` checks them, not this."""
        return [e for e in self.out.errors
                if "declares the full row - set difficulty_entry_1" in e
                or ("the normal row already has difficulty_entry_1 = " in e and re.search(r"creature 30\d{4} ->", e))]

    def test_it_is_clean(self):
        self.assertEqual((self.encounters.errors, self.encounters.warnings), ([], []))
        self.assertEqual([e for e in self.out.errors if e not in self._heroic_link_errors()], [])
        # the Doomguard (stock summon, exp 2 on its normal row): the heroic copy is exp 0, a boot-log line only
        self.assertEqual(len(self.out.warnings), 1, self.out.warnings)
        self.assertIn(f"creature {DOOMGUARD} ->", self.out.warnings[0])
        self.assertIn("exp 2 is above the heroic row's 0", self.out.warnings[0])
        self.assertEqual((self.lfg_out.errors, self.lfg_out.warnings), ([], []))

    def test_declared_kit_units_carry_their_heroic_entry(self):
        """A heroic-bodied kit unit names its heroic id in its own `creature_template()` row: the one of the predicted
        table once every lower-numbered unit is declared too (a missing lower unit shifts the later ones down). A row
        that names none yet is the run's own ERROR (filtered above), which INT's reconcile clears with the id from the
        report."""
        predicted = _source_table("_HEROIC_ID")
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        units = sorted(e for e in predicted if e >= 300000)
        for entry in units:
            if entry not in rows:
                continue
            with self.subTest(entry=entry):
                linked = int(rows[entry].get("difficulty_entry_1") or 0)
                if not linked:
                    continue  # the run's own ERROR (filtered above): INT names the id from the report
                if all(lower in rows for lower in units if lower < entry):
                    self.assertEqual(linked, predicted[entry])
                else:
                    self.assertLessEqual(linked, predicted[entry])
        if set(units) <= set(rows) and all(int(rows[e].get("difficulty_entry_1") or 0) for e in units):
            self.assertEqual(self._heroic_link_errors(), [])  # every unit landed and names its id: nothing left

    def test_sixteen_heroic_encounters_pair_with_the_stock_rows(self):
        rows = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 1}
        self.assertEqual(sorted(rows), list(HEROIC_ENCOUNTER_IDS))
        normal = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename,
                                                       dbcfmt.DUNGEONENCOUNTER) if r["MapID"] == MAP_ID}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))  # the sixteen stock rows, untouched
        self.assertEqual({r["ID"] for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 0}, set())
        for normal_id, (heroic_id, order, bit, name, _credit) in ENCOUNTERS.items():
            with self.subTest(encounter=normal_id):
                row, source_row = rows[heroic_id], normal[normal_id]
                self.assertEqual((row["MapID"], row["Difficulty"]), (MAP_ID, 1))
                self.assertEqual((row["Bit"], row["OrderIndex"], row["Name_Lang_enUS"]),
                                 (source_row["Bit"], source_row["OrderIndex"], source_row["Name_Lang_enUS"]))
                self.assertEqual((row["Bit"], row["OrderIndex"]), (bit, order))
                self.assertEqual(source_row["Name_Lang_enUS"], name)
        self.assertEqual([r["OrderIndex"] for _i, r in sorted(rows.items())],
                         sorted(r["OrderIndex"] for r in rows.values()))  # ids in OrderIndex order
        self.assertEqual(sorted(r["Bit"] for r in rows.values()), list(range(16)))

    def test_the_credits_are_the_normal_creatures(self):
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        for normal_id, (heroic_id, _order, _bit, _name, credit) in ENCOUNTERS.items():
            for entry in (normal_id, heroic_id):
                self.assertEqual((int(by_entry[entry]["creditType"]), int(by_entry[entry]["creditEntry"])),
                                 (0, credit), entry)  # a heroic body credits the NORMAL entry

    def test_each_section_ends_on_its_heroic_final_boss(self):
        """329 East completes on the heroic Alzzin, 330 West on the heroic Immol'thar (FD-DM moved the credit from
        the Prince), 331 North on the heroic King; no other heroic row ends a Finder entry, and the normal links
        are the deployed ones plus FD-DM's move."""
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in HEROIC_ENCOUNTER_IDS},
                         {e: next((h for h, (_n, end) in FINDER.items() if end == e), 0) for e in HEROIC_ENCOUNTER_IDS})
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in ENCOUNTERS},
                         {**{e: 0 for e in ENCOUNTERS}, 346: 34, 349: 36, 368: 38})
        # the deployed link FD-DM's move undoes: 36 live before the write run, 0 once W (which carries the move) is
        # on disk, since live_rows replays the pending revs
        self.assertIn(int(self.credits[361]["lastEncounterDungeon"]), (36, 0))
        self.assertEqual(int(by_entry[361]["lastEncounterDungeon"]), 0)

    def test_the_creature_set(self):
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        self.assertEqual({e for e in mapping if e < 300000}, {e for e in ids if e < 300000})
        for out in (*SKIPPED, WEB_FLOW, *NO_HEROIC):
            self.assertNotIn(out, mapping)
        for boss in BOSSES:
            self.assertIn(boss, mapping)  # Pimgib and Ferra too: the role `boss` keeps them in the set
        declared_rows = {int(r["entry"]) for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for unit in KIT_ADDS:
            self.assertEqual(unit in mapping, unit in declared_rows, unit)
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
        """The ids the first write run mints: normal-entry order from 310655 for the stock set, the kit units after
        them in entry order, each unit's creature_template naming its id in difficulty_entry_1."""
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        fresh = {n: h for n, h in mapping.items() if n not in locked}
        if set(fresh) != set(mapping):  # after the write run the lines are committed: the same numbers
            fresh = mapping
        stock = {n: h for n, h in fresh.items() if n < 300000}
        self.assertEqual(stock, {n: h for n, h in ids.items() if n < 300000})
        kit = sorted(e for e in fresh if e >= 300000)
        for rank, entry in enumerate(kit):  # consecutive after the stock set; a missing lower unit shifts down only
            self.assertEqual(fresh[entry], FIRST_HEROIC_ID + len(stock) + rank, entry)
            self.assertLessEqual(fresh[entry], ids[entry], entry)
        if {e for e in ids if e >= 300000} <= set(fresh):
            for entry in (e for e in ids if e >= 300000):
                self.assertEqual(fresh[entry], ids[entry], entry)
        # nothing of this map is committed yet: the run appends one line per template (or none, after the write run)
        self.assertIn(len(self.out.lock_appended), (0, len(mapping)))

    def test_bosses(self):
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        normal_rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        edited = dungeon_heroic.with_declared_templates(self.live, self.dsl).creature_templates
        heroic_entry = self.entry["heroic_entries"]
        for boss, (_file, _constant, health) in BOSSES.items():
            with self.subTest(boss=boss):
                report = self.reports[boss]
                self.assertEqual(report.role, "boss")
                self.assertEqual(report.solved.health, health)
                self.assertEqual(report.solved.tier_row, "boss")
                row, normal = rows[heroic_entry[boss]], edited[boss]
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
                self.assertNotIn(boss, normal_rows)  # a stock row: edited by creature_template_columns() only
        # the reworked bosses keep the kit's columns on heroic: the stun immunity set (the Prince, Cho'Rush, Ferra and
        # Pimgib keep or take their stock sets), both assist flags and detection range 12
        common = _load_common()
        for boss in (11490, 14326, 14322, 14325, 11501, 11489, 11486):
            row = rows[heroic_entry[boss]]
            self.assertEqual(int(row["flags_extra"]) & common.BOSS_FLAGS_EXTRA, common.BOSS_FLAGS_EXTRA, boss)
            self.assertEqual(float(row["detection_range"]), common.BOSS_DETECTION_RANGE, boss)
        self.assertEqual(int(rows[heroic_entry[14321]]["CreatureImmunitiesId"]), 1976)  # Fengus's set

    def test_the_boss_melee_is_decision_4b(self):
        for boss in BOSSES:
            solved = self.reports[boss].solved
            swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
            self.assertAlmostEqual(swing, BOSS_MELEE, delta=5, msg=boss)

    def test_the_stock_adds(self):
        for entry, (_file, _constant, health) in STOCK_ADDS.items():
            with self.subTest(entry=entry):
                report = self.reports[entry]
                self.assertEqual((report.role, report.solved.tier_row), ("trash", "normal"))
                self.assertEqual(report.solved.health, health)

    def test_the_kit_adds(self):
        heroic_entry = self.entry["heroic_entries"]
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        normal_rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for entry, (health, _file, _constant) in KIT_ADDS.items():
            if entry not in heroic_entry:
                continue
            with self.subTest(entry=entry):
                report = self.reports[entry]
                self.assertEqual(report.solved.health, health)
                solved = report.solved
                swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
                expected = 1 if entry in NO_MELEE else PROTECTOR_MELEE if entry == PROTECTOR else BOSS_MELEE
                self.assertAlmostEqual(swing, expected, delta=max(1.0, expected * 0.01), msg=entry)
                self.assertEqual((rows[heroic_entry[entry]]["minlevel"], rows[heroic_entry[entry]]["maxlevel"]),
                                 (60, 60))
                self.assertEqual(int(rows[heroic_entry[entry]]["flags_extra"]) & 1, 0)  # none binds: not a boss role
                if entry in NO_MELEE:
                    self.assertEqual(float(normal_rows[entry]["DamageModifier"]), 0.0, entry)  # nothing by data
                    self.assertLess(float(rows[heroic_entry[entry]]["DamageModifier"]), 0.01)
                predicted = _source_table("_HEROIC_ID")[entry]
                self.assertLessEqual(heroic_entry[entry], predicted)  # the run mints it, lower while units are missing
        if SHADE in heroic_entry:  # the Shade shares the Magister's pool: the same figure
            self.assertEqual(self.reports[SHADE].solved.health, self.reports[11487].solved.health)

    def test_the_trash_takes_the_tier_as_it_is(self):
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        heroic_entry = self.entry["heroic_entries"]
        tier = {0: ("normal", 15_000, 200), 1: ("elite", 46_250, 550), 2: ("rare", 92_500, 900),
                4: ("rare", 92_500, 900)}
        resized = {*BOSSES, *STOCK_ADDS, *KIT_ADDS}
        trash = [e for e in heroic_entry if e not in resized]
        self.assertGreater(len(trash), 40)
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
        for skipped in SKIPPED:
            self.assertNotIn(skipped, self.reports)

    def test_the_stock_normal_rows_only_gain_difficulty_entry_1(self):
        """The bosses' normal rows are edited by creature_template_columns() of the boss files, not here: this
        expansion adds only `difficulty_entry_1` (the engine link) to the stock rows."""
        mapping = self.entry["heroic_entries"]
        stock = {e: h for e, h in mapping.items() if e < 300000}
        edits = [r for r in self.dsl.get("creature_template_edits", [])
                 if int(r["entry"]) in stock and "difficulty_entry_1" in r]
        self.assertEqual({int(r["entry"]): int(r["difficulty_entry_1"]) for r in edits}, stock)

    def test_the_smart_ai_widening_touches_no_script_the_rework_replaces(self):
        """The boss revs drop the SmartAI of the bosses (and Hydroling, Geyser, Ferra, Cho'Rush) the rework scripts;
        whatever is widened is SmartAI that stays."""
        replaced = {*BOSSES, 14122, 14350}
        blocks = [b for b in self.out.smart_blocks if "UPDATE `smart_scripts` " in b]
        widened = {int(g) for b in blocks for g in re.findall(r"`entryorguid` = (\d+)", b)}
        self.assertFalse(widened & replaced, sorted(widened & replaced))

    def test_every_spawn_goes_to_heroic_except_the_event_and_the_hidden_hall(self):
        """By guid, not by a note's count: a later hand spawn changes the counts, and after the write run there is
        nothing left to set. The 17 stock hall spawns the Kromcrush rev hides (spawnMask 0) stay hidden: `0 | 2`
        would make them heroic-only (lib/dungeon_heroic.py leaves a mask 0 spawn alone)."""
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
                if table == "creature" and spawn_state.spawn_entry(row) in (302455, 302456, 302457):
                    self.assertNotIn(guid, guids, (table, guid))  # the quest NPCs stay normal only
                    self.assertEqual(spawn_state.spawn_mask(row), 1, (table, guid))
                    continue
                # set by these blocks or carrying the bit already (the hand spawns of the boss WPs' revs)
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT,
                                (table, guid))
        self.assertTrue(self.out_live_spawns["creature"], "no live creature spawn of map 429: the replay is empty")
        hidden = {g for g, r in self.out_live_spawns["creature"].items() if spawn_state.spawn_mask(r) == 0}
        self.assertEqual(hidden, set(HIDDEN_CREATURE_GUIDS))
        self.assertIn("17 hidden (spawnMask 0) spawn(s) left hidden", "\n".join(self.out.notes))

    def test_the_hand_spawns_of_the_boss_revs_stand_on_heroic_too(self):
        """D3's Web (gameobject 301499) and Flow stalker 301640: spawnMask 1 in the rev, set by the run."""
        for table, entry in (("gameobject", 301499), ("creature", WEB_FLOW)):
            mine = [(g, r) for g, r in self.out_live_spawns[table].items() if spawn_state.spawn_entry(r) == entry]
            self.assertEqual(len(mine), 1, (table, entry))
            blocks = [b for b in self.out.spawn_blocks if f"UPDATE `{table}` " in b]
            guid = mine[0][0]
            self.assertTrue(any(str(guid) in re.findall(r"\d+", b.split("`guid` IN (")[1]) for b in blocks)
                            or spawn_state.spawn_mask(mine[0][1]) & dungeon_heroic.HEROIC_SPAWN_BIT, (table, entry))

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
        self.assertEqual(len(back_de), len(base_de) + 16)
        self.assertEqual(sorted(r["ID"] for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 1),
                         list(HEROIC_ENCOUNTER_IDS))
        normal = {r["ID"]: r for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 0}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))
        self.assertEqual({i: normal[i]["Bit"] for i in normal}, {i: ENCOUNTERS[i][2] for i in ENCOUNTERS})

    # --- the Finder -------------------------------------------------------------------------------------------

    def _rows(self):
        return {r["ID"]: r for r in self.dsl["lfg_dungeons"]}

    def _stock(self):
        return {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename,
                                                     dbcfmt.LFGDUNGEONS)}

    def test_the_three_heroic_entries(self):
        rows, stock = self._rows(), self._stock()
        for heroic_id, (normal_id, _end) in FINDER.items():
            with self.subTest(entry=heroic_id):
                row = rows[heroic_id]
                self.assertEqual(row["Name_Lang_enUS"], stock[normal_id]["Name_Lang_enUS"])
                self.assertEqual((row["TypeID"], row["Difficulty"], row["Group_Id"], row["MapID"], row["Flags"]),
                                 (5, 1, 12, MAP_ID, 3))
                self.assertEqual((row["MinLevel"], row["MaxLevel"]), (60, 62))
                self.assertEqual(row["TextureFilename"], stock[normal_id]["TextureFilename"])
                self.assertEqual(int(row["Faction"]), int(stock[normal_id]["Faction"]))
                self.assertEqual(int(row["Faction"]), -1)  # both factions, as the stock rows
        # no normal row is rewritten: 34, 36, 38 keep their stock rows (the West credit move is a link only)
        self.assertTrue({34, 36, 38}.isdisjoint(self._rows()), "a normal Finder row of map 429 was rewritten")

    def test_the_heroic_entries_copy_the_normal_entries_start_points(self):
        templates = {int(r["dungeonId"]): r for r in self.dsl["lfg_dungeon_templates"]}
        own = ("id", "dungeonId", "name", lfg_dungeons.DERIVED)
        for heroic_id, (normal_id, _end) in FINDER.items():
            with self.subTest(entry=heroic_id):
                self.assertIn(normal_id, self.lfg_inputs.positions)  # 34, 36 and 38 have their own start
                normal = self.lfg_inputs.positions[normal_id]
                copy = templates[heroic_id]
                for column in spell_tables.LFG_DUNGEON_TEMPLATE_COLUMNS:
                    if column not in own:
                        self.assertEqual(copy[column], normal[column], column)

    def test_the_client_lfg_file_gains_the_new_rows_and_random_classic_heroic_draws_them(self):
        base = dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename, dbcfmt.LFGDUNGEONS)
        merged = {r["ID"]: r for r in base}
        merged.update(lfg_dungeons.client_dungeon_rows(self.dsl["lfg_dungeons"]))
        new = set(merged) - {r["ID"] for r in base}
        self.assertTrue(set(FINDER) <= new)
        pool = {i for i, r in merged.items() if r["Group_Id"] == 12 and r["TypeID"] == 5}
        self.assertTrue(set(FINDER) <= pool)


if __name__ == "__main__":
    unittest.main()
