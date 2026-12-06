"""
Uldaman's heroic declaration (Uldaman build, WP-H): source/world/dungeons/uldaman.py as generate.py loads it, the two
new Finder sections 323 and 324 and the re-ended stock entry 22 of source/world/lfg_classic_sections.py, the heroic
entries 325-327 of source/world/lfg_classic_heroic.py, and the three conf lines (the content gate's `70:N,H`, BM's
`MapLevels` pin `70h:60`, DD's `Heroic.Maps` += 70).

Covered: the heroic() arguments (MapDifficulty 1010 with MaxPlayers 5, dungeon_access 132, DungeonEncounter 1116-1124,
spawn masks, no event spawns, the quest NPC normal-only), the two declared encounters (1114 the Obsidian Sentinel by
kill, 1115 the Stone Keepers by the credit spell 215030), the roles / skip / extra declarations, the boss overrides
against the build spec's numbers (handoff 3.6, pinned to the header's `Health` table) with the stun immunity set,
flags_extra and detection range pinned to the normal rows' `boss_columns()`, the unscaled adds, the kit units'
overrides following their `creature_template()` declarations (a docstring or comment naming the entry does not count;
the text scan agrees with the real npc package), the predicted heroic ids (`_HEROIC_ID` and `_common.py`'s
`HEROIC_PREDICTED`), and the expansion against the live replay: no ERROR or WARNING (bar the ones that only the second
half's boss WPs clear: a kit unit's `difficulty_entry_1` and the credit spell's declaration), the nine heroic
encounters paired with the nine normal rows in OrderIndex order and their credits, the Finder (22 ends at 549, 323 at
553, 324 at 554, the heroic 325 / 326 / 327 complete on 1118 / 1122 / 1124), the creature set and the predicted
heroic_ids.lock lines (310585 on, normal-entry order, the table the boss WPs read), the bosses' INSTANCE_BIND,
immunity, assist flags and detection range, the tier's trash and melee, the spawn masks, the hard mode and the Conduit
(no template: script health and a heroic-only normal row), and the client MapDifficulty.dbc / DungeonEncounter.dbc /
LFGDungeons.dbc rows (the patch-Z merge).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_heroic.py
"""

from __future__ import annotations

import ast
import importlib.util
import math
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

ULD_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "uldaman.py"
LFG_HEROIC_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_heroic.py"
LFG_SECTIONS_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_sections.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "uldaman"
COMMON_FILE = KIT_DIR / "_common.py"
HEADER = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Uldaman" / "UldamanRework.h"
CONTENT_GATE_DIST = REPO_ROOT / "modules" / "mod-content-gate" / "conf" / "content_gate.conf.dist"
WORKTREES = REPO_ROOT.parent
BM_CONF_DIST = WORKTREES / "boss-mechanics-uldaman" / "conf" / "mod_boss_mechanics.conf.dist"
DD_CONF_DIST = WORKTREES / "mod-dungeon-difficulties-uldaman" / "conf" / "mod_dungeon_difficulties.conf.dist"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

MAP_ID = 70

# The nine encounters in OrderIndex order and the heroic copies in (OrderIndex, Bit, ID) order of the declared normal
# rows: normal id -> (heroic id, OrderIndex, Bit, name, credit (type, entry)). 547-549 and 551-554 are stock (names and
# credits from the live rows); 1114 and 1115 are new.
CREDIT_SPELL = 215030
ENCOUNTERS = {
    547: (1116, 0, 0, "Revelosh", (0, 6910)),
    548: (1117, 1000, 1, "The Lost Dwarves", (0, 6906)),
    549: (1118, 2000, 2, "Ironaya", (0, 7228)),
    1114: (1119, 3000, 3, "Obsidian Sentinel", (0, 7023)),
    551: (1120, 4000, 4, "Ancient Stone Keeper", (0, 7206)),
    552: (1121, 5000, 5, "Galgann Firehammer", (0, 7291)),
    553: (1122, 6000, 6, "Grimlok", (0, 4854)),
    1115: (1123, 6500, 8, "The Stone Keepers", (1, CREDIT_SPELL)),
    554: (1124, 7000, 7, "Archaedas", (0, 2748)),
}
HEROIC_ENCOUNTER_IDS = tuple(range(1116, 1125))
DECLARED_ENCOUNTERS = (1114, 1115)
# The Finder: stock 22 ends at Ironaya (549), the new 323 at Grimlok (553) and the new 324 at Archaedas (554); the
# heroic entries 325 / 326 / 327 follow the links to the heroic copies.
FINDER_22, FINDER_323, FINDER_324 = 22, 323, 324
FINDER_HEROIC = {22: 325, 323: 326, 324: 327}
FINDER_LINKS = {549: FINDER_22, 553: FINDER_323, 554: FINDER_324}
HEROIC_LINKS = {1118: 325, 1122: 326, 1124: 327}
SECTION_STARTS = {323: (-214.02, 383.61, -38.77, 0.5), 324: (50.04, 247.25, -26.52, 0.20)}
SECTION_START_22 = (-226.8, 49.09, -46.03, 1.39)

# Heroic boss health: the header's `Health` table, heroic column (x4/3 of the spec). entry -> (header name, class base
# basehp0 at level 60: warrior 3,052, paladin 2,442; the engine's health is ceil(base x HealthModifier))
BOSSES = {
    6910: ("kRevelosh", 2_442), 6906: ("kLostDwarvesPool", 3_052), 6907: ("kLostDwarvesPool", 3_052),
    6908: ("kLostDwarvesPool", 3_052), 7228: ("kIronaya", 3_052), 7023: ("kObsidianSentinel", 3_052),
    7206: ("kAncientStoneKeeper", 3_052), 7291: ("kGalgann", 2_442), 4854: ("kGrimlok", 2_442),
    4857: ("kStoneKeeper", 3_052), 2748: ("kArchaedas", 3_052),
}
TIER_MELEE = 2_500
# HANDOFF s10 second-half decision 4 B: every boss and boss-role body swings about 10% of the tank reference (70h:60
# tank row 4,110) a 2.0 s swing, not the tier's 2,500.
TANK_REFERENCE_60H = 4_110
BOSS_MELEE = 411
# The units with their own heroic numbers (handoff 3.6 "Unscaled"): the stock Obsidian Shard and the kit adds. The
# kit adds get an override once a source file declares the template.
OBSIDIAN_SHARD = 7209
KIT_HEADER = {301225: "kReforgingShard", 301240: "kTotem", 301241: "kTotem", 301242: "kTotem", 301243: "kTotem",
              301244: "kGrimloksBasilisk"}
