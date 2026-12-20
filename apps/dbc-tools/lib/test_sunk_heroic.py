"""
Sunken Temple's heroic declaration (Sunken Temple build, WP-H): source/world/dungeons/sunken_temple.py as generate.py
loads it, the heroic Finder entries 342 and 343 of source/world/lfg_classic_heroic.py (against the sections of
lfg_classic_sections.py), and the four conf lines (the content gate's `109:N,H`, BM's `MapLevels` pin `109h:60`, DD's
`Heroic.Maps` += 109).

Covered: the heroic() arguments (MapDifficulty 1019 with MaxPlayers 5, dungeon_access 141, DungeonEncounter 1193-1200,
spawn masks, no event spawns, Q's quest NPC slice pinned normal-only), the four re-points of S0 (Morphaz 1250, Hazzas
1500, Jammal'an and Ogom 3000, Atal'alarion 9000; Dreamscythe, Weaver, the Avatar and the Shade stay stock), the roles /
extra / skip declarations (the fifteen boss bodies, the 19 build units as extras, the shared and friendly entries and
the six stale stock summons out), the boss overrides against SunkenTempleRework.h's `Health` table (handoff 3.6, 7 #16
A: the spec's own heroic numbers), the heroic melee (decision 4 B, 411, and the two bosses whose stock swing is higher
keep their normal share: rule 153), the kit units' numbers against the Logic headers, the predicted heroic ids
(`_HEROIC_ID`, `HEROIC_PREDICTED`), and the expansion against the live replay: no ERROR or WARNING, the eight heroic
encounters paired with the normal rows in (OrderIndex, Bit, ID) order and their credits, the two Finder ends (the
heroic Shade 1199 ends 342, the heroic Weaver 1196 ends 343), the creature set and the predicted heroic_ids.lock lines
(310927 on, or the committed ones), the bosses' INSTANCE_BIND, immunity, assist flags and detection range, the tier's
trash, the spawn masks by guid (every hidden spawn stays hidden, the quest NPC slice stays normal-only, the font and
the bosses carry the bit) and the client MapDifficulty.dbc / DungeonEncounter.dbc rows (the patch-Z merge).

Heroic predictions hold until the write run mints heroic_ids.lock: every test that reads a predicted id accepts the
state before it (a prediction) and after it (the lock's lines, the same numbers), and the encounter links read the
declaration over the live rows, so they pass in both write states (RB-109, rule 157).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_heroic.py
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

DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "sunken_temple.py"
LFG_HEROIC_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_heroic.py"
LFG_SECTIONS_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_sections.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "sunken_temple"
LOGIC_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = LOGIC_DIR / "SunkenTempleRework.h"
CONTENT_GATE_DIST = REPO_ROOT / "modules" / "mod-content-gate" / "conf" / "content_gate.conf.dist"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

# The BM and DD modules are separate repositories with their own worktrees: the conf dists are read from the build's
# worktrees first (its own edit), else from the module directories of this checkout when they are present there.
_WORKTREES = Path("/home/plex/wow_server/worktrees")


def _first_existing(*paths: Path) -> Path | None:
    return next((p for p in paths if p.exists()), None)


BM_CONF_DIST = _first_existing(
    _WORKTREES / "boss-mechanics-sunken-temple" / "conf" / "mod_boss_mechanics.conf.dist",
    REPO_ROOT / "modules" / "mod-boss-mechanics" / "conf" / "mod_boss_mechanics.conf.dist",
)
DD_CONF_DIST = _first_existing(
    _WORKTREES / "mod-dungeon-difficulties-sunken-temple" / "conf" / "mod_dungeon_difficulties.conf.dist",
    REPO_ROOT / "modules" / "mod-dungeon-difficulties" / "conf" / "mod_dungeon_difficulties.conf.dist",
)

MAP_ID = 109
MAP_DIFFICULTY_ID, ACCESS_ID = 1019, 141
HEROIC_ENCOUNTER_IDS = tuple(range(1193, 1201))
# normal id -> (heroic id, OrderIndex, Bit, name, credit creature): the pairing is (OrderIndex, Bit, ID), the walking
# order after the four re-points (Morphaz 5000 -> 1250, Hazzas 6000 -> 1500, Jammal'an and Ogom 500 -> 3000,
# Atal'alarion 0 -> 9000; Dreamscythe 1000, Weaver 2000, the Avatar 7000 and the Shade 8000 are stock)
ENCOUNTERS = {
    486: (1193, 1000, 1, "Dreamscythe", 5721),
    490: (1194, 1250, 5, "Morphaz", 5719),
    491: (1195, 1500, 6, "Hazzas", 5722),
    487: (1196, 2000, 2, "Weaver", 5720),
    488: (1197, 3000, 3, "Jammal'an the Prophet", 5710),
    492: (1198, 7000, 7, "Avatar of Hakkar", 8443),
    493: (1199, 8000, 8, "Shade of Eranikus", 5709),
    485: (1200, 9000, 0, "Atal'alarion", 8580),
}
STOCK_ENCOUNTERS = (485, 486, 487, 488, 490, 491, 492, 493)
REPOINTS = {490: 1250, 491: 1500, 488: 3000, 485: 9000}
# the two Finder sections: heroic entry -> (normal entry, the heroic final encounter)
FINDER = {342: (28, 1199), 343: (341, 1196)}
FINDER_NORMAL_ENTRIES = (28, 341)
START = (-319.24, 99.9, -131.85, 3.19)  # the zone-in (SunkenTempleRework.h kZoneIn)

DEFENDERS = (5712, 5713, 5714, 5715, 5716, 5717)
# Heroic boss health: SunkenTempleRework.h `Health` (handoff 3.6, 7 #16 A: the spec's own heroic numbers, no +25% and no
# x1.5; the single source every boss WP reads). entry -> (the `k<Boss>{ normal, heroic }` constant, heroic health,
# heroic melee). The melee is 411 (10% of the `109h:60` tank row 4,110, decision 4 B) except Dreamscythe and the Avatar
# whose stock swing is higher: their normal share (rule 153).
BOSSES = {
    5721: ("kDreamscythe", 355_000, 474),
    5720: ("kWeaver", 355_000, 411),
    5719: ("kPairPool", 390_000, 411),
    5722: ("kPairPool", 390_000, 411),
    5710: ("kJammalanOgomEach", 175_000, 411),
    5711: ("kJammalanOgomEach", 175_000, 411),
    8443: ("kAvatar", 290_000, 1_015),
    5709: ("kShade", 315_000, 411),
    8580: ("kAtalalarion", 550_000, 411),
    **{entry: ("kStatueDefender", 79_000, 411) for entry in DEFENDERS},
}
BOSS_MELEE = 411
NO_MELEE = 1
# kit unit -> (heroic health, melee, the Logic header and the constant that carry the health). `melee` is the NORMAL
# share of the unit's own DamageModifier (derivation below, recomputed by `_normal_share`).
KIT_UNITS = {
    302150: (20_000, 135, "AvatarOfHakkarLogic.h", "kKeeperHealth"),     # Hakkari Bloodkeeper (-> Health::kBloodkeeper)
    302160: (20_000, 135, "ShadeOfEranikusLogic.h", "kDreamwalkerHealth"),
    302161: (4_000, 203, "ShadeOfEranikusLogic.h", "kWhelpHealth"),
    302162: (8_000, 203, "ShadeOfEranikusLogic.h", "kNightmareAddBase"),
    302175: (15_000, 440, "WakeTheDreamerLogic.h", "kWyrmkinHealth"),
    302176: (15_000, 406, "WakeTheDreamerLogic.h", "kWandererHealth"),
    302177: (30_000, 406, "WakeTheDreamerLogic.h", "kScalebaneHealth"),
    **{entry: (40_000, BOSS_MELEE, "WardensReturnLogic.h", "kPitDefenderHealth") for entry in range(302195, 302201)},
    302210: (5_000, 135, "DefendersLogic.h", "kGuardianHealth"),
    302211: (5_000, 135, "DefendersLogic.h", "kGuardianHealth"),
    302212: (5_000, 135, "DefendersLogic.h", "kGuardianHealth"),
    302213: (5_000, NO_MELEE, "SunkenTempleKitLogic.h", "wardHealth"),
    302214: (5_000, NO_MELEE, "DefendersLogic.h", "kTotemHealth"),
    302215: (5_000, 135, "DefendersLogic.h", "kSkeletonHealth"),
}
# (level, unit class) -> (damage_base, attackpower), creature_classlevelstats SELECT 2026-12-19; the units'
# (level, class, DamageModifier) from their creature_template() rows and the live stock rows
STATS = {(49, 1): (26.9952, 200), (50, 1): (27.5899, 206), (49, 2): (24.9975, 188), (50, 2): (25.5204, 194),
         (49, 8): (22.8788, 89)}
NORMAL_SWING = {  # entry -> (level, class, DamageModifier)
    5721: (50, 1, 3.5), 8443: (50, 1, 7.5),
    5720: (50, 1, 2.0), 5719: (50, 1, 2.4), 5722: (50, 1, 2.4), 5709: (50, 1, 2.4), 8580: (49, 1, 2.4),
    5710: (50, 2, 2.4), 5711: (49, 2, 2.4), 5713: (49, 1, 2.4), 5714: (49, 1, 2.4), 5716: (49, 1, 2.4),
    5712: (49, 2, 2.4), 5717: (49, 2, 2.4), 5715: (49, 8, 2.4),
    302150: (49, 1, 1.0), 302160: (50, 1, 1.0), 302161: (50, 1, 1.5), 302162: (50, 1, 1.5),
    302175: (50, 1, 3.25), 302176: (50, 1, 3.0), 302177: (50, 1, 3.0),
    302210: (49, 1, 1.0), 302211: (49, 1, 1.0), 302212: (49, 1, 1.0), 302215: (49, 1, 1.0),
}
# units that never get a heroic body: Dream Stalker, the Weaver's pool and fate stalkers, Animate Flame, Spat Blood,
# Dream Cloud, Chain Stalker, the dreamers' stand-in (friendly) and Q's slice (302220-302224, normal only)
NO_HEROIC = (302124, 302125, 302130, 302131, 302135, 302151, 302163, 302190, *range(302220, 302225))
NORMAL_ONLY = tuple(range(302220, 302225))
SKIPPED = (5263, 5269, 6066, 8179, 8510, 8656, 8657, 8658, 15362, 15593)
# the stale stock summons of the Avatar event and the Defenders: nothing summons them after the rework's revs
STALE = (6066, 8179, 8510, 8656, 8657, 8658, 8437, 8438, 8440, 8497)
BOSS_SPAWN_ENTRIES = (5709, 5710, 5711, 5719, 5720, 5721, 5722, 8580, *DEFENDERS)
FONT_GUID = 14724  # the Essence Font (gameobject 148512): D6H's Wake the Dreamer option needs it on heroic
FIRST_HEROIC_BASE = 310926  # the lock ended here (Maraudon's Spirit of Magra) when the stock set was derived
# the stock set (every non-skipped hostile creature of the extraction): minted in entry order
STOCK_SET = (5226, 5228, 5256, 5259, 5267, 5270, 5271, 5273, 5277, 5280, 5283, 5291, 5708, 5709, 5710, 5711, 5712,
             5713, 5714, 5715, 5716, 5717, 5719, 5720, 5721, 5722, 8257, 8311, 8317, 8318, 8319, 8324, 8384, 8443,
             8580)
KIT_RANGE = range(302120, 302240)
# F-1a (R-1 ruling 3 C): the map-109 copies of 5263 and 5269 the four kept lair spawns name (the skeleton rev repoints
# them): `extra=` with their spawn counts, no summoner, the tier's elite body on heroic (no override)
CLONES = {302225: 3, 302226: 1}
QUEST_NPCS = {302220: 1}  # WP Q: the entrance NPC Jin'zakk (source/npcs/sunken_temple/dungeon_quests.py), one spawn
CLONE_GUIDS = {302225: (39828, 39833, 39840), 302226: (39745,)}
CLONE_STOCK = {302225: 5263, 302226: 5269}
# the proc and kick flags the boss kit binds (source/npcs/sunken_temple/_common.py boss_columns)
BOSS_FLAGS_EXTRA = 0x00000001 | 0x02000000 | 0x04000000


def _tank_row(level: int) -> float:
    """The normal tank column of BM's ReferenceHealth.Rows between rows 40 (2,307) and 52 (3,126)."""
    return 2307 + (3126 - 2307) * (level - 40) / 12


