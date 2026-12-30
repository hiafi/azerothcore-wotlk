"""
Sunken Temple visuals (Sunken Temple build, WP SUNK-V): patch_sunken_temple_vfx_models.py and
source/npcs/sunken_temple/_visuals.py.

Covered: every minted id sits inside the `sunken_temple` reservation (SpellVisual / Kit / EffectName / ModelAttach
94210-94259), the row ids and the spare ids staying free, no creature or game object display minted (90430-90439 spare),
the row builders (the 17 SpellVisuals of VISUALS-REPORT Part 2, the copies keeping everything but the field they
change), the six Defender power markers (a different feather and offset each), the creature_model_info row of CDI 12820,
the pending SQL on disk equal to what the script builds (RB-109), the constants module agreeing with the patch script,
none of the WRONG looks wired, every boss-code int being in a category tuple of its table, and the stock ids existing in
the working-copy DBCs (when this checkout has one).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_visuals.py
"""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import patch_sunken_temple_vfx_models as patch  # noqa: E402
from lib import source  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
VISUALS_FILE = TOOL_ROOT / "source" / "npcs" / "sunken_temple" / "_visuals.py"
REV_FILE = (TOOL_ROOT.parents[1] / "data" / "sql" / "updates" / "pending_db_world" / "rev_visuals_sunken_temple.sql")

# Looks the research had wrong (VISUALS-REPORT flags 1-17): none of these may be any SpellVisual constant.
WRONG_SPELL_VISUALS = {
    66883: "Slime Pool: a stalker plus a 42 yd one-shot cloud (the shipped goo States)",
    56861: "Gale (ice hands and a water missile; Gust 9801)",
    71939: "Nightmare Cloud (a red Banish glow; the shipped Dream Mist)",
    62589: "Nature's Fury (a missile; the Dream Lance)",
    35383: "Flame Patch (a 23 yd one-shot; the shipped flame State)",
    8314: "Flame Patch's SV: a 23 yd FireNova one-shot",
    28410: "Chains of Kel'Thuzad (1.6 yd pink chest; Shackle Undead)",
    7597: "Chains of Kel'Thuzad's SV",
    24324: "Blood Siphon spell id (a pose, no beam)",
    7271: "Blood Siphon's SV: a pose",
    4961: "Wing Buffet with the 18 yd healing ring (SV_WING_BUFFET)",
    3643: "Holy Nova: a one-shot (the shipped holyzone State)",
    7273: "Corrupted Blood: a one-shot missile (the red State)",
    336: "Waking Nightmare: a fear swirl (SV_WAKING_NIGHTMARE)",
    87: "Sleep: the stun pose (SV_SLEEP)",
    247: "Psychic Scream's 4.1 yd ring (SV_PSYCHIC_SCREAM)",
    8455: "Cave In: a 4.6 yd puff (the Maraudon lane dust)",
    15199: "Nightmare Cloud's SV: red Banish glow",
    9248: "Gale's SV: ice hands and a water missile",
    13206: "Nature's Fury's SV: a missile",
}
WRONG_DISPLAYS = {7804: "Eranikus the Chained: a Rabbit x0.01", 181: "Wanderer: reads as trash"}
# The Wanderer's display is wrong only as the Dreamwalker's body; D6H's brood Wanderer wears it (SH_HM_WANDERER_CDI).
WRONG_DISPLAY_EXCEPTIONS = {181: "SH_HM_WANDERER_CDI"}
MINTED_SV_NAMES = ("SV_WING_BUFFET", "SV_DREAM_LANCE", "SV_DREAM_CLOUD", "SV_PSYCHIC_SCREAM", "SV_WAKING_NIGHTMARE",
                   "SV_TAIL_SWEEP", "SV_SLEEP", "SV_GROUND_TREMOR", "SV_MARKERS", "SV_ACID_GOO_4", "SV_ACID_GOO_3",
                   "SV_ACID_BREATH", "SV_HOLY_NOVA_ZONE", "SV_DRAIN_BLOOD")


