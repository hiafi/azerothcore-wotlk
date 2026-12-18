"""
Maraudon build WP-0 (2026-12-17): the `maraudon` reservation in source/ids.yaml pinned exactly, stacked after the
gear's `maraudon_items`, the `item_copies_2` pool, the Hero focus auras and the Razorfen Downs build
(maraudon-build.HANDOFF.md s3.3), plus the record-only picks (kinds ids.yaml has no table for).

Each block is pinned by its own range, never a global max (LS N17). Reads ids.yaml and scopes.yaml only (no lock, no
live row), so it passes before and after the write run (RB-109).

Run directly:

    apps/dbc-tools/.venv/bin/python3 -m pytest apps/dbc-tools/lib/test_mara_ids.py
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


class MaraudonIdsTest(unittest.TestCase):
    EXPECTED = {
        "spell": (222300, 223099),
        "creature": (302020, 302119),
        "gameobject": (301600, 301619),
        "spellvisual": (94170, 94209),
        "creaturedisplayinfo": (90420, 90423),
        "creaturemodeldata": (90420, 90423),
    }
    # the earlier owners the ladder sits past (pinned as constants, each by its own range)
    RFD_BUILD = {"spell": (221600, 222199), "creature": (301970, 302019), "gameobject": (301590, 301599),
                 "spellvisual": (94140, 94169)}
    HERO_FOCUS = (222200, 222209)
    # record-only picks (HANDOFF s3.3): each must stay named in the ids.yaml comment block
    RECORD_ONLY = ("1979", "1980", "1018", "140", "1185-1192", "338-340", "90125", "5300068", "900192", "310877",
                   "1200-1399")

    def test_maraudon_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["maraudon"].items()}
        self.assertEqual(got, self.EXPECTED)

    def test_maraudon_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["maraudon"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "maraudon" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_maraudon_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["maraudon"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_spells_clear_every_copy_pool(self):
        cfg = RESERVATIONS["maraudon"]["spell"]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))

    def test_ladder_follows_the_gear_the_hero_auras_and_razorfen_downs(self):
        build = RESERVATIONS["maraudon"]
        rfd = RESERVATIONS["razorfen_downs"]
        for table, (low, high) in self.RFD_BUILD.items():
            self.assertEqual((rfd[table]["start"], rfd[table]["end"]), (low, high), table)
            self.assertGreater(build[table]["start"], high, table)
        hero = RESERVATIONS["hero_focus"]["spell"]
        self.assertEqual((hero["start"], hero["end"]), self.HERO_FOCUS)
        self.assertGreater(build["spell"]["start"], self.HERO_FOCUS[1])
        gear = RESERVATIONS["maraudon_items"]
        for table in ("spell", "creature"):
            self.assertGreater(build[table]["start"], gear[table]["end"], table)

    def test_slices_fit_the_blocks(self):
        # HANDOFF s3.3: spells 222300-223099 (800), creatures 302020-302119 (100), GOs 20, SV/Kit/EN 40, displays 4
        build = RESERVATIONS["maraudon"]
        sizes = {"spell": 800, "creature": 100, "gameobject": 20, "spellvisual": 40, "creaturedisplayinfo": 4}
        for table, size in sizes.items():
            self.assertEqual(build[table]["end"] - build[table]["start"] + 1, size, table)
        self.assertEqual(build["creaturedisplayinfo"], build["creaturemodeldata"])

    def test_the_displays_leave_sunken_temple_and_the_markers_slices_alone(self):
        build = RESERVATIONS["maraudon"]["creaturedisplayinfo"]
        self.assertLessEqual(build["end"], 90423)  # 90424-90429 spare, 90430-90439 Sunken Temple's
        self.assertFalse(_overlap(build, {"start": 90500, "end": 90699}))

    def test_the_gear_hole_test_still_names_the_build(self):
        # the gear's DISPLAY_CANDIDATE hole: 90420-90423 are the build's four displays, 90424-90429 its spare; no
        # other reservation may overlap those (90430-90439 belong to Sunken Temple, which reserves them itself)
        hole = {"start": 90420, "end": 90429}
        for owner, tables in RESERVATIONS.items():
            for table in ("creaturedisplayinfo", "creaturemodeldata"):
                if owner != "maraudon" and table in tables:
                    self.assertFalse(_overlap(hole, tables[table]), (table, owner))

    def test_record_only_picks_stay_documented(self):
        for pick in self.RECORD_ONLY:
            self.assertIn(pick, IDS_TEXT, pick)

    def test_scope_pairs_the_gear_and_the_build(self):
        scopes_yaml = (TOOL_ROOT / "source" / "scopes.yaml").read_text()
        self.assertIn("reservations: [maraudon_items, maraudon]", scopes_yaml)
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertEqual(scopes.defs["maraudon"].reservations, ("maraudon_items", "maraudon"))


if __name__ == "__main__":
    unittest.main()
