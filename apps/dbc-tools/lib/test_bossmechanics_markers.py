"""
Boss-mechanics marker assets (dungeon mechanics M1, WP-A): lib/blp_write.py, lib/m2_patch.py and
patch_bossmechanics_markers.py.

The M2 tests need the extracted Ascension source model; they read it from `var/bossmech-src/` (run
`patch_bossmechanics_markers.py --extract <patch-N.MPQ>` once) and skip with a message when it is
absent. Everything else (BLP, texture geometry, the id table, the SQL) needs no source files.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_bossmechanics_markers.py
"""

from __future__ import annotations

import contextlib
import io
import math
import struct
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_bossmechanics_markers as pbm  # noqa: E402
from lib import blp_write, m2_patch  # noqa: E402

SRC_DIR = TOOL_ROOT / "var" / "bossmech-src" / "SPELLS"
HAVE_SOURCE = (SRC_DIR / pbm.SOURCE_MODEL).is_file() and (SRC_DIR / pbm.SOURCE_SKIN).is_file()
NEEDS_SOURCE = unittest.skipUnless(HAVE_SOURCE, f"extracted source model not found under {SRC_DIR}")
HAVE_SOURCE_TEXTURE = (SRC_DIR / pbm.SOURCE_TEXTURE).is_file()
NEEDS_SOURCE_TEXTURE = unittest.skipUnless(HAVE_SOURCE_TEXTURE, f"{pbm.SOURCE_TEXTURE} not found under {SRC_DIR}")

# Ascension's known-good DXT5 texture for this model family (SOURCE_TEXTURE, 512 x 512), measured 2026-11-02.
KNOWN_GOOD_512_OFFSETS = (1172, 263316, 328852, 345236, 349332, 350356, 350612, 350676, 350692, 350708)
KNOWN_GOOD_512_SIZES = (262144, 65536, 16384, 4096, 1024, 256, 64, 16, 16, 16)
KNOWN_GOOD_512_FILE_SIZE = 350724


def _src() -> tuple[bytes, bytes]:
    return (SRC_DIR / pbm.SOURCE_MODEL).read_bytes(), (SRC_DIR / pbm.SOURCE_SKIN).read_bytes()


# --- BLP ---

class BlpRoundTripTest(unittest.TestCase):
    """The palette writer (kept for the 91991 diagnostic and --texture-format palette)."""

    def test_header_mips_and_planes(self):
        w = h = 64
        alpha = bytes((x * 4) % 256 for x in range(w * h))
        data = blp_write.encode_blp_palette(w, h, (10, 20, 30), alpha)
        self.assertEqual(data[:4], b"BLP2")
        self.assertEqual(struct.unpack_from("<I", data, 4)[0], 1)
        self.assertEqual(struct.unpack_from("<4B", data, 8), (1, 8, 0, 1))  # palette, alpha 8, alpha enc 0, mips
        self.assertEqual(struct.unpack_from("<II", data, 12), (w, h))
        b = blp_write.read_blp(data)
        self.assertEqual(b["mip_count"], 7)                                  # 64, 32, 16, 8, 4, 2, 1
        self.assertEqual(b["palette0_rgb"], (10, 20, 30))
        for level, mip in enumerate(b["mips"]):
            side = max(1, w >> level)
            self.assertEqual(mip["width"], side)
            self.assertEqual(len(mip["indices"]), side * side)
            self.assertEqual(len(mip["alpha"]), side * side)                 # the 8-bit alpha plane
            self.assertEqual(b["mip_sizes"][level], 2 * side * side)
        self.assertEqual(b["mips"][0]["alpha"], alpha)
        self.assertEqual(set(b["mips"][0]["indices"]), {0})
        self.assertEqual(b["mip_offsets"][0], blp_write.DATA_START)
        self.assertEqual(b["mip_offsets"][1], blp_write.DATA_START + 2 * w * h)
        self.assertEqual(b["file_size"], blp_write.DATA_START + sum(b["mip_sizes"]))

    def test_mip_chain_averages_alpha(self):
        alpha = bytes([200, 100, 0, 0] * 2 + [0] * 8)                        # 4x4, top-left 2x2 = 200,100,0,0
        b = blp_write.read_blp(blp_write.encode_blp_palette(4, 4, (1, 2, 3), bytes(alpha)))
        self.assertEqual(b["mips"][1]["alpha"][0], (200 + 100 + 200 + 100 + 2) >> 2)
        self.assertEqual(b["mip_count"], 3)

    def test_512_has_ten_levels_and_256_nine(self):
        self.assertEqual(blp_write.mip_count(512, 512), 10)
        self.assertEqual(blp_write.mip_count(256, 256), 9)
        self.assertEqual(blp_write.mip_count(1, 1), 1)

    def test_alpha_length_is_checked(self):
        with self.assertRaises(ValueError):
            blp_write.encode_blp_palette(4, 4, (0, 0, 0), bytes(15))
        with self.assertRaises(ValueError):
            blp_write.encode_blp(4, 4, (0, 0, 0), bytes(15))

    def test_pillow_reads_the_header(self):
        try:
            from PIL import Image
        except ImportError:
            self.skipTest("Pillow not importable")
        for data in (blp_write.encode_blp_palette(32, 32, (255, 0, 0), bytes(32 * 32)),
                     blp_write.encode_blp(32, 32, (255, 0, 0), bytes(32 * 32))):
            with tempfile.TemporaryDirectory() as tmp:
                p = Path(tmp) / "x.blp"
                p.write_bytes(data)
                with Image.open(p) as im:
                    self.assertEqual(im.size, (32, 32))


def _dxt5_block_roundtrip(values: list[int]) -> list[int]:
    block = blp_write.dxt5_alpha_blocks(bytes(values), 4, 4)[0]
    data = block + struct.pack("<HHI", 0, 0, 0)
    return list(blp_write.decode_dxt5(data, 4, 4)[1])


class Dxt5Test(unittest.TestCase):
    """The DXT5 writer (the default since the 2026-11-02 fix) and the decoder the tests read it back with."""

    def test_header_matches_the_known_good_ascension_texture(self):
        disc = pbm.disc_alpha(512, pbm.FILL_ALPHA)
        data = blp_write.encode_blp(512, 512, pbm.COLOR_RGB["red"], disc)
        self.assertEqual(data[:4], b"BLP2")
        self.assertEqual(struct.unpack_from("<I", data, 4)[0], 1)
        self.assertEqual(struct.unpack_from("<4B", data, 8), (2, 8, 7, 1))   # DXT, alpha 8, DXT5, mips
        self.assertEqual(struct.unpack_from("<II", data, 12), (512, 512))
        self.assertEqual(struct.unpack_from("<16I", data, 20), KNOWN_GOOD_512_OFFSETS + (0,) * 6)
        self.assertEqual(struct.unpack_from("<16I", data, 84), KNOWN_GOOD_512_SIZES + (0,) * 6)
        self.assertEqual(data[blp_write.HEADER_SIZE:blp_write.DATA_START], bytes(blp_write.PALETTE_SIZE))
        self.assertEqual(len(data), KNOWN_GOOD_512_FILE_SIZE)

    @NEEDS_SOURCE_TEXTURE
    def test_header_bytes_equal_the_real_file(self):
        good = (SRC_DIR / pbm.SOURCE_TEXTURE).read_bytes()
        ours = blp_write.encode_blp(512, 512, (1, 2, 3), bytes(512 * 512))
        self.assertEqual(ours[:blp_write.DATA_START], good[:blp_write.DATA_START])  # header + palette block
        self.assertEqual(len(ours), len(good))
        b = blp_write.read_blp(good)                                         # the decoder reads the real one
        self.assertEqual(b["mip_count"], 10)
        centre = 256 * 512 + 256
        self.assertEqual(b["mips"][0]["rgb"][centre][1:], (0, 0))           # a red file
        self.assertGreater(b["mips"][0]["rgb"][centre][0], 100)

    def test_256_level_sizes(self):
        b = blp_write.read_blp(blp_write.encode_blp(256, 256, (9, 9, 9), bytes(256 * 256)))
        self.assertEqual(b["mip_count"], 9)
        self.assertEqual(b["mip_sizes"][:9], (65536, 16384, 4096, 1024, 256, 64, 16, 16, 16))
        self.assertEqual(b["mip_offsets"][0], blp_write.DATA_START)
        self.assertEqual(b["file_size"], blp_write.DATA_START + sum(b["mip_sizes"]))

    def test_flat_color_block(self):
        for rgb in (*pbm.COLOR_RGB.values(), pbm.WHITE):
            data = blp_write.encode_blp(8, 8, rgb, bytes([200] * 64))
            b = blp_write.read_blp(data)
            want = blp_write.expand565(blp_write.rgb565(rgb))
            for mip in b["mips"]:
                self.assertEqual(set(mip["rgb"]), {want})
                self.assertEqual(set(mip["alpha"]), {200})
            for level, ofs in enumerate(b["mip_offsets"][:b["mip_count"]]):
                c0, c1, bits = struct.unpack_from("<HHI", data, ofs + 8)
                self.assertEqual((c0, c1, bits), (blp_write.rgb565(rgb), blp_write.rgb565(rgb), 0), level)
            self.assertLessEqual(max(abs(a - w) for a, w in zip(rgb, want)), 4)

    def test_alpha_blocks(self):
        self.assertEqual(_dxt5_block_roundtrip([77] * 16), [77] * 16)                     # all equal
        self.assertEqual(_dxt5_block_roundtrip([0, 255] * 8), [0, 255] * 8)               # the explicit codes
        two = [0] * 8 + [230] * 8
        self.assertEqual(_dxt5_block_roundtrip(two), two)                                  # endpoints exact
        ramp = [i * 17 for i in range(16)]
        got = _dxt5_block_roundtrip(ramp)
        self.assertLessEqual(max(abs(a - b) for a, b in zip(got, ramp)), 19)               # 8 levels over 255
        rim = [0, 0, 90, 90, 0, 230, 230, 90, 0, 0, 90, 90, 255, 0, 90, 90]
        got = _dxt5_block_roundtrip(rim)                                                   # 0, 255 + 2 inner values
        self.assertEqual(got, rim)

    def test_every_marker_plane_round_trips(self):
        for name, plane, size in (("disc", pbm.disc_alpha(pbm.BIG, pbm.FILL_ALPHA), pbm.BIG),
                                  ("timer", pbm.disc_alpha(pbm.BIG, 0, pbm.TIMER_RIM_FRAC), pbm.BIG),
                                  ("dashed", pbm.dashed_alpha(pbm.BIG), pbm.BIG),
                                  ("cone", pbm.cone_alpha(pbm.SMALL, 90), pbm.SMALL),
                                  ("outline cone", pbm.cone_alpha(pbm.SMALL, 90, pbm.OUTLINE_FILL_ALPHA), pbm.SMALL),
                                  ("line", pbm.line_alpha(pbm.SMALL), pbm.SMALL)):
            b = blp_write.read_blp(blp_write.encode_blp(size, size, (1, 2, 3), plane))
            got = b["mips"][0]["alpha"]
            errors = [abs(x - y) for x, y in zip(got, plane)]
            self.assertLessEqual(max(errors), 40, name)                    # worst block: a rim edge
            self.assertLess(sum(errors) / len(errors), 1.0, name)
            self.assertFalse(any(x for x, y in zip(got, plane) if y == 0),
                             f"{name}: a transparent pixel turned visible")
            self.assertTrue(all(x for x, y in zip(got, plane) if y >= 40), f"{name}: a visible pixel vanished")


# --- texture geometry ---

def _alpha_at(plane: bytes, size: int, row: int, col: int) -> int:
    return plane[row * size + col]


class TextureGeometryTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.disc = pbm.disc_alpha(pbm.BIG, pbm.FILL_ALPHA)
        cls.ring = pbm.disc_alpha(pbm.BIG, pbm.OUTLINE_FILL_ALPHA)

    def test_disc_edge_sits_at_the_shape_radius(self):
        size, half, radius = pbm.BIG, pbm.BIG / 2, pbm.shape_radius(pbm.BIG)
        row = size // 2
        edge = max(c for c in range(size) if _alpha_at(self.disc, size, row, c) >= pbm.RIM_ALPHA // 2)
        self.assertLessEqual(abs((edge + 0.5 - half) - radius), 1.0)
        self.assertGreaterEqual(_alpha_at(self.disc, size, row, edge - 2), pbm.RIM_ALPHA - 1)  # the rim
        self.assertEqual(_alpha_at(self.disc, size, row, size // 2 + 100), pbm.FILL_ALPHA)      # the fill
        self.assertEqual(_alpha_at(self.disc, size, 0, 0), 0)                                  # corner outside

    def test_scale_one_is_one_yard_after_the_margin(self):
        """The shape stops MARGIN_FRAC short of the texture edge and the quad grows by the same factor, so the
        hitbox edge still lands at exactly 1 yd per unit of scale (and the line width at 1 yd)."""
        for size in (pbm.BIG, pbm.SMALL):
            self.assertAlmostEqual(pbm.shape_radius(size) / (size / 2) * pbm.QUAD_HALF, 1.0, places=9)
        self.assertAlmostEqual(pbm.QUAD_HALF, 8 / 7, places=9)
        self.assertAlmostEqual(2 * pbm.LINE_HALF * (1 - 2 * pbm.MARGIN_FRAC), 1.0, places=9)
        self.assertEqual({abs(v) for xy in pbm.QUAD for v in xy}, {pbm.QUAD_HALF})

    def test_ring_is_the_outline_faint_inside_rim_not(self):
        size = pbm.BIG
        self.assertEqual(_alpha_at(self.ring, size, size // 2, size // 2 + 100), pbm.OUTLINE_FILL_ALPHA)
        self.assertGreaterEqual(max(self.ring), pbm.RIM_ALPHA)
        self.assertLess(pbm.OUTLINE_FILL_ALPHA, pbm.FILL_ALPHA)                  # the outline reads lighter

    def test_timer_ring_is_rim_only(self):
        size, half, radius = pbm.BIG, pbm.BIG / 2, pbm.shape_radius(pbm.BIG)
        plane = pbm.disc_alpha(size, 0, pbm.TIMER_RIM_FRAC)
        row = size // 2
        cols = [c for c in range(size // 2, size) if _alpha_at(plane, size, row, c) >= pbm.RIM_ALPHA // 2]
        self.assertLessEqual(abs(max(cols) + 0.5 - half - radius), 1.0)            # outer edge at the radius
        self.assertAlmostEqual((max(cols) - min(cols) + 1) / radius, pbm.TIMER_RIM_FRAC, delta=1.5 / radius)
        self.assertEqual(_alpha_at(plane, size, row, size // 2 + 100), 0)          # empty inside the band

    def test_donut_inner_ratio(self):
        size, half, radius = pbm.SMALL, pbm.SMALL / 2, pbm.shape_radius(pbm.SMALL)
        for ratio in (pbm.DONUT_SMALL_RATIO, *pbm.DONUT_RATIOS):        # BM-W: the 0.20 step too
            for fill in (pbm.FILL_ALPHA, pbm.OUTLINE_FILL_ALPHA):
                plane = pbm.donut_alpha(size, ratio, fill)
                row = size // 2
                cols = [c for c in range(size // 2, size) if _alpha_at(plane, size, row, c) >= fill // 2]
                inner = min(cols) + 0.5 - half                   # first pixel of the ring from the centre
                outer = max(cols) + 0.5 - half
                self.assertAlmostEqual(inner / radius, ratio, delta=1.5 / radius, msg=f"ratio {ratio}")
                self.assertLessEqual(abs(outer - radius), 1.0)
                self.assertEqual(_alpha_at(plane, size, row, size // 2 + 1), 0)   # the hole is empty

    def test_cone_half_angle_and_orientation(self):
        size, half, radius = pbm.SMALL, pbm.SMALL / 2, pbm.shape_radius(pbm.SMALL)
        for angle in pbm.CONE_ANGLES:
            plane = pbm.cone_alpha(size, angle)
            for r in range(size):
                for c in range(size):
                    x, y = r + 0.5 - half, c + 0.5 - half          # x = forward (rows), y = across (columns)
                    dist = math.hypot(x, y)
                    if not 0.5 * radius <= dist <= 0.9 * radius:
                        continue
                    deg = abs(math.degrees(math.atan2(y, x)))
                    inside = _alpha_at(plane, size, r, c) >= pbm.FILL_ALPHA // 2
                    if deg < angle / 2 - 2.0:
                        self.assertTrue(inside, f"cone {angle}: ({x:.1f},{y:.1f}) {deg:.1f} deg should be inside")
                    elif deg > angle / 2 + 2.0:
                        self.assertFalse(inside, f"cone {angle}: ({x:.1f},{y:.1f}) {deg:.1f} deg should be outside")

    def test_cone_apex_is_the_centre_and_it_opens_toward_increasing_rows(self):
        plane = pbm.cone_alpha(pbm.SMALL, 60)
        size = pbm.SMALL
        self.assertGreater(_alpha_at(plane, size, size // 2 + 40, size // 2), 0)    # ahead of the apex
        self.assertEqual(_alpha_at(plane, size, size // 2 - 40, size // 2), 0)      # behind it

    def test_wide_cones_keep_their_slice_clear(self):
        """WP-RF: a 300 / 315 / 330 degree cone: inside over the angle, the slice behind the apex empty."""
        size, half, radius = pbm.SMALL, pbm.SMALL / 2, pbm.shape_radius(pbm.SMALL)
        for angle in pbm.WIDE_CONE_ANGLES:
            plane = pbm.cone_alpha(size, angle)
            for deg in range(0, 180, 5):
                x, y = math.cos(math.radians(deg)) * 0.7 * radius, math.sin(math.radians(deg)) * 0.7 * radius
                r, c = int(x + half), int(y + half)
                inside = _alpha_at(plane, size, r, c) >= pbm.FILL_ALPHA // 2
                if deg < angle / 2 - 3.0:
                    self.assertTrue(inside, f"wide cone {angle}: {deg} deg should be inside")
                elif deg > angle / 2 + 3.0:
                    self.assertFalse(inside, f"wide cone {angle}: {deg} deg should be in the slice")

    def test_arc_band_is_the_annular_sector(self):
        """WP-RF: the band's hole at ratio x radius, its outer edge at the radius, its angle as the cone's, the rest
        empty (the hole: the ground the band has passed; the slice: safe)."""
        size, half, radius = pbm.SMALL, pbm.SMALL / 2, pbm.shape_radius(pbm.SMALL)
        for step in range(54):
            angle, ratio = pbm.arc_band_params(step)
            plane = pbm.arc_band_alpha(size, angle, ratio)
            row = size // 2

            def at(deg: float, frac: float) -> int:
                x = math.cos(math.radians(deg)) * frac * radius
                y = math.sin(math.radians(deg)) * frac * radius
                return _alpha_at(plane, size, int(x + half), int(y + half))

            mid = (1.0 + ratio) / 2.0
            self.assertGreaterEqual(at(0, mid), pbm.ARC_BAND_ALPHA // 2, (angle, ratio))        # in the band
            self.assertEqual(at(0, ratio * 0.5), 0, (angle, ratio))                               # the hole
            self.assertEqual(_alpha_at(plane, size, 0, 0), 0)                                     # past the radius
            if angle < 360:
                self.assertEqual(at(180, mid), 0, (angle, ratio))                                 # the slice
                self.assertGreaterEqual(at(angle / 2 - 6, mid), pbm.ARC_BAND_ALPHA // 2, (angle, ratio))
            cols = [c for c in range(size // 2, size) if _alpha_at(plane, size, row, c) >= pbm.ARC_BAND_ALPHA // 2]
            if angle >= 180:
                # Along +y (90 degrees): every band with angle >= 180 covers it; the hole and the outer edge.
                inner = min(cols) + 0.5 - half
                self.assertAlmostEqual(inner / radius, ratio, delta=1.5 / radius + pbm.RIM_FRAC)
                self.assertLessEqual(abs(max(cols) + 0.5 - half - radius), 1.0)

    def test_line_has_rims_on_the_long_edges_only(self):
        """The body is rows [1/2, LINE_END) = [128, 240) of 256, every row the same; the rest is transparent."""
        size = pbm.SMALL
        margin = int(size * pbm.MARGIN_FRAC)
        end = round(pbm.LINE_END * size)
        self.assertEqual(end, size - margin)
        for fill in (pbm.FILL_ALPHA, pbm.OUTLINE_FILL_ALPHA):
            plane = pbm.line_alpha(size, fill)
            for row in (size // 2, size // 2 + 37, end - 1):
                self.assertGreaterEqual(_alpha_at(plane, size, row, margin), pbm.RIM_ALPHA - 1)
                self.assertGreaterEqual(_alpha_at(plane, size, row, size - 1 - margin), pbm.RIM_ALPHA - 1)
                self.assertEqual(_alpha_at(plane, size, row, margin - 1), 0)         # the margin
                self.assertEqual(_alpha_at(plane, size, row, size - margin), 0)
                self.assertEqual(_alpha_at(plane, size, row, size // 2), fill)
            body = plane[size * (size // 2):size * (size // 2 + 1)]
            self.assertEqual(plane[size * (size // 2):size * end], body * (end - size // 2))   # every body row
            self.assertEqual(set(plane[:size * (size // 2)]), {0})                     # rows v < 1/2: nothing
            self.assertEqual(set(plane[size * end:]), {0})                             # the far margin: nothing

    def test_line_model_is_one_symmetric_quad_with_the_source_uvs(self):
        """Round 4b (the round-3 shape), grown by the line-projection fix: the line model is one quad x in [-k', k'],
        k' = 8/7 k, y in [-LINE_HALF, LINE_HALF], symmetric about its origin (the client centres a model on its
        bounds), in the source vertex order, so it keeps the source quad's UVs: v grows with +X (0 at -k', 1/2 at the
        origin, 1 at k'), u with +Y. With the texture's rows v < 1/2 and v >= LINE_END transparent, the visible line
        is x in [0, k], ahead of the marker (LineVisibleRegionTest). No UVs of its own: M1-FIX-LINE-FILL's two-quad
        model drew only part of each line in game."""
        source_uvs = [(0.0, 0.0), (0.0, 1.0), (1.0, 0.0), (1.0, 1.0)]       # M2PatchTest pins the source's
        self.assertAlmostEqual(pbm.LINE_QUAD_K, 8 / 7, places=12)
        self.assertAlmostEqual(pbm.LINE_END, 15 / 16, places=12)
        for i in range(pbm.LINE_STEPS):
            k, h = pbm.LINE_QUAD_K * pbm.line_aspect(i), pbm.LINE_HALF
            verts = pbm.line_verts(i)
            self.assertEqual(verts, [(-k, -h), (k, -h), (-k, h), (k, h)])
            for (x, y), (u, v) in zip(verts, source_uvs):
                self.assertEqual(v, (x + k) / (2 * k))                            # v follows +X
                self.assertEqual(u, 1.0 if y > 0 else 0.0)                        # u follows +Y
        for d in pbm.build_displays(False):
            self.assertIsNone(d.uvs, d.id)                                       # every display: the source UVs
            if d.shape in ("line", "line_outline"):
                self.assertEqual(d.verts, pbm.line_verts(d.step))
        self.assertFalse(hasattr(pbm, "line_uvs"))
        self.assertFalse(hasattr(pbm, "LINE_BACK_V") or hasattr(pbm, "LINE_FRONT_V"))

    def test_dashed_ring_is_rim_dashes_only(self):
        """The armed mine's ring: the outline rim's radius, width and alpha, cut into DASH_COUNT dashes (one centred
        on +X), nothing inside."""
        size, half, radius = pbm.BIG, pbm.BIG / 2, pbm.shape_radius(pbm.BIG)
        plane = pbm.dashed_alpha(size)
        self.assertTrue(16 <= pbm.DASH_COUNT <= 24)
        rim_r = radius * (1 - pbm.RIM_FRAC / 2)                                   # the band's middle
        samples = 2048
        on = []
        for n in range(samples):
            a = 2 * math.pi * n / samples
            r, c = int(half + rim_r * math.cos(a)), int(half + rim_r * math.sin(a))
            on.append(_alpha_at(plane, size, r, c) >= pbm.RIM_ALPHA // 2)
        runs = sum(1 for n in range(samples) if on[n] and not on[n - 1])
        self.assertEqual(runs, pbm.DASH_COUNT)
        self.assertAlmostEqual(sum(on) / samples, pbm.DASH_DUTY, delta=0.05)
        self.assertTrue(on[0], "a dash is centred on +X")
        self.assertGreaterEqual(max(plane), pbm.RIM_ALPHA - 1)
        self.assertLessEqual(max(plane), pbm.RIM_ALPHA)
        inner = int(radius * (1 - 3 * pbm.RIM_FRAC))
        self.assertEqual({_alpha_at(plane, size, int(half) + d, int(half)) for d in range(inner)}, {0})  # empty inside
        outer = max(c for c in range(size) if _alpha_at(plane, size, size // 2, c) >= pbm.RIM_ALPHA // 2)
        self.assertLessEqual(abs(outer + 0.5 - half - radius), 1.0)                # outer edge at the radius


def _bilinear(mip: dict, u: float, v: float) -> float:
    """The client's bilinear, clamp-to-edge sample of one decoded level's alpha at (u, v)."""
    w, h, a = mip["width"], mip["height"], mip["alpha"]
    x, y = u * w - 0.5, v * h - 0.5
    x0, y0 = math.floor(x), math.floor(y)
    fx, fy = x - x0, y - y0

    def t(c: int, r: int) -> int:
        return a[min(max(r, 0), h - 1) * w + min(max(c, 0), w - 1)]

    return ((1 - fx) * (1 - fy) * t(x0, y0) + fx * (1 - fy) * t(x0 + 1, y0)
            + (1 - fx) * fy * t(x0, y0 + 1) + fx * fy * t(x0 + 1, y0 + 1))


class EdgeTexelTest(unittest.TestCase):
    """Every marker model projects its texture onto the ground (skin batch flag 0x04) with clamp addressing, so a
    visible border texel at any mip is smeared over the ground past the quad: the discs' cardinal lines of the first
    build, the lines' rimless far-end strip before the line-projection fix (M1-LINE-RENDER-FORENSICS.md). The rule:
    every border texel (both edge rows and both edge columns) of every shipped texture is exactly 0 after decoding,
    at every mip level."""

    @classmethod
    def setUpClass(cls):
        cls.displays = pbm.build_displays(False)
        cls.textures = _textures(cls.displays)

    def test_every_shipped_texture_has_clear_borders_at_every_mip(self):
        self.assertEqual(len(self.textures), 98)      # WP-RF: 60 more (wide cones, arc bands); BM-W: 2 (0.20 donut)
        for d in self.displays:
            self.assertEqual(pbm.edge_clearing(d), {"clear_cols": True, "clear_rows": True}, d.id)
        for name, data in sorted(self.textures.items()):
            b = blp_write.read_blp(data)
            self.assertEqual(len(b["mips"]), b["mip_count"], name)
            for level, mip in enumerate(b["mips"]):
                w, h, a = mip["width"], mip["height"], mip["alpha"]
                border = (list(a[:w]) + list(a[(h - 1) * w:]) + [a[y * w] for y in range(h)]
                          + [a[y * w + w - 1] for y in range(h)])
                self.assertEqual(set(border), {0}, f"{name} mip {level}: a border texel is visible")
                if w >= 16:
                    self.assertGreater(max(a), 0, f"{name} mip {level}: the shape vanished")

    def test_every_shipped_texture_has_clear_borders_in_skins_mode_too(self):
        shared = _textures(pbm.build_displays(True))
        self.assertEqual(shared, self.textures)          # the same 36 files whatever the binding


class LineVisibleRegionTest(unittest.TestCase):
    """Map the line models' UVs to world space and sample the shipped line textures there the way the client does
    (bilinear, clamp) at every mip: at every ladder step the visible region is exactly x in [0, k], |y| <= 1/2 (scale
    1: k yd long ahead of the marker, 1 yd wide), up to the half-texel soft edge of the active level, and nothing
    anywhere else on the quad. Before the line-projection fix the quad was x in [-k, k] and the body ran to v = 1."""

    SOURCE_UVS = [(0.0, 0.0), (0.0, 1.0), (1.0, 0.0), (1.0, 1.0)]       # M2PatchTest pins the source's

    @classmethod
    def setUpClass(cls):
        textures = _textures(pbm.build_displays(False))
        cls.mips = {name: blp_write.read_blp(textures[name])["mips"] for name in ("bm_line.blp", "bm_outline_line.blp")}

    def _uv_map(self, verts):
        """The affine (x, y) -> (u, v) map of a quad from its vertices and UVs (checked at the fourth vertex)."""
        (x0, y0), (x1, _), (_, y1) = verts[0], verts[1], verts[2]
        (u0, v0), (_, v1), (u1, _) = self.SOURCE_UVS[0], self.SOURCE_UVS[1], self.SOURCE_UVS[2]

        def uv(x: float, y: float) -> tuple[float, float]:
            return u0 + (y - y0) / (y1 - y0) * (u1 - u0), v0 + (x - x0) / (x1 - x0) * (v1 - v0)

        for (x, y), want in zip(verts, self.SOURCE_UVS):
            got = uv(x, y)
            self.assertAlmostEqual(got[0], want[0], places=9)
            self.assertAlmostEqual(got[1], want[1], places=9)
        return uv

    def test_visible_region_is_exactly_zero_to_k_by_the_width_at_every_step(self):
        for i in range(pbm.LINE_STEPS):
            k = pbm.line_aspect(i)
            verts = pbm.line_verts(i)
            uv = self._uv_map(verts)
            kq, hq = verts[1][0], verts[2][1]                   # the quad's half-length and half-width
            self.assertAlmostEqual(uv(0.0, 0.0)[1], 0.5, places=9)
            self.assertAlmostEqual(uv(k, 0.0)[1], pbm.LINE_END, places=9)                   # the body's end row
            self.assertAlmostEqual(uv(0.0, 0.5)[0], 1 - pbm.MARGIN_FRAC, places=9)          # the rims' outer edge
            for name, mips in self.mips.items():
                for level, mip in enumerate(mips):
                    w, h = mip["width"], mip["height"]
                    tx, ty = kq / h, hq / w                     # half a texel, in model units, along x and y
                    xs = [-kq + 2 * kq * n / 32 for n in range(33)] + [-tx - 1e-6, tx, k - tx, k + tx + 1e-6]
                    ys = [-hq + 2 * hq * n / 16 for n in range(17)] + [0.5 - ty, 0.5 + ty + 1e-6]
                    for x in xs:
                        for y in ys:
                            a = _bilinear(mip, *uv(x, y))
                            where = f"{name} step {i} mip {level} at ({x:.4f}, {y:.4f})"
                            if x < -tx or x > k + tx or abs(y) > 0.5 + ty:
                                self.assertEqual(a, 0.0, f"{where}: drawn outside [0, k] x width")
                            elif w >= 16 and tx <= x <= k - tx and abs(y) <= 0.5 - ty:
                                self.assertGreater(a, 0.0, f"{where}: a hole inside the line")
                    if w >= 16:     # the body reads the same all along the line, at the centre and on the rim
                        for y in (0.0, 0.5 - 3 * ty):
                            vals = {round(_bilinear(mip, *uv(x, y)), 6) for x in (tx, k / 3, k / 2, k - tx)}
                            self.assertEqual(len(vals), 1, f"{name} step {i} mip {level} y {y}")

    def test_the_ends_are_soft_by_half_a_texel_at_mip_zero(self):
        """Mip 0 (256 rows over 2k'): both ends sit on texel edges, so x = 0 and x = k read half the body."""
        for name, mips in self.mips.items():
            mip = mips[0]
            for i in (0, pbm.LINE_UNIT_STEP, pbm.LINE_STEPS - 1):
                k = pbm.line_aspect(i)
                uv = self._uv_map(pbm.line_verts(i))
                body = _bilinear(mip, *uv(k / 2, 0.0))
                self.assertGreater(body, 0)
                for x in (0.0, k):
                    self.assertAlmostEqual(_bilinear(mip, *uv(x, 0.0)), body / 2, delta=1.0, msg=f"{name} {i} {x}")


class MipEdgeFlagsTest(unittest.TestCase):
    def test_mip_edges_without_the_flags_are_kept(self):
        plane = bytes([200] * 64)
        b = blp_write.read_blp(blp_write.encode_blp(8, 8, (1, 2, 3), plane))
        self.assertEqual(set(b["mips"][0]["alpha"]), {200})
        b = blp_write.read_blp(blp_write.encode_blp(8, 8, (1, 2, 3), plane, clear_cols=True))
        a = b["mips"][0]["alpha"]
        self.assertEqual({a[y * 8] for y in range(8)} | {a[y * 8 + 7] for y in range(8)}, {0})
        self.assertEqual(a[8 + 3], 200)


# --- M2 patch ---

def _texture_entry(data: bytes) -> tuple[int, int, int, int]:
    facts = m2_patch.check_source(data, patched=True)
    return struct.unpack_from("<IIII", data, facts["texture"])


def _patched_ranges(data: bytes) -> list[tuple[int, int]]:
    """Every byte range patch_model / patch_skin may change, from the untouched source."""
    facts = m2_patch.check_source(data)
    ranges = [(facts["vertices"] + m2_patch.VERTEX_SIZE * i, facts["vertices"] + m2_patch.VERTEX_SIZE * i + 12)
              for i in range(4)]
    ranges += [(m2_patch.OFS_BBOX, m2_patch.OFS_BBOX + 24), (m2_patch.OFS_SPHERE, m2_patch.OFS_SPHERE + 4)]
    n_anim, o_anim = facts["animations"]
    ranges += [(o_anim + m2_patch.ANIM_SIZE * i + m2_patch.ANIM_BOUNDS,
                o_anim + m2_patch.ANIM_SIZE * i + m2_patch.ANIM_BOUNDS + 28) for i in range(n_anim)]
    ranges.append((facts["render_flags"] + 2, facts["render_flags"] + 4))
    info = m2_patch.inspect(data)
    for count, ofs in info["rgb_track"]["keys"]:
        ranges.append((ofs, ofs + 12 * count))
    for track in (info["alpha_track"], info["transp_track"]):
        for count, ofs in track["keys"]:
            ranges.append((ofs, ofs + 2 * count))
        for count, ofs in track["stamps"]:
            ranges.append((ofs, ofs + 4 * count))
        n = len(track["keys"])
        ranges += [(track["ts_headers"], track["ts_headers"] + 8 * n),
                   (track["key_headers"], track["key_headers"] + 8 * n)]
    ranges.append((facts["texture"], facts["texture"] + m2_patch.TEXTURE_SIZE))
    ranges.append((facts["name_ofs"], facts["name_ofs"] + facts["name_len"]))
    return ranges


def _two_quads(k: float) -> tuple[list[tuple[float, float]], list[tuple[float, float]]]:
    """m2_patch's eight-vertex input (M1-FIX-LINE-FILL's line model, no display uses it since round 4b): a back
    quad x in [-k, 0] and a front quad x in [0, k], each in the source vertex order, with v ranges of their own."""
    h = pbm.LINE_HALF
    verts = [(-k, -h), (0.0, -h), (-k, h), (0.0, h), (0.0, -h), (k, -h), (0.0, h), (k, h)]
    uvs = []
    for v0, v1 in ((0.0, 0.25), (0.625, 0.875)):
        uvs += [(0.0, v0), (0.0, v1), (1.0, v0), (1.0, v1)]
    return verts, uvs


def _diff_offsets(a: bytes, b: bytes) -> list[int]:
    assert len(a) == len(b)
    return [i for i in range(len(a)) if a[i] != b[i]]


@NEEDS_SOURCE
class M2PatchTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.model, cls.skin = _src()

    def test_source_matches_what_the_handoff_measured(self):
        verts = m2_patch.vertex_positions(self.model)
        self.assertEqual(len(verts), 4)
        for x, y, z in verts:
            self.assertAlmostEqual(abs(x), 4.0846, places=3)
            self.assertAlmostEqual(abs(y), 4.0846, places=3)
            self.assertAlmostEqual(z, 0.2778, places=3)
        self.assertEqual(m2_patch.vertex_uvs(self.model), [(0.0, 0.0), (0.0, 1.0), (1.0, 0.0), (1.0, 1.0)])
        facts = m2_patch.check_source(self.model)
        self.assertEqual(struct.unpack_from("<HH", self.model, facts["render_flags"]), (0x15, 4))
        self.assertEqual(_texture_entry(self.model)[0], 0)

    def test_unit_quad_extents_bounds_blend_and_texture_type(self):
        out = m2_patch.patch_model(self.model, pbm.QUAD, skins=True)
        facts = m2_patch.check_source(out, patched=True)
        q = struct.unpack("<f", struct.pack("<f", pbm.QUAD_HALF))[0]        # 8/7 as the file's float32
        self.assertEqual(m2_patch.vertex_positions(out), [(-q, -q, 0.0), (q, -q, 0.0), (-q, q, 0.0), (q, q, 0.0)])
        self.assertEqual(struct.unpack_from("<6f", out, m2_patch.OFS_BBOX), (-q, -q, 0.0, q, q, 0.0))
        self.assertAlmostEqual(struct.unpack_from("<f", out, m2_patch.OFS_SPHERE)[0], math.sqrt(2) * q, places=5)
        n_anim, o_anim = facts["animations"]
        for i in range(n_anim):
            bounds = struct.unpack_from("<7f", out, o_anim + 64 * i + 32)
            self.assertEqual(bounds[:6], (-q, -q, 0.0, q, q, 0.0))
            self.assertAlmostEqual(bounds[6], math.sqrt(2) * q, places=5)
        flags, blend = struct.unpack_from("<HH", out, facts["render_flags"])
        self.assertEqual((flags, blend), (0x15, 2))                  # unlit | two-sided | no depth write, alpha
        self.assertEqual(_texture_entry(out), (11, 0, 0, 0))         # creature skin 1, empty name
        self.assertEqual(m2_patch.vertex_uvs(out), m2_patch.vertex_uvs(self.model))

    def test_texture_addressing_is_clamp(self):
        """M2 texture flags 0x1 / 0x2 are wrap X / wrap Y; the markers keep the source's 0 (clamp both), so no
        texel of the opposite edge is ever blended in at an edge."""
        self.assertEqual(_texture_entry(self.model)[1], 0)
        out = m2_patch.patch_model(self.model, pbm.QUAD, skins=False, texture_path="spells\\bm_disc_red.blp")
        self.assertEqual(_texture_entry(out)[1], 0)

    def test_skin_texture_gets_a_replaceable_lookup_entry(self):
        """The first build's green boxes: type 11 with the source's lookup [0] has no slot for skin 1."""
        self.assertEqual(m2_patch.replaceable_lookup(self.model), [0])
        out = m2_patch.patch_model(self.model, pbm.QUAD, skins=True)
        lookup = m2_patch.replaceable_lookup(out)
        self.assertEqual(len(lookup), 12)
        self.assertEqual(lookup[m2_patch.TEXTURE_TYPE_SKIN1], 0)
        self.assertEqual(set(lookup[:11]), {-1})
        self.assertEqual(len(out) % 16, 0)
        broken = m2_patch.patch_model(self.model, pbm.QUAD, skins=True, skin_lookup=False)
        self.assertEqual(m2_patch.replaceable_lookup(broken), [0])   # diagnostic 91995 only
        plain = m2_patch.patch_model(self.model, pbm.QUAD, skins=False, texture_path="spells\\bm_disc_red.blp")
        self.assertEqual(m2_patch.replaceable_lookup(plain), [0])    # type 0 needs none

    def test_color_is_the_tint_and_transparency_is_opaque(self):
        before = m2_patch.inspect(self.model)
        self.assertTrue(any(v != 0x7FFF for vals in before["alpha"] + before["transparency"] for v in vals),
                        "the source is not opaque, which is why it is patched")
        self.assertEqual(before["rgb"], [(1.0, 1.0, 1.0)])                   # one RGB key, white, Stand only
        self.assertEqual(len(before["rgb_track"]["keys"]), 1)
        for skins in (True, False):
            out = m2_patch.patch_model(self.model, pbm.QUAD, skins=skins, texture_path="spells\\bm_disc.blp")
            after = m2_patch.inspect(out)
            self.assertTrue(all(rgb == (1.0, 1.0, 1.0) for rgb in after["rgb"]))     # the default tint is white
            blue = pbm.tint_floats(pbm.COLOR_RGB["blue"])
            tinted = m2_patch.inspect(m2_patch.patch_model(self.model, pbm.QUAD, skins=skins,
                                                           texture_path="spells\\bm_disc.blp", rgb=blue))
            self.assertEqual(len(tinted["rgb"]), 1)
            for got, want in zip(tinted["rgb"][0], blue):
                self.assertAlmostEqual(got, want, places=6)
            # static: every animation (Stand, Hold 158, Decay 159) has exactly one opaque key at t = 0, so no
            # sequence fades in, fades out or falls back to a default value
            n_anim = m2_patch.check_source(out, patched=True)["animations"][0]
            self.assertEqual(len(after["alpha"]), n_anim)
            for vals in after["alpha"] + after["transparency"]:
                self.assertEqual(vals, [0x7FFF])
            for track in (after["alpha_track"], after["transp_track"]):
                for count, ofs in track["stamps"]:
                    self.assertEqual(count, 1)
                    self.assertEqual(struct.unpack_from("<I", out, ofs)[0], 0)

    def test_no_bone_animation_scales_or_moves_the_quad(self):
        bones = struct.unpack_from("<II", self.model, 0x2C)
        self.assertEqual(bones[0], 1)
        for track_ofs in (16, 36, 56):                                # translation, rotation, scale
            self.assertEqual(struct.unpack_from("<4xI", self.model, bones[1] + track_ofs)[0], 0)
        self.assertEqual(struct.unpack_from("<I", self.model, 0x60)[0], 0)    # no texture transforms (UV anim)
        self.assertEqual(struct.unpack_from("<I", self.model, 0x128)[0], 0)   # no particle emitters
        self.assertEqual(struct.unpack_from("<I", self.model, 0x120)[0], 0)   # no ribbons
        self.assertEqual(struct.unpack_from("<I", self.model, 0x14)[0], 0)    # no global sequences

    def test_only_the_patched_ranges_differ(self):
        allowed = _patched_ranges(self.model)
        tall = [(-3.0, -0.5), (3.0, -0.5), (-3.0, 0.5), (3.0, 0.5)]
        for verts, skins in ((pbm.QUAD, True), (tall, True), (pbm.QUAD, False)):
            out = m2_patch.patch_model(self.model, verts, skins=skins, texture_path="spells\\bm_disc.blp",
                                       rgb=pbm.tint_floats(pbm.COLOR_RGB["teal"]))
            if skins:   # the appended replaceable lookup, and the header entry that points at it
                self.assertGreater(len(out), len(self.model))
                out = out[:m2_patch.OFS_REPLACEABLE_LOOKUP] + self.model[m2_patch.OFS_REPLACEABLE_LOOKUP:
                                                                         m2_patch.OFS_REPLACEABLE_LOOKUP + 8] \
                    + out[m2_patch.OFS_REPLACEABLE_LOOKUP + 8:len(self.model)]
            self.assertEqual(len(out), len(self.model))
            stray = [i for i in _diff_offsets(self.model, out) if not any(lo <= i < hi for lo, hi in allowed)]
            self.assertEqual(stray, [], f"bytes changed outside the patched ranges: {stray[:8]}")

    def test_two_quad_model_appends_its_vertices_and_keeps_the_rest(self):
        """m2_patch's eight-vertex mode (no display uses it since round 4b; kept and tested): a new vertex array at
        the end of the file, repointed in the header; each record a copy of the source vertex of its corner (bone
        weights, normal) with the new position and UV. Everything before the appended array matches the one-quad
        patch apart from the header's vertex entry and the bounds."""
        allowed = _patched_ranges(self.model) + [(m2_patch.OFS_VERTICES, m2_patch.OFS_VERTICES + 8)]
        verts, uvs = _two_quads(pbm.line_aspect(20))
        out = m2_patch.patch_model(self.model, verts, skins=False, texture_path="spells\\bm_line.blp",
                                   rgb=pbm.tint_floats(pbm.COLOR_RGB["blue"]), uvs=uvs)
        n, ofs = struct.unpack_from("<II", out, m2_patch.OFS_VERTICES)
        self.assertEqual(n, 8)
        self.assertGreaterEqual(ofs, len(self.model))
        self.assertEqual(ofs % 16, 0)
        self.assertEqual(len(out) % 16, 0)
        stray = [i for i in _diff_offsets(self.model, out[:len(self.model)])
                 if not any(lo <= i < hi for lo, hi in allowed)]
        self.assertEqual(stray, [], f"bytes changed outside the patched ranges: {stray[:8]}")
        f32 = [tuple(struct.unpack("<f", struct.pack("<f", c))[0] for c in xy) for xy in verts]
        self.assertEqual([v[:2] for v in m2_patch.vertex_positions(out)], f32)
        self.assertEqual({v[2] for v in m2_patch.vertex_positions(out)}, {0.0})
        self.assertEqual(m2_patch.vertex_uvs(out), uvs)
        src_ofs = m2_patch.check_source(self.model)["vertices"]
        for i in range(8):
            rec = out[ofs + 48 * i:ofs + 48 * i + 48]
            tpl = self.model[src_ofs + 48 * (i % 4):src_ofs + 48 * (i % 4) + 48]
            self.assertEqual(rec[12:32], tpl[12:32], i)                              # bone weights, indices, normal
            self.assertEqual(rec[40:48], tpl[40:48], i)                              # the second UV set
        k = struct.unpack("<f", struct.pack("<f", pbm.line_aspect(20)))[0]
        box = struct.unpack_from("<6f", out, m2_patch.OFS_BBOX)
        self.assertEqual((box[0], box[3]), (-k, k))                                   # symmetric bounds
        self.assertEqual(_texture_entry(out)[0], 0)
        for got, want in zip(m2_patch.inspect(out)["rgb"][0], pbm.tint_floats(pbm.COLOR_RGB["blue"])):
            self.assertAlmostEqual(got, want, places=6)
        with self.assertRaises(m2_patch.M2Error):
            m2_patch.patch_model(self.model, verts[:6], skins=False, texture_path="spells\\bm_line.blp")
        with self.assertRaises(m2_patch.M2Error):
            m2_patch.patch_model(self.model, verts, skins=False, texture_path="spells\\bm_line.blp", uvs=uvs[:4])
        skinned = m2_patch.patch_model(self.model, verts, skins=True, uvs=uvs)      # skins mode: both appends
        self.assertEqual(m2_patch.replaceable_lookup(skinned)[11], 0)
        self.assertEqual(m2_patch.vertex_uvs(skinned), uvs)

    def test_two_quad_skin(self):
        """The eight-vertex skin (no display uses it since round 4b): eight indices and properties, both quads'
        triangles, the submesh over all of them, the source's batch and bone count max."""
        verts, _uvs = _two_quads(pbm.line_aspect(pbm.LINE_STEPS - 1))
        out = m2_patch.patch_skin(self.skin, verts)
        arr, src = m2_patch.skin_arrays(out), m2_patch.skin_arrays(self.skin)
        self.assertEqual(arr["indices"], list(range(8)))
        self.assertEqual(arr["triangles"], [0, 1, 2, 3, 2, 1, 4, 5, 6, 7, 6, 5])
        self.assertEqual(arr["properties"], src["properties"] * 2)
        self.assertEqual(arr["batches"], src["batches"])
        self.assertEqual(out[44:48], self.skin[44:48])
        self.assertEqual(m2_patch.skin_submesh_counts(out), (0, 8, 0, 12))
        mass, centre, radius = m2_patch.skin_submesh_bounds(out)
        self.assertEqual((mass, centre), ((0.0, 0.0, 0.0), (0.0, 0.0, 0.0)))
        self.assertAlmostEqual(radius, math.hypot(64.0, pbm.LINE_HALF), places=3)
        so = m2_patch.check_skin(self.skin)
        oo = m2_patch.check_skin(out)
        self.assertEqual(out[oo + 12:oo + 20], self.skin[so + 12:so + 20])        # bone fields of the submesh

    def test_line_displays_are_one_quad_models_with_the_source_uvs_and_skin(self):
        """Round 4b: every line display's model (fill and outline, every step) has the source's four vertices at
        line_verts, the source quad's UVs and second UV set, symmetric bounds, and the source's one-quad skin with
        only the submesh bounds moved."""
        displays = [d for d in pbm.build_displays(False) if d.shape in ("line", "line_outline") and d.color == "red"]
        self.assertEqual(len(displays), 2 * pbm.LINE_STEPS)
        files = pbm.build_models(displays, self.model, self.skin)
        src_uvs = m2_patch.vertex_uvs(self.model)
        src_ofs = m2_patch.check_source(self.model)["vertices"]
        for d in displays:
            out = files[f"{d.model}.m2"]
            self.assertEqual(struct.unpack_from("<II", out, m2_patch.OFS_VERTICES), (4, src_ofs), d.id)
            f32 = [tuple(struct.unpack("<f", struct.pack("<f", c))[0] for c in xy) for xy in d.verts]
            self.assertEqual([v[:2] for v in m2_patch.vertex_positions(out)], f32, d.id)
            self.assertEqual(m2_patch.vertex_uvs(out), src_uvs, d.id)
            for i in range(4):
                self.assertEqual(out[src_ofs + 48 * i + 40:src_ofs + 48 * i + 48],
                                 self.model[src_ofs + 48 * i + 40:src_ofs + 48 * i + 48])        # second UV set
            k = f32[1][0]
            box = struct.unpack_from("<6f", out, m2_patch.OFS_BBOX)
            self.assertEqual((box[0], box[3]), (-k, k), d.id)
            skin = files[f"{d.model}00.skin"]
            self.assertEqual(len(skin), len(self.skin), d.id)
            self.assertEqual(m2_patch.skin_submesh_counts(skin), m2_patch.skin_submesh_counts(self.skin))
            self.assertEqual(m2_patch.skin_arrays(skin)["indices"], [0, 1, 2, 3])

    def test_line_ladder(self):
        self.assertEqual(pbm.LINE_STEPS, 57)
        self.assertAlmostEqual(pbm.line_aspect(0), 0.25)
        self.assertAlmostEqual(pbm.line_aspect(4), 0.5)
        self.assertAlmostEqual(pbm.line_aspect(pbm.LINE_UNIT_STEP), 1.0)
        self.assertAlmostEqual(pbm.line_aspect(16), 2.0)
        self.assertAlmostEqual(pbm.line_aspect(32), 8.0)
        self.assertAlmostEqual(pbm.line_aspect(pbm.LINE_STEPS - 1), 64.0)
        for i in range(1, pbm.LINE_STEPS):
            self.assertGreater(pbm.line_aspect(i), pbm.line_aspect(i - 1))
            limit = 2 ** 0.25 if i <= pbm.LINE_UNIT_STEP else 2 ** 0.125
            self.assertLessEqual(pbm.line_aspect(i) / pbm.line_aspect(i - 1), limit + 1e-9)

    def test_hard_coded_texture_path_without_skins(self):
        out = m2_patch.patch_model(self.model, pbm.QUAD, skins=False, texture_path="spells\\bm_cone_090_red.blp")
        ttype, _flags, length, ofs = _texture_entry(out)
        self.assertEqual(ttype, 0)
        self.assertEqual(out[ofs:ofs + length], b"spells\\bm_cone_090_red.blp\0")   # length counts the NUL only
        with self.assertRaises(m2_patch.M2Error):
            m2_patch.patch_model(self.model, pbm.QUAD, skins=False, texture_path="spells\\" + "x" * 80 + ".blp")
        for bad in ((1.5, 0.0, 0.0), (-0.1, 0.0, 0.0), (1.0, 1.0)):
            with self.assertRaises(m2_patch.M2Error):
                m2_patch.patch_model(self.model, pbm.QUAD, skins=False, texture_path="spells\\bm_disc.blp", rgb=bad)

    def test_skin_only_changes_the_submesh_bounds(self):
        h = pbm.LINE_HALF
        out = m2_patch.patch_skin(self.skin, [(0.0, -h), (8.0, -h), (0.0, h), (8.0, h)])     # x in [0, 8]
        ofs = m2_patch.check_skin(self.skin)
        stray = [i for i in _diff_offsets(self.skin, out)
                 if not ofs + m2_patch.SUBMESH_CENTRES <= i < ofs + m2_patch.SUBMESH_CENTRES + 28]
        self.assertEqual(stray, [])
        mass, centre, radius = m2_patch.skin_submesh_bounds(out)
        self.assertEqual((mass, centre), ((4.0, 0.0, 0.0), (4.0, 0.0, 0.0)))
        self.assertAlmostEqual(radius, math.hypot(4.0, pbm.LINE_HALF), places=5)
        mass, centre, _radius = m2_patch.skin_submesh_bounds(m2_patch.patch_skin(self.skin, pbm.QUAD))
        self.assertEqual((mass, centre), ((0.0, 0.0, 0.0), (0.0, 0.0, 0.0)))

    def test_untrusted_input_is_rejected_not_crashed_on(self):
        for bad in (b"", b"MD20", self.model[:100], b"XXXX" + self.model[4:], self.model[:4] + b"\x01\x00\x00\x00"
                    + self.model[8:]):
            with self.assertRaises(m2_patch.M2Error):
                m2_patch.check_source(bad)
        with self.assertRaises(m2_patch.M2Error):
            m2_patch.check_skin(self.skin[:40])


# --- id table, rows, files ---

_TEXTURE_CACHE: dict[int, dict[str, bytes]] = {}


def _textures(displays) -> dict[str, bytes]:
    """pbm.build_textures, built once per process (the pure-Python shapes take a few seconds)."""
    if 0 not in _TEXTURE_CACHE:
        _TEXTURE_CACHE[0] = pbm.build_textures(pbm.build_displays(True))
    wanted = {f"{d.texture}.blp" for d in displays}
    return {name: data for name, data in _TEXTURE_CACHE[0].items() if name in wanted}

def _expected_ids() -> dict[int, tuple[str, int, str]]:
    """{display id: (shape, step, color)} written out independently (the line-fill layout: one block of 100 ids per
    color from 91000 with disc, ring, timer ring, donut F/O, cone F/O and the dashed ring; the line ladders in one
    block of 100 per color from 92000 (F) and 93000 (O))."""
    exp = {}
    colors = ["red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black"]
    for c, color in enumerate(colors):
        base = 91000 + 100 * c
        exp[base + 0] = ("disc", 0, color)
        exp[base + 1] = ("ring", 0, color)
        exp[base + 2] = ("timer", 0, color)
        for j in range(7):
            exp[base + 3 + j] = ("donut", j, color)
            exp[base + 10 + j] = ("donut_outline", j, color)
        for j in range(8):
            exp[base + 17 + j] = ("cone", j, color)
            exp[base + 25 + j] = ("cone_outline", j, color)
        exp[base + 33] = ("dashed", 0, color)
        for j in range(3):                                  # WP-RF: the wide cones and the arc band
            exp[base + 34 + j] = ("wide_cone", j, color)
            exp[base + 37 + j] = ("wide_cone_outline", j, color)
        for k in range(54):
            exp[base + 40 + k] = ("arc_band", k, color)
        exp[base + 94] = ("donut_small", 0, color)        # T1 world bosses BM-W: the 0.20 donut step
        exp[base + 95] = ("donut_small_outline", 0, color)
        for i in range(57):
            exp[92000 + 100 * c + i] = ("line", i, color)
            exp[93000 + 100 * c + i] = ("line_outline", i, color)
    return exp


class DisplayTableTest(unittest.TestCase):
    def test_id_table_equals_the_layout(self):
        for skins in (True, False):
            got = {d.id: (d.shape, d.step, d.color) for d in pbm.build_displays(skins)}
            self.assertEqual(got, _expected_ids())
        exp = _expected_ids()
        self.assertEqual((min(exp), max(exp), len(exp)), (91000, 93856, 1890))
        self.assertEqual(pbm.DISPLAY_COUNT, 1890)
        for c in range(9):          # each color block is dense: +0 .. +95 at 91000, +0 .. +56 at 92000 and 93000
            for base, n in ((91000, 96), (92000, 57), (93000, 57)):
                self.assertEqual(sorted(i for i in exp if base + 100 * c <= i < base + 100 * (c + 1)),
                                 list(range(base + 100 * c, base + 100 * c + n)))
        self.assertEqual((pbm.FIRST_ID, pbm.QUAD_LAST_ID, pbm.LAST_ID, pbm.BLOCK_LAST_ID),
                         (91000, 91895, 93856, 93999))
        self.assertEqual(pbm.LINE_FIRST_ID, {"line": 92000, "line_outline": 93000})
        self.assertEqual((pbm.OLD_FIRST_ID, pbm.OLD_LAST_ID), (90500, 90699))
        self.assertEqual((pbm.COLOR_STRIDE, pbm.PER_COLOR), (100, 96))

    def test_display_id_is_the_module_formula(self):
        """mod-boss-mechanics BossMechanicsIds.h MarkerDisplay(color, shape, step): the same numbers."""
        self.assertEqual(pbm.SHAPE_OFFSET, {"disc": 0, "ring": 1, "timer": 2, "donut": 3, "donut_outline": 10,
                                            "cone": 17, "cone_outline": 25, "dashed": 33, "wide_cone": 34,
                                            "wide_cone_outline": 37, "arc_band": 40, "donut_small": 94,
                                            "donut_small_outline": 95})
        self.assertEqual(pbm.display_id(0, "disc"), 91000)
        self.assertEqual(pbm.display_id(2, "disc"), 91200)
        self.assertEqual(pbm.display_id(2, "ring"), 91201)
        self.assertEqual(pbm.display_id(1, "donut", 3), 91106)
        self.assertEqual(pbm.display_id(0, "cone", 3), 91020)
        self.assertEqual(pbm.display_id(8, "cone_outline", 7), 91832)
        self.assertEqual(pbm.display_id(0, "dashed"), 91033)
        self.assertEqual(pbm.display_id(8, "dashed"), 91833)
        self.assertEqual(pbm.display_id(3, "line_outline", 8), 93308)
        self.assertEqual(pbm.display_id(4, "line", 0), 92400)
        self.assertEqual(pbm.display_id(0, "line", 56), 92056)
        self.assertEqual(pbm.display_id(8, "line_outline", 56), 93856)
        # WP-RF (BossMechanicsIds.h kWideConeOffset 34, kArcBandOffset 40, ArcBandStep(a, k) = a * 9 + k).
        self.assertEqual(pbm.display_id(0, "wide_cone", 0), 91034)
        self.assertEqual(pbm.display_id(0, "wide_cone_outline", 2), 91039)
        self.assertEqual(pbm.display_id(0, "arc_band", 0), 91040)
        self.assertEqual(pbm.display_id(2, "arc_band", 2 * 9 + 4), 91200 + 40 + 22)
        self.assertEqual(pbm.display_id(8, "arc_band", 53), 91893)
        # T1 world bosses BM-W (BossMechanicsIds.h kDonutSmallOffset 94, kDonutSmallOutlineOffset 95: the module's
        # MarkerDisplay(c, Donut / DonutOutline, kDonutSmallStep = 7)): 18 displays, 91094 / 91095 .. 91894 / 91895.
        small = [pbm.display_id(c, shape) for c in range(9) for shape in ("donut_small", "donut_small_outline")]
        self.assertEqual(small, [91000 + 100 * c + k for c in range(9) for k in (94, 95)])
        self.assertEqual((len(small), small[0], small[-1]), (18, 91094, 91895))
        self.assertEqual(pbm.display_id(3, "donut_small"), 91394)       # Azuregos's purple Arcane Implosion
        for bad in ((9, "disc", 0), (-1, "disc", 0), (0, "ring", 1), (0, "cone", 8), (0, "line", 57), (0, "dashed", 1),
                    (0, "wide_cone", 3), (0, "arc_band", 54), (0, "donut_small", 1), (9, "donut_small_outline", 0)):
            with self.assertRaises(ValueError):
                pbm.display_id(*bad)

    def test_layer_params(self):
        by_id = {d.id: d for d in pbm.build_displays(False)}
        for c in range(len(pbm.COLORS)):
            for j, ratio in enumerate(pbm.DONUT_RATIOS):
                self.assertEqual(by_id[pbm.display_id(c, "donut", j)].param, ratio)
                self.assertEqual(by_id[pbm.display_id(c, "donut_outline", j)].param, ratio)
            for shape, stem in (("donut_small", "bm_donut_20"), ("donut_small_outline", "bm_outline_donut_20")):
                self.assertEqual(by_id[pbm.display_id(c, shape)].param, pbm.DONUT_SMALL_RATIO)
                self.assertEqual(by_id[pbm.display_id(c, shape)].texture, stem)
            for j, angle in enumerate(pbm.CONE_ANGLES):
                self.assertEqual(by_id[pbm.display_id(c, "cone", j)].param, angle)
                self.assertEqual(by_id[pbm.display_id(c, "cone_outline", j)].param, angle)
            for j, angle in enumerate(pbm.WIDE_CONE_ANGLES):
                self.assertEqual(by_id[pbm.display_id(c, "wide_cone", j)].param, angle)
                self.assertEqual(by_id[pbm.display_id(c, "wide_cone_outline", j)].texture, f"bm_outline_cone_{angle}")
            for k in range(54):
                angle, ratio = pbm.arc_band_params(k)
                self.assertEqual(by_id[pbm.display_id(c, "arc_band", k)].texture,
                                 f"bm_arc_{angle:03d}_{round(ratio * 1000):03d}")
            for i in range(pbm.LINE_STEPS):
                fill, outline = by_id[pbm.display_id(c, "line", i)], by_id[pbm.display_id(c, "line_outline", i)]
                self.assertEqual(fill.verts, outline.verts)                                 # same geometry
                self.assertEqual(outline.model, f"bm_outline_line_{i:02d}_{pbm.COLORS[c]}")
                self.assertEqual(fill.model, f"bm_line_{i:02d}_{pbm.COLORS[c]}")

    def test_ladders_and_colors(self):
        self.assertEqual(pbm.DONUT_RATIOS, (0.25, 0.33, 0.40, 0.50, 0.60, 0.67, 0.75))
        self.assertEqual(pbm.DONUT_SMALL_RATIO, 0.20)
        self.assertLess(pbm.DONUT_SMALL_RATIO, pbm.DONUT_RATIOS[0])
        self.assertEqual(pbm.CONE_ANGLES, (30, 45, 60, 90, 120, 150, 180, 270))
        self.assertEqual(pbm.WIDE_CONE_ANGLES, (300, 315, 330))
        self.assertEqual(pbm.ARC_BAND_ANGLES, (180, 270, 300, 315, 330, 360))
        self.assertEqual(pbm.ARC_BAND_RATIOS, (0.5, 0.6, 0.7, 0.75, 0.8, 0.85, 0.875, 0.9, 0.925))
        self.assertEqual(pbm.LINE_STEPS, 57)
        self.assertEqual(pbm.COLORS, ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black"))
        self.assertEqual(pbm.COLOR_RGB, {
            "red": (230, 40, 30), "yellow": (245, 200, 40), "blue": (30, 140, 255), "purple": (185, 90, 250),
            "orange": (255, 130, 20), "green": (80, 225, 60), "teal": (20, 215, 200), "white": (245, 245, 245),
            "black": (0, 0, 0)})
        self.assertEqual(pbm.WHITE, (255, 255, 255))

    def test_ids_sit_in_the_bossmechanics_reservation(self):
        from lib import source  # lazy: needs ruamel, which the system python lacks (Pillow test runs there)
        ids = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
        reservation = (ids.get("reservations") or {}).get("bossmechanics")
        self.assertIsNotNone(reservation, "reservations.bossmechanics is missing from source/ids.yaml (WP-B)")
        for table in ("creaturedisplayinfo", "creaturemodeldata"):
            slice_ = reservation[table]
            self.assertEqual((slice_["start"], slice_["end"]), (pbm.FIRST_ID, pbm.BLOCK_LAST_ID), table)
            self.assertLessEqual(slice_["end"], ids[table]["end"], table)
            # the old slice is free again: no other reservation covers it
            for owner, tables in ids["reservations"].items():
                if table in tables:
                    if owner == "molten_core":
                        # the Molten Core build's visuals took 90500-90519 of the freed slice, and no more (as in
                        # test_id_blocks.py); the cleanup only drops rows there that carry a marker's name
                        self.assertEqual((tables[table]["start"], tables[table]["end"]), (90500, 90519), table)
                        continue
                    self.assertFalse(tables[table]["start"] <= pbm.OLD_LAST_ID
                                     and pbm.OLD_FIRST_ID <= tables[table]["end"], (owner, table))

    def test_diagnostic_displays(self):
        diags = pbm.build_diagnostics()
        self.assertEqual([d.id for d in diags], list(range(91990, 91996)))
        self.assertEqual({d.binding for d in diags}, {"source", "path", "skin", "skin_broken"})
        self.assertTrue(all(pbm.DIAG_FIRST_ID <= d.id <= pbm.DIAG_LAST_ID for d in diags))
        self.assertGreater(pbm.DIAG_FIRST_ID, pbm.QUAD_LAST_ID)
        self.assertLess(pbm.DIAG_LAST_ID, pbm.LINE_FIRST_ID["line"])
        self.assertEqual(len({d.model for d in diags}), len(diags))
        production = {d.model for skins in (True, False) for d in pbm.build_displays(skins)}
        self.assertFalse(production & {d.model for d in diags})
        for d in diags:                                          # every one draws red: in the texture or the tint
            self.assertIn(pbm.COLOR_RGB["red"], (d.tex_rgb, d.tint), d.id)
            self.assertIn(pbm.WHITE, (d.tex_rgb, d.tint), d.id)
        from lib import source  # lazy: needs ruamel
        reservation = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")["reservations"]["bossmechanics"]
        for table in ("creaturedisplayinfo", "creaturemodeldata"):
            self.assertGreaterEqual(reservation[table]["end"], pbm.DIAG_LAST_ID, table)

    @unittest.skipUnless((TOOL_ROOT / "var" / "model-visual-dbc" / "DBFilesClient" / "CreatureModelData.dbc").is_file(),
                         "no working-copy CreatureModelData.dbc")
    def test_dbc_merge_drops_our_stale_rows_only(self):
        from lib import dbcfile, dbcfmt
        displays = pbm.build_displays(False)
        for name, table, row_of, ours, foreign in (
                ("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, pbm.model_row,
                 {"ModelName": "SPELLS\\bm_disc_red.mdx"}, {"ModelName": "Creature\\Other\\Other.mdx"}),
                ("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, pbm.display_row,
                 {"TextureVariation_1": "bm_disc_red"}, {"TextureVariation_1": "OtherSkin"})):
            src = TOOL_ROOT / "var" / "model-visual-dbc" / "DBFilesClient" / name
            with tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / name
                path.write_bytes(src.read_bytes())
                rows = dbcfile.read_dbc(path, table)
                probe = {90499, 90500, 90695, 90699, 91899, 91996, 92999, 93999}
                extra = [dict(rows[0], ID=90695, **ours),            # an old diagnostic of ours: dropped
                         dict(rows[0], ID=90500, **ours),            # the old fill disc: dropped
                         dict(rows[0], ID=90699, **foreign),         # another owner in the freed slice: kept
                         dict(rows[0], ID=90499, **foreign),         # the rogue's slice: never touched
                         dict(rows[0], ID=91899, **foreign),         # a spare id of our block: cleared outright
                         dict(rows[0], ID=91996, **ours),            # round 3's line-direction probe: dropped
                         dict(rows[0], ID=92999, **foreign),         # spare in the line block: cleared outright
                         dict(rows[0], ID=93999, **ours)]
                dbcfile.write_dbc(path, table, [r for r in rows if r["ID"] not in probe] + extra)
                pbm.merge_block(path, table, [row_of(d) for d in displays])
                ids = {r["ID"] for r in dbcfile.read_dbc(path, table)}
                self.assertEqual(ids & probe, {90499, 90699}, name)
                self.assertEqual({i for i in ids if 91000 <= i <= 93999}, set(_expected_ids()), name)
                self.assertFalse({i for i in ids if 90500 <= i <= 90698}, name)
                changed, removed = pbm.merge_block(path, table, [row_of(d) for d in displays])
                self.assertEqual((changed, removed), (0, 0), name)      # idempotent

    def test_rows_use_one_id_for_model_and_display(self):
        for d in pbm.build_displays(True):
            m, row = pbm.model_row(d), pbm.display_row(d)
            self.assertEqual((m["ID"], row["ID"], row["ModelID"]), (d.id, d.id, d.id))
            self.assertEqual(m["ModelScale"], 1.0)
            self.assertEqual(row["CreatureModelScale"], 1.0)
            self.assertEqual(row["CreatureModelAlpha"], 255)
            self.assertEqual(row["TextureVariation_1"], d.texture)
            self.assertTrue(m["ModelName"].startswith("SPELLS\\bm_") and m["ModelName"].endswith(".mdx"))

    def test_every_shape_step_exists_in_every_color_and_shares_one_texture(self):
        by_key: dict[tuple[str, int], list] = {}
        for d in pbm.build_displays(False):
            by_key.setdefault((d.shape, d.step), []).append(d)
            self.assertEqual(d.tex_rgb, pbm.WHITE)
            self.assertEqual(d.tint, pbm.COLOR_RGB[d.color])
            self.assertTrue(d.model.endswith("_" + d.color))
            self.assertFalse(any(d.texture.endswith("_" + c) for c in pbm.COLORS), d.texture)
        self.assertEqual(len(by_key), 96 + 2 * 57)
        for key, group in by_key.items():
            self.assertEqual([d.color for d in group], list(pbm.COLORS), key)
            self.assertEqual(len({d.texture for d in group}), 1, key)

    def test_textures_are_decodable_white_and_the_right_size(self):
        displays = pbm.build_displays(True)
        textures = _textures(displays)
        # disc, ring, timer, dashed + 7 + 7 donuts + 8 + 8 cones + 2 lines; WP-RF: 3 + 3 wide cones + 54 arc bands;
        # BM-W: the 0.20 donut's fill and outline
        self.assertEqual(len(textures), 98)
        white = blp_write.expand565(blp_write.rgb565(pbm.WHITE))
        self.assertEqual(white, (255, 255, 255))
        for d in displays:
            b = blp_write.read_blp(textures[f"{d.texture}.blp"])
            self.assertEqual((b["width"], b["height"]), (d.size, d.size))
            self.assertEqual((b["encoding"], b["alpha_depth"], b["alpha_encoding"]), (2, 8, 7))
            self.assertEqual(b["mips"][0]["rgb0"], white)
            self.assertEqual(d.size, 512 if d.shape in ("disc", "ring", "timer", "dashed") else 256)
            self.assertEqual(b["mip_count"], 10 if d.size == 512 else 9)

    def test_sql_passes_the_codestyle_checks(self):
        script = REPO_ROOT / "apps" / "codestyle" / "codestyle-sql.py"
        text = script.read_text(encoding="utf-8").split("# Collect all files from matching directories")[0]
        ns: dict = {"__name__": "codestyle_sql_under_test"}
        exec(compile(text, str(script), "exec"), ns)
        self.assertIn("BETWEEN 91000 AND 93999;", pbm.build_pending_sql(pbm.build_displays(True)))
        sql = pbm.build_pending_sql(pbm.build_displays(False) + pbm.build_diagnostics())
        self.assertIn("DELETE FROM `creaturemodeldata_dbc` WHERE `ID` BETWEEN 90500 AND 90699 AND `ModelName` LIKE "
                      "'SPELLS_bm\\_%';", sql)
        self.assertIn("DELETE FROM `creaturedisplayinfo_dbc` WHERE `ID` BETWEEN 90500 AND 90699 AND "
                      "`TextureVariation_1` LIKE 'bm\\_%';", sql)
        self.assertIn("DELETE FROM `creaturemodeldata_dbc` WHERE `ID` BETWEEN 91000 AND 93999;", sql)
        self.assertIn("DELETE FROM `creaturedisplayinfo_dbc` WHERE `ID` BETWEEN 91000 AND 93999;", sql)
        self.assertEqual(sql.count("\n(9"), 2 * (1890 + 6))  # every row, both tables
        with tempfile.NamedTemporaryFile("w", suffix=".sql", delete=False, encoding="utf-8") as f:
            f.write(sql)
            path = Path(f.name)
        try:
            buf = io.StringIO()
            with contextlib.redirect_stdout(buf), path.open(encoding="utf-8") as fh:
                for name in ("multiple_blank_lines_check", "trailing_whitespace_check", "sql_check",
                             "insert_delete_safety_check", "semicolon_check", "backtick_check",
                             "non_innodb_engine_check"):
                    ns[name](fh, str(path))
        finally:
            path.unlink()
        failed = {k: v for k, v in ns["results"].items() if v != "Passed"}
        self.assertEqual(failed, {}, buf.getvalue())


@NEEDS_SOURCE
class OutputFilesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.model, cls.skin = _src()

    def _files(self, skins: bool, diagnostics: bool = False):
        displays = pbm.build_displays(skins)
        files = {**pbm.build_models(displays, self.model, self.skin), **_textures(displays)}
        if diagnostics:
            diags = pbm.build_diagnostics()
            files.update(pbm.build_models(diags, self.model, self.skin))
            files.update(pbm.build_textures(diags, "dxt5", (SRC_DIR / pbm.SOURCE_TEXTURE).read_bytes()))
            displays = displays + diags
        return displays, files

    def _check_rows_resolve(self, displays, files):
        with tempfile.TemporaryDirectory() as tmp:
            pbm.write_assets(Path(tmp), files)
            on_disk = {p.name for p in Path(tmp).iterdir()}
        for d in displays:
            model = pbm.model_row(d)["ModelName"].split("\\")[-1].removesuffix(".mdx")
            self.assertIn(f"{model}.m2", on_disk)
            self.assertIn(f"{model}00.skin", on_disk)
            data = files[f"{model}.m2"]
            ttype, _flags, length, ofs = _texture_entry(data)
            if ttype == 0:      # the texture the model itself names
                path = data[ofs:ofs + length].split(b"\0")[0].decode()
                self.assertTrue(path.startswith("spells\\"), path)
                self.assertIn(path.split("\\", 1)[1], on_disk, d.id)
                self.assertEqual(path, f"spells\\{d.texture}.blp", d.id)
            else:               # the texture CreatureDisplayInfo hands the skin slot
                self.assertEqual(ttype, 11)
                self.assertIn(f"{pbm.display_row(d)['TextureVariation_1']}.blp", on_disk)

    def test_every_display_row_has_its_model_skin_and_texture(self):
        for skins in (True, False):
            self._check_rows_resolve(*self._files(skins))

    @NEEDS_SOURCE_TEXTURE
    def test_diagnostic_rows_resolve_and_bind_as_named(self):
        displays, files = self._files(False, diagnostics=True)
        self._check_rows_resolve(displays, files)
        by_id = {d.id: d for d in displays}
        self.assertEqual(files["bm_diag_asc_red.blp"], (SRC_DIR / pbm.SOURCE_TEXTURE).read_bytes())
        self.assertEqual(blp_write.read_blp(files["bm_diag_pal_red.blp"])["encoding"], 1)
        self.assertEqual(blp_write.read_blp(files["bm_disc.blp"])["encoding"], 2)
        src = files["bm_diag_src.m2"]                            # the untouched source apart from its path
        self.assertEqual(m2_patch.vertex_positions(src), m2_patch.vertex_positions(self.model))
        self.assertEqual(files["bm_diag_src00.skin"], self.skin)
        self.assertEqual(m2_patch.replaceable_lookup(files["bm_diag_skin.m2"])[11], 0)
        self.assertEqual(m2_patch.replaceable_lookup(files["bm_diag_oldskin.m2"]), [0])
        self.assertEqual(by_id[91993].texture, "bm_disc")
        self.assertEqual(files["bm_diag_dxt.m2"], files["bm_disc_red.m2"])   # 91993 is exactly 91000
        self.assertEqual(m2_patch.inspect(files["bm_diag_pal.m2"])["rgb"], [(1.0, 1.0, 1.0)])  # red texture, white

    def test_skins_mode_shares_models(self):
        displays, files = self._files(True)
        models = {n for n in files if n.endswith(".m2")}
        self.assertEqual(len(models), 58 * 9)                   # one quad + 57 line lengths, per color
        for name in models:
            self.assertEqual(_texture_entry(files[name])[0], 11, name)
            self.assertEqual(m2_patch.replaceable_lookup(files[name])[11], 0, name)

    def test_no_skins_gives_1890_models_with_hard_coded_paths(self):
        displays, files = self._files(False)
        models = {n for n in files if n.endswith(".m2")}
        self.assertEqual(len(models), 1890)
        self.assertEqual(len({n for n in files if n.endswith(".skin")}), 1890)
        for d in displays:
            data = files[f"{d.model}.m2"]
            ttype, _flags, length, ofs = _texture_entry(data)
            self.assertEqual(ttype, 0)
            self.assertEqual(data[ofs:ofs + length], f"spells\\{d.texture}.blp\0".encode())
            self.assertIn(f"{d.texture}.blp", files)
            for got, want in zip(m2_patch.inspect(data)["rgb"][0], pbm.tint_floats(d.tint)):   # the color
                self.assertAlmostEqual(got, want, places=6)

    def test_rerun_removes_stale_files_of_the_other_mode(self):
        with tempfile.TemporaryDirectory() as tmp:
            keep = Path(tmp) / "other_model.m2"
            keep.write_bytes(b"x")
            _, skin_files = self._files(True)
            pbm.write_assets(Path(tmp), skin_files)
            _, plain_files = self._files(False)
            written, removed = pbm.write_assets(Path(tmp), plain_files)
            self.assertGreater(removed, 0)
            self.assertTrue(keep.exists(), "files without the bm_ prefix are never touched")
            self.assertFalse((Path(tmp) / "bm_quad.m2").exists())


# --- flat displays (91900-91901: circles on a water surface) ---

class FlatDisplayTest(unittest.TestCase):
    def test_ids_are_free_and_match_the_boss_header(self):
        flat = {d.shape: d.id for d in pbm.build_flat()}
        self.assertEqual(flat, {"disc": 91900, "ring": 91901})
        taken = {d.id for d in pbm.build_displays(False) + pbm.build_diagnostics() + pbm.build_probes()}
        self.assertFalse(taken & set(flat.values()))
        header = (REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
                  / "AtalalarionLogic.h").read_text(encoding="utf-8")
        for name, shape in (("AT_FLAT_DISC", "disc"), ("AT_FLAT_RING", "ring")):
            self.assertIn(f"{name} = {flat[shape]};", header)

    @NEEDS_SOURCE
    def test_only_the_projection_bit_differs_from_the_red_original(self):
        model, skin = _src()
        plain = {d.shape: d for d in pbm.build_displays(False) if d.color == "red" and d.shape in ("disc", "ring")}
        for d in pbm.build_flat():
            files = pbm.build_models([d, plain[d.shape]], model, skin)
            own, original = files[f"{d.model}00.skin"], files[f"{plain[d.shape].model}00.skin"]
            self.assertEqual(files[f"{d.model}.m2"], files[f"{plain[d.shape].model}.m2"])
            self.assertEqual(d.texture, plain[d.shape].texture)
            self.assertEqual([(a, b) for a, b in zip(original, own) if a != b], [(0x14, 0x10)])
            self.assertEqual(len(own), len(original))

    def test_the_shipped_sql_is_the_generated_one(self):
        path = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_visuals_flat_markers.sql"
        text = path.read_text(encoding="utf-8")
        self.assertTrue(text.endswith(pbm.build_flat_sql()))
        self.assertIn("BETWEEN 91900 AND 91901;", text)


# --- line-render probes (--probes, 93990-93999; M1-LINE-RENDER-FORENSICS.md) ---

class ProbeTableTest(unittest.TestCase):
    def test_probe_ids_sit_in_the_reservation_clear_of_every_display(self):
        probes = pbm.build_probes()
        self.assertEqual([d.id for d in probes], list(range(pbm.PROBE_FIRST_ID, pbm.PROBE_LAST_ID + 1)))
        self.assertEqual((pbm.PROBE_FIRST_ID, pbm.PROBE_LAST_ID), (93990, 93999))
        self.assertGreater(pbm.PROBE_FIRST_ID, pbm.LAST_ID)
        self.assertLessEqual(pbm.PROBE_LAST_ID, pbm.BLOCK_LAST_ID)
        taken = {d.id for d in pbm.build_displays(False) + pbm.build_diagnostics()}
        self.assertFalse(taken & {d.id for d in probes})
        for d in probes:
            self.assertEqual((d.color, d.tint), ("red", pbm.COLOR_RGB["red"]), d.id)
            self.assertEqual((d.model, d.texture), (f"bm_probe_{d.id}_red", f"bm_probe_{d.id}"), d.id)
            self.assertTrue(pbm._owned(pbm.dbcfmt.CREATUREDISPLAYINFO, {"ID": d.id}), d.id)

    def test_probes_never_reach_the_sql(self):
        displays = pbm.build_displays(False)
        sql = pbm.build_pending_sql(displays + pbm.build_probes())
        self.assertEqual(sql, pbm.build_pending_sql(displays))
        for id_ in range(93990, 94000):
            self.assertNotIn(f"({id_},", sql)

    def test_line_alpha_defaults_are_the_shipped_layout(self):
        size = 64
        a = pbm.line_alpha(size, 50)
        self.assertEqual(a, pbm.line_alpha(size, 50, 0.5, pbm.LINE_END))
        self.assertEqual(a, pbm.line_alpha(size, 50, 0.5, 1.0 - pbm.MARGIN_FRAC))
        self.assertEqual(set(a[:size * size // 2]), {0})
        self.assertEqual(set(a[size * 60:]), {0})
        old = pbm._old_line(size, 50)
        self.assertEqual(old, pbm.line_alpha(size, 50, 0.5, 1.0))
        self.assertEqual(old[size * 32:size * 60], a[size * 32:size * 60])
        self.assertEqual(old[size * 60:], old[size * 59:size * 60] * 4)         # the old body ran to the last row
        full = pbm._old_line(size, 50, 0.0)
        self.assertEqual(full[:size], old[-size:])
        with self.assertRaises(ValueError):
            pbm.line_alpha(size, 50, 0.75, 0.5)

    def test_hard_threshold_levels_are_zero_or_full(self):
        b = blp_write.read_blp(blp_write.encode_blp(64, 64, (255, 255, 255), pbm.line_alpha(64, 255),
                                                    threshold=pbm.PROBE_HARD_THRESHOLD))
        for level, mip in enumerate(b["mips"]):
            w, a = mip["width"], mip["alpha"]
            self.assertLessEqual(set(a), {0, 255}, level)
            self.assertEqual({a[y * w] for y in range(mip["height"])}, {0}, level)


@NEEDS_SOURCE
class ProbeFilesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.model, cls.skin = _src()
        cls.probes = {d.id: d for d in pbm.build_probes()}
        probes = list(cls.probes.values())
        cls.files = {**pbm.build_models(probes, cls.model, cls.skin), **pbm.build_textures(probes)}
        cls.mips = {id_: blp_write.read_blp(cls.files[f"bm_probe_{id_}.blp"])["mips"] for id_ in cls.probes}

    def _row(self, mip: dict, v: float) -> bytes:
        w, h = mip["width"], mip["height"]
        r = min(h - 1, int(v * h))
        return mip["alpha"][r * w:(r + 1) * w]

    def test_every_probe_has_its_own_model_skin_and_texture(self):
        self.assertEqual(len(self.files), 30)
        for id_, d in self.probes.items():
            data = self.files[f"bm_probe_{id_}_red.m2"]
            _type, _flags, length, ofs = _texture_entry(data)
            self.assertEqual(data[ofs:ofs + length - 1].decode(), f"spells\\bm_probe_{id_}.blp")
            self.assertEqual(m2_patch.inspect(data)["rgb"],
                             [tuple(map(_f32, pbm.tint_floats(pbm.COLOR_RGB["red"])))])
            verts, _size, _alpha, _edges, _threshold, flags, z = pbm.PROBES[id_]
            self.assertEqual([p[:2] for p in m2_patch.vertex_positions(data)], [tuple(map(_f32, v)) for v in verts])
            self.assertEqual({p[2] for p in m2_patch.vertex_positions(data)}, {_f32(z)}, id_)
            self.assertEqual(m2_patch.vertex_uvs(data), m2_patch.vertex_uvs(self.model), id_)
            skin = self.files[f"bm_probe_{id_}_red00.skin"]
            want = 0x10 if id_ == 93997 else m2_patch.batch_flags(self.skin)[0]
            self.assertEqual(m2_patch.batch_flags(skin), [want], id_)

    def test_only_93997_drops_the_projection_bit(self):
        self.assertEqual(m2_patch.batch_flags(self.skin), [0x14])
        for id_ in self.probes:
            flags = m2_patch.batch_flags(self.files[f"bm_probe_{id_}_red00.skin"])[0]
            self.assertEqual(bool(flags & m2_patch.BATCH_FLAG_PROJECTED), id_ != 93997, id_)

    def test_copies_of_shipped_textures_are_byte_identical(self):
        shipped = _textures(pbm.build_displays(True))
        self.assertEqual(self.files["bm_probe_93990.blp"], shipped["bm_disc.blp"])
        self.assertEqual(self.files["bm_probe_93999.blp"], shipped["bm_outline_line.blp"])     # the fix ships
        old = blp_write.encode_blp(pbm.SMALL, pbm.SMALL, pbm.WHITE, pbm._old_line(pbm.SMALL), clear_cols=True)
        self.assertNotEqual(old, shipped["bm_outline_line.blp"])
        self.assertEqual(self.files["bm_probe_93992.blp"], old)                # the old outline line texture
        self.assertEqual(self.files["bm_probe_93997.blp"], old)

    def test_full_body_textures_reach_both_ends(self):
        for id_ in (93991, 93993, 93994):
            for level, mip in enumerate(self.mips[id_]):
                if mip["width"] < 4:
                    continue
                w = mip["width"]
                for v in (0.0, 0.5, 1.0):
                    self.assertGreater(self._row(mip, v)[w // 2], 0, (id_, level, v))

    def test_small_and_hard_copies(self):
        self.assertEqual((self.mips[93995][0]["width"], len(self.mips[93995])), (32, 6))
        for level, mip in enumerate(self.mips[93996]):
            self.assertLessEqual(set(mip["alpha"]), {0, 255}, level)
            if mip["width"] >= 4:
                self.assertEqual(self._row(mip, 1.0)[mip["width"] // 2], 255, level)
                self.assertEqual(set(self._row(mip, 0.25)), {0}, level)

    def test_cleared_and_candidate_fix_textures_have_clear_borders(self):
        for id_ in (93998, 93999):
            for level, mip in enumerate(self.mips[id_]):
                w, h, a = mip["width"], mip["height"], mip["alpha"]
                self.assertEqual(set(a[:w]) | set(a[(h - 1) * w:]), {0}, (id_, level))
                self.assertEqual({a[y * w] for y in range(h)} | {a[y * w + w - 1] for y in range(h)}, {0},
                                 (id_, level))
                if w >= 8:
                    self.assertGreater(self._row(mip, 0.75)[w // 2], 0, (id_, level))

    def test_candidate_fix_draws_exactly_k_ahead(self):
        """93999: the quad is x in [-8/7, 8/7] and the body rows are [1/2, 15/16), so the body ends at x = 1 (one
        yard per unit of scale) and starts at x = 0, on texel boundaries at mip 0. It is the shipped line of step 8."""
        k = pbm.LINE_QUAD_K
        self.assertAlmostEqual(k, 8 / 7)
        self.assertEqual(pbm.PROBES[93999][0], pbm.line_verts(pbm.LINE_UNIT_STEP))
        self.assertAlmostEqual((2 * (1 - pbm.MARGIN_FRAC) - 1) * k, 1.0)
        mip = self.mips[93999][0]
        w = mip["width"]
        self.assertGreater(self._row(mip, 239 / 256)[w // 2], 0)
        self.assertEqual(self._row(mip, 240 / 256)[w // 2], 0)
        self.assertEqual(self._row(mip, 127 / 256)[w // 2], 0)
        self.assertGreater(self._row(mip, 128 / 256)[w // 2], 0)

    def test_set_batch_flags_changes_one_byte_and_the_lift_moves_the_bounds(self):
        _n, o_batch = struct.unpack_from("<II", self.skin, 36)
        self.assertEqual(_diff_offsets(self.skin, m2_patch.set_batch_flags(self.skin, 0x10)), [o_batch])
        with self.assertRaises(m2_patch.M2Error):
            m2_patch.set_batch_flags(self.skin, 0x100)
        lifted = self.files["bm_probe_93997_red.m2"]
        bbox = struct.unpack_from("<6f", lifted, m2_patch.OFS_BBOX)
        self.assertEqual((bbox[2], bbox[5]), (_f32(pbm.PROBE_LIFT), _f32(pbm.PROBE_LIFT)))
        flat = self.files["bm_probe_93998_red.m2"]
        self.assertEqual(_diff_offsets(lifted, flat),
                         _diff_offsets(m2_patch.patch_model(self.model, pbm.PROBES[93998][0], skins=False,
                                                            texture_path="spells\\bm_probe_93997.blp",
                                                            z=pbm.PROBE_LIFT,
                                                            rgb=pbm.tint_floats(pbm.COLOR_RGB["red"])), flat))

    def test_probe_rows_resolve(self):
        OutputFilesTest._check_rows_resolve(self, list(self.probes.values()), self.files)


def _f32(x: float) -> float:
    return struct.unpack("<f", struct.pack("<f", x))[0]


# --- resolve spell attributes (source/npcs/boss_mechanics.py; review H1) ---

class ResolveSpellAttributesTest(unittest.TestCase):
    """The built 205001-205007 rows carry the handoff 3.6 attribute set plus SPELL_ATTR1_NO_REFLECTION.

    DefenseType 1 makes every school DmgClass MAGIC, which Spell Reflection would bounce onto the marker; ALWAYS_HIT
    does not stop the reflect roll (Object.cpp, the Spell const* SpellHitResult overload), so 0x80 is required.
    Values per src/server/shared/SharedDefines.h.
    """

    ATTR1_NO_REDIRECTION = 0x00000008
    ATTR1_NO_REFLECTION = 0x00000080
    ATTR1_NO_THREAT = 0x00000400

    @classmethod
    def setUpClass(cls):
        from lib import build, source, spell_tables  # noqa: E402
        from lib.dsl import registry  # noqa: E402
        from lib.reuse import ReuseContext  # noqa: E402

        ids_cfg = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
        reg = registry.load_class_file(
            TOOL_ROOT / "source" / "npcs" / "boss_mechanics.py", ids_cfg=ids_cfg, existing_creature_rows={},
            creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)
        reuse = ReuseContext({}, ids_cfg)
        cls.rows = {int(e["id"]): build.build_spell_row(e, reuse) for e in reg.spells}

    def test_every_resolve_spell_has_the_pinned_set_and_no_reflection(self):
        resolve = [sid for sid in self.rows if 205001 <= sid <= 205007]
        self.assertEqual(sorted(resolve), list(range(205001, 205008)))
        for sid in resolve:
            row = self.rows[sid]
            self.assertEqual(row["Attributes"], 0x00200000, sid)
            self.assertEqual(row["AttributesEx"], self.ATTR1_NO_REDIRECTION | self.ATTR1_NO_REFLECTION
                             | self.ATTR1_NO_THREAT, sid)
            self.assertEqual(row["AttributesEx"], 0x488, sid)
            self.assertEqual(row["AttributesEx2"], 0x20000004, sid)
            self.assertEqual(row["AttributesEx3"], 0x20040200, sid)
            self.assertEqual(row["AttributesEx4"], 0x00000001, sid)
            self.assertEqual(row["DefenseType"], 1, sid)

    def test_weakened_is_ten_percent_per_stack_and_says_so(self):
        row = self.rows[205000]
        # the core adds one to BasePoints when DieSides is 1 (SpellEffectInfo::CalcValue): -11 + 1 = -10 per stack
        self.assertEqual((row["EffectBasePoints_1"], row["EffectDieSides_1"]), (-11, 1))
        self.assertEqual(row["EffectBasePoints_1"] + row["EffectDieSides_1"], -10)
        self.assertEqual(row["CumulativeAura"], 7)
        self.assertEqual(row["AuraDescription_Lang_enUS"], "Damage done reduced by $s1% per stack.")
        self.assertEqual(row["Description_Lang_enUS"],
                         "Damage done reduced by $s1% per stack, stacking up to $u times. Lasts $d.")
        self.assertEqual(row["AuraDescription_Lang_Mask"], 16712190)


if __name__ == "__main__":
    unittest.main()
