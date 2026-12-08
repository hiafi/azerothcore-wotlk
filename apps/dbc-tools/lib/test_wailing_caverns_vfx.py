"""
Wailing Caverns visuals (Wailing Caverns build, WP V): patch_wailing_caverns_vfx_models.py and
source/npcs/wailing_caverns/_visuals.py.

Covered: every minted id sits inside the `wailing_caverns` reservation (SpellVisual / Kit / EffectName 94050-94079,
GameObjectDisplayInfo 90070-90074, the display block 90990-90994 reserved and unused), the row builders (the shell
bubble at scale 0.6, the slam's anim-53 precast on SV 8083's cast, the mist breath at scale 2, the two game object
displays with their M2 boxes), no creature row minted (ruling #26 B amended: Kresh keeps the stock turtle; #27 A
amended: the Fragment is the stock red wisp CDI 20594), the constants module agreeing with the patch script, none of
the WRONG looks wired as an id (and SV 87 only on its three cast-only names), the three Dreaming screen effects, the
Kresh stun candidates being no-pose StunSwirl states, every int constant being in a category tuple of its table, an
owner for every id name, and the stock ids existing in the working-copy DBCs (when this checkout has one).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_vfx.py
"""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_wailing_caverns_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns" / "_visuals.py"

# Looks the research had wrong (handoff s3.10 "never wired", VISUALS-REPORT flags): none of these may be any
# SpellVisual constant (SV 87 is cast-only: ALLOWED_BY_NAME).
WRONG_SPELL_VISUALS = {
    12437: "Fitful Dream: an ImpactKit with anim 99 SleepDown and Zzz (a sleep pose on the dreamer)",
    10713: "Seed Pod: one DruidMorph_Impact_Base burst, not a lying seed",
    4999: "Hibernate: a State with anim 14 and Zzz (a stun pose)",
    1445: "a State with anim 14 and Zzz (a stun pose)",
    829: "a State with anim 14 and Zzz (a stun pose)",
    3942: "Pounce: a StunSwirl State with anim 14 on a player",
    6859: "StunSwirl State with anim 14 on a player",
    201: "Thorns: a burst, not a lasting wreath (use 7460)",
    15199: "Nightmare Cloud: bloodbolt_chest x2 around a unit, not a ground shimmer",
}
ALLOWED_BY_NAME = {
    87: {"DW_CAST", "AN_SLUMBER", "MU_CAST"},          # Druid's Slumber: the cast hands only, never its State
}
MINTED_SV_NAMES = ("SV_ANCIENT_SHELL", "SV_VERDAN_SLAM", "SV_MIST_BREATH")
MINTED_GODI_NAMES = ("GODI_THUNDERSPINE", "GODI_DREAM_PORTAL")
TABLE_PREFIXES = (("DISPLAY_", "creature"), ("GODI_", "gameobject"), ("SV_", "spellvisual"),
                  ("SHIPPED_", "spellvisual"))


