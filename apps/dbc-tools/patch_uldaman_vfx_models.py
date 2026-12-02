#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the reworked Uldaman bosses need (Uldaman build, WP V; handoff
.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.10 and appendix C, picks VISUALS-REPORT.md "Part 2: new
rows"). Same shape as patch_gnomeregan_vfx_models.py (whose row helpers and asset extraction it shares).

ID blocks (ids.yaml reservation `uldaman`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName: 90800-90849. Used: SpellVisual 90800-90813; Kit 90800-90804,
  90810, 90812, 90813, 90820-90827 (the four Wild Bolt copies' precast and cast kits) and 90828 (the Boulder's cast
  kit); EffectName 90810 and 90813.
- CreatureModelData / CreatureDisplayInfo: 90870-90899. Built (a model row and a display row each): 90870-90873 the
  Holy / Arcane / Earth / Sand discs, 90874 the fire disc, 90875 the Dark Iron keg, 90876 the broken keg, 90877 the
  Conduit, 90878-90881 the four Troll totem clones (s7 #28 A; WP V-2 built the last seven).
- SoundEntries (90161-90165) and GameObjectDisplayInfo (90080-90084): none minted.

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- SV 90800 / 90801 / 90802 Revelosh's Shaft glows (Blue / Gold / Red): a StateKit on the right hand with the stock
  Magic_PreCast_Hand (SVEN 272), Holy_Precast_High_Hand (SVEN 131) and Fire_Precast_Hand (SVEN 287) models. Also the
  Wild Spark bodies on a stalker. Fallback the Glowy SV 6589 / 6591 / 6539.
- SV 90803 / 90804 the Holy / Arcane Infusion body glow: the Holy / Magic hand effects on both hands plus a body tint
  (CharProc 1, 0xFFD100 / 0xB060FF, the mechanism of the Glowy rows). Fallback the shipped ring pair 90614 / 90657.
- SV 90805-90808 Revelosh's four Wild Bolt kits: copies of stock SV 271 / 67 / 13 / 173 whose precast and cast kits
  carry the AnimID 32 the Troglodyte has instead of the 51 to 54 it lacks. Fallback the stock ids (no cast pose).
- SV 90809 Boulder with a pose: a copy of stock SV 10996 whose cast kit (a copy of kit 172) swaps the throw AnimID 107
  for 53 (GolemStone has 53, not 107). Fallback SV 10996.
- SV 90810 Choking Smoke: StateKit, BaseEffect = SVEN 90810 (the stock StratholmeFireSmokeEmberM model at scale 1.0).
  Fallback SV 2718.
- SV 90811 Core of a Keeper: a missile-only copy of stock SV 67 (no precast or cast kit). Fallback SV 67.
- SV 90812 Jade Spines: StateKit with a jade body tint (0x28C878) and nothing else.
- SV 90813 Dust Devil: StateKit, BaseEffect = SVEN 90813 (the stock Cyclone_State model at scale 0.45). Fallback
  SV 1803.
- CMD + CDI 90870 to 90873: the Ascension Holy / Arcane / Earth / Sand projected discs (9.6 yd quads, two textures each,
  all in patch-N), creature scale = radius / 4.8.
- CMD + CDI 90877 the Keeper's Conduit: the stock Ulduar UL_TitanEnergy_02 doodad model (the settings of stock model
  row 3345), model info 0.9 / 1.5 (it is attackable). Nothing ships.
- CMD + CDI 90874 the fire disc: Ascension `target_fire_state_projected` (9.6 yd quad; textures
  `target_spark_state_centeronly_0_2958822` and `targetarea_everybase_hot`), creature scale = radius / 4.8, model
  info 0.5 / 0.5. Optional (the fallback is the shipped lava SV 90610 / 90651).
- CMD + CDI 90875 / 90876 the Dark Iron keg (`DarkIronKegWStand01.mdx`, creature scale 0.5 to 0.6) and the broken keg
  (`DarkIronKegBroken01.mdx`, scale 0.4): stock client models (common-2.MPQ), CMDs copied from stock row 3345, model
  info 0.6 / 1.0 and 0.6 / 0.6. Nothing ships.
- CMD + CDI 90878-90881 the four Troll totem clones (Stoneskin = Earth 3243, Windfury = Air 3242, Healing = Water
  3245, Magma = Fire 3244): each CMD is a copy of the stock model row (same model, Flags 3) with its own collision
  box (width 0.7, height 1.5) so the clone is hittable where the stock rows (0 / 0) are not, each CDI a copy of the
  stock display (30761 / 30760 / 30763 / 30762), model info 0.7 / 1.5. Nothing ships.

SpellVisual, CreatureModelData and CreatureDisplayInfo are server-loaded, so `--sql-out PATH` emits their overlay
(SpellVisualKit and SpellVisualEffectName are client-only) plus the creature_model_info rows, each after its display
row (rule: every new display ships its model info in the same SQL): the discs 0.5 / 0.5 (flat, so melee targeting does
not see them), the Conduit 0.9 / 1.5, the keg 0.6 / 1.0, the broken keg 0.6 / 0.6 and the totem clones 0.7 / 1.5. No
stock display's size is edited.

Assets (gitignored working copies; `--extract` pulls them from the read-only Ascension backup into
var/model-visual-dbc/SPELLS/, where build_patch_m.py packs them into patch-M): 5 models, their 5 skins and 5 new
textures from patch-N (targetarea_arcanea, targetarea_everybase and targetarea_everybase_hot are already in the working
copy and kept). If an
Ascension file is missing in the backup, --extract stops with its name; every row has a stock or shipped fallback and
the boss files wire it with one constant (`*_FALLBACK` / `*_ALT` in _visuals.py).

Usage:
    cd apps/dbc-tools
    python3 patch_uldaman_vfx_models.py --extract     # once: pull the Ascension assets
    python3 patch_uldaman_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_uldaman_vfx_models.py --sql-out ../../data/sql/updates/pending_db_world/rev_<ts>.sql
then build_patch_m.py (patch-M.mpq carries the DBCs and SPELLS\\). The orchestrator runs the last two at deploy.
"""

from __future__ import annotations

import argparse
import importlib.util
import math
import tempfile
from pathlib import Path

from lib import dbcfile, dbcfmt
from lib.sql_out import _table_block
from patch_priest_vfx_models import DBC_DIR, _kit_row, _merge, _row, model_path
from patch_rogue_vfx_models import ASCENSION_DATA, NO_ATTACHMENT, SPELLS_DIR, _extract_one

# Uldaman blocks (ids.yaml `reservations: uldaman:`).
VISUAL_BLOCK = {"start": 90800, "end": 90849}
DISPLAY_BLOCK = {"start": 90870, "end": 90899}

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_SHAFT_GLOW_BLUE = 90800
SV_SHAFT_GLOW_GOLD = 90801
SV_SHAFT_GLOW_RED = 90802
SV_INFUSION_GLOW_HOLY = 90803
SV_INFUSION_GLOW_ARCANE = 90804
SV_WILD_BOLT_ARCANE = 90805
SV_WILD_BOLT_FIRE = 90806
SV_WILD_BOLT_FROST = 90807
SV_WILD_BOLT_NATURE = 90808
SV_BOULDER_POSE = 90809
SV_CHOKING_SMOKE = 90810
SV_KEEPER_CORE = 90811
SV_JADE_SPINES = 90812
SV_DUST_DEVIL = 90813

# --- SpellVisualKit ids: the SpellVisual numbers where a state kit is new, then the copied precast / cast kits ---
KIT_SHAFT_GLOW_BLUE = 90800
KIT_SHAFT_GLOW_GOLD = 90801
KIT_SHAFT_GLOW_RED = 90802
KIT_INFUSION_GLOW_HOLY = 90803
KIT_INFUSION_GLOW_ARCANE = 90804
KIT_CHOKING_SMOKE = 90810
KIT_JADE_SPINES = 90812
KIT_DUST_DEVIL = 90813
KIT_BOULDER_CAST = 90828
# Wild Bolt: (new SpellVisual, stock SpellVisual, new precast kit, new cast kit)
WILD_BOLTS = (
    (SV_WILD_BOLT_ARCANE, 271, 90820, 90821),
    (SV_WILD_BOLT_FIRE, 67, 90822, 90823),
    (SV_WILD_BOLT_FROST, 13, 90824, 90825),
    (SV_WILD_BOLT_NATURE, 173, 90826, 90827),
)

# --- SpellVisualEffectName ids ---
EFFECT_CHOKING_SMOKE = 90810
EFFECT_DUST_DEVIL = 90813

# --- CreatureModelData / CreatureDisplayInfo ids ---
CDI_HOLY_DISC = 90870
CDI_ARCANE_DISC = 90871
CDI_EARTH_DISC = 90872
CDI_SAND_DISC = 90873
CDI_FIRE_DISC = 90874
CDI_KEG = 90875
CDI_KEG_BROKEN = 90876
CDI_CONDUIT = 90877
CDI_TOTEM_STONESKIN = 90878
CDI_TOTEM_WINDFURY = 90879
CDI_TOTEM_HEALING = 90880
CDI_TOTEM_MAGMA = 90881
CMD_HOLY_DISC = 90870
CMD_ARCANE_DISC = 90871
CMD_EARTH_DISC = 90872
CMD_SAND_DISC = 90873
CMD_FIRE_DISC = 90874
CMD_KEG = 90875
CMD_KEG_BROKEN = 90876
CMD_CONDUIT = 90877
CMD_TOTEM_STONESKIN = 90878
CMD_TOTEM_WINDFURY = 90879
CMD_TOTEM_HEALING = 90880
CMD_TOTEM_MAGMA = 90881

# --- Tints and scales (first guesses; tune in game, one number each) ---
HOLY_TINT = 0xFFD100                   # CharProc 1 body tint (RGB as the Glowy rows store it: 0xFF0000 is red)
ARCANE_TINT = 0xB060FF
JADE_TINT = 0x28C878
TINT_DURATION_MS = 10000000.0          # CharParamOne / Two of every stock Glowy tint kit
DUST_DEVIL_SCALE = 0.45                # Cyclone_State (stock SVEN 355 is scale 1.0): about 2.3 x 1.9 x 3.1 yd
CHOKING_SMOKE_SCALE = 1.0              # StratholmeFireSmokeEmberM (stock SVEN 3904 is scale 1.0)
CAST_ANIM_RANGE = range(51, 55)        # the spell cast anims the Wild Bolt kits use (the Troglodyte has none of them)
TROGG_CAST_ANIM = 32                   # the Troglodyte's own spell anim
BOULDER_ANIM_OLD = 107                 # absent on GolemStone
BOULDER_ANIM_NEW = 53                  # GolemStone's cast anim

# Rows this script reuses by id (--dry-run verifies them in the working copy).
STOCK_EFFECTS = {                      # SVEN id -> lowercase FileName
    272: "spells\\magic_precast_hand.mdx",
    131: "spells\\holy_precast_high_hand.mdx",
    287: "spells\\fire_precast_hand.mdx",
}
SMOKE_MODEL = "World\\Lordaeron\\Stratholme\\PassiveDoodads\\FX\\StratholmeFireSmokeEmberM.mdx"
CYCLONE_MODEL = "Spells\\Cyclone_State.mdx"
BOULDER_SOURCE_SV = 10996
BOULDER_SOURCE_CAST_KIT = 172          # AnimID 107
CORE_SOURCE_SV = 67
CONDUIT_MODEL = "World\\Expansion02\\Doodads\\Ulduar\\UL_TitanEnergy_02.mdx"
CONDUIT_TEMPLATE_CMD = 3345            # stock Ulduar doodad model row (UL_TeleportationPad) whose settings it copies
KEG_MODEL = "World\\Generic\\DarkIronDwarf\\Passive Doodads\\Kegs\\DarkIronKegWStand01.mdx"
KEG_BROKEN_MODEL = "World\\Generic\\DarkIronDwarf\\Passive Doodads\\Kegs\\DarkIronKegBroken01.mdx"
# Troll totem clones: (new CDI, new CMD, stock CDI it copies). The stock model rows (3242-3245, Flags 3) carry a 0 / 0
# collision box, so each clone gets its own model row with the box below (the model info alone sets the server side).
TOTEM_CLONES = (
    (CDI_TOTEM_STONESKIN, CMD_TOTEM_STONESKIN, 30761),     # Earth
    (CDI_TOTEM_WINDFURY, CMD_TOTEM_WINDFURY, 30760),       # Air
    (CDI_TOTEM_HEALING, CMD_TOTEM_HEALING, 30763),         # Water
    (CDI_TOTEM_MAGMA, CMD_TOTEM_MAGMA, 30762),             # Fire
)
TOTEM_COLLISION_WIDTH = 0.7
TOTEM_COLLISION_HEIGHT = 1.5

# --- Assets: (archive, path in the archive) ---
MODEL_HOLY_DISC = "target_holy_state_projected"
MODEL_ARCANE_DISC = "target_arcane_state_projected"
MODEL_EARTH_DISC = "target_earth_state_projected"
MODEL_SAND_DISC = "target_sand_state_projected"
MODEL_FIRE_DISC = "target_fire_state_projected"
MODELS = (MODEL_HOLY_DISC, MODEL_ARCANE_DISC, MODEL_EARTH_DISC, MODEL_SAND_DISC, MODEL_FIRE_DISC)
# The models' hard-coded texture names, in texture order (read from the Ascension M2s; pinned by the test).
MODEL_TEXTURES = {
    MODEL_HOLY_DISC: ("targetarea_holya", "targetarea_everybase"),
    MODEL_ARCANE_DISC: ("targetarea_arcanea", "targetarea_everybase"),
    MODEL_EARTH_DISC: ("target_earth_state_4204764", "targetarea_everybase"),
    MODEL_SAND_DISC: ("targetarea_sanda", "targetarea_everybase"),
    MODEL_FIRE_DISC: ("target_spark_state_centeronly_0_2958822", "targetarea_everybase_hot"),
}
TEXTURES = tuple(dict.fromkeys(name for names in MODEL_TEXTURES.values() for name in names))
SPELLS_ASSETS = [
    *[("patch-N", f"SPELLS/{model}.m2") for model in MODELS],
    *[("patch-N", f"SPELLS/{model}00.skin") for model in MODELS],
    *[("patch-N", f"SPELLS/{name}.blp") for name in TEXTURES],
]

# creature_model_info (server only), (DisplayID, BoundingRadius, CombatReach, Gender, DisplayID_Other_Gender).
# The flat discs use radius and reach 0.5 (melee targeting must not see them; gender 2, none, like every object-like
# display); the Conduit is attackable (12,000 health heroic): 0.9 / 1.5.
FLAT_MODEL_INFO = tuple((display, 0.5, 0.5) for display in (CDI_HOLY_DISC, CDI_ARCANE_DISC, CDI_EARTH_DISC,
                                                            CDI_SAND_DISC, CDI_FIRE_DISC))
CONDUIT_MODEL_INFO = ((CDI_CONDUIT, 0.9, 1.5),)
KEG_MODEL_INFO = ((CDI_KEG, 0.6, 1.0), (CDI_KEG_BROKEN, 0.6, 0.6))
TOTEM_MODEL_INFO = tuple((cdi, 0.7, 1.5) for cdi, _, _ in TOTEM_CLONES)
MODEL_INFO = (*FLAT_MODEL_INFO, *CONDUIT_MODEL_INFO, *KEG_MODEL_INFO, *TOTEM_MODEL_INFO)
DISC_MODELS = ((CMD_HOLY_DISC, MODEL_HOLY_DISC), (CMD_ARCANE_DISC, MODEL_ARCANE_DISC),
               (CMD_EARTH_DISC, MODEL_EARTH_DISC), (CMD_SAND_DISC, MODEL_SAND_DISC),
               (CMD_FIRE_DISC, MODEL_FIRE_DISC))


def _asset_paths() -> list[Path]:
    return [SPELLS_DIR / Path(p).name for _, p in SPELLS_ASSETS]


def _stock(filename: str, table: dbcfmt.DbcTable, ids: set[int]) -> dict[int, dict]:
    found = {r["ID"]: r for r in dbcfile.read_dbc(DBC_DIR / filename, table) if r["ID"] in ids}
    missing = ids - set(found)
    if missing:
        raise SystemExit(f"{filename} lacks stock id(s) {sorted(missing)} in the working copy")
    return found


def _effect_rows() -> list[tuple[int, str, str, float]]:
    """(id, name, FileName, scale) of every effect; AreaEffectSize 0 on all of them (a fixed size, not the radius)."""
    return [
        (EFFECT_CHOKING_SMOKE, "Choking Smoke State", SMOKE_MODEL, CHOKING_SMOKE_SCALE),
        (EFFECT_DUST_DEVIL, "Dust Devil State", CYCLONE_MODEL, DUST_DEVIL_SCALE),
    ]


def build_effect_name_rows() -> list[dict]:
    return [_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                 AreaEffectSize=0.0, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
            for id_, name, file_name, scale in _effect_rows()]


def _tint_kit(id_: int, color: int, **effects) -> dict:
    """A StateKit that tints the whole body (CharProc 1: the Glowy mechanism) with optional effect attachments."""
    return _kit_row(id_, CharProc_1=1, CharParamZero_1=float(color), CharParamOne_1=TINT_DURATION_MS,
                    CharParamTwo_1=TINT_DURATION_MS, **effects)


def _copy_with_anim(stock: dict, new_id: int, old_anims: range | tuple, new_anim: int) -> dict:
    if stock["AnimID"] not in old_anims:
        raise SystemExit(f"stock kit {stock['ID']} has AnimID {stock['AnimID']}, expected one of {list(old_anims)}")
    row = dict(stock)
    row["ID"] = new_id
    row["AnimID"] = new_anim
    return row


def build_kit_rows() -> list[dict]:
    """The Shaft glows, the Infusion glows, the smoke, jade and cyclone states, the eight Wild Bolt precast and cast
    kits (copies with the trogg anim) and the Boulder's cast kit (a copy with the golem anim). Sorted by id."""
    sv = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, {src for _, src, _, _ in WILD_BOLTS})
    kit_ids = {sv[src][field] for src in sv for field in ("PrecastKit", "CastKit")} | {BOULDER_SOURCE_CAST_KIT}
    stock_kits = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, kit_ids)
    rows = [
        _kit_row(KIT_SHAFT_GLOW_BLUE, RightHandEffect=272),
        _kit_row(KIT_SHAFT_GLOW_GOLD, RightHandEffect=131),
        _kit_row(KIT_SHAFT_GLOW_RED, RightHandEffect=287),
        _tint_kit(KIT_INFUSION_GLOW_HOLY, HOLY_TINT, LeftHandEffect=131, RightHandEffect=131),
        _tint_kit(KIT_INFUSION_GLOW_ARCANE, ARCANE_TINT, LeftHandEffect=272, RightHandEffect=272),
        _kit_row(KIT_CHOKING_SMOKE, BaseEffect=EFFECT_CHOKING_SMOKE),
        _tint_kit(KIT_JADE_SPINES, JADE_TINT),
        _kit_row(KIT_DUST_DEVIL, BaseEffect=EFFECT_DUST_DEVIL),
        _copy_with_anim(stock_kits[BOULDER_SOURCE_CAST_KIT], KIT_BOULDER_CAST, (BOULDER_ANIM_OLD,), BOULDER_ANIM_NEW),
    ]
    for _, src, precast, cast in WILD_BOLTS:
        rows.append(_copy_with_anim(stock_kits[sv[src]["PrecastKit"]], precast, CAST_ANIM_RANGE, TROGG_CAST_ANIM))
        rows.append(_copy_with_anim(stock_kits[sv[src]["CastKit"]], cast, CAST_ANIM_RANGE, TROGG_CAST_ANIM))
    return sorted(rows, key=lambda r: r["ID"])