KIT_HEALTH = {301225: 12_500, 301240: 12_500, 301241: 12_500, 301242: 12_500, 301243: 12_500, 301244: 183_333}
# the kit units that get a heroic template (the extra= creatures bar the quest NPC), in entry order
KIT_EXTRA = (301225, 301240, 301241, 301242, 301243, 301244)
BASILISK = 301244
NORMAL_ONLY = 301290
# the Lava Spout Totem (310504 from Zul'Farrak), the Tremor Totem (retired with Grimlok's stock cast 8143) and
# Archaedas's four walker entries (D9: never attackable or selectable; a heroic copy could change that)
SKIPPED = (5913, 6017, 7076, 7077, 7309, 10120)
NPC_ENTRIES = (6912, 7172, 11073)
TRIGGER_ENTRIES = (7226, 15384)
# every unit that runs on its normal entry: no heroic template (the F-1 queue's helpers, the heroic-only Conduit)
NO_HEROIC = (301205, 301210, 301211, 301220, 301221, 301226, 301230, 301235, 301236, 301245, 301250, 301251, 301255,
             301256)
HEADER_NAMES = ({name for name, _base in BOSSES.values()} | set(KIT_HEADER.values())
                | {"kShieldOfTheMakers", "kGraniteShell", "kObsidianShard"})

# The predicted heroic ids: the write run mints in normal-entry order from 310585: the stock set (36 lines: the
# extraction's 47 creatures bar Lore Keeper, the Remains of a Paladin, Annora, the two triggers and the six skips; Eric
# and Olaf stay, promoted to boss) and the declared kit units after it, in entry order.
FIRST_HEROIC_ID = 310585
STOCK_SET_COUNT = 36
HEROIC_LOOT_BOSSES = (6910, 6906, 7228, 7023, 7206, 7291, 4854, 2748)
# stock trash ranks and the tier's heroic rows (health, melee per 2.0 s swing)
TIER_BY_RANK = {0: ("normal", 15_000, 200), 1: ("elite", 46_250, 550), 2: ("rare", 92_500, 900),
                4: ("rare", 92_500, 900)}
D8_FILE = KIT_DIR / "stone_keepers.py"


def _load_common():
    """source/npcs/uldaman/_common.py as a module (the dungeon files never import the npc packages)."""
    spec = importlib.util.spec_from_file_location("uld_common_for_heroic_test", COMMON_FILE)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _own_heroic_loot() -> bool:
    """uldaman.py's `_HEROIC_BOSS_OWN_LOOT` (turned on by the loot WP when it declares the heroic groups)."""
    m = re.search(r"^_HEROIC_BOSS_OWN_LOOT\s*=\s*(True|False)\s*$", ULD_FILE.read_text(encoding="utf-8"), re.M)
    return bool(m) and m.group(1) == "True"


OWN_LOOT = _own_heroic_loot()


def _d8_declares_credit_spell() -> bool:
    """D8's stone_keepers.py names the credit spell (a spell declaration, outside docstrings and comments)."""
    if not D8_FILE.exists():
        return False
    docstring = re.compile(r'"""(?:.|\n)*?"""|\'\'\'(?:.|\n)*?\'\'\'')
    text = docstring.sub("", D8_FILE.read_text(encoding="utf-8"))
    text = "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("#"))
    return re.search(rf"\b{CREDIT_SPELL}\b", text) is not None


def _source_table(name: str) -> dict:
    """A module-level literal dict of uldaman.py (`_HEROIC_ID`)."""
    text = ULD_FILE.read_text(encoding="utf-8")
    found = re.search(rf"^{name} = (\{{.*?^\}}|\{{[^\n]*\}})", text, re.M | re.S)
    assert found, name
    return ast.literal_eval(found[1])


def _kit_declared() -> set[int]:
    """The entries source/npcs/uldaman/*.py declares with creature_template(<entry>, ...) or a private helper taking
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
    return found & set(range(301205, 301300))  # spell helpers take a 6-digit id first too


def _uld_entry(root: Path | None = None) -> tuple[dict, object]:
    reg = registry.load_class_package((root or TOOL_ROOT / "source") / "world" / "dungeons", ids_cfg=IDS)
    return {e["map_id"]: e for e in reg.dungeons}[MAP_ID], reg


def _fixture(root: Path, *, kit_text: dict[str, str] | None = None) -> Path:
    """A copy of the dungeon file beside a fake npc package (so `_KIT_NPCS` points into `root`)."""
    (root / "world" / "dungeons").mkdir(parents=True)
    (root / "npcs" / "uldaman").mkdir(parents=True)
    (root / "world" / "dungeons" / "uldaman.py").write_text(ULD_FILE.read_text())
    for name, text in (kit_text or {}).items():
        (root / "npcs" / "uldaman" / name).write_text(text)
    return root


def _header_health() -> dict[str, tuple[int, int]]:
    """Each `NH<std::uint32_t> constexpr kName{ normal, heroic };` of the header's Health namespace."""
    text = HEADER.read_text(encoding="utf-8")
    block = re.search(r"namespace Health\b(.*?)\n    \}", text, re.S)
    assert block, "namespace Health"
    return {m[1]: (int(m[2]), int(m[3]))
            for m in re.finditer(r"NH<std::uint32_t> constexpr (k\w+)\{\s*(\d+),\s*(\d+)\s*\}", block[1])}


def _header_constant(name: str) -> int:
    m = re.search(rf"std::uint32_t constexpr {name}\s*=\s*(\d+);", HEADER.read_text(encoding="utf-8"))
    assert m, name
    return int(m[1])


def _header_reference(name: str) -> tuple[int, int]:
    m = re.search(rf"ReferenceRow constexpr {name}\{{\s*(\d+),\s*(\d+)\s*\}};", HEADER.read_text(encoding="utf-8"))
    assert m, name
    return int(m[1]), int(m[2])


