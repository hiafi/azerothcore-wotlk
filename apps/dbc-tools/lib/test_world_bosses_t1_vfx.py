"""
T1 world bosses visuals (world bosses build, WP V): patch_world_bosses_vfx_models.py and
source/npcs/world_bosses_t1/_visuals.py.

Covered: every minted id sits inside the `world_bosses_t1` reservation (SpellVisual / Kit / EffectName 90850-90899),
the row builders (the three attunement glows, the violet Implosion cast copy of SV 965, the Siphoned Soul state copy,
the fel rift ground, the Frost Breath slow copy, the visual-only Inferno), no creature display minted (s7 #24 A), the
constants module agreeing with the patch script, none of the WRONG looks wired as a registry look, every int constant
being in a category tuple of its table, the stock ids existing in the working-copy DBCs (when this checkout has one),
the asset list (every file named exists in the Ascension backup where it is readable, every texture the model names is
shipped or stock), and the SQL overlay (SpellVisual only).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_world_bosses_t1_vfx.py
"""

from __future__ import annotations

import importlib.util
import struct
import subprocess
import sys
import tempfile
import unittest
from functools import lru_cache
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_world_bosses_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "world_bosses_t1" / "_visuals.py"

# Picks the research had wrong or empty (handoff s3.10 "WRONG, never wired"): Manastorm SV 10386 draws only for an
# effect-27 dynamic-object spell, so it may be the AZ_MANASTORM constant but never a registry Zone / Kind look.
MINTED_NAMES = ("SV_FROST_GLOW", "SV_FIRE_GLOW", "SV_ARCANE_GLOW", "SV_IMPLOSION_CAST", "SV_SIPHONED_SOUL",
                "SV_FEL_RIFT_GROUND", "SV_FROST_BREATH_SLOW", "SV_INFERNO_VISUAL")
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("SV_", "spellvisual"), ("SHIPPED_", "spellvisual"),
                  ("AZ_", "spellvisual"), ("KZ_", "spellvisual"))
STOCK_TEXTURE_PREFIX = "t_vfx_flare09"


def _visuals():
    spec = importlib.util.spec_from_file_location("world_bosses_t1_visuals_under_test", VISUALS_FILE)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _has_working_copy() -> bool:
    return (patch.DBC_DIR / "SpellVisual.dbc").is_file()


