"""
Razorfen Kraul visuals (Razorfen Kraul build, WP V): patch_razorfen_kraul_vfx_models.py and
source/npcs/razorfen_kraul/_visuals.py.

Covered: every minted id sits inside the `razorfen_kraul` reservation (SpellVisual / Kit / EffectName 94080-94109, the
display block 90995-90999 reserved and unused), the row builders (the orange vial, the amber slick area and State at
scale 0.2092, the 20 yd belch at FlameBreath scale 1.6), no creature, game object or sound row minted (ruling #26 A),
the constants module agreeing with the patch script, none of the WRONG looks wired as an id (SV 14859, 4363 and 519 only
on their named fallback or hands-only constants), the risen crone's ruling (#27 A), every int constant being in a
category tuple of its table, an owner for every id name, and the stock ids existing in the working-copy DBCs (when this
checkout has one).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_vfx.py
"""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_razorfen_kraul_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul" / "_visuals.py"

# Looks the research had wrong (handoff s3.10 "never wired", VISUALS-REPORT flags): none of these may be any
# SpellVisual constant except the named ones in ALLOWED_BY_NAME.
WRONG_SPELL_VISUALS = {
    14859: "Slime Puddle as a pool: one lab bottle and one puff, nothing lasts (the vial's fallback only)",
    7139: "Throw Liquid Fire as the Pour: a lit torch with a fire burst on the target",
    1483: "Flame Breath as the Belch: dragonflamebreath reaches about 104 yd",
    6801: "Battle Standard as a banner: one throw animation and nothing else",
    4363: "Planting Banner as a banner: hands glow and a throw pose (the planter's hands only)",
    519: "Boar Charge as a charge: a roar, a ring and a Taunt glyph (the boar's own wind-up only)",
    862: "Whirling Barrage as the Spear Throw: a Blinding Shot arrow under a swirl",
    121: "Left for Dead as a lasting state: one BloodyExplosion impact",
    201: "Thorns as a lasting wreath: a burst (use 7460)",
}
ALLOWED_BY_NAME = {
    14859: {"SV_PHLOGISTON_VIAL_FALLBACK", "RO_VIAL_ALT"},   # the vial's bottle-and-puff fallback
    4363: {"RA_PLANT"},                                      # the planter's hands, never the banner
    519: {"AG_WINDUP"},                                      # the boar's wind-up roar, cast on itself only
}
MINTED_SV_NAMES = ("SV_PHLOGISTON_VIAL", "SV_SLICK_AREA", "SV_SLICK_STATE", "SV_BELCH_20")
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("GODI_", "gameobject"), ("SV_", "spellvisual"),
                  ("SHIPPED_", "spellvisual"))


