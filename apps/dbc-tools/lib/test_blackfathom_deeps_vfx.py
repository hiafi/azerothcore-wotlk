"""
Blackfathom Deeps visuals (Blackfathom Deeps build, WP V): patch_blackfathom_deeps_vfx_models.py and
source/npcs/blackfathom_deeps/_visuals.py.

Covered: every minted id sits inside the `blackfathom_deeps` reservation (SpellVisual / Kit / EffectName 94110-94139,
CreatureModelData / CreatureDisplayInfo 90730-90739), the row builders (the flood, the two bubbles, the 1.6 spout, the
geyser, the shell, the 0.5 nova, the black-fog murk, the rod, the net unit and the two pufferfish skins), no game object
or sound row minted (ruling #28 A), at most four new looks, a creature_model_info row for every minted display after
its display row (RB skill rule 5), the pending SQL on disk equal to what the script builds (RB-109), the constants
module agreeing with the patch script, none of the WRONG looks wired as an id, every int constant being in a category
tuple of its table, an owner for every id name, and the stock ids existing in the working-copy DBCs (when this
checkout has one).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_vfx.py
"""

from __future__ import annotations

import importlib.util
import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_blackfathom_deeps_vfx_models as patch  # noqa: E402
from lib import m2_patch, source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps" / "_visuals.py"
REV_FILE = TOOL_ROOT.parents[1] / "data" / "sql" / "updates" / "pending_db_world" / "rev_visuals_blackfathom_deeps.sql"

# Looks the research had wrong (HANDOFF s3.10 "never wired", VISUALS-REPORT flags): none of these may be any
# SpellVisual constant except the named ones in ALLOWED_BY_NAME.
WRONG_SPELL_VISUALS = {
    6779: "Tidal Wave 37730: a frost breath and an ice impact, nothing travels or lasts",
    7678: "Overload 29768: a 0.35-scale chest impact",
    13035: "Overload 61869: a channel beam",
    633: "Water Breathing 7178: a potion drink, not a pool aura",
    8669: "Spout 37433 at stock size: WaterLiquidBreath x3 draws 62 yd (only the scaled SV_SPOUT copy is wired)",
    3783: "Threshalisk Charge 35385 as the rush: a charge trail plus a stun swirl",
    8750: "Rush 37359 as the rush: the same cast kit with a Sap head",
    2619: "Corrosive Acid Breath: Razorfen Downs's donor (use SHIPPED_ACID_CONE 94052)",
    87: "Sleep: animation only, never wire its State",
}
ALLOWED_BY_NAME: dict[int, set[str]] = {}
# The minted SpellVisual constants of the script and their `_visuals.py` names (all the same).
MINTED_SV_NAMES = ("SV_SWELL_FLOOD", "SV_SURGE", "SV_SPAT_SPLASH", "SV_SPAT_BUBBLE", "SV_CALM_ROCK", "SV_PATCH_BUBBLE",
                   "SV_SPOUT", "SV_GEYSER", "SV_SHELL", "SV_OVERLOAD", "SV_MURK")
MINTED_DISPLAY_NAMES = ("DISPLAY_ROD", "DISPLAY_NET", "DISPLAY_PUFFER", "DISPLAY_PUFFER_RED")
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("GODI_", "gameobject"), ("SV_", "spellvisual"),
                  ("SHIPPED_", "spellvisual"))


def _visuals():
    spec = importlib.util.spec_from_file_location("blackfathom_deeps_visuals_under_test", VISUALS_FILE)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _has_working_copy() -> bool:
    return (patch.DBC_DIR / "SpellVisual.dbc").is_file()


NEEDS_DBC = unittest.skipUnless(_has_working_copy(), "no model-visual-dbc working copy in this checkout")


def _by_id(rows):
    return {r["ID"]: r for r in rows}


def _dbc(name, table):
    return _by_id(patch.dbcfile.read_dbc(patch.DBC_DIR / name, table))


