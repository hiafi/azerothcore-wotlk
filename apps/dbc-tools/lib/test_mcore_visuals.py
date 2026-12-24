"""
Molten Core visuals (Molten Core build, WP V): patch_molten_core_vfx_models.py and
source/npcs/molten_core/_visuals.py.

Covered: every minted id sits inside the `molten_core` reservation (SpellVisual / Kit / EffectName / ModelAttach
94260-94299, CreatureModelData / CreatureDisplayInfo 90500-90519, GameObjectDisplayInfo 90002-90009) and the spare ids
stay free; the row builders (the 13 SpellVisuals of VISUALS-REPORT Part 2, the buried Sulfuras and its fallback, the
five portal displays that replace the HANDOFF's effect ids); the creature_model_info rows owed (after the display
rows, a non-zero radius and reach, the stock displays updated and the spear left alone); the pending rev on disk equal
to what the script builds (RB-109); the markers patch (`patch_bossmechanics_markers.py`) leaving every row alone in
both orders (its name-guarded clean-up of 90500-90699, evaluated and run on scratch copies); the one model edit of the
mined hammer; the asset list (every file named exists in the Ascension backup where it is readable); the constants
module agreeing with the patch script, with VISUALS-REPORT's per-boss block, and wiring none of the WRONG or RISKY
cited looks as a primary; the stock and shipped ids existing in the working-copy DBCs (when this checkout has one).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_visuals.py
"""

from __future__ import annotations

import importlib.util
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from functools import lru_cache
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_bossmechanics_markers as markers  # noqa: E402
import patch_molten_core_vfx_models as patch  # noqa: E402
from lib import dbcfile, dbcfmt, m2_patch, source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "molten_core" / "_visuals.py"
REV_FILE = TOOL_ROOT.parents[1] / "data" / "sql" / "updates" / "pending_db_world" / "rev_visuals_molten_core.sql"

# Looks the research marked WRONG or RISKY (VISUALS-REPORT Part 1 and flags 1 and 5): none of these SpellVisual ids may
# be a primary constant (a name that ends in _ALT is the alternate and may carry a cited row; a _SHAKE keeps an anim).
WRONG_SPELL_VISUALS = {
    0: "an empty SpellVisual (Core Hound Play Dead, Refuses to Die, Cracked 20481, Submerge, Blaze)",
    5300: "Lava Bomb: a hand glow and a missile, no mark on the player",
    10379: "Rain of Fire: an empty persistent area (Gehennas, Geddon lava floor)",
    4059: "Magma Spit stacks: a one-shot FireWard chest impact",
    2519: "Scorched: a one-shot FireDD chest impact",
    5319: "Frenzy and The Call: a one-shot BeastRage head cast",
    1463: "Self Destruct channel: vanish and shield bash impacts",
    12655: "Lifetap channel: a purple soul beam on a fire fight",
    785: "Cracked proxy: a shadow Curse head cast",
    2186: "Shazzrah's portal ritual: no standing portal",
    262: "Torrent: a hands glow, no beam",
    121: "Impale and the spear return: a blood puff",
    11765: "Impale: a burrow earth missile State",
    8855: "Spear Throw: no missile",
    7757: "Molten and Overheated: a one-shot Impact kit",
    13185: "Molten and Lava Shield: a one-shot chest impact",
    7761: "Golemagg's chain: a red bloodbolt channel, not a chain",
    1305: "Shackle Shatter: shadow hand glows",
    8129: "Shatter: a shout cast",
    795: "Hot Coal burn: a one-shot Immolate state on impact",
    1743: "Ward: the Fear State head",
    5793: "Champion enlarge: a PW:S aura",
    8339: "Seed of Corruption State: shadow, the wrong theme",
    7682: "Seed of Corruption burst: shadow",
    7436: "Colossal Smash: anim and shake only",
    289: "Lava Shield: a one-shot impact",
    5959: "Sulfuras raised: anim only",
    5723: "Hard mode rise and Sons rise: anim only",
    6045: "Runes burn: a potion drinking anim",
    3441: "Rune broken: a head impact",
    3444: "Rune broken: a head impact",
    346: "Weakness curse: the same shadow hand glow as the others",
    8785: "Exhaustion curse: the same shadow hand glow",
    1265: "Recklessness curse: the same shadow hand glow",
    10383: "Flamestrike: a one-shot-prone area (the alternate only)",
}
# Where a banned id is still legitimate: constants allowed to carry it (alternates are always allowed).
ALLOWED_PRIMARY = {
    785: set(),
}
MINTED_SV_NAMES = ("SV_CRACKED", "SV_CRACKED_H", "SV_PORTAL_BLUE", "SV_PORTAL_GOLD", "SV_PORTAL_GREEN",
                   "SV_PORTAL_PURPLE", "SV_LAVA_FLOOR_17", "SV_LAVA_FLOOR_12", "SV_WALL_NEAR", "SV_WALL_MIDDLE",
                   "SV_WALL_FAR", "SV_METEOR_TRAIL", "SV_HAMMER_GLOW")
# VISUALS-REPORT's "Per-boss constants" block, name by name (the V prefix is the code of _visuals.py). The Shazzrah
# portal displays are the one deliberate departure (see test_the_portal_displays_replace_the_handoffs_effect_ids).
VR_BLOCK = {
    "LUC": {"SV_CURSE": 824, "SV_DOOM": 5019, "SV_ENRAGE": 5301, "SV_CHARGE": 867, "SV_FLAME_PATCH": 10483,
            "SV_NOVA": 963},
    "MAG": {"SV_BOMB_STATE": 11840, "SV_POOL": 90900, "SV_BREATH": 4062, "SV_NOVA": 5442, "SV_SURGE": 3783,
            "SV_FEAR": 5299},
    "GEH": {"SV_CURSE": 561, "SV_VOLLEY": 2318, "SV_FIST": 322, "SV_FIREFALL": 90508},
    "GAR": {"SV_FRENZY": 5301, "SV_ERUPT": 889, "SV_CHAIN": 94013, "SV_CRACKED": 94260, "SV_CRACKED_H": 94261,
            "SV_SHACKLE": 5307},
    "SHA": {"SV_BEAM": 9204, "SV_EXPLOSION": 965, "SV_GATE": 681},
    "GED": {"SV_BOMB": 11840, "SV_EXPLOSION": 5679, "SV_LAVA_FLOOR": 94266, "SV_ARMAGEDDON": 5419},
    "SUL": {"CDI_SPEAR": 24931, "SV_SPEAR": 5421, "SV_STANDARD_FIRE": 90508, "SV_SHADOW": 8680,
            "SV_SHADOW_GROUND": 9735},
    "GOL": {"SV_CHAIN": 94013, "SV_CHAIN_ALT": 11556, "SV_TRUST": 5726, "SV_SIC": 3239},
    "MAJ": {"CDI_CASTER": 12391, "CDI_WEAVER": 29538, "SV_SHADOW_CRASH": 12835, "SV_WHIRL": 8182, "SV_RENEW": 280},
    "RAG": {"CDI_METEOR": 22814, "SV_METEOR_FALL": 7479, "SV_METEOR_TRAIL": 94271, "SV_HAMMER_GLOW": 94272,
            "SV_WALL": (94268, 94269, 94270), "GODI_HAMMER": 90002, "SV_SEED": 11840, "SV_TRAP": 90900},
}


