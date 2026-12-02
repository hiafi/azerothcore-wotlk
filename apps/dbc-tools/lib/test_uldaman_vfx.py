"""
Uldaman visuals (Uldaman build, WP V): patch_uldaman_vfx_models.py and source/npcs/uldaman/_visuals.py.

Covered: every minted id sits inside the `uldaman` reservation (SpellVisual / Kit / EffectName 90800-90849,
CreatureModelData / CreatureDisplayInfo 90870-90899), the row builders (the shaft and infusion glows, the four Wild Bolt
copies with the trogg anim, the Boulder pose copy, the smoke, core, jade and dust devil rows, the four family discs and
the fire disc, the kegs, the Conduit and the Troll totem clones), the constants module agreeing with the patch script,
the displays built in WP V-2 (90874-90876, 90878-90881), none of the WRONG looks (handoff s3.10) wired as an id, every
int constant being in a category tuple of its table, the Holy / Arcane color switch (ruling #27 A), the stock ids
existing in the working-copy DBCs (when this checkout has one), the asset list (every file named exists in the Ascension
backup where it is readable, every texture a model names is shipped), and the SQL overlay with its creature_model_info
rows after the display rows.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_vfx.py
"""

from __future__ import annotations

import importlib.util
import re
import subprocess
import sys
import tempfile
import unittest
from functools import lru_cache
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_uldaman_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "_visuals.py"

# The picks the doc had wrong or empty (handoff s3.10 "never wired", VISUALS-REPORT): none of these may be wired as any
# constant.
WRONG_SPELL_VISUALS = {
    5600: "Consecration: draws only for dynamic objects (the Holy disc replaces it)",
    13341: "Ground Fissure: PersistentArea only (Rubble and Pit are the shipped sand pits, the Trench a BM line)",
    10658: "Crystal Spikes: an empty row (the spikes are SV 12718)",
    13125: "Rune of Death: a green fel flame (the Rune Floor is the holy zone 90509)",
    13035: "Overload: a channel build-up, not a blast (the recoil is SV 1463)",
    9248: "Gale: a blue water wave (the sweep is stalkers plus SV 13495)",
    6944: "Shredder Sparks: a blue orb (the fuse is SV 10141)",
    12851: "Repair: a head soul funnel (the reforge is SV 11399)",
    861: "Crystal Gaze: a stun pose on a walking player (the slow is SV 68)",
    13128: "Shield of Runes: red (the shield is SV 784)",
    10942: "Hammer of Righteousness: a black acid ring (the hammer is SV 90044 / 90045)",
    13069: "Rune of Power: blue, the BM get-in color (the Arcane disc replaces it)",
    1506: "Boulder: a 0.5 yd rock (the boulder is SV 10996 / 90809)",
    11147: "Core flight: a blade whirl on a ground unit (the flight is SV 90811 / 67)",
}
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")
MINTED_NAMES = (
    "SV_SHAFT_GLOW_BLUE", "SV_SHAFT_GLOW_GOLD", "SV_SHAFT_GLOW_RED", "SV_INFUSION_GLOW_HOLY",
    "SV_INFUSION_GLOW_ARCANE", "SV_WILD_BOLT_ARCANE", "SV_WILD_BOLT_FIRE", "SV_WILD_BOLT_FROST",
    "SV_WILD_BOLT_NATURE", "SV_BOULDER_POSE", "SV_CHOKING_SMOKE", "SV_KEEPER_CORE", "SV_JADE_SPINES", "SV_DUST_DEVIL",
)
SECOND_HALF_DISPLAYS = (90874, 90875, 90876, 90878, 90879, 90880, 90881)   # built by WP V-2
ALL_DISPLAYS = (90870, 90871, 90872, 90873, 90874, 90875, 90876, 90877, 90878, 90879, 90880, 90881)
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("GODI_", "gameobject"), ("SV_", "spellvisual"),
                  ("SHIPPED_", "spellvisual"), ("RV_", "spellvisual"), ("LD_", "spellvisual"),
                  ("IR_", "spellvisual"), ("OS_", "spellvisual"), ("AK_", "spellvisual"), ("GF_", "spellvisual"),
                  ("GK_", "spellvisual"), ("SK_", "spellvisual"), ("AR_", "spellvisual"), ("QN_", "spellvisual"))


