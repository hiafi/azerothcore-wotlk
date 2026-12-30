"""
Razorfen Downs visuals (Razorfen Downs build, WP V): patch_razorfen_downs_vfx_models.py and
source/npcs/razorfen_downs/_visuals.py.

Covered: every minted id sits inside the `razorfen_downs` reservation (SpellVisual / Kit / EffectName 94140-94169), the
row builders (the strike, the breath, the belch and bone bursts, the ChannelKit strand, the Pounce impact, the two
storms, Death and Decay, the spectre nova, the shadow burst, the Frost Armor State), no creature display, game object
display or sound row minted, a creature_model_info row for the Patron display, the pending SQL on disk equal to what the
script builds (RB-109), the constants module agreeing with the patch script, none of the WRONG looks wired, every int
constant being in a category tuple of its table, the rulings (#31 A, #33 A, #36 A, #37 A) and the stock ids existing in
the working-copy DBCs (when this checkout has one).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_vfx.py
"""

from __future__ import annotations

import importlib.util
import math
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_razorfen_downs_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "razorfen_downs" / "_visuals.py"
PENDING_DIR = TOOL_ROOT.parents[1] / "data" / "sql" / "updates" / "pending_db_world"
REV_FILE = PENDING_DIR / "rev_visuals_razorfen_downs_idol_fire.sql"

# Looks the research had wrong (HANDOFF s3.10 "never wired", VISUALS-REPORT headlines): none of these may be any
# SpellVisual constant except the named ones in ALLOWED_BY_NAME.
WRONG_SPELL_VISUALS = {
    1483: "Flame Breath 9573 unscaled: dragonflamebreath reaches 104 yd (only the scaled SV_BREATH copy is wired)",
    8989: "Flame Strike 36731 unscaled: a 23 yd ground flame (only the scaled SV_STRIKE copy is wired)",
    118: "Slime Pool 66882: a one-shot cloud, not a pool (the Bile pool is the shipped goo 90342)",
    3942: "Pounce 9005: a stun swirl (only the impact copy SV_POUNCE is wired)",
    9490: "stock Blizzard: a dynobject kit, nothing shows on a stalker (SV_STORM_6 / SV_STORM_5)",
    9735: "stock Death and Decay: a dynobject kit (SV_DECAY)",
    124: "stock Frost Armor: no State (SV_FROST_ARMOR)",
    14782: "stock Web Beam: one flash with no channel (SV_STRAND is its ChannelKit copy)",
}
# 963 is Mordresh's own Fire Nova (MO_NOVA) and the Bone Burst fallback; it is WRONG only as Bone Burst itself.
ALLOWED_BY_NAME: dict[int, set[str]] = {}
MINTED_SV_NAMES = ("SV_STRIKE", "SV_BREATH", "SV_BELCH_BURST", "SV_BONE_BURST", "SV_STRAND", "SV_POUNCE", "SV_STORM_6",
                   "SV_STORM_5", "SV_DECAY", "SV_FROST_NOVA_8", "SV_SHADOW_BURST", "SV_FROST_ARMOR")
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("GODI_", "gameobject"), ("SV_", "spellvisual"),
                  ("SHIPPED_", "spellvisual"))


