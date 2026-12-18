#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the Maraudon build needs (Maraudon build, WP V; handoff
.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.3 and s3.10, with VISUALS-REPORT.md Part 2). Same shape as
patch_razorfen_downs_vfx_models.py (SpellVisual rows) and patch_blackfathom_deeps_vfx_models.py (creature display rows
with their creature_model_info), whose helpers it shares. Looks that have a stock or shipped fallback name it in
source/npcs/maraudon/_visuals.py (`*_FALLBACK`).

Boundary (RB-111): this script reads the working-copy DBCs, writes only (a) those working-copy DBCs (gitignored,
var/model-visual-dbc/) and (b) the SQL file named by --sql-out / --sql-only. No database, no secret, no docker, no
server, no asset (every model is stock; there is no Ascension file and no patch-N).

ID blocks (ids.yaml reservation `maraudon`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName / SpellVisualKitModelAttach 94170-94209. SpellVisual 94170-94190
  (the 21 rows of VISUALS-REPORT Part 2). Kit and EffectName numbers equal the SpellVisual's where the look has one;
  the second kit of a look (a cast kit next to a precast kit) takes a spare id: 94191-94193. 94194-94209 stay free.
- CreatureModelData / CreatureDisplayInfo 90420-90423 (pillar, stump, mine mound, War Standard), each with its server
  `creature_model_info` row in the same SQL, after the display rows. 90424-90429 stay free; 90430-90439 are Sunken
  Temple's (VR flag 17, gear ruling G22 A).
- GameObjectDisplayInfo and SoundEntries: none (Zaetar's Remains is stock GODI 3171; the hedges are creatures on CDI
  28634).

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- 94170 Smoke Cloud State: BlackRadiationFog at 4.5 as a BaseEffect State (BFD's Murk 94120 at 4.5 instead of 3.0).
- 94171 Shed landing burst: BloodyExplosionGreen at 2.0 as an InstantArea (the Shed lob SV 14765 has no ImpactKit).
- 94172 Reap cone: SV with a cast kit that is a copy of Cleave_Cast_Base's kit 366 at 4.0 on the stock anim 16.
- 94173 Twisted beam: a ChannelKit copy of kit 12690 (chain 173, ManaBurnBeam_Inverted) on anim 32; the missile
  attachments of the shipped vine channel SV 94006.
- 94174 / 94175 / 94176 Wrath, Roots and Corrupt Forces copies: SV 3860, 38 and 32 with their precast and cast kits
  copied onto anim 32 (the Keeper of the Grove model has only 32 and 16).
- 94177 Avalanche cast: SV 6199 without its StunSwirl State (the cast kit with shake 26 stays).
- 94178 Lane dust: grounddust at 1.5 as a State (the stock Cave In SV 8455 is a Sunken Temple donor).
- 94179 Boulder body: Boulder_Missile at 8.0 as a State on a stalker (about 4.2 yd).
- 94180 Bomb: a copy of SV 889 (the gnome mine blast); 94181 Flash: SV 12861 without its Fear State.
- 94182 Dragon Gun: SV 2857 with its FlameBreath attach at 1.6 (about 20 yd; the stock one is 12.5 yd).
- 94183 Mine glow: flare_state_base at 0.3 as a State; 94184 Mine furrow: BurrowEarth_Brown at 0.35 as a State.
- 94185 Boulder mark: a State kit whose only content is a Boulder_Missile (2.0) model attach on the head with a Z
  offset (SpellVisualKitModelAttach 94185).
- 94186 Boulder land: SV 10475 with its cast kit copied onto anim 32 (Theradras has 32, 16 and 17 only).
- 94187 Dust Field State: SandVortex_State_Base at 1.5; 94188 Dust Devil State: CycloneEarth_State at 1.0;
  94189 Stone Crust State: GrizzlyHills_Boulder01 at 0.8.
- 94190 Gaze copy: SV 247 (Repulsive Gaze, a Sunken Temple donor) with its IntimidatingShout ring at 10.0 on anim 32
  and no Fear State.
- CDI/CMD 90420 Bond pillar (ID_Pillar), 90421 pillar stump (ID_PillarBase), 90422 mine mound (DirtMound01 at 0.5),
  90423 War Standard (BannerCentaur01 at 0.25), each a stock doodad model used as a creature. Each has a
  creature_model_info row (gender 2, as the doodad rows of BFD): the radius and reach are the values AT OBJECT SCALE 1
  and include the display row's own scale (the client applies that; the server never reads it).

SpellVisual, CreatureModelData and CreatureDisplayInfo are server-loaded, so `--sql-out PATH` (or `--sql-only PATH`,
which writes the SQL without touching the working copy) emits their overlay plus the model info rows (SpellVisualKit,
SpellVisualEffectName and SpellVisualKitModelAttach are client-only).

Usage:
    cd apps/dbc-tools
    python3 patch_maraudon_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_maraudon_vfx_models.py --sql-only \
        ../../data/sql/updates/pending_db_world/rev_visuals_maraudon.sql
then (at deploy, the orchestrator) --sql-out to merge the working copy and build_patch_m.py (patch-M.mpq).
"""

from __future__ import annotations

import argparse
import importlib.util
import os
from pathlib import Path

import patch_uldaman_vfx_models as _uldaman
from lib import dbcfile, dbcfmt
from lib.sql_out import _table_block
from patch_dire_maul_vfx_models import _copy_visual
from patch_priest_vfx_models import DBC_DIR, NOFIELD, _kit_row, _merge, _row
from patch_rogue_vfx_models import NO_ATTACHMENT
from patch_uldaman_vfx_models import _check_block, _same_row, _signed, _state_visual, _stock

# Maraudon blocks (ids.yaml `reservations: maraudon:`).
VISUAL_BLOCK = {"start": 94170, "end": 94209}
DISPLAY_BLOCK = {"start": 90420, "end": 90423}

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_SMOKE_CLOUD = 94170
SV_SHED_LAND = 94171
SV_REAP = 94172
SV_TWISTED_BEAM = 94173
SV_WRATH = 94174
SV_ROOTS = 94175
SV_FORCES = 94176
SV_AVALANCHE = 94177
SV_LANE_DUST = 94178
SV_BOULDER_BODY = 94179
SV_BOMB = 94180
SV_FLASH = 94181
SV_DRAGON_GUN = 94182
SV_MINE_GLOW = 94183
SV_MINE_FURROW = 94184
SV_BOULDER_MARK = 94185
SV_BOULDER_LAND = 94186
SV_DUST_FIELD = 94187
SV_DUST_DEVIL = 94188
SV_STONE_CRUST = 94189
SV_GAZE = 94190

# --- SpellVisualKit ids (a second kit of one look takes a spare id; none for SV 94177, 94180 and 94181) ---
KIT_SMOKE_CLOUD = 94170
KIT_SHED_LAND = 94171
KIT_REAP = 94172
KIT_TWISTED_BEAM = 94173
KIT_WRATH_PRECAST = 94174
KIT_ROOTS_PRECAST = 94175
KIT_FORCES_PRECAST = 94176
KIT_LANE_DUST = 94178
KIT_BOULDER_BODY = 94179
KIT_DRAGON_GUN = 94182
KIT_MINE_GLOW = 94183
KIT_MINE_FURROW = 94184
KIT_BOULDER_MARK = 94185
KIT_BOULDER_LAND = 94186
KIT_DUST_FIELD = 94187
KIT_DUST_DEVIL = 94188
KIT_STONE_CRUST = 94189
KIT_GAZE = 94190
KIT_WRATH_CAST = 94191
KIT_ROOTS_CAST = 94192
KIT_FORCES_CAST = 94193

# --- SpellVisualEffectName ids ---
EFFECT_SMOKE_CLOUD = 94170
EFFECT_SHED_LAND = 94171
EFFECT_REAP = 94172
EFFECT_LANE_DUST = 94178
EFFECT_BOULDER_BODY = 94179
EFFECT_DRAGON_GUN = 94182
EFFECT_MINE_GLOW = 94183
EFFECT_MINE_FURROW = 94184
EFFECT_BOULDER_MARK = 94185
EFFECT_DUST_FIELD = 94187
EFFECT_DUST_DEVIL = 94188
EFFECT_STONE_CRUST = 94189
EFFECT_GAZE = 94190

# --- SpellVisualKitModelAttach ids (the Dragon Gun's flame and the boulder over a head) ---
ATTACH_DRAGON_GUN = 94182
ATTACH_BOULDER_MARK = 94185

# --- CreatureModelData / CreatureDisplayInfo ids (one model per display) ---
CDI_PILLAR = 90420
CDI_STUMP = 90421
CDI_MINE_MOUND = 90422
CDI_WAR_STANDARD = 90423

# --- Scales (first guesses; tune in game, one number each) ---
SMOKE_CLOUD_SCALE = 4.5                 # BlackRadiationFog: about 8 yd at 3.0 (BFD's Murk), so about 12 yd at 4.5
SHED_LAND_SCALE = 2.0                   # BloodyExplosionGreen at x2 (stock EN 3614): about a 5 yd circle
REAP_SCALE = 4.0                        # Cleave_Cast_Base: a 2.2 x 3.4 yd crescent at 1.0, about 9 x 14 yd at 4.0
LANE_DUST_SCALE = 1.5                   # grounddust (stock Cave In is a small puff)
BOULDER_BODY_SCALE = 8.0                # Boulder_Missile: about 2.2 yd at 4.5 (VR), so about 4.2 yd at 8.0
DRAGON_GUN_SCALE = 1.6                  # FlameBreath: 12.47 yd at 1.0 (VR), about 20 yd at 1.6
MINE_GLOW_SCALE = 0.3                   # flare_state_base (the shipped 5 yd lantern is 0.72)
MINE_FURROW_SCALE = 0.35                # BurrowEarth_Brown_Missile (stock EN 4223)
BOULDER_MARK_SCALE = 2.0                # Boulder_Missile: about 1 yd over a head
BOULDER_MARK_OFFSET_Z = 1.0             # yards above the head attachment point
DUST_FIELD_SCALE = 1.5                  # SandVortex_State_Base
DUST_DEVIL_SCALE = 1.0                  # CycloneEarth_State: 5 x 4.2 x 6.9 yd (VR; the shipped 90813 is x0.45)
STONE_CRUST_SCALE = 0.8                 # GrizzlyHills_Boulder01
GAZE_SCALE = 10.0                       # IntimidatingShout_Cast_Base ring
ANIM_CAST = 32                          # the only cast anim on the Keeper of the Grove and Theradras models
ANIM_REAP = 16                          # VR: Razorlash's cast anim for the cone

# --- Stock rows this script copies or reuses by id (--dry-run verifies them in the working copy) ---
STOCK_SV_WRATH = 3860                   # Wrath 21807: Precast 3290 (anim 51), Cast 3291 (anim 53), missile 1884
STOCK_SV_ROOTS = 38                     # Entangling Roots: Precast 345 (anim 52), Cast 181 (anim 54), State 66
STOCK_SV_FORCES = 32                    # Corrupt Forces of Nature 21968's visual: Precast 345, Cast 181, Impact 56
STOCK_SV_AVALANCHE = 6199               # State 349 (StunSwirl head), Channel 5609 (anim 125, shake 26)
STOCK_SV_BOMB = 889                     # the gnome mine blast: Cast 5009, TargetImpact 286, InstantArea 9204
STOCK_SV_FLASH = 12861                  # Flash Bomb: Cast 480, Impact 728, State 4031 (Fear), missile 440
STOCK_SV_DRAGON_GUN = 2857              # Channel 13301 (anim 124, FlameBreath attach 1141)
STOCK_SV_BOULDER = 10475                # Boulder: Cast 172 (anim 107), Impact 11807, missile 4119
STOCK_SV_GAZE = 247                     # Psychic Scream's: Cast 389 (anim 55, ring 376), State 4031 (Fear)
SHIPPED_SV_VINE_CHANNEL = 94006         # Dire Maul vine channel (chain 818): the channel's attachments
STOCK_KIT_WRATH_PRECAST = 3290
STOCK_KIT_WRATH_CAST = 3291
STOCK_KIT_ROOTS_PRECAST = 345
STOCK_KIT_ROOTS_CAST = 181
STOCK_KIT_CLEAVE_CAST = 366             # anim 57, BaseEffect 1643 (Cleave_Cast_Base), a tint charproc
STOCK_KIT_CHAIN_173 = 12690             # ChannelKit: chain 173 (ManaBurnBeam_Inverted), anim 124
STOCK_KIT_BOULDER_CAST = 172            # anim 107, a tint charproc
STOCK_KIT_GAZE_CAST = 389               # anim 55, BaseEffect 376
STOCK_KIT_DRAGON_GUN = 13301            # ChannelKit, anim 124, flags 64
STOCK_ATTACH_DRAGON_GUN = 1141          # SpellVisualKitModelAttach: FlameBreath on attachment 21, Z -0.3, pitch 1.57
HEAD_ATTACHMENT = 20                    # SpellVisualKitModelAttach attachment id of the head (stock kit 13931 uses it)
STOCK_EFFECTS = {                       # SVEN id -> lowercase FileName
    3174: "spells\\blackradiationfog.mdx",
    3614: "spells\\bloodyexplosiongreen.mdx",
    1643: "spells\\cleave_cast_base.mdx",
    1983: "spells\\grounddust.mdx",
    3992: "spells\\boulder_missile.mdx",
    1345: "spells\\flamebreath.mdx",
    3021: "spells\\flare_state_base.mdx",
    4223: "spells\\burrowearth_brown_missile.mdx",
    2993: "spells\\sandvortex_state_base.mdx",
    1014: "spells\\cycloneearth_state.mdx",
    4118: "world\\expansion02\\doodads\\grizzlyhills\\rocks\\grizzlyhills_boulder01.mdx",
    376: "spells\\intimidatingshout_cast_base.mdx",
}
STOCK_SOURCE_VISUALS = (STOCK_SV_WRATH, STOCK_SV_ROOTS, STOCK_SV_FORCES, STOCK_SV_AVALANCHE, STOCK_SV_BOMB,
                        STOCK_SV_FLASH, STOCK_SV_DRAGON_GUN, STOCK_SV_BOULDER, STOCK_SV_GAZE, SHIPPED_SV_VINE_CHANNEL)
STOCK_SOURCE_KITS = (STOCK_KIT_WRATH_PRECAST, STOCK_KIT_WRATH_CAST, STOCK_KIT_ROOTS_PRECAST, STOCK_KIT_ROOTS_CAST,
                     STOCK_KIT_CLEAVE_CAST, STOCK_KIT_CHAIN_173, STOCK_KIT_BOULDER_CAST, STOCK_KIT_GAZE_CAST,
                     STOCK_KIT_DRAGON_GUN)

# --- Models of the four displays (stock doodads used as creatures) ---
MODEL_PILLAR = "World\\Expansion02\\Doodads\\Generic\\IronDwarf\\ID_Pillar.mdx"            # GODI 7787: 3.4 x 3.8 x 8.75
MODEL_STUMP = "World\\Expansion02\\Doodads\\Generic\\IronDwarf\\ID_PillarBase.mdx"         # GODI 7854: 4.2 x 4.4 x 2.8
MODEL_MOUND = "World\\Azeroth\\Duskwood\\PassiveDoodads\\Tombs\\DirtMound01.mdx"           # GODI 20: 3.39 x 2.07 x 0.68
MODEL_BANNER = "World\\Kalimdor\\Desolace\\PassiveDoodads\\KodoGraveBones\\BannerCentaur01.mdx"  # GODI 2933: 19.6 tall
MOUND_DISPLAY_SCALE = 0.5               # DirtMound01 at half scale: about 1.7 x 1 yd
BANNER_DISPLAY_SCALE = 0.25             # BannerCentaur01 at 0.25: about 4.9 yd tall
# (display id, ModelName, CDI CreatureModelScale, CMD CollisionWidth, CMD CollisionHeight): the collision box is in
# model units (the client scales it by the display scale), the model's own geobox read from the GODI rows.
DISPLAYS = (
    (CDI_PILLAR, MODEL_PILLAR, 1.0, 3.4, 8.75),
    (CDI_STUMP, MODEL_STUMP, 1.0, 4.2, 2.8),
    (CDI_MINE_MOUND, MODEL_MOUND, MOUND_DISPLAY_SCALE, 3.39, 0.68),
    (CDI_WAR_STANDARD, MODEL_BANNER, BANNER_DISPLAY_SCALE, 4.3, 19.6),
)

# creature_model_info (server only), (DisplayID, BoundingRadius, CombatReach, Gender, DisplayID_Other_Gender): the
# values at object scale 1 INCLUDING the display's own scale. A zero radius makes a unit unhittable (RB-10). Gender 2
# as the doodad rows of Blackfathom Deeps.
NEW_MODEL_INFO = (
    (CDI_PILLAR, 1.7, 4.4, 2, 0),           # 3.4 yd wide, 8.75 yd tall
    (CDI_STUMP, 2.1, 1.5, 2, 0),            # 4.2 yd wide, 2.8 yd tall
    (CDI_MINE_MOUND, 0.85, 0.35, 2, 0),     # 3.39 yd x 0.5
    (CDI_WAR_STANDARD, 0.55, 2.5, 2, 0),    # 4.3 yd x 0.25 wide, 4.9 yd tall
)


def use_dbc_dir(path: Path) -> None:
    """Points this script and the shared helpers at another DBFilesClient (a writable scratch copy)."""
    global DBC_DIR
    DBC_DIR = Path(path)
    _uldaman.DBC_DIR = DBC_DIR


# --- Rows -------------------------------------------------------------------------------------------------------------


def _effect_rows() -> list[tuple[int, str, str, float, float]]:
    """(id, name, FileName, scale, AreaEffectSize). AreaEffectSize 0 (a fixed size) except the Dragon Gun's, which keeps
    the stock breath's 1.0."""
    return [
        (EFFECT_SMOKE_CLOUD, "Smoke Cloud State", "Spells\\BlackRadiationFog.mdx", SMOKE_CLOUD_SCALE, 0.0),
        (EFFECT_SHED_LAND, "Shed Landing Burst", "Spells\\BloodyExplosionGreen.mdx", SHED_LAND_SCALE, 0.0),
        (EFFECT_REAP, "Reap Cone", "Spells\\Cleave_Cast_Base.mdx", REAP_SCALE, 0.0),
        (EFFECT_LANE_DUST, "Lane Dust State", "spells\\grounddust.mdx", LANE_DUST_SCALE, 0.0),
        (EFFECT_BOULDER_BODY, "Boulder Body State", "spells\\boulder_missile.mdx", BOULDER_BODY_SCALE, 0.0),
        (EFFECT_DRAGON_GUN, "Dragon Gun", "Spells\\FlameBreath.mdx", DRAGON_GUN_SCALE, 1.0),
        (EFFECT_MINE_GLOW, "Mine Glow State", "spells\\flare_state_base.mdx", MINE_GLOW_SCALE, 0.0),
        (EFFECT_MINE_FURROW, "Mine Furrow State", "Spells\\BurrowEarth_Brown_Missile.mdx", MINE_FURROW_SCALE, 0.0),
        (EFFECT_BOULDER_MARK, "Boulder Mark", "spells\\boulder_missile.mdx", BOULDER_MARK_SCALE, 0.0),
        (EFFECT_DUST_FIELD, "Dust Field State", "spells\\SandVortex_State_Base.mdx", DUST_FIELD_SCALE, 0.0),
        (EFFECT_DUST_DEVIL, "Dust Devil State", "Spells\\CycloneEarth_State.mdx", DUST_DEVIL_SCALE, 0.0),
        (EFFECT_STONE_CRUST, "Stone Crust State",
         "World\\Expansion02\\Doodads\\GrizzlyHills\\Rocks\\GrizzlyHills_Boulder01.mdx", STONE_CRUST_SCALE, 0.0),
        (EFFECT_GAZE, "Repulsive Gaze Ring", "Spells\\IntimidatingShout_Cast_Base.mdx", GAZE_SCALE, 0.0),
    ]


def build_effect_name_rows() -> list[dict]:
    return sorted((_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                        AreaEffectSize=area, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
                   for id_, name, file_name, scale, area in _effect_rows()), key=lambda r: r["ID"])


def _copy_kit(stock: dict, new_id: int, **fields) -> dict:
    row = dict(stock)
    row["ID"] = new_id
    row.update(fields)
    return row


def build_kit_rows() -> list[dict]:
    """The new kits, sorted by id: the State kits, the burst, the cone cast, the anim-32 copies of the Keeper's and
    Theradras's cast kits, the chain 173 channel, the Dragon Gun channel and the empty kit the boulder mark's attach
    hangs on."""
    stock = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, set(STOCK_SOURCE_KITS))
    rows = [
        _kit_row(KIT_SMOKE_CLOUD, BaseEffect=EFFECT_SMOKE_CLOUD),
        _kit_row(KIT_SHED_LAND, WorldEffect=EFFECT_SHED_LAND),
        _copy_kit(stock[STOCK_KIT_CLEAVE_CAST], KIT_REAP, AnimID=ANIM_REAP, BaseEffect=EFFECT_REAP),
        _copy_kit(stock[STOCK_KIT_CHAIN_173], KIT_TWISTED_BEAM, AnimID=ANIM_CAST),
        _copy_kit(stock[STOCK_KIT_WRATH_PRECAST], KIT_WRATH_PRECAST, AnimID=ANIM_CAST),
        _copy_kit(stock[STOCK_KIT_ROOTS_PRECAST], KIT_ROOTS_PRECAST, AnimID=ANIM_CAST),
        _copy_kit(stock[STOCK_KIT_ROOTS_PRECAST], KIT_FORCES_PRECAST, AnimID=ANIM_CAST),
        _kit_row(KIT_LANE_DUST, BaseEffect=EFFECT_LANE_DUST),
        _kit_row(KIT_BOULDER_BODY, BaseEffect=EFFECT_BOULDER_BODY),
        _copy_kit(stock[STOCK_KIT_DRAGON_GUN], KIT_DRAGON_GUN),
        _kit_row(KIT_MINE_GLOW, BaseEffect=EFFECT_MINE_GLOW),
        _kit_row(KIT_MINE_FURROW, BaseEffect=EFFECT_MINE_FURROW),
        _kit_row(KIT_BOULDER_MARK),
        _copy_kit(stock[STOCK_KIT_BOULDER_CAST], KIT_BOULDER_LAND, AnimID=ANIM_CAST),
        _kit_row(KIT_DUST_FIELD, BaseEffect=EFFECT_DUST_FIELD),
        _kit_row(KIT_DUST_DEVIL, BaseEffect=EFFECT_DUST_DEVIL),
        _kit_row(KIT_STONE_CRUST, BaseEffect=EFFECT_STONE_CRUST),
        _copy_kit(stock[STOCK_KIT_GAZE_CAST], KIT_GAZE, AnimID=ANIM_CAST, BaseEffect=EFFECT_GAZE),
        _copy_kit(stock[STOCK_KIT_WRATH_CAST], KIT_WRATH_CAST, AnimID=ANIM_CAST),
        _copy_kit(stock[STOCK_KIT_ROOTS_CAST], KIT_ROOTS_CAST, AnimID=ANIM_CAST),
        _copy_kit(stock[STOCK_KIT_ROOTS_CAST], KIT_FORCES_CAST, AnimID=ANIM_CAST),
    ]
    return sorted(rows, key=lambda r: r["ID"])


def build_spellvisual_rows() -> list[dict]:
    stock = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(STOCK_SOURCE_VISUALS))
    vine = stock[SHIPPED_SV_VINE_CHANNEL]
    rows = [
        _state_visual(SV_SMOKE_CLOUD, KIT_SMOKE_CLOUD),
        _row(dbcfmt.SPELLVISUAL, SV_SHED_LAND, InstantAreaKit=KIT_SHED_LAND, MissileAttachment=NO_ATTACHMENT),
        _row(dbcfmt.SPELLVISUAL, SV_REAP, CastKit=KIT_REAP, MissileAttachment=NO_ATTACHMENT),
        _copy_visual(vine, SV_TWISTED_BEAM, ChannelKit=KIT_TWISTED_BEAM),
        _copy_visual(stock[STOCK_SV_WRATH], SV_WRATH, PrecastKit=KIT_WRATH_PRECAST, CastKit=KIT_WRATH_CAST),
        _copy_visual(stock[STOCK_SV_ROOTS], SV_ROOTS, PrecastKit=KIT_ROOTS_PRECAST, CastKit=KIT_ROOTS_CAST),
        _copy_visual(stock[STOCK_SV_FORCES], SV_FORCES, PrecastKit=KIT_FORCES_PRECAST, CastKit=KIT_FORCES_CAST),
        _copy_visual(stock[STOCK_SV_AVALANCHE], SV_AVALANCHE, StateKit=0),
        _state_visual(SV_LANE_DUST, KIT_LANE_DUST),
        _state_visual(SV_BOULDER_BODY, KIT_BOULDER_BODY),
        _copy_visual(stock[STOCK_SV_BOMB], SV_BOMB),
        _copy_visual(stock[STOCK_SV_FLASH], SV_FLASH, StateKit=0),
        _copy_visual(stock[STOCK_SV_DRAGON_GUN], SV_DRAGON_GUN, ChannelKit=KIT_DRAGON_GUN),
        _state_visual(SV_MINE_GLOW, KIT_MINE_GLOW),
        _state_visual(SV_MINE_FURROW, KIT_MINE_FURROW),
        _state_visual(SV_BOULDER_MARK, KIT_BOULDER_MARK),
        _copy_visual(stock[STOCK_SV_BOULDER], SV_BOULDER_LAND, CastKit=KIT_BOULDER_LAND),
        _state_visual(SV_DUST_FIELD, KIT_DUST_FIELD),
        _state_visual(SV_DUST_DEVIL, KIT_DUST_DEVIL),
        _state_visual(SV_STONE_CRUST, KIT_STONE_CRUST),
        _copy_visual(stock[STOCK_SV_GAZE], SV_GAZE, CastKit=KIT_GAZE, StateKit=0),
    ]
    return sorted(rows, key=lambda r: r["ID"])


