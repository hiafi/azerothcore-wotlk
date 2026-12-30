#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the Sunken Temple build needs (Sunken Temple build, WP SUNK-V; handoff
.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.3 and s3.10, with VISUALS-REPORT.md Part 2). Same
shape as patch_maraudon_vfx_models.py (whose helpers it shares); the looks that have a stock or shipped fallback name it
in source/npcs/sunken_temple/_visuals.py (`*_ALT`).

Boundary (RB-111): this script reads the working-copy DBCs, writes only (a) those working-copy DBCs (gitignored,
var/model-visual-dbc/) and (b) the SQL file named by --sql-out / --sql-only. No database, no secret, no docker, no
server, no asset (every model is stock; there is no Ascension file, no patch-N and no SpellChainEffects edit: the beam
reuses chain 30 through a copy of stock kit 7568).

ID blocks (ids.yaml reservation `sunken_temple`): SpellVisual / SpellVisualKit / SpellVisualEffectName /
SpellVisualKitModelAttach 94210-94259, one number space. SpellVisual 94210-94226 (the 17 rows of VISUALS-REPORT Part 2,
the three optional ones included: the block is not tight), 94230 and 94231. Kit, EffectName and ModelAttach numbers
equal the SpellVisual's where the look has one; the extra rows take the spare numbers 94227-94229. 94232-94259 stay
free. No creature or game object display is minted (the block 90430-90439 stays spare); the only server row besides
SpellVisual is the `creature_model_info` row of the stock translucent drake twin CDI 12820 (no row, so a 0 radius:
RB-10).

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- 94210 Wing Buffet: SV 4961 without its CastKit 13377 (a tranquility_area x0.5 healing ring of 18 yd, VR flag 8); the
  precast anim and the DustCloud_Land impact stay.