def _normal_share(entry: int) -> int:
    """round(hit / the level's normal tank row x 4,110): the hit is DamageModifier x (1.25 x damage_base + attackpower /
    14) x 2.0 on the warrior, paladin or mage row of the unit's level."""
    level, unit_class, modifier = NORMAL_SWING[entry]
    damage_base, attack_power = STATS[(level, unit_class)]
    return round(modifier * (1.25 * damage_base + attack_power / 14) * 2.0 / _tank_row(level) * 4110)


def _health_pair(constant: str, file: str = "SunkenTempleRework.h") -> tuple[int, ...]:
    """The numbers of `<constant>{ a, b }` (or `<constant> = n;`) in a header of src/SunkenTemple."""
    text = (LOGIC_DIR / file).read_text(encoding="utf-8")
    pair = re.search(rf"\b{constant}\{{\s*(\d+),\s*(\d+)\s*\}}", text)
    if pair:
        return tuple(int(v) for v in pair.groups())
    single = re.search(rf"\b{constant}\s*=\s*(\d+);", text)
    assert single, f"{file}: {constant}"
    return (int(single[1]),)


def _source_table(name: str) -> dict:
    """A module-level literal dict of sunken_temple.py (`_HEROIC_ID`)."""
    text = DUNGEON_FILE.read_text(encoding="utf-8")
    found = re.search(rf"^{name}(?:: [^=]+)? = (\{{.*?^\}}|\{{[^\n]*\}})", text, re.M | re.S)
    assert found, name
    return ast.literal_eval(found[1])


