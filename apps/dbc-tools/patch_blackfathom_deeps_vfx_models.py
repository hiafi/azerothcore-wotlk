#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the Blackfathom Deeps build needs (Blackfathom Deeps build, WP V; handoff
.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.10 with the user rulings of s7 #14 and #28
A; picks VISUALS-REPORT.md "Part 2: new rows"). Same shape as patch_razorfen_kraul_vfx_models.py and
patch_zul_farrak_vfx_models.py (whose helpers it shares). Every minted SpellVisual has a stock or shipped fallback in
source/npcs/blackfathom_deeps/_visuals.py (`*_FALLBACK`).

Boundary (RB-111): this script reads the working-copy DBCs, writes only (a) those working-copy DBCs and the assets under
var/model-visual-dbc/ (gitignored) and (b) the SQL file named by --sql-out / --sql-only. No database, no secret, no
docker, no server.

ID blocks (ids.yaml reservation `blackfathom_deeps`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName 94110-94139. Used: SpellVisual 94110-94120; Kit and EffectName
  only where a row needs one (the numbers equal the SpellVisual's). 94121-94139 stay free (ruling #28 A: the optional
  looks are not minted; the shipped fallbacks stand).
- CreatureModelData / CreatureDisplayInfo 90730-90739. Used: 90730 rod, 90731 net unit, 90732 pufferfish green (model),
  90733 pufferfish red (the same model 90732); 90734-90739 stay free. Ruling: at most 4 new looks.
- GameObjectDisplayInfo and SoundEntries: none (the Twilight Reliquary is stock GODI 6419).

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- SV 94110 Swell flood: a StateKit BaseEffect on the Ascension `8fx_generic_water_wave_state` (the Dire Maul model) at
  0.7 (the shipped SV 94001 is 1.5, about 20 x 26 yd: too big for the Baron's 16 x 14 islands).
- SV 94111 Surge: a copy of SV 13223 (Tidal Wave 62653: ice precast and cast hands, `Wave_Water` missile) without its
  ice-chest impact. SV 94112 Spat Back splash: a copy of SV 8331 (Water Spout: the `waterelemental_impact_base` instant
  area at the target) without its ice impact. SV 94113 Spat Back bubble: SV 8754's lasting water-bubble State only (the
  heroic Waterlogged mark), its hands and impact dropped.
- SV 94114 calm rock and SV 94115 orb patch: StateKit ChestEffect on `waterbubble` at 1.0 (3.9 yd sphere) and 0.8 (3.1
  yd); the stock SV 8403 is 2.0 (7.8 yd).
- SV 94116 Spout: a copy of SV 8669 (Spout 37433) whose WaterLiquidBreath is scale 1.6 (the stock x3 draws 62 yd; the
  Breath attachment is the turtle's, about 10 yd out from its center, so about 45 yd from the island center). Ghamoo-ra
  has no cast pose (VR: no anim 124), so the kit has no anim.
  The same kit is also the row's StateKit (R-1-LOOT M1, option a): Ghamoo-ra wears the look as a long DUMMY aura for
  the 16 s jet and a CastKit alone plays the 2.3 s breath once, so the State draws it for as long as the aura lasts.
- SV 94117 Geyser: an InstantAreaKit WorldEffect on the Ascension geyser impact at 0.7 (about 8 yd, a 4 yd radius).
- SV 94118 Shell: a StateKit BaseEffect on `ShellShield_State_Base` at 2.7 (Wailing Caverns' 0.6 is sized for a 4.4 yd
  turtle; this one is about 4.5 times as big), sound 3660 as the WC row.
- SV 94119 Overload: a copy of SV 10650 (Lightning Nova) whose cast kit is a copy of kit 9801 with the Lightning Nova
  ring at scale 0.5 (about 8 yd; the stock SVEN 4015 at 1.0 is about +-15.5 yd).
- SV 94120 Murk: a StateKit BaseEffect on the stock `BlackRadiationFog` at 3.0 (about 8 yd of ink-dark cloud, the black
  twin of the GreenRadiationFog at 3.0 that SV 90561 uses). Ruling #28 A names the green SV 90559 reuse; the black
  fog is the better ink read and SV 90559 stays the `SV_MURK_FALLBACK` (a one-constant swap).
- CDI 90730 + CMD 90730 the rod: the stock naga trident doodad (2.84 yd tall upright). CDI 90731 + CMD 90731 the net
  unit: the stock `Spells\\Net_State` model (a draped net 2.4 x 2.4 x 1.6 yd, the Deadmines net texture). CMD 90732 the
  Ascension pufferfish (patch-CP `creature/pufferfish/pufferfish.m2`, 8.0 x 6.6 x 5.0 yd at scale 1, so CDI scale 0.3
  for a 2.4 yd fish; anim 0 Stand and 41 SwimIdle exist) with CDI 90732 (skin `pufferfish_green`) and CDI 90733 (skin
  `pufferfish_red`); the texture is type 11 (creature skin 1, named by TextureVariation_1) and sits next to the model
  in SPELLS\\. creature_model_info rows for all four displays go in the same SQL after the display rows (RB-10: a
  zero radius makes a unit unhittable).

SpellVisual, CreatureModelData and CreatureDisplayInfo are server-loaded, so `--sql-out PATH` (or `--sql-only PATH`,
which writes the SQL without touching the working copy or needing the assets) emits their overlay (SpellVisualKit and
SpellVisualEffectName are client-only) plus the creature_model_info rows.

Assets (gitignored working copies; `--extract` pulls them from the read-only Ascension backup into
var/model-visual-dbc/SPELLS/, where build_patch_m.py packs them into patch-M): the pufferfish model, its skin and the
green and red textures (four files; patch-CP). If an Ascension file is missing in the backup, --extract stops with its
name. The two stock models need nothing. The orchestrator runs `--extract` (SPELLS/ is shared by every worktree).

Usage:
    cd apps/dbc-tools
    python3 patch_blackfathom_deeps_vfx_models.py --extract     # once: pull the pufferfish
    python3 patch_blackfathom_deeps_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_blackfathom_deeps_vfx_models.py --sql-out ../../data/sql/updates/pending_db_world/rev_<name>.sql
then build_patch_m.py (patch-M.mpq carries the DBCs and SPELLS\\). The orchestrator runs the last two at deploy.
"""

from __future__ import annotations

import argparse
import importlib.util
import os
import tempfile
from pathlib import Path

import patch_uldaman_vfx_models as _uldaman
from lib import dbcfile, dbcfmt
from lib.sql_out import _table_block
from patch_dire_maul_vfx_models import _copy_visual
from patch_priest_vfx_models import DBC_DIR, NOFIELD, _kit_row, _merge, _row, model_path
from patch_rogue_vfx_models import ASCENSION_DATA, NO_ATTACHMENT, SPELLS_DIR, _extract_one
from patch_uldaman_vfx_models import _check_block, _same_row, _signed, _state_visual, _stock

# Blackfathom Deeps blocks (ids.yaml `reservations: blackfathom_deeps:`).
VISUAL_BLOCK = {"start": 94110, "end": 94139}
DISPLAY_BLOCK = {"start": 90730, "end": 90739}

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_SWELL_FLOOD = 94110
SV_SURGE = 94111
SV_SPAT_SPLASH = 94112
SV_SPAT_BUBBLE = 94113
SV_CALM_ROCK = 94114
SV_PATCH_BUBBLE = 94115
SV_SPOUT = 94116
SV_GEYSER = 94117
SV_SHELL = 94118
SV_OVERLOAD = 94119
SV_MURK = 94120

# --- SpellVisualKit ids ---
KIT_SWELL_FLOOD = 94110
KIT_CALM_ROCK = 94114
KIT_PATCH_BUBBLE = 94115
KIT_SPOUT = 94116
KIT_GEYSER = 94117
KIT_SHELL = 94118
KIT_OVERLOAD = 94119
KIT_MURK = 94120

# --- SpellVisualEffectName ids ---
EFFECT_SWELL_FLOOD = 94110
EFFECT_CALM_ROCK = 94114
EFFECT_PATCH_BUBBLE = 94115
EFFECT_SPOUT = 94116
EFFECT_GEYSER = 94117
EFFECT_SHELL = 94118
EFFECT_OVERLOAD = 94119
EFFECT_MURK = 94120

# --- CreatureModelData / CreatureDisplayInfo ids (the two pufferfish displays share model 90732) ---
CDI_ROD = 90730
CDI_NET = 90731
CDI_PUFFER = 90732
CDI_PUFFER_RED = 90733
CMD_ROD = 90730
CMD_NET = 90731
CMD_PUFFER = 90732

# --- Scales (first guesses; tune in game, one number each) ---
SWELL_FLOOD_SCALE = 0.7                 # 8fx wave State: +-10 x +-13 yd at 1.5, so about 9 x 12 yd at 0.7
CALM_ROCK_SCALE = 1.0                   # waterbubble x2.0 is a 7.8 yd sphere: 1.0 is 3.9 yd
PATCH_BUBBLE_SCALE = 0.8                # 3.1 yd for the 3 yd orb patch
SPOUT_SCALE = 1.6                       # WaterLiquidBreath: about 22 yd reach at 1.0 (VR: 62 yd at 3.0), 35 at 1.6
GEYSER_SCALE = 0.7                      # the shipped 0.45 is about 5 yd across: 0.7 is about 8 yd (a 4 yd radius)
SHELL_SCALE = 2.7                       # ShellShield State: 0.6 for a 4.4 yd turtle, about 4.5 times that
OVERLOAD_SCALE = 0.5                    # lightning_ring_nova +-15.5 yd at 1.0, so about 8 yd at 0.5
MURK_SCALE = 3.0                        # BlackRadiationFog: about 8 yd (SV 90561's GreenRadiationFog is also 3.0)
PUFFER_MODEL_SCALE = 0.3                # the pufferfish is 8.0 x 6.6 x 5.0 yd at 1.0: 2.4 x 2.0 x 1.5 yd
ROD_COLLISION_WIDTH = 0.4               # the rod is a prop: a thin, tall cylinder (the trident is 2.84 yd tall)
ROD_COLLISION_HEIGHT = 2.84

# --- Models and textures ---
MODEL_WAVE = "8fx_generic_water_wave_state"          # Dire Maul's, already in patch-M
MODEL_GEYSER = "8fx_generic_water_geyser_impact"     # Dire Maul's, already in patch-M
MODEL_PUFFER = "pufferfish"                          # Ascension patch-CP creature/pufferfish/
MODEL_ROD = "World\\Generic\\Passivedoodads\\Weapons\\naga_trident.mdx"   # stock
MODEL_NET = "Spells\\Net_State.mdx"                                         # stock
PUFFER_SKIN_GREEN = "pufferfish_green"
PUFFER_SKIN_RED = "pufferfish_red"
# (archive, path in the archive, working-copy name under SPELLS/): all from patch-CP.
SPELLS_ASSETS = (
    ("patch-CP", "creature/pufferfish/pufferfish.m2", "pufferfish.m2"),
    ("patch-CP", "creature/pufferfish/pufferfish00.skin", "pufferfish00.skin"),
    ("patch-CP", "creature/pufferfish/pufferfish_green.blp", "pufferfish_green.blp"),
    ("patch-CP", "creature/pufferfish/pufferfish_red.blp", "pufferfish_red.blp"),
)

# --- Stock rows this script copies or reuses by id (--dry-run verifies them in the working copy) ---
STOCK_SV_SURGE = 13223                  # Tidal Wave 62653: Precast 194, Cast 208, Impact 214, missile EN 3541
STOCK_SV_SPLASH = 8331                  # Water Spout 35499: Impact 214, InstantArea 9281 (waterelemental_impact_base)
STOCK_SV_BUBBLE = 8754                  # Watery Grave 37850: State 7454 (WaterBubble on the chest)
STOCK_SV_SPOUT = 8669                   # Spout 37433: Cast 7451 (WaterLiquidBreath x3), Impact 68
STOCK_SV_NOVA = 10650                   # Lightning Nova: Precast 7714, Cast 9801 (lightning_ring_nova)
STOCK_KIT_SPOUT = 7451
STOCK_KIT_NOVA = 9801
STOCK_BUBBLE_STATE_KIT = 7454
SHELL_SOUND = 3660                      # the sound of the shipped WC shell kit (SV 94050)
STOCK_EFFECTS = {                       # SVEN id -> lowercase FileName
    3392: "spells\\waterliquidbreath.mdx",
    4015: "spells\\lightning_ring_nova.mdx",
    3275: "spells\\waterbubble.mdx",
    3174: "spells\\blackradiationfog.mdx",
    3471: "spells\\shellshield_state_base.mdx",
}
STOCK_SOURCE_VISUALS = (STOCK_SV_SURGE, STOCK_SV_SPLASH, STOCK_SV_BUBBLE, STOCK_SV_SPOUT, STOCK_SV_NOVA)
STOCK_SOURCE_KITS = (STOCK_KIT_SPOUT, STOCK_KIT_NOVA, STOCK_BUBBLE_STATE_KIT)

# creature_model_info (server only), (DisplayID, BoundingRadius, CombatReach, Gender, DisplayID_Other_Gender): the
# values at object scale 1 (the core multiplies by the object scale; the CDI's own CreatureModelScale is already in).
# Gender 2 (none) as every object-like display. The pufferfish: half-width 3.3 x 0.3 is 1.0 yd, so radius 0.9.
NEW_MODEL_INFO = (
    (CDI_ROD, 0.3, 1.0, 2, 0),
    (CDI_NET, 1.0, 1.5, 2, 0),
    (CDI_PUFFER, 0.9, 1.5, 2, 0),
    (CDI_PUFFER_RED, 0.9, 1.5, 2, 0),
)


def use_dbc_dir(path: Path) -> None:
    """Points this script and the shared helpers at another DBFilesClient (a writable scratch copy)."""
    global DBC_DIR
    DBC_DIR = Path(path)
    _uldaman.DBC_DIR = DBC_DIR


# --- Rows -------------------------------------------------------------------------------------------------------------


def _effect_rows() -> list[tuple[int, str, str, float, float]]:
    """(id, name, FileName, scale, AreaEffectSize). The Ascension fx models and the bubbles are a fixed size (0.0);
    the stock breath, nova and shell keep the stock rows' 1.0."""
    return [
        (EFFECT_SWELL_FLOOD, "Swell Flood", model_path(MODEL_WAVE), SWELL_FLOOD_SCALE, 0.0),
        (EFFECT_CALM_ROCK, "Calm Rock Bubble", "spells\\waterbubble.mdx", CALM_ROCK_SCALE, 0.0),
        (EFFECT_PATCH_BUBBLE, "Orb Patch Bubble", "spells\\waterbubble.mdx", PATCH_BUBBLE_SCALE, 0.0),
        (EFFECT_SPOUT, "Ghamoo-ra Spout", "spells\\WaterLiquidBreath.mdx", SPOUT_SCALE, 1.0),
        (EFFECT_GEYSER, "Ghamoo-ra Geyser", model_path(MODEL_GEYSER), GEYSER_SCALE, 0.0),
        (EFFECT_SHELL, "Ghamoo-ra Shell", "Spells\\ShellShield_State_Base.mdx", SHELL_SCALE, 1.0),
        (EFFECT_OVERLOAD, "Overload Nova", "spells\\lightning_ring_nova.mdx", OVERLOAD_SCALE, 1.0),
        (EFFECT_MURK, "Murk", "Spells\\BlackRadiationFog.mdx", MURK_SCALE, 0.0),
    ]


def build_effect_name_rows() -> list[dict]:
    return sorted((_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                        AreaEffectSize=area, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
                   for id_, name, file_name, scale, area in _effect_rows()), key=lambda r: r["ID"])


def build_kit_rows() -> list[dict]:
    """The new kits, sorted by id: the flood, the two bubbles, the spout (kit 7451 with the scaled breath), the geyser,
    the shell, the overload (kit 9801 with the scaled ring) and the murk."""
    stock = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, set(STOCK_SOURCE_KITS))
    spout = dict(stock[STOCK_KIT_SPOUT])
    spout.update(ID=KIT_SPOUT, BreathEffect=EFFECT_SPOUT)
    nova = dict(stock[STOCK_KIT_NOVA])
    nova.update(ID=KIT_OVERLOAD, ChestEffect=EFFECT_OVERLOAD)
    rows = [
        _kit_row(KIT_SWELL_FLOOD, BaseEffect=EFFECT_SWELL_FLOOD),
        _kit_row(KIT_CALM_ROCK, ChestEffect=EFFECT_CALM_ROCK),
        _kit_row(KIT_PATCH_BUBBLE, ChestEffect=EFFECT_PATCH_BUBBLE),
        spout,
        _kit_row(KIT_GEYSER, WorldEffect=EFFECT_GEYSER),
        _kit_row(KIT_SHELL, BaseEffect=EFFECT_SHELL, SoundID=SHELL_SOUND),
        nova,
        _kit_row(KIT_MURK, BaseEffect=EFFECT_MURK),
    ]
    return sorted(rows, key=lambda r: r["ID"])


def build_spellvisual_rows() -> list[dict]:
    stock = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(STOCK_SOURCE_VISUALS))
    bubble = _copy_visual(stock[STOCK_SV_BUBBLE], SV_SPAT_BUBBLE, PrecastKit=0, CastKit=0, ImpactKit=0)
    geyser = _row(dbcfmt.SPELLVISUAL, SV_GEYSER, InstantAreaKit=KIT_GEYSER, MissileAttachment=NO_ATTACHMENT)
    rows = [
        _state_visual(SV_SWELL_FLOOD, KIT_SWELL_FLOOD),
        _copy_visual(stock[STOCK_SV_SURGE], SV_SURGE, ImpactKit=0),
        _copy_visual(stock[STOCK_SV_SPLASH], SV_SPAT_SPLASH, ImpactKit=0),
        bubble,
        _state_visual(SV_CALM_ROCK, KIT_CALM_ROCK),
        _state_visual(SV_PATCH_BUBBLE, KIT_PATCH_BUBBLE),
        _copy_visual(stock[STOCK_SV_SPOUT], SV_SPOUT, CastKit=KIT_SPOUT, StateKit=KIT_SPOUT),
        geyser,
        _state_visual(SV_SHELL, KIT_SHELL),
        _copy_visual(stock[STOCK_SV_NOVA], SV_OVERLOAD, CastKit=KIT_OVERLOAD),
        _state_visual(SV_MURK, KIT_MURK),
    ]
    return sorted(rows, key=lambda r: r["ID"])