- 94211 Dream Lance: a copy of SV 8940 (Banish-chest channel on chain 30, SoulBeam w2.00) with its own ChannelKit (a
  copy of kit 7568) and no target StateKit (Nature's Fury 62589 is a missile, VR flag 4).
- 94212 Dream Cloud State: BlueGreenRadiationFog at 0.9 (SV 15011's fog is x1.5, 16 yd across; the cloud is 5 yd
  radius) and a Banish chest at x1 (SV 15011's is x2); a State on a stalker.
- 94213 Psychic Scream ring: SV 247 with its IntimidatingShout ring at 7.4 (stock 4.1 yd, so about 30 yd across, 15 yd
  radius); the target Fear State of SV 247 stays.
- 94214 Waking Nightmare: SV 336 without its precast and its Fear State (a fear swirl misleads an awake 75% hit), cast
  kit 218 kept, a new ImpactKit with Nightmare_Impact_Base (EN 585, red, 7.9 yd).
- 94215 Tail Sweep: SV 3879 with an ImpactKit of DustCloud_Land (EN 1303) in place of the fan of knives.
- 94216 Sleep Zzz State: Sleep_State_Head (EN 255) alone, no stun pose (SV 87's State is anim 14).
- 94217 Ground Tremor: SV 858 with its cast kit copied onto anim 16 (TrollDire has no anim 32) plus a DustCloud_Land
  ring at 4.0; the stock impact (anim 121, shake 3) stays.
- 94218-94223 Defender power markers: one State per power, a FeatherBig model on the head attachment, each a different
  feather (red, red x2, blue, blue x2, brown, brown x2) at a different offset of a hexagon above the head.
- 94224 / 94225 Acid goo 4 yd and 3 yd (diameters 4 and 6 yd): the green goo_flow_state quad (47.8 yd at scale 1) at
  0.0835 and 0.1255 as States on a stalker.
- 94226 Acid Breath lane: SV 2619 with its acidliquidbreath at 0.6 (17.6 x 9.6 yd at x1).
- 94230 Holy Nova zone: the shipped 6 yd holyzone (EN 90507) as a PersistentAreaKit, the look of a dynamic object (a
  State such as SV 90511 shows only on a unit).
- 94231 Drain Blood: the Avatar's 3 s bar drips red (the stock kit 13127), then he breathes the red liquid breath
  (stock kit 13126, Molten Spew 66821) at 0.5: he is drawn at x2.5 (17.8 yd at x1, so about 22 yd for the 20 yd cone).
- EN 94227 / 94228: FeatherBigBlue / FeatherBigBrown at x1 (stock has only the x2 ones).

SpellVisual is server-loaded, so `--sql-out PATH` (or `--sql-only PATH`, which writes the SQL without touching the
working copy) emits its overlay plus the model info row (SpellVisualKit, SpellVisualEffectName and
SpellVisualKitModelAttach are client-only).

Usage:
    cd apps/dbc-tools
    python3 patch_sunken_temple_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_sunken_temple_vfx_models.py --sql-only \
        ../../data/sql/updates/pending_db_world/rev_visuals_sunken_temple.sql
then (at deploy, the orchestrator) --sql-out to merge the working copy and build_patch_m.py (patch-M.mpq).
"""

from __future__ import annotations

import argparse
import importlib.util
import math
import os
from pathlib import Path

import patch_uldaman_vfx_models as _uldaman
from lib import dbcfile, dbcfmt
from lib.sql_out import _table_block
from patch_dire_maul_vfx_models import _copy_visual
from patch_maraudon_vfx_models import _copy_kit, _wrap_sql
from patch_priest_vfx_models import DBC_DIR, NOFIELD, _kit_row, _merge, _row
from patch_uldaman_vfx_models import _check_block, _same_row, _signed, _state_visual, _stock

# Sunken Temple block (ids.yaml `reservations: sunken_temple:`).
VISUAL_BLOCK = {"start": 94210, "end": 94259}

# --- SpellVisual ids (SpellVisual = Kit = EffectName = ModelAttach number where they have them) ---
SV_WING_BUFFET = 94210
SV_DREAM_LANCE = 94211
SV_DREAM_CLOUD = 94212
SV_PSYCHIC_SCREAM = 94213
SV_WAKING_NIGHTMARE = 94214
SV_TAIL_SWEEP = 94215
SV_SLEEP = 94216
SV_GROUND_TREMOR = 94217
SV_MARKER_FIRST = 94218                 # 94218-94223
SV_ACID_GOO_4 = 94224
SV_ACID_GOO_3 = 94225
SV_ACID_BREATH = 94226
SV_HOLY_NOVA_ZONE = 94230
SV_DRAIN_BLOOD = 94231
MARKER_COUNT = 6

# --- SpellVisualKit ids ---
KIT_DREAM_LANCE = 94211
KIT_DREAM_CLOUD = 94212
KIT_PSYCHIC_SCREAM = 94213
KIT_WAKING_NIGHTMARE_IMPACT = 94214
KIT_TAIL_SWEEP_IMPACT = 94215
KIT_SLEEP = 94216
KIT_GROUND_TREMOR = 94217
KIT_MARKER_FIRST = 94218                # 94218-94223
KIT_ACID_GOO_4 = 94224
KIT_ACID_GOO_3 = 94225
KIT_ACID_BREATH = 94226
KIT_HOLY_NOVA_ZONE = 94230
KIT_DRAIN_BLOOD = 94231

# --- SpellVisualEffectName ids ---
EFFECT_DREAM_CLOUD = 94212
EFFECT_PSYCHIC_SCREAM = 94213
EFFECT_GROUND_TREMOR = 94217
EFFECT_ACID_GOO_4 = 94224
EFFECT_ACID_GOO_3 = 94225
EFFECT_ACID_BREATH = 94226
EFFECT_FEATHER_BLUE = 94227
EFFECT_FEATHER_BROWN = 94228
EFFECT_DRAIN_BLOOD = 94231

# --- SpellVisualKitModelAttach ids ---
ATTACH_DREAM_CLOUD_FOG = 94212
ATTACH_DREAM_CLOUD_BANISH = 94229
ATTACH_MARKER_FIRST = 94218             # 94218-94223

# --- Scales (first guesses; tune in game, one number each) ---
DREAM_CLOUD_SCALE = 0.9                 # BlueGreenRadiationFog: 16 yd across at 1.5 (VR), so about 9.6 yd at 0.9
DREAM_CLOUD_BANISH_SCALE = 1.0          # SV 15011's Banish chest is 2.0
PSYCHIC_SCREAM_SCALE = 7.4              # IntimidatingShout_Cast_Base: 4.1 yd across at 1.0 (VR), about 30 yd at 7.4
GROUND_TREMOR_SCALE = 4.0               # DustCloud_Land: 3.2 yd at 1.0, about 13 yd at 4.0
GOO_QUAD_YARDS = 47.8                   # goo_flow_state at scale 1 (mesh bounds 47.8 x 47.6 x 0.1)
GOO_MODEL = "SPELLS\\goo_flow_state.mdx"
ACID_GOO_4_YARDS = 4.0
ACID_GOO_3_YARDS = 6.0                  # the heroic Acid Pool is a 3 yd RADIUS circle
DRAIN_BLOOD_SCALE = 0.5                 # acidliquidbreathred: 17.8 yd at 1.0, on a creature drawn at x2.5
ACID_BREATH_SCALE = 0.6                 # acidliquidbreath: 17.6 x 9.6 yd at 1.0 (VR)
FEATHER_SCALE = 1.0
ANIM_TROLL_CAST = 16                    # the only cast-like anim on TrollDire (VR)
HEAD_ATTACHMENT = 20                    # attachment id of the head (as Maraudon's boulder mark)
BASE_ATTACHMENT = 34                    # the attachment SV 15011's fog and Banish hang on
MARKER_RING_RADIUS = 0.9                # model units of the head attachment (the model is x2)
MARKER_HEIGHT = 0.8

# --- Stock rows this script copies or reuses by id (--dry-run verifies them in the working copy) ---
STOCK_SV_WING_BUFFET = 4961             # Precast 4009 (anim 54), Cast 13377 (tranquility ring), Impact 5930
STOCK_SV_LANCE = 8940                   # State 6677 (Banish chest), Channel 7568 (chain 30, chest 855)
STOCK_SV_SCREAM = 247                   # Cast 389 (anim 55, ring 376), State 4031 (Fear)
STOCK_SV_WAKING_NIGHTMARE = 336         # Precast 217, Cast 218, Impact 498, State 4031 (Fear)
STOCK_SV_TAIL_SWEEP = 3879              # Cast 3509 (anim 180), Impact 4930 (anim 121, fanofknives_impact, sound 3217)
STOCK_SV_TREMOR = 858                   # Cast 894 (anim 32, shake 7, sound 1485), Impact 348
STOCK_SV_BREATH = 2619                  # Cast 2373 (anim 53, breath 2980), Impact 805, State 784
STOCK_KIT_LANCE_CHANNEL = 7568
STOCK_KIT_RED_DRIP = 13127              # Molten Spew's precast: the red breath x0.1 at the mouth
STOCK_KIT_RED_BREATH = 13126            # its cast: anim 32 (his skeletal serpent has it), sound 5056
SHIPPED_EFFECT_HOLYZONE_6 = 90507       # patch_stratholme_vfx_models.py EFFECT_HOLYZONE_6 (holyzone x1.8)
STOCK_KIT_SCREAM_CAST = 389
STOCK_KIT_TREMOR_CAST = 894
STOCK_KIT_BREATH_CAST = 2373
STOCK_KIT_CAST_NIGHTMARE = 218
TAIL_IMPACT_SOUND = 3217                # the sound of stock impact kit 4930
STOCK_EFFECTS = {                       # SVEN id -> lowercase FileName
    376: "spells\\intimidatingshout_cast_base.mdx",
    585: "spells\\nightmare_impact_base.mdx",
    1303: "spells\\dustcloud_land.mdx",
    255: "spells\\sleep_state_head.mdx",
    855: "spells\\banish_chest.mdx",
    2980: "spells\\acidliquidbreath.mdx",
    3801: "spells\\largebluegreenradiationfog.mdx",
    3410: "world\\generic\\passivedoodads\\feathers\\featherbigred.mdx",
    3413: "world\\generic\\passivedoodads\\feathers\\featherbigred.mdx",
    3428: "world\\generic\\passivedoodads\\feathers\\featherbigbrown.mdx",
    3429: "world\\generic\\passivedoodads\\feathers\\featherbigblue.mdx",
    SHIPPED_EFFECT_HOLYZONE_6: "spells\\holyzone.mdx",
}
STOCK_SOURCE_VISUALS = (STOCK_SV_WING_BUFFET, STOCK_SV_LANCE, STOCK_SV_SCREAM, STOCK_SV_WAKING_NIGHTMARE,
                        STOCK_SV_TAIL_SWEEP, STOCK_SV_TREMOR, STOCK_SV_BREATH)
STOCK_SOURCE_KITS = (STOCK_KIT_LANCE_CHANNEL, STOCK_KIT_SCREAM_CAST, STOCK_KIT_TREMOR_CAST, STOCK_KIT_BREATH_CAST,
                     STOCK_KIT_CAST_NIGHTMARE,
                     STOCK_KIT_RED_DRIP, STOCK_KIT_RED_BREATH)

# The six markers' feathers (EffectName ids; red x1 / red x2 / blue x1 / blue x2 / brown x1 / brown x2).
MARKER_FEATHERS = (3410, 3413, EFFECT_FEATHER_BLUE, 3429, EFFECT_FEATHER_BROWN, 3428)

# creature_model_info (server only), (DisplayID, BoundingRadius, CombatReach, Gender, DisplayID_Other_Gender): the
# values
# at object scale 1 INCLUDING the display's own scale. CDI 12820 is the translucent twin of the drake display 7553
# (both DrakeSkin x1.5), whose row is 2.25 / 4.5. A zero radius makes a unit unhittable (RB-10); the stock row is 0.
NEW_MODEL_INFO = (
    (12820, 2.25, 4.5, 2, 0),
)


def use_dbc_dir(path: Path) -> None:
    """Points this script and the shared helpers at another DBFilesClient (a writable scratch copy)."""
    global DBC_DIR
    DBC_DIR = Path(path)
    _uldaman.DBC_DIR = DBC_DIR


# --- Rows -------------------------------------------------------------------------------------------------------------


def _marker_offset(index: int) -> tuple[float, float, float]:
    """The hexagon slot of marker `index` above the head (X, Y, Z in model units)."""
    angle = math.radians(60 * index)
    return (round(MARKER_RING_RADIUS * math.cos(angle), 3), round(MARKER_RING_RADIUS * math.sin(angle), 3),
            MARKER_HEIGHT)


def _effect_rows() -> list[tuple[int, str, str, float, float]]:
    """(id, name, FileName, scale, AreaEffectSize). AreaEffectSize 0 (a fixed size) except the copy of the stock breath,
    which keeps its 1.0."""
    return [
        (EFFECT_DREAM_CLOUD, "Dream Cloud State", "spells\\largebluegreenradiationfog.mdx", DREAM_CLOUD_SCALE, 0.0),
        (EFFECT_PSYCHIC_SCREAM, "Psychic Scream Ring 15 yd", "Spells\\IntimidatingShout_Cast_Base.mdx",
         PSYCHIC_SCREAM_SCALE, 0.0),
        (EFFECT_GROUND_TREMOR, "Ground Tremor Dust Ring", "Spells\\DustCloud_Land.mdx", GROUND_TREMOR_SCALE, 0.0),
        (EFFECT_ACID_GOO_4, "Acid Goo 4 yd State", GOO_MODEL, round(ACID_GOO_4_YARDS / GOO_QUAD_YARDS, 4), 0.0),
        (EFFECT_ACID_GOO_3, "Acid Goo 6 yd State", GOO_MODEL, round(ACID_GOO_3_YARDS / GOO_QUAD_YARDS, 4), 0.0),
        (EFFECT_ACID_BREATH, "Acid Breath Lane", "spells\\acidliquidbreath.mdx", ACID_BREATH_SCALE, 1.0),
        (EFFECT_DRAIN_BLOOD, "Drain Blood Breath", "spells\\acidliquidbreathred.mdx", DRAIN_BLOOD_SCALE, 1.0),
        (EFFECT_FEATHER_BLUE, "Feather (Blue) - 1.00", "World\\Generic\\PassiveDoodads\\Feathers\\FeatherBigBlue.mdx",
         FEATHER_SCALE, 1.0),
        (EFFECT_FEATHER_BROWN, "Feather (Brown) - 1.00",
         "World\\Generic\\PassiveDoodads\\Feathers\\FeatherBigBrown.mdx", FEATHER_SCALE, 1.0),
    ]


def build_effect_name_rows() -> list[dict]:
    return sorted((_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                        AreaEffectSize=area, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
                   for id_, name, file_name, scale, area in _effect_rows()), key=lambda r: r["ID"])


def build_kit_rows() -> list[dict]:
    """The new kits, sorted by id: the Dream Lance channel (a copy of 7568), the cloud, the Scream ring cast (a copy of
    389), the Nightmare and Tail impacts, the Zzz, the Tremor cast on anim 16, the six empty marker kits (their feathers
    are model attaches), the two goo States and the breath cast copy."""
    stock = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, set(STOCK_SOURCE_KITS))
    rows = [
        _copy_kit(stock[STOCK_KIT_LANCE_CHANNEL], KIT_DREAM_LANCE),
        _kit_row(KIT_DREAM_CLOUD),
        _copy_kit(stock[STOCK_KIT_SCREAM_CAST], KIT_PSYCHIC_SCREAM, BaseEffect=EFFECT_PSYCHIC_SCREAM),
        _kit_row(KIT_WAKING_NIGHTMARE_IMPACT, BaseEffect=585),
        _kit_row(KIT_TAIL_SWEEP_IMPACT, BaseEffect=1303, SoundID=TAIL_IMPACT_SOUND),
        _kit_row(KIT_SLEEP, HeadEffect=255),
        _copy_kit(stock[STOCK_KIT_TREMOR_CAST], KIT_GROUND_TREMOR, AnimID=ANIM_TROLL_CAST,
                  BaseEffect=EFFECT_GROUND_TREMOR),
        _kit_row(KIT_ACID_GOO_4, BaseEffect=EFFECT_ACID_GOO_4),
        _kit_row(KIT_ACID_GOO_3, BaseEffect=EFFECT_ACID_GOO_3),
        _copy_kit(stock[STOCK_KIT_BREATH_CAST], KIT_ACID_BREATH, BreathEffect=EFFECT_ACID_BREATH),
        _kit_row(KIT_HOLY_NOVA_ZONE, WorldEffect=SHIPPED_EFFECT_HOLYZONE_6),
        _copy_kit(stock[STOCK_KIT_RED_BREATH], KIT_DRAIN_BLOOD, BreathEffect=EFFECT_DRAIN_BLOOD),
    ]
    rows += [_kit_row(KIT_MARKER_FIRST + i) for i in range(MARKER_COUNT)]
    return sorted(rows, key=lambda r: r["ID"])


def build_spellvisual_rows() -> list[dict]:
    stock = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(STOCK_SOURCE_VISUALS))
    rows = [
        _copy_visual(stock[STOCK_SV_WING_BUFFET], SV_WING_BUFFET, CastKit=0),
        _copy_visual(stock[STOCK_SV_LANCE], SV_DREAM_LANCE, ChannelKit=KIT_DREAM_LANCE, StateKit=0),
        _state_visual(SV_DREAM_CLOUD, KIT_DREAM_CLOUD),
        _copy_visual(stock[STOCK_SV_SCREAM], SV_PSYCHIC_SCREAM, CastKit=KIT_PSYCHIC_SCREAM),
        _copy_visual(stock[STOCK_SV_WAKING_NIGHTMARE], SV_WAKING_NIGHTMARE, PrecastKit=0,
                     CastKit=STOCK_KIT_CAST_NIGHTMARE, ImpactKit=KIT_WAKING_NIGHTMARE_IMPACT, StateKit=0),
        _copy_visual(stock[STOCK_SV_TAIL_SWEEP], SV_TAIL_SWEEP, ImpactKit=KIT_TAIL_SWEEP_IMPACT),
        _state_visual(SV_SLEEP, KIT_SLEEP),
        _copy_visual(stock[STOCK_SV_TREMOR], SV_GROUND_TREMOR, CastKit=KIT_GROUND_TREMOR),
        _state_visual(SV_ACID_GOO_4, KIT_ACID_GOO_4),
        _state_visual(SV_ACID_GOO_3, KIT_ACID_GOO_3),
        _copy_visual(stock[STOCK_SV_BREATH], SV_ACID_BREATH, CastKit=KIT_ACID_BREATH),
        _row(dbcfmt.SPELLVISUAL, SV_HOLY_NOVA_ZONE, MissileAttachment=NOFIELD, PersistentAreaKit=KIT_HOLY_NOVA_ZONE),
        _row(dbcfmt.SPELLVISUAL, SV_DRAIN_BLOOD, MissileAttachment=NOFIELD, PrecastKit=STOCK_KIT_RED_DRIP,
             CastKit=KIT_DRAIN_BLOOD),
    ]
    rows += [_state_visual(SV_MARKER_FIRST + i, KIT_MARKER_FIRST + i) for i in range(MARKER_COUNT)]
    return sorted(rows, key=lambda r: r["ID"])


def build_model_attach_rows() -> list[dict]:
    """SpellVisualKitModelAttach (client only): the Dream Cloud's fog and Banish chest on the base attachment, and the
    six feathers (head attachment, a hexagon of offsets)."""
    rows = [
        _row(dbcfmt.SPELLVISUALKITMODELATTACH, ATTACH_DREAM_CLOUD_FOG, ParentSpellVisualKitID=KIT_DREAM_CLOUD,
             SpellVisualEffectNameID=EFFECT_DREAM_CLOUD, AttachmentID=BASE_ATTACHMENT),
        _row(dbcfmt.SPELLVISUALKITMODELATTACH, ATTACH_DREAM_CLOUD_BANISH, ParentSpellVisualKitID=KIT_DREAM_CLOUD,
             SpellVisualEffectNameID=855, AttachmentID=BASE_ATTACHMENT),
    ]
    for i, effect in enumerate(MARKER_FEATHERS):
        x, y, z = _marker_offset(i)
        rows.append(_row(dbcfmt.SPELLVISUALKITMODELATTACH, ATTACH_MARKER_FIRST + i,
                         ParentSpellVisualKitID=KIT_MARKER_FIRST + i, SpellVisualEffectNameID=effect,
                         AttachmentID=HEAD_ATTACHMENT, OffsetX=x, OffsetY=y, OffsetZ=z))
    return sorted(rows, key=lambda r: r["ID"])


def build_creature_model_info_sql() -> str:
    """The `creature_model_info` rows (idempotent: deletes exactly its ids first)."""
    ids = ", ".join(str(row[0]) for row in sorted(NEW_MODEL_INFO))
    values = ",\n".join(f"({d}, {radius}, {reach}, {gender}, {other})"
                        for d, radius, reach, gender, other in sorted(NEW_MODEL_INFO))
    columns = "(`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, `DisplayID_Other_Gender`)"
    return "\n".join([
        "-- Display 12820 is also stock creature 12898 Phantim Illusion's, which has no spawn on any map, so the new",
        "-- radius and reach (Morphaz's dream body must be hittable, RB-10) are inert for it.",
        f"DELETE FROM `creature_model_info` WHERE `DisplayID` IN ({ids});",
        f"INSERT INTO `creature_model_info` {columns} VALUES\n{values};",
    ])


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/sunken_temple/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "sunken_temple" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("sunken_temple_visuals", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check_stock_ids() -> list[str]:
    """Confirms every stock or shipped id `_visuals.py` names (and the stock rows this script copies) exists in the
    working copy; returns one-line notes. A missing id raises SystemExit naming it."""
    visuals = _load_visuals()
    _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL,
           set(visuals.STOCK_SPELL_VISUALS) | set(visuals.SHIPPED_SPELL_VISUALS) | set(STOCK_SOURCE_VISUALS))
    _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, set(STOCK_SOURCE_KITS))
    effects = _stock("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, set(STOCK_EFFECTS))
    for effect, wanted in STOCK_EFFECTS.items():
        if effects[effect]["FileName"].lower() != wanted:
            raise SystemExit(f"stock SVEN {effect} is not {wanted}")
    _stock("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO,
           set(visuals.STOCK_CREATURE_DISPLAYS) | set(visuals.SHIPPED_CREATURE_DISPLAYS))
    _stock("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO, set(visuals.STOCK_GAMEOBJECT_DISPLAYS))
    return [f"{len(set(visuals.STOCK_SPELL_VISUALS))} stock + {len(set(visuals.SHIPPED_SPELL_VISUALS))} shipped "
            f"SpellVisual ids, {len(visuals.STOCK_CREATURE_DISPLAYS)} stock + "
            f"{len(visuals.SHIPPED_CREATURE_DISPLAYS)} shipped CreatureDisplayInfo ids and "
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} stock GameObjectDisplayInfo ids exist (plus the stock source "
            f"rows, kits and effects the rows copy)"]


_BUILDERS = (
    ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows, VISUAL_BLOCK),
    ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows, VISUAL_BLOCK),
    ("SpellVisualKitModelAttach.dbc", dbcfmt.SPELLVISUALKITMODELATTACH, build_model_attach_rows, VISUAL_BLOCK),
    ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows, VISUAL_BLOCK),
)


def check_no_collisions() -> None:
    """The ids this script mints must be free in the working copy or already equal to its own rows (a merge replaces
    rows silently, so a foreign row in a reserved block would be lost)."""
    for filename, table, builder, block in _BUILDERS:
        mine = {r["ID"]: r for r in builder()}
        for row in dbcfile.read_dbc(DBC_DIR / filename, table):
            if row["ID"] in mine and not _same_row(row, mine[row["ID"]]):
                raise SystemExit(f"{filename}: id {row['ID']} already holds a different row")
            if block["start"] <= row["ID"] <= block["end"] and row["ID"] not in mine:
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the sunken_temple block")


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual (the kit, effect and attach tables are client-only) plus the
    creature_model_info row of CDI 12820. Range-deletes exactly the ids this script spans, so a rerun is idempotent."""
    built = _signed(build_spellvisual_rows())
    built_ids = [r["ID"] for r in built]
    blocks = [_table_block(dbcfmt.SPELLVISUAL, {"start": min(built_ids), "end": max(built_ids)}, built, []),
              build_creature_model_info_sql()]
    return _wrap_sql("\n\n".join(blocks)) + "\n"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sql-out", type=Path, default=None,
                        help="Write the matching server-side SQL migration to this path (see module docstring).")
    parser.add_argument("--sql-only", type=Path, default=None,
                        help="Write only the SQL migration to this path: no working-copy merge.")
    parser.add_argument("--dry-run", action="store_true",
                        help="Print the rows, the stock-id checks and the SQL; write nothing.")
    parser.add_argument("--dbc-dir", type=Path, default=None,
                        help="DBFilesClient to read (a writable scratch copy); default SUNK_VFX_DBC_DIR, then the "
                             "checkout's var/model-visual-dbc/DBFilesClient.")
    args = parser.parse_args()
    chosen = args.dbc_dir or (Path(os.environ["SUNK_VFX_DBC_DIR"]) if os.environ.get("SUNK_VFX_DBC_DIR") else None)
    if chosen:
        use_dbc_dir(chosen)

    built = [(what, builder(), block) for what, _table, builder, block in _BUILDERS]
    for what, rows, block in built:
        _check_block(rows, block, what)

    if args.sql_only:
        check_stock_ids()
        args.sql_only.write_text(build_pending_sql())
        print(f"wrote server-side SQL -> {args.sql_only}")
        return

    if args.dry_run:
        for note in check_stock_ids():
            print("stock:", note)
        check_no_collisions()
        print("no foreign row in the minted id blocks of the working copy")
        for what, rows, _block in built:
            for row in rows:
                print(f"{what}:", {k: v for k, v in row.items() if v and v != NOFIELD or k == "ID"})
        print(build_pending_sql())
        return

    check_stock_ids()
    check_no_collisions()
    added = 0
    for filename, table, builder, _block in _BUILDERS:
        added += _merge(DBC_DIR / filename, table, builder())
    print(f"added {added} row(s) across the {len(_BUILDERS)} working-copy DBCs (0 means everything already existed)")

    if args.sql_out:
        args.sql_out.write_text(build_pending_sql())
        print(f"wrote server-side SQL -> {args.sql_out}")


if __name__ == "__main__":
    main()