@lru_cache(maxsize=4)
def _backup_listing(archive: str = "patch-N") -> frozenset[str] | None:
    """Lowercase paths inside a read-only Ascension archive, None when it is not readable here."""
    path = patch.ASCENSION_DATA / f"{archive}.MPQ"
    if not path.is_file():
        return None
    try:
        out = subprocess.run(["smpq", "-l", str(path)], capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return None
    names = set()
    for line in out.splitlines():
        parts = line.split()
        if parts:
            names.add(parts[-1].replace("\\", "/").lower())
    return frozenset(names)


NEEDS_DBC = unittest.skipUnless(_has_working_copy(), "no model-visual-dbc working copy in this checkout")


def _model_bytes(model: str) -> bytes | None:
    working = patch.SPELLS_DIR / f"{model}.m2"
    if working.is_file():
        return working.read_bytes()
    if _backup_listing() is None:
        return None
    with tempfile.TemporaryDirectory() as tmp:
        dest = Path(tmp) / "model.m2"
        patch._extract_one("patch-N", f"SPELLS/{model}.m2", dest, Path(tmp))
        return dest.read_bytes()


def _texture_names(data: bytes) -> list[str]:
    count, ofs = struct.unpack_from("<II", data, 0x50)
    names = []
    for i in range(count):
        tex_type, _, name_len, name_ofs = struct.unpack_from("<IIII", data, ofs + 16 * i)
        if tex_type == 0:
            names.append(data[name_ofs:name_ofs + name_len].split(b"\0", 1)[0].decode("ascii"))
    return names


class IdBlockTest(unittest.TestCase):
    def test_the_script_block_is_the_reservation(self):
        reservation = IDS["reservations"]["world_bosses_t1"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 90850, "end": 90899})

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for builder in (patch.build_effect_name_rows, patch.build_kit_rows, patch.build_spellvisual_rows):
            for row in builder():
                self.assertTrue(patch.VISUAL_BLOCK["start"] <= row["ID"] <= patch.VISUAL_BLOCK["end"],
                                (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids_are_the_rows_of_part_2(self):
        self.assertEqual(sorted(r["ID"] for r in patch.build_spellvisual_rows()), list(range(90850, 90858)))
        self.assertEqual(sorted(r["ID"] for r in patch.build_kit_rows()), list(range(90850, 90856)))
        self.assertEqual(sorted(r["ID"] for r in patch.build_effect_name_rows()), [90852, 90853, 90855])

    def test_the_script_mints_no_creature_sound_or_gameobject_rows(self):
        self.assertEqual(sorted(n for n in dir(patch) if n.startswith(("CDI_", "CMD_", "GODI_", "SOUND_"))), [])
        self.assertFalse(hasattr(patch, "build_creature_display_rows"))


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.effects = {r["ID"]: r for r in patch.build_effect_name_rows()}
        self.kits = {r["ID"]: r for r in patch.build_kit_rows()}
        self.visuals = {r["ID"]: r for r in patch.build_spellvisual_rows()}
        self.stock_v = patch._stock("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL, {965, 5940, 675, 4859})
        self.stock_k = {r["ID"]: r for r in patch.dbcfile.read_dbc(patch.DBC_DIR / "SpellVisualKit.dbc",
                                                                   patch.dbcfmt.SPELLVISUALKIT)}

    @staticmethod
    def _slots(row):
        return [k for k in ("PrecastKit", "CastKit", "ImpactKit", "StateKit", "ChannelKit", "InstantAreaKit",
                            "ImpactAreaKit", "PersistentAreaKit", "StateDoneKit", "CasterImpactKit") if row.get(k)]

    def test_the_glows_are_state_kits_on_the_stock_hand_head_and_base_models(self):
        for sv, expected in ((90850, {"LeftHandEffect": 126, "RightHandEffect": 126, "HeadEffect": 54}),
                             (90851, {"LeftHandEffect": 287, "RightHandEffect": 287, "BaseEffect": 715}),
                             (90852, {"LeftHandEffect": 272, "RightHandEffect": 272, "BaseEffect": 90852})):
            with self.subTest(sv=sv):
                row = self.visuals[sv]
                self.assertEqual(self._slots(row), ["StateKit"])
                self.assertEqual(row["StateKit"], sv)
                kit = self.kits[sv]
                for field in ("LeftHandEffect", "RightHandEffect", "HeadEffect", "ChestEffect", "BaseEffect"):
                    self.assertEqual(kit[field], expected.get(field, 0), field)
                # no tint: the Glowy rows carry the color in CharProc 1, these rows do not
                self.assertNotEqual(kit["CharProc_1"], 1)
                self.assertEqual(kit["AnimID"], 0)

    def test_the_arcane_glow_and_the_implosion_use_the_violet_nova_model(self):
        for sv_effect in (90852, 90853):
            row = self.effects[sv_effect]
            self.assertEqual(row["FileName"], "SPELLS\\nova_arcane_pink.mdx")
            self.assertEqual(row["AreaEffectSize"], 0.0)
        self.assertAlmostEqual(self.effects[90852]["Scale"], patch.ARCANE_GLOW_NOVA_SCALE, places=5)
        self.assertAlmostEqual(self.effects[90853]["Scale"], patch.IMPLOSION_NOVA_SCALE, places=5)

    def test_the_implosion_cast_is_the_vacuum_with_the_cast_base_swapped(self):
        stock = dict(self.stock_v[965])
        stock["ID"] = 90853
        stock["CastKit"] = 90853
        self.assertEqual(self.visuals[90853], stock)
        original, kit = self.stock_k[1004], self.kits[90853]
        self.assertEqual((original["BaseEffect"], kit["BaseEffect"]), (734, 90853))
        self.assertEqual({k: v for k, v in kit.items() if k not in ("ID", "BaseEffect")},
                         {k: v for k, v in original.items() if k not in ("ID", "BaseEffect")})

    def test_the_siphoned_soul_is_a_state_only_copy_of_the_soul_funnel_kit(self):
        row = self.visuals[90854]
        self.assertEqual(self._slots(row), ["StateKit"])
        original, kit = self.stock_k[949], self.kits[90854]
        self.assertEqual(kit["CharParamZero_1"], float(0xBA2CBA))
        self.assertEqual({k: v for k, v in kit.items() if k != "ID"}, {k: v for k, v in original.items() if k != "ID"})

    def test_the_fel_rift_ground_is_a_base_state_on_the_fel_flame_circle(self):
        row = self.visuals[90855]
        self.assertEqual(self._slots(row), ["StateKit"])
        kit = self.kits[90855]
        self.assertEqual(kit["BaseEffect"], 90855)
        effect = self.effects[90855]
        self.assertEqual(effect["FileName"].lower(), "spells\\fel_flamecircleeffect.mdx")
        self.assertAlmostEqual(effect["Scale"], patch.FEL_RING_SCALE, places=5)
        self.assertEqual(effect["AreaEffectSize"], 0.0)

    def test_the_frost_breath_slow_is_a_state_only_visual_with_sv_675s_state(self):
        # N2 (R-1 AZ): BM casts the rider once per player the cone hits, so a copy of the breath's SV 5940 would replay
        # its precast, cast and impact kits at every hit player; only the frozen head state may show
        row = self.visuals[90856]
        self.assertEqual(row, patch._state_visual(90856, self.stock_v[675]["StateKit"]))
        self.assertEqual(row["StateKit"], 3531)
        for field in ("PrecastKit", "CastKit", "ImpactKit", "ChannelKit", "StateDoneKit", "InstantAreaKit",
                      "PersistentAreaKit", "MissileModel"):
            if field in row:
                self.assertEqual(row[field], 0, field)
        self.assertNotEqual(self.stock_v[5940]["CastKit"], 0)   # the stock breath does carry a cast kit

    def test_the_visual_only_inferno_drops_the_hand_kits_and_the_stun_swirl(self):
        stock = dict(self.stock_v[4859])
        stock["ID"] = 90857
        for field in ("PrecastKit", "CastKit", "StateKit"):
            self.assertNotEqual(stock[field], 0, field)
            stock[field] = 0
        self.assertEqual(self.visuals[90857], stock)
        self.assertEqual(self._slots(self.visuals[90857]), ["ImpactKit", "InstantAreaKit"])

    def test_every_new_visual_has_only_kits_and_effects_that_exist(self):
        for sv, row in self.visuals.items():
            for field in ("PrecastKit", "CastKit", "ImpactKit", "StateKit", "InstantAreaKit"):
                if row[field]:
                    with self.subTest(sv=sv, field=field):
                        self.assertTrue(row[field] in self.kits or row[field] in self.stock_k)
        for kit in self.kits.values():
            for field in ("BaseEffect", "LeftHandEffect", "RightHandEffect", "HeadEffect", "ChestEffect"):
                if kit[field] >= 90000:
                    self.assertIn(kit[field], self.effects)


class AssetTest(unittest.TestCase):
    def test_the_asset_list_is_one_model_one_skin_four_textures_all_from_patch_n(self):
        names = [Path(p).name for _, p in patch.SPELLS_ASSETS]
        self.assertEqual(names, ["nova_arcane_pink.m2", "nova_arcane_pink00.skin",
                                 "8fx_shockwave_ringsolid_wave_reverse.blp", "starfield_pink_mod2x.blp",
                                 "smoke_puffy_mask_blendadd22.blp", "electric_liquid_purple_a_doublealpha.blp"])
        self.assertTrue(all(a == "patch-N" for a, _ in patch.SPELLS_ASSETS))

    def test_the_two_other_textures_are_stock_or_already_shipped(self):
        self.assertEqual(set(patch.MODEL_TEXTURES) - set(patch.NEW_TEXTURES), {"t_vfx_flare09", "t_vfx_flar_blur_64"})

    @unittest.skipIf(_backup_listing() is None, "Ascension backup not readable here")
    def test_every_spells_file_named_exists_in_patch_n(self):
        listing = _backup_listing()
        missing = [p for _, p in patch.SPELLS_ASSETS if p.lower() not in listing]
        self.assertEqual(missing, [])

    @unittest.skipIf(_backup_listing() is None, "Ascension backup not readable here")
    def test_the_model_names_exactly_the_textures_the_script_lists(self):
        data = _model_bytes(patch.MODEL_NOVA)
        self.assertIsNotNone(data)
        named = [n.lower() for n in _texture_names(data)]
        self.assertEqual(named, [f"spells\\{n}.blp" for n in patch.MODEL_TEXTURES])
        shipped = {f"spells\\{n}.blp" for n in patch.NEW_TEXTURES}
        self.assertEqual(set(named) - shipped,
                         {"spells\\t_vfx_flare09.blp", "spells\\t_vfx_flar_blur_64.blp"})

    @NEEDS_DBC
    def test_the_staged_files_are_in_the_working_copy(self):
        missing = [str(p.name) for p in patch._asset_paths() if not p.is_file()]
        self.assertEqual(missing, [], "run patch_world_bosses_vfx_models.py --extract")


class SqlTest(unittest.TestCase):
    @NEEDS_DBC
    def test_the_pending_sql_covers_the_span_of_spellvisual_only(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 90850 AND 90857;", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "creature", "gameobjectdisplayinfo", "soundentries",
                      "UPDATE"):
            self.assertNotIn(table, sql)
        self.assertEqual(sql.count("\n(9085"), 8)

    @NEEDS_DBC
    def test_no_value_overflows_a_signed_int_column(self):
        sql = patch.build_pending_sql()
        self.assertNotIn("4294967295", sql)
        self.assertIn(", -1,", sql)


class ConstantsTest(unittest.TestCase):
    def setUp(self):
        self.v = _visuals()

    def _int_constants(self):
        return {n: v for n, v in vars(self.v).items() if n.isupper() and type(v) is int and not n.startswith("_")}

    def _table(self, name):
        if name.startswith("SHIPPED_DISC_"):
            return "creature"
        if name in self.v.NOT_SPELL_VISUAL_NAMES:
            return "other"
        for prefix, table in TABLE_PREFIXES:
            if name.startswith(prefix):
                return table
        return "other"

    def test_the_minted_ids_match_the_patch_script(self):
        for name in MINTED_NAMES:
            with self.subTest(name=name):
                self.assertEqual(getattr(self.v, name), getattr(patch, name))
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), set(range(90850, 90858)))
        self.assertTrue(all(patch.VISUAL_BLOCK["start"] <= i <= patch.VISUAL_BLOCK["end"]
                            for i in self.v.MINTED_SPELL_VISUALS))
        self.assertFalse(hasattr(self.v, "MINTED_CREATURE_DISPLAYS"))   # s7 #24 A: no purple wisp row

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})

    def test_the_boss_names_follow_the_rulings(self):
        v = self.v
        # s7 #23 A: the violet nova for the Implosion cast and the Arcane glow; #24 A: the VR top picks
        self.assertEqual((v.AZ_IMPLOSION, v.AZ_IMPLOSION_ALT, v.AZ_GLOW_ARCANE, v.AZ_GLOW_ARCANE_ALT),
                         (90853, 965, 90852, 90804))
        self.assertEqual((v.AZ_GLOW_FROST, v.AZ_GLOW_FROST_ALT, v.AZ_GLOW_FIRE, v.AZ_GLOW_FIRE_ALT), (6589, 90850,
                                                                                                       90851, 6539))
        self.assertEqual((v.AZ_BACKLASH, v.AZ_MANASTORM, v.KZ_IMMOLATION, v.KZ_RIFT, v.KZ_INFERNO),
                         (8808, 10386, 8313, 10491, 4859))
        self.assertEqual((v.KZ_CLOCK, v.KZ_CLOCK_ICON, v.KZ_SIPHONED, v.KZ_BRAND_RING), (8349, 1784, 90854, 90613))
        self.assertEqual((v.DISPLAY_SHADE, v.SHADE_SCALE, v.DEATH_SHADE_SCALE, v.RIFT_SCALE), (1825, 2.0, 1.5, 0.35))
        self.assertEqual((v.AZ_STORM_DISC, v.AZ_DISC_FIRE, v.AZ_DISC_ARCANE), (90831, 90874, 90871))
        self.assertAlmostEqual(v.disc_scale(8.0), 1.667, places=3)
        self.assertAlmostEqual(v.disc_scale(4.8), 1.0)

    def test_marker_colors_by_floor(self):
        v = self.v
        self.assertEqual((v.AZ_CONE_COLOR, v.AZ_NOVA_COLOR, v.AZ_IMPLOSION_COLOR, v.AZ_STORM_COLOR, v.AZ_BOMB_COLOR),
                         ("blue", "red", "purple", "teal", "red"))
        self.assertEqual((v.KZ_MARK_COLOR, v.KZ_BRAND_COLOR, v.KZ_RIFT_COLOR, v.KZ_IMMOLATION_COLOR),
                         ("red", "blue", "orange", "orange"))
        for name in ("KZ_MARK_COLOR", "KZ_BRAND_COLOR", "KZ_RIFT_COLOR", "KZ_IMMOLATION_COLOR"):
            self.assertNotIn(getattr(v, name), v.KZ_FORBIDDEN_COLORS)

    def test_every_minted_visual_has_a_stock_or_shipped_fallback(self):
        v = self.v
        known = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        for name in ("SV_FROST_GLOW_FALLBACK", "SV_FIRE_GLOW_FALLBACK", "SV_ARCANE_GLOW_FALLBACK",
                     "SV_IMPLOSION_CAST_FALLBACK", "SV_SIPHONED_SOUL_FALLBACK", "SV_FEL_RIFT_GROUND_FALLBACK",
                     "SV_FROST_BREATH_SLOW_FALLBACK", "SV_INFERNO_VISUAL_FALLBACK"):
            self.assertIn(getattr(v, name), known, name)

    def test_manastorm_is_never_a_registry_zone_look(self):
        for name, value in self._int_constants().items():
            if value == 10386:
                self.assertEqual(name, "AZ_MANASTORM")
        self.assertNotIn(19483, self._int_constants().values())     # Immolation S 19483 has SpellVisual 0

    def test_every_int_constant_is_in_a_category_tuple_of_its_table(self):
        v = self.v
        known = {
            "spellvisual": set(v.STOCK_SPELL_VISUALS) | set(v.MINTED_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS),
            "creature": set(v.STOCK_CREATURE_DISPLAYS) | set(v.SHIPPED_CREATURE_DISPLAYS),
        }
        for name, value in self._int_constants().items():
            table = self._table(name)
            if table in known:
                with self.subTest(name=name, table=table):
                    self.assertIn(value, known[table])

    def test_each_category_holds_the_right_kind_of_id(self):
        v = self.v
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "SHIPPED_SPELL_VISUALS",
                     "SHIPPED_CREATURE_DISPLAYS", "MINTED_SPELL_VISUALS"):
            ids = getattr(v, name)
            self.assertEqual(len(ids), len(set(ids)), name)
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS"):
            self.assertFalse([i for i in getattr(v, name) if i >= 90000], name)
        self.assertEqual(set(v.SHIPPED_SPELL_VISUALS), {90804, 90613, 90657})
        self.assertEqual(set(v.SHIPPED_CREATURE_DISPLAYS), {90831, 90871, 90874})

    def test_the_shipped_names_are_all_in_the_shipped_tuples(self):
        for name, value in self._int_constants().items():
            if name.startswith("SHIPPED_"):
                shipped = self._table(name)
                self.assertIn(value, self.v.SHIPPED_CREATURE_DISPLAYS if shipped == "creature"
                              else self.v.SHIPPED_SPELL_VISUALS, name)

    def test_the_non_visual_boss_names_are_real_constants(self):
        for name in self.v.NOT_SPELL_VISUAL_NAMES:
            self.assertTrue(hasattr(self.v, name), name)

    def test_both_bosses_have_constants(self):
        names = set(self._int_constants())
        for prefix in ("AZ_", "KZ_"):
            self.assertTrue([n for n in names if n.startswith(prefix)], prefix)
        self.assertTrue({"DISPLAY_AZUREGOS", "DISPLAY_KAZZAK"} <= names)

    def test_the_constants_module_is_skipped_by_the_package_loader(self):
        self.assertTrue(VISUALS_FILE.name.startswith("_"))


class StyleTest(unittest.TestCase):
    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in (Path(patch.__file__), Path(__file__), VISUALS_FILE):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
                self.assertNotIn(chr(0x2014), line, f"{path.name}:{number} em dash")


class StockExistsTest(unittest.TestCase):
    """Against the hand-maintained working copy, when this checkout has one (var/ is gitignored)."""

    @unittest.skipUnless(_has_working_copy(), "no model-visual-dbc working copy in this checkout")
    def test_every_stock_and_shipped_id_exists_and_nothing_collides(self):
        self.assertTrue(patch.check_stock_ids())
        patch.check_no_collisions()


if __name__ == "__main__":
    unittest.main()