def _visuals():
    spec = importlib.util.spec_from_file_location("razorfen_downs_visuals_under_test", VISUALS_FILE)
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
        reservation = IDS["reservations"]["razorfen_downs"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturedisplayinfo"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturemodeldata"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 94140, "end": 94169})
        self.assertEqual(patch.DISPLAY_BLOCK, {"start": 90400, "end": 90419})
        self.assertNotIn("soundentries", reservation)
        self.assertNotIn("gameobjectdisplayinfo", reservation)

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for _filename, _table, builder, block in patch._BUILDERS:
            for row in builder():
                self.assertTrue(block["start"] <= row["ID"] <= block["end"], (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids(self):
        self.assertEqual([r["ID"] for r in patch.build_spellvisual_rows()], [*range(94140, 94152), 94153])
        kits = [94140, 94141, 94142, 94143, 94144, 94146, 94147, 94148, 94149, 94150, 94151, 94153]
        self.assertEqual([r["ID"] for r in patch.build_kit_rows()], kits)
        self.assertEqual([r["ID"] for r in patch.build_effect_name_rows()],
                         [94140, 94141, 94142, 94143, 94146, 94147, 94148, 94149, 94150])
        self.assertEqual([r["ID"] for r in patch.build_model_attach_rows()], [94141])

    def test_no_display_game_object_or_sound_row_is_minted(self):
        """Every wave unit is a stock display (VR headline 1), the Phylactery is stock GODI 8365 (ruling #36 A) and the
        end NPC is Krasus's stock display at a server scale (ruling #33 A): CDI/CMD 90400-90419 stay held."""
        self.assertEqual(patch.build_creature_model_rows(), [])
        self.assertEqual(patch.build_creature_display_rows(), [])
        names = {b[0] for b in patch._BUILDERS}
        self.assertFalse({"SoundEntries.dbc", "GameObjectDisplayInfo.dbc", "CreatureDisplayInfo.dbc",
                          "CreatureModelData.dbc"} & names)

    @NEEDS_DBC
    def test_the_optional_row_is_not_minted_and_the_spare_ids_stay_free(self):
        """94152 (Frenzy State, optional) is not minted: the stock SV 870 is the Ravenous look."""
        minted = {r["ID"] for _f, _t, builder, _b in patch._BUILDERS for r in builder()}
        self.assertEqual({i for i in minted if i >= 94152}, {94153})
        for filename, table in (("CreatureModelData.dbc", patch.dbcfmt.CREATUREMODELDATA),
                                ("CreatureDisplayInfo.dbc", patch.dbcfmt.CREATUREDISPLAYINFO)):
            rows = [r["ID"] for r in patch.dbcfile.read_dbc(patch.DBC_DIR / filename, table)
                    if 90400 <= r["ID"] <= 90419]
            self.assertEqual(rows, [], filename)


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.sv = _by_id(patch.build_spellvisual_rows())
        self.kit = _by_id(patch.build_kit_rows())
        self.effect = _by_id(patch.build_effect_name_rows())
        self.stock_sv = _dbc("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL)
        self.stock_kit = _dbc("SpellVisualKit.dbc", patch.dbcfmt.SPELLVISUALKIT)
        self.stock_effect = _dbc("SpellVisualEffectName.dbc", patch.dbcfmt.SPELLVISUALEFFECTNAME)

    def _slots(self, row):
        return {k: v for k, v in row.items() if k.endswith("Kit") and v}

    def _scaled(self, effect_id, stock_effect, scale):
        row = self.effect[effect_id]
        self.assertEqual(row["FileName"].lower(), self.stock_effect[stock_effect]["FileName"].lower())
        self.assertAlmostEqual(row["Scale"], scale, places=5)

    def test_the_strike_is_the_flame_strike_ground_flame_at_0_65(self):
        row, stock = self.sv[94140], self.stock_sv[8989]
        self.assertEqual(row["PersistentAreaKit"], 94140)
        self.assertEqual((row["ImpactKit"], row["StateKit"]), (stock["ImpactKit"], stock["StateKit"]))
        self.assertEqual(row["PrecastKit"], 4451)                                  # Fire_Precast_Hand
        self.assertEqual(self.kit[94140]["BaseEffect"], 94140)
        self._scaled(94140, 3381, 0.65)
        self.assertLess(self.effect[94140]["Scale"], self.stock_effect[3381]["Scale"])
        self.assertAlmostEqual(23.0 * 0.65 / 1.5, 10.0, delta=0.5)                 # a 5 yd circle

    def test_the_breath_is_the_dragon_breath_at_0_38_without_the_state(self):
        row = self.sv[94141]
        self.assertEqual(row["CastKit"], 94141)
        self.assertEqual(row["StateKit"], 0)
        self.assertEqual(self.stock_sv[1483]["StateKit"], 235)
        # The invisible stalker's model has no attachment 23 (SpecialEffect_1): the breath hangs on its base (19),
        # pitched down so its axis meets the floor inside the 40 yd cone.
        self.assertEqual(self.kit[94141]["SpecialEffect_1"], 0)
        attach = _by_id(patch.build_model_attach_rows())[94141]
        self.assertEqual((attach["ParentSpellVisualKitID"], attach["SpellVisualEffectNameID"], attach["AttachmentID"]),
                         (94141, 94141, 19))
        reach = (64.26 - 52.8) / math.tan(attach["Pitch"])                         # RazorfenDownsRework.h kIdolMouth
        self.assertTrue(15.0 < reach < 30.0, reach)
        self.assertEqual(self.kit[94141]["AnimID"], self.stock_kit[4450]["AnimID"])
        self.assertEqual(self.kit[94141]["SoundID"], self.stock_kit[4450]["SoundID"])
        self._scaled(94141, 2382, 0.38)
        self.assertAlmostEqual(104.0 * 0.38, 40.0, delta=1.0)                      # ruling #20: 40 yd

    def test_the_flame_spit_is_a_fireball_that_lands_as_a_fire_blast(self):
        row, fireball = self.sv[94153], self.stock_sv[516]
        self.assertEqual((row["HasMissile"], row["MissileModel"]), (1, fireball["MissileModel"]))
        self.assertEqual(self._slots(row), {"ImpactAreaKit": 94153})
        self.assertEqual(self.kit[94153]["WorldEffect"], 3841)
        fire_blast = self.stock_kit[self.stock_sv[143]["ImpactKit"]]                # Fire Blast 2136
        self.assertEqual(self.stock_effect[3841]["FileName"].lower(),
                         self.stock_effect[fire_blast["ChestEffect"]]["FileName"].lower())
        self.assertEqual(self.kit[94153]["SoundID"], fire_blast["SoundID"])

    def test_the_bursts_are_instant_area_copies(self):
        for sv, effect, source_effect, scale in ((94142, 94142, 3031, 0.5), (94143, 94143, 714, 0.45),
                                                 (94150, 94150, 3112, 0.65)):
            with self.subTest(sv=sv):
                self.assertEqual(self._slots(self.sv[sv]), {"InstantAreaKit": sv})
                self.assertEqual(self.kit[sv]["WorldEffect"], effect)
                self._scaled(effect, source_effect, scale)
        self.assertEqual(self.kit[94150]["SoundID"], self.stock_kit[7392]["SoundID"])
        # Bone Burst is smaller than Mordresh's nova (ruling #37 A)
        self.assertLess(self.effect[94143]["Scale"], 0.5)

    def test_the_strand_is_the_web_beam_as_a_channel_kit(self):
        """Ruling #31 A: the stock cast kit (chain 970) moves into a ChannelKit; nothing else plays."""
        row, stock = self.sv[94144], self.stock_sv[14782]
        self.assertEqual(self._slots(row), {"ChannelKit": 94144})
        self.assertEqual(stock["CastKit"], 13648)
        self.assertEqual((row["MissileAttachment"], row["MissileDestinationAttachment"]),
                         (stock["MissileAttachment"], stock["MissileDestinationAttachment"]))
        copy, original = self.kit[94144], self.stock_kit[13648]
        for key in original:
            if key != "ID":
                self.assertEqual(copy[key], original[key], key)                    # the chain row 970 and its flags
        self.assertEqual(copy["CharParamZero_1"], 970.0)

    def test_pounce_is_the_impact_only(self):
        row, stock = self.sv[94145], self.stock_sv[3942]
        self.assertEqual(self._slots(row), {"ImpactKit": stock["ImpactKit"]})      # BloodyExplosion, no StunSwirl
        self.assertEqual(stock["StateKit"], 33)
        self.assertEqual(row["CastKit"], 0)                                        # anim 170 is absent on the models

    def test_the_storms_are_blizzard_spawn_states_of_the_ruled_sizes(self):
        for sv, scale in ((94146, 0.55), (94147, 0.235)):
            with self.subTest(sv=sv):
                self.assertEqual(self._slots(self.sv[sv]), {"StateKit": sv})
                self.assertEqual(self.kit[sv]["BaseEffect"], sv)
                self._scaled(sv, 5721, scale)
        self.assertAlmostEqual(10.7 * self.effect[94146]["Scale"], 6.0, delta=0.3)   # ruling #26: a 6 yd radius
        self.assertAlmostEqual(10.7 * self.effect[94147]["Scale"], 2.5, delta=0.1)   # ruling #25 A: 5 yd across

    def test_death_and_decay_is_a_state_of_the_runes(self):
        self.assertEqual(self._slots(self.sv[94148]), {"StateKit": 94148})
        self._scaled(94148, 3695, 2.1)

    def test_the_spectre_nova_is_frost_nova_at_8_yards_without_the_big_state(self):
        row, stock = self.sv[94149], self.stock_sv[17]
        self.assertEqual(row["PrecastKit"], stock["PrecastKit"])
        self.assertEqual(row["CastKit"], 94149)
        self.assertEqual(row["StateKit"], 0)
        self.assertNotEqual(stock["StateKit"], 0)
        copy, original = self.kit[94149], self.stock_kit[160]
        for key in ("AnimID", "SoundID"):
            self.assertEqual(copy[key], original[key], key)
        self._scaled(94149, 282, 0.62)
        self.assertAlmostEqual(13.0 * self.effect[94149]["Scale"], 8.0, delta=0.3)

    def test_frost_armor_gains_a_lasting_state(self):
        row, stock = self.sv[94151], self.stock_sv[124]
        self.assertEqual(stock["StateKit"], 0)
        self.assertEqual(row["StateKit"], 94151)
        for key in ("PrecastKit", "CastKit", "ImpactKit"):
            self.assertEqual(row[key], stock[key], key)
        self.assertEqual(self.kit[94151]["HeadEffect"], 238)                       # FrostArmor_Low_Head
        self.assertEqual(self.kit[94151]["CharProc_1"], 1)                         # the body tint

    def test_every_slot_names_a_real_kit(self):
        for sv, row in self.sv.items():
            for key, value in row.items():
                if key.endswith("Kit") and value:
                    with self.subTest(sv=sv, slot=key):
                        self.assertTrue(self.kit.get(value) or self.stock_kit.get(value), value)
            self.assertNotIn(sv, WRONG_SPELL_VISUALS)

    def test_every_kit_effect_is_ours_or_stock(self):
        for kit_id, kit in self.kit.items():
            for key, value in kit.items():
                if key.endswith("Effect") and value not in (0, patch.NOFIELD):
                    with self.subTest(kit=kit_id, slot=key):
                        self.assertTrue(value in self.effect or value in self.stock_effect, value)


class SqlTest(unittest.TestCase):
    @NEEDS_DBC
    def test_the_pending_sql_holds_the_server_table_and_the_patron_model_info(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 94140 AND 94153;", sql)
        self.assertNotIn("ON DUPLICATE KEY UPDATE", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "soundentries", "gameobjectdisplayinfo_dbc",
                      "creaturedisplayinfo_dbc", "creaturemodeldata_dbc"):
            self.assertNotIn(table, sql)
        self.assertIn("DELETE FROM `creature_model_info` WHERE `DisplayID` IN (4755);", sql)
        self.assertIn("(4755, 0.348, 1.5, 0, 0)", sql)

    def test_the_patron_model_info_has_a_real_size(self):
        self.assertEqual({row[0] for row in patch.NEW_MODEL_INFO}, {4755})
        for display, radius, reach, _gender, _other in patch.NEW_MODEL_INFO:
            self.assertGreater(radius, 0, display)                                 # RB-10: zero makes it unhittable
            self.assertGreater(reach, 0, display)
        self.assertEqual(patch.NEW_MODEL_INFO[0][1:3], _visuals().PATRON_MODEL_INFO)

    @NEEDS_DBC
    def test_no_value_overflows_a_signed_int_column(self):
        sql = patch.build_pending_sql()
        self.assertNotIn("4294967295", sql)
        self.assertIn(", -1,", sql)

    @NEEDS_DBC
    def test_the_pending_sql_fits_120_columns(self):
        """.editorconfig max_line_length: the generator wraps at ", " (F-1f)."""
        self.assertEqual([n for n, line in enumerate(patch.build_pending_sql().split("\n"), 1) if len(line) > 120], [])

    @NEEDS_DBC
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
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {*range(94140, 94152), 94153})
        self.assertEqual(self.v.MINTED_CREATURE_DISPLAYS, ())
        self.assertEqual(self.v.MINTED_GAMEOBJECT_DISPLAYS, ())

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})

    def test_ruling_picks(self):
        v = self.v
        # #36 A: the Phylactery is stock GODI 8365, else 8122; no new GODI
        self.assertEqual((v.GODI_PHYLACTERY, v.GODI_PHYLACTERY_ALT), (8365, 8122))
        # #37 A: the Captain wears the Horde CTF flag State; Bone Burst is the smaller copy, never SV 963 itself
        self.assertEqual(v.ID_CAPTAIN_FLAG, 6823)
        self.assertEqual(v.MO_BONE_BURST, v.SV_BONE_BURST)
        self.assertNotEqual(v.MO_BONE_BURST, v.MO_NOVA)
        self.assertEqual(v.MARKER_BONE_BURST, "red")
        # #31 A: the strand is the ChannelKit copy
        self.assertEqual(v.TK_STRAND, 94144)
        self.assertEqual(v.TK_POUNCE, 94145)
        # #33 A: Krasus's display at a scale that offsets his 1.9; C (a new CDI) is the fallback and is not minted
        self.assertEqual(v.DISPLAY_END_NPC, 24976)
        self.assertAlmostEqual(v.END_NPC_SCALE * 1.9, 1.0, places=6)
        self.assertEqual(v.MINTED_CREATURE_DISPLAYS, ())

    def test_vr_picks(self):
        v = self.v
        self.assertEqual((v.DISPLAY_PATRON, v.DISPLAY_PATRON_ALT, v.DISPLAY_FLAMECALLER, v.DISPLAY_CAPTAIN),
                         (4755, 4645, 6098, 4758))
        self.assertEqual((v.DISPLAY_CHEF, v.DISPLAY_PLAGUEMAW, v.DISPLAY_ENTRANCE_NPC), (6109, 6124, 15481))
        self.assertEqual((v.CHEF_SCALE, v.PLAGUEMAW_SCALE, v.CHEF_WEAPON_ITEM), (1.6, 1.4, 2827))
        self.assertEqual((v.DISPLAY_TUTENKASH, v.DISPLAY_MORDRESH, v.DISPLAY_GLUTTON), (7845, 8055, 7864))
        self.assertEqual((v.DISPLAY_RAGGLESNOUT, v.DISPLAY_AMNENNAR), (11382, 7971))
        self.assertEqual((v.ID_HOOK, v.ID_DEVOUR, v.ID_BELCH, v.ID_BILE_POOL), (11055, 10890, 7335, 90342))
        self.assertEqual((v.AM_ICE_LANCE, v.AM_VOLLEY, v.AM_WRATH, v.MO_NOVA, v.MO_ON_FIRE),
                         (7906, 2318, 2778, 963, 4101))
        self.assertEqual(v.AM_BLIZZARD, 94146)
        self.assertEqual(v.LC_STORM, 94147)
        self.assertEqual(v.AM_DECAY, 94148)

    def test_the_fallbacks_are_stock_or_shipped(self):
        v = self.v
        known = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        fallbacks = {n: x for n, x in vars(v).items() if n.startswith("SV_") and n.endswith("_FALLBACK")}
        self.assertTrue(fallbacks)
        for name, value in fallbacks.items():
            with self.subTest(name=name):
                self.assertIn(value, known)
                self.assertNotIn(value, WRONG_SPELL_VISUALS)
        # the minted looks whose stock row is WRONG have none: the BM shape is the truth
        for name in ("SV_STRIKE", "SV_BREATH", "SV_STRAND", "SV_POUNCE", "SV_STORM_6", "SV_STORM_5", "SV_DECAY"):
            self.assertFalse(hasattr(v, f"{name}_FALLBACK"), name)

    def test_no_wrong_look_is_wired_as_any_spell_visual_constant(self):
        wired = {n: x for n, x in self._int_constants().items() if self._table(n) == "spellvisual"}
        for value, why in WRONG_SPELL_VISUALS.items():
            holders = {n for n, x in wired.items() if x == value}
            self.assertEqual(holders, ALLOWED_BY_NAME.get(value, set()), f"{value}: {why}")

    def test_every_int_constant_is_in_a_category_tuple_of_its_table(self):
        v = self.v
        known = {
            "spellvisual": set(v.STOCK_SPELL_VISUALS) | set(v.MINTED_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS),
            "creature": set(v.STOCK_CREATURE_DISPLAYS) | set(v.SHIPPED_CREATURE_DISPLAYS),
            "gameobject": set(v.STOCK_GAMEOBJECT_DISPLAYS) | set(v.SHIPPED_GAMEOBJECT_DISPLAYS),
        }
        for name, value in self._int_constants().items():
            table = self._table(name)
            if table in known and name not in ("CHEF_WEAPON_ITEM",):
                with self.subTest(name=name, table=table):
                    self.assertIn(value, known[table])

    def test_each_category_holds_the_right_kind_of_id(self):
        v = self.v
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "SHIPPED_SPELL_VISUALS",
                     "MINTED_SPELL_VISUALS", "STOCK_GAMEOBJECT_DISPLAYS"):
            ids = getattr(v, name)
            self.assertEqual(len(ids), len(set(ids)), name)
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "STOCK_GAMEOBJECT_DISPLAYS"):
            self.assertFalse([i for i in getattr(v, name) if i >= 90000], name)
        self.assertFalse(set(v.MINTED_SPELL_VISUALS) & set(v.SHIPPED_SPELL_VISUALS))

    def test_every_boss_has_constants_and_every_minted_look_has_a_consumer(self):
        v = self.v
        for code in v.BOSS_CODES:
            self.assertTrue([n for n in self._int_constants() if n.startswith(f"{code}_")], code)
        consumed = {value for name, value in self._int_constants().items()
                    if name.startswith(tuple(f"{code}_" for code in v.BOSS_CODES)) and "_FALLBACK" not in name}
        for value in v.MINTED_SPELL_VISUALS:
            with self.subTest(value=value):
                self.assertIn(value, consumed)

    def test_shipped_ids_are_in_the_working_copy_ranges(self):
        for value in self.v.SHIPPED_SPELL_VISUALS:
            self.assertGreaterEqual(value, 90000)

    def test_marker_colors_are_bm_colors(self):
        v = self.v
        for name in ("MARKER_DEFAULT", "MARKER_GET_IN", "MARKER_LINGERING", "MARKER_BONE_BURST",
                     "TK_STRAND_LINE_COLOR"):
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


@unittest.skipUnless(_has_working_copy(), "no model-visual-dbc working copy in this checkout")
class StockExistsTest(unittest.TestCase):
    """Against the hand-maintained working copy, when this checkout has one (var/ is gitignored)."""

    def test_every_stock_and_shipped_id_exists_and_nothing_collides(self):
        self.assertTrue(patch.check_stock_ids())
        patch.check_no_collisions()

    def test_the_end_npc_display_is_krasus_at_1_9(self):
        rows = _dbc("CreatureDisplayInfo.dbc", patch.dbcfmt.CREATUREDISPLAYINFO)
        self.assertAlmostEqual(rows[24976]["CreatureModelScale"], 1.9, places=4)


if __name__ == "__main__":
    unittest.main()
