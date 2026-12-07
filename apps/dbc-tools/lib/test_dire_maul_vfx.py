"""
Dire Maul visuals (Dire Maul build, WP V): patch_dire_maul_vfx_models.py and source/npcs/dire_maul/_visuals.py.

Covered: every minted id sits inside the `dire_maul` reservation (SpellVisual / Kit / EffectName 94000-94049,
CreatureModelData / CreatureDisplayInfo 90980-90989, GameObjectDisplayInfo 90035-90039, no sound minted), the row
builders (the spout, wave and geyser, the two breaths, the copy rows with exactly the kits the handoff names, Drunk
without its stun pose, the Chain Heat, the eight order signs, the blood pool, the two game object displays), the
creature_model_info row (0.5 / 0.5, after the display row in the SQL), the constants module agreeing with the patch
script and ruling #32 A, none of the WRONG looks wired as an id, every int constant being in a category tuple of its
table, an owner for every id name, the stock ids existing in the working-copy DBCs (when this checkout has one), and
the asset list (every file named exists in the Ascension backup where it is readable, every texture a model names is
either shipped or stock).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_vfx.py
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

import patch_dire_maul_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "_visuals.py"

# Looks the research had wrong (handoff s3.10 "never wired", VISUALS-REPORT flags): none of these may be any
# SpellVisual constant. 8331 (once at the erupt), 36 (the totem's zap) and 38 (a root pile) are checked by name below.
WRONG_SPELL_VISUALS = {
    262: "Arcane Missiles: a channel hand glow, no missile (the bolts are SV 271)",
    672: "Trample: a taunt glyph on every player it hits (the stomp ring is SV 8083)",
    227: "Whirlwind: a Cleave impact, no spin (SV 8377 spins)",
    7434: "Eye Beam: a hand glow, no beam (SV 10902)",
    7597: "Chains of Kel'Thuzad: a mind control State, no tether",
    8629: "Corruption: a one-shot chest burst, not a meter aura",
    8372: "Felfire: a dynamic-object-only area",
    8722: "Flametongue: a cast-hand flash that lasts nothing",
    8721: "Frostbrand: a cast-hand flash that lasts nothing",
    6665: "Booze Spit: its State is anim 14, a stun pose on every Drunk player",
    4304: "War Stomp: a StunSwirl State (anim 14)",
    2355: "War Stomp: a StunSwirl State (anim 14)",
}
ALLOWED_BY_NAME = {
    8331: {"HS_SPOUT_ERUPT", "HS_SPOUT_ALT", "SV_WATERSPOUT_FALLBACK"},     # a one-shot splash, never a lasting look
    36: {"KG_TOTEM_ZAP"},                                                  # Chain Lightning blue: not Void Arc
    38: {"ZT_ROOT", "AZ_ROOTS", "TW_ENTANGLE"},                            # a root pile, never the tendril
}
MINTED_SV_NAMES = ("SV_WATERSPOUT", "SV_FLOOD_WAVE", "SV_GEYSER", "SV_FLAME_SWEEP", "SV_FIRE_BREATH_CONE",
                   "SV_VINE_BOND", "SV_TENDRIL", "SV_CORRUPTION", "SV_DRUNK", "SV_BOOZE_SPIT", "SV_CONCUSSIVE",
                   "SV_TRAP_PARTS", "SV_DREAM_BLOOM", "SV_CHAIN_HEAT", "SV_ORDER_X", "SV_ORDER_STAR",
                   "SV_ORDER_SQUARE", "SV_ORDER_TRIANGLE", "SV_ORDER_DIAMOND", "SV_ORDER_CIRCLE", "SV_ORDER_MOON",
                   "SV_ORDER_SKULL")
STOCK_TEXTURES = ("grad2c2", "grad2d", "t_vfx_flare05_32alpha")     # in the stock 3.3.5 client (common / patch-2 / -3)
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("GODI_", "gameobject"), ("SV_", "spellvisual"),
                  ("SHIPPED_", "spellvisual"), ("ITEM_", "other"), ("CREATURE_", "other"))


def _visuals():
    spec = importlib.util.spec_from_file_location("dire_maul_visuals_under_test", VISUALS_FILE)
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
NEEDS_BACKUP = unittest.skipIf(_backup_listing() is None, "Ascension backup not readable here")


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


def _by_id(rows):
    return {r["ID"]: r for r in rows}


class IdBlockTest(unittest.TestCase):
    def test_the_script_blocks_are_the_reservation(self):
        reservation = IDS["reservations"]["dire_maul"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturedisplayinfo"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturemodeldata"])
        self.assertEqual(patch.GODI_BLOCK, reservation["gameobjectdisplayinfo"])
        self.assertEqual(patch.SOUND_BLOCK, reservation["soundentries"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 94000, "end": 94049})

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for _filename, _table, builder, block in patch._BUILDERS:
            for row in builder():
                self.assertTrue(block["start"] <= row["ID"] <= block["end"], (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids_are_the_rows_of_part_2(self):
        self.assertEqual(sorted(r["ID"] for r in patch.build_spellvisual_rows()), list(range(94000, 94022)))
        self.assertEqual(sorted(r["ID"] for r in patch.build_effect_name_rows()),
                         [94000, 94001, 94002, 94003, 94004, 94012, *range(94014, 94022)])
        self.assertEqual(sorted(r["ID"] for r in patch.build_kit_rows()),
                         [94000, 94001, 94002, 94003, 94004, 94008, 94011, 94012, 94013, *range(94014, 94022)])
        self.assertEqual([r["ID"] for r in patch.build_creature_display_rows()], [90980])
        self.assertEqual([r["ID"] for r in patch.build_creature_model_rows()], [90980])
        self.assertEqual([r["ID"] for r in patch.build_gameobject_display_rows()], [90035, 90036])

    def test_no_sound_row_is_minted_and_the_sound_block_is_reserved(self):
        self.assertEqual(patch.SOUND_BLOCK, {"start": 90186, "end": 90190})
        self.assertNotIn("SOUNDENTRIES", Path(patch.__file__).read_text(encoding="utf-8").split('"""', 2)[2])


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.sv = _by_id(patch.build_spellvisual_rows())
        self.kit = _by_id(patch.build_kit_rows())
        self.effect = _by_id(patch.build_effect_name_rows())

    def _slots(self, row):
        return {k: v for k, v in row.items() if k.endswith("Kit") and v}

    def test_the_spout_wave_and_geyser(self):
        self.assertEqual(self._slots(self.sv[94000]), {"StateKit": 94000})
        self.assertEqual(self.kit[94000]["BaseEffect"], 94000)
        self.assertEqual(self.effect[94000]["FileName"], "SPELLS\\8fx_generic_water_tornado_state.mdx")
        self.assertAlmostEqual(self.effect[94000]["Scale"], 1.2, places=5)
        self.assertEqual(self._slots(self.sv[94001]), {"StateKit": 94001})
        self.assertEqual(self.effect[94001]["FileName"], "SPELLS\\8fx_generic_water_wave_state.mdx")
        self.assertEqual(self._slots(self.sv[94002]), {"InstantAreaKit": 94002})
        self.assertEqual(self.kit[94002]["WorldEffect"], 94002)
        self.assertAlmostEqual(self.effect[94002]["Scale"], 0.45, places=5)

    def test_the_flame_sweep_and_the_narrow_breath_ride_the_breath_attachment(self):
        for sv, effect, model, scale in ((94003, 94003, "dragonflamebreath180", 0.15),
                                         (94004, 94004, "dragonflamebreath", 0.12)):
            self.assertEqual(self._slots(self.sv[sv]), {"PrecastKit": 790, "CastKit": sv})
            self.assertEqual(self.kit[sv]["BreathEffect"], effect)
            self.assertEqual(self.effect[effect]["FileName"], f"spells\\{model}.mdx")
            self.assertAlmostEqual(self.effect[effect]["Scale"], scale, places=5)

    def test_the_copy_rows_carry_exactly_the_kits_the_handoff_names(self):
        self.assertEqual(self._slots(self.sv[94005]), {"StateKit": 79})          # the vine bond (Beam_VineGreen 0.5)
        self.assertEqual(self._slots(self.sv[94006]), {"ChannelKit": 12262})     # the tendril (Beam_VineGreen 1.23)
        self.assertEqual(self.sv[94006]["MissileDestinationAttachment"], 1)      # the beam ends on the target
        self.assertEqual(self._slots(self.sv[94007]), {"StateKit": 234})         # Corruption's State
        self.assertEqual(self._slots(self.sv[94009]), {"CastKit": 1366, "ImpactKit": 527})    # no State
        self.assertEqual(self._slots(self.sv[94010]), {"ImpactKit": 7610})       # no Sap_State_Head
        self.assertEqual((self.sv[94010]["HasMissile"], self.sv[94010]["MissileModel"]), (1, 1547))

    def test_drunk_is_the_befuddle_head_state_without_the_stun_pose(self):
        self.assertEqual(self._slots(self.sv[94008]), {"StateKit": 94008})
        kit = self.kit[94008]
        self.assertEqual(kit["AnimID"], 0)
        self.assertEqual(kit["HeadEffect"], 413)                                  # ShadowWordBefuddle_Head, as KIT691
        stock = _by_id(patch.dbcfile.read_dbc(patch.DBC_DIR / "SpellVisualKit.dbc", patch.dbcfmt.SPELLVISUALKIT))[691]
        self.assertEqual(stock["AnimID"], 14)
        self.assertEqual({k: v for k, v in kit.items() if k not in ("ID", "AnimID")},
                         {k: v for k, v in stock.items() if k not in ("ID", "AnimID")})

    def test_the_trap_parts_hold_the_stock_wrench_and_the_dream_bloom_is_the_stock_area(self):
        self.assertEqual(self.kit[94011]["RightHandEffect"], 622)
        self.assertEqual(self.kit[94012]["BaseEffect"], 94012)
        self.assertEqual(self.effect[94012]["FileName"], "spells\\tranquility_area.mdx")
        self.assertAlmostEqual(self.effect[94012]["Scale"], 0.33, places=5)

    def test_the_chain_heat_is_the_hook_channel_with_the_red_beam(self):
        stock = _by_id(patch.dbcfile.read_dbc(patch.DBC_DIR / "SpellVisualKit.dbc", patch.dbcfmt.SPELLVISUALKIT))
        self.assertEqual(self.kit[94013]["CharParamZero_1"], 344.0)
        self.assertEqual(stock[11899]["CharParamZero_1"], 776.0)                  # the stock hook keeps its own chain
        self.assertEqual(self._slots(self.sv[94013]), {"StateKit": 11898, "ChannelKit": 94013})

    def test_the_eight_order_signs_are_base_states_on_the_raid_icon_models(self):
        colors = ("red", "yellow", "cyan", "green", "purple", "orange", "silver", "white")
        for i, color in enumerate(colors):
            sv = 94014 + i
            self.assertEqual(self._slots(self.sv[sv]), {"StateKit": sv})
            self.assertEqual(self.kit[sv]["BaseEffect"], sv)
            self.assertEqual(self.effect[sv]["FileName"], f"SPELLS\\raid_ui_fx_{color}.mdx")
            self.assertEqual(self.effect[sv]["Scale"], 1.0)
        icons = [patch.TEXTURES[m][0] for m in patch.MODEL_ORDER]
        self.assertEqual(icons, ["raidtarget_x", "raidtarget_star", "raidtarget_square", "raidtarget_triangle",
                                 "raidtarget_diamond", "raidtarget_circle", "raidtarget_moon", "raidtarget_skull"])

    def test_the_blood_pool_is_a_flat_quad_model_with_its_own_model_row(self):
        model = patch.build_creature_model_rows()[0]
        self.assertEqual(model["ModelName"], "SPELLS\\6fx_kilrogg_bloodsplat_state.mdx")
        self.assertEqual((model["CollisionWidth"], model["CollisionHeight"]), (0, 0))
        display = patch.build_creature_display_rows()[0]
        self.assertEqual((display["ModelID"], display["CreatureModelScale"], display["CreatureModelAlpha"]),
                         (90980, 1.0, 255))
        self.assertAlmostEqual(patch.pool_scale(6.5), 1.0)
        self.assertAlmostEqual(patch.pool_scale(13.0), 2.0)

    def test_the_game_object_displays_are_the_stock_doodads_with_their_m2_boxes(self):
        post, rubble = patch.build_gameobject_display_rows()
        self.assertTrue(post["ModelName"].endswith("OgrePosts\\DiremaulOgrePost03.mdx"))
        self.assertTrue(rubble["ModelName"].endswith("Rubble\\DiremaulGroundRubble02.mdx"))
        for row, size in ((post, (6.87, 7.53, 9.67)), (rubble, (3.31, 2.69, 0.73))):
            got = (row["GeoBoxMaxX"] - row["GeoBoxMinX"], row["GeoBoxMaxY"] - row["GeoBoxMinY"],
                   row["GeoBoxMaxZ"] - row["GeoBoxMinZ"])
            for a, b in zip(got, size):
                self.assertAlmostEqual(a, b, places=1)


