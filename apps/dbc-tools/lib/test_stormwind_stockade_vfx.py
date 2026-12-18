"""
Stormwind Stockade visuals (Stockade build, WP V): patch_stormwind_stockade_vfx_models.py and
source/npcs/stormwind_stockade/_visuals.py.

Covered: every minted id sits inside the `stormwind_stockade` reservation (SpellVisual / Kit / EffectName 90950-90999,
the last free block of 90001-90999), the row builders (the two smokes, the two lanterns, the chains, the Flurry blades,
the Shrouded tint, the powder spark and Kam's fuse rope), the constants module agreeing with the patch script, none of
the WRONG looks (handoff s3.10 "never wired") wired except where its one right use is named, every int constant being in
a category tuple of its table, the color rules (BM black never, trail white, catches yellow, bodies red), the stock ids
existing in the working-copy DBCs (when this checkout has one), the asset list (every file named exists in the Ascension
backup where it is readable, every texture a model names is shipped, kept or stock), and the SQL overlay (SpellVisual
only, no creature display so no model info).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_vfx.py
"""

from __future__ import annotations

import importlib.util
import re
import struct
import subprocess
import sys
import tempfile
import unittest
from functools import lru_cache
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_stormwind_stockade_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade" / "_visuals.py"
PENDING_SQL = (TOOL_ROOT.parents[1] / "data" / "sql" / "updates" / "pending_db_world"
               / "rev_visuals_stormwind_stockade.sql")

# The looks the doc had wrong (handoff s3.10 "never wired", VISUALS-REPORT): each id maps to the ONLY constant names
# that may hold it (its one right use), an empty set meaning it is wired nowhere.
WRONG_SPELL_VISUALS = {
    121: ({"TG_EXECUTION_KILL", "HM_EXECUTION_KILL", "HH_LAND_HARD_BLOOD"},
          "Decapitate: a one-shot blood burst, never the 5 s channel (the channel is SV 6682)"),
    712: (set(), "Acid Splash: no missile (the vial is SV 10712)"),
    804: (set(), "Dust Cloud: one-shot puffs (the cloud is SV 14902 / 90950)"),
    6944: ({"HH_STATIC"}, "Shredder Sparks: the blue orb, right only for Hamhock's Static (Kam's spark is SV 10141)"),
    1506: (set(), "Boulder: a 0.5 yd rock (the landing is SV 12200 / 8083 + 121)"),
    1164: ({"BT_SMOKE_BOMB_PALM"}, "Smoke Bomb: a stun-pose State, only its cast kit as the palm"),
    211: (set(), "Blade Flurry: a holy fire ring (the blades are SV 90955 / 90376)"),
    10387: (set(), "Flare: a PersistentAreaKit and a missile climbing 8.5 yd (the lights are SV 90952 / 90953)"),
    1305: (set(), "Shackle Shatter: a banish glow (the break is SV 4343)"),
    68: ({"BR_CAST"}, "Shackle: draws no chain, only Bruegal's cast kit (the chain is SV 12156)"),
    8371: (set(), "Lightning Tether: blue lightning, not a chain (the chain is SV 12156)"),
    345: ({"TG_SHIELD_START"}, "Shield Wall: a one-shot flash at the raise (the lasting look is SV 8024)"),
    3442: ({"KD_SHIELD_START"}, "Shield Block: a one-shot flash at the raise (the lasting look is SV 8024)"),
    2519: ({"KD_MATCH_FLASH", "KD_STAMP_FLASH"}, "Explosion: one chest puff (a hit, never the keg blast SV 1463)"),
}
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")
MINTED_NAMES = (
    "SV_SMOKE_CLOUD", "SV_ROOM_SMOKE", "SV_LANTERN_5", "SV_LANTERN_8", "SV_CHAINS_CHEST", "SV_BLADE_FLURRY",
    "SV_SHROUDED", "SV_POWDER_SPARK", "SV_FUSE_ROPE",
)
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("GODI_", "gameobject"), ("SV_", "spellvisual"),
                  ("SHIPPED_", "spellvisual"), ("HS_", "spellvisual"), ("TG_", "spellvisual"),
                  ("BR_", "spellvisual"), ("DW_", "spellvisual"), ("KD_", "spellvisual"), ("HH_", "spellvisual"),
                  ("BT_", "spellvisual"), ("HM_", "spellvisual"), ("QN_", "spellvisual"))