def _visuals():
    spec = importlib.util.spec_from_file_location("uldaman_visuals_under_test", VISUALS_FILE)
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
    import struct
    count, ofs = struct.unpack_from("<II", data, 0x50)
    names = []
    for i in range(count):
        tex_type, _, name_len, name_ofs = struct.unpack_from("<IIII", data, ofs + 16 * i)
        if tex_type == 0:
            names.append(data[name_ofs:name_ofs + name_len].split(b"\0", 1)[0].decode("ascii"))
    return names


class IdBlockTest(unittest.TestCase):
    def test_the_script_blocks_are_the_reservation(self):
        reservation = IDS["reservations"]["uldaman"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 90800, "end": 90849})
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturedisplayinfo"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturemodeldata"])
        self.assertEqual(patch.DISPLAY_BLOCK, {"start": 90870, "end": 90899})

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
    def test_the_row_ids_are_the_rows_of_appendix_c3(self):
        self.assertEqual(sorted(r["ID"] for r in patch.build_spellvisual_rows()), list(range(90800, 90814)))
        self.assertEqual(sorted(r["ID"] for r in patch.build_kit_rows()),
                         [90800, 90801, 90802, 90803, 90804, 90810, 90812, 90813, *range(90820, 90829)])
        self.assertEqual(sorted(r["ID"] for r in patch.build_effect_name_rows()), [90810, 90813])
        self.assertEqual([r["ID"] for r in patch.build_creature_model_rows()], list(ALL_DISPLAYS))
        self.assertEqual([r["ID"] for r in patch.build_creature_display_rows()], list(ALL_DISPLAYS))

    def test_the_script_mints_no_sound_or_gameobject_display_rows(self):
        self.assertEqual(sorted(n for n in dir(patch) if n.startswith(("GODI_", "SOUND_"))), [])

    @NEEDS_DBC
    def test_the_second_half_displays_are_built(self):
        built = {r["ID"] for r in patch.build_creature_model_rows()} & {
            r["ID"] for r in patch.build_creature_display_rows()}
        self.assertEqual(built, set(ALL_DISPLAYS))
        self.assertFalse(hasattr(_visuals(), "DEFERRED_CREATURE_DISPLAYS"))
        sql = patch.build_pending_sql()
        for display in SECOND_HALF_DISPLAYS:
            self.assertIn(f"({display}, ", sql)


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.effects = {r["ID"]: r for r in patch.build_effect_name_rows()}
        self.kits = {r["ID"]: r for r in patch.build_kit_rows()}
        self.visuals = {r["ID"]: r for r in patch.build_spellvisual_rows()}
        self.models = {r["ID"]: r for r in patch.build_creature_model_rows()}
        self.displays = {r["ID"]: r for r in patch.build_creature_display_rows()}
        self.stock_v = patch._stock("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL, {271, 67, 13, 173, 10996})
        self.stock_k = {r["ID"]: r for r in patch.dbcfile.read_dbc(patch.DBC_DIR / "SpellVisualKit.dbc",
                                                                   patch.dbcfmt.SPELLVISUALKIT)}

    @staticmethod
    def _slots(row):
        return [k for k in ("PrecastKit", "CastKit", "ImpactKit", "StateKit", "ChannelKit", "InstantAreaKit",
                            "ImpactAreaKit", "PersistentAreaKit", "StateDoneKit", "CasterImpactKit") if row.get(k)]

    def test_the_shaft_glows_are_right_hand_states_on_the_three_stock_hand_models(self):
        for sv, effect in ((90800, 272), (90801, 131), (90802, 287)):
            with self.subTest(sv=sv):
                row = self.visuals[sv]
                self.assertEqual(self._slots(row), ["StateKit"])
                kit = self.kits[row["StateKit"]]
                self.assertEqual(kit["RightHandEffect"], effect)
                for field in ("LeftHandEffect", "HeadEffect", "ChestEffect", "BaseEffect", "AnimID"):
                    self.assertEqual(kit[field], 0, field)
                self.assertNotEqual(kit["CharProc_1"], 1)

    def test_the_infusion_glows_are_two_hand_effects_plus_the_spec_tints(self):
        for sv, effect, tint in ((90803, 131, 0xFFD100), (90804, 272, 0xB060FF)):
            with self.subTest(sv=sv):
                row = self.visuals[sv]
                self.assertEqual(self._slots(row), ["StateKit"])
                kit = self.kits[row["StateKit"]]
                self.assertEqual((kit["LeftHandEffect"], kit["RightHandEffect"]), (effect, effect))
                self.assertEqual((kit["CharProc_1"], kit["CharParamZero_1"]), (1, float(tint)))
        # the same tint mechanism as the stock Glowy rows (SV 6589: kit 5893, CharProc 1)
        glowy = self.stock_k[5893]
        for kit in (self.kits[90803], self.kits[90804], self.kits[90812]):
            self.assertEqual((kit["CharProc_1"], kit["CharParamOne_1"], kit["CharParamTwo_1"]),
                             (glowy["CharProc_1"], glowy["CharParamOne_1"], glowy["CharParamTwo_1"]))

    def test_the_wild_bolts_are_the_stock_rows_with_the_trogg_anim_in_their_precast_and_cast_kits(self):
        for new_sv, src, precast, cast in patch.WILD_BOLTS:
            with self.subTest(sv=new_sv):
                stock = dict(self.stock_v[src])
                row = self.visuals[new_sv]
                for field, value in (("ID", new_sv), ("PrecastKit", precast), ("CastKit", cast)):
                    stock[field] = value
                self.assertEqual(row, stock)
                for new_kit, old_kit in ((precast, self.stock_v[src]["PrecastKit"]),
                                         (cast, self.stock_v[src]["CastKit"])):
                    kit, original = self.kits[new_kit], self.stock_k[old_kit]
                    self.assertIn(original["AnimID"], range(51, 55))
                    self.assertEqual(kit["AnimID"], 32)
                    self.assertEqual({k: v for k, v in kit.items() if k not in ("ID", "AnimID")},
                                     {k: v for k, v in original.items() if k not in ("ID", "AnimID")})
        self.assertEqual([(a, b) for a, b, _, _ in patch.WILD_BOLTS], [(90805, 271), (90806, 67), (90807, 13),
                                                                      (90808, 173)])

    def test_the_boulder_pose_is_the_stock_boulder_with_the_golem_cast_anim(self):
        stock = dict(self.stock_v[10996])
        stock["ID"] = 90809
        stock["CastKit"] = 90828
        self.assertEqual(self.visuals[90809], stock)
        original, kit = self.stock_k[172], self.kits[90828]
        self.assertEqual((original["AnimID"], kit["AnimID"]), (107, 53))
        self.assertEqual({k: v for k, v in kit.items() if k not in ("ID", "AnimID")},
                         {k: v for k, v in original.items() if k not in ("ID", "AnimID")})

    def test_the_keeper_core_is_the_fireball_missile_without_hand_kits(self):
        stock = dict(self.stock_v[67])
        stock["ID"] = 90811
        stock["PrecastKit"] = stock["CastKit"] = 0
        self.assertEqual(self.visuals[90811], stock)
        self.assertTrue(self.visuals[90811]["HasMissile"])

    def test_the_smoke_and_the_dust_devil_are_base_states_on_their_own_effect_scales(self):
        smoke = self.effects[self.kits[self.visuals[90810]["StateKit"]]["BaseEffect"]]
        self.assertIn("stratholmefiresmokeemberm", smoke["FileName"].lower())
        devil = self.effects[self.kits[self.visuals[90813]["StateKit"]]["BaseEffect"]]
        self.assertEqual(devil["FileName"].lower(), "spells\\cyclone_state.mdx")
        self.assertAlmostEqual(devil["Scale"], 0.45, places=5)
        for effect in (smoke, devil):
            self.assertEqual(effect["AreaEffectSize"], 0.0)
        for sv in (90810, 90813):
            self.assertEqual(self._slots(self.visuals[sv]), ["StateKit"])

    def test_the_jade_spines_are_a_tint_only_state(self):
        kit = self.kits[self.visuals[90812]["StateKit"]]
        self.assertEqual((kit["CharProc_1"], kit["CharParamZero_1"]), (1, float(0x28C878)))
        for field in ("LeftHandEffect", "RightHandEffect", "HeadEffect", "ChestEffect", "BaseEffect", "AnimID"):
            self.assertEqual(kit[field], 0, field)

    def test_every_new_visual_has_only_kits_that_exist(self):
        stock_kits = set(self.stock_k)
        for sv, row in self.visuals.items():
            for field in ("PrecastKit", "CastKit", "ImpactKit", "StateKit"):
                if row[field]:
                    with self.subTest(sv=sv, field=field):
                        self.assertTrue(row[field] in self.kits or row[field] in stock_kits)
        for kit in self.kits.values():
            for field in ("BaseEffect", "LeftHandEffect", "RightHandEffect"):
                if kit[field] and 90000 <= kit[field]:
                    self.assertIn(kit[field], self.effects)

    def test_the_family_discs_are_creature_displays_on_the_ascension_models(self):
        for cdi, model in ((90870, "holy"), (90871, "arcane"), (90872, "earth"), (90873, "sand")):
            with self.subTest(cdi=cdi):
                display, row = self.displays[cdi], self.models[cdi]
                self.assertEqual(display["ModelID"], cdi)
                self.assertEqual(row["ModelName"], f"SPELLS\\target_{model}_state_projected.mdx")
                self.assertEqual((display["CreatureModelScale"], row["ModelScale"], display["CreatureModelAlpha"]),
                                 (1.0, 1.0, 255))

    def test_the_conduit_is_the_ulduar_titan_energy_doodad_with_a_collision_free_model_row(self):
        row = self.models[90877]
        self.assertEqual(row["ModelName"], "World\\Expansion02\\Doodads\\Ulduar\\UL_TitanEnergy_02.mdx")
        stock = patch._stock("CreatureModelData.dbc", patch.dbcfmt.CREATUREMODELDATA, {3345})[3345]
        self.assertEqual({k: v for k, v in row.items() if k not in ("ID", "ModelName")},
                         {k: v for k, v in stock.items() if k not in ("ID", "ModelName")})
        self.assertEqual(self.displays[90877]["ModelID"], 90877)
        self.assertEqual(self.displays[90877]["CreatureModelScale"], 1.0)


    def test_the_fire_disc_is_a_projected_ascension_disc_like_the_others(self):
        display, row = self.displays[90874], self.models[90874]
        self.assertEqual(display["ModelID"], 90874)
        self.assertEqual(row["ModelName"], "SPELLS\\target_fire_state_projected.mdx")
        self.assertEqual((display["CreatureModelScale"], row["ModelScale"]), (1.0, 1.0))
        self.assertEqual({k: v for k, v in row.items() if k not in ("ID", "ModelName")},
                         {k: v for k, v in self.models[90873].items() if k not in ("ID", "ModelName")})

    def test_the_kegs_are_stock_dark_iron_doodads_with_the_template_settings(self):
        stock = patch._stock("CreatureModelData.dbc", patch.dbcfmt.CREATUREMODELDATA, {3345})[3345]
        for cdi, name in ((90875, "DarkIronKegWStand01"), (90876, "DarkIronKegBroken01")):
            with self.subTest(cdi=cdi):
                row = self.models[cdi]
                self.assertEqual(row["ModelName"], f"World\\Generic\\DarkIronDwarf\\Passive Doodads\\Kegs\\{name}.mdx")
                self.assertEqual({k: v for k, v in row.items() if k not in ("ID", "ModelName")},
                                 {k: v for k, v in stock.items() if k not in ("ID", "ModelName")})
                self.assertEqual((self.displays[cdi]["ModelID"], self.displays[cdi]["CreatureModelScale"]), (cdi, 1.0))

    def test_the_totem_clones_copy_the_stock_displays_with_their_own_model_rows(self):
        stock_cdi = patch._stock("CreatureDisplayInfo.dbc", patch.dbcfmt.CREATUREDISPLAYINFO,
                                 {30760, 30761, 30762, 30763})
        stock_cmd = patch._stock("CreatureModelData.dbc", patch.dbcfmt.CREATUREMODELDATA, {3242, 3243, 3244, 3245})
        for new, source, model in ((90878, 30761, 3243), (90879, 30760, 3242), (90880, 30763, 3245),
                                   (90881, 30762, 3244)):
            with self.subTest(cdi=new):
                display, row = self.displays[new], self.models[new]
                self.assertEqual(display["ModelID"], new)       # its own model row, not the stock one
                self.assertEqual({k: v for k, v in display.items() if k not in ("ID", "ModelID")},
                                 {k: v for k, v in stock_cdi[source].items() if k not in ("ID", "ModelID")})
                self.assertEqual(row["ModelName"], stock_cmd[model]["ModelName"])
                self.assertEqual((row["CollisionWidth"], row["CollisionHeight"]), (0.7, 1.5))
                self.assertEqual({k: v for k, v in row.items() if k not in ("ID", "CollisionWidth", "CollisionHeight")},
                                 {k: v for k, v in stock_cmd[model].items()
                                  if k not in ("ID", "CollisionWidth", "CollisionHeight")})


class AssetTest(unittest.TestCase):
    def test_the_asset_list_is_five_models_five_skins_seven_textures(self):
        names = [Path(p).name for _, p in patch.SPELLS_ASSETS]
        self.assertEqual(len(names), 17)
        self.assertEqual(len(names), len({n.lower() for n in names}))
        self.assertEqual(sum(n.endswith(".m2") for n in names), 5)
        self.assertEqual(sum(n.endswith(".skin") for n in names), 5)
        self.assertEqual(sum(n.endswith(".blp") for n in names), 7)
        self.assertTrue(all(a == "patch-N" for a, _ in patch.SPELLS_ASSETS))

    def test_every_ascension_model_a_row_names_is_in_the_asset_list(self):
        names = {Path(p).stem.lower() for _, p in patch.SPELLS_ASSETS}
        for model in patch.MODELS:
            self.assertIn(model, names)
            self.assertIn(f"{model}00", names)
        self.assertEqual({model for _, model in patch.DISC_MODELS}, set(patch.MODELS))

    @unittest.skipIf(_backup_listing() is None, "Ascension backup not readable here")
    def test_every_spells_file_named_exists_in_patch_n(self):
        listing = _backup_listing()
        missing = [p for _, p in patch.SPELLS_ASSETS if p.lower() not in listing]
        self.assertEqual(missing, [])

    @unittest.skipIf(_backup_listing() is None, "Ascension backup not readable here")
    def test_every_texture_a_model_names_is_shipped(self):
        shipped = {f"spells\\{name}.blp".lower() for name in patch.TEXTURES}
        for model, expected in patch.MODEL_TEXTURES.items():
            with self.subTest(model=model):
                data = _model_bytes(model)
                self.assertIsNotNone(data)
                named = [n.lower() for n in _texture_names(data)]
                self.assertEqual(named, [f"spells\\{n}.blp".lower() for n in expected])
                self.assertTrue(set(named) <= shipped, set(named) - shipped)

    @unittest.skipIf(_backup_listing("common-2") is None, "Ascension common-2.MPQ not readable here")
    def test_the_keg_models_are_in_the_stock_client(self):
        listing = _backup_listing("common-2")
        for name in ("DarkIronKegWStand01", "DarkIronKegBroken01"):
            # the listing keeps only the last word of a path with a space
            self.assertIn(f"doodads/kegs/{name}.m2".lower(), listing)

    @unittest.skipIf(_backup_listing("lichking") is None, "Ascension lichking.MPQ not readable here")
    def test_the_conduit_model_is_in_the_stock_client(self):
        listing = _backup_listing("lichking")
        self.assertIn("world/expansion02/doodads/ulduar/ul_titanenergy_02.m2", listing)


class SqlTest(unittest.TestCase):
    def test_the_pending_sql_covers_the_spans_of_the_three_server_tables(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 90800 AND 90813;", sql)
        self.assertIn("DELETE FROM `creaturemodeldata_dbc` WHERE `ID` BETWEEN 90870 AND 90881;", sql)
        self.assertIn("DELETE FROM `creaturedisplayinfo_dbc` WHERE `ID` BETWEEN 90870 AND 90881;", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "gameobjectdisplayinfo", "soundentries"):
            self.assertNotIn(table, sql)
        self.assertEqual(sql.count("\n(9080"), 10)
        self.assertEqual(sql.count("\n(9081"), 4)

    def test_every_new_display_ships_its_model_info_in_the_same_sql_after_its_display_row(self):
        sql = patch.build_pending_sql()
        display_at = sql.index("INSERT INTO `creaturedisplayinfo_dbc`")
        info_at = sql.index("INSERT INTO `creature_model_info`")
        self.assertGreater(info_at, display_at)
        self.assertIn(f"DELETE FROM `creature_model_info` WHERE `DisplayID` IN ({', '.join(map(str, ALL_DISPLAYS))});",
                      sql)
        for display in (90870, 90871, 90872, 90873, 90874):
            self.assertIn(f"({display}, 0.5, 0.5, 2, 0)", sql[info_at:])
        self.assertIn("(90875, 0.6, 1.0, 2, 0)", sql[info_at:])
        self.assertIn("(90876, 0.6, 0.6, 2, 0)", sql[info_at:])
        self.assertIn("(90877, 0.9, 1.5, 2, 0)", sql[info_at:])
        for display in (90878, 90879, 90880, 90881):
            self.assertIn(f"({display}, 0.7, 1.5, 2, 0)", sql[info_at:])
        self.assertEqual({d for d, _, _ in patch.MODEL_INFO}, set(ALL_DISPLAYS))

    def test_no_stock_display_is_edited(self):
        sql = patch.build_pending_sql()
        self.assertNotIn("UPDATE", sql)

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
        if name == "SHIPPED_WATER_DISC_DISPLAY" or name in self.v.BOSS_CODE_DISPLAY_NAMES:
            return "creature"
        if name in self.v.NOT_SPELL_VISUAL_NAMES:
            return "other"
        for prefix, table in TABLE_PREFIXES:
            if name.startswith(prefix):
                return table
        return "other"

    def _spell_visual_ids(self):
        return {v for n, v in self._int_constants().items() if self._table(n) == "spellvisual"}

    def test_the_minted_ids_match_the_patch_script(self):
        for name in MINTED_NAMES:
            with self.subTest(name=name):
                self.assertEqual(getattr(self.v, name), getattr(patch, name))
        v = self.v
        self.assertEqual((v.DISPLAY_HOLY_DISC, v.DISPLAY_ARCANE_DISC, v.DISPLAY_EARTH_DISC, v.DISPLAY_SAND_DISC,
                          v.DISPLAY_CONDUIT),
                         (patch.CDI_HOLY_DISC, patch.CDI_ARCANE_DISC, patch.CDI_EARTH_DISC, patch.CDI_SAND_DISC,
                          patch.CDI_CONDUIT))
        self.assertEqual(set(v.MINTED_SPELL_VISUALS), set(range(90800, 90814)))
        self.assertEqual(set(v.MINTED_CREATURE_DISPLAYS), set(ALL_DISPLAYS))
        self.assertEqual(v.CONDUIT_MODEL_INFO, patch.CONDUIT_MODEL_INFO[0][1:])
        self.assertEqual((v.KEG_MODEL_INFO, v.KEG_BROKEN_MODEL_INFO), (patch.KEG_MODEL_INFO[0][1:],
                                                                       patch.KEG_MODEL_INFO[1][1:]))
        self.assertEqual({v.TOTEM_MODEL_INFO}, {info[1:] for info in patch.TOTEM_MODEL_INFO})
        self.assertEqual(v.DISPLAY_FIRE_DISC, patch.CDI_FIRE_DISC)
        self.assertEqual(v.FLAT_MODEL_INFO, patch.FLAT_MODEL_INFO[0][1:])
        self.assertEqual((v.HOLY_TINT, v.ARCANE_TINT, v.JADE_TINT), (patch.HOLY_TINT, patch.ARCANE_TINT,
                                                                      patch.JADE_TINT))

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})
        self.assertEqual(set(self.v.MINTED_CREATURE_DISPLAYS), {r["ID"] for r in patch.build_creature_display_rows()})

    def test_the_boss_names_alias_the_minted_rows_with_the_stock_fallbacks(self):
        v = self.v
        self.assertEqual((v.IR_DISC_HOLY, v.IR_DISC_ARCANE, v.IR_CONDUIT), (90870, 90871, 90877))
        self.assertEqual((v.IR_GLOW_HOLY, v.IR_GLOW_ARCANE, v.AR_GLOW_HOLY, v.AR_GLOW_ARCANE),
                         (90803, 90804, 90803, 90804))
        self.assertEqual((v.RV_SHAFT_GLOW_BLUE, v.RV_SHAFT_GLOW_GOLD, v.RV_SHAFT_GLOW_RED), (90800, 90801, 90802))
        self.assertEqual((v.RV_BOLT_ARCANE_ALT, v.RV_BOLT_FIRE_ALT, v.RV_BOLT_FROST_ALT, v.RV_BOLT_NATURE_ALT),
                         (90805, 90806, 90807, 90808))
        self.assertEqual((v.RV_BOLT_ARCANE, v.RV_BOLT_FIRE, v.RV_BOLT_FROST, v.RV_BOLT_NATURE), (271, 67, 13, 173))
        self.assertEqual((v.RV_SHAFT_GLOW_BLUE_FALLBACK, v.RV_SHAFT_GLOW_RED_FALLBACK), (6589, 6539))
        self.assertEqual((v.AK_DEVIL, v.AK_DEVIL_FALLBACK, v.AK_STORM_DISC), (90813, 1803, 90873))
        self.assertEqual((v.GF_SMOKE, v.GF_SMOKE_ALT, v.SK_BOULDER, v.SK_BOULDER_FALLBACK),
                         (2718, 90810, 90809, 10996))
        self.assertEqual((v.SK_CORE_FLIGHT, v.SK_CORE_FLIGHT_FALLBACK, v.GK_SPINES), (90811, 67, 90812))
        self.assertEqual((v.GK_RING_STONESKIN, v.GK_RING_HEALING, v.GK_RING_MAGMA), (90872, 90830, 90610))

    def test_the_holy_arcane_pair_and_the_one_constant_color_switch(self):
        v = self.v
        # s7 #27 A: Holy in BM yellow, Arcane in BM purple; the switch is the one constant HOLY_MARKER_COLOR
        self.assertEqual((v.HOLY_MARKER_COLOR, v.ARCANE_MARKER_COLOR), ("yellow", "purple"))
        self.assertEqual(v.HOLY_MARKER_COLOR_WHITE, "white")
        for color in (v.HOLY_MARKER_COLOR, v.ARCANE_MARKER_COLOR, v.HOLY_MARKER_COLOR_WHITE):
            self.assertIn(color, BM_COLORS)
        self.assertEqual((v.HOLY_TEXT_COLOR, v.ARCANE_TEXT_COLOR), (0xFFD100, 0xB060FF))
        self.assertEqual(v.HOLY_ZONE_LADDER, {4: 90509, 5: 90510, 6: 90511, 8: 90512})
        self.assertEqual(v.ARCANE_ZONE_LADDER, {6: 90653, 7: 90654, 8: 90655, 9: 90656})
        self.assertEqual(v.ARCANE_ZONE_SMALL_RUNG, v.ARCANE_ZONE_LADDER[6])
        self.assertEqual((v.IR_RING_HOLY, v.IR_RING_ARCANE, v.IR_HAMMER, v.IR_HAMMER_BURST), (90614, 90657, 90044,
                                                                                               90045))
        self.assertEqual((v.IR_SHIELD, v.IR_WRATH, v.IR_STONE, v.IR_CHANNEL_CHAIN, v.IR_BRAND_BURST),
                         (784, 12986, 2111, 10165, 3400))

    def test_the_scales_follow_the_rulings(self):
        v = self.v
        self.assertAlmostEqual(v.disc_scale(4.8), 1.0)
        self.assertAlmostEqual(v.disc_scale(8.0), 1.667, places=3)
        self.assertAlmostEqual(v.disc_scale(5.0), 1.04, places=2)        # the Sand Storm floor (VR)
        self.assertEqual(v.FROG_SCALE_RANGE, (3.0, 4.0))
        self.assertEqual(v.CONDUIT_SCALE_RANGE, (2.0, 3.0))
        self.assertEqual(v.CONDUIT_MODEL_INFO, (0.9, 1.5))

    def test_the_second_half_displays_are_minted_and_keep_their_stock_fallbacks(self):
        v = self.v
        self.assertFalse(hasattr(v, "DEFERRED_CREATURE_DISPLAYS"))
        self.assertTrue(set(SECOND_HALF_DISPLAYS) <= set(v.MINTED_CREATURE_DISPLAYS))
        self.assertEqual((v.GK_TOTEM_STONESKIN, v.GK_TOTEM_WINDFURY, v.GK_TOTEM_HEALING, v.GK_TOTEM_MAGMA),
                         (90878, 90879, 90880, 90881))
        self.assertEqual((v.GF_KEG, v.GF_KEG_BROKEN), (90875, 90876))
        self.assertEqual(v.DISPLAY_KEG_FALLBACK, 26252)
        for name in ("DISPLAY_TOTEM_STONESKIN_FALLBACK", "DISPLAY_TOTEM_WINDFURY_FALLBACK",
                     "DISPLAY_TOTEM_HEALING_FALLBACK", "DISPLAY_TOTEM_MAGMA_FALLBACK"):
            self.assertIn(getattr(v, name), v.STOCK_CREATURE_DISPLAYS, name)
        for display in SECOND_HALF_DISPLAYS:
            self.assertTrue(patch.DISPLAY_BLOCK["start"] <= display <= patch.DISPLAY_BLOCK["end"])

    def test_every_int_constant_is_in_a_category_tuple_of_its_table(self):
        v = self.v
        known = {
            "spellvisual": set(v.STOCK_SPELL_VISUALS) | set(v.MINTED_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS),
            "creature": (set(v.STOCK_CREATURE_DISPLAYS) | set(v.MINTED_CREATURE_DISPLAYS)
                         | set(v.SHIPPED_CREATURE_DISPLAYS)),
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
                     "SHIPPED_SPELL_VISUALS", "MINTED_SPELL_VISUALS", "MINTED_CREATURE_DISPLAYS"):
            ids = getattr(v, name)
            self.assertEqual(len(ids), len(set(ids)), name)
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "STOCK_GAMEOBJECT_DISPLAYS"):
            self.assertFalse([i for i in getattr(v, name) if i >= 90000], name)
        self.assertTrue(all(patch.VISUAL_BLOCK["start"] <= i <= patch.VISUAL_BLOCK["end"]
                            for i in v.MINTED_SPELL_VISUALS))
        self.assertTrue(all(patch.DISPLAY_BLOCK["start"] <= i <= patch.DISPLAY_BLOCK["end"]
                            for i in v.MINTED_CREATURE_DISPLAYS))
        # shipped rows belong to Blackrock (90509-90512, 90608, 90610, 90614, 90651, 90653-90657), the hammer rows
        # (90040, 90044, 90045), Scarlet Monastery (90563) and Zul'Farrak (90700, 90701, 90705)
        self.assertEqual(set(v.SHIPPED_SPELL_VISUALS),
                         {90509, 90510, 90511, 90512, 90563, 90653, 90654, 90655, 90656, 90614, 90657, 90044, 90045,
                          90040, 90608, 90610, 90651, 90700, 90701, 90705})
        self.assertEqual(set(v.SHIPPED_CREATURE_DISPLAYS), {90830})

    def test_the_shipped_names_are_all_in_the_shipped_tuple(self):
        for name, value in self._int_constants().items():
            if name.startswith("SHIPPED_") and name != "SHIPPED_WATER_DISC_DISPLAY":
                self.assertIn(value, self.v.SHIPPED_SPELL_VISUALS, name)

    def test_the_non_visual_boss_names_are_real_constants(self):
        for name in self.v.NOT_SPELL_VISUAL_NAMES:
            self.assertTrue(hasattr(self.v, name), name)
        self.assertTrue(self.v.BOSS_CODE_DISPLAY_NAMES <= self.v.NOT_SPELL_VISUAL_NAMES)

    def test_the_wrong_looks_are_not_wired(self):
        wired = self._spell_visual_ids()
        for sv, why in WRONG_SPELL_VISUALS.items():
            with self.subTest(sv=sv):
                self.assertNotIn(sv, wired, why)

    def test_every_minted_spell_visual_has_a_stock_or_shipped_fallback_name(self):
        v = self.v
        stock_or_shipped = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        for name in ("RV_SHAFT_GLOW_BLUE_FALLBACK", "RV_SHAFT_GLOW_GOLD_FALLBACK", "RV_SHAFT_GLOW_RED_FALLBACK",
                     "RV_BOLT_ARCANE", "RV_BOLT_FIRE", "RV_BOLT_FROST", "RV_BOLT_NATURE", "SK_BOULDER_FALLBACK",
                     "SK_CORE_FLIGHT_FALLBACK", "GF_SMOKE", "AK_DEVIL_FALLBACK", "IR_RING_HOLY", "IR_RING_ARCANE"):
            self.assertIn(getattr(v, name), stock_or_shipped, name)

    def test_every_boss_code_has_constants(self):
        names = set(self._int_constants())
        for prefix in ("RV_", "LD_", "IR_", "OS_", "AK_", "GF_", "GK_", "SK_", "AR_"):
            self.assertTrue([n for n in names if n.startswith(prefix)], prefix)
        for display in ("DISPLAY_REVELOSH", "DISPLAY_BAELOG", "DISPLAY_ERIC", "DISPLAY_OLAF", "DISPLAY_IRONAYA",
                        "DISPLAY_SENTINEL", "DISPLAY_KEEPER", "DISPLAY_GALGANN", "DISPLAY_GRIMLOK",
                        "DISPLAY_KEEPER_SK", "DISPLAY_ARCHAEDAS", "DISPLAY_EXPLORER_ENTRANCE"):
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
