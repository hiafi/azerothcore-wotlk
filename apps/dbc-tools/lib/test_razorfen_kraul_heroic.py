"""
Razorfen Kraul's heroic declaration (Razorfen Kraul build, WP-H): source/world/dungeons/razorfen_kraul.py as
generate.py loads it, the heroic Finder entry 335 of source/world/lfg_classic_heroic.py and the three conf lines (the
content gate's `47:N,H`, BM's `MapLevels` pin `47h:60`, DD's `Heroic.Maps` += 47).

Covered: the heroic() arguments (MapDifficulty 1015 with MaxPlayers 5, dungeon_access 137, DungeonEncounter
1164-1169, spawn masks, no event spawns, the quest NPCs pinned normal-only entry-wide and Spearhide B by guid), the
roles / extra declarations, the boss overrides against RazorfenKraulRework.h's `Health` table (handoff 3.6), the heroic
melee of decision 4 B, the boss columns the heroic copy reads from the edited normal rows, the kit units' overrides
following their `creature_template()` declarations (a docstring or comment naming the entry does not count; the text
scan agrees with the real npc package), the predicted heroic ids (`_HEROIC_ID`, `HEROIC_PREDICTED`, each kit row's
`difficulty_entry_1`), and the expansion against the live replay: no ERROR or WARNING beyond the named ones, the six
heroic encounters paired with the stock rows in (OrderIndex, Bit, ID) order and their credits, the Finder end (the
heroic Charlga 1169 ends 335), the creature set and the predicted heroic_ids.lock lines (310756 on), the bosses'
INSTANCE_BIND, immunity, assist flags and detection range, the tier's trash, the spawn masks (every hidden spawn stays
hidden, Willix and Heralath and Spearhide B stay normal-only) and the client MapDifficulty.dbc / DungeonEncounter.dbc
rows (the patch-Z merge). Heroic predictions hold until the write run mints heroic_ids.lock: every test that reads a
predicted id accepts the state before it (a prediction) and after it (the lock's lines, the same numbers).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_heroic.py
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

DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "razorfen_kraul.py"
LFG_HEROIC_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_heroic.py"
LFG_SECTIONS_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_sections.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
LOGIC_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
HEADER = LOGIC_DIR / "RazorfenKraulRework.h"
CONTENT_GATE_DIST = REPO_ROOT / "modules" / "mod-content-gate" / "conf" / "content_gate.conf.dist"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

# The BM and DD modules are separate repositories with their own worktrees: the conf dists are read from the build's
# worktrees first (its own edit), else from the module directories of this checkout when they are present there.
_WORKTREES = Path("/home/plex/wow_server/worktrees")


def _first_existing(*paths: Path) -> Path | None:
    return next((p for p in paths if p.exists()), None)


BM_CONF_DIST = _first_existing(
    _WORKTREES / "boss-mechanics-razorfen-kraul" / "conf" / "mod_boss_mechanics.conf.dist",
    REPO_ROOT / "modules" / "mod-boss-mechanics" / "conf" / "mod_boss_mechanics.conf.dist",
)
DD_CONF_DIST = _first_existing(
    _WORKTREES / "mod-dungeon-difficulties-razorfen-kraul" / "conf" / "mod_dungeon_difficulties.conf.dist",
    REPO_ROOT / "modules" / "mod-dungeon-difficulties" / "conf" / "mod_dungeon_difficulties.conf.dist",
)

MAP_ID = 47
MAP_DIFFICULTY_ID, ACCESS_ID = 1015, 137
HEROIC_ENCOUNTER_IDS = tuple(range(1164, 1170))
# normal id -> (heroic id, OrderIndex, Bit, name, creature credit): the pairing is (OrderIndex, Bit, ID), which is NOT
# the boss slot order (Jargba's OrderIndex is -1000)
ENCOUNTERS = {
    440: (1164, -1000, 2, "Death Speaker Jargba", 4428),
    438: (1165, 0, 0, "Roogug", 6168),
    439: (1166, 1000, 1, "Aggem Thorncurse", 4424),
    441: (1167, 3000, 3, "Overlord Ramtusk", 4420),
    883: (1168, 3500, 5, "Agathelos the Raging", 4422),
    443: (1169, 4000, 4, "Charlga Razorflank", 4421),
}
# the one Finder section: heroic entry -> (normal entry, the heroic final encounter)
FINDER = {335: (16, 1169)}
FINDER_NORMAL_ENTRIES = (16,)

# Heroic boss health: RazorfenKraulRework.h `Health` (handoff 3.6; the single source every boss WP reads). entry ->
# (the `kName{ normal, heroic }` constant, heroic health).
BOSSES = {
    6168: ("kRoogug", 390_000),
    4428: ("kJargba", 430_000),
    4424: ("kAggem", 430_000),
    4420: ("kRamtusk", 330_000),
    4842: ("kHalmgar", 250_000),
    4422: ("kAgathelos", 336_000),     # R3 (HANDOFF s10): 480,000 - 30%
    4425: ("kBlindHunter", 250_000),
    4421: ("kCharlga", 500_000),
    301898: ("kTaintedBlood", 250_000),
}
BOSS_ROLE_FROM_EXTRACTION = (4842, 4425)  # the extraction's trash (Halmgar) and npc (Blind Hunter): bosses here
EXTRA_BOSS = 301898  # the mini boss: an extra with a hand spawn (guid 3018980, rev_the_tainted_blood)
NPCS = (4508, 4510)  # Willix and Heralath: the escort quest's NPCs, no heroic body, normal-only
# the heroic bosses' melee: about 10% of the `47h:60` tank row (4,110) a 2.0 s swing (Uldaman decision 4 B)
BOSS_MELEE = 411
TIER_MELEE = {"normal": 200, "elite": 550, "rare": 900}
# stock adds the scripts resize: entry -> (constant, heroic health, melee a 2.0 s swing or None for the tier's)
STOCK_ADDS = {
    6021: ("kBoarSpirit", 60_000, None),       # Aggem's Boar Spirit (elite tier melee)
    4438: ("kSpearhide", 40_000, BOSS_MELEE),  # Ramtusk's Razorfen Spearhide (a rare-rank add on the boss melee)
}
# kit units with their own heroic body: entry -> (heroic health, the header constant, melee 1 for DamageModifier 0)
KIT_ADDS = {
    301889: (150_000, "kStoneRumbler", None),   # Halmgar's Stone Rumbler (elite tier melee)
    301890: (4_000, "kEarthbindTotem", 1),      # Halmgar's Earthbind Totem
    301899: (15_000, "kClot", 1),               # The Tainted Blood's Clot (R2: 30,000 halved)
}
# units that never get a heroic body: the slick stalker, Stolen Body, the banner, the war band (heroic-only, level 60),
# Charlga's pool and stain stalkers, the hard mode's units (D8H), the tainted puddle and the quest goblins
NO_HEROIC = (301875, 301876, 301880, 301882, 301885, 301886, 301887, 301891, 301892, 301894, 301895, 301896, 301897,
             301900)
NORMAL_ONLY = (4508, 4510, 301875, 301876)  # Willix, Heralath and the quest goblins (the dungeon quests WP adds them)
SPEARHIDE_B_GUID = 87388  # stays normal-only: the heroic Totemic takes its spot (D4)
SPEARHIDE_A_GUID = 87387  # the one heroic Spearhide
# spawnMask 0 by the boss WPs' revs (Roogug 87286 87289 87294 87351, Aggem 87352 87353 87362 87363 87374, the Tainted
# Blood 87319 87429): hidden on every difficulty, so they stay hidden on heroic
HIDDEN_BY_REVS = (87286, 87289, 87294, 87351, 87352, 87353, 87362, 87363, 87374, 87319, 87429)
EXTRA_TRASH = tuple(sorted(KIT_ADDS))
FIRST_HEROIC_ID = 310756  # the lock ends at 310755 (Wailing Caverns' Nightmare Thorn)
# shared stock summons (the Lava Spout Totem, the Earthgrab Totem) that already hold their lines of Zul'Farrak's heroic:
# this map skips them (as Uldaman and Dire Maul do) and the write run mints no second line
ALREADY_LOCKED = {6017: 310504, 6066: 310505}
# the PLAYER shaman's Earthbind Totem (spell 2484): skipped, never a heroic entry, or every shaman's totem on every
# heroic map (and 25-player raid) is built from a level 60 heroic body (Creature::InitEntry; R-1-FW M-1)
PLAYER_TOTEM = 2630
SKIPPED = (PLAYER_TOTEM, *sorted(ALREADY_LOCKED))
STOCK_SET = (2992, 4420, 4421, 4422, 4424, 4425, 4427, 4428, 4435, 4436, 4437, 4438, 4440, 4442, 4511, 4512,
             4514, 4515, 4516, 4517, 4518, 4519, 4520, 4522, 4523, 4525, 4526, 4528, 4530, 4531, 4532, 4534, 4535,
             4538, 4539, 4541, 4623, 4625, 4842, 6016, 6021, 6035, 6168)  # the freshly minted stock set (43)
KIT_RANGE = range(301870, 301920)
BOSS_IMMUNITY = {4421: 1978}  # Charlga's set (s7 #8); every other boss reads 1977


def _header_numbers(constant: str) -> tuple[int, ...]:
    """The numbers of `<constant>{ a, b[, c] }` in RazorfenKraulRework.h."""
    return _numbers(HEADER, constant)


def _numbers(path: Path, constant: str) -> tuple[int, ...]:
    text = path.read_text(encoding="utf-8")
    m = re.search(rf"\b{constant}\{{\s*(\d+),\s*(\d+)(?:,\s*(\d+))?\s*\}}", text)
    assert m, f"{path.name}: {constant}"
    return tuple(int(v) for v in m.groups() if v is not None)


def _source_table(name: str) -> dict:
    """A module-level literal dict of razorfen_kraul.py (`_HEROIC_ID`)."""
    text = DUNGEON_FILE.read_text(encoding="utf-8")
    found = re.search(rf"^{name} = (\{{.*?^\}}|\{{[^\n]*\}})", text, re.M | re.S)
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
    """The entries source/npcs/razorfen_kraul/*.py declares with creature_template(<entry>, ...) or a private helper
    taking the entry first (a literal or a module constant), outside docstrings and comments."""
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
    (root / "npcs" / "razorfen_kraul").mkdir(parents=True)
    (root / "world" / "dungeons" / "razorfen_kraul.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
    for name, text in (kit_text or {}).items():
        (root / "npcs" / "razorfen_kraul" / name).write_text(text)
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
        # one row and one access row for the map: nothing else of it
        self.assertEqual([r["ID"] for r in self.reg.map_difficulties if r["MapID"] == MAP_ID], [MAP_DIFFICULTY_ID])

    def test_spawns_go_to_heroic_and_the_quest_npcs_are_pinned_to_normal(self):
        self.assertTrue(self.heroic["spawn_mask"])
        self.assertFalse(self.heroic["event_spawns"])
        # Willix 4508, Heralath 4510 and the two quest goblins 301875 / 301876 (the dungeon quests WP adds them): the
        # quests WP may add more givers to `_NORMAL_ONLY_CREATURES`, so the pin must hold at least these four
        self.assertTrue(set(NORMAL_ONLY) <= set(self.heroic["normal_only_creatures"]))
        # one spawn of an entry the heroic hides by guid: Spearhide B (the heroic Totemic stands on its spot)
        self.assertIn(SPEARHIDE_B_GUID, self.heroic["normal_only_spawns"])
        self.assertNotIn(SPEARHIDE_A_GUID, self.heroic["normal_only_spawns"])
        self.assertNotIn(4438, self.heroic["normal_only_creatures"])  # the entry itself is widened (spawn A)

    def test_no_stock_encounter_row_is_repointed(self):
        # the six stock rows keep their names, bits and credits (the rares and the mini boss have no row, no new
        # normal row is declared)
        self.assertEqual([d for d in self.reg.encounter_declarations if d["id"] in ENCOUNTERS], [])
        self.assertEqual([d for d in self.reg.encounter_declarations if d.get("map_id") == MAP_ID], [])

    def test_the_header_names_the_same_ids_and_finder_entry(self):
        text = HEADER.read_text(encoding="utf-8")
        normal = re.search(r"kEncounterNormal\{ \{\s*([\d, ]+) \} \}", text)
        heroic = re.search(r"kEncounterHeroic\{ \{\s*([\d, ]+) \} \}", text)
        self.assertIsNotNone(normal)
        self.assertIsNotNone(heroic)
        self.assertEqual(sorted(int(x) for x in normal[1].split(",")), sorted(ENCOUNTERS))
        # the header lists both arrays by slot; the heroic copy of each slot is the one the expansion pairs with its
        # normal row by (OrderIndex, Bit, ID) (ENCOUNTERS above)
        self.assertEqual(sorted(int(x) for x in heroic[1].split(",")), list(HEROIC_ENCOUNTER_IDS))
        by_slot = [(int(n), int(h)) for n, h in zip(normal[1].split(","), heroic[1].split(","))]
        self.assertEqual(by_slot, [(n, ENCOUNTERS[n][0]) for n, _h in by_slot])
        (finder, (normal_entry, _end)), = FINDER.items()
        self.assertEqual(int(re.search(r"kLfgHeroic = (\d+);", text)[1]), finder)
        self.assertEqual(int(re.search(r"kLfgNormal = (\d+);", text)[1]), normal_entry)
        self.assertEqual(int(re.search(r"kMapDifficultyHeroic = (\d+);", text)[1]), MAP_DIFFICULTY_ID)
        self.assertEqual(int(re.search(r"kAccessRequirementHeroic = (\d+);", text)[1]), ACCESS_ID)

    def test_roles_and_extras(self):
        by_entry = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in BOSSES:
            self.assertEqual(by_entry[entry]["role"], "boss", entry)
        for entry in BOSS_ROLE_FROM_EXTRACTION:
            self.assertEqual(by_entry[entry]["source"], "extracted", entry)  # the extraction lists them trash / npc
        self.assertEqual(by_entry[EXTRA_BOSS]["source"], "extra")
        self.assertEqual(by_entry[EXTRA_BOSS]["spawns"], 1)  # the hand spawn of rev_the_tainted_blood
        for entry in NPCS:
            self.assertEqual(by_entry[entry]["role"], "npc", entry)  # no heroic body, normal-only
        self.assertEqual(self.entry["skip"], SKIPPED)  # the player totem and the two shared totems of Zul'Farrak
        for extra in EXTRA_TRASH:
            self.assertEqual(by_entry[extra]["source"], "extra", extra)
            self.assertEqual(by_entry[extra]["role"], "trash", extra)
            self.assertTrue(by_entry[extra]["summoned_by"], extra)  # a summon: no spawns, free text names who
            self.assertEqual(by_entry[extra]["spawns"], 0, extra)
        for not_declared in NO_HEROIC:
            if not_declared in NORMAL_ONLY:
                # the quests WP declares the goblins (npc role, spawned) when it lands: no heroic body either way
                if not_declared in by_entry:
                    self.assertEqual(by_entry[not_declared]["role"], "npc", not_declared)
                continue
            self.assertNotIn(not_declared, by_entry)  # run on their normal entry or have no body at all

    def test_the_boss_overrides_are_the_headers_heroic_health_and_decision_4b_melee(self):
        overrides = _overrides(self.heroic)
        loot = _own_loot_entries()
        for entry, (constant, expected) in BOSSES.items():
            with self.subTest(entry=entry):
                self.assertEqual(_header_numbers(constant)[1], expected)
                self.assertEqual(overrides[entry]["health"], expected)
                self.assertEqual(overrides[entry]["melee"], BOSS_MELEE)
                self.assertNotIn("tier", overrides[entry])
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

    def test_the_stock_adds_follow_the_header(self):
        overrides = _overrides(self.heroic)
        for entry, (constant, health, melee) in STOCK_ADDS.items():
            with self.subTest(entry=entry):
                self.assertEqual(_header_numbers(constant)[1], health)
                self.assertEqual(overrides[entry], {"health": health, **({"melee": melee} if melee else {})})

    def test_the_kit_adds_follow_the_header_once_declared(self):
        overrides = _overrides(self.heroic)
        for entry, (health, constant, melee) in KIT_ADDS.items():
            with self.subTest(entry=entry):
                self.assertEqual(_header_numbers(constant)[1], health)
                self.assertEqual(entry in overrides, entry in self.declared, entry)
                if entry in overrides:
                    self.assertEqual(overrides[entry], {"health": health, **({"melee": melee} if melee else {})},
                                     entry)

    def test_the_predicted_ids_in_the_source_are_the_lock_mint_order(self):
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(ids), sorted(ids, key=ids.get))  # ids follow the entry order
        self.assertEqual(min(ids.values()), FIRST_HEROIC_ID)
        self.assertEqual(sorted(ids.values()), list(range(FIRST_HEROIC_ID, FIRST_HEROIC_ID + len(ids))))
        self.assertEqual(sorted(e for e in ids if e < 300000), list(STOCK_SET))
        self.assertEqual(sorted(e for e in ids if e >= 300000), sorted([*KIT_ADDS, EXTRA_BOSS]))
        self.assertTrue(set(BOSSES) <= set(ids))
        self.assertFalse(set(ids) & set(NO_HEROIC))
        self.assertFalse(set(ids) & set(NPCS))
        # the stock set is 43 entries minted here (46 hostile entries less the two shared totems that hold lines and
        # the player totem)
        self.assertEqual(len([e for e in ids if e < 300000]), 43)
        self.assertFalse(set(ids) & set(SKIPPED))

    def test_the_npc_package_predictions_are_the_same_numbers(self):
        """HEROIC_PREDICTED of source/npcs/razorfen_kraul/_common.py is the kit part of `_HEROIC_ID`."""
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
            shutil.copytree(KIT_DIR, root / "npcs" / "razorfen_kraul", ignore=shutil.ignore_patterns("__pycache__"))
            (root / "world" / "dungeons" / "razorfen_kraul.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
            entry, _reg = _entry(root)
        overrides = _overrides(entry["heroic"])
        for unit in KIT_ADDS:
            self.assertEqual(unit in overrides, unit in self.declared, unit)
        self.assertEqual(self.declared & set(KIT_ADDS), set(KIT_ADDS), "a kit add is not declared by any npc file")

    def test_a_kit_override_appears_when_a_source_file_declares_the_template(self):
        cases = {
            "literal": ("g = creature_template(301889, 'Stone Rumbler', **{})\n", True),
            "constant": ("RUMBLER = 301889\ng = creature_template(RUMBLER, 'Stone Rumbler')\n", True),
            "constant with a comment": ("RUMBLER = 301889  # D5\ng = creature_template(RUMBLER, 'Rumbler')\n", True),
            "helper": ("def _unit(entry, name):\n    return creature_template(entry, name)\n"
                       "g = _unit(301889, 'Stone Rumbler')\n", True),
            "docstring": ('''"""creature_template(301889, ...) is named here and is not a declaration."""\n''', False),
            "comment": ("# creature_template(301889, 'Stone Rumbler')\n", False),
            "columns edit": ("creature_template_columns(301889, x=1)\n", False),
            "other unit": ("w = creature_template(301891, 'Blood of Agamaggan')\n", False),
        }
        for label, (text, expected) in cases.items():
            with self.subTest(case=label), tempfile.TemporaryDirectory() as d:
                root = _fixture(Path(d), kit_text={"earthcaller_halmgar.py": text})
                entry, _reg = _entry(root)
                self.assertEqual(301889 in _overrides(entry["heroic"]), expected)

    def test_an_added_kit_unit_that_never_lands_gets_no_override(self):
        with tempfile.TemporaryDirectory() as d:
            root = _fixture(Path(d))  # an empty npc package: no kit unit declared at all
            entry, _reg = _entry(root)
        self.assertTrue(set(KIT_ADDS).isdisjoint(_overrides(entry["heroic"])))

    def test_the_declared_kit_rows_name_their_heroic_entry(self):
        """Each heroic-bodied kit unit's full `creature_template()` row carries `difficulty_entry_1` =
        heroic_entry(<its entry>): the predicted id, or the lock's line after the write run (the same number). The
        rows name it through the file's tolerant helper (`_heroic_column` / `heroic_link`, which only drop it while no
        prediction exists, and the prediction is there)."""
        text = {path.name: path.read_text(encoding="utf-8") for path in KIT_DIR.glob("*.py")}
        for entry, name in ((301889, "STONE_RUMBLER"), (301890, "EARTHBIND_TOTEM"), (301898, "THE_TAINTED_BLOOD"),
                            (301899, "CLOT")):
            with self.subTest(entry=entry):
                self.assertTrue(any(re.search(rf"\*\*(_heroic_column|heroic_link)\({name}\)", body)
                                    for body in text.values()))

    def test_the_boss_columns_are_the_normal_rows_the_kits_build_on(self):
        """The heroic copy reads the normal row after the run's creature_template_columns() edits: the immunity set,
        INSTANCE_BIND with both assist flags and detection range 12 are the kit's (_common.boss_columns), so a boss that
        stops carrying them would lose them on heroic too."""
        common = _load_common()
        self.assertEqual(common.BOSS_FLAGS_EXTRA, 0x00000001 | 0x02000000 | 0x04000000)
        self.assertEqual(common.BOSS_DETECTION_RANGE, 12.0)
        self.assertEqual(common.IMMUNITY_RFK_BOSS, 1977)
        self.assertEqual(common.IMMUNITY_CHARLGA, BOSS_IMMUNITY[4421])

    def test_the_conf_dists(self):
        gate = CONTENT_GATE_DIST.read_text(encoding="utf-8")
        kalimdor = re.search(r'^ContentGate\.Open\.Instances\.Kalimdor\s*=\s*"([^"]*)"', gate, re.M)
        self.assertIsNotNone(kalimdor)
        self.assertIn("47:N,H", kalimdor[1].split())
        self.assertNotIn("47:N", kalimdor[1].split())
        bm_levels = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.MapLevels").split()
        self.assertIn("47h:60", bm_levels)  # the heroic (all level 60 bodies) and the hard mode read the 60h row
        # normal stays unpinned (handoff 7 #3 A): the level 26 and 27 bosses read the interpolated rows 20 and 35
        # (1,595 / 1,603 and 1,644 / 1,655), the adds at their own level
        self.assertFalse([p for p in bm_levels if p.startswith("47:")], "normal Razorfen Kraul must stay unpinned")
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows").split()
        self.assertIn("20:1300:1290", rows)
        self.assertIn("35:2038:2072", rows)
        self.assertIn("60h:4120:4110", rows)
        dd = _conf_value(DD_CONF_DIST, "DungeonDifficulties.Heroic.Maps").split()
        self.assertIn("47", dd)
        self.assertTrue({"36", "209", "90", "70", "34", "429", "43"} <= set(dd))
        # both modules' text and the shipped value agree on the string that grew
        bm_text = BM_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(bm_text.count("43h:60 47h:60"), 2)
        dd_text = DD_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(dd_text.count("429 43 47"), 3)  # the example, the shipped list in the text and the value


def _load_common():
    """source/npcs/razorfen_kraul/_common.py as a module (the dungeon files never import the npc packages)."""
    import importlib.util  # noqa: PLC0415

    spec = importlib.util.spec_from_file_location("wc_common_for_heroic_test", KIT_DIR / "_common.py",
                                                  submodule_search_locations=[str(KIT_DIR)])
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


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
            # The npc package declares the build's units (source/npcs/razorfen_kraul/) as they land
            kit = registry.load_class_package(
                KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
            )
            for key in ("creature_templates", "creature_template_models", "creature_template_edits"):
                cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
            # only Razorfen Kraul' heroic is expanded here (the other dungeons have their own tests)
            cls.dsl["dungeons"] = [e if e["map_id"] == MAP_ID else dict(e, heroic=None) for e in cls.dsl["dungeons"]]
            cls.dsl["encounter_declarations"] = [d for d in cls.dsl["encounter_declarations"]
                                                 if d["id"] in ENCOUNTERS]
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
            # sections file declares nothing for map 47 (stock entry 16 ends on Charlga already)
            heroic = registry.load_class_file(LFG_HEROIC_FILE, ids_cfg=IDS)
            cls.dsl["lfg_group_declarations"] = list(heroic.lfg_group_declarations)
            cls.dsl["lfg_dungeon_declarations"] = [
                d for d in heroic.lfg_dungeon_declarations
                if d["kind"] == "random" or d.get("normal") in FINDER_NORMAL_ENTRIES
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
        difficulty_entry_1 = <the predicted id>' while a lower unit has not landed yet). INT's reconcile sets them:
        `test_declared_kit_units_carry_their_heroic_entry` checks them, not this."""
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
        that names none yet is the run's own ERROR (filtered above)."""
        predicted = _source_table("_HEROIC_ID")
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        units = sorted(e for e in predicted if e >= 300000)
        for entry in units:
            if entry not in rows:
                continue
            with self.subTest(entry=entry):
                linked = int(rows[entry].get("difficulty_entry_1") or 0)
                self.assertTrue(linked, f"{entry} names no difficulty_entry_1")
                if all(lower in rows for lower in units if lower < entry):
                    self.assertEqual(linked, predicted[entry])
                else:
                    self.assertLessEqual(linked, predicted[entry])
        if set(units) <= set(rows):
            self.assertEqual(self._heroic_link_errors(), [])  # every unit landed and names its id: nothing left

    def test_six_heroic_encounters_pair_with_the_stock_rows(self):
        rows = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 1}
        self.assertEqual(sorted(rows), list(HEROIC_ENCOUNTER_IDS))
        normal = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename,
                                                       dbcfmt.DUNGEONENCOUNTER) if r["MapID"] == MAP_ID}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))  # the six stock rows, untouched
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
                         sorted(r["OrderIndex"] for r in rows.values()))  # ids in OrderIndex order (Jargba first)
        self.assertEqual(sorted(r["Bit"] for r in rows.values()), list(range(6)))

    def test_the_credits_are_the_normal_creatures(self):
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        for normal_id, (heroic_id, _order, _bit, _name, credit) in ENCOUNTERS.items():
            for entry in (normal_id, heroic_id):
                self.assertEqual((int(by_entry[entry]["creditType"]), int(by_entry[entry]["creditEntry"])),
                                 (0, credit), entry)  # a heroic body credits the NORMAL entry

    def test_the_finder_entry_ends_on_the_heroic_charlga(self):
        """335 completes on the heroic Charlga (1169); no other heroic row ends a Finder entry (the heroic Agathelos
        1168, the stock row 883, links nothing). The normal link is the stock one, untouched: 443 ends entry 16."""
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in HEROIC_ENCOUNTER_IDS},
                         {e: next((h for h, (_n, end) in FINDER.items() if end == e), 0) for e in HEROIC_ENCOUNTER_IDS})
        normal = {e: int(by_entry[e]["lastEncounterDungeon"]) for e in ENCOUNTERS}
        self.assertEqual(normal, {**{e: 0 for e in ENCOUNTERS}, 443: 16})

    def test_the_creature_set(self):
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        self.assertEqual({e for e in mapping if e < 300000}, {e for e in ids if e < 300000})
        for entry in ALREADY_LOCKED:  # skipped here: their heroic entries are Zul'Farrak's, left as they stand
            self.assertNotIn(entry, mapping, entry)
        self.assertNotIn(PLAYER_TOTEM, mapping)  # the player shaman's totem never gets a heroic entry
        for out in NO_HEROIC:
            self.assertNotIn(out, mapping)
        for boss in BOSSES:
            self.assertIn(boss, mapping)
        for npc in NPCS:
            self.assertNotIn(npc, mapping)  # Willix and Heralath keep their normal entries
        declared_rows = {int(r["entry"]) for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for unit in (*KIT_ADDS, EXTRA_BOSS):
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
        """The ids the first write run mints: normal-entry order from 310756 for the stock set, the kit units after
        them in entry order, each unit's creature_template naming its id in difficulty_entry_1. After the write run the
        lines are committed: the same numbers."""
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        fresh = {n: mapping[n] for n in ids}  # before the run: the prediction; after it: the lock's lines, the same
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
        self.assertIn(len(self.out.lock_appended), (0, len(ids)))
        self.assertFalse([line for line in self.out.lock_appended if int(line.split()[0]) in SKIPPED])

    def test_bosses(self):
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        normal_rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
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
                if boss == EXTRA_BOSS:
                    self.assertIn(boss, normal_rows)  # the build's own full row, naming its heroic entry
                else:
                    self.assertNotIn(boss, normal_rows)  # a stock row: edited by creature_template_columns() only
        # every reworked boss keeps the kit's columns on heroic: the immunity set 1977 (Charlga 1978, s7 #8), both
        # assist flags and detection range 12 (S0's boss_columns)
        common = _load_common()
        for boss in BOSSES:
            row = rows[heroic_entry[boss]]
            self.assertEqual(int(row["flags_extra"]) & common.BOSS_FLAGS_EXTRA, common.BOSS_FLAGS_EXTRA, boss)
            self.assertEqual(float(row["detection_range"]), common.BOSS_DETECTION_RANGE, boss)
            self.assertEqual(int(row["CreatureImmunitiesId"]), BOSS_IMMUNITY.get(boss, common.IMMUNITY_RFK_BOSS), boss)

    def test_the_boss_melee_is_decision_4b(self):
        for boss in BOSSES:
            solved = self.reports[boss].solved
            swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
            self.assertAlmostEqual(swing, BOSS_MELEE, delta=5, msg=boss)

    def test_the_stock_adds(self):
        tier = {1: ("elite", 550), 2: ("rare", 900)}
        for entry, (_constant, health, melee) in STOCK_ADDS.items():
            with self.subTest(entry=entry):
                report = self.reports[entry]
                row_name, tier_melee = tier[report.rank]
                self.assertEqual((report.role, report.solved.tier_row), ("trash", row_name))
                self.assertEqual(report.solved.health, health)
                solved = report.solved
                swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
                expected = melee or tier_melee
                self.assertAlmostEqual(swing, expected, delta=expected * 0.02)

    def test_the_kit_adds(self):
        heroic_entry = self.entry["heroic_entries"]
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        normal_rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for entry, (health, _constant, melee) in KIT_ADDS.items():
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
                if melee == 1:  # nothing by data (DamageModifier 0 on the normal row): the smallest whole hit
                    self.assertAlmostEqual(swing, 1, delta=1.0)
                    self.assertEqual(float(normal_rows[entry]["DamageModifier"]), 0.0, entry)
                    self.assertLess(float(row["DamageModifier"]), 0.01)
                else:  # the elite tier's melee
                    self.assertEqual(report.rank, 1)
                    self.assertAlmostEqual(swing, TIER_MELEE["elite"], delta=TIER_MELEE["elite"] * 0.02)
                predicted = _source_table("_HEROIC_ID")[entry]
                self.assertLessEqual(heroic_entry[entry], predicted)  # the run mints it, lower while units are missing

    def test_the_trash_takes_the_tier_as_it_is(self):
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        heroic_entry = self.entry["heroic_entries"]
        tier = {0: ("normal", 15_000, 200), 1: ("elite", 46_250, 550), 2: ("rare", 92_500, 900),
                4: ("rare", 92_500, 900)}
        resized = {*BOSSES, *STOCK_ADDS, *KIT_ADDS}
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

    def test_the_player_earthbind_totem_gets_no_heroic_link(self):
        """R-1-FW M-1: the stock Earthbind Totem 2630 is the player shaman's totem (spell 2484). A difficulty_entry_1
        on its normal row would build every shaman's totem on any heroic map from a level 60 body (Creature::InitEntry
        picks DifficultyEntry for totems too). The run writes no link, no heroic template and no lock line for it."""
        links = [r for r in self.dsl.get("creature_template_edits", [])
                 if int(r["entry"]) == PLAYER_TOTEM and "difficulty_entry_1" in r]
        self.assertEqual(links, [])
        self.assertNotIn(PLAYER_TOTEM, self.entry["heroic_entries"])
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        self.assertNotIn(PLAYER_TOTEM, locked)

    def test_the_smart_ai_widening_touches_no_script_the_rework_replaces(self):
        """The boss revs drop the SmartAI of the bosses (and the add bindings the rework replaces); whatever is
        widened is SmartAI that stays."""
        replaced = {*BOSSES, *STOCK_ADDS}
        blocks = [b for b in self.out.smart_blocks if "UPDATE `smart_scripts` " in b]
        widened = {int(g) for b in blocks for g in re.findall(r"`entryorguid` = (\d+)", b)}
        self.assertFalse(widened & replaced, sorted(widened & replaced))

    def test_every_spawn_goes_to_heroic_except_the_hidden_and_the_normal_only(self):
        """By guid, not by a note's count: a later hand spawn changes the counts, and after the write run there is
        nothing left to set. A spawnMask 0 spawn (a boss WP's rev retiring a stock spawn) stays hidden: `0 | 2` would
        make it heroic-only (lib/dungeon_heroic.py leaves a mask 0 spawn alone). Willix, Heralath (and the quest
        goblins once spawned) stay at 1, and so does Spearhide B 87388 while Spearhide A 87387 is widened."""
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
                if table == "creature" and (spawn_state.spawn_entry(row) in NORMAL_ONLY or guid == SPEARHIDE_B_GUID):
                    self.assertNotIn(guid, guids, (table, guid))  # an escort NPC, a quest giver, Spearhide B
                    self.assertFalse(spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT, guid)
                    continue
                # set by these blocks or carrying the bit already (the hand spawns of the boss WPs' revs)
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT,
                                (table, guid))
        creatures = self.out_live_spawns["creature"]
        self.assertTrue(creatures, "no live creature spawn of map 47: the replay is empty")
        hidden = {g for g, r in creatures.items() if spawn_state.spawn_mask(r) == 0}
        self.assertTrue(set(HIDDEN_BY_REVS) <= hidden, sorted(set(HIDDEN_BY_REVS) - hidden))
        self.assertRegex("\n".join(self.out.notes), r"\d+ hidden \(spawnMask 0\) spawn\(s\) left hidden")
        # the two Spearhides: A is widened (the one heroic Spearhide), B is left normal-only
        self.assertEqual(spawn_state.spawn_entry(creatures[SPEARHIDE_A_GUID]), 4438)
        self.assertEqual(spawn_state.spawn_entry(creatures[SPEARHIDE_B_GUID]), 4438)
        creature_blocks = [b for b in self.out.spawn_blocks if "UPDATE `creature` " in b]
        widened = {int(g) for block in creature_blocks for g in re.findall(r"\d+", block.split("`guid` IN (")[1])}
        self.assertTrue(SPEARHIDE_A_GUID in widened or spawn_state.spawn_mask(creatures[SPEARHIDE_A_GUID]) & 2)
        self.assertNotIn(SPEARHIDE_B_GUID, widened)
        self.assertFalse(spawn_state.spawn_mask(creatures[SPEARHIDE_B_GUID]) & 2)
        self.assertIn("normal_only_creatures spawn(s) left normal-only", "\n".join(self.out.notes))
        # Willix 87445 and Heralath 87442 stay normal-only
        for guid in (87445, 87442):
            self.assertNotIn(guid, widened)
            self.assertFalse(spawn_state.spawn_mask(creatures[guid]) & 2, guid)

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
        self.assertEqual(len(back_de), len(base_de) + 6)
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

    def test_the_heroic_entry(self):
        rows, stock = self._rows(), self._stock()
        for heroic_id, (normal_id, _end) in FINDER.items():
            with self.subTest(entry=heroic_id):
                row = rows[heroic_id]
                normal = rows.get(normal_id) or stock[normal_id]
                self.assertEqual(row["Name_Lang_enUS"], normal["Name_Lang_enUS"])
                self.assertEqual((row["TypeID"], row["Difficulty"], row["Group_Id"], row["MapID"], row["Flags"]),
                                 (5, 1, 12, MAP_ID, 3))
                self.assertEqual((row["MinLevel"], row["MaxLevel"]), (60, 62))
                self.assertEqual(row["TextureFilename"], normal["TextureFilename"])
                self.assertEqual(int(row["Faction"]), int(normal["Faction"]))
                self.assertEqual(int(row["Faction"]), -1)  # both factions, as the stock row
        self.assertEqual(rows[335]["Name_Lang_enUS"], "Razorfen Kraul")
        # no stock row is rewritten: the normal entry 16 stays as stock
        self.assertNotIn(16, rows, "the stock normal Finder row 16 of map 47 was rewritten")

    def test_the_heroic_entry_copies_the_normal_entrys_start(self):
        """Entry 16 has no lfg_dungeon_template row (the Finder falls back to the areatrigger 244): 335 copies none."""
        templates = {int(r["dungeonId"]): r for r in self.dsl["lfg_dungeon_templates"]}
        self.assertNotIn(16, self.lfg_inputs.positions)
        self.assertNotIn(335, templates)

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
