"""
Makes Ascension's flat ground discs (`SPELLS\\target_*_state_projected.m2`) hold still when a creature wears them.

Each one is a spell state model: its first animation (id 0) is only a 333 ms fade-in, and the lasting look is
animation 158. A spell effect plays 0 and then 158; a creature display loops animation 0 (Stand) for as long as it
lives, so the disc faded in from nothing three times a second and never showed its lasting look. The swirl itself runs
on global loops, not on an animation, so holding the fade at full strength leaves the animated disc.

`build_patch_m.py` applies this as it packs, so every disc in the working copy is covered, whichever patch script
extracted it, and the extracted files stay as Ascension ships them.
"""

from __future__ import annotations

import re
import struct

DISC_NAME = re.compile(r"target_\w+_state_projected\.m2", re.IGNORECASE)

# M2 v264 header offsets (count, offset), as in m2_patch.py.
OFS_COLORS, OFS_TRANSPARENCY = 0x48, 0x58
TRACK_SIZE = 20
COLOR_SIZE = 2 * TRACK_SIZE     # an RGB track, then its alpha track
NO_GLOBAL_LOOP = -1


def is_state_disc(name: str) -> bool:
    return DISC_NAME.fullmatch(name) is not None


def _hold_first_animation(out: bytearray, track: int, key_size: int) -> None:
    """Every key of the track's animation 0 becomes its last key (a track on a global loop has no animations)."""
    global_loop, = struct.unpack_from("<h", out, track + 2)
    animations, headers = struct.unpack_from("<II", out, track + 12)
    if global_loop != NO_GLOBAL_LOOP or not animations:
        return
    count, keys = struct.unpack_from("<II", out, headers)
    if count < 2:
        return
    last = out[keys + key_size * (count - 1):keys + key_size * count]
    if len(last) != key_size:
        raise ValueError(f"track at {track:#x}: keys outside the file")
    out[keys:keys + key_size * count] = last * count


def hold_stand(data: bytes) -> bytes:
    """The model with animation 0 held at the end of its fade-in. Same size; a second pass changes nothing."""
    if data[:4] != b"MD20" or struct.unpack_from("<I", data, 4)[0] != 264:
        raise ValueError("not a v264 M2 model")
    out = bytearray(data)
    count, ofs = struct.unpack_from("<II", data, OFS_COLORS)
    for i in range(count):
        _hold_first_animation(out, ofs + COLOR_SIZE * i, 12)
        _hold_first_animation(out, ofs + COLOR_SIZE * i + TRACK_SIZE, 2)
    count, ofs = struct.unpack_from("<II", data, OFS_TRANSPARENCY)
    for i in range(count):
        _hold_first_animation(out, ofs + TRACK_SIZE * i, 2)
    return bytes(out)