def _visuals():
    spec = importlib.util.spec_from_file_location("wailing_caverns_visuals_under_test", VISUALS_FILE)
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
        reservation = IDS["reservations"]["wailing_caverns"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturedisplayinfo"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturemodeldata"])
        self.assertEqual(patch.GODI_BLOCK, reservation["gameobjectdisplayinfo"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 94050, "end": 94079})
        self.assertEqual(patch.GODI_BLOCK, {"start": 90070, "end": 90074})
        self.assertNotIn("soundentries", reservation)

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for _filename, _table, builder, block in patch._BUILDERS:
            for row in builder():
                self.assertTrue(block["start"] <= row["ID"] <= block["end"], (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids(self):
        self.assertEqual([r["ID"] for r in patch.build_spellvisual_rows()], [94050, 94051, 94052])
        self.assertEqual([r["ID"] for r in patch.build_kit_rows()], [94050, 94051, 94052])
        self.assertEqual([r["ID"] for r in patch.build_effect_name_rows()], [94050, 94052])
        self.assertEqual([r["ID"] for r in patch.build_gameobject_display_rows()], [90070, 90071])

    def test_no_creature_or_sound_row_is_minted(self):
        """Ruling #26 B amended (no CDI / CMD 90990, no Ascension turtle) and #27 A amended (stock red wisp)."""
        names = {b[0] for b in patch._BUILDERS}
        self.assertFalse({"CreatureModelData.dbc", "CreatureDisplayInfo.dbc", "SoundEntries.dbc"} & names)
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
class RowTest(unittest.TestCase):
    def setUp(self):
        self.sv = _by_id(patch.build_spellvisual_rows())
        self.kit = _by_id(patch.build_kit_rows())
        self.effect = _by_id(patch.build_effect_name_rows())

    def _slots(self, row):
        return {k: v for k, v in row.items() if k.endswith("Kit") and v}

    def test_the_ancient_shell_is_the_shell_state_at_scale_0_6(self):
        stock_sv = _dbc("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL)[7425]
        stock_kit = _dbc("SpellVisualKit.dbc", patch.dbcfmt.SPELLVISUALKIT)[6461]
        self.assertEqual(self._slots(self.sv[94050]), {"StateKit": 94050})
        self.assertEqual(self.sv[94050]["MissileDestinationAttachment"], stock_sv["MissileDestinationAttachment"])
        self.assertEqual(self.kit[94050]["BaseEffect"], 94050)
        self.assertEqual(self.kit[94050]["SoundID"], stock_kit["SoundID"])
        self.assertEqual(self.effect[94050]["FileName"].lower(), "spells\\shellshield_state_base.mdx")
        self.assertAlmostEqual(self.effect[94050]["Scale"], 0.6, places=5)

    def test_the_slam_is_ground_slam_with_the_bog_beast_raise(self):
        stock_sv = _dbc("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL)[8083]
        self.assertEqual(self._slots(self.sv[94051]), {"PrecastKit": 94051, "CastKit": 6909})   # ring + shake 6 kept
        self.assertEqual(self.sv[94051]["AnimEventSoundID"], stock_sv["AnimEventSoundID"])
        self.assertEqual(self.kit[94051]["AnimID"], 53)
        self.assertEqual(stock_sv["PrecastKit"], 6908)                                           # which is anim 118

    def test_the_mist_breath_is_poison_breath_with_the_big_cloud(self):
        self.assertEqual(self._slots(self.sv[94052]), {"PrecastKit": 726, "CastKit": 94052, "ImpactKit": 3031,
                                                        "StateKit": 221})
        self.assertEqual(self.kit[94052]["BreathEffect"], 94052)
        self.assertEqual(self.kit[94052]["AnimID"], 53)
        self.assertEqual(self.effect[94052]["FileName"].lower(), "spells\\acidcloudbreath.mdx")
        self.assertAlmostEqual(self.effect[94052]["Scale"], 2.0, places=5)

    def test_the_game_object_displays_are_stock_models_with_their_m2_boxes(self):
        spine, portal = patch.build_gameobject_display_rows()
        self.assertTrue(spine["ModelName"].endswith("FangDruids\\WC_DruidOfTheThunderSpine.mdx"))
        self.assertEqual(portal["ModelName"], "Spells\\Creature_SpellPortal_Green.mdx")
        for row, size in ((spine, (2.45, 0.88, 3.65)), (portal, (1.60, 4.98, 4.16))):
            got = (row["GeoBoxMaxX"] - row["GeoBoxMinX"], row["GeoBoxMaxY"] - row["GeoBoxMinY"],
                   row["GeoBoxMaxZ"] - row["GeoBoxMinZ"])
            for a, b in zip(got, size):
                self.assertAlmostEqual(a, b, places=1)


@NEEDS_DBC
class SqlTest(unittest.TestCase):
    def test_the_pending_sql_holds_only_the_server_tables(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 94050 AND 94052;", sql)
        self.assertIn("DELETE FROM `gameobjectdisplayinfo_dbc` WHERE `ID` BETWEEN 90070 AND 90071;", sql)
        self.assertNotIn("ON DUPLICATE KEY UPDATE", sql)
        for table in ("spellvisualkit", "spellvisualeffectname", "soundentries", "creaturedisplayinfo_dbc",
                      "creaturemodeldata_dbc", "creature_model_info"):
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
        for name in MINTED_SV_NAMES + MINTED_GODI_NAMES:
            with self.subTest(name=name):
                self.assertEqual(getattr(self.v, name), getattr(patch, name))
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), set(range(94050, 94053)))
        self.assertEqual(self.v.MINTED_GAMEOBJECT_DISPLAYS, (90070, 90071))
        self.assertEqual(self.v.MINTED_CREATURE_DISPLAYS, ())
        self.assertEqual(self.v.ANCIENT_SHELL_SCALE, patch.ANCIENT_SHELL_SCALE)
        self.assertEqual(self.v.MIST_BREATH_SCALE, patch.MIST_BREATH_SCALE)

    @NEEDS_DBC
    def test_the_minted_ids_match_the_built_rows(self):
        self.assertEqual(set(self.v.MINTED_SPELL_VISUALS), {r["ID"] for r in patch.build_spellvisual_rows()})
        self.assertEqual(set(self.v.MINTED_GAMEOBJECT_DISPLAYS),
                         {r["ID"] for r in patch.build_gameobject_display_rows()})

    def test_ruling_26_b_amended_kresh_keeps_the_stock_turtle_and_is_stunned(self):
        v = self.v
        self.assertEqual(v.DISPLAY_KRESH, 5126)
        self.assertFalse([n for n in vars(v) if "KRESH" in n and getattr(v, n) in (90990, 90991)])
        self.assertEqual(v.KR_STUN_CANDIDATES, (8538, 8645, 11065))
        self.assertEqual((v.KR_SHELL, v.KR_SHELL_ALT), (94050, 7425))
        self.assertTrue(set(v.KR_STUN_CANDIDATES) <= set(v.STOCK_SPELL_VISUALS))

    def test_ruling_27_a_amended_the_fragment_is_the_red_wisp(self):
        v = self.v
        self.assertEqual((v.DISPLAY_FRAGMENT, v.DISPLAY_FRAGMENT_ALT, v.FRAGMENT_SCALE), (20594, 1825, 2.0))
        self.assertIn(v.DISPLAY_FRAGMENT, v.STOCK_CREATURE_DISPLAYS)
        self.assertNotIn(v.DISPLAY_FRAGMENT, v.MINTED_CREATURE_DISPLAYS)

    def test_ruling_25_a_three_dreaming_looks(self):
        v = self.v
        self.assertEqual(v.SCREEN_EFFECTS, (282, 382, 123))
        self.assertEqual((v.DW_GHOST, v.DW_PORTAL, v.DW_PORTAL_RED, v.DREAM_PHASE), (14991, 14990, 15214, 2))
        self.assertEqual((v.GODI_DREAM_PORTAL, v.GODI_DREAM_PORTAL_FALLBACK), (90071, 5231))
        self.assertEqual((v.GODI_SEED, v.GODI_ROD), (6946, 90070))

    def test_vr_picks(self):
        v = self.v
        self.assertEqual((v.AN_THORNS, v.CB_TERROR_AWAKE, v.CB_TERROR_DREAM), (7460, 90554, 94007))
        self.assertEqual((v.VD_FEED, v.VD_DRAG, v.VD_SLAM, v.FD_MIST), (94005, 94006, 94051, 94052))
        self.assertEqual((v.PY_STORM_STACK, v.PY_STORM_ORBS, v.PY_STRIKE), (90800, 37, 90702))
        self.assertEqual((v.MU_PORTAL, v.MU_OWL, v.DISPLAY_THORN_WAKING), (15214, 653, 19034))

    def test_every_minted_visual_has_a_stock_fallback(self):
        v = self.v
        known = set(v.STOCK_SPELL_VISUALS) | set(v.SHIPPED_SPELL_VISUALS)
        for name in MINTED_SV_NAMES:
            with self.subTest(name=name):
                self.assertIn(getattr(v, f"{name}_FALLBACK"), known)
        stock_go = set(v.STOCK_GAMEOBJECT_DISPLAYS)
        self.assertTrue({v.GODI_THUNDERSPINE_FALLBACK, v.GODI_THUNDERSPINE_FALLBACK_2,
                         v.GODI_DREAM_PORTAL_FALLBACK} <= stock_go)

    def test_no_wrong_look_is_wired_as_any_spell_visual_constant(self):
        wired = {n: x for n, x in self._int_constants().items() if self._table(n) == "spellvisual"}
        for value, why in WRONG_SPELL_VISUALS.items():
            holders = [n for n, x in wired.items() if x == value]
            self.assertEqual(holders, [], f"{value}: {why}")
        for value, allowed in ALLOWED_BY_NAME.items():
            holders = {n for n, x in wired.items() if x == value}
            self.assertEqual(holders, allowed, value)

    def test_the_dream_never_copies_dream_state_or_fitful_dream(self):
        """Dreaming copies aura 261 / 260 only and carries SV 14991: no constant is Fitful Dream's SV 12437 or the
        Dream State spell id 70766 (SPELL_AURA_FLY)."""
        values = set(self._int_constants().values())
        self.assertNotIn(12437, values)
        self.assertNotIn(70766, values)
        self.assertIn(14991, values)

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
                     "SHIPPED_CREATURE_DISPLAYS", "MINTED_SPELL_VISUALS", "STOCK_GAMEOBJECT_DISPLAYS",
                     "MINTED_GAMEOBJECT_DISPLAYS"):
            ids = getattr(v, name)
            self.assertEqual(len(ids), len(set(ids)), name)
        for name in ("STOCK_SPELL_VISUALS", "STOCK_CREATURE_DISPLAYS", "STOCK_GAMEOBJECT_DISPLAYS"):
            self.assertFalse([i for i in getattr(v, name) if i >= 90000], name)
        self.assertFalse(set(v.MINTED_SPELL_VISUALS) & set(v.SHIPPED_SPELL_VISUALS))
        self.assertTrue(all(90000 <= i < 95000 for i in v.SHIPPED_SPELL_VISUALS))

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
        for name in MINTED_SV_NAMES + MINTED_GODI_NAMES:
            with self.subTest(name=name):
                self.assertTrue(v.owners_of(name), name)
        consumed = {value for name, value in self._int_constants().items() if "_FALLBACK" not in name}
        for value in v.MINTED_SPELL_VISUALS + v.MINTED_GAMEOBJECT_DISPLAYS:
            self.assertIn(value, consumed)

    def test_every_owners_entry_names_a_real_constant(self):
        for name in self.v.OWNERS:
            self.assertTrue(hasattr(self.v, name), name)

    def test_the_scales_and_helpers(self):
        v = self.v
        self.assertAlmostEqual(v.disc_scale(4.8), 1.0)
        self.assertAlmostEqual(v.disc_scale(5.0), 1.0417, places=3)
        self.assertEqual((v.FRAGMENT_SCALE, v.LIVING_VINE_SCALE, v.WAKING_THORN_SCALE), (2.0, 2.0, 1.5))

    def test_marker_colors_are_bm_colors(self):
        v = self.v
        for name in ("MARKER_DEFAULT", "MARKER_GET_IN", "MARKER_DREAM_NEUTRAL", "MARKER_LIGHTNING"):
            self.assertIn(getattr(v, name), v.BM_COLORS, name)
        self.assertNotEqual(v.MARKER_DEFAULT, "green")          # the Dreaming overlay is green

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

    def test_the_kresh_stun_candidates_are_no_pose_stunswirl_states(self):
        sv = _dbc("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL)
        kit = _dbc("SpellVisualKit.dbc", patch.dbcfmt.SPELLVISUALKIT)
        effect = _dbc("SpellVisualEffectName.dbc", patch.dbcfmt.SPELLVISUALEFFECTNAME)
        for id_ in _visuals().KR_STUN_CANDIDATES:
            with self.subTest(sv=id_):
                state = sv[id_]["StateKit"]
                self.assertTrue(state)
                self.assertEqual(kit[state]["AnimID"], patch.NOFIELD)
                self.assertIn("stunswirl", effect[kit[state]["HeadEffect"]]["FileName"].lower())
                for slot in ("PrecastKit", "CastKit", "ImpactKit", "InstantAreaKit"):
                    self.assertEqual(sv[id_][slot], 0)

    def test_the_fragment_display_is_a_red_wisp_with_a_model_info_row_in_the_dbc(self):
        v = _visuals()
        cdi = _dbc("CreatureDisplayInfo.dbc", patch.dbcfmt.CREATUREDISPLAYINFO)
        red, plain = cdi[v.DISPLAY_FRAGMENT], cdi[v.DISPLAY_FRAGMENT_ALT]
        self.assertEqual(red["ModelID"], plain["ModelID"])
        self.assertEqual((red["TextureVariation_1"], red["TextureVariation_2"]), ("WispRed", "WispGlowRed"))
        self.assertEqual(red["CreatureModelScale"], 1.0)


if __name__ == "__main__":
    unittest.main()