def _kit_declared() -> set[int]:
    """The entries source/npcs/sunken_temple/*.py declares with creature_template(<entry>, ...) or a private helper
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
    return found & set(KIT_RANGE)  # spell helpers take a 6-digit id first too; the gear's 3013xx are outside


def _entry(root: Path | None = None) -> tuple[dict, object]:
    reg = registry.load_class_package((root or TOOL_ROOT / "source") / "world" / "dungeons", ids_cfg=IDS)
    return {e["map_id"]: e for e in reg.dungeons}[MAP_ID], reg


def _fixture(root: Path, *, kit_text: dict[str, str] | None = None) -> Path:
    """A copy of the dungeon file beside a fake npc package (so `_KIT_NPCS` points into `root`)."""
    (root / "world" / "dungeons").mkdir(parents=True)
    (root / "npcs" / "sunken_temple").mkdir(parents=True)
    (root / "world" / "dungeons" / "sunken_temple.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
    for name, text in (kit_text or {}).items():
        (root / "npcs" / "sunken_temple" / name).write_text(text)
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
    """source/npcs/sunken_temple/_common.py as a module (the dungeon files never import the npc packages)."""
    import importlib.util  # noqa: PLC0415

    spec = importlib.util.spec_from_file_location("sunk_common_for_heroic_test", KIT_DIR / "_common.py",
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
        text = HEADER.read_text(encoding="utf-8")
        self.assertEqual(int(re.search(r"kEncounterHeroicFirst = (\d+);", text)[1]), HEROIC_ENCOUNTER_IDS[0])
        self.assertEqual(int(re.search(r"kEncounterHeroicLast = (\d+);", text)[1]), HEROIC_ENCOUNTER_IDS[-1])
        self.assertEqual(int(re.search(r"kMapDifficultyHeroic = (\d+);", text)[1]), MAP_DIFFICULTY_ID)
        self.assertEqual(int(re.search(r"kAccessRequirementHeroic = (\d+);", text)[1]), ACCESS_ID)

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

    def test_spawns_go_to_heroic_and_q_is_pinned_to_normal(self):
        self.assertTrue(self.heroic["spawn_mask"])
        self.assertFalse(self.heroic["event_spawns"])
        self.assertTrue(set(NORMAL_ONLY) <= set(self.heroic["normal_only_creatures"]))
        self.assertEqual(self.heroic["normal_only_spawns"], ())

    def test_the_four_repoints_are_the_declared_encounters(self):
        """S0's walking order: Morphaz, Hazzas, Jammal'an and Ogom and Atal'alarion move; Dreamscythe 486, Weaver 487,
        the Avatar 492 and the Shade 493 stay at their stock OrderIndex and undeclared (`lfg_dungeon(341,
        last_encounter=487)` and the stock link of 493 would be a second writer of the row: generate.py refuses
        that)."""
        declared = {d["id"]: d for d in self.reg.encounter_declarations if d["id"] in STOCK_ENCOUNTERS}
        self.assertEqual(sorted(declared), sorted(REPOINTS))
        for encounter, order in REPOINTS.items():
            self.assertEqual((declared[encounter]["kind"], declared[encounter]["order_index"]), ("repoint", order))
            self.assertIsNone(declared[encounter]["bit"], encounter)  # the bits (the slots) never move
        for encounter in (486, 487, 492, 493):
            self.assertNotIn(encounter, declared)
        self.assertEqual(declared[488]["credit"], (1, 224500))  # the second death, by the instance's credit spell

    def test_the_roles_extras_and_skips(self):
        by_entry = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in BOSSES:
            self.assertEqual(by_entry[entry]["role"], "boss", entry)
        self.assertEqual(self.entry["skip"], tuple(sorted(SKIPPED)))
        # the build's units are extras: a summon, no spawns, free text names who
        for unit in KIT_UNITS:
            self.assertEqual(by_entry[unit]["source"], "extra", unit)
            self.assertEqual((by_entry[unit]["role"], by_entry[unit]["spawns"]), ("trash", 0), unit)
            self.assertTrue(by_entry[unit]["summoned_by"], unit)
        for clone, spawns in CLONES.items():
            self.assertEqual((by_entry[clone]["source"], by_entry[clone]["role"]), ("extra", "trash"), clone)
            self.assertEqual(by_entry[clone]["spawns"], spawns, clone)
            self.assertFalse(by_entry[clone]["summoned_by"], clone)
        self.assertEqual({c["entry"] for c in self.entry["creatures"] if c["source"] == "extra"},
                         {*KIT_UNITS, *CLONES, *QUEST_NPCS})
        # WP Q's entrance NPC: a spawned npc (no heroic template: SKIP_ROLES), so the map has no undeclared entry
        for npc, spawns in QUEST_NPCS.items():
            self.assertEqual((by_entry[npc]["role"], by_entry[npc]["spawns"]), ("npc", spawns), npc)
        for never in NO_HEROIC:
            if never in QUEST_NPCS:
                continue
            self.assertNotIn(never, by_entry)  # run on their normal entry, friendly, or a helper nobody targets
        # the Avatar event's stock units are not summoned any more (D5 dropped their SmartAI): none is declared extra
        for stale in (8437, 8438, 8440, 8497):
            self.assertNotIn(stale, by_entry, stale)
        for stale in (6066, 8179, 8510, 8656, 8657, 8658):
            self.assertIn(stale, self.entry["skip"], stale)

    def test_the_boss_overrides_are_the_headers_heroic_health_and_the_melee(self):
        overrides = _overrides(self.heroic)
        for entry, (constant, health, melee) in BOSSES.items():
            with self.subTest(entry=entry):
                normal, heroic = _health_pair(constant)
                self.assertEqual(heroic, health)
                self.assertGreaterEqual(heroic, normal)  # rule 153: the heroic health is never below the normal one
                self.assertEqual(overrides[entry]["health"], health)
                self.assertEqual(overrides[entry]["melee"], melee)
                self.assertNotIn("tier", overrides[entry])
                # WP L: the body's own heroic lootid (its loot list at the Heroic tier) is the only column override
                self.assertEqual(overrides[entry].get("columns"), {"lootid": _source_table("_HEROIC_ID")[entry]})

    def test_the_boss_melee_is_decision_4b_or_the_normal_share(self):
        """411 (10% of the `109h:60` tank row 4,110) on every boss body; the two whose stock swing is higher keep the
        normal share (rule 153): Dreamscythe (DamageModifier 3.5) 474 and the Avatar (7.5) 1,015."""
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows")
        heroic_row = next(r for r in rows.split() if r.startswith("60h:")).split(":")
        self.assertEqual(round(int(heroic_row[2]) * 0.10), BOSS_MELEE)
        for entry, (_constant, _health, melee) in BOSSES.items():
            share = _normal_share(entry) if entry in NORMAL_SWING else 0
            self.assertEqual(melee, max(BOSS_MELEE, share), entry)  # never below the normal swing
        self.assertEqual({e: _normal_share(e) for e in (5721, 8443)}, {5721: 474, 8443: 1015})
        # every other boss body swings below 411 normally (the stock 2.4 and Weaver's 2.0)
        for entry in NORMAL_SWING:
            if entry in BOSSES and entry not in (5721, 8443):
                self.assertLess(_normal_share(entry), BOSS_MELEE, entry)

    def test_the_kit_unit_numbers_follow_the_scripts_headers(self):
        overrides = _overrides(self.heroic)
        for entry, (health, melee, file, constant) in KIT_UNITS.items():
            with self.subTest(entry=entry):
                self.assertEqual(entry in overrides, entry in self.declared, entry)
                if entry in overrides:
                    self.assertEqual(overrides[entry], {"health": health, "melee": melee})
                if constant == "kKeeperHealth":
                    self.assertEqual(_health_pair("kBloodkeeper")[1], health)
                elif constant == "kDreamwalkerHealth":
                    self.assertEqual(_health_pair("kDreamwalker")[1], health)
                elif constant == "kPitDefenderHealth":
                    self.assertEqual(_health_pair("kPitDefender")[0], health)
                elif constant == "wardHealth":
                    text = (LOGIC_DIR / file).read_text(encoding="utf-8")
                    self.assertIn("k.ward.wardHealth = heroic ? 5000u : 2000u;", text)
                else:
                    self.assertEqual(_health_pair(constant, file)[-1], health, constant)
                if melee != NO_MELEE and entry in NORMAL_SWING:
                    self.assertEqual(_normal_share(entry), melee, entry)
        self.assertEqual(self.declared & set(KIT_UNITS), set(KIT_UNITS), "a kit unit is not declared by any npc file")

    def test_the_predicted_ids_in_the_source_are_the_lock_mint_order(self):
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(ids), sorted(ids, key=ids.get))  # ids follow the entry order
        values = sorted(ids.values())
        self.assertEqual(values, list(range(values[0], values[0] + len(ids))))
        self.assertEqual(sorted(e for e in ids if e < 300000), list(STOCK_SET))
        self.assertEqual(sorted(e for e in ids if e >= 300000), sorted({*KIT_UNITS, *CLONES}))
        self.assertTrue(set(BOSSES) <= set(ids))
        self.assertFalse(set(ids) & set(NO_HEROIC))
        self.assertFalse(set(ids) & set(SKIPPED))
        self.assertFalse(set(ids) & set(STALE))
        self.assertEqual(len([e for e in ids if e < 300000]), 35)
        self.assertEqual(len(ids), 56)

    def test_the_npc_package_predictions_are_the_same_numbers(self):
        """HEROIC_PREDICTED of source/npcs/sunken_temple/_common.py is the kit part of `_HEROIC_ID`."""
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
            shutil.copytree(KIT_DIR, root / "npcs" / "sunken_temple", ignore=shutil.ignore_patterns("__pycache__"))
            (root / "world" / "dungeons" / "sunken_temple.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
            entry, _reg = _entry(root)
        overrides = _overrides(entry["heroic"])
        for unit in KIT_UNITS:
            self.assertEqual(unit in overrides, unit in self.declared, unit)

    def test_a_kit_override_appears_when_a_source_file_declares_the_template(self):
        cases = {
            "literal": ("g = creature_template(302150, 'Hakkari Bloodkeeper', **{})\n", True),
            "constant": ("KEEPER = 302150\ng = creature_template(KEEPER, 'Hakkari Bloodkeeper')\n", True),
            "constant with a comment": ("KEEPER = 302150  # D5\ng = creature_template(KEEPER, 'x')\n", True),
            "helper": ("def _unit(entry, name):\n    return creature_template(entry, name)\n"
                       "g = _unit(302150, 'Hakkari Bloodkeeper')\n", True),
            "docstring": ('''"""creature_template(302150, ...) is named here and is not a declaration."""\n''', False),
            "comment": ("# creature_template(302150, 'Hakkari Bloodkeeper')\n", False),
            "columns edit": ("creature_template_columns(302150, x=1)\n", False),
            "other unit": ("w = creature_template(302125, 'Dream Stalker')\n", False),
            "the gear's slice": ("w = creature_template(301385, 'Emerald Dragon Whelp')\n", False),
        }
        for label, (text, expected) in cases.items():
            with self.subTest(case=label), tempfile.TemporaryDirectory() as d:
                root = _fixture(Path(d), kit_text={"avatar_of_hakkar.py": text})
                entry, _reg = _entry(root)
                self.assertEqual(302150 in _overrides(entry["heroic"]), expected)

    def test_an_added_kit_unit_that_never_lands_gets_no_override(self):
        with tempfile.TemporaryDirectory() as d:
            root = _fixture(Path(d))  # an empty npc package: no kit unit declared at all
            entry, _reg = _entry(root)
        self.assertTrue(set(KIT_UNITS).isdisjoint(_overrides(entry["heroic"])))

    def test_the_declared_kit_rows_name_their_heroic_entry(self):
        """Each heroic-bodied kit unit's full `creature_template()` row names `difficulty_entry_1` = heroic_entry(<its
        entry>) through its file's tolerant `_heroic_column` helper (it only drops the column while no prediction
        exists, and the prediction is there; the expansion below fails the run on a row that names none)."""
        text = {path.name: path.read_text(encoding="utf-8") for path in KIT_DIR.glob("*.py")}
        for name in ("avatar_of_hakkar.py", "shade_of_eranikus.py", "shade_hard_mode.py", "atalalarion_hard_mode.py",
                     "defenders.py"):
            with self.subTest(file=name):
                self.assertIn("def _heroic_column(entry: int) -> dict:", text[name])
                self.assertIn("**_heroic_column(", text[name])
        common = _load_common()
        for entry in KIT_UNITS:
            self.assertEqual(common.heroic_entry(entry), _source_table("_HEROIC_ID")[entry], entry)

    def test_the_heroic_clones_are_the_stock_rows_and_the_revs_repoint_the_lair_spawns(self):
        """R-1 ruling 3 C: heroic_clones.py declares 302225 and 302226 with the stock columns of 5263 and 5269 plus
        `difficulty_entry_1`; the skeleton rev repoints the four kept lair spawns (after clearing 39745's flag) and
        rev_heroic_clones_sunken_temple.sql carries the side rows dbc-tools does not declare."""
        text = (KIT_DIR / "heroic_clones.py").read_text(encoding="utf-8")
        common = _load_common()
        for clone in CLONES:
            self.assertEqual(common.heroic_entry(clone), _source_table("_HEROIC_ID")[clone], clone)
            self.assertNotIn(CLONE_STOCK[clone], _source_table("_HEROIC_ID"))  # map 0's entries stay skipped
            self.assertIn(CLONE_STOCK[clone], SKIPPED)
        self.assertEqual(text.count("difficulty_entry_1=heroic_entry("), 2)
        self.assertTrue({*CLONES} <= self.declared)
        sql_dir = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
        skeleton = (sql_dir / "rev_skeleton_sunken_temple.sql").read_text(encoding="utf-8")
        repoints = []
        for clone, guids in CLONE_GUIDS.items():
            listed = guids[0] if len(guids) == 1 else f"IN ({', '.join(map(str, guids))})"
            where = f"= {listed}" if len(guids) == 1 else listed
            # The heroic bit rides on the repoint: the generated heroic rev sorts first and sees only the stock
            # entries, so it never sets these four (CHECK R1).
            sep = "\n    " if len(guids) > 1 else " "
            line = (f"UPDATE `creature` SET `id` = {clone}, `spawnMask` = `spawnMask` | 2 WHERE `id` = "
                    f"{CLONE_STOCK[clone]}{sep}AND `guid` {where};")
            self.assertIn(line, skeleton, clone)
            repoints.append(skeleton.index(line))
        # 39745's IMMUNE_TO_PC clear, its SmartAI row 2 and condition go first (they name the stock entry 5269)
        unflag = skeleton.index("UPDATE `creature` SET `unit_flags` = 0 WHERE `id` = 5269 AND `guid` = 39745;")
        self.assertLess(unflag, min(repoints))
        self.assertIn("`entryorguid` = -39745 AND `id` = 2;", skeleton)
        side = (sql_dir / "rev_heroic_clones_sunken_temple.sql").read_text(encoding="utf-8")
        for needle in ("(302225, 3, 30, 0)", "(302225, 6, 70, 0)", "(302226, 3, 30, 0)", "(302226, 6, 70, 0)",
                       "(302225, 0, 0, 0, 1, 0, 0, '')", "(302226, 1, 3361, 0, 0, 0)",
                       "11, 16186,", "11, 11642,", "11, 9613,", "(302225, 0, 6181, 0)", "(302226, 0, 6181, 0)"):
            self.assertIn(needle, side, needle)
        self.assertNotIn("5263", side.split("\nDELETE", 1)[1])  # nothing of the stock rows changes
        self.assertNotIn("5269", side.split("\nDELETE", 1)[1])

    def test_the_boss_columns_are_the_normal_rows_the_kits_build_on(self):
        """The heroic copy reads the normal row after the run's creature_template_columns() edits: the immunity set,
        INSTANCE_BIND with both assist flags and detection range 12 are the kit's (_common.boss_columns), so a boss that
        stops carrying them would lose them on heroic too."""
        common = _load_common()
        self.assertEqual(common.BOSS_FLAGS_EXTRA, BOSS_FLAGS_EXTRA)
        self.assertEqual(common.BOSS_DETECTION_RANGE, 12.0)
        self.assertEqual(set(BOSSES), set(common.IMMUNITY))

    def test_the_conf_dists(self):
        gate = CONTENT_GATE_DIST.read_text(encoding="utf-8")
        eastern = re.search(r'^ContentGate\.Open\.Instances\.EasternKingdoms\s*=\s*"([^"]*)"', gate, re.M)
        self.assertIsNotNone(eastern)
        self.assertIn("109:N,H", eastern[1].split())
        self.assertNotIn("109:N", eastern[1].split())
        bm_levels = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.MapLevels").split()
        self.assertIn("109h:60", bm_levels)  # the heroic (all level 60 bodies) and both hard modes read the 60h row
        # normal stays unpinned (handoff 3.6): the level 49-50 bosses and adds read the interpolated rows 40 and 52
        self.assertFalse([p for p in bm_levels if p.startswith("109:")], "normal Sunken Temple must stay unpinned")
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows").split()
        self.assertIn("40:2278:2307", rows)
        self.assertIn("52:3032:3126", rows)
        self.assertIn("60h:4120:4110", rows)
        dd = _conf_value(DD_CONF_DIST, "DungeonDifficulties.Heroic.Maps").split()
        self.assertIn("109", dd)
        self.assertTrue({"36", "209", "90", "70", "34", "429", "43", "47", "48", "129", "349"} <= set(dd))
        # both modules' text and the shipped value agree on the string that grew
        bm_text = BM_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(bm_text.count("349h:60 109h:60"), 2)  # the text's wrapped list and the value
        dd_text = DD_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(dd_text.count("43 47 48 129 349 109"), 3)  # the example, the list in the text, the value


class FinderSourceTest(unittest.TestCase):
    """The two heroic entries as the source files declare them (no live data)."""

    def test_the_declarations(self):
        heroic = registry.load_class_file(LFG_HEROIC_FILE, ids_cfg=IDS)
        sections = registry.load_class_file(LFG_SECTIONS_FILE, ids_cfg=IDS)
        by_id = {d["id"]: d for d in heroic.lfg_dungeon_declarations if d["kind"] == "heroic"}
        for heroic_id, (normal, _end) in FINDER.items():
            self.assertEqual((by_id[heroic_id]["normal"], by_id[heroic_id]["group"]), (normal, 12), heroic_id)
        declared = {d["id"]: d for d in sections.lfg_dungeon_declarations}
        self.assertEqual(declared[341]["last_encounter"], 487)  # Weaver, undeclared at his stock OrderIndex
        self.assertEqual(declared[341]["kind"], "dungeon")
        self.assertEqual(declared[28]["kind"], "override")
        self.assertEqual(tuple(declared[28]["position"]), START)
        self.assertEqual(tuple(declared[341]["position"]), START)
        block = IDS["lfgdungeons"]
        for heroic_id in FINDER:
            self.assertTrue(block["start"] <= heroic_id <= block["end"], heroic_id)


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
            # The npc package declares the build's units (source/npcs/sunken_temple/) as they land
            kit = registry.load_class_package(
                KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
            )
            for key in ("creature_templates", "creature_template_models", "creature_template_edits",
                        "creature_template_spells"):
                cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
            # only Sunken Temple's heroic is expanded here (the other dungeons have their own tests)
            cls.dsl["dungeons"] = [e if e["map_id"] == MAP_ID else dict(e, heroic=None) for e in cls.dsl["dungeons"]]
            cls.dsl["encounter_declarations"] = [d for d in cls.dsl["encounter_declarations"]
                                                 if d["id"] in STOCK_ENCOUNTERS]
            cls.index = spell_tables.load_spell_table_index()
            # the credit spell 224500 is declared in source/npcs/sunken_temple/instance.py (test_sunk_npcs pins it)
            cls.encounters = dungeon_encounters.expand(cls.dsl, lambda: dungeon_encounters.load_inputs(
                cls.index, {*existing, *(int(r["entry"]) for r in cls.dsl.get("creature_templates", []))},
                spell_ids={224500}, ids_cfg=IDS))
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
            sections = registry.load_class_file(LFG_SECTIONS_FILE, ids_cfg=IDS)
            cls.dsl["lfg_group_declarations"] = list(heroic.lfg_group_declarations)
            cls.dsl["lfg_dungeon_declarations"] = [
                d for d in [*heroic.lfg_dungeon_declarations, *sections.lfg_dungeon_declarations]
                if d["kind"] == "random" or d.get("normal") in FINDER_NORMAL_ENTRIES or d.get("id") in (28, 341)
            ]
            cls.lfg_inputs = lfg_dungeons.load_inputs(cls.index)
            cls.lfg_out = lfg_dungeons.expand(cls.dsl, lambda: cls.lfg_inputs)
        finally:
            sqlcorpus.deactivate()
        cls.entry = next(e for e in cls.dsl["dungeons"] if e["map_id"] == MAP_ID)
        cls.reports = {r.normal: r for r in cls.out.heroic_reports}
        cls.declared = _kit_declared()

    def test_it_is_clean(self):
        self.assertEqual((self.encounters.errors, self.encounters.warnings), ([], []))
        self.assertEqual(self.out.errors, [])
        self.assertEqual(self.out.warnings, [])
        self.assertEqual((self.lfg_out.errors, self.lfg_out.warnings), ([], []))

    def test_declared_kit_units_carry_their_heroic_entry(self):
        """A heroic-bodied kit unit names its heroic id in its own `creature_template()` row: the id of the predicted
        table (the run's ERROR otherwise: 'declares the full row - set difficulty_entry_1')."""
        predicted = _source_table("_HEROIC_ID")
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for entry in sorted(e for e in predicted if e >= 300000):
            with self.subTest(entry=entry):
                self.assertIn(entry, rows)
                self.assertEqual(int(rows[entry].get("difficulty_entry_1") or 0), predicted[entry])

    def test_eight_heroic_encounters_pair_with_the_normal_rows(self):
        rows = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 1 and r["MapID"] == MAP_ID}
        self.assertEqual(sorted(rows), list(HEROIC_ENCOUNTER_IDS))
        stock = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename,
                                                      dbcfmt.DUNGEONENCOUNTER) if r["MapID"] == MAP_ID}
        self.assertEqual(sorted(stock), sorted(STOCK_ENCOUNTERS))
        edited = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 0 and r["MapID"] == MAP_ID}
        normal = {**stock, **edited}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))
        for encounter, order in REPOINTS.items():
            self.assertEqual(normal[encounter]["OrderIndex"], order)  # the re-point reached the row the heroic reads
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
        self.assertEqual(sorted(r["Bit"] for r in rows.values()), [0, 1, 2, 3, 5, 6, 7, 8])  # bit 4 unused

    def test_the_credits_are_the_normal_creatures_and_the_instance_spell(self):
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        for normal_id, (heroic_id, _order, _bit, _name, credit) in ENCOUNTERS.items():
            for entry in (normal_id, heroic_id):
                if normal_id == 488:  # the second death: the instance's credit spell, on the heroic copy too
                    self.assertEqual((int(by_entry[entry]["creditType"]), int(by_entry[entry]["creditEntry"])),
                                     (1, 224500), entry)
                else:
                    self.assertEqual((int(by_entry[entry]["creditType"]), int(by_entry[entry]["creditEntry"])),
                                     (0, credit), entry)  # a heroic body credits the NORMAL entry

    def test_the_finder_entries_end_on_the_heroic_shade_and_the_heroic_weaver(self):
        """342 (the main level) completes on the heroic Shade (1199), 343 (the ring) on the heroic Weaver (1196); the
        six other heroic rows end nothing. The normal links: Weaver 487 ends 341, the Shade 493 ends 28 (stock). The
        declaration decides both write states: before the run the live 487 link is 0, after it 341."""
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in HEROIC_ENCOUNTER_IDS},
                         {e: next((h for h, (_n, end) in FINDER.items() if end == e), 0) for e in HEROIC_ENCOUNTER_IDS})
        normal = {e: int(by_entry[e]["lastEncounterDungeon"]) for e in ENCOUNTERS}
        self.assertEqual(normal, {**{e: 0 for e in ENCOUNTERS}, 487: 341, 493: 28})

    def test_the_heroic_entries_copy_the_normal_names_and_starts(self):
        rows = {r["ID"]: r for r in self.dsl["lfg_dungeons"]}
        stock = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename,
                                                      dbcfmt.LFGDUNGEONS)}
        starts = {int(r["dungeonId"]): r for r in self.dsl["lfg_dungeon_templates"]}
        self.assertEqual((rows[341]["Name_Lang_enUS"], rows[341]["TypeID"], rows[341]["Group_Id"], rows[341]["MapID"]),
                         ("Sunken Temple - The Ring", 1, 1, MAP_ID))
        for heroic_id, (normal_id, _end) in FINDER.items():
            with self.subTest(entry=heroic_id):
                row = rows[heroic_id]
                normal_name = rows[normal_id]["Name_Lang_enUS"] if normal_id in rows else \
                    stock[normal_id]["Name_Lang_enUS"]
                self.assertEqual(row["Name_Lang_enUS"], normal_name)
                self.assertEqual((row["TypeID"], row["Difficulty"], row["Group_Id"], row["MapID"], row["Flags"]),
                                 (5, 1, 12, MAP_ID, 3))
                self.assertEqual((row["MinLevel"], row["MaxLevel"]), (60, 62))
                self.assertIn(heroic_id, starts)  # each section has a start row to copy
                position = (starts[heroic_id]["position_x"], starts[heroic_id]["position_y"],
                            starts[heroic_id]["position_z"], starts[heroic_id]["orientation"])
                self.assertEqual(position, START)  # both sections start at the zone-in
        self.assertEqual(int(stock[28]["MapID"]), MAP_ID)

    def test_the_creature_set(self):
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        self.assertEqual({e for e in mapping if e < 300000}, {e for e in ids if e < 300000})
        for skipped in SKIPPED:  # no heroic body: shared entries, the friendly ones and the stale summons
            self.assertNotIn(skipped, mapping, skipped)
        for out in (*NO_HEROIC, *STALE):
            self.assertNotIn(out, mapping)
        for boss in BOSSES:
            self.assertIn(boss, mapping)
        declared_rows = {int(r["entry"]) for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for unit in KIT_UNITS:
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
        """The ids the first write run mints: normal-entry order from the lock's end for the stock set, the kit units
        after them in entry order, each unit's creature_template naming its id in difficulty_entry_1. After the write
        run the lines are committed: the same numbers (a lock that grew from another merge says so here: reconcile
        `_HEROIC_ID` and `HEROIC_PREDICTED`)."""
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        self.assertEqual({n: mapping[n] for n in ids if n in mapping}, {n: h for n, h in ids.items() if n in mapping})
        self.assertEqual(set(mapping), set(ids))
        first = min(ids.values())
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text())
        own = {n: h for n, h in locked.pairs.items() if locked.maps[n] == MAP_ID}
        if own:  # after the write run: the lines are the committed ones
            self.assertEqual(own, ids)
            self.assertEqual(self.out.lock_appended, [])
        else:  # before it: the next ids after the lock's highest line
            self.assertEqual(first, max([FIRST_HEROIC_BASE, *locked.pairs.values()]) + 1,
                             "the lock moved: reconcile _HEROIC_ID and HEROIC_PREDICTED")
            self.assertEqual(len(self.out.lock_appended), len(ids))
        self.assertFalse([line for line in self.out.lock_appended if int(line.split()[0]) in SKIPPED])

    def _rows(self):
        return ({int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)},
                {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)})

    def test_bosses(self):
        rows, normal_rows = self._rows()
        edited = dungeon_heroic.with_declared_templates(self.live, self.dsl).creature_templates
        heroic_entry = self.entry["heroic_entries"]
        for boss, (_constant, health, _melee) in BOSSES.items():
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
                self.assertEqual(int(row["lootid"]), heroic_entry[boss])  # WP L: the heroic body's own loot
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

    def test_the_boss_melee_is_decision_4b_or_the_normal_share(self):
        for boss, (_constant, _health, melee) in BOSSES.items():
            solved = self.reports[boss].solved
            swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
            self.assertAlmostEqual(swing, melee, delta=max(5, melee * 0.01), msg=boss)

    def test_the_heroic_rows_carry_no_script(self):
        """The heroic row never carries a ScriptName or AIName (the engine runs the NORMAL entry's script on heroic, and
        a script name on the heroic row would make it drop the difficulty link: `refusal_errors`)."""
        rows, _normal = self._rows()
        heroic_entry = self.entry["heroic_entries"]
        for entry in (*BOSSES, *CLONES, *(e for e in KIT_UNITS if e in heroic_entry)):
            self.assertEqual((rows[heroic_entry[entry]]["AIName"], rows[heroic_entry[entry]]["ScriptName"]), ("", ""),
                             entry)

    def test_the_kit_units(self):
        heroic_entry = self.entry["heroic_entries"]
        rows, _normal_rows = self._rows()
        for entry, (health, melee, _file, _constant) in KIT_UNITS.items():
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
                    self.assertAlmostEqual(swing, melee, delta=max(2, melee * 0.01))
                self.assertEqual(heroic_entry[entry], _source_table("_HEROIC_ID")[entry])

    def test_the_clones_take_the_elite_tier(self):
        rows, _normal = self._rows()
        heroic_entry = self.entry["heroic_entries"]
        for clone in CLONES:
            with self.subTest(clone=clone):
                report = self.reports[clone]
                self.assertEqual((report.role, report.solved.tier_row, report.solved.health),
                                 ("trash", "elite", 46_250))
                self.assertEqual(heroic_entry[clone], _source_table("_HEROIC_ID")[clone])
                self.assertEqual((rows[heroic_entry[clone]]["minlevel"], rows[heroic_entry[clone]]["maxlevel"]),
                                 (60, 60))

    def test_the_trash_takes_the_tier_as_it_is(self):
        rows, _normal = self._rows()
        heroic_entry = self.entry["heroic_entries"]
        tier = {0: ("normal", 15_000, 200), 1: ("elite", 46_250, 550), 2: ("rare", 92_500, 900),
                4: ("rare", 92_500, 900)}
        resized = {*BOSSES, *KIT_UNITS}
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

    def test_the_skipped_entries_get_no_heroic_entry(self):
        for entry in SKIPPED:
            links = [r for r in self.dsl.get("creature_template_edits", [])
                     if int(r["entry"]) == entry and "difficulty_entry_1" in r]
            self.assertEqual(links, [], entry)
            self.assertNotIn(entry, self.entry["heroic_entries"])

    def test_the_smart_ai_widening_touches_no_script_the_rework_replaces(self):
        """The rework's revs drop the SmartAI of the bosses; whatever is widened is SmartAI that stays."""
        blocks = [b for b in self.out.smart_blocks if "UPDATE `smart_scripts` " in b]
        widened = {int(g) for b in blocks for g in re.findall(r"`entryorguid` = (\d+)", b)}
        replaced = set(BOSSES) | set(STALE)
        # a boss row the live DB still carries before the deploy is dropped by the rev; after the deploy none is left
        # to widen. The kept stock SmartAI of the bosses (Jammal'an's and the Avatar's rows the revs name) is the only
        # overlap that may show before it: tolerate it, pin the replaced units that never had a row.
        self.assertFalse(widened & {5719, 5720, 5721, 5722, 8580}, sorted(widened & replaced))

    def _guids(self, table: str) -> set[int]:
        blocks = [b for b in self.out.spawn_blocks if f"UPDATE `{table}` " in b]
        return {int(g) for block in blocks for g in re.findall(r"\d+", block.split("`guid` IN (")[1])} \
            if blocks else set()

    def test_every_spawn_goes_to_heroic_except_the_hidden_and_the_normal_only(self):
        """By guid, not by a note's count: a later hand spawn changes the counts, and after the write run there is
        nothing left to set. A spawnMask 0 spawn (a rev retiring a stock spawn: the 179 cut trash guids and the
        forcefield) stays hidden: `0 | 2` would make it heroic-only (lib/dungeon_heroic.py leaves a mask 0 spawn
        alone). Q's quest NPC slice is never in the UPDATE; the one event spawn (Elder Starsong) stays normal-only."""
        for table in ("creature", "gameobject"):
            events = self.live.event_guids.get(table, set())
            guids = self._guids(table)
            for guid, row in self.out_live_spawns[table].items():
                if guid in events:
                    self.assertNotIn(guid, guids, (table, guid))
                    continue
                if spawn_state.spawn_mask(row) == 0:
                    self.assertNotIn(guid, guids, (table, guid))  # hidden stays hidden
                    continue
                if table == "creature" and spawn_state.spawn_entry(row) in NORMAL_ONLY:
                    self.assertNotIn(guid, guids, (table, guid))  # a quest NPC: the emitter never adds the bit
                    continue
                # set by these blocks or carrying the bit already (the hand spawns of the boss WPs' revs)
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT,
                                (table, guid))
        creatures = self.out_live_spawns["creature"]
        self.assertTrue(creatures, "no live creature spawn of map 109: the replay is empty")
        hidden = {g for g, r in creatures.items() if spawn_state.spawn_mask(r) == 0}
        # S0's trash rev hides 179 guids once it is applied; before the deploy the live DB shows none hidden
        self.assertIn(len(hidden), (0, 179))
        if hidden:
            self.assertRegex("\n".join(self.out.notes), r"\d+ hidden \(spawnMask 0\) spawn\(s\) left hidden")

    def test_the_boss_spawns_and_the_essence_font_carry_the_heroic_bit(self):
        """The D reports' requests: the boss and Defender spawns (all spawnMask 1 live) and D6H's Essence Font (guid
        14724, gameobject 148512: the Wake the Dreamer option exists on heroic only) get the heroic bit, by the
        generated UPDATE or already."""
        creatures = self.out_live_spawns["creature"]
        guids = self._guids("creature")
        seen = set()
        for guid, row in creatures.items():
            entry = spawn_state.spawn_entry(row)
            if entry in BOSS_SPAWN_ENTRIES:
                seen.add(entry)
                self.assertNotEqual(spawn_state.spawn_mask(row), 0, guid)  # never hidden
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & 2, guid)
        self.assertEqual(seen, set(BOSS_SPAWN_ENTRIES))
        font = self.out_live_spawns["gameobject"][FONT_GUID]
        self.assertEqual(int(font["id"]), 148512)
        self.assertTrue(FONT_GUID in self._guids("gameobject") or spawn_state.spawn_mask(font) & 2)
        self.assertNotIn(FONT_GUID, self.live.event_guids.get("gameobject", set()))
        self.assertTrue(self.entry["heroic"]["spawn_mask"])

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
        self.assertEqual({i: normal[i]["OrderIndex"] for i in REPOINTS}, REPOINTS)  # the client's boss list


if __name__ == "__main__":
    unittest.main()