class AssetTest(unittest.TestCase):
    def test_the_two_required_models_come_first_then_the_optional_ones(self):
        self.assertEqual(patch.REQUIRED_MODELS, ("6fx_kilrogg_bloodsplat_state", "8fx_generic_water_tornado_state"))
        self.assertEqual(len(patch.OPTIONAL_MODELS), 10)            # wave, geyser, eight Raid_UI_FX
        self.assertEqual(len(set(patch.ALL_MODELS)), 12)

    @NEEDS_BACKUP
    def test_every_file_named_exists_in_its_ascension_archive(self):
        for archive, path, _dest in patch._assets():
            listing = _backup_listing(archive)
            self.assertIsNotNone(listing, archive)
            self.assertIn(path.lower(), listing, path)

    @NEEDS_BACKUP
    def test_each_model_names_exactly_the_textures_the_script_lists_plus_the_stock_ones(self):
        shipped = {Path(p).stem for _, p, _ in patch._assets() if p.endswith(".blp")}
        for model in patch.ALL_MODELS:
            with self.subTest(model=model):
                data = _model_bytes(model)
                self.assertIsNotNone(data)
                named = {n.lower().replace("\\", "/") for n in _texture_names(data)}
                stems = {n.rsplit("/", 1)[-1][:-4] for n in named if n.startswith("spells/")}
                self.assertEqual(stems - set(STOCK_TEXTURES), set(patch.TEXTURES[model]), model)
                self.assertTrue(set(patch.TEXTURES[model]) <= shipped)
                outside = {n for n in named if not n.startswith("spells/")}
                self.assertTrue(outside <= {patch.EXTRA_TEXTURE[1]}, outside)

    @NEEDS_DBC
    def test_the_staged_files_are_in_the_working_copy(self):
        missing = [str(p.name) for p in patch._asset_paths() if not p.is_file()]
        self.assertEqual(missing, [], "run patch_dire_maul_vfx_models.py --extract")

    def test_the_asset_destinations_are_lower_case_and_the_extra_one_sits_at_its_archive_path(self):
        for _archive, _path, dest in patch._assets():
            self.assertEqual(dest.name, dest.name.lower())
        self.assertEqual(patch._assets()[-1][2].relative_to(patch.EXTRA_DIR).as_posix(), patch.EXTRA_TEXTURE[1])