def _visuals():
    spec = importlib.util.spec_from_file_location("molten_core_visuals_under_test", VISUALS_FILE)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _has_working_copy() -> bool:
    return (patch.DBC_DIR / "SpellVisual.dbc").is_file()


NEEDS_DBC = unittest.skipUnless(_has_working_copy(), "no model-visual-dbc working copy in this checkout")


@lru_cache(maxsize=8)
def _backup_listing(archive: str) -> frozenset[str] | None:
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
        parts = line.split(maxsplit=3)
        if len(parts) == 4:
            names.add(parts[3].strip().replace("\\", "/").lower())
    return frozenset(names)


def _by_id(rows):
    return {r["ID"]: r for r in rows}


def _dbc(name, table):
    return _by_id(dbcfile.read_dbc(patch.DBC_DIR / name, table))


def _sulfuras_model() -> bytes | None:
    """The mined model as the archive holds it (None when the backup is not readable here)."""
    if _backup_listing(patch.ASSET_ARCHIVE) is None:
        return None
    with tempfile.TemporaryDirectory() as tmp:
        dest = Path(tmp) / "model.m2"
        patch._extract_one(patch.ASSET_ARCHIVE, f"{patch.SULFURAS_ARCHIVE_DIR}/{patch.SULFURAS_FILES[0]}", dest,
                           Path(tmp))
        return dest.read_bytes()


