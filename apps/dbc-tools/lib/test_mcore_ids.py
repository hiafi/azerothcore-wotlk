"""
Molten Core build WP-0 (2026-12-23): the `molten_core` reservation in source/ids.yaml pinned exactly, stacked after the
gear's `molten_core_items` and the Sunken Temple build, with the per-WP slices of the handoff (molten-core-build.
HANDOFF.md s3.3) pinned as constants and checked to tile each block, the display, visual and sound picks, the
record-only picks (kinds ids.yaml has no table for) and the scope pairing.

Each block is pinned by its own range, never a global max (LS N17). Reads ids.yaml and scopes.yaml only (no lock, no
live row), so it passes before and after the write run (RB-109).

Run directly:

    apps/dbc-tools/.venv/bin/python3 -m pytest apps/dbc-tools/lib/test_mcore_ids.py
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
RESERVATIONS = IDS.get("reservations") or {}
BLOCKS = {name: cfg for name, cfg in IDS.items() if name != "reservations"}
IDS_TEXT = (TOOL_ROOT / "source" / "ids.yaml").read_text()


def _overlap(a: dict, b: dict) -> bool:
    return a["start"] <= b["end"] and b["start"] <= a["end"]


def _tiles(slices: list[tuple[int, int]], low: int, high: int) -> bool:
    """True when the slices follow each other with no gap and no overlap and cover low..high exactly."""
    if slices[0][0] != low or slices[-1][1] != high:
        return False
    return all(nxt[0] == prev[1] + 1 for prev, nxt in zip(slices, slices[1:]))


class MoltenCoreBuildIdsTest(unittest.TestCase):
    EXPECTED = {
        "spell": (224800, 226199),
        "creature": (302250, 302449),
        "gameobject": (301650, 301699),
        "spellvisual": (94260, 94299),
        "creaturedisplayinfo": (90500, 90519),
        "creaturemodeldata": (90500, 90519),
        "gameobjectdisplayinfo": (90002, 90009),
        "soundentries": (90191, 90199),
    }
    # the per-WP slices (HANDOFF s3.3), in order; the last row of each table is the spare
    SPELL_SLICES = [
        ("S0 and KT-MC", 224800, 224899), ("D1", 224900, 224999), ("D2", 225000, 225079), ("D3", 225080, 225159),
        ("D4", 225160, 225239), ("D5", 225240, 225319), ("D6", 225320, 225399), ("D7", 225400, 225479),
        ("D8", 225480, 225559), ("D9", 225560, 225679), ("D10", 225680, 225799), ("D10H", 225800, 225879),
        ("T1", 225880, 225959), ("T2", 225960, 226039), ("spare", 226040, 226199),
    ]
    CREATURE_SLICES = [
        ("S0 and KT-MC", 302250, 302264), ("D1", 302265, 302274), ("D2", 302275, 302279), ("D3", 302280, 302284),
        ("D4", 302285, 302294), ("D5", 302295, 302309), ("D6", 302310, 302319), ("D7", 302320, 302334),
        ("D8", 302335, 302339), ("D9", 302340, 302354), ("D10", 302355, 302374), ("D10H", 302375, 302384),
        ("T1", 302385, 302394), ("T2", 302395, 302404), ("spare", 302405, 302449),
    ]
    # gameobjects: only these WPs get any (the others are "none" in the handoff)
    GAMEOBJECT_SLICES = [
        ("S0 and KT-MC", 301650, 301654), ("D5", 301655, 301659), ("D7", 301660, 301664), ("D9", 301665, 301669),
        ("D10", 301670, 301679), ("D10H", 301680, 301684), ("spare", 301685, 301699),
    ]
    # drill tags (in mod-boss-mechanics; record only, no table here)
    TAG_SLICES = [
        ("S0 and KT-MC", 1600, 1619), ("D1", 1620, 1634), ("D2", 1635, 1649), ("D3", 1650, 1664),
        ("D4", 1665, 1679), ("D5", 1680, 1694), ("D6", 1695, 1709), ("D7", 1710, 1724), ("D8", 1725, 1739),
        ("D9", 1740, 1754), ("D10", 1755, 1769), ("D10H", 1770, 1779), ("T1", 1780, 1789), ("T2", 1790, 1799),
    ]
    # the earlier owners the ladder sits past (pinned as constants, each by its own range)
    GEAR = {"spell": (224600, 224799), "creature": (302240, 302249)}
    SUNKEN_TEMPLE_BUILD = {"spell": (223600, 224599), "creature": (302120, 302239), "gameobject": (301620, 301649),
                           "spellvisual": (94210, 94259)}
    COPY_POOL_3 = (223200, 223599)
    # record-only picks (HANDOFF s3.3): each phrase must stay in the ids.yaml comment block
    RECORD_ONLY = ("1600-1799", "MapDifficulty 1020", "dungeon_access 142", "DungeonEncounter 1201-1210",
                   "creature_immunities from 1983", "reference_loot_template from 1702010", "gossip_menu from 5300071",
                   "npc_text from 921062", "locks from 310983")

    def test_molten_core_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["molten_core"].items()}
        self.assertEqual(got, self.EXPECTED)

    def test_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["molten_core"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "molten_core" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["molten_core"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_spells_clear_every_copy_pool(self):
        cfg = RESERVATIONS["molten_core"]["spell"]
        block = BLOCKS["item_spell_copy"]
        pools = [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block.get("more") or []]
        self.assertIn(self.COPY_POOL_3, pools)
        for low, high in pools:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))

    def test_ladder_follows_the_gear_and_the_sunken_temple_build(self):
        build = RESERVATIONS["molten_core"]
        gear = RESERVATIONS["molten_core_items"]
        for table, (low, high) in self.GEAR.items():
            self.assertEqual((gear[table]["start"], gear[table]["end"]), (low, high), table)
            self.assertEqual(build[table]["start"], high + 1, table)  # the build starts right after the gear
        sunk = RESERVATIONS["sunken_temple"]
        for table, (low, high) in self.SUNKEN_TEMPLE_BUILD.items():
            self.assertEqual((sunk[table]["start"], sunk[table]["end"]), (low, high), table)
            self.assertGreater(build[table]["start"], high, table)

    def test_slices_tile_the_reservation(self):
        build = RESERVATIONS["molten_core"]
        for table, slices in (("spell", self.SPELL_SLICES), ("creature", self.CREATURE_SLICES),
                              ("gameobject", self.GAMEOBJECT_SLICES)):
            self.assertTrue(_tiles([(low, high) for _name, low, high in slices], build[table]["start"],
                                   build[table]["end"]), table)
            for name, low, high in slices:
                self.assertLessEqual(low, high, f"{table} {name}")

    def test_the_tag_slices_tile_1600_to_1799(self):
        self.assertTrue(_tiles([(low, high) for _name, low, high in self.TAG_SLICES], 1600, 1799))

    def test_slice_sizes_follow_the_handoff(self):
        # HANDOFF s3.3: spells 1,400, creatures 200, gameobjects 50, SV/Kit/EN 40, displays 20, GO displays 8, sounds 9
        build = RESERVATIONS["molten_core"]
        sizes = {"spell": 1400, "creature": 200, "gameobject": 50, "spellvisual": 40, "creaturedisplayinfo": 20,
                 "gameobjectdisplayinfo": 8, "soundentries": 9}
        for table, size in sizes.items():
            self.assertEqual(build[table]["end"] - build[table]["start"] + 1, size, table)
        self.assertEqual(build["creaturedisplayinfo"], build["creaturemodeldata"])

    def test_the_displays_and_sounds_stay_clear_of_the_neighbors(self):
        build = RESERVATIONS["molten_core"]
        # the boss mechanics markers moved to 91000-93999; nothing else holds 90500-90519 in any reservation
        for owner, tables in RESERVATIONS.items():
            if owner == "molten_core":
                continue
            for table in ("creaturedisplayinfo", "creaturemodeldata", "gameobjectdisplayinfo", "soundentries",
                          "spellvisual"):
                if table in tables:
                    self.assertFalse(_overlap(build[table], tables[table]), f"{table} vs {owner}")
        self.assertGreater(build["creaturedisplayinfo"]["start"], 90499)
        self.assertLess(build["creaturedisplayinfo"]["end"], 91000)

    def test_the_record_only_blocks_hold_the_picks(self):
        # MapDifficulty 1020, access 142 and the encounter copies 1201-1210 sit inside their blocks, past the live tips
        self.assertTrue(BLOCKS["mapdifficulty"]["start"] <= 1020 <= BLOCKS["mapdifficulty"]["end"])
        self.assertTrue(BLOCKS["dungeon_access"]["start"] <= 142 <= BLOCKS["dungeon_access"]["end"])
        enc = BLOCKS["dungeonencounter"]
        self.assertTrue(enc["start"] <= 1201 and 1210 <= enc["end"])
        sunk = IDS_TEXT  # the Sunken Temple copies end at 1200: this build's ten start right after
        self.assertIn("1193-1200", sunk)
        # the heroic creature lock block holds the tail pick, and the reference loot block holds 1702010
        heroic = BLOCKS["creature_heroic"]
        self.assertTrue(heroic["start"] <= 310983 <= heroic["end"])
        loot = BLOCKS["loot_reference"]
        spans = [(loot["start"], loot["end"])] + [(r["start"], r["end"]) for r in loot.get("more") or []]
        self.assertTrue(any(low <= 1702010 <= high for low, high in spans))

    def test_record_only_picks_stay_documented(self):
        for pick in self.RECORD_ONLY:
            self.assertIn(pick, IDS_TEXT, pick)

    def test_scope_pairs_the_gear_and_the_build(self):
        scopes_yaml = (TOOL_ROOT / "source" / "scopes.yaml").read_text()
        self.assertIn("reservations: [molten_core_items, molten_core]", scopes_yaml)
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertEqual(scopes.defs["molten_core"].reservations, ("molten_core_items", "molten_core"))


if __name__ == "__main__":
    unittest.main()
