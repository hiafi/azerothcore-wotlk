"""
Sunken Temple build WP-0 (2026-12-19): the `sunken_temple` reservation in source/ids.yaml pinned exactly, stacked after
the gear's `sunken_temple_items`, the `item_copies_3` pool and the Maraudon build (sunken-temple-build.HANDOFF.md
s3.3), the DungeonEncounter block widened to 1299 (s7 #4 A), plus the record-only picks (kinds ids.yaml has no table
for).

Each block is pinned by its own range, never a global max (LS N17). Reads ids.yaml and scopes.yaml only (no lock, no
live row), so it passes before and after the write run (RB-109).

Run directly:

    apps/dbc-tools/.venv/bin/python3 -m pytest apps/dbc-tools/lib/test_sunk_ids.py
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


class SunkenTempleIdsTest(unittest.TestCase):
    EXPECTED = {
        "spell": (223600, 224599),
        "creature": (302120, 302239),
        "gameobject": (301620, 301649),
        "spellvisual": (94210, 94259),
        "creaturedisplayinfo": (90430, 90439),
        "creaturemodeldata": (90430, 90439),
    }
    # the earlier owners the ladder sits past (pinned as constants, each by its own range)
    MARAUDON_BUILD = {"spell": (222300, 223099), "creature": (302020, 302119), "gameobject": (301600, 301619),
                      "spellvisual": (94170, 94209), "creaturedisplayinfo": (90420, 90423)}
    GEAR = {"spell": (223100, 223199), "creature": (301385, 301389)}
    COPY_POOL_3 = (223200, 223599)
    # record-only picks (HANDOFF s3.3): each must stay named in the ids.yaml comment block
    RECORD_ONLY = ("1981-1982", "1019", "141", "1193-1200", "341", "342", "343", "90126", "5300070", "900194",
                   "310927", "1400-1599", "1702002", "77468")

    def test_sunken_temple_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["sunken_temple"].items()}
        self.assertEqual(got, self.EXPECTED)

    def test_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["sunken_temple"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "sunken_temple" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["sunken_temple"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_spells_clear_every_copy_pool(self):
        cfg = RESERVATIONS["sunken_temple"]["spell"]
        block = BLOCKS["item_spell_copy"]
        pools = [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block.get("more") or []]
        self.assertIn(self.COPY_POOL_3, pools)
        for low, high in pools:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))

    def test_ladder_follows_maraudon_the_gear_and_the_third_pool(self):
        build = RESERVATIONS["sunken_temple"]
        mara = RESERVATIONS["maraudon"]
        for table, (low, high) in self.MARAUDON_BUILD.items():
            self.assertEqual((mara[table]["start"], mara[table]["end"]), (low, high), table)
            self.assertGreater(build[table]["start"], high, table)
        gear = RESERVATIONS["sunken_temple_items"]
        for table, (low, high) in self.GEAR.items():
            self.assertEqual((gear[table]["start"], gear[table]["end"]), (low, high), table)
            self.assertGreater(build[table]["start"], high, table)
        self.assertGreater(build["spell"]["start"], self.COPY_POOL_3[1])

    def test_slices_fit_the_blocks(self):
        # HANDOFF s3.3: spells 1000, creatures 120, GOs 30, SV/Kit/EN 50, displays 10
        build = RESERVATIONS["sunken_temple"]
        sizes = {"spell": 1000, "creature": 120, "gameobject": 30, "spellvisual": 50, "creaturedisplayinfo": 10}
        for table, size in sizes.items():
            self.assertEqual(build[table]["end"] - build[table]["start"] + 1, size, table)
        self.assertEqual(build["creaturedisplayinfo"], build["creaturemodeldata"])

    def test_the_displays_leave_the_markers_slice_alone(self):
        self.assertFalse(_overlap(RESERVATIONS["sunken_temple"]["creaturedisplayinfo"], {"start": 90500, "end": 90699}))

    def test_encounter_block_holds_the_heroic_copies(self):
        # s7 #4 A: the eight heroic copies 1193-1200 cross the old 1199 end; the block ends at 1299
        block = BLOCKS["dungeonencounter"]
        self.assertEqual((block["start"], block["end"]), (1000, 1299))
        self.assertTrue(block["start"] <= 1193 and 1200 <= block["end"])

    def test_record_only_picks_stay_documented(self):
        for pick in self.RECORD_ONLY:
            self.assertIn(pick, IDS_TEXT, pick)

    def test_scope_pairs_the_gear_and_the_build(self):
        scopes_yaml = (TOOL_ROOT / "source" / "scopes.yaml").read_text()
        self.assertIn("reservations: [sunken_temple_items, sunken_temple]", scopes_yaml)
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertEqual(scopes.defs["sunken_temple"].reservations, ("sunken_temple_items", "sunken_temple"))


if __name__ == "__main__":
    unittest.main()