def _visuals():
    spec = importlib.util.spec_from_file_location("razorfen_kraul_visuals_under_test", VISUALS_FILE)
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
        reservation = IDS["reservations"]["razorfen_kraul"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturedisplayinfo"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturemodeldata"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 94080, "end": 94109})
        self.assertEqual(patch.DISPLAY_BLOCK, {"start": 90995, "end": 90999})
        self.assertNotIn("soundentries", reservation)
        self.assertNotIn("gameobjectdisplayinfo", reservation)

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for _filename, _table, builder, block in patch._BUILDERS:
            for row in builder():
                self.assertTrue(block["start"] <= row["ID"] <= block["end"], (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids(self):
        self.assertEqual([r["ID"] for r in patch.build_spellvisual_rows()], [94080, 94081, 94082, 94083])
        self.assertEqual([r["ID"] for r in patch.build_kit_rows()], [94080, 94081, 94082, 94083])
        self.assertEqual([r["ID"] for r in patch.build_effect_name_rows()], [94081, 94083])

    def test_no_creature_game_object_or_sound_row_is_minted(self):
        """Ruling #26 A: no Ascension skull banner or quilboar totem (CDI / CMD 90995-90999 unused), stock GODI, stock
        sound kits."""
        names = {b[0] for b in patch._BUILDERS}
        self.assertFalse({"CreatureModelData.dbc", "CreatureDisplayInfo.dbc", "SoundEntries.dbc",
                          "GameObjectDisplayInfo.dbc"} & names)
        text = Path(patch.__file__).read_text(encoding="utf-8").split('"""', 2)[2]
        for word in ("build_creature_display_rows", "build_creature_model_rows", "--extract",
                     "SOUNDENTRIES", "ASCENSION_DATA"):
            self.assertNotIn(word, text)

    @NEEDS_DBC
    def test_the_unused_display_block_is_empty_in_the_working_copy(self):
        for filename, table, block in patch._RESERVED_ONLY:
            rows = [r["ID"] for r in patch.dbcfile.read_dbc(patch.DBC_DIR / filename, table)
                    if block["start"] <= r["ID"] <= block["end"]]
            self.assertEqual(rows, [], filename)

    @NEEDS_DBC
    def test_the_optional_rows_are_not_minted(self):
        """94084-94092 stay unminted: the shipped fallbacks stand until the playtest says otherwise."""
        minted = {r["ID"] for _f, _t, builder, _b in patch._BUILDERS for r in builder()}
        self.assertFalse({i for i in minted if i >= 94084})


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.sv = _by_id(patch.build_spellvisual_rows())
        self.kit = _by_id(patch.build_kit_rows())
        self.effect = _by_id(patch.build_effect_name_rows())

    def _slots(self, row):
        return {k: v for k, v in row.items() if k.endswith("Kit") and v}

    def test_the_vial_is_the_slime_bottle_made_orange_with_no_puff(self):
        stock = _dbc("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL)[14859]
        row = self.sv[94080]
        self.assertEqual(self._slots(row), {"CastKit": 94080})                   # ImpactAreaKit 13708 dropped
        self.assertEqual(row["HasMissile"], stock["HasMissile"])
        self.assertEqual(row["MissileModel"], 6042)                              # Icecrown_LabBottle_02 at scale 2
        self.assertEqual(row["MissileMotion"], stock["MissileMotion"])
        self.assertEqual(row["MissileDestinationAttachment"], stock["MissileDestinationAttachment"])
        self.assertEqual(self.kit[94080]["AnimID"], 53)
        self.assertEqual(self.kit[94080]["SoundID"], 7140)                       # the throw sound of the stock kit
        self.assertEqual(stock["MissileModel"], 6040)                            # the green bottle it replaces

    def test_the_slick_is_the_amber_quad_at_5_yd_in_both_forms(self):
        area, state = self.sv[94081], self.sv[94082]
        self.assertEqual(self._slots(area), {"PersistentAreaKit": 94081})
        self.assertEqual(self._slots(state), {"StateKit": 94082})
        self.assertEqual(self.kit[94081]["WorldEffect"], 94081)
        self.assertEqual(self.kit[94082]["BaseEffect"], 94081)
        self.assertEqual(self.effect[94081]["FileName"].lower(), "spells\\goo_flow_stateyellow.mdx")
        self.assertAlmostEqual(self.effect[94081]["Scale"], 0.2092, places=4)
        self.assertAlmostEqual(self.effect[94081]["Scale"] * 47.8 / 2, 5.0, places=1)   # a 5 yd radius

    def test_the_belch_is_fire_brew_with_the_big_breath(self):
        stock_kit = _dbc("SpellVisualKit.dbc", patch.dbcfmt.SPELLVISUALKIT)[10091]
        self.assertEqual(self._slots(self.sv[94083]), {"CastKit": 94083})
        self.assertEqual(self.kit[94083]["BreathEffect"], 94083)
        self.assertEqual(self.kit[94083]["AnimID"], 53)
        self.assertEqual(self.kit[94083]["SoundID"], stock_kit["SoundID"])       # the belch sound 11880
        self.assertEqual(self.effect[94083]["FileName"].lower(), "spells\\flamebreath.mdx")
        self.assertAlmostEqual(self.effect[94083]["Scale"], 1.6, places=5)


@NEEDS_DBC
class SqlTest(unittest.TestCase):
    def test_the_pending_sql_holds_only_the_server_table(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 94080 AND 94083;", sql)
        self.assertNotIn("ON DUPLICATE KEY UPDATE", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "soundentries", "creaturedisplayinfo_dbc",
                      "creaturemodeldata_dbc", "gameobjectdisplayinfo_dbc", "creature_model_info"):
            self.assertNotIn(table, sql)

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
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), set(range(94080, 94084)))
        self.assertEqual(self.v.MINTED_GAMEOBJECT_DISPLAYS, ())
        self.assertEqual(self.v.MINTED_CREATURE_DISPLAYS, ())
        self.assertEqual(self.v.SLICK_SCALE, patch.SLICK_SCALE)
        self.assertEqual(self.v.BELCH_SCALE, patch.BELCH_SCALE)

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})

    def test_ruling_26_a_the_required_rows_are_wired(self):
        v = self.v
        self.assertEqual((v.RO_VIAL, v.RO_SLICK_AREA, v.RO_SLICK_STATE, v.RO_BELCH), (94080, 94081, 94082, 94083))
        self.assertEqual((v.RO_VIAL_ALT, v.RO_SLICK_AREA_ALT, v.RO_SLICK_STATE_ALT, v.RO_BELCH_ALT),
                         (14859, 90342, 90343, 10940))

    def test_ruling_27_a_the_crone_is_cdi_6120_with_its_model_info(self):
        v = self.v
        self.assertEqual((v.DISPLAY_CRONE, v.DISPLAY_CRONE_ALT), (6120, 6124))
        self.assertEqual((v.CRONE_MODEL_RADIUS, v.CRONE_MODEL_REACH, v.CRONE_MODEL_GENDER), (0.49, 2.1, 1))
        for bad in (6123, 6118, 6119):                       # model info 0 / 0: never a display without a row
            self.assertNotIn(bad, set(self._int_constants().values()))

    def test_vr_picks(self):
        v = self.v
        self.assertEqual((v.DISPLAY_ROOGUG, v.DISPLAY_JARGBA, v.DISPLAY_AGGEM, v.DISPLAY_RAMTUSK), (6110, 4644, 6097,
                                                                                                   4652))
        self.assertEqual((v.DISPLAY_HALMGAR, v.DISPLAY_AGATHELOS, v.DISPLAY_BLIND_HUNTER, v.DISPLAY_CHARLGA),
                         (6102, 2450, 4735, 4642))
        self.assertEqual((v.DISPLAY_BANNER, v.BANNER_SCALE, v.RA_HELD, v.RA_HELD_CURSED), (14542, 0.4, 6823, 9584))
        self.assertEqual((v.DISPLAY_POOL, v.CH_TAINT, v.DISPLAY_RISEN, v.DISPLAY_ABOMINATION, v.CH_ABOM_CLOUD),
                         (90980, 90601, 11386, 11384, 90561))
        self.assertEqual((v.DISPLAY_TAINTED_BLOOD, v.DISPLAY_CLOT, v.RA_SPEAR, v.AG_THORN_STATE),
                         (11140, 4266, 11993, 7460))
        self.assertEqual((v.DISPLAY_TOTEM, v.DISPLAY_RUMBLER, v.HA_SLAM, v.AT_GORE_BLEED), (4588, 9589, 94051, 376))

    def test_every_minted_visual_has_a_stock_or_shipped_fallback(self):
        v = self.v
        known = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        for name in MINTED_SV_NAMES:
            with self.subTest(name=name):
                self.assertIn(getattr(v, f"{name}_FALLBACK"), known)

    def test_no_wrong_look_is_wired_as_any_spell_visual_constant(self):
        wired = {n: x for n, x in self._int_constants().items() if self._table(n) == "spellvisual"}
        for value, why in WRONG_SPELL_VISUALS.items():
            holders = {n for n, x in wired.items() if x == value}
            self.assertEqual(holders, ALLOWED_BY_NAME.get(value, set()), f"{value}: {why}")

    def test_the_planted_banner_is_never_a_spell_visual(self):
        """The banner is an object: CDI 14542 (creature) or a GODI, never SV 6801 / SV 4363."""
        v = self.v
        self.assertIn(v.DISPLAY_BANNER, v.STOCK_CREATURE_DISPLAYS)
        self.assertNotIn(v.RA_PLANT, (v.RA_HELD, v.RA_HELD_CURSED))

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
                     "SHIPPED_CREATURE_DISPLAYS", "MINTED_SPELL_VISUALS", "STOCK_GAMEOBJECT_DISPLAYS"):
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
        for name in MINTED_SV_NAMES:
            with self.subTest(name=name):
                self.assertTrue(v.owners_of(name), name)
        consumed = {value for name, value in self._int_constants().items() if "_FALLBACK" not in name}
        for value in v.MINTED_SPELL_VISUALS:
            self.assertIn(value, consumed)

    def test_every_owners_entry_names_a_real_constant(self):
        for name in self.v.OWNERS:
            self.assertTrue(hasattr(self.v, name), name)

    def test_the_scales_and_helpers(self):
        v = self.v
        self.assertAlmostEqual(v.pool_scale(6.5), 1.0)
        self.assertAlmostEqual(v.pool_scale(3.0), 0.4615, places=3)
        self.assertEqual((v.BANNER_SCALE, v.ABOMINATION_SCALE), (0.4, 1.4))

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

    def test_the_crone_display_has_no_model_info_yet_and_the_zombie_alternate_does_not_need_one(self):
        """CDI 6120 is a real display row (the SQL half adds its creature_model_info); CDI 6124 is the no-SQL alt."""
        v = _visuals()
        cdi = _dbc("CreatureDisplayInfo.dbc", patch.dbcfmt.CREATUREDISPLAYINFO)
        self.assertIn(v.DISPLAY_CRONE, cdi)
        self.assertIn(v.DISPLAY_CRONE_ALT, cdi)


if __name__ == "__main__":
    unittest.main()