def _visuals():
    spec = importlib.util.spec_from_file_location("sunken_temple_visuals_under_test", VISUALS_FILE)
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
    def test_the_script_block_is_the_reservation(self):
        reservation = IDS["reservations"]["sunken_temple"]
        self.assertEqual(patch.VISUAL_BLOCK, reservation["spellvisual"])
        self.assertEqual(patch.VISUAL_BLOCK, {"start": 94210, "end": 94259})
        self.assertEqual(reservation["creaturedisplayinfo"], {"start": 90430, "end": 90439})
        self.assertNotIn("soundentries", reservation)
        self.assertNotIn("gameobjectdisplayinfo", reservation)

    @NEEDS_DBC
    def test_every_minted_id_is_inside_the_reservation(self):
        for _filename, _table, builder, block in patch._BUILDERS:
            for row in builder():
                self.assertTrue(block["start"] <= row["ID"] <= block["end"], (builder.__name__, row["ID"]))

    @NEEDS_DBC
    def test_the_row_ids(self):
        self.assertEqual([r["ID"] for r in patch.build_spellvisual_rows()], [*range(94210, 94227), 94230, 94231])
        kits = [94211, 94212, 94213, 94214, 94215, 94216, 94217, 94218, 94219, 94220, 94221, 94222, 94223, 94224,
                94225, 94226, 94230, 94231]
        self.assertEqual([r["ID"] for r in patch.build_kit_rows()], kits)
        effects = [94212, 94213, 94217, 94224, 94225, 94226, 94227, 94228, 94231]
        self.assertEqual([r["ID"] for r in patch.build_effect_name_rows()], effects)
        attaches = [94212, 94218, 94219, 94220, 94221, 94222, 94223, 94229]
        self.assertEqual([r["ID"] for r in patch.build_model_attach_rows()], attaches)

    @NEEDS_DBC
    def test_the_spare_ids_stay_free(self):
        minted = {r["ID"] for _f, _t, builder, _b in patch._BUILDERS for r in builder()}
        self.assertFalse({i for i in minted if i > 94231})

    def test_no_display_or_sound_table_is_touched(self):
        names = {b[0] for b in patch._BUILDERS}
        self.assertFalse({"SoundEntries.dbc", "GameObjectDisplayInfo.dbc", "CreatureDisplayInfo.dbc",
                          "CreatureModelData.dbc"} & names)
        self.assertEqual(_visuals().MINTED_CREATURE_DISPLAYS, ())
        self.assertEqual(_visuals().MINTED_GAMEOBJECT_DISPLAYS, ())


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

    def _copy_changes_only(self, new_id, stock_id, changed):
        row, original = self.sv[new_id], self.stock_sv[stock_id]
        for key in original:
            if key != "ID" and key not in changed:
                self.assertEqual(row[key], original[key], key)
        for key, value in changed.items():
            self.assertEqual(row[key], value, key)
            self.assertNotEqual(original[key], value, key)

    def test_the_wing_buffet_drops_only_the_healing_ring(self):
        self._copy_changes_only(94210, 4961, {"CastKit": 0})

    def test_the_dream_lance_is_chain_30_with_the_banish_chest(self):
        self._copy_changes_only(94211, 8940, {"ChannelKit": 94211, "StateKit": 0})
        kit, original = self.kit[94211], self.stock_kit[7568]
        self.assertEqual(kit["CharParamZero_1"], 30.0)                                # CHAIN 30 SoulBeam w2.00
        self.assertEqual(kit["ChestEffect"], 855)
        for key in original:
            if key != "ID":
                self.assertEqual(kit[key], original[key], key)

    def test_the_dream_cloud_is_a_state_with_fog_and_a_banish_chest(self):
        self.assertEqual(self._slots(self.sv[94212]), {"StateKit": 94212})
        attaches = [a for a in self.attach.values() if a["ParentSpellVisualKitID"] == 94212]
        self.assertEqual({a["SpellVisualEffectNameID"] for a in attaches}, {94212, 855})
        fog = self.effect[94212]
        self.assertEqual(fog["FileName"].lower(), self.stock_effect[3801]["FileName"].lower())
        self.assertLess(fog["Scale"], self.stock_effect[3801]["Scale"])               # 0.9 against the stock 1.5
        self.assertAlmostEqual(fog["Scale"], 0.9, places=5)

    def test_the_psychic_scream_is_a_15_yd_ring_with_the_stock_fear_state(self):
        self._copy_changes_only(94213, 247, {"CastKit": 94213})
        ring = self.effect[94213]
        self.assertEqual(ring["FileName"].lower(), self.stock_effect[376]["FileName"].lower())
        self.assertAlmostEqual(ring["Scale"], 7.4, places=5)
        self.assertAlmostEqual(4.1 * ring["Scale"] / 2, 15.0, delta=0.5)              # 15 yd radius (spec)
        kit = self.kit[94213]
        self.assertEqual((kit["AnimID"], kit["BaseEffect"]), (55, 94213))

    def test_the_waking_nightmare_is_a_cast_only_copy_with_a_red_impact(self):
        row = self.sv[94214]
        self.assertEqual(self._slots(row), {"CastKit": 218, "ImpactKit": 94214})      # no Fear State, no precast
        self.assertEqual(self.stock_sv[336]["StateKit"], 4031)
        self.assertEqual(self.kit[94214]["BaseEffect"], 585)                          # Nightmare_Impact_Base

    def test_the_tail_sweep_lands_in_dust(self):
        self._copy_changes_only(94215, 3879, {"ImpactKit": 94215})
        self.assertEqual(self.kit[94215]["BaseEffect"], 1303)                         # DustCloud_Land
        self.assertEqual(self.kit[94215]["SoundID"], self.stock_kit[4930]["SoundID"])

    def test_the_sleep_is_the_zzz_alone(self):
        self.assertEqual(self._slots(self.sv[94216]), {"StateKit": 94216})
        kit = self.kit[94216]
        self.assertEqual(kit["HeadEffect"], 255)                                      # Sleep_State_Head
        self.assertEqual(kit["AnimID"], 0)                                            # not SV 87's stun pose anim 14

    def test_the_ground_tremor_casts_on_anim_16_and_keeps_the_impact(self):
        self._copy_changes_only(94217, 858, {"CastKit": 94217})
        kit, original = self.kit[94217], self.stock_kit[894]
        self.assertEqual((kit["AnimID"], original["AnimID"]), (16, 32))
        self.assertEqual((kit["ShakeID"], kit["SoundID"]), (original["ShakeID"], original["SoundID"]))
        self.assertEqual(kit["BaseEffect"], 94217)

    def test_the_six_markers_are_six_different_feathers_at_six_offsets(self):
        feathers, offsets = [], []
        for i in range(6):
            sv = 94218 + i
            self.assertEqual(self._slots(self.sv[sv]), {"StateKit": sv})
            kit = self.kit[sv]
            self.assertEqual({k: v for k, v in kit.items() if v and k != "ID" and v != patch.NOFIELD}, {})
            attach = self.attach[sv]
            self.assertEqual(attach["ParentSpellVisualKitID"], sv)
            self.assertEqual(attach["AttachmentID"], patch.HEAD_ATTACHMENT)
            feathers.append(attach["SpellVisualEffectNameID"])
            offsets.append((attach["OffsetX"], attach["OffsetY"], attach["OffsetZ"]))
        self.assertEqual(len(set(feathers)), 6)
        self.assertEqual(len(set(offsets)), 6)
        stock = _dbc("SpellVisualEffectName.dbc", patch.dbcfmt.SPELLVISUALEFFECTNAME)
        names = {f: (self.effect.get(f) or stock[f])["FileName"].lower() for f in feathers}
        for name in names.values():
            self.assertIn("feathers\\featherbig", name)
        self.assertEqual({n.rsplit("featherbig", 1)[1] for n in names.values()}, {"red.mdx", "blue.mdx", "brown.mdx"})

    def test_the_acid_goo_rungs_are_green_quads_of_the_right_size(self):
        for sv, yards in ((94224, 4.0), (94225, 6.0)):
            self.assertEqual(self._slots(self.sv[sv]), {"StateKit": sv})
            self.assertEqual(self.kit[sv]["BaseEffect"], sv)
            self.assertEqual(self.effect[sv]["FileName"].lower(), "spells\\goo_flow_state.mdx")
            self.assertAlmostEqual(47.8 * self.effect[sv]["Scale"], yards, delta=0.05)
        # the 3 yd radius Circle of the heroic Acid Pool is the 6 yd one
        self.assertEqual(_visuals().DS_ACID_POOL, 94225)

    def test_the_acid_breath_copy_is_the_stock_breath_at_x0_6(self):
        self._copy_changes_only(94226, 2619, {"CastKit": 94226})
        kit, original = self.kit[94226], self.stock_kit[2373]
        self.assertEqual(kit["BreathEffect"], 94226)
        for key in original:
            if key not in ("ID", "BreathEffect"):
                self.assertEqual(kit[key], original[key], key)
        self.assertEqual(self.effect[94226]["FileName"].lower(), self.stock_effect[2980]["FileName"].lower())
        self.assertAlmostEqual(self.effect[94226]["Scale"], 0.6, places=5)

    def test_the_holy_nova_zone_is_an_area_look(self):
        # a dynamic object draws only the PersistentAreaKit: a StateKit left the zone as a bare drawn circle
        self.assertEqual(self._slots(self.sv[94230]), {"PersistentAreaKit": 94230})
        self.assertEqual(self.kit[94230]["WorldEffect"], 90507)

    def test_drain_blood_drips_then_breathes_red(self):
        self.assertEqual(self._slots(self.sv[94231]), {"PrecastKit": 13127, "CastKit": 94231})
        kit, original = self.kit[94231], self.stock_kit[13126]
        self.assertEqual((kit["AnimID"], kit["BreathEffect"]), (32, 94231))          # his model has anim 32, not 53
        for key in original:
            if key not in ("ID", "BreathEffect"):
                self.assertEqual(kit[key], original[key], key)
        self.assertEqual(self.effect[94231]["FileName"].lower(), self.stock_effect[5706]["FileName"].lower())
        self.assertAlmostEqual(17.8 * 2.5 * self.effect[94231]["Scale"], 20.0, delta=3.0)     # the 20 yd cone

    def test_the_effect_rows_have_a_valid_scale_range(self):
        for row in self.effect.values():
            self.assertGreater(row["Scale"], 0)
            self.assertEqual(row["MaxAllowedScale"], 100.0)

    def test_every_kit_effect_and_attach_reference_resolves(self):
        known_effects = set(self.stock_effect) | set(self.effect)
        for kit in self.kit.values():
            for field in ("BaseEffect", "HeadEffect", "BreathEffect", "ChestEffect", "WorldEffect"):
                if kit[field]:
                    self.assertIn(kit[field], known_effects, (kit["ID"], field))
        for attach in self.attach.values():
            self.assertIn(attach["SpellVisualEffectNameID"], known_effects)
            self.assertIn(attach["ParentSpellVisualKitID"], self.kit)
        known_kits = set(self.stock_kit) | set(self.kit)
        for sv in self.sv.values():
            for kit in self._slots(sv).values():
                self.assertIn(kit, known_kits, sv["ID"])