def build_creature_model_rows() -> list[dict]:
    """CreatureModelData: the rod (a stock doodad with a thin collision box), the net (a stock spell model, no
    collision) and the pufferfish. Flags / SizeClass / BloodID as the proven-live marker and keg rows."""
    def model(id_: int, name: str, **fields) -> dict:
        return _row(dbcfmt.CREATUREMODELDATA, id_, Flags=0, ModelName=name, ModelScale=1.0, SizeClass=1, BloodID=1,
                    FootprintParticleScale=1.0, WorldEffectScale=1.0, AttachedEffectScale=1.0, **fields)

    return [
        model(CMD_ROD, MODEL_ROD, CollisionWidth=ROD_COLLISION_WIDTH, CollisionHeight=ROD_COLLISION_HEIGHT),
        model(CMD_NET, MODEL_NET),
        model(CMD_PUFFER, model_path(MODEL_PUFFER)),
    ]


def build_creature_display_rows() -> list[dict]:
    """The four displays (CreatureModelScale 1.0 except the pufferfish at 0.3; the object scale on the creature is the
    designer's number, `_visuals.py` ROD_SCALE and the like)."""
    def display(id_: int, cmd: int, scale: float = 1.0, **fields) -> dict:
        return _row(dbcfmt.CREATUREDISPLAYINFO, id_, ModelID=cmd, CreatureModelScale=scale, CreatureModelAlpha=255,
                    BloodLevel=1, **fields)

    return [
        display(CDI_ROD, CMD_ROD),
        display(CDI_NET, CMD_NET),
        display(CDI_PUFFER, CMD_PUFFER, PUFFER_MODEL_SCALE, TextureVariation_1=PUFFER_SKIN_GREEN),
        display(CDI_PUFFER_RED, CMD_PUFFER, PUFFER_MODEL_SCALE, TextureVariation_1=PUFFER_SKIN_RED),
    ]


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
    """source/npcs/blackfathom_deeps/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "blackfathom_deeps" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("blackfathom_deeps_visuals", path)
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
    _stock("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO,
           set(visuals.STOCK_GAMEOBJECT_DISPLAYS) | set(visuals.SHIPPED_GAMEOBJECT_DISPLAYS))
    return [f"{len(set(visuals.STOCK_SPELL_VISUALS))} stock + {len(set(visuals.SHIPPED_SPELL_VISUALS))} shipped "
            f"SpellVisual ids, {len(visuals.STOCK_CREATURE_DISPLAYS)} stock + "
            f"{len(visuals.SHIPPED_CREATURE_DISPLAYS)} shipped CreatureDisplayInfo ids and "
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} stock + {len(visuals.SHIPPED_GAMEOBJECT_DISPLAYS)} shipped "
            f"GameObjectDisplayInfo ids exist (plus the stock source rows, kits and effects the rows copy)"]


_BUILDERS = (
    ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows, VISUAL_BLOCK),
    ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows, VISUAL_BLOCK),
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
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the blackfathom_deeps block")


def _asset_paths() -> list[Path]:
    return [SPELLS_DIR / name for _, _, name in SPELLS_ASSETS]


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual, CreatureModelData and CreatureDisplayInfo (the kit and effect tables are
    client-only) plus the creature_model_info rows after the display rows (RB skill rule 5). Range-deletes exactly the
    ids this script spans, so a rerun is idempotent."""
    blocks = []
    for table, builder in ((dbcfmt.SPELLVISUAL, build_spellvisual_rows),
                           (dbcfmt.CREATUREMODELDATA, build_creature_model_rows),
                           (dbcfmt.CREATUREDISPLAYINFO, build_creature_display_rows)):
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
        for archive, path, name in SPELLS_ASSETS:
            dest = SPELLS_DIR / name
            if not dest.is_file():
                _extract_one(archive, path, dest, workdir)
                added += 1
    print(f"extracted {added} asset(s) into {SPELLS_DIR} (0 means everything was already there); "
          f"Ascension source {ASCENSION_DATA}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sql-out", type=Path, default=None,
                        help="Write the matching server-side SQL migration to this path (see module docstring).")
    parser.add_argument("--sql-only", type=Path, default=None,
                        help="Write only the SQL migration to this path: no working-copy merge, no asset check.")
    parser.add_argument("--dry-run", action="store_true",
                        help="Print the rows, the stock-id and asset checks and the SQL; write nothing.")
    parser.add_argument("--extract", action="store_true",
                        help="Pull the missing assets from the Ascension backup into the working copy, then stop.")
    parser.add_argument("--dbc-dir", type=Path, default=None,
                        help="DBFilesClient to read (a writable scratch copy); default BFD_VFX_DBC_DIR, then the "
                             "checkout's var/model-visual-dbc/DBFilesClient.")
    args = parser.parse_args()
    chosen = args.dbc_dir or (Path(os.environ["BFD_VFX_DBC_DIR"]) if os.environ.get("BFD_VFX_DBC_DIR") else None)
    if chosen:
        use_dbc_dir(chosen)

    if args.extract:
        extract_assets()
        return

    built = [(what, builder(), block) for what, _table, builder, block in _BUILDERS]
    for what, rows, block in built:
        _check_block(rows, block, what)

    if args.sql_only:
        check_stock_ids()
        args.sql_only.write_text(build_pending_sql())
        print(f"wrote server-side SQL -> {args.sql_only}")
        return

    missing = [str(p) for p in _asset_paths() if not p.is_file()]
    if missing and not args.dry_run:
        raise SystemExit(f"missing assets ({len(missing)}): {missing} - run with --extract first")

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
            print(f"  {path.name} ({path.stat().st_size} bytes)" if path.is_file() else f"  {path.name} MISSING")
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
