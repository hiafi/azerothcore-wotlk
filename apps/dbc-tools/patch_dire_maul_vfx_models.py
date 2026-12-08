#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the Dire Maul build needs (Dire Maul build, WP V; handoff
.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.10, picks VISUALS-REPORT.md "Part 2: new rows", ruling
s7 #32 A). Same shape as patch_zul_gurub_vfx_models.py and patch_uldaman_vfx_models.py (whose helpers it shares).
Every minted look has a stock or shipped fallback in source/npcs/dire_maul/_visuals.py (`*_ALT`).

ID blocks (ids.yaml reservation `dire_maul`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName 94000-94049. Used: SpellVisual 94000-94021; Kit and EffectName
  only where a row needs one (the numbers equal the SpellVisual's).
- CreatureModelData / CreatureDisplayInfo 90980-90989. Used: 90980 (the blood pool).
- GameObjectDisplayInfo 90035-90039. Used: 90035 and 90036 (stock Dire Maul doodads, no vmap collision).
- SoundEntries 90186-90190: none minted (every sound rides a stock kit); the block stays reserved.

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- SV 94000 Waterspout: a StateKit with SVEN 94000, the Ascension `8fx_generic_water_tornado_state` (4.1 x 4.5 x 5.9 yd)
  on the base at scale 1.2 (Hydrospawn's seat, required for the look). 94001 Flood Wave: the Ascension water wave State
  at 1.5. 94002 Geyser: an InstantAreaKit with the Ascension geyser impact at 0.45 (about 5 yd). The wave and the geyser
  are optional, with stock fallbacks.
- SV 94003 Flame Sweep: a CastKit with the stock `dragonflamebreath180` on the Breath attachment at 0.15 (the stock
  emitters reach about 70 yd at scale 1) after the stock Fire Precast Hand kit 790. 94004 Fire Breath Cone: the narrow
  stock `dragonflamebreath` at 0.12.
- SV 94005 to 94011 copy rows (stock kits and effects, no asset): the vine bond (KIT79), the tendril (ChannelKit
  12262), Corruption's State (KIT234), Drunk (a copy of KIT691 with its anim 14 stun pose dropped), the Booze Spit
  (SV 6665 without its State), the Concussive Shot (SV 3180 without Sap_State_Head), the trap parts (the stock wrench
  in the right hand).
- SV 94012 Dream Bloom: the stock Tranquility Area State on the base at 0.33 (about 6 yd). 94013 Chain Heat: a copy of
  the Scourge Hook channel kit with chain effect 344 (Beam_FireRed).
- SV 94014 to 94021 the eight order signs: States on the base with the Ascension `Raid_UI_FX_*` light pillars (X, star,
  square, triangle, diamond, circle, moon, skull), scale 1.0.
- CDI 90980 + CMD 90980 the blood pool: the Ascension `6fx_kilrogg_bloodsplat_state` quad (14.3 yd across, scale
  radius / 6.5), flat model, model scale 1.0. creature_model_info 0.5 / 0.5 (RB-10) in the same SQL after the display.
- GODI 90035 / 90036 the Dire Maul ogre post and ground rubble (stock models, geo boxes from the M2 bounds).

SpellVisual, CreatureModelData, CreatureDisplayInfo and GameObjectDisplayInfo are server-loaded, so `--sql-out PATH`
emits their overlays (SpellVisualKit and SpellVisualEffectName are client-only).

Assets (gitignored working copies; `--extract` pulls them from the read-only Ascension backup into
var/model-visual-dbc/SPELLS/ and EXTRA/, where build_patch_m.py packs them into patch-M): twelve models with their
skins and every texture stock does not ship (patch-N, one texture in patch-WC2). If an Ascension file is missing in
the backup, --extract stops with its name.

Usage:
    cd apps/dbc-tools
    python3 patch_dire_maul_vfx_models.py --extract     # once: pull the Ascension assets
    python3 patch_dire_maul_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_dire_maul_vfx_models.py --sql-out ../../data/sql/updates/pending_db_world/rev_<ts>.sql
then build_patch_m.py (patch-M.mpq carries the DBCs and SPELLS\\). The orchestrator runs the last two at deploy.
"""

from __future__ import annotations

import argparse
import importlib.util
import tempfile
from pathlib import Path

from lib import dbcfile, dbcfmt
from lib.sql_out import _table_block
from patch_priest_vfx_models import DBC_DIR, NOFIELD, _kit_row, _merge, _row, model_path
from patch_rogue_vfx_models import ASCENSION_DATA, SPELLS_DIR, _extract_one
from patch_uldaman_vfx_models import _check_block, _flat_model_row, _same_row, _signed, _state_visual, _stock

# Dire Maul blocks (ids.yaml `reservations: dire_maul:`).
VISUAL_BLOCK = {"start": 94000, "end": 94049}
DISPLAY_BLOCK = {"start": 90980, "end": 90989}
GODI_BLOCK = {"start": 90035, "end": 90039}
SOUND_BLOCK = {"start": 90186, "end": 90190}
NO_ATTACHMENT = 4294967295      # MissileAttachment "none" in the client file (signed in the SQL)
EXTRA_DIR = SPELLS_DIR.parent / "EXTRA"

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_WATERSPOUT = 94000
SV_FLOOD_WAVE = 94001
SV_GEYSER = 94002
SV_FLAME_SWEEP = 94003
SV_FIRE_BREATH_CONE = 94004
SV_VINE_BOND = 94005
SV_TENDRIL = 94006
SV_CORRUPTION = 94007
SV_DRUNK = 94008
SV_BOOZE_SPIT = 94009
SV_CONCUSSIVE = 94010
SV_TRAP_PARTS = 94011
SV_DREAM_BLOOM = 94012
SV_CHAIN_HEAT = 94013
SV_ORDER_X = 94014
SV_ORDER_STAR = 94015
SV_ORDER_SQUARE = 94016
SV_ORDER_TRIANGLE = 94017
SV_ORDER_DIAMOND = 94018
SV_ORDER_CIRCLE = 94019
SV_ORDER_MOON = 94020
SV_ORDER_SKULL = 94021

# --- SpellVisualKit ids (only the rows that carry a new kit) ---
KIT_WATERSPOUT = 94000
KIT_FLOOD_WAVE = 94001
KIT_GEYSER = 94002
KIT_FLAME_SWEEP = 94003
KIT_FIRE_BREATH_CONE = 94004
KIT_DRUNK = 94008
KIT_TRAP_PARTS = 94011
KIT_DREAM_BLOOM = 94012
KIT_CHAIN_HEAT = 94013
KIT_ORDER_FIRST = 94014          # 94014-94021, one per sign

# --- SpellVisualEffectName ids ---
EFFECT_WATERSPOUT = 94000
EFFECT_FLOOD_WAVE = 94001
EFFECT_GEYSER = 94002
EFFECT_FLAME_SWEEP = 94003
EFFECT_FIRE_BREATH_CONE = 94004
EFFECT_DREAM_BLOOM = 94012
EFFECT_ORDER_FIRST = 94014       # 94014-94021

# --- CreatureDisplayInfo / CreatureModelData / GameObjectDisplayInfo ids ---
CDI_BLOOD_POOL = 90980
CMD_BLOOD_POOL = 90980
GODI_OGRE_POST = 90035
GODI_GROUND_RUBBLE = 90036

# --- Scales (first guesses; tune in game, one number each) ---
WATERSPOUT_SCALE = 1.2
FLOOD_WAVE_SCALE = 1.5
GEYSER_SCALE = 0.45
FLAME_SWEEP_SCALE = 0.15
FIRE_BREATH_CONE_SCALE = 0.12
DREAM_BLOOM_SCALE = 0.33
ORDER_SIGN_SCALE = 1.0
BLOOD_POOL_QUAD_RADIUS = 6.5    # VR: object scale = radius / 6.5 (the quad is 14.3 yd across, 60% covered)

# --- Models (Ascension, patch-N) and the textures stock does not ship ---
MODEL_BLOOD_POOL = "6fx_kilrogg_bloodsplat_state"
MODEL_WATERSPOUT = "8fx_generic_water_tornado_state"
MODEL_FLOOD_WAVE = "8fx_generic_water_wave_state"
MODEL_GEYSER = "8fx_generic_water_geyser_impact"
# (sign name in the order X, star, square, triangle, diamond, circle, moon, skull, model file) in SV 94014-94021 order.
ORDER_SIGNS = (("red", "x"), ("yellow", "star"), ("cyan", "square"), ("green", "triangle"), ("purple", "diamond"),
               ("orange", "circle"), ("silver", "moon"), ("white", "skull"))
MODEL_ORDER = tuple(f"raid_ui_fx_{color}" for color, _ in ORDER_SIGNS)
# The textures each model names (read from the M2s), minus the ones the stock 3.3.5 client ships (grad2c2, grad2d,
# t_vfx_flare05_32alpha). Names are lower case: an MPQ lookup ignores case.
TEXTURES = {
    MODEL_BLOOD_POOL: ("defile1_blood", "defile2_blood"),
    MODEL_WATERSPOUT: (
        "water_hard_blendadd_edioted2", "8fx_water_scroll_alpha2", "8fx_generic_water_tornado_state_4530960",
        "water_caustic_blendadd_radial", "smoke_loose_02_256_blend_contrast", "8fx_water_scroll5", "white8x8",
        "8fx_water_mask_v2", "flash_plain_directed_ba", "8fx_water_scroll_alphadissolve",
        "8fx_generic_water_tornado_state_4212608", "8fx_water_scroll7", "8fx_generic_water_tornado_state_4530961",
        "8fx_generic_water_tornado_state_4530962", "8fx_square_gradient", "8fx_generic_water_tornado_state_4530963",
        "7fx_lightraysup", "8fx_square_soft"),
    MODEL_FLOOD_WAVE: (
        "water_hard_blendadd_edioted2", "8fx_water_scroll_alpha2", "8fx_water_scroll_alphadissolve",
        "smoke_loose_02_256_blend_contrast", "water_hard_blendadd_edioted3", "7fx_wavey_mask_horizontal",
        "8fx_water_scroll7", "8fx_square_soft", "water_tide2", "8fx_square_gradient", "water_tide2_seamless"),
    MODEL_GEYSER: (
        "water_caustic_blendadd3", "8fx_water_scroll_alpha2", "8fx_water_scroll_alphadissolve",
        "bubble_soft_distortion", "smoke_htv_mod4x_v2", "smoke_loose_02_256_blend_contrast", "8fx_water_scroll5",
        "white8x8", "water_hard_blendadd_edioted3", "water_hard_blendadd_edioted2"),
}
for _model, (_color, _icon) in zip(MODEL_ORDER, ORDER_SIGNS):
    TEXTURES[_model] = (f"raidtarget_{_icon}", "wind_2")
# The one texture a model names outside SPELLS\ (patch-WC2; packed at its own archive path from EXTRA/).
EXTRA_TEXTURE = ("patch-WC2", "world/expansion07/doodads/fx/8fx_generic_mechanical_impact_small_spark_3_2924162.blp")
# Required for the look (ruling #32 A) first, then the optional files that came cheaply.
REQUIRED_MODELS = (MODEL_BLOOD_POOL, MODEL_WATERSPOUT)
OPTIONAL_MODELS = (MODEL_FLOOD_WAVE, MODEL_GEYSER, *MODEL_ORDER)
ALL_MODELS = (*REQUIRED_MODELS, *OPTIONAL_MODELS)

# --- Stock rows this script reuses by id (--dry-run verifies them in the working copy) ---
STOCK_EFFECTS = {                      # SVEN id -> lowercase FileName
    2382: "spells\\dragonflamebreath.mdx",
    2383: "spells\\dragonflamebreath180.mdx",
    1923: "spells\\tranquility_area.mdx",
    622: "spells\\spellobject_wrench.mdx",
}
FIRE_PRECAST_HAND_KIT = 790            # AnimID 51, BreathEffect 287 "Fire Precast Hand": the Flame Sweep's precast
KIT_FLAME_BREATH_SOURCE = 3449         # AnimID 53, BreathEffect 2383 (dragonflamebreath180), sound 5057
KIT_BREATH_NARROW_SOURCE = 1444        # AnimID 53, BreathEffect 2382 (dragonflamebreath), sound 5057
KIT_BEFUDDLE_SOURCE = 691              # Drunk: ShadowWordBefuddle_Head, AnimID 14 (the stun pose) dropped
KIT_HOOK_CHANNEL_SOURCE = 11899        # Scourge Hook channel (chain effect 776): the Chain Heat copy
KIT_HOOK_STATE = 11898                 # its chest hit
CHAIN_FIRE_RED = 344                   # SpellChainEffects 344 Beam_FireRed (0.7 wide)
STOCK_VINE_KIT = 79                    # StateKit: chain effect 321 Beam_VineGreen 0.5, anim 124
STOCK_TENDRIL_KIT = 12262              # ChannelKit: chain effect 818 Beam_VineGreen 1.23
STOCK_CORRUPTION_KIT = 234             # StateKit: Corruption_ImpactDot_Med_Base
STOCK_SV_BOOZE = 6665                  # Booze Spit's source row: Cast 1366, Impact 527, State 691 (anim 14)
STOCK_SV_CONCUSSIVE = 3180             # Concussive Shot: missile 1547, impact 7610, State 1564 (Sap_State_Head)
STOCK_SV_CHAIN = 12814                 # Scourge Hook: State 11898, Channel 11899
STOCK_SOURCE_VISUALS = (STOCK_SV_BOOZE, STOCK_SV_CONCUSSIVE, STOCK_SV_CHAIN)
STOCK_SOURCE_KITS = (FIRE_PRECAST_HAND_KIT, KIT_FLAME_BREATH_SOURCE, KIT_BREATH_NARROW_SOURCE, KIT_BEFUDDLE_SOURCE,
                     KIT_HOOK_CHANNEL_SOURCE, KIT_HOOK_STATE, STOCK_VINE_KIT, STOCK_TENDRIL_KIT,
                     STOCK_CORRUPTION_KIT)

# creature_model_info (DisplayID, BoundingRadius, CombatReach, Gender, DisplayID_Other_Gender): a flat model needs
# 0.5 / 0.5 so melee does not see it (RB-10; the Uldaman discs and the Zul'Gurub void disc use the same).
NEW_MODEL_INFO = ((CDI_BLOOD_POOL, 0.5, 0.5, 2, 0),)

# GameObjectDisplayInfo: (id, ModelName as the stock rows spell it, geo box min xyz, max xyz). The boxes are the M2
# bounding boxes read from common-2.MPQ (6.87 x 7.53 x 9.67 and 3.31 x 2.69 x 0.73 yd, VR "Dire Maul materials").
GO_DISPLAYS = (
    (GODI_OGRE_POST, "World\\Kalimdor\\DireMaul\\PassiveDoodads\\OgrePosts\\DiremaulOgrePost03.mdx",
     (-4.643, -3.986, -0.066), (2.230, 3.546, 9.605)),
    (GODI_GROUND_RUBBLE, "World\\Kalimdor\\DireMaul\\PassiveDoodads\\Rubble\\DiremaulGroundRubble02.mdx",
     (-1.737, -1.381, 0.001), (1.576, 1.311, 0.732)),
)

# --- Assets: (archive, path in the archive, working-copy destination) ---


def _assets() -> list[tuple[str, str, Path]]:
    assets: list[tuple[str, str, Path]] = []
    for model in ALL_MODELS:
        assets.append(("patch-N", f"SPELLS/{model}.m2", SPELLS_DIR / f"{model}.m2"))
        assets.append(("patch-N", f"SPELLS/{model}00.skin", SPELLS_DIR / f"{model}00.skin"))
    textures = sorted({t for names in TEXTURES.values() for t in names})
    for texture in textures:
        assets.append(("patch-N", f"SPELLS/{texture}.blp", SPELLS_DIR / f"{texture}.blp"))
    archive, path = EXTRA_TEXTURE
    assets.append((archive, path, EXTRA_DIR.joinpath(*path.split("/"))))
    return assets


def _asset_paths() -> list[Path]:
    return [dest for _, _, dest in _assets()]


# --- Rows ---


def _effect_rows() -> list[tuple[int, str, str, float]]:
    """(id, name, FileName, scale) of every effect; AreaEffectSize 0 on all of them (a fixed size, not the radius)."""
    rows = [
        (EFFECT_WATERSPOUT, "Waterspout", model_path(MODEL_WATERSPOUT), WATERSPOUT_SCALE),
        (EFFECT_FLOOD_WAVE, "Flood Wave", model_path(MODEL_FLOOD_WAVE), FLOOD_WAVE_SCALE),
        (EFFECT_GEYSER, "Geyser", model_path(MODEL_GEYSER), GEYSER_SCALE),
        (EFFECT_FLAME_SWEEP, "Flame Sweep", "spells\\dragonflamebreath180.mdx", FLAME_SWEEP_SCALE),
        (EFFECT_FIRE_BREATH_CONE, "Fire Breath Cone", "spells\\dragonflamebreath.mdx", FIRE_BREATH_CONE_SCALE),
        (EFFECT_DREAM_BLOOM, "Dream Bloom", "spells\\tranquility_area.mdx", DREAM_BLOOM_SCALE),
    ]
    for i, (model, (color, icon)) in enumerate(zip(MODEL_ORDER, ORDER_SIGNS)):
        rows.append((EFFECT_ORDER_FIRST + i, f"Order Sign {icon}", model_path(model), ORDER_SIGN_SCALE))
    return rows


def build_effect_name_rows() -> list[dict]:
    return sorted((_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                        AreaEffectSize=0.0, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
                   for id_, name, file_name, scale in _effect_rows()), key=lambda r: r["ID"])


def build_kit_rows() -> list[dict]:
    """The new kits, sorted by id: the spout, wave and geyser, the two breaths, Drunk (KIT691 without anim 14), the
    wrench, the Dream Bloom, the Chain Heat (the hook channel with chain effect 344) and the eight order signs."""
    stock = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, set(STOCK_SOURCE_KITS))
    flame = dict(stock[KIT_FLAME_BREATH_SOURCE])
    flame.update(ID=KIT_FLAME_SWEEP, BreathEffect=EFFECT_FLAME_SWEEP)
    narrow = dict(stock[KIT_BREATH_NARROW_SOURCE])
    narrow.update(ID=KIT_FIRE_BREATH_CONE, BreathEffect=EFFECT_FIRE_BREATH_CONE)
    drunk = dict(stock[KIT_BEFUDDLE_SOURCE])
    drunk.update(ID=KIT_DRUNK, AnimID=0)
    chain = dict(stock[KIT_HOOK_CHANNEL_SOURCE])
    chain.update(ID=KIT_CHAIN_HEAT, CharParamZero_1=float(CHAIN_FIRE_RED))
    rows = [
        _kit_row(KIT_WATERSPOUT, BaseEffect=EFFECT_WATERSPOUT),
        _kit_row(KIT_FLOOD_WAVE, BaseEffect=EFFECT_FLOOD_WAVE),
        _kit_row(KIT_GEYSER, WorldEffect=EFFECT_GEYSER),
        flame, narrow, drunk,
        _kit_row(KIT_TRAP_PARTS, RightHandEffect=622),
        _kit_row(KIT_DREAM_BLOOM, BaseEffect=EFFECT_DREAM_BLOOM),
        chain,
    ]
    rows += [_kit_row(KIT_ORDER_FIRST + i, BaseEffect=EFFECT_ORDER_FIRST + i) for i in range(len(MODEL_ORDER))]
    return sorted(rows, key=lambda r: r["ID"])


def _copy_visual(stock: dict, new_id: int, **fields) -> dict:
    row = dict(stock)
    row["ID"] = new_id
    row.update(fields)
    return row


def build_spellvisual_rows() -> list[dict]:
    stock = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(STOCK_SOURCE_VISUALS))
    flame = _row(dbcfmt.SPELLVISUAL, SV_FLAME_SWEEP, PrecastKit=FIRE_PRECAST_HAND_KIT, CastKit=KIT_FLAME_SWEEP,
                 MissileAttachment=NO_ATTACHMENT)
    cone = _row(dbcfmt.SPELLVISUAL, SV_FIRE_BREATH_CONE, PrecastKit=FIRE_PRECAST_HAND_KIT,
                CastKit=KIT_FIRE_BREATH_CONE, MissileAttachment=NO_ATTACHMENT)
    geyser = _row(dbcfmt.SPELLVISUAL, SV_GEYSER, InstantAreaKit=KIT_GEYSER, MissileAttachment=NO_ATTACHMENT)
    tendril = _row(dbcfmt.SPELLVISUAL, SV_TENDRIL, ChannelKit=STOCK_TENDRIL_KIT, MissileDestinationAttachment=1,
                   MissileAttachment=NO_ATTACHMENT)
    chain = _copy_visual(stock[STOCK_SV_CHAIN], SV_CHAIN_HEAT, ChannelKit=KIT_CHAIN_HEAT)
    rows = [
        _state_visual(SV_WATERSPOUT, KIT_WATERSPOUT),
        _state_visual(SV_FLOOD_WAVE, KIT_FLOOD_WAVE),
        geyser, flame, cone,
        _state_visual(SV_VINE_BOND, STOCK_VINE_KIT),
        tendril,
        _state_visual(SV_CORRUPTION, STOCK_CORRUPTION_KIT),
        _state_visual(SV_DRUNK, KIT_DRUNK),
        _copy_visual(stock[STOCK_SV_BOOZE], SV_BOOZE_SPIT, StateKit=0),
        _copy_visual(stock[STOCK_SV_CONCUSSIVE], SV_CONCUSSIVE, StateKit=0),
        _state_visual(SV_TRAP_PARTS, KIT_TRAP_PARTS),
        _state_visual(SV_DREAM_BLOOM, KIT_DREAM_BLOOM),
        chain,
    ]
    rows += [_state_visual(SV_ORDER_X + i, KIT_ORDER_FIRST + i) for i in range(len(MODEL_ORDER))]
    return sorted(rows, key=lambda r: r["ID"])


def build_creature_model_rows() -> list[dict]:
    """CreatureModelData: only the blood pool (a flat quad used as a creature model, Flags / SizeClass / BloodID as the
    proven-live marker rows, no collision box)."""
    return [_flat_model_row(CMD_BLOOD_POOL, MODEL_BLOOD_POOL)]


def build_creature_display_rows() -> list[dict]:
    """The blood pool display (model scale 1.0: the creature scale carries the radius, scale = r / 6.5)."""
    return [_row(dbcfmt.CREATUREDISPLAYINFO, CDI_BLOOD_POOL, ModelID=CMD_BLOOD_POOL, CreatureModelScale=1.0,
                 CreatureModelAlpha=255, BloodLevel=1)]


def build_gameobject_display_rows() -> list[dict]:
    rows = []
    for id_, name, (min_x, min_y, min_z), (max_x, max_y, max_z) in GO_DISPLAYS:
        rows.append(_row(dbcfmt.GAMEOBJECTDISPLAYINFO, id_, ModelName=name, GeoBoxMinX=min_x, GeoBoxMinY=min_y,
                         GeoBoxMinZ=min_z, GeoBoxMaxX=max_x, GeoBoxMaxY=max_y, GeoBoxMaxZ=max_z))
    return sorted(rows, key=lambda r: r["ID"])


def build_creature_model_info_sql() -> str:
    """The `creature_model_info` row of the minted display (idempotent: deletes exactly its id first)."""
    ids = ", ".join(str(row[0]) for row in sorted(NEW_MODEL_INFO))
    values = ",\n".join(f"({d}, {radius}, {reach}, {gender}, {other})"
                        for d, radius, reach, gender, other in sorted(NEW_MODEL_INFO))
    columns = "(`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, `DisplayID_Other_Gender`)"
    return "\n".join([
        f"DELETE FROM `creature_model_info` WHERE `DisplayID` IN ({ids});",
        f"INSERT INTO `creature_model_info` {columns} VALUES\n{values};",
    ])


def pool_scale(radius_yards: float) -> float:
    """Object scale of the blood pool display for a radius in yards."""
    return radius_yards / BLOOD_POOL_QUAD_RADIUS


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/dire_maul/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "dire_maul" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("dire_maul_visuals", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check_stock_ids() -> list[str]:
    """Confirms every stock or shipped id `_visuals.py` names (and the stock rows this script copies) exists in the
    working copy; returns one-line notes."""
    visuals = _load_visuals()
    _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL,
           set(visuals.STOCK_SPELL_VISUALS) | set(visuals.SHIPPED_SPELL_VISUALS) | set(STOCK_SOURCE_VISUALS))
    _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, set(STOCK_SOURCE_KITS) | {STOCK_VINE_KIT, STOCK_TENDRIL_KIT,
                                                                                  STOCK_CORRUPTION_KIT})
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
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} GameObjectDisplayInfo ids exist (plus the stock source kits "
            f"and effects the rows copy)"]


_BUILDERS = (
    ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows, VISUAL_BLOCK),
    ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows, VISUAL_BLOCK),
    ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows, VISUAL_BLOCK),
    ("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, build_creature_model_rows, DISPLAY_BLOCK),
    ("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, build_creature_display_rows, DISPLAY_BLOCK),
    ("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO, build_gameobject_display_rows, GODI_BLOCK),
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
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the dire_maul block")


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual, CreatureModelData, CreatureDisplayInfo and GameObjectDisplayInfo (the kit and
    effect tables are client-only) plus the creature_model_info row (after the display row). Range-deletes exactly the
    ids this script spans, so a rerun is idempotent."""
    blocks = []
    for table, builder in ((dbcfmt.SPELLVISUAL, build_spellvisual_rows),
                           (dbcfmt.CREATUREMODELDATA, build_creature_model_rows),
                           (dbcfmt.CREATUREDISPLAYINFO, build_creature_display_rows),
                           (dbcfmt.GAMEOBJECTDISPLAYINFO, build_gameobject_display_rows)):
        built = _signed(builder())
        built_ids = [r["ID"] for r in built]
        blocks.append(_table_block(table, {"start": min(built_ids), "end": max(built_ids)}, built, []))
        if table is dbcfmt.CREATUREDISPLAYINFO:
            blocks.append(build_creature_model_info_sql())
    return "\n\n".join(blocks) + "\n"


# --- Extraction -------------------------------------------------------------------------------------------------------


def extract_assets() -> None:
    """Pulls the Ascension assets (read-only backup) into the working copy (files already present are kept)."""
    added = 0
    with tempfile.TemporaryDirectory() as tmp:
        workdir = Path(tmp)
        for archive, path, dest in _assets():
            if not dest.is_file():
                _extract_one(archive, path, dest, workdir)
                added += 1
    print(f"extracted {added} asset(s) into {DBC_DIR.parent} (0 means everything was already there); "
          f"Ascension source {ASCENSION_DATA}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sql-out", type=Path, default=None,
                        help="Write the matching server-side SQL migration to this path (see module docstring).")
    parser.add_argument("--dry-run", action="store_true",
                        help="Print the rows, the stock-id and asset checks and the SQL; write nothing.")
    parser.add_argument("--extract", action="store_true",
                        help="Pull the missing assets from the Ascension backup into the working copy, then stop.")
    args = parser.parse_args()

    if args.extract:
        extract_assets()
        return

    missing = [str(p) for p in _asset_paths() if not p.is_file()]
    if missing and not args.dry_run:
        raise SystemExit(f"missing assets ({len(missing)}): {missing[:3]} ... - run with --extract first")

    built = [(what, builder(), block) for what, _table, builder, block in _BUILDERS]
    for what, rows, block in built:
        _check_block(rows, block, what)

    if args.dry_run:
        for note in check_stock_ids():
            print("stock:", note)
        check_no_collisions()
        print("no foreign row in the minted id blocks of the working copy")
        for what, rows, _block in built:
            for row in rows:
                print(f"{what}:", {k: v for k, v in row.items() if v and v != NOFIELD or k == "ID"})
        print("assets packed by build_patch_m.py (MISSING = run --extract):")
        for path in _asset_paths():
            print(f"  {path.relative_to(DBC_DIR.parent)} ({path.stat().st_size} bytes)" if path.is_file()
                  else f"  {path.relative_to(DBC_DIR.parent)} MISSING")
        print(build_pending_sql())
        return

    check_stock_ids()
    check_no_collisions()
    added = 0
    for filename, table, builder, _block in _BUILDERS:
        added += _merge(DBC_DIR / filename, table, builder())
    print(f"added {added} row(s) across the 6 working-copy DBCs (0 means everything already existed)")

    if args.sql_out:
        args.sql_out.write_text(build_pending_sql())
        print(f"wrote server-side SQL -> {args.sql_out}")


if __name__ == "__main__":
    main()
