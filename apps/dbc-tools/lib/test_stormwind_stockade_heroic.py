"""
Stormwind Stockade's heroic declaration (Stormwind Stockade build, WP-H): source/world/dungeons/stormwind_stockade.py
as generate.py loads it, the heroic Finder entry 328 (and the Horde opening of the normal entry 12) of
source/world/lfg_classic_heroic.py, and the three conf lines (the content gate's `34:N,H`, BM's `MapLevels` pin
`34h:60`, DD's `Heroic.Maps` += 34).

Covered: the heroic() arguments (MapDifficulty 1012 with MaxPlayers 5, dungeon_access 134, DungeonEncounter 1135-1139,
spawn masks, no event spawns, Guard Sergeant Marlowe normal-only), the roles / skip / extra declarations, the boss
overrides against the build spec's numbers (handoff 3.6, pinned to the header's `Health` table) with the stun immunity
set, flags_extra and detection range pinned to the normal rows' `boss_columns()` and the heroic melee of decision 4 B,
the guards' (no melee by data) and the kit adds' numbers, the kit units' overrides following their
`creature_template()` declarations (a docstring or
comment naming the entry does not count; the text scan agrees with the real npc package), the predicted
heroic ids (`_HEROIC_ID`, the npc package's `HEROIC_PREDICTED`), and the expansion against the live replay: no ERROR or
WARNING, the five heroic encounters paired with the stock rows in (OrderIndex, Bit, ID) order and their credits, the
heroic Bazil ending Finder entry 328, the creature set and the predicted heroic_ids.lock lines (310640 on), the bosses'
INSTANCE_BIND, immunity, assist flags and detection range, the tier's trash, the spawn masks, the client
MapDifficulty.dbc / DungeonEncounter.dbc rows (the patch-Z merge) and the Finder (one heroic entry, both factions).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_heroic.py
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

DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "stormwind_stockade.py"
LFG_HEROIC_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_heroic.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade"
COMMON_FILE = KIT_DIR / "_common.py"
HEADER = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade" / "StockadeRework.h"
CONTENT_GATE_DIST = REPO_ROOT / "modules" / "mod-content-gate" / "conf" / "content_gate.conf.dist"
CHECKPOINT_DIR = REPO_ROOT / "modules" / "mod-dungeon-checkpoint"
PENDING_WORLD_SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
# areatrigger_teleport 101's target: the Stockade's entrance, where the Finder and the checkpoint module put a player
STOCKADE_ENTRANCE = (54.23, 0.28, -18.34)
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

# The BM and DD modules are separate repositories with their own worktrees: the conf dists are read from the module
# directories of this checkout when they are present there (the shipped layout), else from the worktrees of the build.
_WORKTREES = Path("/home/plex/wow_server/worktrees")


def _first_existing(*paths: Path) -> Path | None:
    return next((p for p in paths if p.exists()), None)


BM_CONF_DIST = _first_existing(
    _WORKTREES / "boss-mechanics-stockade" / "conf" / "mod_boss_mechanics.conf.dist",
    REPO_ROOT / "modules" / "mod-boss-mechanics" / "conf" / "mod_boss_mechanics.conf.dist",
)
DD_CONF_DIST = _first_existing(
    _WORKTREES / "mod-dungeon-difficulties-stockade" / "conf" / "mod_dungeon_difficulties.conf.dist",
    REPO_ROOT / "modules" / "mod-dungeon-difficulties" / "conf" / "mod_dungeon_difficulties.conf.dist",
)

MAP_ID = 34
MAP_DIFFICULTY_ID, ACCESS_ID = 1012, 134
FINDER_HEROIC, FINDER_NORMAL = 328, 12
HEROIC_ENCOUNTER_IDS = tuple(range(1135, 1140))
# normal id -> (heroic id, OrderIndex, Bit, name, creature credit): the pairing is (OrderIndex, Bit, ID)
ENCOUNTERS = {
    536: (1135, 0, 0, "Targorr the Dread", 1696),
    537: (1136, 1000, 1, "Kam Deepfury", 1666),
    538: (1137, 2000, 2, "Hamhock", 1717),
    540: (1138, 4000, 4, "Dextren Ward", 1663),
    539: (1139, 5000, 3, "Bazil Thredd", 1716),
}
HEROIC_BAZIL = 1139
NORMAL_ONLY_MARLOWE = 301535
SKIPPED = (37063,)

# Heroic boss health: the header's `Health` table, heroic column. entry -> (header name, class base basehp0 at level 60:
# warrior 3,052, paladin 2,442; the engine's health is ceil(base x HealthModifier))
BOSSES = {
    1696: ("kTargorr", 3_052), 1720: ("kBruegal", 3_052), 1663: ("kDextren", 3_052), 1666: ("kKam", 3_052),
    1717: ("kHamhock", 2_442), 1716: ("kBazil", 3_052),
}
# the heroic bosses' melee: about 10% of the `34h:60` tank row (4,110) a 2.0 s swing (UL second-half decision 4 B)
BOSS_MELEE = 411
TIER_MELEE = {"normal": 200, "elite": 550, "rare": 900}
# the instance's guards: the tier's body with a melee of 1 (the scripted hit does the damage; the solve has no zero)
GUARDS = (301520, 301527)
GUARD_MELEE = 1
# kit units with their own heroic health: entry -> health
RISEN_STOCKADE_GUARD_HEALTH = 35_625  # heroic only and already a level 60 body (301522): no heroic copy
ADD_HEALTH = {301521: 11_875, 301526: 7_500}
# the heroic rioter's melee: the normal rioter's share of the normal tank row on the heroic tank row (D6 report 4.2:
# DamageModifier 1.0, about 24 a 2.0 s swing at level 25; tank rows 1,551 normal and 4,110 heroic)
RIOTER_MELEE = round(24 * 4_110 / 1_551)
# the extras of the declaration (instance summons and the combat adds that fight on heroic)
EXTRA_TRASH = (301520, 301521, 301526, 301527)
EXTRA_NPC, EXTRA_TRIGGER = 301528, 301536
# the kit units that get a heroic body once a source file declares their template, the others never do
KIT_HEROIC = (301521, 301526)
NO_HEROIC = (301522, 301523, 301524, 301525, 301529, 301530, 301531, 301532, 301533, 301534, 301537, 301538,
             301539, 301540, 301541)
TRASH = (1706, 1707, 1708, 1711, 1715)
FIRST_HEROIC_ID = 310640


def _load_common():
    """source/npcs/stormwind_stockade/_common.py as a module (the dungeon files never import the npc packages)."""
    spec = importlib.util.spec_from_file_location("stk_common_for_heroic_test", COMMON_FILE)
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
    """A module-level literal dict of stormwind_stockade.py (`_HEROIC_ID`)."""
    text = DUNGEON_FILE.read_text(encoding="utf-8")
    found = re.search(rf"^{name} = (\{{.*?^\}}|\{{[^\n]*\}})", text, re.M | re.S)
    assert found, name
    return ast.literal_eval(found[1])


def _kit_declared() -> set[int]:
    """The entries source/npcs/stormwind_stockade/*.py declares with creature_template(<entry>, ...) or a private
    helper taking the entry first (a literal or a module constant), outside docstrings and comments."""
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
    return found & set(range(301520, 301620))  # spell helpers take a 6-digit id first too


def _entry(root: Path | None = None) -> tuple[dict, object]:
    reg = registry.load_class_package((root or TOOL_ROOT / "source") / "world" / "dungeons", ids_cfg=IDS)
    return {e["map_id"]: e for e in reg.dungeons}[MAP_ID], reg


def _fixture(root: Path, *, kit_text: dict[str, str] | None = None) -> Path:
    """A copy of the dungeon file beside a fake npc package (so `_KIT_NPCS` points into `root`)."""
    (root / "world" / "dungeons").mkdir(parents=True)
    (root / "npcs" / "stormwind_stockade").mkdir(parents=True)
    (root / "world" / "dungeons" / "stormwind_stockade.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
    for name, text in (kit_text or {}).items():
        (root / "npcs" / "stormwind_stockade" / name).write_text(text)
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


def _overrides(heroic: dict) -> dict:
    return {entry: {k: (dict(v) if k == "columns" else v) for k, v in dict(pairs).items()}
            for entry, pairs in heroic["overrides"]}


class DeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # taken right before the declaration loads: a boss WP may land its files at any time (the other WPs run in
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

    def test_spawns_go_to_heroic_and_only_marlowe_stays_normal_only(self):
        self.assertTrue(self.heroic["spawn_mask"])
        self.assertFalse(self.heroic["event_spawns"])
        self.assertEqual(self.heroic["normal_only_creatures"], (NORMAL_ONLY_MARLOWE,))

    def test_the_stock_encounters_are_not_re_pointed(self):
        # the five stock rows 536-540 keep their names, bits and credits; the bits are the instance's boss slots
        self.assertEqual([d for d in self.reg.encounter_declarations if 536 <= d["id"] <= 540], [])
        self.assertEqual([d for d in self.reg.encounter_declarations if d.get("map_id") == MAP_ID], [])

    def test_the_header_names_the_same_encounter_pairing(self):
        text = HEADER.read_text(encoding="utf-8")
        normal = re.search(r"kEncounterNormal\{ \{ ([\d, ]+) \} \}", text)
        heroic = re.search(r"kEncounterHeroic\{ \{\s*([\d, ]+) \} \}", text)
        self.assertIsNotNone(normal)
        self.assertIsNotNone(heroic)
        slot_normal = [int(x) for x in normal[1].split(",")]
        slot_heroic = [int(x) for x in heroic[1].split(",")]
        self.assertEqual(dict(zip(slot_normal, slot_heroic)), {n: ENCOUNTERS[n][0] for n in ENCOUNTERS})
        self.assertEqual(_header_constant("kLfgHeroic"), FINDER_HEROIC)
        self.assertEqual(_header_constant("kLfgNormal"), FINDER_NORMAL)

    def test_roles_extras_and_skips(self):
        by_entry = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in BOSSES:
            self.assertEqual(by_entry[entry]["role"], "boss", entry)
        self.assertEqual(self.entry["skip"], SKIPPED)
        for extra in EXTRA_TRASH:
            self.assertEqual(by_entry[extra]["source"], "extra", extra)
            self.assertEqual(by_entry[extra]["role"], "trash", extra)
            self.assertTrue(by_entry[extra]["summoned_by"], extra)  # a summon: no spawns, free text names who
            self.assertEqual(by_entry[extra]["spawns"], 0, extra)
        self.assertEqual((by_entry[EXTRA_NPC]["role"], by_entry[EXTRA_NPC]["source"]), ("npc", "extra"))
        self.assertEqual((by_entry[EXTRA_TRIGGER]["role"], by_entry[EXTRA_TRIGGER]["source"]), ("trigger", "extra"))
        for entry in TRASH:
            self.assertEqual(by_entry[entry]["role"], "trash", entry)
        marlowe = by_entry[301535]  # the quests WP's giver: declared so the clean check sees his spawn, role npc
        self.assertEqual((marlowe["role"], marlowe["source"]), ("npc", "extra"))
        for not_declared in NO_HEROIC:
            self.assertNotIn(not_declared, by_entry)  # run on their normal entry (or the quests WP's)

    def test_the_boss_overrides_are_the_headers_heroic_health_the_normal_rows_columns_and_decision_4b_melee(self):
        common = _load_common()
        overrides = _overrides(self.heroic)
        expected_columns = {"CreatureImmunitiesId": common.IMMUNITY_BOSS_STUN, "flags_extra": common.BOSS_FLAGS_EXTRA,
                            "detection_range": common.BOSS_DETECTION_RANGE}
        self.assertEqual((common.IMMUNITY_BOSS_STUN, common.BOSS_FLAGS_EXTRA, common.BOSS_DETECTION_RANGE),
                         (1972, 0x06000001, 12.0))
        header = _header_health()
        loot = _own_loot_entries()
        for entry, (name, _base) in BOSSES.items():
            with self.subTest(entry=entry):
                self.assertEqual(overrides[entry]["health"], header[name][1])
                expected = dict(expected_columns)
                if OWN_LOOT and entry in loot:
                    expected["lootid"] = _source_table("_HEROIC_ID")[entry]
                self.assertEqual(overrides[entry]["columns"], expected)
                self.assertEqual(overrides[entry]["melee"], BOSS_MELEE)
                self.assertNotIn("tier", overrides[entry])

    def test_the_heroic_boss_melee_is_ten_percent_of_the_heroic_tank_reference(self):
        text = BM_CONF_DIST.read_text(encoding="utf-8") if BM_CONF_DIST else ""
        rows = re.search(r'^BossMechanics\.ReferenceHealth\.Rows\s*=\s*"([^"]*)"', text, re.M)
        self.assertIsNotNone(rows, "the BM conf dist is not in the build worktrees")
        heroic_row = next(r for r in rows[1].split() if r.startswith("60h:")).split(":")
        self.assertEqual(round(int(heroic_row[2]) * 0.10), BOSS_MELEE)  # the tank column

    def test_the_header_table_names_exactly_the_bosses_and_adds_this_file_overrides(self):
        header = _header_health()
        expected = {name for name, _base in BOSSES.values()} | {"kRisenInmate", "kStockadeRioter"}
        self.assertEqual({n for n in header if n not in ("kStormTheRoom",)}, expected)
        self.assertEqual(_header_constant("kRisenStockadeGuard"), RISEN_STOCKADE_GUARD_HEALTH)

    def test_the_guards_deal_no_melee_by_data(self):
        overrides = _overrides(self.heroic)
        for entry in GUARDS:
            self.assertEqual(overrides[entry], {"melee": GUARD_MELEE}, entry)

    def test_the_unscaled_adds_follow_the_header_once_declared(self):
        overrides = _overrides(self.heroic)
        header = _header_health()
        expected = {301521: header["kRisenInmate"][1], 301526: header["kStockadeRioter"][1]}
        self.assertEqual(expected, ADD_HEALTH)
        self.assertEqual(RIOTER_MELEE, 64)
        for entry, health in ADD_HEALTH.items():
            self.assertEqual(entry in overrides, entry in self.declared, entry)
            if entry in overrides:
                self.assertEqual(overrides[entry], {"health": health, **({"melee": RIOTER_MELEE}
                                                                         if entry == 301526 else {})}, entry)
        self.assertNotIn(301522, overrides)  # heroic only: a level 60 body already

    def test_the_predicted_ids_in_the_source_are_the_lock_mint_order(self):
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(ids), sorted(ids, key=ids.get))  # ids follow the entry order
        self.assertEqual(min(ids.values()), FIRST_HEROIC_ID)
        self.assertEqual(sorted(ids.values()), list(range(FIRST_HEROIC_ID, FIRST_HEROIC_ID + len(ids))))
        self.assertEqual(sorted(e for e in ids if e >= 300000), sorted((*GUARDS, *KIT_HEROIC)))
        self.assertTrue(set(BOSSES) <= set(ids))
        self.assertFalse(set(ids) & {*SKIPPED, EXTRA_NPC, EXTRA_TRIGGER, NORMAL_ONLY_MARLOWE})

    def test_the_npc_packages_predictions_are_the_kit_part_of_the_table(self):
        ids = _source_table("_HEROIC_ID")
        predicted = _load_common().HEROIC_PREDICTED
        self.assertEqual(predicted, {e: h for e, h in ids.items() if e >= 300000})

    def test_the_text_scan_agrees_with_the_real_npc_package(self):
        """Whatever creature_template() rows the real package declares, the scan sees (a miss would leave a declared
        unit on the tier's body: R1-KIT M-4 of the Scarlet Monastery build)."""
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "world" / "dungeons").mkdir(parents=True)
            shutil.copytree(KIT_DIR, root / "npcs" / "stormwind_stockade", ignore=shutil.ignore_patterns("__pycache__"))
            (root / "world" / "dungeons" / "stormwind_stockade.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
            entry, _reg = _entry(root)
        overrides = _overrides(entry["heroic"])
        for unit in ADD_HEALTH:
            self.assertEqual(unit in overrides, unit in self.declared, unit)

    def test_a_kit_override_appears_when_a_source_file_declares_the_template(self):
        cases = {
            "literal": ("g = creature_template(301521, 'Risen Inmate', **{})\n", True),
            "constant": ("RISEN = 301521\ng = creature_template(RISEN, 'Risen Inmate')\n", True),
            "constant with a comment": ("RISEN = 301521  # D3\ng = creature_template(RISEN, 'Risen Inmate')\n", True),
            "helper": ("def _unit(entry, name):\n    return creature_template(entry, name)\n"
                       "g = _unit(301521, 'Risen Inmate')\n", True),
            "docstring": ('"""creature_template(301521, ...) is named here and is not a declaration."""\n', False),
            "comment": ("# creature_template(301521, 'Risen Inmate')\n", False),
            "columns edit": ("creature_template_columns(301521, x=1)\n", False),
            "other unit": ("w = creature_template(301523, 'Powder Spark')\n", False),
        }
        for label, (text, expected) in cases.items():
            with self.subTest(label), tempfile.TemporaryDirectory() as d:
                root = _fixture(Path(d), kit_text={"hard_mode.py": text})
                entry, _reg = _entry(root)
            overrides = _overrides(entry["heroic"])
            self.assertEqual(301521 in overrides, expected)
            if expected:
                self.assertEqual(overrides[301521]["health"], ADD_HEALTH[301521])

    def test_every_override_names_a_listed_creature(self):
        with tempfile.TemporaryDirectory() as d:
            kit = "\n".join(f"u{entry} = creature_template({entry}, 'x')" for entry in ADD_HEALTH) + "\n"
            root = _fixture(Path(d), kit_text={"all.py": kit})
            entry, _reg = _entry(root)
        listed = {c["entry"] for c in entry["creatures"]}
        overrides = set(_overrides(entry["heroic"]))
        for unit in overrides:
            self.assertIn(unit, listed)
        self.assertTrue(set(ADD_HEALTH) <= overrides)

    def test_the_finder_entry_and_the_conf_lines(self):
        text = LFG_HEROIC_FILE.read_text(encoding="utf-8")
        self.assertIn(f"lfg_heroic({FINDER_HEROIC}, normal={FINDER_NORMAL}, group=CLASSIC_HEROIC)", text)
        # the normal row is Alliance-only on the client: opened to both factions (handoff 7 #26 A) before the copy
        self.assertIn(f"lfg_override({FINDER_NORMAL}, faction=-1)", text)
        self.assertLess(text.index(f"lfg_override({FINDER_NORMAL}, faction=-1)"),
                        text.index(f"lfg_heroic({FINDER_HEROIC}, normal={FINDER_NORMAL}"))
        gate = re.search(r'^ContentGate\.Open\.Instances\.EasternKingdoms\s*=\s*"([^"]*)"',
                         CONTENT_GATE_DIST.read_text(), re.M)
        self.assertIsNotNone(gate)
        self.assertIn("34:N,H", gate[1].split())
        self.assertNotIn("34:N", gate[1].split())  # the old, normal-only token is gone
        self.assertIn("33:N,H", gate[1].split())  # the neighbors stay
        self.assertIsNotNone(BM_CONF_DIST, "the BM worktree's conf dist is missing")
        bm = re.search(r'^BossMechanics\.ReferenceHealth\.MapLevels\s*=\s*"([^"]*)"', BM_CONF_DIST.read_text(), re.M)
        self.assertIsNotNone(bm)
        self.assertIn("34h:60", bm[1].split())
        self.assertNotIn("34:60", bm[1].split())  # normal reads the owner's level (24 and 25): interpolated rows
        self.assertTrue({"90h:60", "70h:60"} <= set(bm[1].split()))
        self.assertIsNotNone(DD_CONF_DIST, "the DD worktree's conf dist is missing")
        dd = re.search(r'^DungeonDifficulties\.Heroic\.Maps\s*=\s*"([^"]*)"', DD_CONF_DIST.read_text(), re.M)
        self.assertIsNotNone(dd)
        self.assertIn("34", dd[1].split())
        self.assertTrue({"36", "209", "90", "70"} <= set(dd[1].split()))

    def test_a_release_inside_revives_at_the_entrance_for_both_factions(self):
        """R-1-FW designer question (Horde graveyard, default B: the instance start for both factions). Map 34's ghost
        zone 717 releases to Goldshire (graveyard 106), but the checkpoint module (enabled) catches every spirit release
        inside a dungeon first and revives the player at the map's entrance row: map 34 has one, creature 0, order 0, at
        areatrigger 101's target, for both factions. A game_graveyard row on map 34 must NOT be added for this:
        Player::RepopAtGraveyard is also the engine's eject path (the homebind timer, a declined bind, a global reset,
        a logout with an invalid instance), and a same-map graveyard keeps the ejected player inside."""
        rows = []
        for path in sorted((CHECKPOINT_DIR / "data" / "sql" / "db-world").glob("*.sql")):
            for m in re.finditer(r"\(34,\s*0,\s*(\d+),\s*(\d+),\s*([-\d.]+),\s*([-\d.]+),\s*([-\d.]+),",
                                 path.read_text(encoding="utf-8")):
                rows.append((path.name, int(m[1]), int(m[2]), tuple(float(v) for v in m.group(3, 4, 5))))
        self.assertIn((0, 0, STOCKADE_ENTRANCE), [(i, o, xyz) for _, i, o, xyz in rows], rows)
        conf = (CHECKPOINT_DIR / "conf" / "mod_dungeon_checkpoint.conf.dist").read_text(encoding="utf-8")
        self.assertRegex(conf, r"(?m)^DungeonCheckpoint\.Enable\s*=\s*1\s*$")
        for path in sorted(PENDING_WORLD_SQL.glob("*stormwind_stockade*.sql")):
            text = path.read_text(encoding="utf-8")
            self.assertNotRegex(text, r"(?i)\b(game_graveyard|graveyard_zone)\b", path.name)


class ExpansionTest(unittest.TestCase):
    """The declaration against the live replay (warm cache: seconds; cold: a few minutes)."""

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
            # The Stockade's npc package declares the build's units (source/npcs/stormwind_stockade/) as they land
            kit = registry.load_class_package(
                KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
            )
            for key in ("creature_templates", "creature_template_models", "creature_template_edits"):
                cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
            # only the Stockade's heroic is expanded here (the other dungeons have their own tests)
            cls.dsl["dungeons"] = [e if e["map_id"] == MAP_ID else dict(e, heroic=None) for e in cls.dsl["dungeons"]]
            cls.dsl["encounter_declarations"] = [d for d in cls.dsl["encounter_declarations"]
                                                 if 536 <= d["id"] <= 540]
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
                if d["kind"] == "random" or d.get("normal") == FINDER_NORMAL
                or (d["kind"] == "override" and d["id"] == FINDER_NORMAL)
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
        (lib/dungeon_heroic.py: 'declares the full row - set difficulty_entry_1 there', or 'already has
        difficulty_entry_1 = <the predicted id>' while a lower unit has not landed yet). A boss WP declares its units
        before the others have landed and the minted id shifts until they have: `test_declared_kit_units_carry_their_
        heroic_entry` checks them, not this."""
        return [e for e in self.out.errors
                if "declares the full row - set difficulty_entry_1" in e
                or ("the normal row already has difficulty_entry_1 = " in e and re.search(r"creature 30\d{4} ->", e))]

    def test_it_is_clean(self):
        self.assertEqual((self.encounters.errors, self.encounters.warnings), ([], []))
        self.assertEqual([e for e in self.out.errors if e not in self._heroic_link_errors()], [])
        self.assertEqual(self.out.warnings, [])
        self.assertEqual((self.lfg_out.errors, self.lfg_out.warnings), ([], []))

    def test_declared_kit_units_carry_their_heroic_entry(self):
        """A heroic-bodied kit unit names its heroic id in its own `creature_template()` row: the one of the predicted
        table once every lower-numbered unit is declared too (a missing lower unit shifts the later ones down). A row
        that names none yet is the run's own ERROR, which its boss WP clears with `heroic_entry(<entry>)`."""
        predicted = _source_table("_HEROIC_ID")
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        units = sorted(e for e in predicted if e >= 300000)
        for entry in units:
            if entry not in rows:
                continue
            with self.subTest(entry=entry):
                linked = int(rows[entry].get("difficulty_entry_1") or 0)
                if not linked:
                    continue  # the run's own ERROR (filtered above): its boss WP names the id from the report
                if all(lower in rows for lower in units if lower < entry):
                    self.assertEqual(linked, predicted[entry])
                else:
                    self.assertLessEqual(linked, predicted[entry])
        if set(units) <= set(rows) and all(int(rows[e].get("difficulty_entry_1") or 0) for e in units):
            self.assertEqual(self._heroic_link_errors(), [])  # every unit landed and names its id: nothing left

    def test_five_heroic_encounters_pair_with_the_stock_rows(self):
        rows = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 1}
        self.assertEqual(sorted(rows), list(HEROIC_ENCOUNTER_IDS))
        normal = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename,
                                                       dbcfmt.DUNGEONENCOUNTER) if r["MapID"] == MAP_ID}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))  # the five stock rows, untouched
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
        self.assertEqual(sorted(r["Bit"] for r in rows.values()), list(range(5)))

    def test_the_credits_are_the_normal_creatures(self):
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        for normal_id, (heroic_id, _order, _bit, _name, credit) in ENCOUNTERS.items():
            for entry in (normal_id, heroic_id):
                self.assertEqual((int(by_entry[entry]["creditType"]), int(by_entry[entry]["creditEntry"])),
                                 (0, credit), entry)  # a heroic body credits the NORMAL entry

    def test_the_heroic_bazil_completes_the_heroic_entry(self):
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        self.assertEqual(int(by_entry[539]["lastEncounterDungeon"]), FINDER_NORMAL)  # stock: ends Finder entry 12
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in HEROIC_ENCOUNTER_IDS},
                         {e: (FINDER_HEROIC if e == HEROIC_BAZIL else 0) for e in HEROIC_ENCOUNTER_IDS})
        # the normal rows are stock: no edit of a normal link
        self.assertEqual({r["entry"] for r in self.dsl["instance_encounters"] if r.get(lfg_dungeons.LINK)}, set())

    def test_the_creature_set(self):
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        self.assertEqual({e for e in mapping if e < 300000}, {e for e in ids if e < 300000})
        for out in (*SKIPPED, EXTRA_NPC, EXTRA_TRIGGER, NORMAL_ONLY_MARLOWE, *NO_HEROIC):
            self.assertNotIn(out, mapping)
        for boss in BOSSES:
            self.assertIn(boss, mapping)  # Bruegal too: the role `boss` keeps him in the set
        declared_rows = {int(r["entry"]) for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for unit in (*GUARDS, *KIT_HEROIC):
            self.assertEqual(unit in mapping, unit in declared_rows, unit)
        block = IDS["creature_heroic"]
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        for normal, heroic in mapping.items():
            self.assertTrue(block["start"] <= heroic <= block["end"], (normal, heroic))
        self.assertEqual(len(set(mapping.values())), len(mapping))
        self.assertFalse(set(mapping.values()) & {h for n, h in locked.items() if n not in mapping})

    def test_the_predicted_lock_lines(self):
        """The ids the first write run mints: normal-entry order from 310640 for the stock set, the kit units after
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
        common = _load_common()
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        heroic_entry = self.entry["heroic_entries"]
        header = _header_health()
        for boss, (name, base) in BOSSES.items():
            with self.subTest(boss=boss):
                report = self.reports[boss]
                self.assertEqual(report.role, "boss")
                self.assertEqual(report.solved.health, header[name][1])
                self.assertEqual(report.solved.tier_row, "boss")
                row = rows[heroic_entry[boss]]
                self.assertEqual((row["minlevel"], row["maxlevel"], row["exp"]), (60, 60, 0))
                self.assertAlmostEqual(float(row["HealthModifier"]) * base, header[name][1], delta=1.0, msg=boss)
                self.assertEqual(int(row["CreatureImmunitiesId"]), common.IMMUNITY_BOSS_STUN)
                self.assertEqual(int(row["flags_extra"]), common.BOSS_FLAGS_EXTRA)  # bind + both assist flags
                self.assertEqual(int(row["flags_extra"]) & 1, 1)  # INSTANCE_BIND
                self.assertEqual(float(row["detection_range"]), common.BOSS_DETECTION_RANGE)
                self.assertEqual((row["AIName"], row["ScriptName"]), ("", ""))  # the normal entry's script runs
                lootid = _source_table("_HEROIC_ID")[boss] if OWN_LOOT and boss in _own_loot_entries() else boss
                self.assertEqual(int(row["lootid"]), lootid)
                self.assertEqual(int(row["KillCredit1"]), 0)

    def test_the_boss_melee_is_decision_4b(self):
        for boss in BOSSES:
            solved = self.reports[boss].solved
            swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
            self.assertAlmostEqual(swing, BOSS_MELEE, delta=5, msg=boss)

    def test_the_guards_are_tier_bodies_that_deal_nothing_by_data(self):
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        heroic_entry = self.entry["heroic_entries"]
        for entry in GUARDS:
            with self.subTest(entry=entry):
                if entry not in heroic_entry:
                    self.skipTest("the guard's template is not declared yet")
                report = self.reports[entry]
                self.assertEqual((report.role, report.solved.tier_row), ("trash", "normal"))  # rank 0: not elite
                row = rows[heroic_entry[entry]]
                self.assertEqual((row["minlevel"], row["maxlevel"]), (60, 60))
                self.assertLess(float(row["DamageModifier"]), 0.01)  # a hit of 1: nothing by data
                swing = (report.solved.min_damage + report.solved.max_damage) / 2 * 2000 / report.solved.swing_ms
                self.assertAlmostEqual(swing, GUARD_MELEE, delta=0.5)
                self.assertEqual(int(row["flags_extra"]) & 1, 0)  # no bind on a guard
                normal = next(r for r in self.dsl["creature_templates"] if int(r["entry"]) == entry
                              and not r.get(dungeon_heroic.DERIVED))
                predicted = _source_table("_HEROIC_ID")[entry]
                self.assertEqual(int(normal["difficulty_entry_1"]), predicted)  # the template names the prediction
                self.assertLessEqual(heroic_entry[entry], predicted)  # the run mints it, lower while units are missing

    def test_the_unscaled_adds(self):
        heroic_entry = self.entry["heroic_entries"]
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        for entry, health in ADD_HEALTH.items():
            if entry in heroic_entry:
                with self.subTest(entry=entry):
                    self.assertEqual(self.reports[entry].solved.health, health)
                    if entry == 301526:
                        report = self.reports[entry]
                        solved = report.solved
                        swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
                        self.assertAlmostEqual(swing, RIOTER_MELEE, delta=1)
                    self.assertEqual((rows[heroic_entry[entry]]["minlevel"], rows[heroic_entry[entry]]["maxlevel"]),
                                     (60, 60))

    def test_the_trash_takes_the_tier_as_it_is(self):
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        heroic_entry = self.entry["heroic_entries"]
        tier = {0: ("normal", 15_000, 200), 1: ("elite", 46_250, 550), 2: ("rare", 92_500, 900),
                4: ("rare", 92_500, 900)}
        for entry in TRASH:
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
        """S0's rev drops the SmartAI of the six bosses the rework scripts; whatever is widened is SmartAI that
        stays."""
        replaced = set(BOSSES)
        blocks = [b for b in self.out.smart_blocks if "UPDATE `smart_scripts` " in b]
        widened = {int(g) for b in blocks for g in re.findall(r"`entryorguid` = (\d+)", b)}
        self.assertFalse(widened & replaced, sorted(widened & replaced))

    def test_every_spawn_goes_to_heroic_except_the_event_and_marlowe(self):
        """By guid, not by a note's count: a later hand spawn (Marlowe, normal only) changes the counts, and after the
        write run there is nothing left to set."""
        for table in ("creature", "gameobject"):
            events = self.live.event_guids.get(table, set())
            blocks = [b for b in self.out.spawn_blocks if f"UPDATE `{table}` " in b]
            guids = {int(g) for block in blocks for g in re.findall(r"\d+", block.split("`guid` IN (")[1])} \
                if blocks else set()
            for guid, row in self.out_live_spawns[table].items():
                if guid in events or spawn_state.spawn_entry(row) == NORMAL_ONLY_MARLOWE:
                    self.assertNotIn(guid, guids, (table, guid))
                    continue
                # set by these blocks or carrying the bit already (the hand spawns of the boss WPs' revs)
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT,
                                (table, guid))
        self.assertTrue(self.out_live_spawns["creature"], "no live creature spawn of map 34: the replay is empty")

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
        self.assertEqual(len(back_de), len(base_de) + 5)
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

    def test_the_normal_entry_is_opened_to_both_factions(self):
        stock = self._stock()[FINDER_NORMAL]
        self.assertEqual(int(stock["Faction"]), 1)  # the stock row is Alliance-only on the client
        row = self._rows()[FINDER_NORMAL]
        self.assertEqual(int(row["Faction"]), -1)
        for column in ("Name_Lang_enUS", "MapID", "TypeID", "Difficulty", "Group_Id", "Flags", "MinLevel", "MaxLevel",
                       "Target_Level", "TextureFilename", "ExpansionLevel"):
            self.assertEqual(row[column], stock[column], column)  # nothing else of the row moves
        client = lfg_dungeons.client_dungeon_rows(self.dsl["lfg_dungeons"])
        self.assertEqual(int(client[FINDER_NORMAL]["Faction"]), -1)

    def test_the_heroic_entry(self):
        row = self._rows()[FINDER_HEROIC]
        stock = self._stock()
        self.assertEqual(row["Name_Lang_enUS"], stock[FINDER_NORMAL]["Name_Lang_enUS"])
        self.assertEqual((row["TypeID"], row["Difficulty"], row["Group_Id"], row["MapID"], row["Flags"]),
                         (5, 1, 12, MAP_ID, 3))
        self.assertEqual((row["MinLevel"], row["MaxLevel"]), (60, 62))
        self.assertEqual(row["TextureFilename"], stock[FINDER_NORMAL]["TextureFilename"])
        self.assertEqual(int(row["Faction"]), -1)  # the heroic copy follows the edited normal row
        # stock entry 12 has no lfg_dungeon_template row (the Finder falls back to the areatrigger): the copy has none
        self.assertNotIn(FINDER_NORMAL, self.lfg_inputs.positions)
        self.assertNotIn(FINDER_HEROIC, {t["dungeonId"] for t in self.dsl["lfg_dungeon_templates"]})

    def test_the_client_lfg_file_gains_the_new_row_and_random_classic_heroic_draws_it(self):
        base = dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename, dbcfmt.LFGDUNGEONS)
        merged = {r["ID"]: r for r in base}
        merged.update(lfg_dungeons.client_dungeon_rows(self.dsl["lfg_dungeons"]))
        new = set(merged) - {r["ID"] for r in base}
        self.assertIn(FINDER_HEROIC, new)
        self.assertEqual(int(merged[FINDER_NORMAL]["Faction"]), -1)  # the edited stock row replaces the stock one
        pool = {i for i, r in merged.items() if r["Group_Id"] == 12 and r["TypeID"] == 5}
        self.assertIn(FINDER_HEROIC, pool)


if __name__ == "__main__":
    unittest.main()