SHIPPED_CREATURE_NAMES = ("SHIPPED_KEG_DISPLAY", "SHIPPED_KEG_BROKEN_DISPLAY")


def _visuals():
    spec = importlib.util.spec_from_file_location("stockade_visuals_under_test", VISUALS_FILE)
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
    """An Ascension model's bytes, from the working copy when it has it, else from the backup (None: unreadable)."""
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
        reservation = IDS["reservations"]["stormwind_stockade"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 90950, "end": 90999})

    def test_the_block_is_the_last_free_block_of_the_spellvisual_range(self):
        # VR flag 20: the next build widens the range before it reserves a slice. The block was the last one of the
        # 90001-90999 range; the Dire Maul build widened the range to 94999 and took 94000 on, so the block still ends
        # at 90999 and no other reservation overlaps it.
        self.assertEqual(patch.VISUAL_BLOCK["end"], 90999)
        self.assertGreaterEqual(IDS["spellvisual"]["end"], patch.VISUAL_BLOCK["end"])
        for owner, tables in IDS["reservations"].items():
            if owner != "stormwind_stockade" and "spellvisual" in tables:
                block = tables["spellvisual"]
                outside = block["end"] < patch.VISUAL_BLOCK["start"] or block["start"] > patch.VISUAL_BLOCK["end"]
                self.assertTrue(outside, owner)

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for builder in (patch.build_effect_name_rows, patch.build_kit_rows, patch.build_spellvisual_rows):
            for row in builder():
                self.assertTrue(patch.VISUAL_BLOCK["start"] <= row["ID"] <= patch.VISUAL_BLOCK["end"],
                                (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids_are_the_eight_rows_of_vr_part_2_and_the_fuse_rope(self):
        self.assertEqual(sorted(r["ID"] for r in patch.build_spellvisual_rows()), list(range(90950, 90959)))
        self.assertEqual(sorted(r["ID"] for r in patch.build_kit_rows()), list(range(90950, 90959)))
        # 90956 (Shrouded) is a tint kit and 90958 (the fuse rope, PT1) a chain kit: no effect row
        self.assertEqual(sorted(r["ID"] for r in patch.build_effect_name_rows()),
                         [90950, 90951, 90952, 90953, 90954, 90955, 90957])

    def test_the_script_mints_no_display_sound_or_gameobject_display_rows(self):
        self.assertEqual(sorted(n for n in dir(patch) if n.startswith(("GODI_", "SOUND_", "CDI_", "CMD_"))), [])
        self.assertFalse(hasattr(patch, "build_creature_model_rows"))
        self.assertFalse(hasattr(patch, "build_creature_display_rows"))


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.effects = {r["ID"]: r for r in patch.build_effect_name_rows()}
        self.kits = {r["ID"]: r for r in patch.build_kit_rows()}
        self.visuals = {r["ID"]: r for r in patch.build_spellvisual_rows()}

    @staticmethod
    def _slots(row):
        return [k for k in ("PrecastKit", "CastKit", "ImpactKit", "StateKit", "ChannelKit", "InstantAreaKit",
                            "ImpactAreaKit", "PersistentAreaKit", "StateDoneKit", "CasterImpactKit") if row.get(k)]

    def test_every_new_visual_is_a_state_only_row_on_its_own_kit(self):
        for sv, row in self.visuals.items():
            with self.subTest(sv=sv):
                self.assertEqual(self._slots(row), ["StateKit"])
                self.assertEqual(row["StateKit"], sv)
                self.assertFalse(row.get("HasMissile"))

    def test_every_new_visual_has_only_kits_and_effects_that_exist(self):
        stock_kits = {r["ID"] for r in patch.dbcfile.read_dbc(patch.DBC_DIR / "SpellVisualKit.dbc",
                                                               patch.dbcfmt.SPELLVISUALKIT)}
        stock_effects = {r["ID"] for r in patch.dbcfile.read_dbc(patch.DBC_DIR / "SpellVisualEffectName.dbc",
                                                                  patch.dbcfmt.SPELLVISUALEFFECTNAME)}
        for sv, row in self.visuals.items():
            self.assertIn(row["StateKit"], self.kits)
        for kit_id, kit in self.kits.items():
            for field in ("HeadEffect", "ChestEffect", "BaseEffect", "LeftHandEffect", "RightHandEffect",
                          "SpecialEffect_1", "SpecialEffect_2", "SpecialEffect_3"):
                if kit[field]:
                    self.assertTrue(kit[field] in self.effects or kit[field] in stock_effects, (kit_id, field))
        self.assertTrue(all(k in stock_kits or k in self.kits for k in (r["StateKit"] for r in self.visuals.values())))

    def test_the_smokes_are_base_states_on_the_tol_dagor_model_at_two_scales(self):
        for sv, scale in ((90950, 0.25), (90951, 0.6)):
            with self.subTest(sv=sv):
                kit = self.kits[self.visuals[sv]["StateKit"]]
                self.assertEqual(kit["BaseEffect"], sv)
                for field in ("HeadEffect", "ChestEffect", "LeftHandEffect", "RightHandEffect", "SpecialEffect_1",
                              "AnimID", "ShakeID", "SoundID"):
                    self.assertEqual(kit[field], 0, field)
                self.assertNotEqual(kit["CharProc_1"], 1)
                effect = self.effects[sv]
                self.assertEqual(effect["FileName"], "SPELLS\\8fx_toldagor_jeshowlis_smokebomb_state.mdx")
                self.assertAlmostEqual(effect["Scale"], scale, places=6)
                self.assertEqual(effect["AreaEffectSize"], 0.0)
        self.assertLess(self.effects[90950]["Scale"], self.effects[90951]["Scale"])

    def test_the_lanterns_are_base_states_on_the_stock_flare_at_two_scales(self):
        for sv, scale in ((90952, 0.72), (90953, 1.15)):
            with self.subTest(sv=sv):
                kit = self.kits[self.visuals[sv]["StateKit"]]
                self.assertEqual(kit["BaseEffect"], sv)
                self.assertEqual(self.effects[sv]["FileName"], "spells\\flare_state_base.mdx")
                self.assertAlmostEqual(self.effects[sv]["Scale"], scale, places=6)
        self.assertLess(self.effects[90952]["Scale"], self.effects[90953]["Scale"])

    def test_the_chains_are_a_chest_state_on_the_ascension_chain_model(self):
        kit = self.kits[90954]
        self.assertEqual((kit["ChestEffect"], kit["BaseEffect"]), (90954, 0))
        self.assertEqual(self.effects[90954]["FileName"], "SPELLS\\Custom_Chains_Chest.mdx")

    def test_the_flurry_is_a_base_state_on_the_blade_model(self):
        kit = self.kits[90955]
        self.assertEqual((kit["BaseEffect"], kit["ChestEffect"]), (90955, 0))
        self.assertEqual(self.effects[90955]["FileName"], "SPELLS\\rogue_bladeflurry.mdx")
        self.assertAlmostEqual(self.effects[90955]["Scale"], 1.5, places=6)

    def test_shrouded_is_a_gray_tint_only_state(self):
        kit = self.kits[90956]
        self.assertEqual(kit["CharProc_1"], 1)
        self.assertEqual(kit["CharParamZero_1"], float(0x7E7E7E))
        for field in ("BaseEffect", "ChestEffect", "HeadEffect", "LeftHandEffect", "RightHandEffect",
                      "SpecialEffect_1", "AnimID"):
            self.assertEqual(kit[field], 0, field)
        self.assertNotIn(90956, self.effects)

    def test_the_fuse_rope_is_a_state_chain_drawing_the_rope_beam_chain(self):
        # PT1 (user 2026-12-18): stock Rope Beam's rope (SV 9759 draws chain 267 from its ChannelKit 8284) as a State,
        # laid out like the stock iron chain State kit 11232 (SV 12156): char proc 0, the chain in param zero.
        kit = self.kits[90958]
        self.assertEqual((kit["CharProc_1"], kit["CharParamZero_1"], kit["CharParamTwo_1"]), (0, 267.0, 1.0))
        self.assertEqual((kit["BaseEffect"], kit["ChestEffect"], kit["SpecialEffect_1"]), (0, 0, 0))
        self.assertNotIn(90958, self.effects)
        row = self.visuals[90958]
        self.assertEqual((row["StateKit"], row["ChannelKit"]), (90958, 0))
        self.assertEqual(row["MissileDestinationAttachment"], 1)
        stock_kits = {r["ID"]: r for r in patch.dbcfile.read_dbc(patch.DBC_DIR / "SpellVisualKit.dbc",
                                                                  patch.dbcfmt.SPELLVISUALKIT)}
        stock_visuals = {r["ID"]: r for r in patch.dbcfile.read_dbc(patch.DBC_DIR / "SpellVisual.dbc",
                                                                     patch.dbcfmt.SPELLVISUAL)}
        self.assertEqual(stock_visuals[9759]["ChannelKit"], 8284)
        self.assertEqual((stock_kits[8284]["CharProc_1"], stock_kits[8284]["CharParamZero_1"]), (0, 267.0))
        self.assertEqual(stock_visuals[12156]["StateKit"], 11232)
        self.assertEqual(stock_visuals[12156]["MissileDestinationAttachment"], row["MissileDestinationAttachment"])
        chain = stock_kits[11232]
        self.assertEqual((chain["CharProc_1"], chain["CharParamTwo_1"]), (0, 1.0))
        for field in ("CharProc_2", "CharProc_3", "CharProc_4"):
            self.assertEqual(kit[field], chain[field], field)

    def test_the_powder_spark_is_the_stock_embers_plus_the_stock_spark_trail(self):
        kit = self.kits[90957]
        self.assertEqual(kit["BaseEffect"], 3899)           # stock SVEN 3899: stratholmefiresmokeembers x0.35
        self.assertEqual(kit["SpecialEffect_1"], 90957)
        self.assertEqual(self.effects[90957]["FileName"], "spells\\sparktrail.mdx")
        self.assertAlmostEqual(self.effects[90957]["Scale"], 0.5, places=6)


class AssetTest(unittest.TestCase):
    def test_the_asset_list_is_three_models_three_skins_eight_textures(self):
        names = [Path(p).name for _, p in patch.SPELLS_ASSETS]
        self.assertEqual(len(names), 14)
        self.assertEqual(len(names), len({n.lower() for n in names}))
        self.assertEqual(sum(n.endswith(".m2") for n in names), 3)
        self.assertEqual(sum(n.endswith(".skin") for n in names), 3)
        self.assertEqual(sum(n.endswith(".blp") for n in names), 8)
        self.assertTrue(all(a == "patch-N" for a, _ in patch.SPELLS_ASSETS))

    def test_the_required_textures_are_the_five_of_vr_client_patch_needs(self):
        required = {"shockwave_sha", "smoke_wispy_desat", "cloud_puffysofter_gorgrond_light",
                    "7fx_alphamask_glow_black", "flare1_tc_holy2tone2"}
        optional = {"handle_sword1h_01", "blade_sword1h_01", "fire_sparse_pieces_green"}
        self.assertEqual(set(patch.TEXTURES), required | optional)

    def test_every_ascension_model_a_row_names_is_in_the_asset_list(self):
        names = {Path(p).stem.lower() for _, p in patch.SPELLS_ASSETS}
        for model in patch.MODELS:
            self.assertIn(model.lower(), names)
            self.assertIn(f"{model}00".lower(), names)
        file_names = {r[2].lower() for r in patch._effect_rows()}
        for model in patch.MODELS:
            self.assertIn(f"spells\\{model}.mdx".lower(), file_names)

    def test_the_kept_and_stock_textures_are_not_reshipped(self):
        shipped = {f"spells\\{n}.blp" for n in patch.TEXTURES}
        self.assertFalse(shipped & set(patch.WORKING_COPY_TEXTURES))
        self.assertFalse(shipped & set(patch.STOCK_TEXTURES))

    @unittest.skipIf(_backup_listing() is None, "Ascension backup not readable here")
    def test_every_spells_file_named_exists_in_patch_n(self):
        listing = _backup_listing()
        missing = [p for _, p in patch.SPELLS_ASSETS if p.lower() not in listing]
        self.assertEqual(missing, [])

    @unittest.skipIf(_backup_listing() is None, "Ascension backup not readable here")
    def test_every_texture_a_model_names_is_shipped_kept_or_stock(self):
        shipped = {f"spells\\{name}.blp".lower() for name in patch.TEXTURES}
        allowed = shipped | set(patch.WORKING_COPY_TEXTURES) | set(patch.STOCK_TEXTURES)
        for model, expected in patch.MODEL_TEXTURES.items():
            with self.subTest(model=model):
                data = _model_bytes(model)
                self.assertIsNotNone(data)
                named = [n.lower() for n in _texture_names(data)]
                self.assertEqual(named, list(expected))
                self.assertTrue(set(named) <= allowed, set(named) - allowed)

    @unittest.skipIf(_backup_listing("common") is None, "Ascension common.MPQ not readable here")
    def test_the_stock_textures_are_in_the_stock_client(self):
        listing = _backup_listing("common")
        for path in patch.STOCK_TEXTURES:
            self.assertIn(path.replace("\\", "/"), listing)

    @unittest.skipUnless(_has_working_copy(), "no model-visual-dbc working copy in this checkout")
    def test_the_kept_textures_are_in_the_working_copy(self):
        for path in patch.WORKING_COPY_TEXTURES:
            name = path.split("\\")[-1]
            self.assertTrue(any(p.name.lower() == name for p in patch.SPELLS_DIR.iterdir()), name)

    @unittest.skipUnless(_has_working_copy() and all(p.is_file() for p in patch._asset_paths()),
                         "assets not extracted into this working copy (run --extract)")
    def test_every_asset_is_extracted_into_the_working_copy(self):
        for path in patch._asset_paths():
            self.assertGreater(path.stat().st_size, 0, path.name)

    @unittest.skipIf(_backup_listing("common-2") is None, "Ascension common-2.MPQ not readable here")
    def test_the_stock_models_the_rows_reuse_are_in_the_stock_client(self):
        listing = _backup_listing("common-2")
        for name in ("spells/flare_state_base.m2", "spells/sparktrail.m2"):
            self.assertIn(name, listing)


class SqlTest(unittest.TestCase):
    @NEEDS_DBC
    def test_the_pending_sql_covers_the_span_of_the_one_server_table(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 90950 AND 90958;", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "gameobjectdisplayinfo", "soundentries",
                      "creaturedisplayinfo", "creaturemodeldata", "creature_model_info"):
            self.assertNotIn(table, sql)
        self.assertEqual(sql.count("\n(9095"), 9)
        self.assertNotIn("UPDATE", sql)

    @NEEDS_DBC
    def test_no_value_overflows_a_signed_int_column(self):
        sql = patch.build_pending_sql()
        self.assertNotIn("4294967295", sql)
        self.assertIn(", -1,", sql)

    @NEEDS_DBC
    @unittest.skipUnless(PENDING_SQL.is_file(), "the pending rev is not written in this checkout")
    def test_the_pending_rev_is_the_script_output(self):
        self.assertEqual(PENDING_SQL.read_text(encoding="utf-8"), patch.build_pending_sql())


class ConstantsTest(unittest.TestCase):
    def setUp(self):
        self.v = _visuals()

    def _int_constants(self):
        return {n: v for n, v in vars(self.v).items() if n.isupper() and type(v) is int and not n.startswith("_")}

    def _table(self, name):
        if name in SHIPPED_CREATURE_NAMES:
            return "creature"
        if name in self.v.NOT_SPELL_VISUAL_NAMES:
            return "other"
        for prefix, table in TABLE_PREFIXES:
            if name.startswith(prefix):
                return table
        return "other"

    def _spell_visual_names(self):
        return {n: v for n, v in self._int_constants().items() if self._table(n) == "spellvisual"}

    def test_the_minted_ids_match_the_patch_script(self):
        for name in MINTED_NAMES:
            with self.subTest(name=name):
                self.assertEqual(getattr(self.v, name), getattr(patch, name))
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), set(range(90950, 90959)))
        self.assertEqual(self.v.SHROUDED_TINT, patch.SHROUDED_TINT)

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})

    def test_no_creature_or_gameobject_display_is_minted_and_the_kegs_are_the_uldaman_ones(self):
        v = self.v
        self.assertFalse(hasattr(v, "MINTED_CREATURE_DISPLAYS"))
        self.assertEqual((v.DISPLAY_KEG, v.DISPLAY_KEG_BROKEN), (90875, 90876))
        self.assertEqual(set(v.SHIPPED_CREATURE_DISPLAYS), {90875, 90876})
        self.assertEqual(v.KEG_SCALE_RANGE, (0.5, 0.6))
        self.assertEqual(v.KEG_BROKEN_SCALE, 0.4)
        for display in v.STOCK_CREATURE_DISPLAYS:
            self.assertLess(display, 90000)

    def test_the_boss_names_alias_the_minted_rows_with_the_stock_or_shipped_fallbacks(self):
        v = self.v
        self.assertEqual((v.BT_CLOUD, v.HM_ESCAPE, v.HM_ROOM_SMOKE), (90950, 90950, 90951))
        self.assertEqual((v.HM_LANTERN_5, v.HM_LANTERN_8), (90952, 90953))
        self.assertEqual((v.HS_CHAIN_CHEST, v.TG_CHAIN_ALT, v.BR_CUFFS), (90954, 90954, 90954))
        self.assertEqual((v.BT_FLURRY, v.BT_SHROUDED, v.KD_SPARK_ALT), (90955, 90956, 90957))
        self.assertEqual((v.KD_ROPE, v.KD_ROPE_FALLBACK), (90958, 12156))
        stock_or_shipped = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        # the fallbacks (VR "Part 2" column "Required")
        self.assertEqual((v.BT_CLOUD_FALLBACK, v.HM_ROOM_SMOKE_FALLBACK), (14902, 14902))
        self.assertEqual((v.HM_LANTERN_FALLBACK, v.BT_SHROUDED_FALLBACK, v.BT_FLURRY_FALLBACK), (90603, 1845, 90376))
        self.assertEqual((v.KD_SPARK, v.HS_CHAIN), (10141, 12156))
        for name in ("BT_CLOUD_FALLBACK", "HM_ROOM_SMOKE_FALLBACK", "HM_LANTERN_FALLBACK", "BT_SHROUDED_FALLBACK",
                     "BT_FLURRY_FALLBACK", "KD_SPARK", "HS_CHAIN"):
            self.assertIn(getattr(v, name), stock_or_shipped, name)

    def test_the_per_boss_picks_are_the_vr_list(self):
        v = self.v
        picks = {
            "TG_CHOP_IMPACT": 250, "TG_SHIELD": 8024, "TG_SHIELD_START": 345, "TG_EXECUTION_CHANNEL": 6682,
            "TG_EXECUTION_KILL": 121, "TG_STAGGER": 6859, "TG_BREAK_FREE": 4343, "TG_FRENZY": 870,
            "TG_BLOOD_AXE": 90554, "TG_GRIP": 10906, "TG_SHATTER_PULSE": 8083,
            "BR_CAST": 68, "BR_CHAIN": 12156, "BR_SNAP": 10906, "BR_HAYMAKER": 2069, "BR_LUNGE": 867,
            "BR_SHANK": 611, "BR_BLEED_TICK": 372, "BR_RATTLE": 145,
            "DW_VIAL": 10712, "DW_RISE": 14312, "DW_GNAW": 5724, "DW_FUMES": 761, "DW_PLAGUE_APPLY": 346,
            "DW_PLAGUE_STATE": 90854, "DW_CONE": 7431, "DW_FEAR": 247, "DW_DUST_CLOUD": 14902, "DW_FIXATE": 3239,
            "KD_CHAIN": 12156, "KD_SPARK": 10141, "KD_BLAST": 1463, "KD_FLOOR": 90651, "KD_BOMB": 3819,
            "KD_BOMB_FIRE": 90508, "KD_SHIELD": 8024, "KD_SLAM": 1103, "KD_SINGED": 90026, "KD_MATCH_FLASH": 2519,
            "HH_LAND_SOFT": 12200, "HH_LAND_HARD": 8083, "HH_LIGHTNING": 36, "HH_STATIC": 6944, "HH_CRUSH": 11023,
            "HH_BLOODLUST": 6682, "HH_BLOOD_STONE": 90554, "HH_WINDED": 84,
            "BT_RALLY": 246, "BT_CLOUD": 90950, "BT_CHOKE": 90810, "BT_SHROUDED": 90956, "BT_VANISH": 255,
            "BT_MARK": 3239, "BT_STRIKE": 155, "BT_DASH": 867, "BT_FLURRY": 90955, "BT_CLEAR_CLOUD": 12200,
            "BT_RILED": 90554,
            "HM_TORCH": 90603, "HM_SHIELD_BASH": 42, "HM_BOMB": 148, "HM_PIN": 683, "HM_STALK": 90903,
            "HM_LANTERN_5": 90952, "HM_LANTERN_8": 90953, "HM_ROOM_SMOKE": 90951, "HM_ESCAPE": 90950,
        }
        for name, value in picks.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(v, name), value)
        displays = {
            "DISPLAY_TARGORR": 517, "DISPLAY_BRUEGAL": 2142, "DISPLAY_DEXTREN": 2149, "DISPLAY_RISEN": 987,
            "DISPLAY_KAM": 825, "DISPLAY_HAMHOCK": 3250, "DISPLAY_BAZIL": 1621, "DISPLAY_HEADSMAN": 2440,
            "DISPLAY_BOTTLE_MAN": 2149, "DISPLAY_SAPPER": 3487, "DISPLAY_BRUTE": 415, "DISPLAY_MARZON": 2045,
            "DISPLAY_MARLOWE": 2989, "DISPLAY_INVISIBLE_STALKER": 11686,
        }
        for name, value in displays.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(v, name), value)
        self.assertEqual(v.DISPLAY_GUARDS, (2989, 2990, 2991, 2992))
        self.assertEqual(v.DISPLAY_INMATES, (2144, 2145, 2146, 2147, 2148))
        self.assertEqual(v.DISPLAY_RIOTERS, (2148, 2145, 2146, 2147))
        self.assertEqual(v.DW_RISEN_GUARD_SCALE, 1.3)
        self.assertNotEqual(v.DISPLAY_RISEN, 7848)       # VR flag 21: the stock Risen Guard's teal skeleton

    def test_the_colors_follow_the_rules(self):
        v = self.v
        self.assertEqual((v.TRAIL_MARKER_COLOR, v.CATCH_MARKER_COLOR, v.BODY_MARKER_COLOR), ("white", "yellow", "red"))
        self.assertEqual((v.HH_CATCH_COLOR, v.HH_BODY_COLOR), ("yellow", "red"))
        self.assertEqual((v.DUEL_TIMER_COLOR, v.HM_TIMER_COLOR), ("red", "red"))
        self.assertEqual(v.FORBIDDEN_MARKER_COLORS, ("black",))
        colors = {n: val for n, val in vars(v).items() if n.endswith("_COLOR") and isinstance(val, str)}
        self.assertTrue(colors)
        for name, color in colors.items():
            with self.subTest(name=name):
                self.assertIn(color, BM_COLORS)
                self.assertNotIn(color, v.FORBIDDEN_MARKER_COLORS)
        self.assertEqual(v.KD_TRAIL_WIDTH, 2.0)

    def test_every_int_constant_is_in_a_category_tuple_of_its_table(self):
        v = self.v
        known = {
            "spellvisual": set(v.STOCK_SPELL_VISUALS) | set(v.MINTED_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS),
            "creature": set(v.STOCK_CREATURE_DISPLAYS) | set(v.SHIPPED_CREATURE_DISPLAYS),
            "gameobject": set(v.STOCK_GAMEOBJECT_DISPLAYS),
        }
        for name, value in self._int_constants().items():
            table = self._table(name)
            if table in known:
                with self.subTest(name=name, table=table):
                    self.assertIn(value, known[table])

    def test_each_category_holds_the_right_kind_of_id(self):
        v = self.v
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "STOCK_GAMEOBJECT_DISPLAYS",
                     "SHIPPED_SPELL_VISUALS", "MINTED_SPELL_VISUALS"):
            ids = getattr(v, name)
            self.assertEqual(len(ids), len(set(ids)), name)
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "STOCK_GAMEOBJECT_DISPLAYS"):
            self.assertFalse([i for i in getattr(v, name) if i >= 90000], name)
        self.assertTrue(all(patch.VISUAL_BLOCK["start"] <= i <= patch.VISUAL_BLOCK["end"]
                            for i in v.MINTED_SPELL_VISUALS))
        self.assertTrue(set(v.SV_OPTIONAL) <= set(v.MINTED_SPELL_VISUALS))
        # shipped rows belong to Scarlet Monastery (90554), Blackrock (90603, 90651), Deadmines (90508), Zul'Gurub
        # (90900, 90903), Gnomeregan (90751, 90854), Uldaman (90810), the Warlock (90026) and the Rogue (90374, 90376)
        self.assertEqual(set(v.SHIPPED_SPELL_VISUALS),
                         {90554, 90603, 90651, 90508, 90900, 90854, 90751, 90810, 90903, 90026, 90376, 90374})

    def test_the_shipped_names_are_all_in_the_shipped_tuples(self):
        for name, value in self._int_constants().items():
            if name.startswith("SHIPPED_"):
                tuple_ = (self.v.SHIPPED_CREATURE_DISPLAYS if name in SHIPPED_CREATURE_NAMES
                          else self.v.SHIPPED_SPELL_VISUALS)
                self.assertIn(value, tuple_, name)

    def test_the_non_visual_boss_names_are_real_constants(self):
        for name in self.v.NOT_SPELL_VISUAL_NAMES:
            self.assertTrue(hasattr(self.v, name), name)

    def test_the_wrong_looks_are_wired_only_where_their_one_right_use_is_named(self):
        wired = self._spell_visual_names()
        for sv, (allowed, why) in WRONG_SPELL_VISUALS.items():
            holders = {name for name, value in wired.items() if value == sv}
            with self.subTest(sv=sv):
                self.assertTrue(holders <= allowed, f"{sv} ({why}) is held by {sorted(holders - allowed)}")

    def test_the_execution_channel_is_not_the_blood_burst(self):
        v = self.v
        self.assertNotEqual(v.TG_EXECUTION_CHANNEL, v.TG_EXECUTION_KILL)
        self.assertEqual((v.HM_EXECUTION_CHANNEL, v.HM_EXECUTION_KILL), (v.TG_EXECUTION_CHANNEL, v.TG_EXECUTION_KILL))

    def test_kams_spark_is_not_hamhocks_static(self):
        v = self.v
        self.assertNotEqual(v.KD_SPARK, v.HH_STATIC)
        self.assertNotEqual(v.HM_SPARK, v.HH_STATIC)
        for name, value in self._spell_visual_names().items():
            if name.startswith(("KD_", "HM_")):
                self.assertNotEqual(value, 6944, name)

    def test_the_chains_are_the_stock_state_beam_from_a_caster_never_sv_68(self):
        v = self.v
        for name in ("HS_CHAIN", "TG_CHAIN", "BR_CHAIN", "DW_CHAIN", "KD_CHAIN", "HH_CHAIN"):
            self.assertEqual(getattr(v, name), 12156, name)
        self.assertEqual(v.BR_CAST, 68)
        self.assertEqual([n for n, val in self._spell_visual_names().items() if val == 68 and n != "BR_CAST"], [])

    def test_bazils_looks_are_documented_for_hamhocks_hall(self):
        text = VISUALS_FILE.read_text(encoding="utf-8")
        self.assertIn("Hamhock's hall", text)
        for name in ("BT_CLOUD", "BT_CHOKE", "BT_SHROUDED", "BT_FLURRY", "BT_CLEAR_CLOUD", "HM_ROOM_SMOKE"):
            self.assertTrue(hasattr(self.v, name), name)

    def test_every_boss_code_has_constants(self):
        names = set(self._int_constants())
        for prefix in ("HS_", "TG_", "BR_", "DW_", "KD_", "HH_", "BT_", "HM_"):
            self.assertTrue([n for n in names if n.startswith(prefix)], prefix)
        for display in ("DISPLAY_TARGORR", "DISPLAY_BRUEGAL", "DISPLAY_DEXTREN", "DISPLAY_KAM", "DISPLAY_HAMHOCK",
                        "DISPLAY_BAZIL", "DISPLAY_MARLOWE", "DISPLAY_MARZON", "DISPLAY_HEADSMAN",
                        "DISPLAY_BOTTLE_MAN", "DISPLAY_SAPPER", "DISPLAY_BRUTE"):
            self.assertIn(display, names)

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
    def test_every_stock_and_shipped_id_exists(self):
        self.assertTrue(patch.check_stock_ids())

    @unittest.skipUnless(_has_working_copy(), "no model-visual-dbc working copy in this checkout")
    def test_the_minted_ids_are_free_in_the_working_copy(self):
        patch.check_no_collisions()


class SpellingTest(unittest.TestCase):
    def test_us_spelling(self):
        bad = re.compile(r"\b(gr" + r"e(y|yed)|cance" + r"lled|colo" + r"ur)\b", re.IGNORECASE)
        for path in (VISUALS_FILE, Path(patch.__file__), Path(__file__)):
            self.assertIsNone(bad.search(path.read_text(encoding="utf-8")), path.name)


if __name__ == "__main__":
    unittest.main()