class ModelInfoTest(unittest.TestCase):
    def test_the_translucent_drake_twin_gets_a_hittable_row(self):
        self.assertEqual(patch.NEW_MODEL_INFO, ((12820, 2.25, 4.5, 2, 0),))
        for _display, radius, reach, _g, _o in patch.NEW_MODEL_INFO:
            self.assertGreater(radius, 0)                                             # RB-10
            self.assertGreater(reach, 0)
        self.assertEqual(_visuals().MODEL_INFO_ROW_CDI, (12820,))
        self.assertEqual(_visuals().MH_DREAM_BODY_CDI, 12820)

    @NEEDS_DBC
    def test_the_row_matches_its_sibling_display_7553(self):
        # 12820 and 7553 are both the DrakeSkin model at display scale 1.5: the same radius and reach (Dreamscythe's).
        cdi = _dbc("CreatureDisplayInfo.dbc", patch.dbcfmt.CREATUREDISPLAYINFO)
        self.assertAlmostEqual(cdi[12820]["CreatureModelScale"], cdi[7553]["CreatureModelScale"], places=5)
        self.assertEqual(cdi[12820]["ModelID"], cdi[7553]["ModelID"])
        self.assertEqual(cdi[12820]["CreatureModelAlpha"], 128)

    def test_the_sql_names_the_shared_stock_creature(self):
        # R-1 LOOT N-1: display 12820 is stock creature 12898 Phantim Illusion's too (no spawn on any map)
        sql = patch.build_pending_sql()
        self.assertIn("12898", sql)
        self.assertLess(sql.index("12898"), sql.index("DELETE FROM `creature_model_info`"))

    def test_the_sql_has_the_row_after_the_spellvisual_block(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `creature_model_info` WHERE `DisplayID` IN (12820);", sql)
        self.assertIn("(12820, 2.25, 4.5, 2, 0)", sql)
        self.assertLess(sql.index("spellvisual_dbc"), sql.index("creature_model_info"))
        self.assertNotIn("creaturedisplayinfo_dbc", sql)
        self.assertNotIn("creaturemodeldata_dbc", sql)


@NEEDS_DBC
class SqlTest(unittest.TestCase):
    def test_the_pending_rev_equals_the_script_output(self):
        self.assertTrue(REV_FILE.is_file(), REV_FILE)
        self.assertEqual(REV_FILE.read_text(), patch.build_pending_sql())

    def test_the_sql_is_a_range_delete_over_the_minted_visuals(self):
        sql = patch.build_pending_sql()
        self.assertIn("DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 94210 AND 94231;", sql)
        self.assertFalse([line for line in sql.split("\n") if len(line) > 120])
        self.assertNotIn("4294967295", sql)                                           # signed columns


class ConstantsTest(unittest.TestCase):
    def setUp(self):
        self.v = _visuals()

    def test_minted_names_match_the_patch_script(self):
        v = self.v
        self.assertEqual(v.SV_WING_BUFFET, patch.SV_WING_BUFFET)
        self.assertEqual(v.SV_DREAM_LANCE, patch.SV_DREAM_LANCE)
        self.assertEqual(v.SV_DREAM_CLOUD, patch.SV_DREAM_CLOUD)
        self.assertEqual(v.SV_PSYCHIC_SCREAM, patch.SV_PSYCHIC_SCREAM)
        self.assertEqual(v.SV_WAKING_NIGHTMARE, patch.SV_WAKING_NIGHTMARE)
        self.assertEqual(v.SV_TAIL_SWEEP, patch.SV_TAIL_SWEEP)
        self.assertEqual(v.SV_SLEEP, patch.SV_SLEEP)
        self.assertEqual(v.SV_GROUND_TREMOR, patch.SV_GROUND_TREMOR)
        self.assertEqual(v.SV_MARKERS, tuple(patch.SV_MARKER_FIRST + i for i in range(patch.MARKER_COUNT)))
        self.assertEqual(v.SV_ACID_GOO_4, patch.SV_ACID_GOO_4)
        self.assertEqual(v.SV_ACID_GOO_3, patch.SV_ACID_GOO_3)
        self.assertEqual(v.SV_ACID_BREATH, patch.SV_ACID_BREATH)
        self.assertEqual(v.SV_HOLY_NOVA_ZONE, patch.SV_HOLY_NOVA_ZONE)
        self.assertEqual(v.SV_DRAIN_BLOOD, patch.SV_DRAIN_BLOOD)

    def test_the_minted_tuple_is_every_sv_name(self):
        flat = []
        for name in MINTED_SV_NAMES:
            value = getattr(self.v, name)
            flat.extend(value if isinstance(value, tuple) else [value])
        self.assertEqual(sorted(flat), sorted(self.v.MINTED_SPELL_VISUALS))
        self.assertEqual(sorted(flat), [*range(94210, 94227), 94230, 94231])
        sv_names = {n for n in dir(self.v) if n.startswith("SV_") and type(getattr(self.v, n)) in (int, tuple)}
        self.assertEqual(sv_names, set(MINTED_SV_NAMES))

    def test_every_minted_id_is_inside_the_reservation(self):
        block = IDS["reservations"]["sunken_temple"]["spellvisual"]
        for sv in self.v.MINTED_SPELL_VISUALS:
            self.assertTrue(block["start"] <= sv <= block["end"], sv)

    def test_no_wrong_look_is_wired(self):
        v = self.v
        wired = set(v._spell_visuals()) | set(v.SHIPPED_SPELL_VISUALS)
        for sv, why in WRONG_SPELL_VISUALS.items():
            if sv in (4961, 336, 87, 247):
                continue                                                              # checked by the copies below
            self.assertNotIn(sv, wired, f"{sv}: {why}")
        for cdi, why in WRONG_DISPLAYS.items():
            owners = {name for name, value in v._boss_ints().items() if value == cdi and name.endswith("_CDI")}
            owners |= {name for name in ("SH_DREAMWALKER_CDI",) if getattr(v, name) == cdi}
            owners -= {WRONG_DISPLAY_EXCEPTIONS.get(cdi)}
            self.assertFalse(owners, f"{cdi}: {why}")
            self.assertNotIn(cdi, v.SH_DREAMWALKER_ALT_CDI)
        # the four stock rows with a copy: only the copies are wired
        for sv in (4961, 336, 87, 247):
            self.assertNotIn(sv, v._spell_visuals() - set(v.MINTED_SPELL_VISUALS), sv)

    def test_the_boss_constants_use_the_replacement_picks(self):
        v = self.v
        self.assertEqual(v.DS_WING_BUFFET, 94210)
        self.assertEqual(v.WV_LANCE, 94211)
        self.assertEqual(v.WV_BEAM, 7859)
        self.assertEqual(v.DS_GUST, 9801)
        self.assertEqual(v.DS_MIST_6, 90558)
        self.assertEqual((v.DS_MIST_9, v.DS_MIST_12), (90559, 90560))
        self.assertEqual(v.DS_ACID_BATH_STATE, 90505)
        self.assertEqual(v.MH_DREAM_BODY_CDI, 12820)
        self.assertEqual(v.MH_FLAME, 90651)
        self.assertEqual(v.MH_SHELL, 94118)
        self.assertEqual(v.JO_PSYCHIC_SCREAM, 94213)
        self.assertEqual(v.JO_NOVA_ZONE, 94230)
        self.assertEqual(v.AV_SIPHON, 7269)
        self.assertEqual(v.AV_CARRIER, 90554)
        self.assertEqual(v.SH_CLOUD, 94212)
        self.assertEqual(v.SH_NIGHTMARE, 94214)
        self.assertEqual(v.SH_TAIL_SWEEP, 94215)
        self.assertEqual(v.SH_SLEEP, 94216)
        self.assertEqual(v.SH_DREAMWALKER_CDI, 196)
        self.assertEqual(v.SH_HM_BODY_CDI, 2717)
        self.assertEqual(v.AT_BOUND, 1507)
        self.assertEqual(v.AT_GROUND_TREMOR, 94217)
        self.assertEqual(v.AT_MARKERS, tuple(range(94218, 94224)))

    def test_the_f1e_defender_looks_are_stock_hands_only_bars_and_landed_looks(self):
        v = self.v
        # one stock row per spell, never a minted or WRONG id; the bars are the hands-only rows, the landed spells carry
        # the missile or the impact
        self.assertEqual((v.AT_FRAILTY_BAR, v.AT_SHADOW_BOLT_BAR), (4082, 4082))
        self.assertEqual((v.AT_HEALING_WAVE_BAR, v.AT_HEALING_WAVE), (5781, 2499))
        self.assertEqual((v.AT_SHADOW_BOLT, v.AT_RENEW, v.AT_LASH, v.AT_SEDUCTION, v.AT_FIREBOLT),
                         (64, 280, 792, 2576, 67))
        self.assertEqual((v.AT_SHIELD_WALL, v.AT_SHIELD_WALL_ALT), (345, 94050))
        for name in ("AT_FRAILTY_BAR", "AT_SHIELD_WALL", "AT_SHADOW_BOLT_BAR", "AT_SHADOW_BOLT", "AT_HEALING_WAVE_BAR",
                     "AT_HEALING_WAVE", "AT_RENEW", "AT_LASH", "AT_SEDUCTION", "AT_FIREBOLT"):
            value = getattr(v, name)
            self.assertIn(value, v.STOCK_SPELL_VISUALS, name)
            self.assertNotIn(value, v.MINTED_SPELL_VISUALS, name)
            self.assertNotIn(value, WRONG_SPELL_VISUALS, name)
        self.assertIn(v.AT_SHIELD_WALL_ALT, v.SHIPPED_SPELL_VISUALS)

    def test_the_f1e_d6h_brood_constants(self):
        v = self.v
        self.assertEqual((v.SH_HM_WYRMKIN_CDI, v.SH_HM_WANDERER_CDI, v.SH_HM_SCALEBANE_CDI), (7863, 181, 7903))
        for cdi in (7863, 181, 7903):
            self.assertIn(cdi, v.STOCK_CREATURE_DISPLAYS)
        # the Lull is a hands-only bar (SV 87's State is the stun pose and is banned); the Drink has no tankard prop
        self.assertEqual((v.SH_HM_LULL, v.SH_HM_DRINK, v.SH_HM_DRINK_ALT, v.SH_HM_CLEAVE), (7982, 830, 101, 219))
        self.assertNotIn(87, {v.SH_HM_LULL, v.SH_HM_DRINK, v.SH_HM_DRINK_ALT, v.SH_HM_CLEAVE})
        self.assertNotEqual(v.SH_HM_WANDERER_CDI, v.SH_DREAMWALKER_CDI)

    @NEEDS_DBC
    def test_the_f1e_stock_rows_are_what_the_comments_say(self):
        sv = _dbc("SpellVisual.dbc", patch.dbcfmt.SPELLVISUAL)
        kits = lambda i: {k: v for k, v in sv[i].items() if k.endswith("Kit") and v}   # noqa: E731
        self.assertEqual(kits(4082), {"PrecastKit": 217, "CastKit": 118})              # shadow hands, nothing else
        self.assertEqual(kits(5781), {"PrecastKit": 100, "CastKit": 183})              # nature hands, nothing else
        self.assertEqual(kits(2499), {"ImpactKit": 101})                               # Restoration_Impact_Base only
        self.assertEqual(kits(7982), {"PrecastKit": 266, "CastKit": 730})              # magic hands, no State
        self.assertEqual(kits(830), {"CastKit": 406})                                  # anim 61 + food effect
        for i in (4082, 5781, 7982):
            self.assertFalse(sv[i]["HasMissile"] or sv[i]["MissileModel"], i)
            self.assertFalse(sv[i]["StateKit"], i)

    def test_scale_floats_are_not_ids(self):
        v = self.v
        self.assertIsInstance(v.MH_DREAM_BODY_SCALE, float)
        self.assertIsInstance(v.SH_HM_BODY_SCALE, float)
        self.assertAlmostEqual(1.5 * v.MH_DREAM_BODY_SCALE, 1.0, places=2)           # Morphaz's own size

    def test_each_int_is_in_one_category(self):
        v = self.v
        stock, minted, shipped = set(v.STOCK_SPELL_VISUALS), set(v.MINTED_SPELL_VISUALS), set(v.SHIPPED_SPELL_VISUALS)
        self.assertFalse(stock & minted)
        self.assertFalse(stock & shipped)
        self.assertFalse(minted & shipped)
        ints = {name: value for name, value in v._boss_ints().items() if not name.endswith(("_CDI", "_GODI"))}
        for name, value in ints.items():
            self.assertTrue(value in stock | minted | shipped, name)
        self.assertFalse(set(v.STOCK_CREATURE_DISPLAYS) & set(v.SHIPPED_CREATURE_DISPLAYS))

    def test_the_boss_codes_cover_every_prefixed_constant(self):
        v = self.v
        for name in vars(v):
            if name[:2].isupper() and name[2:3] == "_" and not name.startswith(("SV_", "BM_")):
                self.assertIn(name[:2], v.BOSS_CODES, name)

    def test_the_visuals_file_names_no_minted_display_and_no_sound(self):
        text = VISUALS_FILE.read_text()
        self.assertNotIn("SOUND_", text)
        self.assertNotIn("9043", text.replace("90430-90439", ""))                     # the spare block is unused

    @NEEDS_DBC
    def test_the_stock_ids_exist_in_the_working_copy(self):
        notes = patch.check_stock_ids()
        self.assertEqual(len(notes), 1)

    @NEEDS_DBC
    def test_no_foreign_row_inside_the_minted_block(self):
        patch.check_no_collisions()


if __name__ == "__main__":
    unittest.main()