def _state_visual(id_: int, kit: int) -> dict:
    row = _row(dbcfmt.SPELLVISUAL, id_, MissileAttachment=NO_ATTACHMENT)
    row["StateKit"] = kit
    return row


def build_spellvisual_rows() -> list[dict]:
    wanted = {src for _, src, _, _ in WILD_BOLTS} | {BOULDER_SOURCE_SV, CORE_SOURCE_SV}
    stock = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, wanted)
    rows = [
        _state_visual(SV_SHAFT_GLOW_BLUE, KIT_SHAFT_GLOW_BLUE),
        _state_visual(SV_SHAFT_GLOW_GOLD, KIT_SHAFT_GLOW_GOLD),
        _state_visual(SV_SHAFT_GLOW_RED, KIT_SHAFT_GLOW_RED),
        _state_visual(SV_INFUSION_GLOW_HOLY, KIT_INFUSION_GLOW_HOLY),
        _state_visual(SV_INFUSION_GLOW_ARCANE, KIT_INFUSION_GLOW_ARCANE),
        _state_visual(SV_CHOKING_SMOKE, KIT_CHOKING_SMOKE),
        _state_visual(SV_JADE_SPINES, KIT_JADE_SPINES),
        _state_visual(SV_DUST_DEVIL, KIT_DUST_DEVIL),
    ]
    for new_sv, src, precast, cast in WILD_BOLTS:
        row = dict(stock[src])
        row["ID"] = new_sv
        row["PrecastKit"] = precast
        row["CastKit"] = cast
        rows.append(row)
    boulder = dict(stock[BOULDER_SOURCE_SV])
    boulder["ID"] = SV_BOULDER_POSE
    boulder["CastKit"] = KIT_BOULDER_CAST
    rows.append(boulder)
    core = dict(stock[CORE_SOURCE_SV])
    core["ID"] = SV_KEEPER_CORE
    core["PrecastKit"] = 0
    core["CastKit"] = 0
    rows.append(core)
    return sorted(rows, key=lambda r: r["ID"])