class IdBlockTest(unittest.TestCase):
    def test_the_script_blocks_are_the_reservation(self):
        reservation = IDS["reservations"]["blackfathom_deeps"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturedisplayinfo"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturemodeldata"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 94110, "end": 94139})
        self.assertEqual(patch.DISPLAY_BLOCK, {"start": 90730, "end": 90739})
        self.assertNotIn("soundentries", reservation)
        self.assertNotIn("gameobjectdisplayinfo", reservation)

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for _filename, _table, builder, block in patch._BUILDERS:
            for row in builder():
                self.assertTrue(block["start"] <= row["ID"] <= block["end"], (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids(self):
        self.assertEqual([r["ID"] for r in patch.build_spellvisual_rows()], list(range(94110, 94121)))
        self.assertEqual([r["ID"] for r in patch.build_kit_rows()], [94110, 94114, 94115, 94116, 94117, 94118, 94119,
                                                                    94120])
        self.assertEqual([r["ID"] for r in patch.build_effect_name_rows()],
                         [94110, 94114, 94115, 94116, 94117, 94118, 94119, 94120])
        self.assertEqual([r["ID"] for r in patch.build_creature_model_rows()], [90730, 90731, 90732])
        self.assertEqual([r["ID"] for r in patch.build_creature_display_rows()], [90730, 90731, 90732, 90733])

    def test_no_game_object_or_sound_row_is_minted(self):
        """Ruling #28 A: no new GODI (the Reliquary is stock 6419); every sound rides a stock kit."""
        names = {b[0] for b in patch._BUILDERS}
        self.assertFalse({"SoundEntries.dbc", "GameObjectDisplayInfo.dbc"} & names)
        text = Path(patch.__file__).read_text(encoding="utf-8").split('"""', 2)[2]
        for word in ("build_gameobject_display_rows", "SOUNDENTRIES"):
            self.assertNotIn(word, text)

    @NEEDS_DBC
    def test_at_most_four_new_looks_and_the_spare_ids_stay_free(self):
        looks = {r["ModelID"] for r in patch.build_creature_display_rows()}
        self.assertLessEqual(len(patch.build_creature_display_rows()), 4)
        self.assertEqual(looks, {90730, 90731, 90732})
        for filename, table in (("CreatureModelData.dbc", patch.dbcfmt.CREATUREMODELDATA),
                                ("CreatureDisplayInfo.dbc", patch.dbcfmt.CREATUREDISPLAYINFO)):
            rows = [r["ID"] for r in patch.dbcfile.read_dbc(patch.DBC_DIR / filename, table)
                    if 90734 <= r["ID"] <= 90739]
            self.assertEqual(rows, [], filename)

    @NEEDS_DBC
    def test_the_optional_rows_are_not_minted(self):
        """94121-94139 stay free: the shipped fallbacks stand until the playtest says otherwise."""
        minted = {r["ID"] for _f, _t, builder, _b in patch._BUILDERS[:3] for r in builder()}
        self.assertFalse({i for i in minted if i >= 94121})


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.sv = _by_id(patch.build_spellvisual_rows())
        self.kit = _by_id(patch.build_kit_rows())
        self.effect = _by_id(patch.build_effect_name_rows())
        self.stock_sv = _dbc("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL)
        self.stock_kit = _dbc("SpellVisualKit.dbc", patch.dbcfmt.SPELLVISUALKIT)

    def _slots(self, row):
        return {k: v for k, v in row.items() if k.endswith("Kit") and v}

    def test_the_flood_is_the_ascension_wave_at_0_7(self):
        self.assertEqual(self._slots(self.sv[94110]), {"StateKit": 94110})
        self.assertEqual(self.kit[94110]["BaseEffect"], 94110)
        self.assertEqual(self.effect[94110]["FileName"].lower(), "spells\\8fx_generic_water_wave_state.mdx")
        self.assertAlmostEqual(self.effect[94110]["Scale"], 0.7, places=5)
        shipped = _dbc("SpellVisualEffectName.dbc", patch.dbcfmt.SPELLVISUALEFFECTNAME)[94001]
        self.assertLess(self.effect[94110]["Scale"], shipped["Scale"])           # smaller than SV 94001's 1.5

    def test_the_surge_is_the_tidal_wave_missile_without_the_ice_impact(self):
        stock, row = self.stock_sv[13223], self.sv[94111]
        self.assertEqual(row["ImpactKit"], 0)
        for key in ("PrecastKit", "CastKit", "HasMissile", "MissileModel", "MissileMotion"):
            if key in stock:
                self.assertEqual(row[key], stock[key], key)
        self.assertEqual(row["MissileModel"], 3541)                               # Wave_Water

    def test_spat_back_is_the_water_spout_splash_and_the_bubble_state(self):
        splash, bubble = self.sv[94112], self.sv[94113]
        self.assertEqual(self._slots(splash), {"InstantAreaKit": 9281})           # waterelemental_impact_base
        self.assertEqual(self._slots(bubble), {"StateKit": 7454})                 # WaterBubble on the chest
        self.assertEqual(bubble["PrecastKit"] | bubble["CastKit"] | bubble["ImpactKit"], 0)

    def test_the_bubbles_are_the_stock_water_bubble_at_a_smaller_scale(self):
        for sv, scale, yards in ((94114, 1.0, 3.9), (94115, 0.8, 3.1)):
            with self.subTest(sv=sv):
                self.assertEqual(self._slots(self.sv[sv]), {"StateKit": sv})
                self.assertEqual(self.kit[sv]["ChestEffect"], sv)
                self.assertEqual(self.effect[sv]["FileName"].lower(), "spells\\waterbubble.mdx")
                self.assertAlmostEqual(self.effect[sv]["Scale"], scale, places=5)
                self.assertAlmostEqual(self.effect[sv]["Scale"] * 7.8 / 2.0, yards, delta=0.1)   # 7.8 yd at 2.0

    def test_the_spout_is_the_water_breath_at_1_6_not_62_yards(self):
        stock = self.stock_sv[8669]
        row = self.sv[94116]
        self.assertEqual(row["CastKit"], 94116)
        # R-1-LOOT M1: the 16 s jet is a long DUMMY aura, so the same kit is the State (a CastKit alone plays once)
        self.assertEqual(row["StateKit"], 94116)
        self.assertEqual(stock["StateKit"], 0)
        self.assertEqual(row["ImpactKit"], stock["ImpactKit"])
        self.assertEqual(self.kit[94116]["BreathEffect"], 94116)
        self.assertEqual(self.kit[94116]["SoundID"], self.stock_kit[7451]["SoundID"])
        self.assertEqual(self.effect[94116]["FileName"].lower(), "spells\\waterliquidbreath.mdx")
        self.assertAlmostEqual(self.effect[94116]["Scale"], 1.6, places=5)
        self.assertEqual(self.stock_kit[7451]["BreathEffect"], 3392)               # the x3 stock breath it replaces

    def test_the_geyser_is_an_instant_area_at_0_7(self):
        self.assertEqual(self._slots(self.sv[94117]), {"InstantAreaKit": 94117})
        self.assertEqual(self.kit[94117]["WorldEffect"], 94117)
        self.assertEqual(self.effect[94117]["FileName"].lower(), "spells\\8fx_generic_water_geyser_impact.mdx")
        self.assertAlmostEqual(self.effect[94117]["Scale"], 0.7, places=5)

    def test_the_shell_is_the_shell_shield_at_2_7(self):
        self.assertEqual(self._slots(self.sv[94118]), {"StateKit": 94118})
        self.assertEqual(self.kit[94118]["BaseEffect"], 94118)
        self.assertEqual(self.kit[94118]["SoundID"], 3660)
        self.assertEqual(self.effect[94118]["FileName"].lower(), "spells\\shellshield_state_base.mdx")
        self.assertAlmostEqual(self.effect[94118]["Scale"], 2.7, places=5)

    def test_the_overload_is_the_lightning_nova_at_0_5(self):
        stock = self.stock_sv[10650]
        row = self.sv[94119]
        self.assertEqual(row["PrecastKit"], stock["PrecastKit"])
        self.assertEqual(row["CastKit"], 94119)
        copy = self.kit[94119]
        for key in ("AnimID", "SoundID", "LeftHandEffect", "RightHandEffect"):
            self.assertEqual(copy[key], self.stock_kit[9801][key], key)
        self.assertEqual(copy["ChestEffect"], 94119)
        self.assertEqual(self.effect[94119]["FileName"].lower(), "spells\\lightning_ring_nova.mdx")
        self.assertAlmostEqual(self.effect[94119]["Scale"], 0.5, places=5)
        self.assertAlmostEqual(15.5 * self.effect[94119]["Scale"], 8.0, delta=0.5)   # an 8 yd circle

    def test_the_murk_is_a_black_fog_state(self):
        self.assertEqual(self._slots(self.sv[94120]), {"StateKit": 94120})
        self.assertEqual(self.kit[94120]["BaseEffect"], 94120)
        self.assertEqual(self.effect[94120]["FileName"].lower(), "spells\\blackradiationfog.mdx")
        self.assertAlmostEqual(self.effect[94120]["Scale"], 3.0, places=5)

    def test_the_minted_rows_do_not_use_the_wrong_looks(self):
        for sv, row in self.sv.items():
            for key, value in row.items():
                if key.endswith("Kit") and value:
                    kit = self.kit.get(value) or self.stock_kit[value]
                    self.assertTrue(kit, (sv, key))
            self.assertNotIn(sv, WRONG_SPELL_VISUALS)

    def test_the_displays(self):
        models = _by_id(patch.build_creature_model_rows())
        displays = _by_id(patch.build_creature_display_rows())
        self.assertEqual(models[90730]["ModelName"].lower(),
                         "world\\generic\\passivedoodads\\weapons\\naga_trident.mdx")
        self.assertEqual(models[90731]["ModelName"].lower(), "spells\\net_state.mdx")
        self.assertEqual(models[90732]["ModelName"].lower(), "spells\\pufferfish.mdx")
        self.assertGreater(models[90730]["CollisionHeight"], 2.0)
        self.assertEqual([displays[i]["ModelID"] for i in (90730, 90731, 90732, 90733)],
                         [90730, 90731, 90732, 90732])
        self.assertEqual(displays[90732]["TextureVariation_1"], "pufferfish_green")
        self.assertEqual(displays[90733]["TextureVariation_1"], "pufferfish_red")
        for i, row in displays.items():
            self.assertEqual(row["CreatureModelAlpha"], 255, i)
        self.assertAlmostEqual(displays[90732]["CreatureModelScale"], 0.3, places=5)
        self.assertAlmostEqual(displays[90733]["CreatureModelScale"], 0.3, places=5)
        self.assertAlmostEqual(displays[90730]["CreatureModelScale"], 1.0, places=5)


class AssetTest(unittest.TestCase):
    def test_the_assets_are_the_pufferfish_files_from_patch_cp(self):
        self.assertEqual({a for a, _, _ in patch.SPELLS_ASSETS}, {"patch-CP"})
        self.assertEqual(sorted(n for _, _, n in patch.SPELLS_ASSETS),
                         ["pufferfish.m2", "pufferfish00.skin", "pufferfish_green.blp", "pufferfish_red.blp"])
        for _a, path, name in patch.SPELLS_ASSETS:
            self.assertTrue(path.startswith("creature/pufferfish/"), path)
            self.assertEqual(Path(path).name, name)
        textures = {Path(n).stem for _, _, n in patch.SPELLS_ASSETS if n.endswith(".blp")}
        self.assertEqual(textures, {patch.PUFFER_SKIN_GREEN, patch.PUFFER_SKIN_RED})
        # the skin file is named after the model (`<model>00.skin`), the way the client finds it
        self.assertIn(f"{patch.MODEL_PUFFER}00.skin", [n for _, _, n in patch.SPELLS_ASSETS])

    def test_the_model_skins_its_texture_through_the_display_row_when_the_asset_is_here(self):
        path = patch.SPELLS_DIR / "pufferfish.m2"
        if not path.is_file():
            self.skipTest("the pufferfish is not extracted in this checkout (--extract)")
        data = path.read_bytes()
        count, offset = struct.unpack_from("<II", data, m2_patch.OFS_TEXTURES)
        self.assertEqual(count, 1)
        texture_type, _flags, name_length, _name_offset = struct.unpack_from("<IIII", data, offset)
        self.assertEqual(texture_type, m2_patch.TEXTURE_TYPE_SKIN1)                # named by TextureVariation_1
        self.assertEqual(name_length, 0)


@NEEDS_DBC
class SqlTest(unittest.TestCase):
    def test_the_pending_sql_holds_the_server_tables_and_the_model_info_after_the_displays(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 94110 AND 94120;", sql)
        self.assertIn("DELETE FROM `creaturemodeldata_dbc` WHERE `ID` BETWEEN 90730 AND 90732;", sql)
        self.assertIn("DELETE FROM `creaturedisplayinfo_dbc` WHERE `ID` BETWEEN 90730 AND 90733;", sql)
        self.assertNotIn("ON DUPLICATE KEY UPDATE", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "soundentries", "gameobjectdisplayinfo_dbc"):
            self.assertNotIn(table, sql)
        self.assertLess(sql.index("INSERT INTO `creaturedisplayinfo_dbc`"),
                        sql.index("INSERT INTO `creature_model_info`"))

    def test_every_minted_display_has_a_model_info_row_with_a_real_size(self):
        info = {row[0]: row for row in patch.NEW_MODEL_INFO}
        self.assertEqual(set(info), {r["ID"] for r in patch.build_creature_display_rows()})
        for display, radius, reach, _gender, _other in info.values():
            self.assertGreater(radius, 0, display)                                 # RB-10: zero makes it unhittable
            self.assertGreater(reach, 0, display)
        sql = patch.build_pending_sql()
        for display, radius, reach, gender, other in info.values():
            self.assertIn(f"({display}, {radius}, {reach}, {gender}, {other})", sql)

    def test_no_value_overflows_a_signed_int_column(self):
        sql = patch.build_pending_sql()
        self.assertNotIn("4294967295", sql)
        self.assertIn(", -1,", sql)

    def test_the_rev_on_disk_is_what_the_script_builds(self):
        """RB-109: the migration the deploy applies is the file on disk, so compare the file, not a private copy."""
        self.assertTrue(REV_FILE.is_file(), REV_FILE)
        self.assertEqual(REV_FILE.read_text(encoding="utf-8"), patch.build_pending_sql())


class ConstantsTest(unittest.TestCase):
    def setUp(self):
        self.v = _visuals()

    def _int_constants(self):
        return {n: v for n, v in vars(self.v).items() if n.isupper() and type(v) is int and not n.startswith("_")}

    def _table(self, name):
        if name.endswith("_DISPLAY") and name.startswith("SHIPPED_"):
            return "creature"
        if name.startswith("SHIPPED_") and name.endswith("_GODI"):
            return "gameobject"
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
        for name, script_name in zip(MINTED_DISPLAY_NAMES, ("CDI_ROD", "CDI_NET", "CDI_PUFFER", "CDI_PUFFER_RED")):
            with self.subTest(name=name):
                self.assertEqual(getattr(self.v, name), getattr(patch, script_name))
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), set(range(94110, 94121)))
        self.assertEqual(self.v.MINTED_GAMEOBJECT_DISPLAYS, ())
        self.assertEqual(set(self.v.MINTED_CREATURE_DISPLAYS), set(range(90730, 90734)))
        self.assertEqual(self.v.PUFFER_DISPLAY_SCALE, patch.PUFFER_MODEL_SCALE)

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})
        self.assertEqual(set(self.v.MINTED_CREATURE_DISPLAYS), {r["ID"] for r in patch.build_creature_display_rows()})

    def test_ruling_28_a_the_picks(self):
        v = self.v
        self.assertEqual((v.GODI_RELIQUARY, v.GODI_RELIQUARY_ALT), (6419, 6420))      # the stock Twilight Tablet
        self.assertEqual(v.SV_MURK_FALLBACK, 90559)                                    # the ruled reuse stays
        self.assertEqual((v.DISPLAY_PUFFER, v.DISPLAY_PUFFER_RED, v.DISPLAY_ROD, v.DISPLAY_NET),
                         (90732, 90733, 90730, 90731))
        self.assertEqual((v.DISPLAY_SHAMAN, v.DISPLAY_MORRIDUNE), (20004, 5465))       # no new look for the shaman

    def test_vr_picks(self):
        v = self.v
        self.assertEqual((v.DISPLAY_BARON, v.DISPLAY_GHAMOORA, v.DISPLAY_SAREVESS, v.DISPLAY_GELIHAST),
                         (110, 5027, 4979, 1773))
        self.assertEqual((v.DISPLAY_LORGUS, v.DISPLAY_KELRIS, v.DISPLAY_SERRAKIS, v.DISPLAY_AKUMAI),
                         (12822, 4939, 1816, 2837))
        self.assertEqual((v.SA_BEAM, v.SA_TORNADO, v.SA_FORKED, v.SA_CHILLED), (8371, 94000, 944, 675))
        self.assertEqual((v.GE_NET, v.GE_NET_THROW, v.GE_SPEAR, v.GE_MENDING), (683, 10362, 15424, 5939))
        self.assertEqual((v.LJ_STATIC, v.LJ_STRIKE, v.LJ_GROUNDED), (7867, 90702, 90956))
        self.assertEqual((v.SE_CHARGE, v.SE_BLEED, v.SE_BREATH_AURA), (867, 376, 8399))
        self.assertEqual((v.AK_BLAST, v.AK_CORROSION, v.AK_SPIT, v.AK_SEEP), (94052, 835, 90750, 94007))
        self.assertEqual((v.DISPLAY_VOIDSPAWN, v.DISPLAY_WATER_ORB, v.DISPLAY_WAKING_NIGHTMARE), (18366, 20782, 20594))

    def test_every_minted_visual_has_a_stock_or_shipped_fallback_except_the_spout(self):
        v = self.v
        known = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        for name in MINTED_SV_NAMES:
            if name == "SV_SPOUT":
                self.assertFalse(hasattr(v, "SV_SPOUT_FALLBACK"))                      # the K line is the truth
                continue
            with self.subTest(name=name):
                self.assertIn(getattr(v, f"{name}_FALLBACK"), known)

    def test_no_wrong_look_is_wired_as_any_spell_visual_constant(self):
        wired = {n: x for n, x in self._int_constants().items() if self._table(n) == "spellvisual"}
        for value, why in WRONG_SPELL_VISUALS.items():
            holders = {n for n, x in wired.items() if x == value}
            self.assertEqual(holders, ALLOWED_BY_NAME.get(value, set()), f"{value}: {why}")

    def test_every_int_constant_is_in_a_category_tuple_of_its_table(self):
        v = self.v
        known = {
            "spellvisual": set(v.STOCK_SPELL_VISUALS) | set(v.MINTED_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS),
            "creature": (set(v.STOCK_CREATURE_DISPLAYS) | set(v.SHIPPED_CREATURE_DISPLAYS)
                         | set(v.MINTED_CREATURE_DISPLAYS)),
            "gameobject": (set(v.STOCK_GAMEOBJECT_DISPLAYS) | set(v.MINTED_GAMEOBJECT_DISPLAYS)
                           | set(v.SHIPPED_GAMEOBJECT_DISPLAYS)),
        }
        for name, value in self._int_constants().items():
            table = self._table(name)
            if table in known:
                with self.subTest(name=name, table=table):
                    self.assertIn(value, known[table])

    def test_each_category_holds_the_right_kind_of_id(self):
        v = self.v
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "SHIPPED_SPELL_VISUALS",
                     "SHIPPED_CREATURE_DISPLAYS", "MINTED_SPELL_VISUALS", "STOCK_GAMEOBJECT_DISPLAYS"):
            ids = getattr(v, name)
            self.assertEqual(len(ids), len(set(ids)), name)
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "STOCK_GAMEOBJECT_DISPLAYS"):
            self.assertFalse([i for i in getattr(v, name) if i >= 90000], name)
        self.assertFalse(set(v.MINTED_SPELL_VISUALS) & set(v.SHIPPED_SPELL_VISUALS))
        self.assertFalse(set(v.MINTED_CREATURE_DISPLAYS) & set(v.SHIPPED_CREATURE_DISPLAYS))

    def test_the_shipped_names_are_all_in_the_shipped_tuples(self):
        v = self.v
        for name, value in self._int_constants().items():
            if name.startswith("SHIPPED_"):
                table = self._table(name)
                shipped = {"creature": v.SHIPPED_CREATURE_DISPLAYS, "gameobject": v.SHIPPED_GAMEOBJECT_DISPLAYS,
                           "spellvisual": v.SHIPPED_SPELL_VISUALS}[table]
                self.assertIn(value, shipped, name)

    def test_every_id_name_has_an_owner_and_every_boss_has_constants(self):
        v = self.v
        owned = set()
        for name in self._int_constants():
            if name.startswith(("DISPLAY_", "GODI_", "SV_", "SHIPPED_")) or name.startswith(
                    tuple(f"{code}_" for code in v.BOSS_CODES)):
                if "_FALLBACK" in name or name in v.NOT_SPELL_VISUAL_NAMES:
                    continue
                with self.subTest(name=name):
                    owners = v.owners_of(name)
                    self.assertTrue(owners, name)
                    self.assertTrue(set(owners) <= set(v.ALL_OWNERS), (name, owners))
                    owned.update(owners)
        self.assertEqual(owned, set(v.ALL_OWNERS))
        for code in v.BOSS_CODES:
            self.assertTrue([n for n in self._int_constants() if n.startswith(f"{code}_")], code)

    def test_every_minted_id_has_a_consumer(self):
        v = self.v
        consumed = {value for name, value in self._int_constants().items() if "_FALLBACK" not in name
                    and not name.startswith(("SV_", "MINTED_")) and name not in MINTED_DISPLAY_NAMES}
        for value in (*v.MINTED_SPELL_VISUALS, *v.MINTED_CREATURE_DISPLAYS):
            with self.subTest(value=value):
                self.assertIn(value, consumed)

    def test_the_murk_is_worn_by_serrakis_and_the_void(self):
        # R-1-LOOT N2: Void Cloud 221487 and Reliquary's Rite 221495 consume SV_MURK, so The Void owns it too
        self.assertEqual(set(self.v.owners_of("SV_MURK")), {"Serra'kis", "The Void"})

    def test_every_owners_entry_names_a_real_constant(self):
        for name in self.v.OWNERS:
            self.assertTrue(hasattr(self.v, name), name)

    def test_the_scales_and_helpers(self):
        v = self.v
        self.assertAlmostEqual(v.disc_scale(4.8), 1.0)
        self.assertAlmostEqual(v.disc_scale(9.6), 2.0)
        self.assertEqual((v.BARON_SCALE, v.GHAMOORA_SCALE, v.AKUMAI_SCALE), (5.0, 3.0, 2.0))

    def test_marker_colors_are_bm_colors(self):
        v = self.v
        for name in ("MARKER_DEFAULT", "MARKER_GET_IN", "MARKER_LINGERING"):
            self.assertIn(getattr(v, name), v.BM_COLORS, name)
        self.assertEqual(len({v.MARKER_DEFAULT, v.MARKER_GET_IN, v.MARKER_LINGERING}), 3)

    def test_the_constants_module_is_skipped_by_the_package_loader(self):
        self.assertTrue(VISUALS_FILE.name.startswith("_"))


class StyleTest(unittest.TestCase):
    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in (Path(patch.__file__), Path(__file__), VISUALS_FILE):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
                self.assertNotIn(chr(0x2014), line, f"{path.name}:{number} em dash")


@unittest.skipUnless(_has_working_copy(), "no model-visual-dbc working copy in this checkout")
class StockExistsTest(unittest.TestCase):
    """Against the hand-maintained working copy, when this checkout has one (var/ is gitignored)."""

    def test_every_stock_and_shipped_id_exists_and_nothing_collides(self):
        self.assertTrue(patch.check_stock_ids())
        patch.check_no_collisions()


if __name__ == "__main__":
    unittest.main()