def build_model_attach_rows() -> list[dict]:
    """SpellVisualKitModelAttach (client only): the Dragon Gun's flame (stock row 1141 moved onto the 1.6 effect and the
    copied kit) and the boulder over a head (attachment 20, Z offset)."""
    stock = _stock("SpellVisualKitModelAttach.dbc", dbcfmt.SPELLVISUALKITMODELATTACH, {STOCK_ATTACH_DRAGON_GUN})
    gun = dict(stock[STOCK_ATTACH_DRAGON_GUN])
    gun.update(ID=ATTACH_DRAGON_GUN, ParentSpellVisualKitID=KIT_DRAGON_GUN, SpellVisualEffectNameID=EFFECT_DRAGON_GUN)
    mark = _row(dbcfmt.SPELLVISUALKITMODELATTACH, ATTACH_BOULDER_MARK, ParentSpellVisualKitID=KIT_BOULDER_MARK,
                SpellVisualEffectNameID=EFFECT_BOULDER_MARK, AttachmentID=HEAD_ATTACHMENT,
                OffsetZ=BOULDER_MARK_OFFSET_Z)
    return sorted([gun, mark], key=lambda r: r["ID"])


def build_creature_model_rows() -> list[dict]:
    """CreatureModelData: four stock doodads as creature models (Flags / SizeClass / BloodID as the proven-live doodad
    rows of Blackfathom Deeps) with a collision box of the model's own size."""
    return [_row(dbcfmt.CREATUREMODELDATA, id_, Flags=0, ModelName=model, ModelScale=1.0, SizeClass=1, BloodID=1,
                 FootprintParticleScale=1.0, WorldEffectScale=1.0, AttachedEffectScale=1.0, CollisionWidth=width,
                 CollisionHeight=height)
            for id_, model, _scale, width, height in DISPLAYS]


