"""
lib/m2_state_disc.py: a state disc worn by a creature holds its look instead of replaying its 333 ms fade-in.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_m2_state_disc.py
"""

from __future__ import annotations

import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import m2_state_disc as disc  # noqa: E402

SPELLS_DIR = TOOL_ROOT / "var" / "model-visual-dbc" / "SPELLS"
SHIPPED = sorted(p for p in SPELLS_DIR.glob("*") if disc.is_state_disc(p.name)) if SPELLS_DIR.is_dir() else []


def _keys(data: bytes, track: int, fmt: str) -> list[list[tuple]]:
    animations, headers = struct.unpack_from("<II", data, track + 12)
    out = []
    for i in range(animations):
        count, ofs = struct.unpack_from("<II", data, headers + 8 * i)
        out.append([struct.unpack_from(fmt, data, ofs + struct.calcsize(fmt) * k) for k in range(count)])
    return out


def _tracks(data: bytes) -> list[list[list[tuple]]]:
    """The color, color alpha and transparency tracks, each as its key list per animation."""
    out = []
    count, ofs = struct.unpack_from("<II", data, disc.OFS_COLORS)
    for i in range(count):
        out.append(_keys(data, ofs + disc.COLOR_SIZE * i, "<3f"))
        out.append(_keys(data, ofs + disc.COLOR_SIZE * i + disc.TRACK_SIZE, "<h"))
    count, ofs = struct.unpack_from("<II", data, disc.OFS_TRANSPARENCY)
    out += [_keys(data, ofs + disc.TRACK_SIZE * i, "<h") for i in range(count)]
    return out


def _synthetic(global_loop: int = -1) -> bytes:
    """A header and one transparency track: animation 0 fades in, animation 1 fades out."""
    data = bytearray(0x130)
    data[:4] = b"MD20"
    struct.pack_into("<I", data, 4, 264)
    track = len(data)
    struct.pack_into("<II", data, disc.OFS_TRANSPARENCY, 1, track)
    headers = track + disc.TRACK_SIZE
    keys = headers + 16
    data += struct.pack("<HhIIII", 1, global_loop, 0, 0, 2, headers)
    data += struct.pack("<4I", 2, keys, 2, keys + 4)
    data += struct.pack("<4h", 0, 32767, 32767, 0)
    return bytes(data)


class NameTest(unittest.TestCase):
    def test_only_the_projected_state_discs_match(self):
        self.assertTrue(disc.is_state_disc("target_water_state_projected.m2"))
        self.assertTrue(disc.is_state_disc("Target_Frost_State_Projected.M2"))
        for name in ("target_water_state_projected00.skin", "target_water_state_4485122.blp", "bm_line_00_red.m2",
                     "target_fire_state.m2"):
            self.assertFalse(disc.is_state_disc(name), name)


class HoldTest(unittest.TestCase):
    def test_the_fade_in_is_held_and_the_other_animations_are_kept(self):
        held = disc.hold_stand(_synthetic())
        self.assertEqual(_tracks(held), [[[(32767,), (32767,)], [(32767,), (0,)]]])

    def test_a_global_loop_track_is_left_alone(self):
        data = _synthetic(global_loop=0)
        self.assertEqual(disc.hold_stand(data), data)

    def test_a_foreign_file_is_refused(self):
        with self.assertRaises(ValueError):
            disc.hold_stand(b"SKIN" + bytes(0x200))

    @unittest.skipUnless(SHIPPED, "no working copy in this checkout")
    def test_every_shipped_disc_holds_its_lasting_look(self):
        for path in SHIPPED:
            with self.subTest(model=path.name):
                data = path.read_bytes()
                held = disc.hold_stand(data)
                self.assertEqual(len(held), len(data))
                self.assertEqual(disc.hold_stand(held), held)
                before, after = _tracks(data), _tracks(held)
                for was, now in zip(before, after):
                    self.assertEqual(len(set(now[0])), 1)           # Stand never changes
                    self.assertEqual(now[0][-1], was[0][-1])        # and it is the fade's end
                    self.assertEqual(now[1:], was[1:])
                    self.assertGreater(max(now[0][0]), 0)


if __name__ == "__main__":
    unittest.main()
