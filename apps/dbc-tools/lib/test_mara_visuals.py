"""
Maraudon visuals (Maraudon build, WP V): patch_maraudon_vfx_models.py and source/npcs/maraudon/_visuals.py.

Covered: every minted id sits inside the `maraudon` reservation (SpellVisual / Kit / EffectName / ModelAttach
94170-94209, CDI/CMD 90420-90423), the row builders (the 21 looks of VISUALS-REPORT Part 2 and the four doodad
displays), the anim-32 copies, the Dragon Gun and boulder-mark attaches, the donors Sunken Temple keeps (SV 247 and
8455) not wired, no game object display or sound minted, creature_model_info rows for the four displays, the pending
SQL on disk equal to what the script builds (RB-109), the constants module agreeing with the patch script and with the
local names the built boss files carry, none of the WRONG looks wired, every int constant being in a category tuple of
its table, and the stock ids existing in the working-copy DBCs (when this checkout has one).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_visuals.py
"""

from __future__ import annotations

import ast
import importlib.util
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_maraudon_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
NPC_DIR = TOOL_ROOT / "source" / "npcs" / "maraudon"
VISUALS_FILE = NPC_DIR / "_visuals.py"
REV_FILE = TOOL_ROOT.parents[1] / "data" / "sql" / "updates" / "pending_db_world" / "rev_visuals_maraudon.sql"

# Looks the research had wrong (VISUALS-REPORT flags 1-14, 16): none of these may be any SpellVisual constant.
WRONG_SPELL_VISUALS = {
    14860: "Slime Puddle: a 47.8 yd mesh (the shipped goo 90342/90343 is the puddle)",
    1164: "Smoke Cloud: one-shot (SV_SMOKE_CLOUD is the State)",
    2355: "War Stomp: carries a StunSwirl State (the shipped 90752)",
    148: "Bomb: a StunSwirl (SV_BOMB)",
    12861: "Flash Bomb: a Fear State (SV_FLASH is the copy without it)",
    2857: "Dragon Gun: 12.5 yd (SV_DRAGON_GUN is the 1.6 copy)",
    672: "Trample: only a shout ring (SV 867)",
    11917: "Cosmetic Chains: 0.13 yd (the shipped 90704)",
    11142: "Storm of Grief: a ground portal (the shipped 90554)",
    366: "Stoneskin: a holy glow (the shipped 90956)",
    1283: "Tranquility: an 18 yd healing area (SV 11144)",
    6259: "Dust Field: one-shot (SV_DUST_FIELD)",
    1506: "Theradras Boulder: 0.5 yd (SV_BOULDER_LAND)",
    9256: "Razorlash Lash: a black smoky beam to the target only (the vine channel 94006)",
    8455: "Cave In: a Sunken Temple donor (SV_LANE_DUST)",
    247: "Repulsive Gaze: a Sunken Temple donor (SV_GAZE)",
    16100: "Shoot: no projectile (SV 567)",
    6199: "Avalanche: a StunSwirl State (SV_AVALANCHE)",
    5724: "Cannibalize: a Sunken Temple donor",
}
WRONG_DISPLAYS = {15435: "Fiery Boulder display: InvisibleMan", 12310: None}
MINTED_SV_NAMES = ("SV_SMOKE_CLOUD", "SV_SHED_LAND", "SV_REAP", "SV_TWISTED_BEAM", "SV_WRATH", "SV_ROOTS", "SV_FORCES",
                   "SV_AVALANCHE", "SV_LANE_DUST", "SV_BOULDER_BODY", "SV_BOMB", "SV_FLASH", "SV_DRAGON_GUN",
                   "SV_MINE_GLOW", "SV_MINE_FURROW", "SV_BOULDER_MARK", "SV_BOULDER_LAND", "SV_DUST_FIELD",
                   "SV_DUST_DEVIL", "SV_STONE_CRUST", "SV_GAZE")
MINTED_CDI_NAMES = ("CDI_PILLAR", "CDI_STUMP", "CDI_MINE_MOUND", "CDI_WAR_STANDARD")
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("CDI_", "creature"), ("SV_", "spellvisual"), ("SHIPPED_", "spellvisual"))