def _swing(solved) -> float:
    """The average melee hit at a 2.0 s swing (the tier's unit)."""
    return (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms


class DeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # taken right before the declaration loads: a boss WP may land its files at any time (the other WPs run in
        # this worktree), and both must see the same set
        cls.declared = _kit_declared()
        cls.entry, cls.reg = _uld_entry()
        cls.heroic = cls.entry["heroic"]

    def test_the_ids_are_the_next_of_their_blocks_after_gnomeregan(self):
        self.assertEqual((self.heroic["map_difficulty_id"], self.heroic["access_id"]), (1010, 132))
        self.assertEqual(self.heroic["encounter_ids"], HEROIC_ENCOUNTER_IDS)
        self.assertEqual(self.heroic["min_level"], 60)

    def test_the_heroic_row_is_a_five_player_row_not_flex(self):
        self.assertEqual(self.heroic["max_players"], 5)
        md = {r["ID"]: r for r in self.reg.map_difficulties}[1010]
        self.assertEqual((md["MapID"], md["Difficulty"], md["RaidDuration"], md["MaxPlayers"]), (MAP_ID, 1, 86400, 5))
        self.assertEqual(md["Message_Lang_enUS"], "Heroic Difficulty requires you to be level 60.")
        self.assertEqual(md["Difficultystring"], "DUNGEON_DIFFICULTY_5PLAYER_HEROIC")
        access = {r["id"]: r for r in self.reg.dungeon_access}[132]
        self.assertEqual((access["map_id"], access["difficulty"], access["min_level"]), (MAP_ID, 1, 60))

    def test_spawns_go_to_heroic_and_only_the_quest_npc_stays_normal_only(self):
        self.assertTrue(self.heroic["spawn_mask"])
        self.assertFalse(self.heroic["event_spawns"])
        self.assertEqual(self.heroic["normal_only_creatures"], (NORMAL_ONLY,))

    def test_two_encounters_are_declared_between_the_stock_rows(self):
        decls = {d["id"]: d for d in self.reg.encounter_declarations if d.get("map_id") == MAP_ID}
        self.assertEqual(sorted(decls), sorted(DECLARED_ENCOUNTERS))
        # the Sentinel: bit 3 and OrderIndex 3000 (both free on map 70), a kill credit
        self.assertEqual(
            {k: decls[1114][k] for k in ("kind", "map_id", "difficulty", "order_index", "bit", "name", "credit")},
            {"kind": "new", "map_id": MAP_ID, "difficulty": 0, "order_index": 3000, "bit": 3,
             "name": "Obsidian Sentinel", "credit": (0, 7023)})
        # the Keepers: bit 8, OrderIndex 6500 between Grimlok 6000 and Archaedas 7000, credited by the spell (the four
        # share entry 4857: a kill credit would land at the first death)
        self.assertEqual(
            {k: decls[1115][k] for k in ("kind", "map_id", "difficulty", "order_index", "bit", "name", "credit")},
            {"kind": "new", "map_id": MAP_ID, "difficulty": 0, "order_index": 6500, "bit": 8,
             "name": "The Stone Keepers", "credit": (1, CREDIT_SPELL)})
        self.assertEqual({decls[i]["last_encounter"] for i in decls}, {0})

    def test_roles_extras_and_skips(self):
        by_entry = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in (*BOSSES, BASILISK):
            self.assertEqual(by_entry[entry]["role"], "boss", entry)
        self.assertEqual(self.entry["skip"], SKIPPED)
        for entry in NPC_ENTRIES:
            self.assertEqual(by_entry[entry]["role"], "npc", entry)
        for entry in TRIGGER_ENTRIES:
            self.assertEqual(by_entry[entry]["role"], "trigger", entry)
        for extra in KIT_EXTRA:
            self.assertEqual(by_entry[extra]["source"], "extra", extra)
            self.assertEqual(by_entry[extra]["role"], "boss" if extra == BASILISK else "trash", extra)
        for extra in set(KIT_EXTRA) - {BASILISK}:
            self.assertTrue(by_entry[extra]["summoned_by"], extra)  # a summon: no spawns, free text names who
            self.assertEqual(by_entry[extra]["spawns"], 0, extra)
        # Grimlok's basilisk stands on guid 27529 (D7's rev changes its entry, spawnMask 3)
        self.assertEqual(by_entry[BASILISK]["spawns"], 1)
        # the quests WP's quest NPC and End NPC: an extra npc line, normal only (normal_only_creatures)
        self.assertEqual((by_entry[NORMAL_ONLY]["role"], by_entry[NORMAL_ONLY]["source"]), ("npc", "extra"))
        # the helpers and the Conduit run on their normal entry: not listed, no template
        for helper in NO_HEROIC:
            self.assertNotIn(helper, by_entry, helper)
        # the Lost Dwarves' Eric and Olaf, the Sentinel and the Keeper are listed by the extraction as npc / trash
        generated = {c["entry"]: c for c in self.entry["creatures"] if c["source"] == "extracted"}
        self.assertEqual({e: generated[e]["spawns"] for e in (6906, 6907, 6908, 7023, 4857)},
                         {6906: 1, 6907: 1, 6908: 1, 7023: 1, 4857: 4})

    def test_the_boss_overrides_are_the_headers_heroic_health_and_the_normal_rows_columns(self):
        common = _load_common()
        overrides = {entry: dict(pairs) for entry, pairs in self.heroic["overrides"]}
        expected_columns = {"CreatureImmunitiesId": common.IMMUNITY_BOSS_STUN, "flags_extra": common.BOSS_FLAGS_EXTRA,
                            "detection_range": common.BOSS_DETECTION_RANGE}
        self.assertEqual((common.IMMUNITY_BOSS_STUN, common.BOSS_FLAGS_EXTRA, common.BOSS_DETECTION_RANGE),
                         (1972, 0x06000001, 12.0))
        header = _header_health()
        for entry, (name, _base) in BOSSES.items():
            with self.subTest(entry=entry):
                self.assertEqual(overrides[entry]["health"], header[name][1])
                expected = dict(expected_columns)
                if OWN_LOOT and entry in HEROIC_LOOT_BOSSES:
                    expected["lootid"] = _source_table("_HEROIC_ID")[entry]
                self.assertEqual(dict(overrides[entry]["columns"]), expected)
                self.assertEqual(overrides[entry]["melee"], BOSS_MELEE)  # decision 4 B, not the tier's 2,500
                self.assertNotIn("tier", overrides[entry])

    def test_the_header_health_table_has_the_units_the_overrides_name(self):
        header = _header_health()
        self.assertTrue(HEADER_NAMES <= set(header), sorted(HEADER_NAMES - set(header)))
        # the Obsidian Shard (a stock entry) takes the header's heroic value
        overrides = {entry: dict(pairs) for entry, pairs in self.heroic["overrides"]}
        self.assertEqual(overrides[OBSIDIAN_SHARD], {"health": header["kObsidianShard"][1]})
        self.assertEqual(header["kObsidianShard"][1], 20_000)
        # the hard mode (by script, 4/3 of the spec's 800,000; HP25) and the Conduit (its own level 60 normal row)
        self.assertEqual(_header_constant("kMakersLights"), round(800_000 * 4 / 3))
        self.assertEqual(_header_constant("kKeepersConduit"), 20_000)
        self.assertGreater(_header_constant("kMakersLights"), header["kArchaedas"][1])
        # the hard mode is no override: Archaedas keeps the heroic number, the script sets the hard mode's
        self.assertEqual(dict(overrides[2748])["health"], header["kArchaedas"][1])

    def test_the_conduit_has_no_heroic_template(self):
        """The Keeper's Conduit 301220 exists on heroic only (D3 summons it when the heroic fight arms its hard mode):
        its normal row is the level 60 unit with the header's 20,000, so it is in neither list."""
        text = (KIT_DIR / "ironaya.py").read_text(encoding="utf-8")
        modifier = re.search(r"^CONDUIT_HEALTH_MODIFIER = ([\d.]+)", text, re.M)
        self.assertIsNotNone(modifier)
        self.assertEqual(math.ceil(3_052 * heroic_templates.f32(float(modifier[1]))),
                         _header_constant("kKeepersConduit"))
        self.assertNotIn(301220, {c["entry"] for c in self.entry["creatures"]})
        self.assertNotIn(301220, {e for e, _p in self.heroic["overrides"]})

    def test_the_predicted_ids_in_the_source_are_the_lock_mint_order(self):
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(ids), sorted(ids, key=ids.get))  # ids follow the entry order
        self.assertEqual(min(ids.values()), FIRST_HEROIC_ID)
        self.assertEqual(sorted(ids.values()), list(range(FIRST_HEROIC_ID, FIRST_HEROIC_ID + len(ids))))
        self.assertEqual(sum(1 for e in ids if e < 300000), STOCK_SET_COUNT)
        self.assertEqual(sorted(e for e in ids if e >= 300000), sorted(KIT_EXTRA))
        # the npc package's copy (source/npcs/uldaman/_common.py, read by every full row's difficulty_entry_1)
        self.assertEqual(_load_common().HEROIC_PREDICTED, {e: ids[e] for e in KIT_EXTRA})

    def test_the_kit_overrides_follow_their_declared_templates(self):
        overrides = {entry: dict(pairs) for entry, pairs in self.heroic["overrides"]}
        header = _header_health()
        for entry, name in KIT_HEADER.items():
            self.assertEqual(KIT_HEALTH[entry], header[name][1], entry)  # the table pins the header
            self.assertEqual(entry in overrides, entry in self.declared, entry)
            if entry in overrides:
                self.assertEqual(overrides[entry]["health"], KIT_HEALTH[entry])
                if entry == BASILISK:  # a boss-role body: the boss columns without INSTANCE_BIND, no own loot
                    self.assertEqual(dict(overrides[entry]["columns"]),
                                     {"CreatureImmunitiesId": 1972, "flags_extra": 0x06000000,
                                      "detection_range": 12.0})
                else:
                    self.assertEqual(set(overrides[entry]), {"health"})
        self.assertEqual(sorted(e for e in overrides if e >= 300000),
                         sorted(e for e in KIT_HEALTH if e in self.declared))

    def test_the_text_scan_agrees_with_the_real_npc_package(self):
        """Whatever creature_template() rows the real package declares, the scan sees (a miss would leave a declared
        unit on the tier: R1-KIT M-4 of the Scarlet Monastery build)."""
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "world" / "dungeons").mkdir(parents=True)
            shutil.copytree(KIT_DIR, root / "npcs" / "uldaman", ignore=shutil.ignore_patterns("__pycache__"))
            (root / "world" / "dungeons" / "uldaman.py").write_text(ULD_FILE.read_text(encoding="utf-8"))
            entry, _reg = _uld_entry(root)
        overrides = {e: dict(p) for e, p in entry["heroic"]["overrides"]}
        for unit in KIT_HEALTH:
            self.assertEqual(unit in overrides, unit in self.declared, unit)

    def test_a_kit_override_appears_when_a_source_file_declares_the_template(self):
        cases = {
            "literal": ("g = creature_template(301225, 'Reforging Shard', **{})\n", True),
            "constant": ("SHARD = 301225\ng = creature_template(SHARD, 'Reforging Shard')\n", True),
            "constant with a comment": ("SHARD = 301225  # NPC_REFORGING_SHARD\n"
                                        "g = creature_template(\n    SHARD, 'Reforging Shard')\n", True),
            "helper": ("def _unit(entry, name):\n    return creature_template(entry, name)\n"
                       "g = _unit(301225, 'Reforging Shard')\n", True),
            "docstring": ('"""creature_template(301225, ...) is named here and is not a declaration."""\n', False),
            "comment": ("# creature_template(301225, 'Reforging Shard')\n", False),
            "columns edit": ("creature_template_columns(301225, x=1)\n", False),
            "other unit": ("w = creature_template(301226, 'Spare')\n", False),
        }
        for label, (text, expected) in cases.items():
            with self.subTest(label), tempfile.TemporaryDirectory() as d:
                root = _fixture(Path(d), kit_text={"adds.py": text})
                entry, _reg = _uld_entry(root)
            overrides = {e: dict(p) for e, p in entry["heroic"]["overrides"]}
            self.assertEqual(301225 in overrides, expected)
            if expected:
                self.assertEqual(overrides[301225]["health"], KIT_HEALTH[301225])

    def test_every_override_names_a_listed_creature(self):
        with tempfile.TemporaryDirectory() as d:
            kit = "\n".join(f"u{entry} = creature_template({entry}, 'x')" for entry in KIT_HEALTH) + "\n"
            root = _fixture(Path(d), kit_text={"all.py": kit})
            entry, _reg = _uld_entry(root)
        listed = {c["entry"] for c in entry["creatures"]}
        overrides = {e for e, _p in entry["heroic"]["overrides"]}
        for unit in overrides:
            self.assertIn(unit, listed)
        self.assertTrue(set(KIT_HEALTH) <= overrides)

    def test_the_finder_entries_and_the_conf_lines(self):
        heroic_text = LFG_HEROIC_FILE.read_text(encoding="utf-8")
        for normal, heroic_id in FINDER_HEROIC.items():
            self.assertIn(f"lfg_heroic({heroic_id}, normal={normal}, group=CLASSIC_HEROIC)", heroic_text)
        sections = LFG_SECTIONS_FILE.read_text(encoding="utf-8")
        self.assertIn("lfg_override(22, last_encounter=549)", sections)
        self.assertIn('323, "Uldaman - Stonevault", map_id=70, like=22, min_level=35, max_level=45, target_level=40,\n'
                      "    last_encounter=553, position=(-214.02, 383.61, -38.77, 0.5),", sections)
        self.assertIn('324, "Uldaman - Temple of the Keepers", map_id=70, like=22, min_level=35, max_level=45, '
                      "target_level=40,\n    last_encounter=554, position=(50.04, 247.25, -26.52, 0.20),", sections)
        gate = re.search(r'^ContentGate\.Open\.Instances\.EasternKingdoms\s*=\s*"([^"]*)"',
                         CONTENT_GATE_DIST.read_text(), re.M)
        self.assertIsNotNone(gate)
        self.assertIn("70:N,H", gate[1].split())
        self.assertNotIn("70:N", gate[1].split())  # the old, normal-only token is gone
        self.assertIn("90:N,H", gate[1].split())  # Gnomeregan's stays
        bm = re.search(r'^BossMechanics\.ReferenceHealth\.MapLevels\s*=\s*"([^"]*)"', BM_CONF_DIST.read_text(), re.M)
        self.assertIsNotNone(bm)
        self.assertTrue({"70h:60", "90:28", "90h:60", "209:46", "209h:60"} <= set(bm[1].split()))
        self.assertNotIn("70", {pin.split(":")[0] for pin in bm[1].split()})  # normal is unpinned: own level
        dd = re.search(r'^DungeonDifficulties\.Heroic\.Maps\s*=\s*"([^"]*)"', DD_CONF_DIST.read_text(), re.M)
        self.assertIsNotNone(dd)
        self.assertIn("70", dd[1].split())
        self.assertIn("90", dd[1].split())

    def test_the_header_names_the_same_encounters_and_finder_entries(self):
        """UldamanRework.h (slot = DungeonEncounter bit): the slots' normal and heroic encounter ids and the Finder
        table (22 / 325, 323 / 326 and 324 / 327)."""
        text = HEADER.read_text(encoding="utf-8")

        def table(name: str) -> list[int]:
            body = re.search(rf"{name}\{{ \{{\s*([\d,\s]+?)\s*\}} \}};", text)
            assert body, name
            return [int(v) for v in body[1].replace("\n", " ").split(",") if v.strip()]

        by_bit = {bit: normal for normal, (_h, _o, bit, _n, _c) in ENCOUNTERS.items()}
        heroic_by_bit = {bit: heroic for _n, (heroic, _o, bit, _name, _c) in ENCOUNTERS.items()}
        self.assertEqual(table("kEncounterNormal"), [by_bit[bit] for bit in range(9)])
        self.assertEqual(table("kEncounterHeroic"), [heroic_by_bit[bit] for bit in range(9)])
        sections = re.findall(r"\{ ([123]), \"[^\"]+\", (\d+), (\d+), kSection", text)
        self.assertEqual(sections, [("1", "22", "325"), ("2", "323", "326"), ("3", "324", "327")])
        self.assertEqual(self._header_credit_spell(), CREDIT_SPELL)

    @staticmethod
    def _header_credit_spell() -> int:
        """`SPELL_KEEPERS_CREDIT` of the header (the trial's credit, the first spell of D8's slice)."""
        return _header_constant("SPELL_KEEPERS_CREDIT")

    def test_the_bm_pins_are_the_interpolated_reference_rows(self):
        """70 normal is unpinned: a level 39 / 40 owner reads rows 35 and 40 of ReferenceHealth.Rows interpolated
        (2,230 / 2,260 and 2,278 / 2,307, the header's constants); 70h:60 reads the heroic row (4,120 / 4,110)."""
        text = BM_CONF_DIST.read_text()
        rows = re.search(r'^BossMechanics\.ReferenceHealth\.Rows\s*=\s*"([^"]*)"', text, re.M)[1].split()
        table = {r.split(":")[0]: tuple(int(v) for v in r.split(":")[1:]) for r in rows}
        (lo_n, lo_t), (hi_n, hi_t) = table["35"], table["40"]
        for level, constant in ((39, "kReferenceNormal39"), (40, "kReferenceNormal40")):
            t = (level - 35) / (40 - 35)
            self.assertEqual((round(lo_n + (hi_n - lo_n) * t), round(lo_t + (hi_t - lo_t) * t)),
                             _header_reference(constant), level)
        self.assertEqual(table["60h"], _header_reference("kReferenceHeroic"))


