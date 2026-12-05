"""
Zul'Gurub visuals (Zul'Gurub build, WP V): patch_zul_gurub_vfx_models.py and source/npcs/zul_gurub/_visuals.py.

Covered: every minted id sits inside the `zul_gurub` reservation (SpellVisual / Kit / EffectName 90900-90949,
CreatureModelData / CreatureDisplayInfo 90920-90949), the row builders (Liquid Fire 6 yd, the red and purple ghost
auras, the three Marks, the alpha-128 spirit copies, the two tiger skins, Arlokk's clone and troll copies, the Hir'eek
shade, the void disc), the creature_model_info rows (one per minted display, a non-zero radius and reach for every
attackable boss form, Arlokk's troll form 0.43 / 2.1, the rows after the display rows in the SQL), the constants module
agreeing with the patch script and the user rulings (#25 A to #28 A, Df-24 to Df-26), none of the WRONG looks wired as
an id, every int constant being in a category tuple of its table, an owner for every id name (the stage report table),
the stock ids existing in the working-copy DBCs (when this checkout has one), and the asset list (every file named
exists in the Ascension backup where it is readable, every texture the model names is shipped).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_vfx.py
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

import patch_zul_gurub_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "zul_gurub" / "_visuals.py"

# Picks the research had wrong or empty (handoff s3.10 "WRONG, never wired", VISUALS-REPORT flags 1 and 5): none of
# these may be wired as any constant.
WRONG_SPELL_VISUALS = {
    7305: "Thousand Blades S 24649: a thrown wrench (the blades are SV 90376)",
    4251: "GODI of the Liquid Fire patch object GO 180125 (an ember puff; the lasting look is SV 90900)",
    0: "Blaze S 23972 has SpellVisual 0 (no look at all)",
}
MINTED_NAMES = ("SV_LIQUID_FIRE_6", "SV_GHOST_AURA_RED", "SV_GHOST_AURA_PURPLE", "SV_CAT_MARK_RED", "SV_CAT_MARK_BLUE",
                "SV_CAT_MARK_GREEN")
DISPLAY_NAMES = ("DISPLAY_SPIRIT_VENOXIS", "DISPLAY_SPIRIT_THEKAL", "DISPLAY_SPIRIT_LORKHAN", "DISPLAY_SPIRIT_ZATH",
                 "DISPLAY_LORKHAN_TIGER", "DISPLAY_ZATH_TIGER", "DISPLAY_ARLOKK_CLONE", "DISPLAY_VOID_DISC",
                 "DISPLAY_HIREEK_SHADE", "DISPLAY_ARLOKK_TROLL")
# The stock boss-form displays whose model info must be non-zero (VR flag 11, Df-26), the minted displays aside: only
# those no creature outside Zul'Gurub wears (R-INST m3). 14558, 15102 and 28871 are shared and stay stock.
ATTACKABLE_FORM_DISPLAYS = (14792, 15013, 15191, 15226, 15269, 15296)
SHARED_STOCK_DISPLAYS = (14558, 15102, 28871)
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("GODI_", "gameobject"), ("SV_", "spellvisual"),
                  ("SHIPPED_", "spellvisual"), ("JK_", "spellvisual"), ("VX_", "spellvisual"),
                  ("ML_", "spellvisual"), ("TK_", "spellvisual"), ("AR_", "spellvisual"), ("MK_", "spellvisual"),
                  ("GZ_", "spellvisual"), ("EM_", "spellvisual"), ("JD_", "spellvisual"), ("HK_", "spellvisual"))


def _visuals():
    spec = importlib.util.spec_from_file_location("zul_gurub_visuals_under_test", VISUALS_FILE)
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
    def test_the_script_blocks_are_the_reservation(self):
        reservation = IDS["reservations"]["zul_gurub"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturedisplayinfo"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturemodeldata"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 90900, "end": 90949})
        self.assertEqual(patch.DISPLAY_BLOCK, {"start": 90920, "end": 90949})

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for builder in (patch.build_effect_name_rows, patch.build_kit_rows, patch.build_spellvisual_rows):
            for row in builder():
                self.assertTrue(patch.VISUAL_BLOCK["start"] <= row["ID"] <= patch.VISUAL_BLOCK["end"],
                                (builder.__name__, row["ID"]))
        for builder in (patch.build_creature_model_rows, patch.build_creature_display_rows):
            for row in builder():
                self.assertTrue(patch.DISPLAY_BLOCK["start"] <= row["ID"] <= patch.DISPLAY_BLOCK["end"],
                                (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids_are_the_rows_of_part_2(self):
        self.assertEqual(sorted(r["ID"] for r in patch.build_spellvisual_rows()), list(range(90900, 90906)))
        self.assertEqual(sorted(r["ID"] for r in patch.build_kit_rows()), list(range(90900, 90906)))
        self.assertEqual(sorted(r["ID"] for r in patch.build_effect_name_rows()), [90900])
        self.assertEqual(sorted(r["ID"] for r in patch.build_creature_display_rows()), list(range(90920, 90930)))
        self.assertEqual(sorted(r["ID"] for r in patch.build_creature_model_rows()), [90927])

    def test_no_gameobject_display_or_sound_row_is_minted(self):
        self.assertEqual(sorted(n for n in dir(patch) if n.startswith(("GODI_", "SOUND_"))), [])
        reservation = IDS["reservations"]["zul_gurub"]
        self.assertEqual(reservation["gameobjectdisplayinfo"], {"start": 90085, "end": 90094})
        self.assertEqual(reservation["soundentries"], {"start": 90171, "end": 90180})


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.effects = {r["ID"]: r for r in patch.build_effect_name_rows()}
        self.kits = {r["ID"]: r for r in patch.build_kit_rows()}
        self.visuals = {r["ID"]: r for r in patch.build_spellvisual_rows()}
        self.displays = {r["ID"]: r for r in patch.build_creature_display_rows()}
        self.models = {r["ID"]: r for r in patch.build_creature_model_rows()}
        self.stock = {r["ID"]: r for r in patch.dbcfile.read_dbc(patch.DBC_DIR / "CreatureDisplayInfo.dbc",
                                                                 patch.dbcfmt.CREATUREDISPLAYINFO)}

    @staticmethod
    def _slots(row):
        return [k for k in ("PrecastKit", "CastKit", "ImpactKit", "StateKit", "ChannelKit", "InstantAreaKit",
                            "ImpactAreaKit", "PersistentAreaKit", "StateDoneKit", "CasterImpactKit") if row.get(k)]

    def test_liquid_fire_is_a_base_state_on_the_flame_zone_at_six_yards(self):
        effect = self.effects[90900]
        self.assertEqual(effect["FileName"], "SPELLS\\flamezone.mdx")
        self.assertAlmostEqual(effect["Scale"], 1.65, places=2)
        # the Stratholme rungs are 3.7 yd of radius per scale unit: 6 yd is 6 / 3.7
        self.assertAlmostEqual(6 / 3.7, effect["Scale"], delta=0.05)
        self.assertEqual(self.kits[90900]["BaseEffect"], 90900)
        self.assertEqual(self._slots(self.visuals[90900]), ["StateKit"])
        self.assertEqual(self.visuals[90900]["StateKit"], 90900)

    def test_the_ghost_auras_are_base_states_on_the_stock_red_and_purple_ghost_models(self):
        self.assertEqual(self.kits[90901]["BaseEffect"], 3034)
        self.assertEqual(self.kits[90902]["BaseEffect"], 3318)
        for sv in (90901, 90902):
            self.assertEqual(self._slots(self.visuals[sv]), ["StateKit"])
            self.assertEqual(self.visuals[sv]["StateKit"], sv)

    def test_the_three_marks_are_head_states_red_blue_green(self):
        for kit, effect in ((90903, 6519), (90904, 6544), (90905, 6495)):
            self.assertEqual(self.kits[kit]["HeadEffect"], effect)
            self.assertEqual([k for k in ("BaseEffect", "ChestEffect", "LeftHandEffect", "RightHandEffect")
                              if self.kits[kit][k]], [])
            self.assertEqual(self.visuals[kit]["StateKit"], kit)

    def test_the_spirit_copies_are_alpha_128_copies_that_keep_the_base_model_and_extended_display(self):
        for cdi, base in ((90920, 15217), (90921, 15216), (90922, 11219), (90923, 11189), (90928, 15191)):
            with self.subTest(cdi=cdi):
                row, src = self.displays[cdi], self.stock[base]
                self.assertEqual(row["CreatureModelAlpha"], 128)
                for field in ("ModelID", "ExtendedDisplayInfoID", "CreatureModelScale", "TextureVariation_1",
                              "TextureVariation_2", "TextureVariation_3"):
                    self.assertEqual(row[field], src[field], field)
        self.assertEqual(self.displays[90928]["ModelID"], 2171)   # Mobat, the Jeklik bat form

    def test_the_two_hard_mode_tigers_are_tigon_male_with_the_two_new_skins(self):
        lor, zath = self.displays[90924], self.displays[90925]
        self.assertEqual((lor["ModelID"], zath["ModelID"]), (2091, 2091))
        self.assertEqual((lor["TextureVariation_1"], zath["TextureVariation_1"]),
                         ("Sha'keerSkinTan", "CATMANSKIN_BLACK"))
        self.assertAlmostEqual(lor["CreatureModelScale"], 2.3, places=3)
        self.assertAlmostEqual(zath["CreatureModelScale"], 2.0, places=3)
        self.assertEqual((lor["CreatureModelAlpha"], zath["CreatureModelAlpha"]), (255, 255))

    def test_arlokks_clone_is_the_black_tigon_female_at_alpha_128(self):
        clone = self.displays[90926]
        self.assertEqual((clone["ModelID"], clone["TextureVariation_1"], clone["CreatureModelAlpha"]),
                         (2131, "CATMANSKIN_BLACK", 128))
        self.assertAlmostEqual(clone["CreatureModelScale"], 1.5, places=3)

    def test_arlokks_troll_form_is_a_copy_of_15218_with_its_own_id(self):
        troll, src = self.displays[90929], self.stock[15218]
        for field in ("ModelID", "ExtendedDisplayInfoID", "CreatureModelScale", "CreatureModelAlpha"):
            self.assertEqual(troll[field], src[field], field)
        self.assertEqual(troll["CreatureModelAlpha"], 255)

    def test_the_void_disc_is_a_flat_quad_model_with_its_own_model_row(self):
        disc, model = self.displays[90927], self.models[90927]
        self.assertEqual(disc["ModelID"], 90927)
        self.assertEqual(disc["CreatureModelScale"], 1.0)
        self.assertEqual(model["ModelName"], "SPELLS\\target_void_state_projected.mdx")
        self.assertEqual((model["CollisionWidth"], model["CollisionHeight"]), (0, 0))


class AssetTest(unittest.TestCase):
    def test_the_asset_list_is_one_model_one_skin_one_texture_all_from_patch_n(self):
        names = [Path(p).name for _, p in patch.SPELLS_ASSETS]
        self.assertEqual(names, ["target_void_state_projected.m2", "target_void_state_projected00.skin",
                                 "targetarea_voida.blp"])
        self.assertTrue(all(a == "patch-N" for a, _ in patch.SPELLS_ASSETS))

    @unittest.skipIf(_backup_listing() is None, "Ascension backup not readable here")
    def test_every_spells_file_named_exists_in_patch_n(self):
        listing = _backup_listing()
        missing = [p for _, p in patch.SPELLS_ASSETS if p.lower() not in listing]
        self.assertEqual(missing, [])
        for texture in patch.EXISTING_TEXTURES:
            self.assertIn(f"spells/{texture}.blp", listing)

    @unittest.skipIf(_backup_listing() is None, "Ascension backup not readable here")
    def test_the_model_names_exactly_the_textures_the_script_lists(self):
        data = _model_bytes(patch.MODEL_VOID_DISC)
        self.assertIsNotNone(data)
        named = [n.lower() for n in _texture_names(data)]
        self.assertEqual(named, [f"spells\\{n}.blp" for n in patch.MODEL_TEXTURES_VOID])
        shipped = {f"spells\\{Path(p).stem}.blp" for _, p in patch.SPELLS_ASSETS if p.endswith(".blp")}
        self.assertEqual(set(named) - shipped, {f"spells\\{n}.blp" for n in patch.EXISTING_TEXTURES})

    @NEEDS_DBC
    def test_the_texture_already_in_the_working_copy_is_there(self):
        for texture in patch.EXISTING_TEXTURES:
            self.assertTrue((patch.SPELLS_DIR / f"{texture}.blp").is_file(), texture)

    @NEEDS_DBC
    def test_the_staged_files_are_in_the_working_copy(self):
        # the working copy's SPELLS dir, or the worktree's own staging dir var-zg/ (var/ may be a read-only link into
        # the shared checkout); `--extract` fills the first, the deploy checkout runs it
        staged = TOOL_ROOT / "var-zg" / "SPELLS"
        missing = [p.name for p in patch._asset_paths() if not p.is_file() and not (staged / p.name).is_file()]
        self.assertEqual(missing, [], "run patch_zul_gurub_vfx_models.py --extract")


class ModelInfoTest(unittest.TestCase):
    def test_every_minted_display_has_exactly_one_model_info_row(self):
        v = _visuals()
        ids = [row[0] for row in patch.NEW_MODEL_INFO]
        self.assertEqual(sorted(ids), sorted(v.MINTED_CREATURE_DISPLAYS))
        self.assertEqual(len(ids), len(set(ids)))

    def test_every_row_has_a_positive_radius_and_reach(self):
        for display, radius, reach, gender, other in (*patch.NEW_MODEL_INFO, *patch.STOCK_MODEL_INFO):
            with self.subTest(display=display):
                self.assertGreater(radius, 0)
                self.assertGreater(reach, 0)
                self.assertIn(gender, (0, 1, 2))
                self.assertEqual(other, 0)

    def test_every_attackable_stock_form_display_gets_a_row(self):
        self.assertEqual(tuple(sorted(d for d, *_ in patch.STOCK_MODEL_INFO)), ATTACKABLE_FORM_DISPLAYS)
        for display, *_ in patch.STOCK_MODEL_INFO:
            self.assertLess(display, 90000)         # an update of stock rows, never of a minted id

    def test_displays_worn_outside_zul_gurub_are_never_written(self):
        self.assertEqual(tuple(sorted(patch.SHARED_STOCK_DISPLAYS)), SHARED_STOCK_DISPLAYS)
        sql = patch.build_creature_model_info_sql()
        for display in SHARED_STOCK_DISPLAYS:
            self.assertNotIn(display, [d for d, *_ in patch.STOCK_MODEL_INFO])
            self.assertNotIn(f"= {display};", sql)
            self.assertNotIn(f"({display}, ", sql)

    def test_arlokks_troll_form_is_043_by_21_and_the_stock_15218_is_untouched(self):
        rows = {row[0]: row for row in patch.NEW_MODEL_INFO}
        self.assertEqual(rows[90929][1:3], (0.43, 2.1))
        self.assertNotIn(15218, [d for d, *_ in patch.STOCK_MODEL_INFO])

    def test_the_void_disc_is_flat_like_every_object_display(self):
        rows = {row[0]: row for row in patch.NEW_MODEL_INFO}
        self.assertEqual(rows[90927], (90927, 0.5, 0.5, 2, 0))

    def test_the_troll_copies_are_the_trolls(self):
        for cdi in (90920, 90921):
            row = {r[0]: r for r in patch.NEW_MODEL_INFO}[cdi]
            self.assertEqual(row[1:3], (0.4284, 2.1))

    def test_the_constants_module_and_the_patch_script_agree_on_the_form_values(self):
        v = _visuals()
        stock = {row[0]: row[1:3] for row in patch.STOCK_MODEL_INFO}
        self.assertEqual(stock[15191], v.MODEL_INFO_BAT_FORM)
        self.assertEqual(stock[15226], v.MODEL_INFO_SPIDER_FORM)
        self.assertEqual(stock[14792], v.MODEL_INFO_THEKAL_TIGER)
        self.assertEqual(stock[15013], v.MODEL_INFO_PANTHER_FORM)
        self.assertEqual(stock[15269], v.MODEL_INFO_WUSHOOLAY)
        self.assertEqual(stock[15296], v.MODEL_INFO_LASHER_ILLUSION)
        new = {row[0]: row[1:3] for row in patch.NEW_MODEL_INFO}
        self.assertEqual(new[90929], v.MODEL_INFO_TROLL_FORM)
        self.assertEqual(new[90927], v.MODEL_INFO_FLAT)


class SqlTest(unittest.TestCase):
    @NEEDS_DBC
    def test_the_pending_sql_orders_displays_before_their_model_info(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 90900 AND 90905;", sql)
        self.assertIn("DELETE FROM `creaturemodeldata_dbc` WHERE `ID` BETWEEN 90927 AND 90927;", sql)
        self.assertIn("DELETE FROM `creaturedisplayinfo_dbc` WHERE `ID` BETWEEN 90920 AND 90929;", sql)
        self.assertLess(sql.index("INSERT INTO `creaturedisplayinfo_dbc`"),
                        sql.index("INSERT INTO `creature_model_info`"))
        self.assertIn("DELETE FROM `creature_model_info` WHERE `DisplayID` IN (90920, 90921, 90922, 90923, 90924, "
                      "90925, 90926, 90927, 90928, 90929);", sql)
        self.assertNotIn("ON DUPLICATE KEY UPDATE", sql)     # codestyle-sql: plain UPDATEs of the stock rows
        self.assertIn("UPDATE `creature_model_info` SET `BoundingRadius` = 1.5, `CombatReach` = 3.5 WHERE "
                      "`DisplayID` = 15191;", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "gameobjectdisplayinfo", "soundentries"):
            self.assertNotIn(table, sql)

    @NEEDS_DBC
    def test_no_value_overflows_a_signed_int_column_and_quotes_are_escaped(self):
        sql = patch.build_pending_sql()
        self.assertNotIn("4294967295", sql)
        self.assertIn(", -1,", sql)
        self.assertIn("'Sha''keerSkinTan'", sql)

    def test_the_model_info_sql_alone_is_idempotent_text(self):
        sql = patch.build_creature_model_info_sql()
        self.assertEqual(sql.count("(90929, 0.43, 2.1, 1, 0)"), 1)
        self.assertEqual(sql.count("DELETE FROM"), 1)
        for display, radius, reach, *_ in patch.STOCK_MODEL_INFO:
            self.assertEqual(sql.count(f"SET `BoundingRadius` = {radius}, `CombatReach` = {reach} WHERE `DisplayID` = "
                                       f"{display};"), 1)


class ConstantsTest(unittest.TestCase):
    def setUp(self):
        self.v = _visuals()

    def _int_constants(self):
        return {n: v for n, v in vars(self.v).items() if n.isupper() and type(v) is int and not n.startswith("_")}

    def _table(self, name):
        if name.startswith("SHIPPED_") and name.endswith("_DISPLAY"):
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
        for name, patch_name in zip(DISPLAY_NAMES, ("CDI_SPIRIT_VENOXIS", "CDI_SPIRIT_THEKAL", "CDI_SPIRIT_LORKHAN",
                                                    "CDI_SPIRIT_ZATH", "CDI_LORKHAN_TIGER", "CDI_ZATH_TIGER",
                                                    "CDI_ARLOKK_CLONE", "CDI_VOID_DISC", "CDI_HIREEK_SHADE",
                                                    "CDI_ARLOKK_TROLL")):
            with self.subTest(name=name):
                self.assertEqual(getattr(self.v, name), getattr(patch, patch_name))
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), set(range(90900, 90906)))
        self.assertEqual(set(self.v.MINTED_CREATURE_DISPLAYS), set(range(90920, 90930)))
        self.assertEqual(self.v.DISPLAY_VOID_DISC, patch.CMD_VOID_DISC)

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})
        self.assertEqual(set(self.v.MINTED_CREATURE_DISPLAYS), {r["ID"] for r in patch.build_creature_display_rows()})

    def test_the_rulings_25_to_28(self):
        v = self.v
        # #25 A: Spirit of Redemption form 32, display 16031 (B, the Ghost aura S 8326, is only the alternate name)
        self.assertEqual((v.FORM_GHOST, v.DISPLAY_GHOST_FORM, v.FORM_GHOST_ALT_SPELL), (32, 16031, 8326))
        # #26 A: Cocoon CDI 16213 at 0.8 on Vehicle 531 (the Val'kyr seat 532 is the alternate)
        self.assertEqual((v.DISPLAY_COCOON, v.COCOON_SCALE, v.VEHICLE_COCOON, v.VEHICLE_COCOON_ALT),
                         (16213, 0.8, 531, 532))
        self.assertEqual(v.DISPLAY_HAKKAR_COCOON, v.DISPLAY_COCOON)
        # #27 A: Snatch is rooted with a blood chain, no vehicle: the look is SV 7270 and no vehicle constant is the
        # Snatch's own (the seat-441 vehicle 6 is the named fallback only)
        self.assertEqual((v.JK_SNATCH, v.VEHICLE_SNATCH_ALT), (7270, 6))
        self.assertFalse([n for n in vars(v) if n.startswith("JK_") and "VEHICLE" in n])
        # #28 A: the cobra Serpent.mdx at display scale 2 (B, 3, is the alternate)
        self.assertEqual((v.DISPLAY_HETHISS, v.HETHISS_SCALE, v.HETHISS_SCALE_ALT), (14558, 2.0, 3.0))

    def test_df25_and_df26_picks(self):
        v = self.v
        self.assertEqual(v.EM_BLADES, 90376)                       # Thousand Blades is the Fan of Knives
        self.assertEqual(v.JK_LIQUID_FIRE_PATCH, 90900)
        self.assertEqual(v.JK_LIQUID_FIRE_PATCH_FALLBACK, 90508)
        self.assertEqual(v.VX_CLOUD, 90558)                        # the SM cloud
        self.assertEqual((v.DISPLAY_ICE_TOMB, v.ICE_TOMB_SCALE), (30890, 0.35))
        self.assertEqual(v.DISPLAY_POOL_SPOILED, v.DISPLAY_VOID_DISC)
        self.assertEqual(v.DISPLAY_TIGER_SPIRIT, 28871)
        self.assertEqual((v.AR_MARK_RED, v.AR_MARK_BLUE, v.AR_MARK_GREEN), (90903, 90904, 90905))
        # Arlokk's troll form is the minted copy, never the stock 15218 (radius 2 / reach 5)
        self.assertEqual(v.DISPLAY_ARLOKK, 90929)
        self.assertEqual(v.DISPLAY_ARLOKK_TROLL_FALLBACK, 15218)
        self.assertEqual(v.DISPLAY_PANTHER, 15013)

    def test_a_scaled_form_passes_the_total_over_the_rows_own_scale(self):
        v = self.v
        self.assertEqual(v.BETHEKK_OBJECT_SCALE * 2.0, v.BETHEKK_TOTAL_SCALE)       # panther row x2.0
        self.assertEqual(v.AVATAR_OBJECT_SCALE * 2.0, v.AVATAR_TOTAL_SCALE)         # Dryder row x2.0
        self.assertAlmostEqual(v.disc_scale(8.0), 1.667, places=3)
        self.assertAlmostEqual(v.disc_scale(4.8), 1.0)

    def test_marker_colors_by_floor(self):
        v = self.v
        self.assertEqual((v.MARKER_DEFAULT, v.MARKER_GET_IN, v.MARKER_FIRE, v.MARKER_WEB_LANE, v.MARKER_FLOOD,
                          v.MARKER_POISON_RING), ("red", "blue", "orange", "white", "blue", "purple"))
        for name in ("MARKER_DEFAULT", "MARKER_GET_IN", "MARKER_FIRE", "MARKER_WEB_LANE", "MARKER_FLOOD",
                     "MARKER_POISON_RING", "MARKER_CROSS_LANES", "MARKER_CELLS"):
            self.assertIn(getattr(v, name), v.BM_COLORS, name)
            self.assertNotIn(getattr(v, name), v.AVOID_ON_FERN_FLOOR, name)
        self.assertEqual(v.MARKER_SPOILED, "black")                  # the one black, over the violet void disc

    def test_every_minted_visual_has_a_stock_or_shipped_fallback(self):
        v = self.v
        known = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        for name in ("SV_LIQUID_FIRE_6_FALLBACK", "SV_GHOST_AURA_RED_FALLBACK", "SV_GHOST_AURA_PURPLE_FALLBACK",
                     "SV_CAT_MARK_FALLBACK", "SV_VOID_DISC_FALLBACK"):
            self.assertIn(getattr(v, name), known, name)
        stock_displays = set(v.STOCK_CREATURE_DISPLAYS)
        for name in ("DISPLAY_SPIRIT_VENOXIS_FALLBACK", "DISPLAY_SPIRIT_THEKAL_FALLBACK",
                     "DISPLAY_SPIRIT_LORKHAN_FALLBACK", "DISPLAY_SPIRIT_ZATH_FALLBACK",
                     "DISPLAY_LORKHAN_TIGER_FALLBACK", "DISPLAY_ZATH_TIGER_FALLBACK",
                     "DISPLAY_ARLOKK_CLONE_FALLBACK", "DISPLAY_HIREEK_SHADE_FALLBACK",
                     "DISPLAY_ARLOKK_TROLL_FALLBACK"):
            self.assertIn(getattr(v, name), stock_displays, name)

    def test_no_wrong_look_is_wired_as_any_constant(self):
        wired = self._int_constants()
        for value, why in WRONG_SPELL_VISUALS.items():
            holders = [n for n, x in wired.items() if x == value and not n.startswith("SHIPPED_")]
            self.assertEqual(holders, [], f"{value}: {why}")
        for spell in (24649, 23972, 180125):
            self.assertNotIn(spell, wired.values(), spell)

    def test_every_int_constant_is_in_a_category_tuple_of_its_table(self):
        v = self.v
        known = {
            "spellvisual": set(v.STOCK_SPELL_VISUALS) | set(v.MINTED_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS),
            "creature": (set(v.STOCK_CREATURE_DISPLAYS) | set(v.SHIPPED_CREATURE_DISPLAYS)
                         | set(v.MINTED_CREATURE_DISPLAYS)),
            "gameobject": set(v.STOCK_GAMEOBJECT_DISPLAYS),
        }
        for name, value in self._int_constants().items():
            table = self._table(name)
            if table in known:
                with self.subTest(name=name, table=table):
                    self.assertIn(value, known[table])

    def test_each_category_holds_the_right_kind_of_id(self):
        v = self.v
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "SHIPPED_SPELL_VISUALS",
                     "SHIPPED_CREATURE_DISPLAYS", "MINTED_SPELL_VISUALS", "MINTED_CREATURE_DISPLAYS"):
            ids = getattr(v, name)
            self.assertEqual(len(ids), len(set(ids)), name)
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "STOCK_GAMEOBJECT_DISPLAYS"):
            self.assertFalse([i for i in getattr(v, name) if i >= 90000], name)
        self.assertFalse(set(v.MINTED_SPELL_VISUALS) & set(v.SHIPPED_SPELL_VISUALS))

    def test_the_shipped_names_are_all_in_the_shipped_tuples(self):
        for name, value in self._int_constants().items():
            if name.startswith("SHIPPED_"):
                shipped = self._table(name)
                self.assertIn(value, self.v.SHIPPED_CREATURE_DISPLAYS if shipped == "creature"
                              else self.v.SHIPPED_SPELL_VISUALS, name)

    def test_every_id_name_has_an_owner_boss_and_every_boss_has_constants(self):
        v = self.v
        owned = set()
        for name in self._int_constants():
            if name.startswith(("DISPLAY_", "GODI_", "SV_", "SHIPPED_")) or name[:3] in tuple(
                    f"{code}_" for code in v.BOSS_CODES):
                if name.endswith("_FALLBACK") or name in ("SV_LIQUID_FIRE_6_FALLBACK",):
                    continue
                with self.subTest(name=name):
                    owners = v.owners_of(name)
                    self.assertTrue(owners, name)
                    self.assertTrue(set(owners) <= set(v.ALL_BOSSES), (name, owners))
                    owned.update(owners)
        self.assertEqual(owned, set(v.ALL_BOSSES))
        for code in v.BOSS_CODES:
            self.assertTrue([n for n in self._int_constants() if n.startswith(f"{code}_")], code)

    def test_every_owners_entry_names_a_real_constant(self):
        for name in self.v.OWNERS:
            self.assertTrue(hasattr(self.v, name), name)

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