# Local names the built boss files carry today -> the name in _visuals.py (a swap to an import is one line each).
# The names each built boss file imports from _visuals (INT switched them from local copies; V's rename map: Meshlok and
# Celebras SV_* / CDI_* to ME_* / CE_*, Vyletongue DISPLAY_* to VY_*_CDI). The old local names never come back.
BOSS_FILE_IMPORTS = {
    "noxxion.py": ("NX_SHED", "NX_SHED_LAND", "NX_PUDDLE_STATE", "NX_VOLLEY", "DISPLAY_INVISIBLE_STALKER"),
    "razorlash.py": ("RL_LASH", "RL_HEDGE_CDI", "RL_HEDGEROOT_CDI", "RL_ROOTS", "RL_VOLLEY", "RL_REAP",
                     "DISPLAY_INVISIBLE_STALKER"),
    "lord_vyletongue.py": ("VY_BOMB", "VY_CLOUD", "VY_GLINT", "VY_VANISH", "VY_VOLLEY", "VY_SHOT", "VY_BODY_CDI",
                           "VY_STALKER_CDI", "DISPLAY_INVISIBLE_STALKER"),
    "meshlok.py": ("ME_SEEDS", "ME_POD_CDI", "ME_RIPE", "ME_SPORE", "ME_STOMP"),
    "celebras_the_cursed.py": ("CE_BEAM", "CE_WRATH", "CE_ROOTS", "CE_CALM", "CE_SPIRIT", "CE_SHADOW", "CE_RISE",
                               "CE_TRANQUILITY", "CE_SPIRIT_CDI", "CE_BODY_CDI"),
    "rotgrip.py": ("RG_BODY_CDI", "RG_WHELP_CDI", "RG_BLEED", "RG_PUNCTURE", "RG_FATAL_BITE", "RG_THRASH", "RG_FRENZY",
                   "RG_POOL_CDI"),
    "landslide.py": ("LS_SHARD_CDI", "LS_STALKER_CDI", "LS_BOULDER", "LS_ROCK", "LS_AVALANCHE", "LS_LANE", "LS_BREAK",
                     "LS_TRAMPLE", "LS_KNOCK", "LS_ROLL_BACK", "LS_STRIKE"),
    "tinkerer_gizlock.py": ("GZ_BOMB", "GZ_FLASH", "GZ_GUN", "GZ_GLOW", "GZ_FURROW", "GZ_MINE_CDI", "GZ_BEACONS",
                            "GZ_SHOT", "GZ_MINE_BLAST", "DISPLAY_INVISIBLE_STALKER"),
}
OLD_LOCAL_NAMES = ("SV_SEEDS", "CDI_POD", "SV_RIPE", "SV_SPORE", "SV_STOMP", "SV_BEAM", "SV_WRATH", "SV_ROOTS",
                   "SV_CALM", "SV_SPIRIT", "SV_SHADOW", "SV_RISE", "SV_TRANQUILITY", "CDI_SPIRIT", "CDI_CELEBRAS",
                   "DISPLAY_VYLETONGUE", "DISPLAY_SMOKE_STALKER", "SV_MINE_BLAST")