class ExpansionTest(unittest.TestCase):
    """The declaration against the live replay (warm cache: seconds; cold: a few minutes)."""

    @classmethod
    def setUpClass(cls):
        cls.d8_credit = _d8_declares_credit_spell()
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
            # The Uldaman boss package declares its kit units (source/npcs/uldaman/) as they land
            kit = registry.load_class_package(
                KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
            )
            for key in ("creature_templates", "creature_template_models", "creature_template_edits"):
                cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
            # only Uldaman's heroic and encounters are expanded here (the other dungeons have their own tests)
            cls.dsl["dungeons"] = [e if e["map_id"] == MAP_ID else dict(e, heroic=None) for e in cls.dsl["dungeons"]]
            cls.dsl["encounter_declarations"] = [d for d in cls.dsl["encounter_declarations"]
                                                 if d["id"] in DECLARED_ENCOUNTERS]
            cls.index = spell_tables.load_spell_table_index()
            cls.encounters = dungeon_encounters.expand(cls.dsl, lambda: dungeon_encounters.load_inputs(
                cls.index, {*existing, *(int(r["entry"]) for r in cls.dsl.get("creature_templates", []))},
                spell_ids={CREDIT_SPELL} if cls.d8_credit else set(), ids_cfg=IDS))
            cls.live = dungeon_heroic.load_live_world(existing, cls.index)
            cls.out = dungeon_heroic.expand(cls.dsl, lambda: cls.live, ids_cfg=IDS)
            cls.out_live_spawns = {
                table: {int(guid): row for guid, row in cls.live.spawns.get(table, {}).items()
                        if int(row.get("map") or 0) == MAP_ID} for table in spawn_state.SPAWN_TABLES
            }
            cls.existing = existing
            # generate.py's next step: the finder (source/world/lfg_classic_*.py) with only this map's entries
            heroic = registry.load_class_file(LFG_HEROIC_FILE, ids_cfg=IDS)
            sections = registry.load_class_file(LFG_SECTIONS_FILE, ids_cfg=IDS)
            cls.dsl["lfg_group_declarations"] = list(heroic.lfg_group_declarations)
            mine = {FINDER_22, FINDER_323, FINDER_324, *FINDER_HEROIC.values()}
            cls.dsl["lfg_dungeon_declarations"] = [
                d for d in (*heroic.lfg_dungeon_declarations, *sections.lfg_dungeon_declarations)
                if d["kind"] == "random" or d["id"] in mine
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
        (lib/dungeon_heroic.py: 'declares the full row - set difficulty_entry_1 there'). A boss WP declares its units
        before the others have landed and the minted id shifts until they have: `test_declared_kit_units_carry_their_
        heroic_entry` checks them, not this."""
        return [e for e in self.out.errors if "declares the full row - set difficulty_entry_1 there" in e]

    def test_it_is_clean(self):
        # until D8 declares spell 215030 the run warns once, on the normal row 1115 (the heroic copy 1123 is built
        # after it)
        spell_warnings = [w for w in self.encounters.warnings if f"credit spell {CREDIT_SPELL}" in w]
        self.assertEqual(len(spell_warnings), 0 if self.d8_credit else 1, spell_warnings)
        self.assertEqual([w for w in self.encounters.warnings if w not in spell_warnings], [])
        self.assertEqual(self.encounters.errors, [])
        self.assertEqual([e for e in self.out.errors if e not in self._heroic_link_errors()], [])
        self.assertEqual(self.out.warnings, [])
        self.assertEqual((self.lfg_out.errors, self.lfg_out.warnings), ([], []))

    def test_declared_kit_units_carry_their_heroic_entry(self):
        """A kit unit that names its heroic id in its own `creature_template()` row names the one of the predicted
        table once every lower-numbered unit is declared too (a missing lower unit shifts the later ones down). A row
        that names none yet is the run's own ERROR, which the boss WP clears with the table in the report."""
        predicted = _source_table("_HEROIC_ID")
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for entry in KIT_EXTRA:
            if entry not in rows or not int(rows[entry].get("difficulty_entry_1") or 0):
                continue
            with self.subTest(entry=entry):
                if all(lower in rows for lower in KIT_EXTRA if lower < entry):
                    self.assertEqual(int(rows[entry]["difficulty_entry_1"]), predicted[entry])
                else:
                    self.assertLessEqual(int(rows[entry]["difficulty_entry_1"]), predicted[entry])
        if set(KIT_EXTRA) <= set(rows):
            self.assertEqual(self._heroic_link_errors(), [])

    def test_nine_heroic_encounters_in_kill_order_with_their_credit(self):
        rows = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 1}
        self.assertEqual(sorted(rows), list(HEROIC_ENCOUNTER_IDS))
        normal = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 0}
        self.assertEqual(sorted(normal), sorted(DECLARED_ENCOUNTERS))  # the declared rows only (stock is not here)
        stock = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename,
                                                      dbcfmt.DUNGEONENCOUNTER)}
        for normal_id, (heroic_id, order, bit, name, _credit) in ENCOUNTERS.items():
            with self.subTest(encounter=normal_id):
                row = rows[heroic_id]
                self.assertEqual((row["MapID"], row["Difficulty"]), (MAP_ID, 1))
                self.assertEqual((row["Bit"], row["OrderIndex"], row["Name_Lang_enUS"]), (bit, order, name))
                source_row = normal.get(normal_id) or stock[normal_id]  # a heroic copy copies its normal row
                self.assertEqual((row["Bit"], row["OrderIndex"], row["Name_Lang_enUS"]),
                                 (source_row["Bit"], source_row["OrderIndex"], source_row["Name_Lang_enUS"]))
        self.assertEqual([r["OrderIndex"] for _i, r in sorted(rows.items())],
                         sorted(r["OrderIndex"] for r in rows.values()))  # ids in OrderIndex order
        self.assertEqual(sorted(r["Bit"] for r in rows.values()), list(range(9)))  # bits 0-8, slot = bit

    def test_the_credits(self):
        by_entry = {r["entry"]: r for r in self.dsl["instance_encounters"]}
        for normal_id, (heroic_id, _order, _bit, _name, credit) in ENCOUNTERS.items():
            for entry in (normal_id, heroic_id):
                if entry in by_entry:  # the stock rows 547-554 come from the replay (generate.py's full run)
                    self.assertEqual((int(by_entry[entry]["creditType"]), int(by_entry[entry]["creditEntry"])),
                                     credit, entry)  # a heroic body credits the NORMAL entry
        for entry in (*DECLARED_ENCOUNTERS, 1119, 1123):
            self.assertIn(entry, by_entry)
        # only the Keepers credit by spell, on normal and on heroic; every other row is a creature kill
        self.assertEqual({e for e, r in by_entry.items() if e in {*ENCOUNTERS, *HEROIC_ENCOUNTER_IDS}
                          and int(r["creditType"]) == 1}, {1115, 1123})

    def test_the_finder_ends_22_at_ironaya_323_at_grimlok_and_324_at_archaedas(self):
        by_entry = {r["entry"]: r for r in self.dsl["instance_encounters"]}
        edits = {r["entry"]: int(r["lastEncounterDungeon"]) for r in self.dsl["instance_encounters"]
                 if r.get(lfg_dungeons.LINK)}
        self.assertEqual(edits, FINDER_LINKS)  # 549 takes 22, 553 takes 323, 554 (stock: 22) takes 324
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in HEROIC_LINKS}, HEROIC_LINKS)
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in HEROIC_ENCOUNTER_IDS},
                         {e: HEROIC_LINKS.get(e, 0) for e in HEROIC_ENCOUNTER_IDS})
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in DECLARED_ENCOUNTERS},
                         {1114: 0, 1115: 0})

    def test_the_creature_set(self):
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        self.assertEqual({e for e in mapping if e < 300000}, {e for e in ids if e < 300000})
        for out in (*SKIPPED, *NPC_ENTRIES, *TRIGGER_ENTRIES, NORMAL_ONLY, *NO_HEROIC):
            self.assertNotIn(out, mapping)
        for boss in BOSSES:
            self.assertIn(boss, mapping)
        self.assertIn(OBSIDIAN_SHARD, mapping)
        declared_rows = {int(r["entry"]) for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for unit in KIT_EXTRA:
            self.assertEqual(unit in mapping, unit in declared_rows, unit)
        block = IDS["creature_heroic"]
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        for normal, heroic in mapping.items():
            self.assertTrue(block["start"] <= heroic <= block["end"], (normal, heroic))
        self.assertEqual(len(set(mapping.values())), len(mapping))
        self.assertFalse(set(mapping.values()) & {h for n, h in locked.items() if n not in mapping})
        # the Lava Spout Totem keeps the heroic entry Zul'Farrak minted for it
        self.assertEqual(locked.get(6017), 310504)

    def test_the_predicted_lock_lines(self):
        """The ids the first write run mints: normal-entry order from 310585 (36 lines for the stock set), the kit
        units after them in entry order, each unit's creature_template naming its id in difficulty_entry_1."""
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        fresh = {n: h for n, h in mapping.items() if n not in locked}
        if set(fresh) != set(mapping):  # after the write run the lines are committed: the same numbers
            fresh = mapping
        stock = {n: h for n, h in fresh.items() if n < 300000}
        self.assertEqual(stock, {n: h for n, h in ids.items() if n < 300000})
        self.assertEqual(len(stock), STOCK_SET_COUNT)
        if OWN_LOOT:
            for boss in HEROIC_LOOT_BOSSES:
                if boss in fresh:
                    self.assertEqual(fresh[boss], ids[boss], boss)
        kit = sorted(e for e in fresh if e >= 300000)
        for rank, entry in enumerate(kit):  # consecutive after the stock set; a missing lower unit shifts down only
            self.assertEqual(fresh[entry], FIRST_HEROIC_ID + STOCK_SET_COUNT + rank, entry)
            self.assertLessEqual(fresh[entry], ids[entry], entry)
        if set(KIT_EXTRA) <= set(fresh):
            for entry in KIT_EXTRA:
                self.assertEqual(fresh[entry], ids[entry], entry)
        # nothing of this map is committed yet: the run appends one line per template (or none, after the write run)
        self.assertIn(len(self.out.lock_appended), (0, len(mapping)))

    def test_bosses(self):
        common = _load_common()
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        heroic_entry = self.entry["heroic_entries"]
        header = _header_health()
        for boss, (name, base) in BOSSES.items():
            with self.subTest(boss=boss):
                report = self.reports[boss]
                self.assertEqual(report.role, "boss")
                self.assertAlmostEqual(report.solved.health, header[name][1], delta=1)
                self.assertEqual(report.solved.tier_row, "boss")
                row = rows[heroic_entry[boss]]
                self.assertEqual((row["minlevel"], row["maxlevel"], row["exp"]), (60, 60, 0))
                self.assertAlmostEqual(float(row["HealthModifier"]) * base, header[name][1], delta=1.0, msg=boss)
                self.assertEqual(int(row["CreatureImmunitiesId"]), common.IMMUNITY_BOSS_STUN)
                self.assertEqual(int(row["flags_extra"]), common.BOSS_FLAGS_EXTRA)  # bind + both assist flags
                self.assertEqual(int(row["flags_extra"]) & 1, 1)  # INSTANCE_BIND
                self.assertEqual(float(row["detection_range"]), common.BOSS_DETECTION_RANGE)
                self.assertEqual((row["AIName"], row["ScriptName"]), ("", ""))  # the normal entry's script runs
                self.assertEqual(int(row["KillCredit1"]), 0)
                if OWN_LOOT and boss in HEROIC_LOOT_BOSSES:
                    self.assertEqual(int(row["lootid"]), _source_table("_HEROIC_ID")[boss])

    def test_the_boss_roles_without_a_kill_credit_row(self):
        """Eric, Olaf and the Keepers are boss-role bodies that no encounter credits by kill (548 credits Baelog, 1115 a
        spell): the run notes them, which is the declared state, not a warning."""
        notes = [n for n in self.out.notes if "boss role without an encounter row" in n]
        self.assertTrue(notes)
        for entry in (6907, 6908, 4857):
            self.assertTrue(any(f"{entry} " in n for n in notes), entry)

    def test_the_lost_dwarves_carry_the_pools_heroic_health_each(self):
        header = _header_health()["kLostDwarvesPool"]
        self.assertEqual(header[1], 500_000)
        for entry in (6906, 6907, 6908):
            self.assertAlmostEqual(self.reports[entry].solved.health, header[1], delta=1, msg=entry)

    def test_the_four_stock_bosses_of_the_second_half_are_in_the_set(self):
        for boss in (7023, 7206, 7291, 4854, 4857, 2748):
            self.assertIn(boss, self.entry["heroic_entries"], boss)

    def test_the_boss_melee_is_ten_percent_of_the_tank_reference(self):
        """Decision 4 B: about 411 a 2.0 s swing (10% of 4,110) on every boss and the basilisk, not the tier's
        2,500."""
        self.assertEqual(BOSS_MELEE, round(TANK_REFERENCE_60H * 0.10))
        self.assertRegex(ULD_FILE.read_text(encoding="utf-8"), r"(?m)^_HEROIC_TANK_REFERENCE = 4_110$")
        checked = 0
        for boss in (*BOSSES, BASILISK):
            if boss not in self.reports:
                continue
            with self.subTest(boss=boss):
                self.assertAlmostEqual(_swing(self.reports[boss].solved), BOSS_MELEE, delta=5)
                self.assertLess(_swing(self.reports[boss].solved), TIER_MELEE / 5)
                checked += 1
        self.assertGreaterEqual(checked, len(BOSSES))

    def test_the_heroic_basilisk_has_no_instance_bind(self):
        """R-2-S2B / F-2a: the basilisk dies with Grimlok and binds nothing; the boss role's bind flag is cleared."""
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        heroic_entry = self.entry["heroic_entries"]
        if BASILISK not in heroic_entry:
            self.skipTest("the basilisk's template is not declared")
        row = rows[heroic_entry[BASILISK]]
        self.assertEqual(int(row["flags_extra"]) & 1, 0)
        self.assertEqual(int(row["flags_extra"]), 0x06000000)
        self.assertEqual(self.reports[BASILISK].role, "boss")  # a boss-role body (the bosses' melee, decision 4 B)

    def test_the_unscaled_adds(self):
        heroic_entry = self.entry["heroic_entries"]
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        for entry, health in KIT_HEALTH.items():
            if entry in heroic_entry:
                with self.subTest(entry=entry):
                    self.assertAlmostEqual(self.reports[entry].solved.health, health, delta=1)
                    self.assertEqual((rows[heroic_entry[entry]]["minlevel"], rows[heroic_entry[entry]]["maxlevel"]),
                                     (60, 60))
        self.assertEqual(sorted(e for e in KIT_HEALTH if e in heroic_entry), sorted(e for e in KIT_HEALTH
                                                                                     if e in self.declared))
        # the Obsidian Shard: a stock entry, the header's 20,000, the tier's melee
        shard = self.reports[OBSIDIAN_SHARD]
        self.assertEqual(shard.solved.health, _header_health()["kObsidianShard"][1])
        self.assertEqual(shard.role, "trash")

    def test_the_trash_takes_the_tier_as_it_is(self):
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        heroic_entry = self.entry["heroic_entries"]
        checked = 0
        for entry, report in self.reports.items():
            if report.override or report.role != "trash":
                continue
            with self.subTest(entry=entry):
                row_name, health, melee = TIER_BY_RANK[report.rank]
                self.assertEqual((report.solved.tier_row, report.solved.health), (row_name, health))
                self.assertAlmostEqual(_swing(report.solved), melee, delta=melee * 0.01)
                row = rows[heroic_entry[entry]]
                self.assertEqual((row["minlevel"], row["maxlevel"]), (60, 60))
                self.assertEqual(int(row["flags_extra"]) & 1, 0)  # no bind on trash
                checked += 1
        self.assertGreaterEqual(checked, 21)  # the stock trash kinds without an override (bar the four walkers)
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

    def test_the_smart_ai_widening_touches_no_script_section_1_replaced(self):
        """S0's rev drops the SmartAI of the five section 1 units. Sections 2 and 3 keep their stock SmartAI until each
        boss WP's rev drops it, so those scripts are widened here until then (INT's write run runs after every rev)."""
        replaced = {6910, 6906, 6907, 6908, 7228}
        blocks = [b for b in self.out.smart_blocks if "UPDATE `smart_scripts` " in b]
        widened = {int(g) for b in blocks for g in re.findall(r"`entryorguid` = (\d+)", b)}
        self.assertFalse(widened & replaced, sorted(widened & replaced))

    def test_every_spawn_goes_to_heroic_except_the_event_and_the_quest_npc(self):
        """By guid, not by a note's count: a later hand spawn (the quest NPC, normal only) changes the counts, and
        after the write run there is nothing left to set."""
        events = self.live.event_guids.get("creature", set())
        for table in ("creature", "gameobject"):
            blocks = [b for b in self.out.spawn_blocks if f"UPDATE `{table}` " in b]
            guids = {int(g) for block in blocks for g in re.findall(r"\d+", block.split("`guid` IN (")[1])} \
                if blocks else set()
            for guid, row in self.out_live_spawns[table].items():
                if guid in events or spawn_state.spawn_entry(row) == NORMAL_ONLY:
                    self.assertNotIn(guid, guids, (table, guid))
                    continue
                # set by these blocks or carrying the bit already (the hand spawns of the boss WPs' revs)
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT,
                                (table, guid))
        self.assertTrue(self.out_live_spawns["creature"], "no live creature spawn of map 70: the replay is empty")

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
        self.assertEqual((by_id[1010]["MapID"], by_id[1010]["Difficulty"], by_id[1010]["MaxPlayers"]), (MAP_ID, 1, 5))
        # a raid's normal edit overrides its stock row under the stock id (Zul'Gurub's 29, raid_normal())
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
        self.assertEqual(len(back_de), len(base_de) + 9 + 2)  # nine heroic copies and the new normal rows 1114, 1115
        self.assertEqual(sorted(r["ID"] for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 1),
                         list(HEROIC_ENCOUNTER_IDS))
        normal = {r["ID"]: r for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 0}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))
        # the client's normal list shows the two new rows in kill order
        self.assertEqual((normal[1114]["Name_Lang_enUS"], normal[1115]["Name_Lang_enUS"]),
                         ("Obsidian Sentinel", "The Stone Keepers"))
        self.assertEqual([i for i, _r in sorted(normal.items(), key=lambda kv: kv[1]["OrderIndex"])],
                         [547, 548, 549, 1114, 551, 552, 553, 1115, 554])
        self.assertEqual({i: normal[i]["Bit"] for i in normal}, {i: ENCOUNTERS[i][2] for i in ENCOUNTERS})

    # --- the Finder -------------------------------------------------------------------------------------------

    def _rows(self):
        return {r["ID"]: r for r in self.dsl["lfg_dungeons"]}

    def _stock(self):
        return {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename,
                                                     dbcfmt.LFGDUNGEONS)}

    def test_the_new_sections_323_and_324(self):
        stock = self._stock()[FINDER_22]
        templates = {t["dungeonId"]: t for t in self.dsl["lfg_dungeon_templates"]}
        for dungeon_id, name in ((FINDER_323, "Uldaman - Stonevault"), (FINDER_324, "Uldaman - Temple of the Keepers")):
            with self.subTest(entry=dungeon_id):
                row = self._rows()[dungeon_id]
                self.assertEqual(row["Name_Lang_enUS"], name)
                self.assertEqual((row["TypeID"], row["Difficulty"], row["Group_Id"], row["MapID"], row["Flags"]),
                                 (1, 0, 1, MAP_ID, 3))
                self.assertEqual((row["MinLevel"], row["MaxLevel"], row["Target_Level"]), (35, 45, 40))
                self.assertEqual((row["MinLevel"], row["MaxLevel"]), (stock["MinLevel"], stock["MaxLevel"]))
                self.assertEqual(row["TextureFilename"], stock["TextureFilename"])
                template = templates[dungeon_id]
                self.assertEqual((template["position_x"], template["position_y"], template["position_z"],
                                  template["orientation"]), SECTION_STARTS[dungeon_id])
        self.assertNotIn(FINDER_22, self._rows())  # the stock row stays as it is: only its final boss moves
        position = self.lfg_inputs.positions[FINDER_22]
        for got, want in zip((position["position_x"], position["position_y"], position["position_z"],
                              position["orientation"]), SECTION_START_22):
            self.assertAlmostEqual(got, want, places=2)  # the stock start stays

    def test_the_heroic_entries(self):
        stock = self._stock()
        names = {22: "Uldaman", 323: "Uldaman - Stonevault", 324: "Uldaman - Temple of the Keepers"}
        templates = {t["dungeonId"]: t for t in self.dsl["lfg_dungeon_templates"]}
        for normal, heroic_id in FINDER_HEROIC.items():
            with self.subTest(entry=heroic_id):
                row = self._rows()[heroic_id]
                self.assertEqual(row["Name_Lang_enUS"], names[normal])
                self.assertEqual((row["TypeID"], row["Difficulty"], row["Group_Id"], row["MapID"], row["Flags"]),
                                 (5, 1, 12, MAP_ID, 3))
                self.assertEqual((row["MinLevel"], row["MaxLevel"]), (60, 62))
                self.assertEqual(row["TextureFilename"], stock[FINDER_22]["TextureFilename"])
                # each heroic entry copies its normal row's start
                source_position = templates.get(normal) or self.lfg_inputs.positions[normal]
                self.assertEqual(
                    tuple(templates[heroic_id][c] for c in ("position_x", "position_y", "position_z", "orientation")),
                    tuple(source_position[c] for c in ("position_x", "position_y", "position_z", "orientation")))

    def test_the_client_lfg_file_gains_the_new_rows_and_random_classic_heroic_draws_them(self):
        base = dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename, dbcfmt.LFGDUNGEONS)
        merged = {r["ID"]: r for r in base}
        merged.update(lfg_dungeons.client_dungeon_rows(self.dsl["lfg_dungeons"]))
        new = set(merged) - {r["ID"] for r in base}
        self.assertTrue({FINDER_323, FINDER_324, *FINDER_HEROIC.values()} <= new)
        pool = {i for i, r in merged.items() if r["Group_Id"] == 12 and r["TypeID"] == 5}
        self.assertTrue(set(FINDER_HEROIC.values()) <= pool)
        # Random Classic Dungeon (258) draws the new normal rows from group 1, with the stock entry 22
        self.assertEqual(merged[FINDER_323]["Group_Id"], merged[FINDER_22]["Group_Id"])
        self.assertEqual(merged[FINDER_324]["Group_Id"], merged[FINDER_22]["Group_Id"])


if __name__ == "__main__":
    unittest.main()