def build_creature_display_rows() -> list[dict]:
    """The four displays (one model each; the model scale is the doodad's own size, see MOUND_DISPLAY_SCALE)."""
    return [_row(dbcfmt.CREATUREDISPLAYINFO, id_, ModelID=id_, CreatureModelScale=scale, CreatureModelAlpha=255,
                 BloodLevel=1)
            for id_, _model, scale, _width, _height in DISPLAYS]


def build_creature_model_info_sql() -> str:
    """The `creature_model_info` rows of the four displays (idempotent: deletes exactly its ids first)."""
    ids = ", ".join(str(row[0]) for row in sorted(NEW_MODEL_INFO))
    values = ",\n".join(f"({d}, {radius}, {reach}, {gender}, {other})"
                        for d, radius, reach, gender, other in sorted(NEW_MODEL_INFO))
    columns = "(`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, `DisplayID_Other_Gender`)"
    return "\n".join([
        f"DELETE FROM `creature_model_info` WHERE `DisplayID` IN ({ids});",
        f"INSERT INTO `creature_model_info` {columns} VALUES\n{values};",
    ])


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/maraudon/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "maraudon" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("maraudon_visuals", path)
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
    _stock("SpellVisualKitModelAttach.dbc", dbcfmt.SPELLVISUALKITMODELATTACH, {STOCK_ATTACH_DRAGON_GUN})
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
            f"rows, kits, attaches and effects the rows copy)"]