def _flat_model_row(cmd: int, model: str) -> dict:
    return _row(dbcfmt.CREATUREMODELDATA, cmd, Flags=0, ModelName=model_path(model), ModelScale=1.0, SizeClass=1,
                BloodID=1, FootprintParticleScale=1.0, WorldEffectScale=1.0, AttachedEffectScale=1.0)


def build_creature_model_rows() -> list[dict]:
    """The five family discs (flat quads used as creature models, Flags / SizeClass / BloodID as the proven-live marker
    rows, no collision box), the Conduit and the two kegs (stock doodad models with the settings of stock model 3345)
    and the four Troll totem clones (copies of the stock totem model rows with a collision box). Sorted by id."""
    rows = [_flat_model_row(cmd, model) for cmd, model in DISC_MODELS]
    template = _stock("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, {CONDUIT_TEMPLATE_CMD})[CONDUIT_TEMPLATE_CMD]
    for cmd, model in ((CMD_CONDUIT, CONDUIT_MODEL), (CMD_KEG, KEG_MODEL), (CMD_KEG_BROKEN, KEG_BROKEN_MODEL)):
        row = dict(template)
        row["ID"] = cmd
        row["ModelName"] = model
        rows.append(row)
    stock_displays = _stock("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, {src for _, _, src in TOTEM_CLONES})
    stock_models = _stock("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA,
                          {stock_displays[src]["ModelID"] for _, _, src in TOTEM_CLONES})
    for _, cmd, src in TOTEM_CLONES:
        row = dict(stock_models[stock_displays[src]["ModelID"]])
        row["ID"] = cmd
        row["CollisionWidth"] = TOTEM_COLLISION_WIDTH
        row["CollisionHeight"] = TOTEM_COLLISION_HEIGHT
        rows.append(row)
    return sorted(rows, key=lambda r: r["ID"])


def _display_row(cdi: int, cmd: int, **fields) -> dict:
    return _row(dbcfmt.CREATUREDISPLAYINFO, cdi, ModelID=cmd, CreatureModelScale=1.0, CreatureModelAlpha=255,
                BloodLevel=1, **fields)


def build_creature_display_rows() -> list[dict]:
    """The twelve displays: model scale 1.0 (a creature scale carries the radius or the size at spawn), the totem
    clones a copy of the stock display row."""
    pairs = ((CDI_HOLY_DISC, CMD_HOLY_DISC), (CDI_ARCANE_DISC, CMD_ARCANE_DISC), (CDI_EARTH_DISC, CMD_EARTH_DISC),
             (CDI_SAND_DISC, CMD_SAND_DISC), (CDI_FIRE_DISC, CMD_FIRE_DISC), (CDI_KEG, CMD_KEG),
             (CDI_KEG_BROKEN, CMD_KEG_BROKEN), (CDI_CONDUIT, CMD_CONDUIT))
    rows = [_display_row(cdi, cmd) for cdi, cmd in pairs]
    stock = _stock("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, {src for _, _, src in TOTEM_CLONES})
    for cdi, cmd, src in TOTEM_CLONES:
        row = dict(stock[src])
        row["ID"] = cdi
        row["ModelID"] = cmd
        rows.append(row)
    return sorted(rows, key=lambda r: r["ID"])


def build_creature_model_info_sql() -> str:
    """The `creature_model_info` rows (idempotent: deletes the twelve ids first)."""
    ids = ", ".join(str(display) for display, _, _ in sorted(MODEL_INFO))
    values = ",\n".join(f"({display}, {radius}, {reach}, 2, 0)" for display, radius, reach in sorted(MODEL_INFO))
    return "\n".join([f"DELETE FROM `creature_model_info` WHERE `DisplayID` IN ({ids});",
                      "INSERT INTO `creature_model_info` (`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, "
                      f"`DisplayID_Other_Gender`) VALUES\n{values};"])


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/uldaman/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "uldaman" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("uldaman_visuals", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check_stock_ids() -> list[str]:
    """Confirms every stock or shipped id `_visuals.py` names (and the stock rows and models this script reuses)
    exists in the working copy; returns one-line notes."""
    visuals = _load_visuals()
    _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(visuals.STOCK_SPELL_VISUALS) | set(visuals.SHIPPED_SPELL_VISUALS))
    effects = _stock("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, set(STOCK_EFFECTS))
    for effect, wanted in STOCK_EFFECTS.items():
        if effects[effect]["FileName"].lower() != wanted:
            raise SystemExit(f"stock SVEN {effect} is not {wanted}")
    _stock("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO,
           set(visuals.STOCK_CREATURE_DISPLAYS) | set(visuals.SHIPPED_CREATURE_DISPLAYS))
    _stock("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO, set(visuals.STOCK_GAMEOBJECT_DISPLAYS))
    template = _stock("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, {CONDUIT_TEMPLATE_CMD})[CONDUIT_TEMPLATE_CMD]
    if "ulduar" not in template["ModelName"].lower():
        raise SystemExit(f"stock model row {CONDUIT_TEMPLATE_CMD} is not an Ulduar doodad")
    return [f"{len(set(visuals.STOCK_SPELL_VISUALS))} stock + {len(set(visuals.SHIPPED_SPELL_VISUALS))} shipped "
            f"SpellVisual ids, {len(visuals.STOCK_CREATURE_DISPLAYS)} stock + "
            f"{len(visuals.SHIPPED_CREATURE_DISPLAYS)} shipped CreatureDisplayInfo ids and "
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} GameObjectDisplayInfo ids exist (plus the stock kits, effect "
            f"models and model row {CONDUIT_TEMPLATE_CMD} the rows reuse)"]


def _same_row(a: dict, b: dict) -> bool:
    """The rows are equal, with floats compared as the DBC stores them (float32: 0.01 reads back as 0.00999...)."""
    return a.keys() == b.keys() and all(
        math.isclose(a[k], b[k], rel_tol=1e-6, abs_tol=1e-7) if isinstance(a[k], float) else a[k] == b[k] for k in a)


def check_no_collisions() -> None:
    """The ids this script mints must be free in the working copy or already equal to its own rows (a merge replaces
    rows silently, so a foreign row in a reserved block would be lost)."""
    for filename, table, builder, block in (
            ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows, VISUAL_BLOCK),
            ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows, VISUAL_BLOCK),
            ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows, VISUAL_BLOCK),
            ("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, build_creature_model_rows, DISPLAY_BLOCK),
            ("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, build_creature_display_rows, DISPLAY_BLOCK)):
        mine = {r["ID"]: r for r in builder()}
        for row in dbcfile.read_dbc(DBC_DIR / filename, table):
            if row["ID"] in mine and not _same_row(row, mine[row["ID"]]):
                raise SystemExit(f"{filename}: id {row['ID']} already holds a different row")
            if block["start"] <= row["ID"] <= block["end"] and row["ID"] not in mine:
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the uldaman block")


def _signed(rows: list[dict]) -> list[dict]:
    """The DBC holds signed columns (MissileAttachment -1, a stock display's BloodLevel -1) as unsigned; the server
    columns are signed ints, so 4294967295 would overflow."""
    return [{k: (v - (1 << 32) if isinstance(v, int) and v >= 1 << 31 else v) for k, v in r.items()} for r in rows]


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual, CreatureModelData and CreatureDisplayInfo (the other tables are client-only)
    plus the creature_model_info rows (after the display rows). Range-deletes exactly the ids this script spans, so a
    rerun is idempotent."""
    blocks = []
    for table, builder in ((dbcfmt.SPELLVISUAL, build_spellvisual_rows),
                           (dbcfmt.CREATUREMODELDATA, build_creature_model_rows),
                           (dbcfmt.CREATUREDISPLAYINFO, build_creature_display_rows)):
        built = _signed(builder())
        built_ids = [r["ID"] for r in built]
        blocks.append(_table_block(table, {"start": min(built_ids), "end": max(built_ids)}, built, []))
    blocks.append(build_creature_model_info_sql())
    return "\n\n".join(blocks) + "\n"


def _check_block(rows: list[dict], block: dict, what: str) -> None:
    for row in rows:
        if not block["start"] <= row["ID"] <= block["end"]:
            raise SystemExit(f"{what} id {row['ID']} is outside the uldaman block {block}")


# --- Extraction -------------------------------------------------------------------------------------------------------


def extract_assets() -> None:
    """Pulls the Ascension assets (read-only backup) into the working copy (files already present are kept)."""
    added = 0
    with tempfile.TemporaryDirectory() as tmp:
        workdir = Path(tmp)
        for archive, path in SPELLS_ASSETS:
            dest = SPELLS_DIR / Path(path).name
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
        raise SystemExit(f"missing assets: {missing} - run with --extract first (see docstring)")

    effect_rows = build_effect_name_rows()
    kit_rows = build_kit_rows()
    visual_rows = build_spellvisual_rows()
    model_rows = build_creature_model_rows()
    display_rows = build_creature_display_rows()
    for rows, what, block in ((effect_rows, "SpellVisualEffectName", VISUAL_BLOCK), (kit_rows, "SpellVisualKit",
                                                                                     VISUAL_BLOCK),
                              (visual_rows, "SpellVisual", VISUAL_BLOCK),
                              (model_rows, "CreatureModelData", DISPLAY_BLOCK),
                              (display_rows, "CreatureDisplayInfo", DISPLAY_BLOCK)):
        _check_block(rows, block, what)

    if args.dry_run:
        for note in check_stock_ids():
            print("stock:", note)
        check_no_collisions()
        print("no foreign row in the minted id blocks of the working copy")
        for row in effect_rows:
            print("SpellVisualEffectName:", row)
        for row in kit_rows:
            print("SpellVisualKit (non-zero fields):", {k: v for k, v in row.items() if v and v != 4294967295})
        for row in visual_rows:
            print("SpellVisual (non-zero fields):", {k: v for k, v in row.items() if v})
        for row in model_rows:
            print("CreatureModelData:", {k: v for k, v in row.items() if v})
        for row in display_rows:
            print("CreatureDisplayInfo:", {k: v for k, v in row.items() if v})
        print("assets packed by build_patch_m.py (MISSING = run --extract):")
        for path in _asset_paths():
            print(f"  {path.relative_to(DBC_DIR.parent)} ({path.stat().st_size} bytes)" if path.is_file()
                  else f"  {path.relative_to(DBC_DIR.parent)} MISSING")
        print(build_pending_sql())
        return

    check_stock_ids()
    check_no_collisions()
    added = 0
    added += _merge(DBC_DIR / "SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, effect_rows)
    added += _merge(DBC_DIR / "SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, kit_rows)
    added += _merge(DBC_DIR / "SpellVisual.dbc", dbcfmt.SPELLVISUAL, visual_rows)
    added += _merge(DBC_DIR / "CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, model_rows)
    added += _merge(DBC_DIR / "CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, display_rows)
    print(f"added {added} row(s) across the 5 working-copy DBCs (0 means everything already existed)")

    if args.sql_out:
        args.sql_out.write_text(build_pending_sql())
        print(f"wrote server-side SQL -> {args.sql_out}")


if __name__ == "__main__":
    main()
