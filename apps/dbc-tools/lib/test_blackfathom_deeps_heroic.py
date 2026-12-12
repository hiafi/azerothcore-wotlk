"""
Blackfathom Deeps' heroic declaration (Blackfathom Deeps build, WP-H): source/world/dungeons/blackfathom_deeps.py as
generate.py loads it, the heroic Finder entry 336 of source/world/lfg_classic_heroic.py and the three conf lines (the
content gate's `48:N,H`, BM's `MapLevels` pin `48h:60`, DD's `Heroic.Maps` += 48).

Covered: the heroic() arguments (MapDifficulty 1016 with MaxPlayers 5, dungeon_access 138, DungeonEncounter
1171-1178, spawn masks, no event spawns, the quest NPCs pinned normal-only), the roles / extra declarations (Baron a
boss, the fire wave copies and every add with a heroic body), the boss overrides against BlackfathomDeepsRework.h's
`Health` table (handoff 3.6) and the user's 2026-12-11 boss-wave rulings (Kelris about 200,000, the Muckdweller and the
Corrosive Globule 1,500, Lorgus Jett rank boss), the heroic melee of decision 4 B, the add melee kept at the normal
share of the tank row, the boss columns the heroic copy reads from the edited normal rows (Ghamoo-ra's swing and
model, Baron's scale 5 model and hover movement row, the wave copies' addon rows), the kit units' overrides following
their `creature_template()` declarations (a docstring or comment naming the entry does not count; the text scan agrees
with the real npc package), the predicted heroic ids (`_HEROIC_ID`, `HEROIC_PREDICTED`, each kit row's
`difficulty_entry_1`), and the expansion against the live replay: no ERROR or WARNING beyond the named ones, the eight
heroic encounters paired with the normal rows in (OrderIndex, Bit, ID) order and their credits, the Finder end (the
heroic Aku'mai 1178 ends 336), the creature set and the predicted heroic_ids.lock lines (310803 on), the bosses'
INSTANCE_BIND, immunity, assist flags and detection range, the tier's trash, the spawn masks (every hidden spawn stays
hidden, the quest NPCs stay normal-only) and the client MapDifficulty.dbc / DungeonEncounter.dbc rows (the patch-Z
merge). Heroic predictions hold until the write run mints heroic_ids.lock: every test that reads a predicted id accepts
the state before it (a prediction) and after it (the lock's lines, the same numbers).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_heroic.py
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

DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "blackfathom_deeps.py"
LFG_HEROIC_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_heroic.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps"
LOGIC_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
HEADER = LOGIC_DIR / "BlackfathomDeepsRework.h"
CONTENT_GATE_DIST = REPO_ROOT / "modules" / "mod-content-gate" / "conf" / "content_gate.conf.dist"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

# The BM and DD modules are separate repositories with their own worktrees: the conf dists are read from the build's
# worktrees first (its own edit), else from the module directories of this checkout when they are present there.
_WORKTREES = Path("/home/plex/wow_server/worktrees")


def _first_existing(*paths: Path) -> Path | None:
    return next((p for p in paths if p.exists()), None)


BM_CONF_DIST = _first_existing(
    _WORKTREES / "boss-mechanics-blackfathom-deeps" / "conf" / "mod_boss_mechanics.conf.dist",
    REPO_ROOT / "modules" / "mod-boss-mechanics" / "conf" / "mod_boss_mechanics.conf.dist",
)
DD_CONF_DIST = _first_existing(
    _WORKTREES / "mod-dungeon-difficulties-blackfathom-deeps" / "conf" / "mod_dungeon_difficulties.conf.dist",
    REPO_ROOT / "modules" / "mod-dungeon-difficulties" / "conf" / "mod_dungeon_difficulties.conf.dist",
)

MAP_ID = 48
MAP_DIFFICULTY_ID, ACCESS_ID = 1016, 138
HEROIC_ENCOUNTER_IDS = tuple(range(1171, 1179))
# normal id -> (heroic id, OrderIndex, Bit, name, creature credit): the pairing is (OrderIndex, Bit, ID), the ROUTE
# order, not the boss slot order (Baron's OrderIndex is -1000; Serra'kis's 6500 is after Kelris's 6000)
ENCOUNTERS = {
    1170: (1171, -1000, 4, "Baron Aquanis", 12876),
    219: (1172, 0, 0, "Ghamoo-ra", 4887),
    220: (1173, 1000, 1, "Lady Sarevess", 4831),
    221: (1174, 2000, 2, "Gelihast", 6243),
    222: (1175, 3000, 3, "Lorgus Jett", 12902),
    225: (1176, 6000, 6, "Twilight Lord Kelris", 4832),
    224: (1177, 6500, 5, "Old Serra'kis", 4830),
    226: (1178, 7000, 7, "Aku'mai", 4829),
}
STOCK_ENCOUNTERS = (219, 220, 221, 222, 224, 225, 226)  # the stock rows of map 48 (223 never existed; 1170 is S0's)
# the one Finder section: heroic entry -> (normal entry, the heroic final encounter)
FINDER = {336: (10, 1178)}
FINDER_NORMAL_ENTRIES = (10,)

# Heroic boss health: BlackfathomDeepsRework.h `Health` (handoff 3.6; the single source every boss WP reads). entry ->
# (the `kName{ normal, heroic }` constant, heroic health the template carries).
BOSSES = {
    12876: ("kBaron", 205_000),
    4887: ("kGhamoora", 205_000),
    4831: ("kSarevess", 205_000),
    6243: ("kGelihast", 200_000),
    12902: ("kLorgus", 318_000),
    4832: ("kKelris", 200_000),   # user 2026-12-11: about 200,000 (the header's spec value is 340,000 until D6 follows)
    4830: ("kSerrakis", 297_000),
    4829: ("kAkumai", 180_000),
}
# The 2026-12-11 boss-wave rulings that lower a number the boss Logic headers still carry: entry -> (the header file,
# the constant, the value the header held when the ruling came). A header already on the ruled value is fine too.
RULED_BELOW_HEADER = {
    4832: ("BlackfathomDeepsRework.h", "kKelris", 340_000),
    301935: ("GelihastLogic.h", "kMuckdweller", 2_500),
    301951: ("AkumaiLogic.h", "kGlobuleHealth", 3_000),
}
LORGUS = 12902
LORGUS_RANK = 3  # the user's ruling: rank boss (CREATURE_ELITE_WORLDBOSS)
# the heroic bosses' melee: about 10% of the `48h:60` tank row (4,110) a 2.0 s swing (Uldaman decision 4 B)
BOSS_MELEE = 411
TIER_MELEE = {"normal": 200, "elite": 550, "rare": 900}
# kit units with their own heroic body: entry -> (heroic health, the melee a 2.0 s swing, 1 for DamageModifier 0)
KIT_ADDS = {
    301934: (9_000, 102),   # Gelihast's Tribe Oracle (a level 23 paladin at DamageModifier 1.0: 35.8 / 1,446)
    301935: (1_500, 93),    # Tribe Muckdweller (0.85 at level 23 warrior: 32.7 / 1,446; DamageModifier about 0.77)
    301936: (1_250, 1),     # Gelihast's Net (DamageModifier 0)
    301940: (6_000, 1),     # Stormcall Totem (DamageModifier 0)
    301941: (8_000, 1),     # Grounding Totem (DamageModifier 0)
    301945: (7_500, 110),   # Kelris's Waking Nightmare (a level 24 warrior at 1.0: 40.1 / 1,499)
    301947: (5_000, 110),   # Old Serra'kis's Frenzied Threshfin
    301951: (1_500, 110),   # Aku'mai's Corrosive Globule (user 2026-12-11: 1,500)
}
# the add numbers whose script constant the header carries: entry -> (file, constant, heroic index of the constant)
ADD_HEADERS = {
    301934: ("GelihastLogic.h", "kOracle"), 301935: ("GelihastLogic.h", "kMuckdweller"),
    301936: ("GelihastLogic.h", "kNet"), 301940: ("LorgusJettLogic.h", "kStormcallHealth"),
    301945: ("KelrisLogic.h", "kWakingHealth"), 301951: ("AkumaiLogic.h", "kGlobuleHealth"),
}
# the fire wave copies: the elite tier, as the stock 4825 and 4823 (rank 1)
WAVES = {301920: 4825, 301921: 4823}
# units that never get a heroic body: Baron's rock stalker, Ghamoo-ra's jet / orb / geyser, Sarevess's rod and tornado,
# the Puffer Carrier (heroic only, level 60), the marcher and pufferfish, Kelris's lights and nightmare and the
# twin, the Current, Aku'mai's pool and puddle stalkers and the hard mode's two units (D8H)
NO_HEROIC = (301922, 301926, 301927, 301928, 301930, 301931, 301937, 301938, 301939, 301943, 301944, 301946, 301948,
             301950, 301952, 301953, 301954)
NORMAL_ONLY = (4787, 6729, 301957)  # Thaelrid, Morridune and the entrance shaman (the dungeon quests WP adds him)
SKIPPED = (8996,)  # the Voidwalker Minion: already 310488 (Ragefire Chasm), HANDOFF s10 STAGE-WP0 Q2
ALREADY_LOCKED = {8996: 310488}
# spawnMask 0 by S0's rev (the pull neighbors, s7 #18 A): hidden on every difficulty, so they stay hidden on heroic
HIDDEN_BY_REVS = (26120, 26119, 18740, 18742, 18745, 18741, 18748, 26288, 26287, 27416)
BARON_SPAWN_GUID = 3019580
FIRST_HEROIC_ID = 310803  # the lock ends at 310802 (Razorfen Kraul's Clot)
STOCK_SET = (4798, 4799, 4805, 4807, 4809, 4810, 4811, 4812, 4813, 4814, 4815, 4818, 4819, 4820, 4821, 4822, 4823,
             4824, 4825, 4827, 4829, 4830, 4831, 4832, 4887, 4977, 4978, 6047, 6243, 12876, 12902)  # freshly minted
KIT_RANGE = range(301920, 301970)
BOSS_IMMUNITY = 1977  # every boss reads the generic stun-immune set (STAGE-WP0 Q1)


def _header_numbers(constant: str, file: str = "BlackfathomDeepsRework.h") -> tuple[int, ...]:
    """The numbers of `<constant>{ a, b }` in a header of src/BlackfathomDeeps."""
    text = (LOGIC_DIR / file).read_text(encoding="utf-8")
    m = re.search(rf"\b{constant}\{{\s*(\d+),\s*(\d+)\s*\}}", text)
    assert m, f"{file}: {constant}"
    return tuple(int(v) for v in m.groups())


def _source_table(name: str) -> dict:
    """A module-level literal dict of blackfathom_deeps.py (`_HEROIC_ID`)."""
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
    """The entries source/npcs/blackfathom_deeps/*.py declares with creature_template(<entry>, ...) or a private helper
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
    (root / "npcs" / "blackfathom_deeps").mkdir(parents=True)
    (root / "world" / "dungeons" / "blackfathom_deeps.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
    for name, text in (kit_text or {}).items():
        (root / "npcs" / "blackfathom_deeps" / name).write_text(text)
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
    """source/npcs/blackfathom_deeps/_common.py as a module (the dungeon files never import the npc packages)."""
    import importlib.util  # noqa: PLC0415

    spec = importlib.util.spec_from_file_location("bfd_common_for_heroic_test", KIT_DIR / "_common.py",
                                                  submodule_search_locations=[str(KIT_DIR)])
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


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
        # Thaelrid 4787, Morridune 6729 and the entrance shaman 301957 (the dungeon quests WP adds him): the quests WP
        # may add more givers to `_NORMAL_ONLY_CREATURES`, so the pin must hold at least these three
        self.assertTrue(set(NORMAL_ONLY) <= set(self.heroic["normal_only_creatures"]))
        self.assertEqual(self.heroic["normal_only_spawns"], ())

    def test_only_the_two_encounter_rows_s0_declared_exist(self):
        # Baron's new normal row 1170 and Serra'kis's repoint (S0); no other stock row is touched here
        declared = {d["id"] for d in self.reg.encounter_declarations if d.get("map_id", MAP_ID) == MAP_ID}
        self.assertEqual(declared & set(ENCOUNTERS), {1170, 224})

    def test_the_header_names_the_same_ids_and_finder_entry(self):
        text = HEADER.read_text(encoding="utf-8")
        normal = re.search(r"kEncounterNormal\{ \{\s*([\d, ]+) \} \}", text)
        self.assertIsNotNone(normal)
        by_slot = [int(x) for x in normal[1].split(",")]
        self.assertEqual(sorted(by_slot), sorted(ENCOUNTERS))
        self.assertEqual(int(re.search(r"kEncounterHeroicFirst = (\d+);", text)[1]), HEROIC_ENCOUNTER_IDS[0])
        self.assertEqual(int(re.search(r"kEncounterHeroicLast = (\d+);", text)[1]), HEROIC_ENCOUNTER_IDS[-1])
        (finder, (normal_entry, _end)), = FINDER.items()
        self.assertEqual(int(re.search(r"kLfgHeroic = (\d+);", text)[1]), finder)
        self.assertEqual(int(re.search(r"kLfgNormal = (\d+);", text)[1]), normal_entry)
        self.assertEqual(int(re.search(r"kMapDifficultyHeroic = (\d+);", text)[1]), MAP_DIFFICULTY_ID)
        self.assertEqual(int(re.search(r"kAccessRequirementHeroic = (\d+);", text)[1]), ACCESS_ID)

    def test_roles_and_extras(self):
        by_entry = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in BOSSES:
            self.assertEqual(by_entry[entry]["role"], "boss", entry)
        # Baron: no longer a Fathom Stone summon (S0's rev gave him a spawn of his own), a boss on heroic
        self.assertEqual(by_entry[12876]["spawns"], 1)
        self.assertEqual(by_entry[12876]["summoned_by"], ())
        self.assertEqual(self.entry["skip"], SKIPPED)
        self.assertIn(6047, by_entry)  # the Aqua Guardian keeps its heroic body (NPC-summoned only)
        self.assertNotIn(6047, self.entry["skip"])
        for npc in (4787, 6729):
            self.assertEqual(by_entry[npc]["role"], "npc", npc)  # no heroic body, normal-only
        for extra in (*WAVES, *KIT_ADDS):
            self.assertEqual(by_entry[extra]["source"], "extra", extra)
            self.assertEqual(by_entry[extra]["role"], "trash", extra)
            self.assertTrue(by_entry[extra]["summoned_by"], extra)  # a summon: no spawns, free text names who
            self.assertEqual(by_entry[extra]["spawns"], 0, extra)
        for not_declared in NO_HEROIC:
            self.assertNotIn(not_declared, by_entry)  # run on their normal entry or have no body at all

    def test_the_boss_overrides_are_the_headers_heroic_health_and_decision_4b_melee(self):
        overrides = _overrides(self.heroic)
        loot = _own_loot_entries()
        for entry, (constant, expected) in BOSSES.items():
            with self.subTest(entry=entry):
                header = _header_numbers(constant)[1]
                if entry in RULED_BELOW_HEADER:  # the ruling lowered it; the header follows when its owner does
                    self.assertIn(header, (expected, RULED_BELOW_HEADER[entry][2]))
                else:
                    self.assertEqual(header, expected)
                self.assertEqual(overrides[entry]["health"], expected)
                self.assertEqual(overrides[entry]["melee"], BOSS_MELEE)
                self.assertNotIn("tier", overrides[entry])
                columns = {}
                if OWN_LOOT and entry in loot:
                    columns["lootid"] = _source_table("_HEROIC_ID")[entry]
                if entry == LORGUS:
                    columns["rank"] = LORGUS_RANK
                if columns:
                    self.assertEqual(overrides[entry]["columns"], columns)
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

    def test_the_add_numbers_follow_the_scripts_headers_but_for_the_rulings(self):
        overrides = _overrides(self.heroic)
        for entry, (health, melee) in KIT_ADDS.items():
            with self.subTest(entry=entry):
                self.assertEqual(entry in overrides, entry in self.declared, entry)
                if entry in overrides:
                    self.assertEqual(overrides[entry], {"health": health, "melee": melee})
                if entry in ADD_HEADERS:
                    file, constant = ADD_HEADERS[entry]
                    header = _header_numbers(constant, file)[1]
                    ruled = RULED_BELOW_HEADER.get(entry)
                    self.assertIn(header, (health, ruled[2]) if ruled else (health,))
        # the two adds with no NH pair in a header: Grounding Totem 8,000 and Frenzied Threshfin 5,000 (heroic only)
        text = {f: (LOGIC_DIR / f).read_text(encoding="utf-8") for f in ("LorgusJettLogic.h", "OldSerrakisLogic.h")}
        self.assertRegex(text["LorgusJettLogic.h"], r"kGroundingHealth = 8000;")
        self.assertRegex(text["OldSerrakisLogic.h"], r"kFinHealth = 5000;")

    def test_the_predicted_ids_in_the_source_are_the_lock_mint_order(self):
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(ids), sorted(ids, key=ids.get))  # ids follow the entry order
        self.assertEqual(min(ids.values()), FIRST_HEROIC_ID)
        self.assertEqual(sorted(ids.values()), list(range(FIRST_HEROIC_ID, FIRST_HEROIC_ID + len(ids))))
        self.assertEqual(sorted(e for e in ids if e < 300000), list(STOCK_SET))
        self.assertEqual(sorted(e for e in ids if e >= 300000), sorted([*WAVES, *KIT_ADDS]))
        self.assertTrue(set(BOSSES) <= set(ids))
        self.assertFalse(set(ids) & set(NO_HEROIC))
        self.assertFalse(set(ids) & set(NORMAL_ONLY))
        self.assertFalse(set(ids) & set(SKIPPED))
        self.assertEqual(len([e for e in ids if e < 300000]), 31)

    def test_the_npc_package_predictions_are_the_same_numbers(self):
        """HEROIC_PREDICTED of source/npcs/blackfathom_deeps/_common.py is the kit part of `_HEROIC_ID`."""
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
            shutil.copytree(KIT_DIR, root / "npcs" / "blackfathom_deeps", ignore=shutil.ignore_patterns("__pycache__"))
            (root / "world" / "dungeons" / "blackfathom_deeps.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
            entry, _reg = _entry(root)
        overrides = _overrides(entry["heroic"])
        for unit in KIT_ADDS:
            self.assertEqual(unit in overrides, unit in self.declared, unit)
        self.assertEqual(self.declared & set(KIT_ADDS), set(KIT_ADDS), "a kit add is not declared by any npc file")
        self.assertEqual(self.declared & set(WAVES), set(WAVES))

    def test_a_kit_override_appears_when_a_source_file_declares_the_template(self):
        cases = {
            "literal": ("g = creature_template(301934, 'Tribe Oracle', **{})\n", True),
            "constant": ("ORACLE = 301934\ng = creature_template(ORACLE, 'Tribe Oracle')\n", True),
            "constant with a comment": ("ORACLE = 301934  # D4\ng = creature_template(ORACLE, 'Oracle')\n", True),
            "helper": ("def _unit(entry, name):\n    return creature_template(entry, name)\n"
                       "g = _unit(301934, 'Tribe Oracle')\n", True),
            "docstring": ('''"""creature_template(301934, ...) is named here and is not a declaration."""\n''', False),
            "comment": ("# creature_template(301934, 'Tribe Oracle')\n", False),
            "columns edit": ("creature_template_columns(301934, x=1)\n", False),
            "other unit": ("w = creature_template(301936, 'Gelihast Net')\n", False),
        }
        for label, (text, expected) in cases.items():
            with self.subTest(case=label), tempfile.TemporaryDirectory() as d:
                root = _fixture(Path(d), kit_text={"gelihast.py": text})
                entry, _reg = _entry(root)
                self.assertEqual(301934 in _overrides(entry["heroic"]), expected)

    def test_an_added_kit_unit_that_never_lands_gets_no_override(self):
        with tempfile.TemporaryDirectory() as d:
            root = _fixture(Path(d))  # an empty npc package: no kit unit declared at all
            entry, _reg = _entry(root)
        self.assertTrue(set(KIT_ADDS).isdisjoint(_overrides(entry["heroic"])))

    def test_the_declared_kit_rows_name_their_heroic_entry(self):
        """Each heroic-bodied kit unit's full `creature_template()` row carries `difficulty_entry_1` =
        heroic_entry(<its entry>): the predicted id, or the lock's line after the write run (the same number). The
        boss files name it through their tolerant `_heroic_column` helper (it only drops it while no prediction exists,
        and the prediction is there); the wave copies call `heroic_entry()` directly."""
        text = {path.name: path.read_text(encoding="utf-8") for path in KIT_DIR.glob("*.py")}
        for entry, name in ((301934, "TRIBE_ORACLE"), (301935, "TRIBE_MUCKDWELLER"), (301936, "GELIHAST_NET"),
                            (301940, "STORMCALL_TOTEM"), (301941, "GROUNDING_TOTEM"), (301945, "WAKING_NIGHTMARE"),
                            (301947, "FRENZIED_THRESHFIN"), (301951, "NPC_CORROSIVE_GLOBULE")):
            with self.subTest(entry=entry):
                self.assertTrue(any(re.search(rf"\*\*_heroic_column\({name}\)", body) for body in text.values()))
        fires = text["fires_of_akumai.py"]
        self.assertIn("'difficulty_entry_1': heroic_entry(WAVE_SNAPJAW)", fires)
        self.assertIn("'difficulty_entry_1': heroic_entry(WAVE_CRUSTACEAN)", fires)

    def test_the_boss_columns_are_the_normal_rows_the_kits_build_on(self):
        """The heroic copy reads the normal row after the run's creature_template_columns() edits: the immunity set,
        INSTANCE_BIND with both assist flags and detection range 12 are the kit's (_common.boss_columns), so a boss that
        stops carrying them would lose them on heroic too."""
        common = _load_common()
        self.assertEqual(common.BOSS_FLAGS_EXTRA, 0x00000001 | 0x02000000 | 0x04000000)
        self.assertEqual(common.BOSS_DETECTION_RANGE, 12.0)
        self.assertEqual(common.IMMUNITY_BFD_BOSS, BOSS_IMMUNITY)

    def test_lorgus_rank_switch(self):
        """The one-line switch of the Lorgus Jett rank ruling: `_LORGUS_RANK` in the dungeon file (None leaves the
        heroic copy on the normal row's rank)."""
        text = DUNGEON_FILE.read_text(encoding="utf-8")
        self.assertEqual(int(re.search(r"^_LORGUS_RANK = (\d+|None)", text, re.M)[1]), LORGUS_RANK)

    def test_the_conf_dists(self):
        gate = CONTENT_GATE_DIST.read_text(encoding="utf-8")
        kalimdor = re.search(r'^ContentGate\.Open\.Instances\.Kalimdor\s*=\s*"([^"]*)"', gate, re.M)
        self.assertIsNotNone(kalimdor)
        self.assertIn("48:N,H", kalimdor[1].split())
        self.assertNotIn("48:N", kalimdor[1].split())
        bm_levels = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.MapLevels").split()
        self.assertIn("48h:60", bm_levels)  # the heroic (all level 60 bodies) and the hard mode read the 60h row
        # normal stays unpinned (handoff 7 #4 A): the level 23 and 24 bosses read the interpolated rows 20 and 35
        # (1,448 / 1,446 and 1,497 / 1,499), the adds at their own level
        self.assertFalse([p for p in bm_levels if p.startswith("48:")], "normal Blackfathom Deeps must stay unpinned")
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows").split()
        self.assertIn("20:1300:1290", rows)
        self.assertIn("35:2038:2072", rows)
        self.assertIn("60h:4120:4110", rows)
        dd = _conf_value(DD_CONF_DIST, "DungeonDifficulties.Heroic.Maps").split()
        self.assertIn("48", dd)
        self.assertTrue({"36", "209", "90", "70", "34", "429", "43", "47"} <= set(dd))
        # both modules' text and the shipped value agree on the string that grew
        bm_text = BM_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(bm_text.count("43h:60 47h:60 48h:60"), 2)
        dd_text = DD_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(dd_text.count("429 43 47 48"), 3)  # the example, the shipped list in the text and the value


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
            # The npc package declares the build's units (source/npcs/blackfathom_deeps/) as they land
            kit = registry.load_class_package(
                KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
            )
            for key in ("creature_templates", "creature_template_models", "creature_template_edits",
                        "creature_template_spells"):
                cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
            # only Blackfathom Deeps' heroic is expanded here (the other dungeons have their own tests)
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
            # sections file declares nothing for map 48 (stock entry 10 ends on Aku'mai already)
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
        (lib/dungeon_heroic.py: 'declares the full row - set difficulty_entry_1', or 'already has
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

    def test_eight_heroic_encounters_pair_with_the_normal_rows(self):
        rows = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 1}
        self.assertEqual(sorted(rows), list(HEROIC_ENCOUNTER_IDS))
        stock = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename,
                                                      dbcfmt.DUNGEONENCOUNTER) if r["MapID"] == MAP_ID}
        self.assertEqual(sorted(stock), sorted(STOCK_ENCOUNTERS))  # 223 never existed: Baron's 1170 is S0's
        normal = {**stock, **{r["ID"]: r for r in self.dsl["dungeon_encounters"]
                              if r["Difficulty"] == 0 and r["MapID"] == MAP_ID}}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))
        for normal_id, (heroic_id, order, bit, name, _credit) in ENCOUNTERS.items():
            with self.subTest(encounter=normal_id):
                row, source_row = rows[heroic_id], normal[normal_id]
                self.assertEqual((row["MapID"], row["Difficulty"]), (MAP_ID, 1))
                self.assertEqual((row["Bit"], row["OrderIndex"], row["Name_Lang_enUS"]),
                                 (source_row["Bit"], source_row["OrderIndex"], source_row["Name_Lang_enUS"]))
                self.assertEqual((row["Bit"], row["OrderIndex"]), (bit, order))
                self.assertEqual(source_row["Name_Lang_enUS"], name)
        self.assertEqual([r["OrderIndex"] for _i, r in sorted(rows.items())],
                         sorted(r["OrderIndex"] for r in rows.values()))  # ids in OrderIndex order (Baron first)
        self.assertEqual(sorted(r["Bit"] for r in rows.values()), list(range(8)))

    def test_the_credits_are_the_normal_creatures(self):
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        for normal_id, (heroic_id, _order, _bit, _name, credit) in ENCOUNTERS.items():
            for entry in (normal_id, heroic_id):
                self.assertEqual((int(by_entry[entry]["creditType"]), int(by_entry[entry]["creditEntry"])),
                                 (0, credit), entry)  # a heroic body credits the NORMAL entry

    def test_the_finder_entry_ends_on_the_heroic_akumai(self):
        """336 completes on the heroic Aku'mai (1178); no other heroic row ends a Finder entry. The normal link is the
        stock one, untouched: 226 ends entry 10."""
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in HEROIC_ENCOUNTER_IDS},
                         {e: next((h for h, (_n, end) in FINDER.items() if end == e), 0) for e in HEROIC_ENCOUNTER_IDS})
        normal = {e: int(by_entry[e]["lastEncounterDungeon"]) for e in ENCOUNTERS}
        self.assertEqual(normal, {**{e: 0 for e in ENCOUNTERS}, 226: 10})

    def test_the_creature_set(self):
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        self.assertEqual({e for e in mapping if e < 300000}, {e for e in ids if e < 300000})
        for entry in ALREADY_LOCKED:  # skipped here: their heroic entries are Ragefire Chasm's, left as they stand
            self.assertNotIn(entry, mapping, entry)
        for out in NO_HEROIC:
            self.assertNotIn(out, mapping)
        for boss in BOSSES:
            self.assertIn(boss, mapping)
        self.assertIn(6047, mapping)  # the Aqua Guardian
        for npc in NORMAL_ONLY:
            self.assertNotIn(npc, mapping)  # the quest NPCs keep their normal entries
        declared_rows = {int(r["entry"]) for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for unit in (*WAVES, *KIT_ADDS):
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
        # the Voidwalker Minion's existing line (Ragefire Chasm) is still the one the lock holds
        self.assertEqual(locked.get(8996), 310488)

    def test_the_predicted_lock_lines(self):
        """The ids the first write run mints: normal-entry order from 310803 for the stock set, the kit units after
        them in entry order, each unit's creature_template naming its id in difficulty_entry_1. After the write run the
        lines are committed: the same numbers."""
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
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
                self.assertNotIn(boss, normal_rows)  # a stock row: edited by creature_template_columns() only
                if boss == LORGUS:
                    self.assertEqual(int(row["rank"]), LORGUS_RANK)
                else:
                    self.assertEqual(int(row["rank"]), int(normal["rank"]))
        # every reworked boss keeps the kit's columns on heroic: the immunity set 1977, both assist flags and
        # detection range 12 (S0's boss_columns)
        common = _load_common()
        for boss in BOSSES:
            row = rows[heroic_entry[boss]]
            self.assertEqual(int(row["flags_extra"]) & common.BOSS_FLAGS_EXTRA, common.BOSS_FLAGS_EXTRA, boss)
            self.assertEqual(float(row["detection_range"]), common.BOSS_DETECTION_RANGE, boss)
            self.assertEqual(int(row["CreatureImmunitiesId"]), BOSS_IMMUNITY, boss)

    def test_the_boss_melee_is_decision_4b(self):
        for boss in BOSSES:
            solved = self.reports[boss].solved
            swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
            self.assertAlmostEqual(swing, BOSS_MELEE, delta=5, msg=boss)

    def test_ghamooras_swing_and_baron_survive_the_copy(self):
        """D2's request: the heroic Ghamoo-ra keeps BaseAttackTime 2400 (the solve then scales the hit so the damage a
        second is the 411 / 2.0 s of every boss); D1's: Baron's level 23 elite edit reaches the copy's inputs."""
        rows, _normal = self._rows()
        heroic_entry = self.entry["heroic_entries"]
        self.assertEqual(int(rows[heroic_entry[4887]]["BaseAttackTime"]), 2400)
        self.assertEqual(self.reports[4887].solved.swing_ms, 2400)

    def test_the_side_rows_follow_the_normal_entries(self):
        """The copies of the normal entries' side rows (SIDE_TABLES): Baron's scale 5 model and hover movement row
        (D1), Ghamoo-ra's display 5027 at scale 3 (D2), the wave copies' addon and spell rows (S0)."""
        heroic_entry = self.entry["heroic_entries"]

        def derived(key: str, column: str, entry: int) -> list[dict]:
            return [r for r in self.dsl.get(key, []) if r.get(dungeon_heroic.DERIVED) and int(r[column]) == entry]

        baron = derived("creature_template_models", "CreatureID", heroic_entry[12876])
        normal_baron = [r for r in self.dsl["creature_template_models"]
                        if not r.get(dungeon_heroic.DERIVED) and int(r["CreatureID"]) == 12876]
        self.assertEqual(len(baron), 1)
        self.assertEqual(float(baron[0]["DisplayScale"]), 5.0)  # BARON_SCALE
        self.assertEqual(int(baron[0]["CreatureDisplayID"]), int(normal_baron[0]["CreatureDisplayID"]))
        movement = derived("heroic_template_movements", "CreatureId", heroic_entry[12876])
        self.assertEqual(len(movement), 1)  # from D1's rev (replayed from pending SQL): gravity off and rooted
        self.assertEqual({k: int(movement[0][k]) for k in ("Ground", "Swim", "Flight", "Rooted")},
                         {"Ground": 1, "Swim": 1, "Flight": 1, "Rooted": 1})
        ghamoora = derived("creature_template_models", "CreatureID", heroic_entry[4887])
        self.assertEqual([(int(r["CreatureDisplayID"]), float(r["DisplayScale"])) for r in ghamoora], [(5027, 3.0)])
        for wave in WAVES:
            addon = derived("heroic_template_addons", "entry", heroic_entry[wave])
            self.assertEqual(len(addon), 1, wave)
            self.assertEqual(int(addon[0]["bytes2"]), 1, wave)
        crustacean = derived("heroic_template_addons", "entry", heroic_entry[301921])[0]
        self.assertEqual(str(crustacean["auras"]), "9464")
        spells = derived("creature_template_spells", "CreatureID", heroic_entry[301920])
        self.assertEqual([(int(r["Index"]), int(r["Spell"])) for r in spells], [(0, 8391)])  # Ravage

    def test_the_kit_adds(self):
        heroic_entry = self.entry["heroic_entries"]
        rows, normal_rows = self._rows()
        for entry, (health, melee) in KIT_ADDS.items():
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
                else:  # the normal share of the normal tank row, on the heroic one
                    self.assertAlmostEqual(swing, melee, delta=2)
                predicted = _source_table("_HEROIC_ID")[entry]
                self.assertLessEqual(heroic_entry[entry], predicted)  # the run mints it, lower while units are missing
        if 301935 in heroic_entry:  # D4's number: about 0.77 at level 60
            self.assertAlmostEqual(float(rows[heroic_entry[301935]]["DamageModifier"]), 0.77, delta=0.01)

    def test_the_wave_copies_take_the_elite_tier(self):
        heroic_entry = self.entry["heroic_entries"]
        rows, _normal = self._rows()
        for wave, stock in WAVES.items():
            if wave not in heroic_entry:
                continue
            with self.subTest(wave=wave):
                report, stock_report = self.reports[wave], self.reports[stock]
                self.assertEqual((report.role, report.solved.tier_row, report.solved.health),
                                 ("trash", "elite", 46_250))
                self.assertEqual((stock_report.solved.tier_row, stock_report.solved.health), ("elite", 46_250))
                swing = (report.solved.min_damage + report.solved.max_damage) / 2 * 2000 / report.solved.swing_ms
                self.assertAlmostEqual(swing, TIER_MELEE["elite"], delta=TIER_MELEE["elite"] * 0.02)
                row = rows[heroic_entry[wave]]
                self.assertEqual((row["minlevel"], row["maxlevel"]), (60, 60))
                self.assertEqual(int(row["KillCredit1"]), stock)  # a kill still counts as the stock entry's
                self.assertEqual(int(row["flags_extra"]) & 1, 0)

    def test_the_trash_takes_the_tier_as_it_is(self):
        rows, _normal = self._rows()
        heroic_entry = self.entry["heroic_entries"]
        tier = {0: ("normal", 15_000, 200), 1: ("elite", 46_250, 550), 2: ("rare", 92_500, 900),
                4: ("rare", 92_500, 900)}
        resized = {*BOSSES, *WAVES, *KIT_ADDS}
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

    def test_the_voidwalker_minion_gets_no_second_heroic_entry(self):
        links = [r for r in self.dsl.get("creature_template_edits", [])
                 if int(r["entry"]) == 8996 and "difficulty_entry_1" in r]
        self.assertEqual(links, [])
        self.assertNotIn(8996, self.entry["heroic_entries"])
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        self.assertEqual(locked.get(8996), 310488)

    def test_the_smart_ai_widening_touches_no_script_the_rework_replaces(self):
        """The boss revs drop the SmartAI of the bosses (and the add bindings the rework replaces); whatever is
        widened is SmartAI that stays."""
        replaced = set(BOSSES)
        blocks = [b for b in self.out.smart_blocks if "UPDATE `smart_scripts` " in b]
        widened = {int(g) for b in blocks for g in re.findall(r"`entryorguid` = (\d+)", b)}
        self.assertFalse(widened & replaced, sorted(widened & replaced))

    def test_every_spawn_goes_to_heroic_except_the_hidden_and_the_normal_only(self):
        """By guid, not by a note's count: a later hand spawn changes the counts, and after the write run there is
        nothing left to set. A spawnMask 0 spawn (a boss WP's rev retiring a stock spawn) stays hidden: `0 | 2` would
        make it heroic-only (lib/dungeon_heroic.py leaves a mask 0 spawn alone). The quest NPCs stay at 1."""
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
                    self.assertNotIn(guid, guids, (table, guid))  # a quest NPC
                    self.assertFalse(spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT, guid)
                    continue
                # set by these blocks or carrying the bit already (the hand spawns of the boss WPs' revs)
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT,
                                (table, guid))
        creatures = self.out_live_spawns["creature"]
        self.assertTrue(creatures, "no live creature spawn of map 48: the replay is empty")
        hidden = {g for g, r in creatures.items() if spawn_state.spawn_mask(r) == 0}
        self.assertTrue(set(HIDDEN_BY_REVS) <= hidden, sorted(set(HIDDEN_BY_REVS) - hidden))
        self.assertRegex("\n".join(self.out.notes), r"\d+ hidden \(spawnMask 0\) spawn\(s\) left hidden")
        # Baron's hand spawn carries both bits already (S0's rev); the Reliquary is heroic only (spawnMask 2)
        self.assertEqual(spawn_state.spawn_entry(creatures[BARON_SPAWN_GUID]), 12876)
        self.assertEqual(spawn_state.spawn_mask(creatures[BARON_SPAWN_GUID]) & 3, 3)
        reliquaries = [r for r in self.out_live_spawns["gameobject"].values() if int(r.get("id") or 0) == 301580]
        if reliquaries:
            self.assertEqual({spawn_state.spawn_mask(r) for r in reliquaries}, {2})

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

    # --- the Finder -------------------------------------------------------------------------------------------

    def _lfg_rows(self):
        return {r["ID"]: r for r in self.dsl["lfg_dungeons"]}

    def _stock(self):
        return {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename,
                                                     dbcfmt.LFGDUNGEONS)}

    def test_the_heroic_entry(self):
        rows, stock = self._lfg_rows(), self._stock()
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
        self.assertEqual(rows[336]["Name_Lang_enUS"], "Blackfathom Deeps")
        # no stock row is rewritten: the normal entry 10 stays as stock
        self.assertNotIn(10, rows, "the stock normal Finder row 10 of map 48 was rewritten")

    def test_the_heroic_entry_copies_the_normal_entrys_start(self):
        """Entry 10 has no lfg_dungeon_template row (the Finder falls back to the areatrigger 257): 336 copies none."""
        templates = {int(r["dungeonId"]): r for r in self.dsl["lfg_dungeon_templates"]}
        self.assertNotIn(10, self.lfg_inputs.positions)
        self.assertNotIn(336, templates)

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