_BUILDERS = (
    ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows, VISUAL_BLOCK),
    ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows, VISUAL_BLOCK),
    ("SpellVisualKitModelAttach.dbc", dbcfmt.SPELLVISUALKITMODELATTACH, build_model_attach_rows, VISUAL_BLOCK),
    ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows, VISUAL_BLOCK),
    ("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, build_creature_model_rows, DISPLAY_BLOCK),
    ("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, build_creature_display_rows, DISPLAY_BLOCK),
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
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the maraudon block")


def _wrap_sql(sql: str, limit: int = 120) -> str:
    """Wraps every line over `limit` columns at a ", " (continuation lines indented 4 spaces), so the rev meets the
    repo's .editorconfig; whitespace between tokens does not change the statement."""
    out = []
    for line in sql.split("\n"):
        while len(line) > limit:
            cut = line.rfind(", ", 0, limit - 1)
            if cut <= 4:
                break
            out.append(line[:cut + 1])
            line = "    " + line[cut + 2:]
        out.append(line)
    return "\n".join(out)


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual, CreatureModelData and CreatureDisplayInfo (the kit, effect and attach tables
    are client-only) plus the creature_model_info rows after the display rows (RB skill rule 5). Range-deletes exactly
    the ids this script spans, so a rerun is idempotent."""
    blocks = []
    for table, builder in ((dbcfmt.SPELLVISUAL, build_spellvisual_rows),
                           (dbcfmt.CREATUREMODELDATA, build_creature_model_rows),
                           (dbcfmt.CREATUREDISPLAYINFO, build_creature_display_rows)):
        built = _signed(builder())
        built_ids = [r["ID"] for r in built]
        blocks.append(_table_block(table, {"start": min(built_ids), "end": max(built_ids)}, built, []))
        if table is dbcfmt.CREATUREDISPLAYINFO:
            blocks.append(build_creature_model_info_sql())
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
                        help="DBFilesClient to read (a writable scratch copy); default MARA_VFX_DBC_DIR, then the "
                             "checkout's var/model-visual-dbc/DBFilesClient.")
    args = parser.parse_args()
    chosen = args.dbc_dir or (Path(os.environ["MARA_VFX_DBC_DIR"]) if os.environ.get("MARA_VFX_DBC_DIR") else None)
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