def _visuals():
    spec = importlib.util.spec_from_file_location("maraudon_visuals_under_test", VISUALS_FILE)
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
        reservation = IDS["reservations"]["maraudon"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturedisplayinfo"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturemodeldata"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 94170, "end": 94209})
        self.assertEqual(patch.DISPLAY_BLOCK, {"start": 90420, "end": 90423})
        self.assertNotIn("soundentries", reservation)
        self.assertNotIn("gameobjectdisplayinfo", reservation)

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for _filename, _table, builder, block in patch._BUILDERS:
            for row in builder():
                self.assertTrue(block["start"] <= row["ID"] <= block["end"], (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids(self):
        self.assertEqual([r["ID"] for r in patch.build_spellvisual_rows()], list(range(94170, 94191)))
        kits = [94170, 94171, 94172, 94173, 94174, 94175, 94176, 94178, 94179, 94182, 94183, 94184, 94185, 94186,
                94187, 94188, 94189, 94190, 94191, 94192, 94193]
        self.assertEqual([r["ID"] for r in patch.build_kit_rows()], kits)
        effects = [94170, 94171, 94172, 94178, 94179, 94182, 94183, 94184, 94185, 94187, 94188, 94189, 94190]
        self.assertEqual([r["ID"] for r in patch.build_effect_name_rows()], effects)
        self.assertEqual([r["ID"] for r in patch.build_model_attach_rows()], [94182, 94185])
        self.assertEqual([r["ID"] for r in patch.build_creature_model_rows()], [90420, 90421, 90422, 90423])
        self.assertEqual([r["ID"] for r in patch.build_creature_display_rows()], [90420, 90421, 90422, 90423])

    @NEEDS_DBC
    def test_the_spare_ids_stay_free_and_sunken_temples_block_is_untouched(self):
        minted = {r["ID"] for _f, _t, builder, block in patch._BUILDERS if block is patch.VISUAL_BLOCK
                  for r in builder()}
        self.assertFalse({i for i in minted if i >= 94194})
        for filename, table in (("CreatureModelData.dbc", patch.dbcfmt.CREATUREMODELDATA),
                                ("CreatureDisplayInfo.dbc", patch.dbcfmt.CREATUREDISPLAYINFO)):
            rows = [r["ID"] for r in patch.dbcfile.read_dbc(patch.DBC_DIR / filename, table)
                    if 90424 <= r["ID"] <= 90439]
            self.assertEqual(rows, [], filename)       # 90424-90429 spare, 90430-90439 are Sunken Temple's

    def test_no_game_object_display_or_sound_row_is_minted(self):
        names = {b[0] for b in patch._BUILDERS}
        self.assertFalse({"SoundEntries.dbc", "GameObjectDisplayInfo.dbc"} & names)


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.sv = _by_id(patch.build_spellvisual_rows())
        self.kit = _by_id(patch.build_kit_rows())
        self.effect = _by_id(patch.build_effect_name_rows())
        self.attach = _by_id(patch.build_model_attach_rows())
        self.stock_sv = _dbc("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL)
        self.stock_kit = _dbc("SpellVisualKit.dbc", patch.dbcfmt.SPELLVISUALKIT)
        self.stock_effect = _dbc("SpellVisualEffectName.dbc", patch.dbcfmt.SPELLVISUALEFFECTNAME)

    def _slots(self, row):
        return {k: v for k, v in row.items() if k.endswith("Kit") and v}

    def _scaled(self, effect_id, stock_effect, scale):
        row = self.effect[effect_id]
        self.assertEqual(row["FileName"].lower(), self.stock_effect[stock_effect]["FileName"].lower())
        self.assertAlmostEqual(row["Scale"], scale, places=5)

    def test_the_states_are_one_effect_on_a_state_kit(self):
        """SV 94170, 94178, 94179, 94183, 94184 and 94187 to 94189: a StateKit whose BaseEffect is the model."""
        for sv, stock_effect, scale in ((94170, 3174, 4.5), (94178, 1983, 1.5), (94179, 3992, 8.0),
                                        (94183, 3021, 0.3), (94184, 4223, 0.35), (94187, 2993, 1.5),
                                        (94188, 1014, 1.0), (94189, 4118, 0.8)):
            with self.subTest(sv=sv):
                self.assertEqual(self._slots(self.sv[sv]), {"StateKit": sv})
                self.assertEqual(self.kit[sv]["BaseEffect"], sv)
                self._scaled(sv, stock_effect, scale)
        self.assertGreater(self.effect[94170]["Scale"], self.effect_scale_of_murk())

    def effect_scale_of_murk(self):
        return 3.0                                                                  # BFD's Murk 94120

    def test_the_shed_landing_is_the_green_explosion_x2_as_an_instant_area(self):
        self.assertEqual(self._slots(self.sv[94171]), {"InstantAreaKit": 94171})
        self.assertEqual(self.kit[94171]["WorldEffect"], 94171)
        self._scaled(94171, 3614, 2.0)

    def test_the_reap_is_a_big_cleave_base_on_anim_16(self):
        self.assertEqual(self._slots(self.sv[94172]), {"CastKit": 94172})
        self.assertEqual(self.kit[94172]["AnimID"], 16)
        self.assertEqual(self.kit[94172]["BaseEffect"], 94172)
        self._scaled(94172, 1643, 4.0)
        self.assertGreater(self.effect[94172]["Scale"], 1.0)

    def test_the_twisted_beam_is_a_chain_173_channel_on_anim_32(self):
        row = self.sv[94173]
        self.assertEqual(self._slots(row), {"ChannelKit": 94173})
        self.assertEqual(self.kit[94173]["CharParamZero_1"], 173.0)                 # ManaBurnBeam_Inverted
        self.assertEqual(self.kit[94173]["AnimID"], 32)
        vine = self.stock_sv[94006]
        self.assertEqual((row["MissileAttachment"], row["MissileDestinationAttachment"]),
                         (vine["MissileAttachment"], vine["MissileDestinationAttachment"]))

    def test_the_cast_copies_use_anim_32_and_keep_everything_else(self):
        for sv, stock, precast, cast in ((94174, 3860, 94174, 94191), (94175, 38, 94175, 94192),
                                         (94176, 32, 94176, 94193)):
            with self.subTest(sv=sv):
                row, original = self.sv[sv], self.stock_sv[stock]
                self.assertEqual((row["PrecastKit"], row["CastKit"]), (precast, cast))
                for key in original:
                    if key not in ("ID", "PrecastKit", "CastKit"):
                        self.assertEqual(row[key], original[key], key)
                for kit, source_kit in ((precast, original["PrecastKit"]), (cast, original["CastKit"])):
                    copy, stock_row = self.kit[kit], self.stock_kit[source_kit]
                    self.assertEqual(copy["AnimID"], 32)
                    self.assertNotEqual(stock_row["AnimID"], 32)
                    for key in stock_row:
                        if key not in ("ID", "AnimID"):
                            self.assertEqual(copy[key], stock_row[key], key)

    def test_the_avalanche_is_the_channel_without_the_stun_swirl(self):
        row, stock = self.sv[94177], self.stock_sv[6199]
        self.assertNotEqual(stock["StateKit"], 0)
        self.assertEqual(row["StateKit"], 0)
        self.assertEqual(row["ChannelKit"], stock["ChannelKit"])
        self.assertEqual(self.stock_kit[stock["ChannelKit"]]["ShakeID"], 26)

    def test_the_bomb_and_the_flash_have_no_status_look(self):
        bomb, stock_bomb = self.sv[94180], self.stock_sv[889]
        for key in stock_bomb:
            if key != "ID":
                self.assertEqual(bomb[key], stock_bomb[key], key)
        self.assertEqual(bomb["StateKit"], 0)
        flash, stock_flash = self.sv[94181], self.stock_sv[12861]
        self.assertNotEqual(stock_flash["StateKit"], 0)                              # the Fear State
        self.assertEqual(flash["StateKit"], 0)
        for key in ("CastKit", "ImpactKit", "MissileModel"):
            self.assertEqual(flash[key], stock_flash[key], key)

    def test_the_dragon_gun_is_the_flame_breath_at_1_6(self):
        row, stock = self.sv[94182], self.stock_sv[2857]
        self.assertEqual(self._slots(row), {"ChannelKit": 94182})
        self.assertEqual((row["MissileAttachment"], row["MissileDestinationAttachment"]),
                         (stock["MissileAttachment"], stock["MissileDestinationAttachment"]))
        self.assertEqual(self.kit[94182]["AnimID"], self.stock_kit[13301]["AnimID"])
        self._scaled(94182, 1345, 1.6)
        self.assertAlmostEqual(12.47 * self.effect[94182]["Scale"], 20.0, delta=0.5)   # about 20 yd (VR)
        attach, original = self.attach[94182], self.stock_attach(1141)
        self.assertEqual(attach["ParentSpellVisualKitID"], 94182)
        self.assertEqual(attach["SpellVisualEffectNameID"], 94182)
        for key in ("AttachmentID", "OffsetZ", "Pitch"):
            self.assertEqual(attach[key], original[key], key)

    def stock_attach(self, id_):
        return _dbc("SpellVisualKitModelAttach.dbc", patch.dbcfmt.SPELLVISUALKITMODELATTACH)[id_]

    def test_the_boulder_mark_hangs_a_boulder_over_the_head(self):
        self.assertEqual(self._slots(self.sv[94185]), {"StateKit": 94185})
        kit = self.kit[94185]
        self.assertEqual({k: v for k, v in kit.items() if k.endswith("Effect") and v not in (0, patch.NOFIELD)}, {})
        attach = self.attach[94185]
        self.assertEqual(attach["ParentSpellVisualKitID"], 94185)
        self.assertEqual(attach["AttachmentID"], 20)                                 # the head
        self.assertGreater(attach["OffsetZ"], 0)                                      # above it
        self._scaled(94185, 3992, 2.0)

    def test_the_boulder_landing_is_the_thrown_boulder_on_anim_32(self):
        row, stock = self.sv[94186], self.stock_sv[10475]
        self.assertEqual(row["CastKit"], 94186)
        for key in stock:
            if key not in ("ID", "CastKit"):
                self.assertEqual(row[key], stock[key], key)                         # missile, arc, impact kept
        self.assertEqual(self.kit[94186]["AnimID"], 32)
        self.assertEqual(self.stock_kit[172]["AnimID"], 107)

    def test_the_gaze_is_the_shout_ring_x10_without_the_fear_state(self):
        row, stock = self.sv[94190], self.stock_sv[247]
        self.assertNotEqual(stock["StateKit"], 0)
        self.assertEqual((row["CastKit"], row["StateKit"]), (94190, 0))
        self.assertEqual(self.kit[94190]["AnimID"], 32)
        self.assertEqual(self.kit[94190]["BaseEffect"], 94190)
        self._scaled(94190, 376, 10.0)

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

    def test_every_attach_names_a_real_kit_and_effect(self):
        for attach_id, row in self.attach.items():
            self.assertIn(row["ParentSpellVisualKitID"], self.kit, attach_id)
            self.assertIn(row["SpellVisualEffectNameID"], self.effect, attach_id)

    def test_every_new_effect_has_a_kit_that_uses_it(self):
        used = {v for kit in self.kit.values() for k, v in kit.items() if k.endswith("Effect")}
        used |= {a["SpellVisualEffectNameID"] for a in self.attach.values()}
        self.assertEqual(set(self.effect) - used, set())


@NEEDS_DBC
class DisplayTest(unittest.TestCase):
    def setUp(self):
        self.models = _by_id(patch.build_creature_model_rows())
        self.displays = _by_id(patch.build_creature_display_rows())
        self.godi = _dbc("GameObjectDisplayInfo.dbc", patch.dbcfmt.GAMEOBJECTDISPLAYINFO)

    def test_each_display_is_one_stock_doodad_model(self):
        for display, godi in ((90420, 7787), (90421, 7854), (90422, 20), (90423, 2933)):
            with self.subTest(display=display):
                self.assertEqual(self.displays[display]["ModelID"], display)
                self.assertEqual(self.models[display]["ModelName"].lower(), self.godi[godi]["ModelName"].lower())

    def test_the_display_scales(self):
        scales = {d: r["CreatureModelScale"] for d, r in self.displays.items()}
        self.assertEqual(scales, {90420: 1.0, 90421: 1.0, 90422: 0.5, 90423: 0.25})
        for row in self.displays.values():
            self.assertEqual(row["CreatureModelAlpha"], 255)

    def test_the_collision_box_is_the_models_own_size(self):
        for display, godi in ((90420, 7787), (90421, 7854), (90422, 20), (90423, 2933)):
            box = self.godi[godi]
            height = box["GeoBoxMaxZ"] - box["GeoBoxMinZ"]
            self.assertAlmostEqual(self.models[display]["CollisionHeight"], height, delta=0.7, msg=display)


class SqlTest(unittest.TestCase):
    @NEEDS_DBC
    def test_the_pending_sql_holds_the_server_tables_and_the_model_info_after_the_displays(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 94170 AND 94190;", sql)
        self.assertIn("DELETE FROM `creaturemodeldata_dbc` WHERE `ID` BETWEEN 90420 AND 90423;", sql)
        self.assertIn("DELETE FROM `creaturedisplayinfo_dbc` WHERE `ID` BETWEEN 90420 AND 90423;", sql)
        self.assertNotIn("ON DUPLICATE KEY UPDATE", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "modelattach", "soundentries",
                      "gameobjectdisplayinfo_dbc"):
            self.assertNotIn(table, sql)
        info = sql.index("DELETE FROM `creature_model_info`")
        self.assertGreater(info, sql.index("INSERT INTO `creaturedisplayinfo_dbc`"))     # rule 5: after the displays
        self.assertIn("WHERE `DisplayID` IN (90420, 90421, 90422, 90423);", sql)

    def test_the_model_info_rows_have_real_sizes(self):
        self.assertEqual({row[0] for row in patch.NEW_MODEL_INFO}, {90420, 90421, 90422, 90423})
        for display, radius, reach, gender, _other in patch.NEW_MODEL_INFO:
            self.assertGreater(radius, 0, display)                                 # RB-10: zero makes it unhittable
            self.assertGreater(reach, 0, display)
            self.assertEqual(gender, 2, display)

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
        if name.endswith("_CDI"):
            return "creature"
        if name.endswith("_GODI"):
            return "gameobject"
        for prefix, table in TABLE_PREFIXES:
            if name.startswith(prefix):
                return table
        if name.startswith(tuple(f"{code}_" for code in self.v.BOSS_CODES)):
            return "spellvisual"
        return "other"

    def test_the_minted_ids_match_the_patch_script(self):
        for name in MINTED_SV_NAMES + MINTED_CDI_NAMES:
            with self.subTest(name=name):
                self.assertEqual(getattr(self.v, name), getattr(patch, name))
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), set(range(94170, 94191)))
        self.assertEqual(set(self.v.MINTED_CREATURE_DISPLAYS), set(range(90420, 90424)))
        self.assertEqual(self.v.MINTED_GAMEOBJECT_DISPLAYS, ())

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})
        self.assertEqual(set(self.v.MINTED_CREATURE_DISPLAYS), {r["ID"] for r in patch.build_creature_display_rows()})

    def test_the_boss_names_alias_the_minted_looks(self):
        v = self.v
        self.assertEqual((v.NX_SHED_LAND, v.RL_REAP, v.VY_CLOUD), (94171, 94172, 94170))
        self.assertEqual((v.CE_BEAM, v.CE_WRATH, v.CE_ROOTS, v.CE_FORCES), (94173, 94174, 94175, 94176))
        self.assertEqual((v.LS_BOULDER, v.LS_AVALANCHE, v.LS_LANE), (94179, 94177, 94178))
        self.assertEqual((v.GZ_BOMB, v.GZ_FLASH, v.GZ_GUN, v.GZ_GLOW, v.GZ_FURROW), (94180, 94181, 94182, 94183, 94184))
        self.assertEqual((v.TH_MARK, v.TH_BOULDER, v.TH_FIELD, v.TH_GAZE, v.TH_DEVIL, v.TH_CRUST),
                         (94185, 94186, 94187, 94190, 94188, 94189))
        self.assertEqual((v.TH_PILLAR_CDI, v.TH_STUMP_CDI, v.GZ_MOUND_CDI, v.TH_BANNER_CDI),
                         (90420, 90421, 90422, 90423))

    def test_the_vr_picks(self):
        v = self.v
        self.assertEqual((v.NX_SHED, v.NX_VOLLEY, v.NX_BODY_CDI, v.NX_SPAWN_CDI), (14765, 4202, 11172, 5492))
        self.assertEqual((v.NX_PUDDLE_AREA, v.NX_PUDDLE_STATE), (90342, 90343))
        self.assertEqual((v.RL_LASH, v.RL_HEDGE_CDI, v.RL_HEDGEROOT_CDI, v.RL_ROOTS, v.RL_VOLLEY, v.RL_BODY_CDI),
                         (94006, 28634, 12348, 13603, 6159, 12389))
        self.assertEqual((v.VY_BOMB, v.VY_GLINT, v.VY_VANISH, v.VY_VOLLEY, v.VY_SHOT, v.VY_BODY_CDI,
                          v.VY_STALKER_CDI), (804, 90854, 255, 10384, 567, 12334, 2021))
        self.assertEqual((v.ME_SEEDS, v.ME_POD_CDI, v.ME_RIPE, v.ME_SPORE, v.ME_STOMP, v.ME_BODY_CDI),
                         (180, 19292, 90812, 6099, 90752, 9014))
        self.assertEqual((v.CE_CALM, v.CE_SPIRIT, v.CE_SHADOW, v.CE_TRANQUILITY, v.CE_RISE, v.CE_TREANT_CDI,
                          v.CE_SPIRIT_CDI, v.CE_BODY_CDI), (94012, 5101, 3619, 11144, 94117, 9593, 13715, 12350))
        self.assertEqual((v.RG_BODY_CDI, v.RG_WHELP_CDI, v.RG_BLEED, v.RG_THRASH, v.RG_FRENZY, v.RG_POOL_CDI),
                         (13589, 2996, 12808, 1508, 870, 90980))
        self.assertEqual((v.LS_BODY_CDI, v.LS_SHARD_CDI, v.LS_ROCK, v.LS_BREAK, v.LS_TRAMPLE, v.LS_KNOCK),
                         (12293, 12310, 10475, 12200, 867, 2069))
        self.assertEqual((v.GZ_BODY_CDI, v.GZ_MINE_CDI), (7125, 6271))
        self.assertEqual(v.GZ_BEACONS, tuple(range(94014, 94022)))
        self.assertEqual((v.TH_BODY_CDI, v.TH_STONESKIN, v.TH_CHAINS, v.TH_GRIEF, v.TH_REMAINS_GODI),
                         (12292, 90956, 90704, 90554, 3171))
        self.assertEqual(v.DISPLAY_INVISIBLE_STALKER, 11686)
        self.assertEqual(v.HM_KHAN_CDI, (9427, 4860, 9433, 9441, 9418))
        self.assertEqual(v.HM_GHOST_CDI, (12372, 12371, 12374))
        self.assertEqual((v.HM_SPIRIT_CDI, v.QU_DRYAD_CDI), (12369, 14425))

    def test_the_boss_files_import_the_picks(self):
        """The built boss files import these names (no local copy of a pick, no old local name left)."""
        for filename, names in BOSS_FILE_IMPORTS.items():
            text = (NPC_DIR / filename).read_text(encoding="utf-8")
            imported = {alias.name for node in ast.parse(text).body
                        if isinstance(node, ast.ImportFrom) and node.module == "_visuals" and node.level == 1
                        for alias in node.names}
            for name in names:
                with self.subTest(file=filename, name=name):
                    self.assertIn(name, imported)
                    self.assertTrue(hasattr(self.v, name))
                    self.assertIsNone(re.search(rf"^{name} *=", text, re.MULTILINE))
            for name in OLD_LOCAL_NAMES:
                with self.subTest(file=filename, old=name):
                    self.assertIsNone(re.search(rf"^{name} *= *\d", text, re.MULTILINE))

    def test_the_fallbacks_are_stock_or_shipped(self):
        v = self.v
        known = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        fallbacks = {n: x for n, x in vars(v).items() if n.startswith("SV_") and n.endswith("_FALLBACK")}
        self.assertTrue(fallbacks)
        for name, value in fallbacks.items():
            with self.subTest(name=name):
                self.assertIn(value, known)
                self.assertNotIn(value, WRONG_SPELL_VISUALS)

    def test_no_wrong_look_is_wired_as_any_spell_visual_constant(self):
        wired = {n: x for n, x in self._int_constants().items() if self._table(n) == "spellvisual"}
        for value, why in WRONG_SPELL_VISUALS.items():
            holders = {n for n, x in wired.items() if x == value}
            self.assertEqual(holders, set(), f"{value}: {why}")

    def test_no_wrong_display_is_wired(self):
        v = self.v
        creature = {n: x for n, x in self._int_constants().items() if self._table(n) == "creature"}
        self.assertNotIn(15435, creature.values())                                   # InvisibleMan
        self.assertEqual(v.LS_SHARD_CDI, 12310)                                       # the Shardling, not 12293
        self.assertNotEqual(v.LS_SHARD_CDI, v.LS_BODY_CDI)
        godi = {value for name, value in self._int_constants().items() if self._table(name) == "gameobject"}
        self.assertEqual(godi, {3171})                                                # never the Thornwood 7938-7940
        self.assertFalse({7938, 7939, 7940} & godi)

    def test_donors_sunken_temple_keeps_are_not_used(self):
        v = self.v
        self.assertNotIn(247, set(v.STOCK_SPELL_VISUALS))
        self.assertNotIn(8455, set(v.STOCK_SPELL_VISUALS))
        self.assertEqual((v.TH_GAZE, v.LS_LANE), (94190, 94178))

    def test_every_int_constant_is_in_a_category_tuple_of_its_table(self):
        v = self.v
        known = {
            "spellvisual": set(v.STOCK_SPELL_VISUALS) | set(v.MINTED_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS),
            "creature": (set(v.STOCK_CREATURE_DISPLAYS) | set(v.MINTED_CREATURE_DISPLAYS)
                         | set(v.SHIPPED_CREATURE_DISPLAYS)),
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
                     "MINTED_SPELL_VISUALS", "STOCK_GAMEOBJECT_DISPLAYS"):
            ids = getattr(v, name)
            self.assertEqual(len(ids), len(set(ids)), name)
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "STOCK_GAMEOBJECT_DISPLAYS"):
            self.assertFalse([i for i in getattr(v, name) if i >= 90000], name)
        self.assertFalse(set(v.MINTED_SPELL_VISUALS) & set(v.SHIPPED_SPELL_VISUALS))
        self.assertFalse(set(v.MINTED_CREATURE_DISPLAYS) & set(v.STOCK_CREATURE_DISPLAYS))

    def test_every_boss_has_constants_and_every_minted_look_has_a_consumer(self):
        v = self.v
        for code in v.BOSS_CODES:
            self.assertTrue([n for n in self._int_constants() if n.startswith(f"{code}_")] or code == "HM", code)
        consumed = {value for name, value in self._int_constants().items()
                    if name.startswith(tuple(f"{code}_" for code in v.BOSS_CODES)) and "_FALLBACK" not in name
                    and "_ALT" not in name}
        for value in v.MINTED_SPELL_VISUALS + v.MINTED_CREATURE_DISPLAYS:
            with self.subTest(value=value):
                self.assertIn(value, consumed)

    def test_shipped_ids_are_in_the_working_copy_ranges(self):
        for value in self.v.SHIPPED_SPELL_VISUALS:
            self.assertGreaterEqual(value, 90000)

    def test_marker_colors_are_bm_colors(self):
        v = self.v
        for name in ("MARKER_DEFAULT", "MARKER_GET_IN", "MARKER_LINGERING"):
            self.assertIn(getattr(v, name), v.BM_COLORS, name)

    def test_the_constants_module_is_skipped_by_the_package_loader(self):
        self.assertTrue(VISUALS_FILE.name.startswith("_"))


class StyleTest(unittest.TestCase):
    def test_no_line_is_over_120_columns_and_there_is_no_trailing_whitespace(self):
        for path in (Path(patch.__file__), Path(__file__), VISUALS_FILE, REV_FILE):
            if not path.is_file():
                continue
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