@NEEDS_DBC
class SqlTest(unittest.TestCase):
    def test_the_pending_sql_orders_the_model_info_after_its_display(self):
        sql = patch.build_pending_sql()
        self.assertLess(sql.index("INSERT INTO `creaturedisplayinfo_dbc`"),
                        sql.index("INSERT INTO `creature_model_info`"))
        self.assertIn("DELETE FROM `creature_model_info` WHERE `DisplayID` IN (90980);", sql)
        self.assertIn("(90980, 0.5, 0.5, 2, 0)", sql)
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 94000 AND 94021;", sql)
        self.assertIn("DELETE FROM `gameobjectdisplayinfo_dbc` WHERE `ID` BETWEEN 90035 AND 90036;", sql)
        self.assertNotIn("ON DUPLICATE KEY UPDATE", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "soundentries"):
            self.assertNotIn(table, sql)

    def test_no_value_overflows_a_signed_int_column(self):
        sql = patch.build_pending_sql()
        self.assertNotIn("4294967295", sql)
        self.assertIn(", -1,", sql)

    def test_the_model_info_sql_alone_is_idempotent_text(self):
        sql = patch.build_creature_model_info_sql()
        self.assertEqual(sql.count("DELETE FROM"), 1)
        self.assertEqual(sql.count("(90980, 0.5, 0.5, 2, 0)"), 1)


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
        if name.startswith(tuple(f"{code}_" for code in self.v.BOSS_CODES)):
            return "spellvisual"
        return "other"

    def test_the_minted_ids_match_the_patch_script(self):
        for name in MINTED_SV_NAMES:
            with self.subTest(name=name):
                self.assertEqual(getattr(self.v, name), getattr(patch, name))
        self.assertEqual(self.v.DISPLAY_BLOOD_POOL, patch.CDI_BLOOD_POOL)
        self.assertEqual(self.v.DISPLAY_BLOOD_POOL, patch.CMD_BLOOD_POOL)
        self.assertEqual(self.v.GODI_OGRE_POST, patch.GODI_OGRE_POST)
        self.assertEqual(self.v.GODI_GROUND_RUBBLE, patch.GODI_GROUND_RUBBLE)
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), set(range(94000, 94022)))
        self.assertEqual(self.v.MINTED_CREATURE_DISPLAYS, (90980,))
        self.assertEqual(self.v.MINTED_GAMEOBJECT_DISPLAYS, (90035, 90036))
        self.assertEqual(self.v.pool_scale(8.0), patch.pool_scale(8.0))
        self.assertEqual(self.v.BLOOD_POOL_QUAD_RADIUS, patch.BLOOD_POOL_QUAD_RADIUS)
        self.assertEqual(self.v.MODEL_INFO_BLOOD_POOL, (patch.NEW_MODEL_INFO[0][1], patch.NEW_MODEL_INFO[0][2]))

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})
        self.assertEqual(set(self.v.MINTED_CREATURE_DISPLAYS), {r["ID"] for r in patch.build_creature_display_rows()})
        self.assertEqual(set(self.v.MINTED_GAMEOBJECT_DISPLAYS),
                         {r["ID"] for r in patch.build_gameobject_display_rows()})

    def test_ruling_32_a(self):
        v = self.v
        # A: the pool and the spout are the Ascension looks; the three Guards keep their shared stock look
        self.assertEqual((v.DISPLAY_BLOOD_POOL, v.HS_SPOUT, v.HS_SPOUT_ERUPT), (90980, 94000, 8331))
        self.assertEqual({v.DISPLAY_MOLDAR, v.DISPLAY_FENGUS, v.DISPLAY_SLIPKIK}, {11561})
        self.assertEqual((v.DISPLAY_MOLDAR_ALT, v.DISPLAY_FENGUS_ALT), (14424, 18356))     # option C, not built
        # the order signs are the Reavers' alternates, the three cat marks the primary
        self.assertEqual((v.CK_SIGN_SMASH, v.CK_SIGN_SHIELDS, v.CK_SIGN_CHASE), (90903, 90904, 90905))
        self.assertEqual((v.CK_SIGN_SMASH_ALT, v.CK_SIGN_SHIELDS_ALT, v.CK_SIGN_CHASE_ALT), (94014, 94016, 94017))
        self.assertEqual(v.HM_SIGNS_ALT, tuple(range(94014, 94022)))

    def test_vr_flag_picks(self):
        v = self.v
        self.assertEqual((v.AZ_TENDRIL, v.AZ_BOND, v.AZ_CORRUPTION), (94006, 94005, 94007))     # never 38 / 7597 / 8629
        self.assertEqual((v.SK_SPIT, v.SK_DRUNK, v.SK_LIT_SPIT), (94009, 94008, 94004))         # never 6665
        self.assertEqual((v.PT_SWEEP, v.IM_CHAIN_HEAT, v.IR_SHOT, v.GS_PARTS), (94003, 94013, 94010, 94011))
        self.assertEqual((v.PT_FIRE, v.PT_FROST, v.PT_ARCANE), (90802, 90850, 90804))            # never 8722 / 8721
        self.assertEqual((v.LT_VOID_ARC, v.LT_MISSILES, v.IM_GAZE), (8990, 271, 10902))          # never 36 / 262 / 7434
        self.assertEqual((v.TW_TRAMPLE, v.IM_TRAMPLE, v.PT_WHIRL, v.SK_WHIRL), (8083, 8083, 8377, 8377))
        self.assertEqual((v.CREATURE_FENRUS, v.CREATURE_WARPWOOD_GUARDIAN), (4274, 11461))      # creature entries
        self.assertEqual((v.DISPLAY_WOLF, v.DISPLAY_TREE), (20180, 13173))                      # their displays
        self.assertEqual(v.GODI_PILLAR, 7787)                                                   # has vmap collision
        self.assertEqual((v.GODI_PYLON, v.GODI_FIXED_TRAP, v.GODI_DOOR), (4714, 3073, 4653))

    def test_every_minted_visual_has_a_stock_or_shipped_fallback(self):
        v = self.v
        known = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        exempt = {"SV_DREAM_BLOOM_FALLBACK"}          # the fallback is a creature display: DISPLAY_DREAM_DISC
        for name in MINTED_SV_NAMES:
            if name.startswith("SV_ORDER_") and name != "SV_ORDER_X":
                continue                              # the signs share SV_ORDER_FALLBACK
            fallback = f"{'SV_ORDER' if name == 'SV_ORDER_X' else name}_FALLBACK"
            if fallback in exempt:
                continue
            with self.subTest(name=name):
                self.assertIn(getattr(v, fallback), known, fallback)
        self.assertIn(v.DISPLAY_DREAM_DISC, set(v.SHIPPED_CREATURE_DISPLAYS))
        self.assertIsNone(v.DISPLAY_BLOOD_POOL_FALLBACK)                    # the BM red circle is the fallback
        self.assertEqual((v.GODI_OGRE_POST_FALLBACK, v.GODI_GROUND_RUBBLE_FALLBACK), (7787, 6926))
        self.assertTrue(set(v.STOCK_GAMEOBJECT_DISPLAYS) >= {7787, 6926})

    def test_no_wrong_look_is_wired_as_any_spell_visual_constant(self):
        wired = {n: x for n, x in self._int_constants().items() if self._table(n) == "spellvisual"}
        for value, why in WRONG_SPELL_VISUALS.items():
            holders = [n for n, x in wired.items() if x == value]
            self.assertEqual(holders, [], f"{value}: {why}")
        for value, allowed in ALLOWED_BY_NAME.items():
            holders = {n for n, x in wired.items() if x == value}
            self.assertTrue(holders <= allowed, (value, holders - allowed))

    def test_every_int_constant_is_in_a_category_tuple_of_its_table(self):
        v = self.v
        known = {
            "spellvisual": set(v.STOCK_SPELL_VISUALS) | set(v.MINTED_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS),
            "creature": (set(v.STOCK_CREATURE_DISPLAYS) | set(v.SHIPPED_CREATURE_DISPLAYS)
                         | set(v.MINTED_CREATURE_DISPLAYS)),
            "gameobject": set(v.STOCK_GAMEOBJECT_DISPLAYS) | set(v.MINTED_GAMEOBJECT_DISPLAYS),
        }
        for name, value in self._int_constants().items():
            table = self._table(name)
            if table in known:
                with self.subTest(name=name, table=table):
                    self.assertIn(value, known[table])

    def test_each_category_holds_the_right_kind_of_id(self):
        v = self.v
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "SHIPPED_SPELL_VISUALS",
                     "SHIPPED_CREATURE_DISPLAYS", "MINTED_SPELL_VISUALS", "MINTED_CREATURE_DISPLAYS",
                     "STOCK_GAMEOBJECT_DISPLAYS", "MINTED_GAMEOBJECT_DISPLAYS"):
            ids = getattr(v, name)
            self.assertEqual(len(ids), len(set(ids)), name)
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "STOCK_GAMEOBJECT_DISPLAYS"):
            self.assertFalse([i for i in getattr(v, name) if i >= 90000], name)
        self.assertFalse(set(v.MINTED_SPELL_VISUALS) & set(v.SHIPPED_SPELL_VISUALS))
        self.assertTrue(all(90000 <= i < 94000 for i in v.SHIPPED_SPELL_VISUALS))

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
                if name.endswith("_FALLBACK"):
                    continue
                with self.subTest(name=name):
                    owners = v.owners_of(name)
                    self.assertTrue(owners, name)
                    self.assertTrue(set(owners) <= set(v.ALL_BOSSES), (name, owners))
                    owned.update(owners)
        self.assertEqual(owned, set(v.ALL_BOSSES))
        for code in v.BOSS_CODES:
            self.assertTrue([n for n in self._int_constants() if n.startswith(f"{code}_")], code)

    def test_every_boss_has_a_wp_and_every_minted_id_has_a_consumer(self):
        v = self.v
        self.assertEqual(set(v.BOSS_WP), set(v.BOSS_CODES.values()))
        self.assertEqual(len(v.ALL_BOSSES), 15)
        consumed = set()
        for name in MINTED_SV_NAMES + ("DISPLAY_BLOOD_POOL", "GODI_OGRE_POST", "GODI_GROUND_RUBBLE"):
            with self.subTest(name=name):
                self.assertTrue(v.owners_of(name), name)
        for name, value in self._int_constants().items():
            if value in v.MINTED_SPELL_VISUALS or value in v.MINTED_CREATURE_DISPLAYS:
                consumed.add(value)
        self.assertEqual(consumed, set(v.MINTED_SPELL_VISUALS) | set(v.MINTED_CREATURE_DISPLAYS))

    def test_every_owners_entry_names_a_real_constant(self):
        for name in self.v.OWNERS:
            self.assertTrue(hasattr(self.v, name), name)

    def test_the_scales_and_helpers(self):
        v = self.v
        self.assertAlmostEqual(v.pool_scale(6.5), 1.0)
        self.assertAlmostEqual(v.disc_scale(4.8), 1.0)
        self.assertAlmostEqual(v.disc_scale(8.0), 1.667, places=3)
        self.assertEqual((v.WEB_SIZE, v.MUG_SIZE), (0.35, 3.0))

    def test_marker_colors_are_bm_colors(self):
        v = self.v
        for name in ("MARKER_DEFAULT", "MARKER_GET_IN", "MARKER_WATER", "MARKER_CHALLENGE_RING", "MARKER_TRIPWIRE"):
            self.assertIn(getattr(v, name), v.BM_COLORS, name)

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