class IdBlockTest(unittest.TestCase):
    def test_the_script_blocks_are_the_reservation(self):
        reservation = IDS["reservations"]["molten_core"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 94260, "end": 94299})
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturedisplayinfo"])
        self.assertEqual(patch.DISPLAY_BLOCK, reservation["creaturemodeldata"])
        self.assertEqual(patch.DISPLAY_BLOCK, {"start": 90500, "end": 90519})
        self.assertEqual(patch.GODI_BLOCK, reservation["gameobjectdisplayinfo"])
        self.assertEqual(patch.GODI_BLOCK, {"start": 90002, "end": 90009})

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for filename, _table, builder, block in patch._BUILDERS:
            for row in builder():
                self.assertTrue(block["start"] <= row["ID"] <= block["end"], (filename, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids(self):
        self.assertEqual([r["ID"] for r in patch.build_spellvisual_rows()], list(range(94260, 94273)))
        self.assertEqual([r["ID"] for r in patch.build_kit_rows()], list(range(94260, 94273)))
        self.assertEqual([r["ID"] for r in patch.build_effect_name_rows()], list(range(94260, 94274)))
        self.assertEqual([r["ID"] for r in patch.build_model_attach_rows()], [94272])
        self.assertEqual([r["ID"] for r in patch.build_creature_model_rows()], list(range(90500, 90507)))
        self.assertEqual([r["ID"] for r in patch.build_creature_display_rows()], list(range(90500, 90507)))
        self.assertEqual([r["ID"] for r in patch.build_gameobject_display_rows()], [90002, 90003])

    @NEEDS_DBC
    def test_the_spare_ids_stay_free_and_no_sound_row_is_minted(self):
        minted = {(f, r["ID"]) for f, _t, builder, _b in patch._BUILDERS for r in builder()}
        self.assertFalse({i for f, i in minted if f.startswith("SpellVisual") and i >= 94274})
        self.assertFalse({i for f, i in minted if f.startswith("Creature") and i >= 90507})
        self.assertFalse({i for f, i in minted if f.startswith("GameObject") and i >= 90004})
        self.assertNotIn("SoundEntries.dbc", {b[0] for b in patch._BUILDERS})

    @NEEDS_DBC
    def test_the_working_copy_holds_no_foreign_row_in_the_blocks(self):
        patch.check_no_collisions()


@NEEDS_DBC
class RowTest(unittest.TestCase):
    def setUp(self):
        self.sv = _by_id(patch.build_spellvisual_rows())
        self.kit = _by_id(patch.build_kit_rows())
        self.effect = _by_id(patch.build_effect_name_rows())
        self.attach = _by_id(patch.build_model_attach_rows())
        self.cmd = _by_id(patch.build_creature_model_rows())
        self.cdi = _by_id(patch.build_creature_display_rows())
        self.godi = _by_id(patch.build_gameobject_display_rows())
        self.stock_effect = _dbc("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME)

    def _slots(self, row):
        return {k: v for k, v in row.items() if k.endswith("Kit") and v}

    def test_every_spellvisual_is_a_state_on_its_own_kit_with_one_base_effect(self):
        for sv in range(94260, 94273):
            self.assertEqual(self._slots(self.sv[sv]), {"StateKit": sv}, sv)
            kit = self.kit[sv]
            self.assertEqual(kit["BaseEffect"], sv)
            self.assertEqual({k: v for k, v in kit.items()
                              if v and k not in ("ID", "BaseEffect") and v != patch.NOFIELD}, {})
            self.assertGreater(self.effect[sv]["Scale"], 0)
            self.assertEqual(self.effect[sv]["MaxAllowedScale"], 100.0)

    def test_cracked_is_the_ground_crack_quad_small_and_larger_for_the_stacks(self):
        for sv, scale in ((94260, 0.15), (94261, 0.25)):
            self.assertEqual(self.effect[sv]["FileName"].lower(), "spells\\groundcrack_fire_state.mdx")
            self.assertAlmostEqual(self.effect[sv]["Scale"], scale, places=5)
        self.assertGreater(self.effect[94261]["Scale"], self.effect[94260]["Scale"])

    def test_the_portal_states_are_the_stock_large_portals_at_035(self):
        for sv, color in ((94262, "blue"), (94263, "yellow"), (94264, "green"), (94265, "purple")):
            self.assertEqual(self.effect[sv]["FileName"].lower(), f"spells\\creature_spellportallarge_{color}.mdx")
            self.assertAlmostEqual(self.effect[sv]["Scale"], 0.35, places=5)

    def test_the_lava_floor_tiles_have_the_radii_of_the_report(self):
        for sv, radius in ((94266, 17.0), (94267, 12.0)):
            self.assertEqual(self.effect[sv]["FileName"].lower(), "spells\\magmazone.mdx")
            self.assertAlmostEqual(self.effect[sv]["Scale"] * patch.MAGMA_RADIUS_PER_SCALE, radius, delta=0.01)
        # the ratio is the shipped Blackrock Spire 10 yd pool: SVEN 90609 is scale 3.448
        spire = self.stock_effect[90609]
        self.assertAlmostEqual(10.0 / spire["Scale"], patch.MAGMA_RADIUS_PER_SCALE, delta=0.01)

    def test_the_wall_rungs_sit_on_the_three_band_rims_of_ruling_18a(self):
        for sv, radius in ((94268, 30.0), (94269, 48.0), (94270, 60.0)):
            self.assertEqual(self.effect[sv]["FileName"].lower(), "spells\\flamecircleeffect.mdx")
            self.assertAlmostEqual(self.effect[sv]["Scale"] * patch.RING_RADIUS_PER_SCALE, radius, delta=0.01)
        # the ratio is the shipped Blackrock Spire 12 yd ring: SVEN 90612 is scale 5.1429
        ring = self.stock_effect[90612]
        self.assertAlmostEqual(12.0 / ring["Scale"], patch.RING_RADIUS_PER_SCALE, delta=0.01)

    def test_the_meteor_trail_and_the_hammer_glow(self):
        self.assertEqual(self.effect[94271]["FileName"].lower(), patch.MODEL_EMBERS)
        self.assertEqual(self.effect[94272]["FileName"].lower(), "spells\\groundcrack_fire_state.mdx")
        embers = self.attach[94272]
        self.assertEqual(embers["ParentSpellVisualKitID"], 94272)
        self.assertEqual(embers["SpellVisualEffectNameID"], 94273)
        self.assertEqual(embers["AttachmentID"], patch.BASE_ATTACHMENT)
        self.assertEqual(self.effect[94273]["FileName"].lower(), patch.MODEL_EMBERS)

    def test_every_kit_effect_and_attach_reference_resolves(self):
        known = set(self.stock_effect) | set(self.effect)
        for kit in self.kit.values():
            self.assertIn(kit["BaseEffect"], known)
        for attach in self.attach.values():
            self.assertIn(attach["SpellVisualEffectNameID"], known)
            self.assertIn(attach["ParentSpellVisualKitID"], self.kit)

    def test_the_buried_sulfuras_creature_and_the_portals_are_flat_rows_on_their_own_models(self):
        self.assertEqual(self.cmd[90500]["ModelName"].lower(), "spells\\mace_2h_sulfuras_d_01.mdx")
        for cmd, color in ((90501, "blue"), (90502, "yellow"), (90503, "red"), (90504, "green"), (90505, "purple")):
            self.assertEqual(self.cmd[cmd]["ModelName"].lower(), f"spells\\creature_spellportallarge_{color}.mdx")
        for cdi, row in self.cdi.items():
            self.assertEqual(row["ModelID"], cdi)
            scale = patch.STANDARD_DISPLAY_SCALE if cdi == 90506 else 1.0                 # the standard's own height
            self.assertEqual((row["CreatureModelScale"], row["CreatureModelAlpha"]), (scale, 255))
            self.assertEqual((row["TextureVariation_1"], row["TextureVariation_2"], row["TextureVariation_3"]),
                             ("", "", ""))

    def test_the_portal_models_are_the_ones_the_stock_effects_name(self):
        for effect, cmd in ((3595, 90501), (3593, 90502), (3591, 90503), (3594, 90504), (3592, 90505)):
            stock = self.stock_effect[effect]["FileName"].lower().replace("spells\\", "")
            self.assertEqual(self.cmd[cmd]["ModelName"].lower().replace("spells\\", ""), stock, (effect, cmd))

    def test_the_gameobject_displays_are_the_mined_hammer_and_the_stock_hammer(self):
        self.assertEqual(self.godi[90002]["ModelName"], "SPELLS\\mace_2h_sulfuras_d_01.M2")
        self.assertEqual(self.godi[90003]["ModelName"].lower(), patch.STOCK_GODI_FALLBACK_MODEL)
        for row in self.godi.values():
            self.assertLess(row["GeoBoxMinX"], row["GeoBoxMaxX"])
            self.assertLess(row["GeoBoxMinY"], row["GeoBoxMaxY"])
            self.assertLess(row["GeoBoxMinZ"], row["GeoBoxMaxZ"])
        # the stock rows 9022 and 9229 are the precedent for an item component as an object model
        stock = _dbc("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO)
        self.assertTrue(stock[9229]["ModelName"].lower().startswith("item\\objectcomponents\\weapon\\"))


@NEEDS_DBC
class ModelInfoTest(unittest.TestCase):
    def test_every_minted_display_has_exactly_one_row_with_a_hit_box(self):
        by_display = {}
        for d, radius, reach, gender, other in patch.NEW_MODEL_INFO:
            self.assertNotIn(d, by_display)
            by_display[d] = (radius, reach)
            self.assertGreater(radius, 0)                                             # RB-10
            self.assertGreater(reach, 0)
        for cdi in range(90500, 90507):
            self.assertIn(cdi, by_display)
        self.assertEqual(by_display[90506], (0.5, 1.5))
        self.assertEqual(by_display[90500], (0.5, 1.0))
        self.assertEqual(by_display[29538], (2.0, 3.0))

    def test_the_salamander_rows_follow_the_stock_ratio(self):
        cdi = _dbc("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO)
        rows = {d: (r, c) for d, r, c in patch.STOCK_MODEL_INFO}
        new = {d: (r, c) for d, r, c, _g, _o in patch.NEW_MODEL_INFO}
        for display in (12391, 29538):
            scale = cdi[display]["CreatureModelScale"]
            radius, reach = rows.get(display) or new[display]
            self.assertAlmostEqual(radius, scale, places=3)
            self.assertAlmostEqual(reach, 1.5 * scale, places=3)
            self.assertEqual(cdi[display]["ModelID"], 1151)                           # SalamanderMale

    def test_the_stock_rows_updated_are_0_0_and_worn_by_no_live_creature_the_spear_is_left_alone(self):
        self.assertEqual({d for d, *_ in patch.STOCK_MODEL_INFO}, {12391, 22814})
        self.assertEqual(patch.MODEL_INFO_LEFT_STOCK, (24931,))
        self.assertTrue({d for d, *_ in patch.STOCK_MODEL_INFO}.isdisjoint(patch.MODEL_INFO_LEFT_STOCK))
        base = (TOOL_ROOT.parents[1] / "data" / "sql" / "base" / "db_world" / "creature_model_info.sql").read_text()
        for display in (12391, 22814, 24931):
            self.assertRegex(base, rf"\n\({display},0,0,\d,0,0\)")                    # the stock 0 / 0 rows

    def test_the_sql_orders_the_model_info_after_the_display_rows_and_before_the_game_object_rows(self):
        sql = patch.build_pending_sql()
        order = [sql.index(t) for t in ("spellvisual_dbc", "creaturemodeldata_dbc", "creaturedisplayinfo_dbc",
                                        "creature_model_info", "gameobjectdisplayinfo_dbc")]
        self.assertEqual(order, sorted(order))
        self.assertIn("DELETE FROM `creature_model_info` WHERE `DisplayID` IN (29538, 90500, 90501, 90502, 90503, "
                      "90504, 90505, 90506);", sql)
        self.assertIn("UPDATE `creature_model_info` SET `BoundingRadius` = 2.5, `CombatReach` = 3.75 "
                      "WHERE `DisplayID` = 12391;", sql)
        self.assertIn("UPDATE `creature_model_info` SET `BoundingRadius` = 1.5, `CombatReach` = 2.0 "
                      "WHERE `DisplayID` = 22814;", sql)
        self.assertNotIn("24931", sql)


@NEEDS_DBC
class SqlTest(unittest.TestCase):
    def test_the_pending_rev_equals_the_script_output(self):
        self.assertTrue(REV_FILE.is_file(), REV_FILE)
        self.assertEqual(REV_FILE.read_text(), patch.build_pending_sql())

    def test_the_sql_is_a_range_delete_of_exactly_the_minted_ids(self):
        sql = patch.build_pending_sql()
        for table, first, last in (("spellvisual_dbc", 94260, 94272), ("creaturemodeldata_dbc", 90500, 90506),
                                   ("creaturedisplayinfo_dbc", 90500, 90506),
                                   ("gameobjectdisplayinfo_dbc", 90002, 90003)):
            self.assertIn(f"DELETE FROM `{table}` WHERE `ID` BETWEEN {first} AND {last};", sql)
        self.assertFalse([line for line in sql.split("\n") if len(line) > 120])
        self.assertNotIn("4294967295", sql)                                           # signed columns
        self.assertNotIn("  \n", sql)
        self.assertTrue(sql.endswith(";\n"))

    def test_every_insert_has_its_delete_first(self):
        sql = patch.build_pending_sql()
        for match in re.finditer(r"INSERT INTO `(\w+)`", sql):
            table = match.group(1)
            self.assertIn(f"DELETE FROM `{table}`", sql[:match.start()], table)


@NEEDS_DBC
class MarkersCoexistTest(unittest.TestCase):
    """The boss-mechanics markers patch clears its old slice 90500-90699 by name; nothing here is a marker row."""

    @staticmethod
    def _like_to_regex(pattern: str) -> re.Pattern:
        """MySQL LIKE (case-insensitive collation) with `\\_` as a literal underscore, `_` any char, `%` any run."""
        out, i = "", 0
        while i < len(pattern):
            c = pattern[i]
            if c == "\\" and i + 1 < len(pattern):
                out += re.escape(pattern[i + 1])
                i += 2
                continue
            out += "." if c == "_" else ".*" if c == "%" else re.escape(c)
            i += 1
        return re.compile(f"^{out}$", re.IGNORECASE | re.DOTALL)

    def test_no_row_here_is_named_bm(self):
        for row in patch.build_creature_model_rows():
            self.assertNotIn("bm_", row["ModelName"].lower())
        for row in patch.build_creature_display_rows():
            self.assertFalse(row["TextureVariation_1"].lower().startswith("bm_"))
        for row in patch.build_effect_name_rows() + patch.build_gameobject_display_rows():
            self.assertNotIn("bm_", row.get("FileName", row.get("ModelName", "")).lower())

    def test_the_markers_ownership_test_never_claims_one_of_these_rows(self):
        for table, builder in ((dbcfmt.CREATUREMODELDATA, patch.build_creature_model_rows),
                               (dbcfmt.CREATUREDISPLAYINFO, patch.build_creature_display_rows)):
            for row in builder():
                self.assertFalse(markers._owned(table, row), row["ID"])
        self.assertLess(markers.BLOCK_LAST_ID, 94000)
        self.assertGreater(markers.FIRST_ID, 90699)
        self.assertEqual((markers.OLD_FIRST_ID, markers.OLD_LAST_ID), (90500, 90699))

    def test_the_markers_sql_guards_match_none_of_these_rows(self):
        sql = markers.build_pending_sql(markers.build_displays(False))
        guards = re.findall(r"`(\w+)` LIKE '((?:[^'\\]|\\.)*)'", sql)
        self.assertEqual({column for column, _ in guards}, {"ModelName", "TextureVariation_1"})
        by_column = {column: self._like_to_regex(pattern.replace("\\\\", "\\")) for column, pattern in guards}
        for row in patch.build_creature_model_rows():
            self.assertIsNone(by_column["ModelName"].match(row["ModelName"]), row["ModelName"])
        for row in patch.build_creature_display_rows():
            self.assertIsNone(by_column["TextureVariation_1"].match(row["TextureVariation_1"]), row["ID"])
        # the guard does match the markers' own old rows (so the pattern under test is the real one)
        self.assertIsNotNone(by_column["ModelName"].match("SPELLS\\bm_disc_red.mdx"))
        self.assertIsNotNone(by_column["TextureVariation_1"].match("bm_disc_white"))
        # and the markers' deletes that are not name-guarded cover only 91000 and up
        for match in re.finditer(r"DELETE FROM `(\w+)` WHERE `ID` BETWEEN (\d+) AND (\d+)([^;]*);", sql):
            if int(match.group(2)) < 91000:
                self.assertIn("LIKE", match.group(4), match.group(0))

    def _scratch(self, tmp: Path) -> Path:
        dest = tmp / "DBFilesClient"
        dest.mkdir()
        for name in ("CreatureModelData.dbc", "CreatureDisplayInfo.dbc"):
            shutil.copyfile(patch.DBC_DIR / name, dest / name)
        return dest

    def _mine(self, dbc_dir: Path) -> None:
        patch._merge(dbc_dir / "CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, patch.build_creature_model_rows())
        patch._merge(dbc_dir / "CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO,
                     patch.build_creature_display_rows())

    def _theirs(self, dbc_dir: Path, displays) -> None:
        markers.merge_block(dbc_dir / "CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA,
                            [markers.model_row(d) for d in displays])
        markers.merge_block(dbc_dir / "CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO,
                            [markers.display_row(d) for d in displays])

    def _assert_mine_intact(self, dbc_dir: Path) -> None:
        cmd = _by_id(dbcfile.read_dbc(dbc_dir / "CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA))
        cdi = _by_id(dbcfile.read_dbc(dbc_dir / "CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO))
        for row in patch.build_creature_model_rows():
            self.assertTrue(patch._same_row(cmd[row["ID"]], row), row["ID"])
        for row in patch.build_creature_display_rows():
            self.assertTrue(patch._same_row(cdi[row["ID"]], row), row["ID"])

    def test_the_markers_merge_leaves_the_rows_alone_whichever_runs_first(self):
        displays = markers.build_displays(False)
        with tempfile.TemporaryDirectory() as tmp:
            # ours, then the markers (with a stale marker row planted in the old slice, which it must still clear)
            ours_first = self._scratch(Path(tmp) / "a") if (Path(tmp) / "a").mkdir() is None else None
            self._mine(ours_first)
            stale = _by_id(dbcfile.read_dbc(ours_first / "CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA))
            self.assertNotIn(90600, stale)
            plant = markers.model_row(displays[0])
            plant["ID"] = 90600
            patch._merge(ours_first / "CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, [plant])
            self._theirs(ours_first, displays)
            self._assert_mine_intact(ours_first)
            after = _by_id(dbcfile.read_dbc(ours_first / "CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA))
            self.assertNotIn(90600, after)                                             # theirs: cleared by name
            self.assertIn(displays[0].id, after)                                       # and theirs are all there
            # the markers, then ours
            theirs_first = self._scratch(Path(tmp) / "b") if (Path(tmp) / "b").mkdir() is None else None
            self._theirs(theirs_first, displays)
            self._mine(theirs_first)
            self._assert_mine_intact(theirs_first)
            cmd = _by_id(dbcfile.read_dbc(theirs_first / "CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA))
            self.assertIn(displays[-1].id, cmd)
            # a second markers run after both still leaves ours
            self._theirs(theirs_first, displays)
            self._assert_mine_intact(theirs_first)


@NEEDS_DBC
class StandardDisplayTest(unittest.TestCase):
    """90506: the burning standard, a skull-and-feather spear standing in the ground (KT-MC asked for it)."""

    def setUp(self):
        self.cmd = _by_id(patch.build_creature_model_rows())[90506]
        self.cdi = _by_id(patch.build_creature_display_rows())[90506]
        self.template = _dbc("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA)[patch.STANDARD_TEMPLATE_CMD]

    def test_it_is_a_stock_doodad_model_on_its_own_rows(self):
        self.assertEqual(self.cmd["ModelName"], patch.MODEL_STANDARD)
        self.assertTrue(self.cmd["ModelName"].lower().endswith("weapons\\skullspear01.mdx"))
        self.assertEqual(self.cdi["ModelID"], 90506)
        for column in ("Flags", "SizeClass", "BloodID", "SoundID", "ModelScale"):
            self.assertEqual(self.cmd[column], self.template[column], column)           # the Uldaman doodad settings
        # the same model the stock game object display 2067 draws
        godi = _dbc("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO)[2067]
        self.assertEqual(godi["ModelName"].lower(), patch.MODEL_STANDARD.lower())

    def test_the_size_is_the_displays_scale_and_the_creatures_scale_stays_one(self):
        (_, _, min_z), (_, _, max_z) = patch.STANDARD_BOX
        self.assertAlmostEqual((max_z - min_z) * self.cdi["CreatureModelScale"], 5.0, delta=0.05)
        self.assertEqual(self.cmd["ModelScale"], 1.0)
        for cdi in range(90500, 90506):
            self.assertEqual(_by_id(patch.build_creature_display_rows())[cdi]["CreatureModelScale"], 1.0)

    def test_the_box_stands_up_with_its_base_near_zero_and_has_a_hit_box(self):
        low = [patch.bits_to_float(self.cmd[f"GeoBoxMin{a}"]) for a in "XYZ"]
        high = [patch.bits_to_float(self.cmd[f"GeoBoxMax{a}"]) for a in "XYZ"]
        sizes = [h - l for l, h in zip(low, high)]
        self.assertEqual(sizes.index(max(sizes)), 2)                                  # Z is the long axis
        self.assertGreater(sizes[2], 5 * max(sizes[0], sizes[1]))                       # a pole, not a plank
        self.assertAlmostEqual(low[2], 0.0, delta=0.05)                                 # the base sits at the ground
        self.assertGreaterEqual(self.cmd["CollisionWidth"], 0.5)
        self.assertGreaterEqual(self.cmd["CollisionWidth"] * self.cdi["CreatureModelScale"], 0.5)
        self.assertAlmostEqual(self.cmd["CollisionHeight"], sizes[2], delta=0.05)
        self.assertEqual((self.template["CollisionWidth"], self.template["CollisionHeight"]), (0.0, 0.0))

    @unittest.skipIf(_backup_listing("common-2") is None, "Ascension backup not readable here")
    def test_the_models_vertex_bounds_are_the_box_and_it_is_static_and_texture_safe(self):
        listing = _backup_listing("common-2")
        for name in patch.STANDARD_ARCHIVE_FILES:
            self.assertIn(name.lower(), listing, name)
        with tempfile.TemporaryDirectory() as tmp:
            dest = Path(tmp) / "model.m2"
            patch._extract_one(patch.STANDARD_ARCHIVE, patch.STANDARD_ARCHIVE_FILES[0], dest, Path(tmp))
            data = dest.read_bytes()
        count, offset = struct.unpack_from("<II", data, 0x3C)
        vertices = [struct.unpack_from("<3f", data, offset + 48 * i) for i in range(count)]
        low = tuple(min(v[k] for v in vertices) for k in range(3))
        high = tuple(max(v[k] for v in vertices) for k in range(3))
        for got, want in zip(low + high, patch.STANDARD_BOX[0] + patch.STANDARD_BOX[1]):
            self.assertAlmostEqual(got, want, places=5)
        self.assertEqual(struct.unpack_from("<I", data, 0x2C)[0], 1)                    # one bone: static
        self.assertEqual(struct.unpack_from("<I", data, 0x1C)[0], 1)                    # one animation (Stand)
        self.assertEqual(struct.unpack_from("<I", data, 0x12C)[0], 0)                   # no particle emitters
        self.assertEqual({kind for kind, _ in patch.texture_names(data)}, {0})          # no type-2 object skin

    def test_the_model_info_and_the_sql(self):
        self.assertIn((90506, 0.5, 1.5, 2, 0), patch.NEW_MODEL_INFO)
        sql = patch.build_pending_sql()
        start = sql.index("(90506, 0, 'World")
        row = sql[start:sql.index(");", start) + 2].replace("\n    ", " ")
        self.assertIn("-0.160319, -0.161776, -0.013841, 0.140057, 0.188624, 3.039112", row)   # floats, not bit patterns
        self.assertIn("0.6, 3.05, 0.0", row)
        self.assertNotRegex(row, r"\b\d{9,}\b")
        self.assertIn("(90506, 90506, 0, 0, 1.64, 255,", sql)

    def test_the_harpoon_display_and_its_model_info_are_untouched(self):
        self.assertNotIn(24931, {d for d, *_ in patch.NEW_MODEL_INFO} | {d for d, *_ in patch.STOCK_MODEL_INFO})
        self.assertEqual(patch.MODEL_INFO_LEFT_STOCK, (24931,))
        self.assertNotIn("24931", patch.build_pending_sql())
        self.assertEqual([r for r in patch.build_creature_model_rows() if r["ID"] == 2785], [])

    def test_the_constants_split_the_harpoon_from_the_standard(self):
        v = _visuals()
        self.assertEqual((v.CDI_STANDARD_SPEAR, v.BRAND_CDI_KORO_STANDARD, v.SUL_CDI_STANDARD), (90506,) * 3)
        self.assertEqual((v.BRAND_CDI_KORO_SPEAR, v.SUL_CDI_SPEAR), (24931, 24931))
        self.assertEqual(v.CDI_STANDARD_SPEAR, patch.CDI_STANDARD_SPEAR)
        self.assertIn(90506, v.MINTED_CREATURE_DISPLAYS)

    def test_the_brands_file_dresses_the_standard_in_it(self):
        text = (VISUALS_FILE.parent / "brands.py").read_text(encoding="utf-8")
        self.assertIn("creature_model(NPC_BRAND_STANDARD, display_id=BRAND_CDI_KORO_STANDARD)", text)
        self.assertNotIn("BRAND_CDI_KORO_SPEAR", text)


class ModelEditTest(unittest.TestCase):
    @staticmethod
    def _fake_model(types=(2, 0, 0)) -> bytes:
        """A minimal M2: magic, a three-entry texture table at 0x100 and the names behind it."""
        data = bytearray(0x200)
        data[:4] = b"MD20"
        names = [b"", b"ITEM\\OBJECTCOMPONENTS\\SHIELD\\ARMORREFLECT4.BLP\0",
                 b"ITEM\\OBJECTCOMPONENTS\\WEAPON\\MACE_2H_SULFURAS_D_01ORIGINAL.BLP\0"]
        at = 0x160
        struct.pack_into("<II", data, m2_patch.OFS_TEXTURES, len(types), 0x100)
        for i, (kind, name) in enumerate(zip(types, names)):
            if name:
                data[at:at + len(name)] = name
                struct.pack_into("<IIII", data, 0x100 + 16 * i, kind, 0, len(name), at)
                at += len(name)
            else:
                struct.pack_into("<IIII", data, 0x100 + 16 * i, kind, 0, 0, 0)
        return bytes(data)

    def test_the_object_skin_becomes_the_originals_hard_coded_path(self):
        before = self._fake_model()
        after = patch.harden_object_skin(before)
        self.assertEqual(len(after), len(before))
        names = patch.texture_names(after)
        self.assertEqual([k for k, _ in names], [0, 0, 0])
        self.assertTrue(names[0][1].endswith("MACE_2H_SULFURAS_D_01ORIGINAL.BLP"))
        self.assertEqual(names[0][1], names[2][1])
        changed = [i for i in range(len(before)) if before[i] != after[i]]
        self.assertTrue(set(changed) <= set(range(0x100, 0x110)))                     # only the first entry
        self.assertEqual(patch.harden_object_skin(after), after)                      # idempotent

    def test_a_model_of_another_shape_is_refused(self):
        with self.assertRaises(m2_patch.M2Error):
            patch.harden_object_skin(b"MD21" + bytes(0x200))
        with self.assertRaises(m2_patch.M2Error):
            patch.harden_object_skin(self._fake_model(types=(2, 2, 0)))
        no_name = bytearray(self._fake_model(types=(2, 0, 0)))
        struct.pack_into("<IIII", no_name, 0x100 + 32, 0, 0, 0, 0)
        struct.pack_into("<IIII", no_name, 0x100 + 16, 0, 0, 0, 0)
        with self.assertRaises(m2_patch.M2Error):
            patch.harden_object_skin(bytes(no_name))

    @unittest.skipIf(_backup_listing("patch-TW") is None, "Ascension backup not readable here")
    def test_the_mined_model_gets_exactly_the_one_edit(self):
        data = _sulfuras_model()
        self.assertIsNotNone(data)
        self.assertEqual(len(data), 59152)
        before = patch.texture_names(data)
        self.assertEqual([k for k, _ in before], [2, 0, 0, 0])
        after_bytes = patch.harden_object_skin(data)
        after = patch.texture_names(after_bytes)
        self.assertEqual([k for k, _ in after], [0, 0, 0, 0])
        self.assertEqual([n.upper() for _, n in after], [
            "ITEM\\OBJECTCOMPONENTS\\WEAPON\\MACE_2H_SULFURAS_D_01ORIGINAL.BLP",
            "ITEM\\OBJECTCOMPONENTS\\SHIELD\\ARMORREFLECT4.BLP",
            "ITEM\\OBJECTCOMPONENTS\\WEAPON\\MACE_2H_SULFURAS_D_01ORIGINAL.BLP",
            "WORLD\\EXPANSION02\\DOODADS\\RUBYSANCTUM\\SMOKE_04.BLP"])
        self.assertEqual(len(after_bytes), len(data))
        self.assertLessEqual(sum(a != b for a, b in zip(data, after_bytes)), 12)
        self.assertEqual(patch.harden_object_skin(after_bytes), after_bytes)

    @unittest.skipIf(_backup_listing("patch-TW") is None, "Ascension backup not readable here")
    def test_every_texture_the_model_names_is_shipped_or_stock(self):
        data = patch.harden_object_skin(_sulfuras_model())
        shipped = {f"{patch.SULFURAS_ARCHIVE_DIR}/{name}".lower() for name in patch.SULFURAS_FILES}
        stock_listing = _backup_listing("patch-3") | (_backup_listing("common") or frozenset())
        for _kind, name in patch.texture_names(data):
            path = name.replace("\\", "/").lower()
            if path in shipped:
                continue
            if path.endswith("shield/armorreflect4.blp"):
                continue                                                              # named, drawn by no batch
            self.assertIn(path, stock_listing, path)


class AssetTest(unittest.TestCase):
    def test_the_asset_list_is_one_model_one_skin_one_texture_all_from_patch_tw(self):
        self.assertEqual(patch.SULFURAS_FILES, ("mace_2h_sulfuras_d_01.m2", "mace_2h_sulfuras_d_0100.skin",
                                                "mace_2h_sulfuras_d_01original.blp"))
        self.assertEqual(patch.ASSET_ARCHIVE, "patch-TW")
        paths = patch.asset_paths()
        self.assertEqual(set(paths), set(patch.SULFURAS_FILES))
        self.assertEqual(paths["mace_2h_sulfuras_d_01.m2"].parent.name, "SPELLS")
        self.assertEqual(paths["mace_2h_sulfuras_d_01original.blp"].parent,
                         patch.EXTRA_DIR / "ITEM" / "OBJECTCOMPONENTS" / "WEAPON")

    @unittest.skipIf(_backup_listing("patch-TW") is None, "Ascension backup not readable here")
    def test_every_file_named_exists_in_patch_tw(self):
        listing = _backup_listing("patch-TW")
        for name in patch.SULFURAS_FILES:
            self.assertIn(f"{patch.SULFURAS_ARCHIVE_DIR}/{name}".lower(), listing, name)

    @unittest.skipIf(_backup_listing("patch-3") is None, "Ascension backup not readable here")
    def test_the_smoke_texture_is_in_the_stock_patch_3(self):
        self.assertIn("world/expansion02/doodads/rubysanctum/smoke_04.blp", _backup_listing("patch-3"))

    @unittest.skipIf(_backup_listing("common-2") is None, "Ascension backup not readable here")
    def test_the_stock_models_the_rows_name_are_in_the_client(self):
        listing = _backup_listing("common-2")
        for color in ("blue", "yellow", "red", "green", "purple"):
            self.assertIn(f"spells/creature_spellportallarge_{color}.m2", listing)
            self.assertIn(f"spells/creature_spellportallarge_{color}00.skin", listing)
        self.assertIn("item/objectcomponents/weapon/hammer_2h_standard_e_01.m2", listing)

    @NEEDS_DBC
    def test_the_shipped_models_the_effects_name_are_in_the_shared_spells_folder_of_a_deploy_checkout(self):
        # the checkout's SPELLS/ is a link into the shared checkout; an empty one (a fresh clone) skips
        spells = patch.SPELLS_DIR
        if not (spells / "magmazone.m2").is_file():
            self.skipTest("no SPELLS working copy here")
        self.assertEqual(patch.check_shipped_assets(), [])

    def test_the_staged_files_are_in_the_working_copy_after_extract(self):
        missing = [p.name for p in patch.asset_paths().values() if not p.is_file()]
        if missing:
            self.skipTest(f"not extracted here yet (python3 patch_molten_core_vfx_models.py --extract): {missing}")
        data = patch.asset_paths()["mace_2h_sulfuras_d_01.m2"].read_bytes()
        self.assertEqual(patch.harden_object_skin(data), data)                        # extracted means hardened


class ConstantsTest(unittest.TestCase):
    def setUp(self):
        self.v = _visuals()

    def test_minted_names_match_the_patch_script(self):
        v = self.v
        for name in MINTED_SV_NAMES:
            self.assertEqual(getattr(v, name), getattr(patch, name), name)
        self.assertEqual(sorted(v.MINTED_SPELL_VISUALS), list(range(94260, 94273)))
        self.assertEqual(sorted(getattr(v, n) for n in MINTED_SV_NAMES), sorted(v.MINTED_SPELL_VISUALS))
        self.assertEqual(sorted(v.MINTED_CREATURE_DISPLAYS), list(patch.DISPLAY_IDS))
        self.assertEqual((v.CDI_BURIED_SULFURAS, v.CDI_PORTAL_BLUE, v.CDI_PORTAL_GOLD, v.CDI_PORTAL_RED,
                          v.CDI_PORTAL_GREEN, v.CDI_PORTAL_PURPLE),
                         (patch.CDI_BURIED_SULFURAS, patch.CDI_PORTAL_BLUE, patch.CDI_PORTAL_GOLD,
                          patch.CDI_PORTAL_RED, patch.CDI_PORTAL_GREEN, patch.CDI_PORTAL_PURPLE))
        self.assertEqual(v.MINTED_GAMEOBJECT_DISPLAYS, (patch.GODI_BURIED_SULFURAS,
                                                        patch.GODI_BURIED_SULFURAS_STOCK))
        self.assertEqual(v.PORTAL_SCALE, patch.PORTAL_SCALE)

    def test_every_minted_id_is_inside_the_reservation(self):
        reservation = IDS["reservations"]["molten_core"]
        for sv in self.v.MINTED_SPELL_VISUALS:
            self.assertTrue(reservation["spellvisual"]["start"] <= sv <= reservation["spellvisual"]["end"], sv)
        for cdi in self.v.MINTED_CREATURE_DISPLAYS:
            self.assertTrue(reservation["creaturedisplayinfo"]["start"] <= cdi
                            <= reservation["creaturedisplayinfo"]["end"], cdi)
        for godi in self.v.MINTED_GAMEOBJECT_DISPLAYS:
            self.assertTrue(reservation["gameobjectdisplayinfo"]["start"] <= godi
                            <= reservation["gameobjectdisplayinfo"]["end"], godi)

    def test_every_id_constant_has_exactly_one_kind_and_tuples_are_one_kind(self):
        wired = self.v._wired()
        self.assertGreater(len(wired), 200)
        for name, value in wired.items():
            self.v._kind(name)                                                         # raises on a bad name
            for item in (value if isinstance(value, tuple) else (value,)):
                self.assertIs(type(item), int, name)
        # no id-shaped constant hides under a name without a kind token
        stray = [n for n, value in vars(self.v).items()
                 if n.isupper() and n not in wired and type(value) is int and not n.startswith("_")]
        self.assertEqual(stray, [])

    def test_every_boss_code_has_constants(self):
        names = self.v._wired()
        for code in self.v.BOSS_CODES:
            self.assertTrue([n for n in names if n.startswith(f"{code}_")], code)

    def test_the_vr_per_boss_block_is_wired_as_written(self):
        v = self.v
        for code, block in VR_BLOCK.items():
            for name, value in block.items():
                self.assertEqual(getattr(v, f"{code}_{name}"), value, f"{code}_{name}")

    def test_the_portal_displays_replace_the_handoffs_effect_ids(self):
        v = self.v
        self.assertEqual(v.SHA_CDI_PORTAL_ALL, (90501, 90502, 90503, 90504, 90505))
        self.assertEqual((v.SHA_CDI_PORTAL_BLUE, v.SHA_CDI_PORTAL_GOLD, v.SHA_CDI_PORTAL_RED, v.SHA_CDI_PORTAL_GREEN,
                          v.SHA_CDI_PORTAL_PURPLE), v.SHA_CDI_PORTAL_ALL)
        self.assertEqual(v.PORTAL_PAIR_ORDER, ("blue", "gold", "red", "green", "purple"))
        self.assertEqual(v.BRAND_CDI_MAZJ_PORTAL_BLUE, 90501)
        self.assertEqual(v.BRAND_CDI_MAZJ_PORTAL_GOLD, 90502)
        handoff_ids = {3591, 3592, 3593, 3594, 3595, 3596, 3597, 3598, 3599}
        self.assertFalse(handoff_ids & v.WIRED_CREATURE_DISPLAYS, "SVEN ids are not creature displays")

    @NEEDS_DBC
    def test_the_handoffs_portal_ids_are_not_portal_displays(self):
        cdi = _dbc("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO)
        cmd = _dbc("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA)
        effects = _dbc("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME)
        for ident in (3591, 3592, 3593, 3594, 3595):
            self.assertIn("portal", effects[ident]["FileName"].lower(), ident)        # the effect id is the portal
            self.assertNotIn("portal", cmd[cdi[ident]["ModelID"]]["ModelName"].lower(), ident)   # the display is not

    def test_no_wrong_look_is_wired_as_a_primary(self):
        v = self.v
        for name, value in v._wired().items():
            if v._kind(name) != "sv" or name.endswith(("_ALT", "_ALT2", "_SHAKE")) or "_SHAKE_" in name:
                continue
            for item in (value if isinstance(value, tuple) else (value,)):
                if item in WRONG_SPELL_VISUALS:
                    self.assertIn(name, ALLOWED_PRIMARY.get(item, set()),
                                  f"{name} = {item}: {WRONG_SPELL_VISUALS[item]}")

    def test_the_banned_ids_that_are_kept_only_as_alternates_or_shakes(self):
        v = self.v
        self.assertEqual(v.LUC_SV_FLAMESTRIKE, 90508)
        self.assertEqual(v.LUC_SV_FLAMESTRIKE_ALT, 10383)
        self.assertEqual((v.LUC_SV_SMASH_SHAKE, v.GEH_SV_TREMOR_SHAKE, v.GOL_SV_EARTHQUAKE_SHAKE),
                         (5559, 2643, 5424))
        self.assertEqual(v.RAG_SV_TRAP, 90900)                                         # not SV 4500, Immolate
        self.assertEqual((v.RAG_SV_SMASH_IMPACT, v.RAG_SV_HAMMER_GLOW, v.RAG_GODI_HAMMER), (5679, 94272, 90002))
        self.assertEqual((v.GAR_SV_CRACKED, v.GAR_SV_CRACKED_H), (94260, 94261))
        self.assertEqual((v.GED_SV_LAVA_FLOOR, v.GED_SV_LAVA_FLOOR_SMALL), (94266, 94267))
        self.assertEqual(v.SUL_SV_SPEAR_RETURN, v.SUL_SV_SPEAR)                        # not SV 121
        self.assertEqual(v.GOL_SV_CHAIN, 94013)                                        # not SV 7761
        self.assertEqual(v.SHA_SV_BEAM, 9204)                                          # not SV 262
        self.assertEqual(v.MAJ_SV_WARD, 154)                                           # not SV 1743
        self.assertEqual(v.RAG_SV_SEED, 11840)                                         # not the Seed of Corruption
        self.assertEqual(v.RAG_SV_WALL, (94268, 94269, 94270))
        self.assertEqual(v.RAG_SV_WALL_ALT, 90508)

    def test_an_alternate_differs_from_its_primary(self):
        v = self.v
        pairs = 0
        for name, value in vars(v).items():
            for suffix in ("_ALT", "_ALT2"):
                if name.endswith(suffix) and name[:-len(suffix)] in vars(v):
                    pairs += 1
                    self.assertNotEqual(value, vars(v)[name[:-len(suffix)]], name)
        self.assertGreater(pairs, 15)

    def test_the_stock_and_shipped_lists_split_at_90000(self):
        v = self.v
        self.assertTrue(all(i < 90000 for i in v.STOCK_SPELL_VISUALS + v.STOCK_CREATURE_DISPLAYS
                            + v.STOCK_GAMEOBJECT_DISPLAYS))
        self.assertTrue(all(i >= 90000 for i in v.SHIPPED_SPELL_VISUALS + v.SHIPPED_CREATURE_DISPLAYS))
        self.assertFalse(set(v.SHIPPED_SPELL_VISUALS) & set(v.MINTED_SPELL_VISUALS))
        self.assertFalse(set(v.SHIPPED_CREATURE_DISPLAYS) & set(v.MINTED_CREATURE_DISPLAYS))
        self.assertIn(94013, v.SHIPPED_SPELL_VISUALS)                                  # Dire Maul's Chain Heat
        self.assertEqual(v.SHIPPED_CREATURE_DISPLAYS, (90003, 90871, 90874))
        self.assertEqual(v.STOCK_GAMEOBJECT_DISPLAYS[:2], (10, 51))

    def test_the_constants_module_is_skipped_by_the_package_loader(self):
        self.assertTrue(VISUALS_FILE.name.startswith("_"))

    def test_the_visuals_module_has_no_other_dungeon_names(self):
        text = (VISUALS_FILE.read_text(encoding="utf-8") + Path(patch.__file__).read_text(encoding="utf-8")).lower()
        for word in ("sun" + "ken", "ata" + "l'", "zul" + "'gurub", "zul" + "_gurub", "dream" + "scythe",
                     "hak" + "kar"):
            self.assertNotIn(word, text)


class StyleTest(unittest.TestCase):
    def test_no_overlong_line_trailing_whitespace_tab_stray_word_or_em_dash(self):
        for path in (Path(patch.__file__), Path(__file__), VISUALS_FILE, REV_FILE):
            if not path.is_file():
                continue
            text = path.read_text(encoding="utf-8")
            self.assertTrue(text.endswith("\n"), path.name)
            for number, line in enumerate(text.splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
                self.assertNotIn("\t", line, f"{path.name}:{number} tab")
                self.assertNotIn(chr(0x2014), line, f"{path.name}:{number} em dash")
                self.assertNotIn("can" + "cel", line.lower(), f"{path.name}:{number}")


class StockExistsTest(unittest.TestCase):
    """Against the hand-maintained working copy, when this checkout has one (var/ is gitignored)."""

    @unittest.skipUnless(_has_working_copy(), "no model-visual-dbc working copy in this checkout")
    def test_every_stock_and_shipped_id_exists_and_nothing_collides(self):
        self.assertTrue(patch.check_stock_ids())
        patch.check_no_collisions()


if __name__ == "__main__":
    unittest.main()
