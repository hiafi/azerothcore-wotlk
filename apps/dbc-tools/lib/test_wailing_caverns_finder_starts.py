"""
Wailing Caverns build F-1a (R-1-FW m3, the Blackrock Depths shape): the two Finder section starts agree everywhere they
are copied by hand.

Section 2 (The Winding Chasm, LFG 332, heroic 334) starts at (-118.1, -73.1, -68.1, 4.94) in four places:
  - C++: `kFinderSections` in modules/mod-dungeon-bosses/src/WailingCaverns/WailingCavernsRework.h;
  - dbc-tools: 332's lfg_dungeon_template position in source/world/lfg_classic_sections.py (334 is an `lfg_heroic()`
    copy of 332 in source/world/lfg_classic_heroic.py, so it takes the same start);
  - the checkpoint row (map 43, location_index 1) in modules/mod-dungeon-checkpoint/data/sql/db-world/
    u_dungeon_checkpoint_2026_12_08_00.sql, with any later file's UPDATE on top (applied in file-name order, as
    db-import does);
  - dungeon-clear's `S2_START` (WailingCavernsData.h), read when its worktree exists on this host.
Section 1 (The Pit of Fangs, LFG 1, heroic 333) starts at the stock entrance, areatrigger_teleport 228: the header's
start equals the checkpoint entrance row (location_index 0, u_dungeon_checkpoint_2026_10_11_01.sql), and LFG 1 has no
lfg_dungeon_template position of its own (the Finder falls back to the areatrigger). Each start must match to 0.01.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_finder_starts.py
"""

from __future__ import annotations

import re
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
HEADER = REPO_ROOT / "modules/mod-dungeon-bosses/src/WailingCaverns/WailingCavernsRework.h"
SECTIONS = TOOL_ROOT / "source/world/lfg_classic_sections.py"
HEROIC = TOOL_ROOT / "source/world/lfg_classic_heroic.py"
CHECKPOINT_DIR = REPO_ROOT / "modules/mod-dungeon-checkpoint/data/sql/db-world"
CHECKPOINT_ENTRANCES = CHECKPOINT_DIR / "u_dungeon_checkpoint_2026_10_11_01.sql"
CHECKPOINT_SECTIONS = CHECKPOINT_DIR / "u_dungeon_checkpoint_2026_12_08_00.sql"
# The build's DC worktree sits beside this CORE worktree (/home/plex/wow_server/worktrees/); elsewhere the check skips.
DC_DATA = (REPO_ROOT.parent / "dungeon-clear-wailing-caverns" / "src/Ai/Dungeon/DungeonClear/Data/Events"
           / "WailingCavernsData.h")

MAP = 43
_NUM = r"(-?\d+(?:\.\d+)?)f?"


def _header_starts() -> dict[int, tuple[float, ...]]:
    """lfgNormal -> (x, y, z, o) from kFinderSections."""
    text = HEADER.read_text(encoding="utf-8")
    block = text[text.index("kFinderSections{"):]
    block = block[:block.index("} };")]
    out = {}
    for m in re.finditer(r"\{\s*SECTION_\w+,\s*\"[^\"]+\",\s*(\d+),\s*(\d+),\s*\{\s*" + r",\s*".join([_NUM] * 4)
                         + r"\s*\}", block):
        out[int(m.group(1))] = tuple(float(m.group(i)) for i in range(3, 7))
    return out


def _finder_calls() -> dict[int, str]:
    """LFG id -> the text of its lfg_dungeon / lfg_override call in the sections file."""
    text = SECTIONS.read_text(encoding="utf-8")
    return {int(m.group(1)): m.group(0) for m in re.finditer(r"lfg_(?:dungeon|override)\(\s*(\d+),[^()]*?(?:\([^()]*"
                                                             r"\)[^()]*?)*\)", text, re.S)}


def _position(call: str) -> tuple[float, ...] | None:
    m = re.search(r"position=\(" + r",\s*".join([_NUM] * 4) + r"\)", call)
    return tuple(float(m.group(i)) for i in range(1, 5)) if m else None


def _checkpoint_starts() -> dict[int, tuple[float, ...]]:
    """location_index -> (x, y, z, o) of the map 43 entrance-type rows, later files' UPDATEs applied."""
    out = {}
    for path in (CHECKPOINT_ENTRANCES, CHECKPOINT_SECTIONS):
        for m in re.finditer(rf"\({MAP},\s*0,\s*(\d),\s*0,\s*" + r",\s*".join([_NUM] * 4), path.read_text()):
            out[int(m.group(1))] = tuple(float(m.group(i)) for i in range(2, 6))
    update = re.compile(r"UPDATE `dungeon_checkpoint_location`\s+SET `position_x` = " + _NUM
                        + r", `position_y` = " + _NUM + r", `position_z` = " + _NUM + r", `orientation` = " + _NUM
                        + rf"[^;]*?WHERE `map_id` = {MAP} AND `creature_entry` = 0 AND `location_index` = (\d)", re.S)
    for path in sorted(CHECKPOINT_DIR.glob("u_dungeon_checkpoint_*.sql")):
        if path.name <= CHECKPOINT_SECTIONS.name:
            continue
        for m in update.finditer(path.read_text()):
            out[int(m.group(5))] = tuple(float(m.group(i)) for i in range(1, 5))
    return out


class FinderStartsTest(unittest.TestCase):
    def assertSameSpot(self, a, b, what):
        self.assertIsNotNone(b, what)
        for u, v in zip(a, b):
            self.assertAlmostEqual(u, v, delta=0.01, msg=what)

    def test_section_two_agrees_everywhere(self):
        header = _header_starts()
        self.assertEqual(sorted(header), [1, 332])
        start = header[332]
        self.assertSameSpot(start, _position(_finder_calls().get(332, "")), "lfg_dungeon(332) position")
        self.assertSameSpot(start, _checkpoint_starts().get(1), "checkpoint 43/0/1")
        # 334 is the heroic copy of 332 (the copy takes the normal row's start)
        self.assertRegex(HEROIC.read_text(encoding="utf-8"), r"lfg_heroic\(334, normal=332,")
        if DC_DATA.exists():
            m = re.search(r"Start S2_START = \{\s*" + r",\s*".join([_NUM] * 4) + r"\s*\}", DC_DATA.read_text())
            self.assertIsNotNone(m, "DC S2_START")
            self.assertSameSpot(start, tuple(float(m.group(i)) for i in range(1, 5)), "DC S2_START")

    def test_section_one_is_the_stock_entrance(self):
        start = _header_starts()[1]
        self.assertSameSpot(start, _checkpoint_starts().get(0), "checkpoint 43/0/0 (areatrigger_teleport 228)")
        self.assertSameSpot(start, (-163.49, 132.9, -73.66, 5.83), "areatrigger_teleport 228 (SELECT 2026-12-09)")
        # no Finder position of its own: LFG 1 (and its heroic copy 333) fall back to the areatrigger
        self.assertIsNone(_position(_finder_calls().get(1, "")))
        self.assertRegex(HEROIC.read_text(encoding="utf-8"), r"lfg_heroic\(333, normal=1,")


if __name__ == "__main__":
    unittest.main()
