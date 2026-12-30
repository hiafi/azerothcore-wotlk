"""build_patch_f.py (form looks): the Sethrak's own copy - the cut .skin, the moved files and its rows.

Pure functions on synthetic files; no MPQ is read. The real build runs the same checks on the real model and stops on
any of them.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_build_patch_f.py
"""

from __future__ import annotations

import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import build_patch_f as f  # noqa: E402

HEAD = 48
KEEP = frozenset({0, 103})


def make_skin(ids, units):
    """A .skin with a 10 byte stand-in for the vertex/index tables, a submesh per id, a unit per section in units."""
    o_sub = HEAD + 10
    o_unit = o_sub + 48 * len(ids)
    head = struct.pack("<4s11I", b"SKIN", 0, HEAD, 0, HEAD, 0, HEAD, len(ids), o_sub, len(units), o_unit, 53)
    subs = b"".join(struct.pack("<10H", geoset, 0, n * 7, 7, n * 9, 9, 1, 0, 1, 0) + bytes(28)
                    for n, geoset in enumerate(ids))
    return head + bytes(range(10)) + subs + b"".join(
        struct.pack("<BbHHHhHHHHHHH", 16, 0, 0, s, s, -1, n, 0, 1, 0, 0, 0, 0) for n, s in enumerate(units))


def parse(skin):
    n_sub, o_sub, n_unit, o_unit = struct.unpack_from("<4I", skin, 28)
    assert len(skin) == o_unit + 24 * n_unit
    return ([struct.unpack_from("<6H", skin, o_sub + 48 * i) for i in range(n_sub)],
            [struct.unpack_from("<2HhH", skin, o_unit + 24 * i + 4) for i in range(n_unit)])


def make_m2(names):
    """An MD20 with only a texture table: (type, path) pairs."""
    out = bytearray(struct.pack("<4sI", b"MD20", 264) + bytes(80) + bytes(16 * len(names)))
    struct.pack_into("<II", out, 80, len(names), 88)
    for i, (kind, name) in enumerate(names):
        struct.pack_into("<IIII", out, 88 + 16 * i, kind, 0, len(name) + 1, len(out))
        out += name.encode() + b"\0"
    return bytes(out)


class CutSkin(unittest.TestCase):
    def test_keeps_only_the_wanted_geosets_and_makes_them_always_visible(self):
        skin = make_skin([0, 0, 101, 102, 103, 201, 301], [0, 0, 1, 2, 3, 4, 4, 5, 6])
        subs, units = parse(f.cut_skin(skin, KEEP))
        self.assertEqual([s[0] for s in subs], [0, 0, 0])
        self.assertEqual([s[4] for s in subs], [0, 9, 36])  # index starts of the old submeshes 0, 1 and 4
        self.assertEqual([u[:2] for u in units], [(0, 0), (0, 0), (1, 1), (2, 2), (2, 2)])
        self.assertEqual([u[3] for u in units], [0, 1, 2, 5, 6])  # each unit keeps its own material

    def test_vertex_and_index_tables_are_untouched(self):
        skin = make_skin([0, 101, 103], [0, 1, 2])
        self.assertEqual(f.cut_skin(skin, KEEP)[HEAD:HEAD + 10], skin[HEAD:HEAD + 10])

    def test_a_missing_geoset_stops_the_build(self):
        with self.assertRaises(SystemExit):
            f.cut_skin(make_skin([0, 101], [0, 1]), KEEP)


class OwnCopy(unittest.TestCase):
    COPY = f.OwnCopy(model="Creature\\snake_druid\\snake_druid", geosets=KEEP)

    def test_moves_the_model_and_leaves_other_folders_alone(self):
        files = {
            "Creature\\snake_melee\\snake_melee_cat.m2": make_m2([(11, ""), (0, "creature\\Snake_Melee\\Shine.blp"),
                                                                 (0, "particles\\breath24.blp")]),
            "Creature\\snake_melee\\snake_melee_cat00.skin": make_skin([0, 101, 103], [0, 1, 2]),
            "Creature\\snake_melee\\snake_melee_cat0120-00.anim": b"anim",
            "Creature\\snake_melee\\shine.blp": b"blp",
            "Creature\\druidcat2\\x.m2": b"other",
        }
        out = f.make_own_copy(files, "creature\\snake_melee\\snake_melee_cat.mdx", self.COPY)
        self.assertEqual(sorted(out), [
            "Creature\\druidcat2\\x.m2", "Creature\\snake_druid\\shine.blp", "Creature\\snake_druid\\snake_druid.m2",
            "Creature\\snake_druid\\snake_druid00.skin", "Creature\\snake_druid\\snake_druid0120-00.anim"])
        self.assertEqual(f.m2_hardcoded_textures(out["Creature\\snake_druid\\snake_druid.m2"]),
                         ["Creature\\snake_druid\\Shine.blp", "particles\\breath24.blp"])
        self.assertEqual(len(parse(out["Creature\\snake_druid\\snake_druid00.skin"])[0]), 2)

    def test_a_folder_of_another_length_stops_the_build(self):
        with self.assertRaises(SystemExit):
            f.retarget_m2_textures(make_m2([]), "creature\\a\\", "creature\\bb\\")


class Tables(unittest.TestCase):
    def test_ids_are_unique_and_in_range(self):
        for ids in (list(f.MODELS.values()), [ours for ours, _ in f.DISPLAYS]):
            self.assertEqual(len(ids), len(set(ids)))
            self.assertTrue(all(f.ID_RANGE["start"] <= i <= f.ID_RANGE["end"] for i in ids))

    def test_serpent_form(self):
        self.assertIn((90330, 200004), f.DISPLAYS)  # the Serpent Form creature row names display 90330
        copy = f.OWN_COPIES[f.MODELS[402214]]
        self.assertEqual(copy.geosets, KEEP)
        self.assertEqual(copy.display_fields["TextureVariation_1"], "sethrak_green")
        self.assertEqual(copy.display_fields["TextureVariation_2"], "sethrak_melee_brown")


if __name__ == "__main__":
    unittest.main()
