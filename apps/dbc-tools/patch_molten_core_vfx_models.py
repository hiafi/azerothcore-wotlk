#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the Molten Core raid build needs (Molten Core build, WP V; handoff
.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.3 and s3.10, picks VISUALS-REPORT.md Part 1 and Part 2,
rulings s7.7 row s and s10). Same shape as the earlier dungeon vfx patch scripts (whose
helpers it shares). Every look has a stock or shipped fallback named in source/npcs/molten_core/_visuals.py (`*_ALT`).

Boundary (RB-111): this script reads the working-copy DBCs and the read-only Ascension backup, writes only (a) those
working-copy DBCs, the SPELLS/ and EXTRA/ asset folders next to them (all gitignored, var/model-visual-dbc/) and (b) the
SQL file named by --sql-out / --sql-only. No database, no secret, no docker, no server, no client folder, no patch-M
build and no manifest (the orchestrator runs build_patch_m.py and the manifest refresh at deploy). With --dbc-dir it
works on a scratch tree (scratch/DBFilesClient, scratch/SPELLS, scratch/EXTRA) and touches nothing else; SPELLS and
EXTRA of the checkout are symlinks into the shared checkout and are never written through unless the script is run there
on purpose.

ID blocks (ids.yaml reservation `molten_core`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName / SpellVisualKitModelAttach 94260-94299, one number space. Used:
  SpellVisual and Kit 94260-94272; EffectName 94260-94273; ModelAttach 94272. 94274-94299 stay free.
- CreatureModelData / CreatureDisplayInfo 90500-90519. Used: 90500 (the buried Sulfuras) and 90501-90505 (the five Spell
  Portal displays; see below). 90506-90519 stay free.
- GameObjectDisplayInfo 90002-90009. Used: 90002 (the buried Sulfuras, the mined model) and 90003 (the stock fallback).
- SoundEntries 90191-90199: not used (ruling s7.7 row r: raid emotes and the one Ragnaros yell are text only; the eight
  Sulfuras impact oggs of patch-O would need WAV conversion and rows, and no design text asks for them).

DEVIATION FROM THE HANDOFF (s3.10 and VISUALS-REPORT): the portal ids "blue 3595, gold 3593, red 3591, green 3594,
purple 3592" are SpellVisualEffectName ids (stock "Portal: Large Frost (2.00)" and the like), not creature displays.
Read as CreatureDisplayInfo ids 3591-3599 they are Human and Dwarf models (and their creature_model_info rows are Human
and Dwarf radii), so a creature wearing them would be a dwarf. Stock has no creature display for the blue, gold or red
large portal (only 22742 Purple x3 and 28287 Green x1 exist), so this script mints one display per color: 90501 blue,
90502 gold, 90503 red, 90504 green, 90505 purple, each with its own CreatureModelData row on the stock model
`Creature_SpellPortalLarge_<Color>` (all five are in the 3.3.5a client: common-2.MPQ). The five are what the Shazzrah
heroic re-deal swaps between with `SetDisplayId`, and what Mazj's brand puts under two players.

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- 94260 / 94261 Cracked on Garr (normal / heroic stacks): the shipped Ascension `groundcrack_fire_state` quad (29.4 yd
  across at scale 1) at 0.15 and 0.25 as a STATE on his base.
- 94262-94265 Portal Blue / Gold / Green / Purple State (the portal on a stalker or a game object spell): the stock
  `Creature_SpellPortalLarge_*` (about 10 yd tall at scale 1) at 0.35. Red is the shipped SV 90658.
- 94266 / 94267 Lava floor tile, 17 yd and 12 yd radius (Geddon's Lava Wave): the shipped `magmazone` quad (2.9 yd of
  radius per scale, the Blackrock Spire rungs) at 5.862 and 4.138, a STATE on a stalker.
- 94268-94270 Wall of fire rungs for Ragnaros's Engulfing Flames: the stock `FlameCircleEffect` (2.333 yd of radius per
  scale, the Blackrock Spire ring) at the three band rims of ruling #18 A, 30 / 48 / 60 yd (scales 12.857 / 20.571 /
  25.714), a STATE on a stalker standing on his center. A ring that large is the unverified part (flame size scales with
  the model).
- 94271 Meteor trail: the stock Stratholme embers at 1.5 as a BASE STATE on the rolling meteor.
- 94272 Buried hammer glow: the Ascension ground crack at 0.3 as the kit's BASE effect plus the embers as a model attach
  on the base attachment (the pattern of the earlier fog-cloud attach).
- CDI / CMD 90500 Buried Sulfuras as a creature (the same model as the game object), CDI / CMD 90501-90505 the portals.
- CDI / CMD 90506 the burning standard (Koro's brand, Sulfuron's standard): the stock skull-and-feather spear doodad
  `World\\Generic\\PassiveDoodads\\Weapons\\skullspear01` (the model of GameObjectDisplayInfo 2067; common-2.MPQ, so
  nothing to ship). It stands by itself: Z is its long axis (3.05 yd, base at 0), one bone, one Stand animation, three
  type-0 textures (no item or skin texture to resolve). The display's own scale is 1.64 (5.0 yd tall) so the
  creature's scale stays 1.0. The model row is the stock doodad template 3345 (as the Uldaman conduit and kegs) with
  the model's vertex bounds as GeoBox and CollisionWidth 0.6 / CollisionHeight 3.05. Runner-up: ORCSPEAR03 (GODI 8490).
- GODI 90002 Buried Sulfuras on `SPELLS\\mace_2h_sulfuras_d_01.M2`; GODI 90003 the stock `hammer_2h_standard_e_01` item
  model (the fallback, a stock path with no asset, like the stock rows 9022 and 9229).

creature_model_info (server only), in the same SQL right after the display rows (RB-10: a display without its row never
spawns, and a 0 radius is unhittable): INSERT rows for 90500 (0.5 / 1.0) and 90501-90505 (3.0 / 5.0, at object scale 1),
INSERT for 29538 (Shadow Weaver, no row today: 2.0 / 3.0), and plain UPDATEs of radius and reach for the two stock
displays whose rows are 0 / 0 and that no live creature wears: 12391 (Flame Caster, 2.5 / 3.75) and 22814 (the meteor,
1.5 / 2.0), and an INSERT for 90506 (the standard, 0.5 / 1.5 including its display scale). The salamander rows
follow the stock ratio (radius = display scale, reach = 1.5 x scale). 24931 (the harpoon spear display) keeps its
stock 0 / 0: stock creature 27924 wears it and the built content never wears it. The world table stores the model
row's GeoBox and other 'x' columns as FLOAT, while a row copied from a stock row holds their bit patterns, so the SQL
turns those back into floats (`_float_columns`).

THE MARKERS PATCH LEAVES THESE ROWS ALONE (patch_bossmechanics_markers.py). It clears its old slice 90500-90699 only for
rows that are its own by name: a CreatureModelData row whose model starts with `SPELLS\\bm_`, a CreatureDisplayInfo row
whose TextureVariation_1 starts with `bm_` (working copy: `_owned`; SQL: the two LIKE guards of `build_pending_sql`). No
row here is named `bm_*` (models are `mace_2h_sulfuras_d_01` and the stock `Creature_SpellPortalLarge_*`, textures are
empty), so neither order of the two patches touches the other; lib/test_mcore_visuals.py runs the markers merge on a
scratch copy before and after this script's merge and evaluates the markers' SQL guards against every row.

Assets (gitignored working copies; `--extract` pulls them from the read-only Ascension backup, patch-TW):
- `ITEM/OBJECTCOMPONENTS/WEAPON/mace_2h_sulfuras_d_01.m2` -> SPELLS/mace_2h_sulfuras_d_01.m2 (59,152 bytes; the model
  hard-codes its textures, so it is stored with the one edit below)
- `ITEM/OBJECTCOMPONENTS/WEAPON/mace_2h_sulfuras_d_0100.skin` -> SPELLS/mace_2h_sulfuras_d_0100.skin
- `ITEM/OBJECTCOMPONENTS/WEAPON/mace_2h_sulfuras_d_01original.blp` -> EXTRA/ITEM/OBJECTCOMPONENTS/WEAPON/ (the model
  names it by that archive path, not under SPELLS\\; build_patch_m.py packs EXTRA at its own relative path)

The model's other textures: `WORLD\\EXPANSION02\\DOODADS\\RUBYSANCTUM\\SMOKE_04.BLP` is in the stock client
(patch-3.MPQ, checked in the untouched 3.3.5a backup) and `ITEM\\OBJECTCOMPONENTS\\SHIELD\\ARMORREFLECT4.BLP` is named
but drawn by no batch. The red and green Sulfuras textures of the archive are not referenced by the model and are not
copied.

The one edit (`harden_object_skin`): the item model's main layer uses an OBJECT SKIN texture (type 2), which an item
display fills in and a game object or creature display cannot, so the client would draw an empty texture there (the
first boss-mechanics markers drew green boxes the same way; lib/m2_patch.py). The edit turns that entry into a
hard-coded path to the model's own `ORIGINAL.BLP`, in place (12 bytes of the texture entry; the file keeps its length).

Usage:
    cd apps/dbc-tools
    python3 patch_molten_core_vfx_models.py --extract     # once: pull the Ascension assets into the working copy
    python3 patch_molten_core_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_molten_core_vfx_models.py --sql-only \
        ../../data/sql/updates/pending_db_world/rev_visuals_molten_core.sql
then (at deploy, the orchestrator) --sql-out to merge the working copy, build_patch_m.py (patch-M.mpq) and the manifest
refresh in the container. Prove it on a scratch tree first: --dbc-dir <scratch>/DBFilesClient (a copy) with --extract
and --sql-out writes only under <scratch>.
"""

from __future__ import annotations

import argparse
import importlib.util
import os
import struct
import tempfile
from pathlib import Path

import patch_uldaman_vfx_models as _uldaman
from lib import dbcfile, dbcfmt, m2_patch
from lib.sql_out import _table_block
from patch_maraudon_vfx_models import _wrap_sql
from patch_priest_vfx_models import DBC_DIR, NOFIELD, _kit_row, _merge, _row, go_model_path, model_path
from patch_rogue_vfx_models import ASCENSION_DATA, _extract_one
from patch_uldaman_vfx_models import _flat_model_row, _same_row, _signed, _state_visual, _stock

# Molten Core blocks (ids.yaml `reservations: molten_core:`).
VISUAL_BLOCK = {"start": 94260, "end": 94299}
DISPLAY_BLOCK = {"start": 90500, "end": 90519}
GODI_BLOCK = {"start": 90002, "end": 90009}

SPELLS_DIR = DBC_DIR.parent / "SPELLS"
EXTRA_DIR = DBC_DIR.parent / "EXTRA"

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_CRACKED = 94260
SV_CRACKED_H = 94261
SV_PORTAL_BLUE = 94262
SV_PORTAL_GOLD = 94263
SV_PORTAL_GREEN = 94264
SV_PORTAL_PURPLE = 94265
SV_LAVA_FLOOR_17 = 94266
SV_LAVA_FLOOR_12 = 94267
SV_WALL_NEAR = 94268
SV_WALL_MIDDLE = 94269
SV_WALL_FAR = 94270
SV_METEOR_TRAIL = 94271
SV_HAMMER_GLOW = 94272
SPELLVISUAL_IDS = tuple(range(94260, 94273))

# --- SpellVisualKit ids: the SpellVisual's number ---
# --- SpellVisualEffectName ids: the SpellVisual's number, plus the glow's embers ---
EFFECT_HAMMER_EMBERS = 94273

# --- SpellVisualKitModelAttach ids ---
ATTACH_HAMMER_EMBERS = 94272
BASE_ATTACHMENT = 34                    # the attachment the earlier fog cloud (SV 94212) hangs its fog on

# --- CreatureDisplayInfo / CreatureModelData ids (same number in both tables) ---
CDI_BURIED_SULFURAS = 90500
CDI_PORTAL_BLUE = 90501
CDI_PORTAL_GOLD = 90502
CDI_PORTAL_RED = 90503
CDI_PORTAL_GREEN = 90504
CDI_PORTAL_PURPLE = 90505
CDI_STANDARD_SPEAR = 90506              # the burning standard: a stock skull-and-feather spear standing in the ground
# The stock doodad model GameObjectDisplayInfo 2067 uses (World\Generic\PassiveDoodads\Weapons\skullspear01.m2, in
# common-2.MPQ): vertical (Z is the long axis, 3.05 yd, base at 0), one bone, one Stand animation, three type-0 textures
# (no item or skin texture to resolve). Runner-up: ORCSPEAR03 (GODI 8490, 2.78 yd, base 0.08, a plain orc spear).
MODEL_STANDARD = "World\\Generic\\PassiveDoodads\\Weapons\\skullspear01.mdx"
STANDARD_TEMPLATE_CMD = 3345            # the stock doodad model row the Uldaman conduit and kegs copy the settings of
STANDARD_DISPLAY_SCALE = 1.64           # CreatureDisplayInfo CreatureModelScale: 3.05 yd x 1.64 = 5.0 yd tall
STANDARD_COLLISION_WIDTH = 0.6          # CreatureModelData collision at model scale 1 (the model is 0.3 x 0.35 yd wide)
STANDARD_COLLISION_HEIGHT = 3.05
# Vertex bounds of the M2 (min, max), the GeoBox of the model row (read from the archive; a test pins them).
STANDARD_BOX = ((-0.1603187620639801, -0.1617763787508011, -0.013841060921549797),
                (0.14005741477012634, 0.18862417340278625, 3.039111614227295))
STANDARD_ARCHIVE = "common-2"
STANDARD_ARCHIVE_FILES = ("World/GENERIC/PASSIVEDOODADS/WEAPONS/skullspear01.m2",
                          "World/GENERIC/PASSIVEDOODADS/WEAPONS/skullspear0100.skin")
PORTAL_DISPLAYS = (
    (CDI_PORTAL_BLUE, "Blue"), (CDI_PORTAL_GOLD, "Yellow"), (CDI_PORTAL_RED, "Red"), (CDI_PORTAL_GREEN, "Green"),
    (CDI_PORTAL_PURPLE, "Purple"),
)
DISPLAY_IDS = (CDI_BURIED_SULFURAS, *(d for d, _ in PORTAL_DISPLAYS), CDI_STANDARD_SPEAR)

# --- GameObjectDisplayInfo ids ---
GODI_BURIED_SULFURAS = 90002
GODI_BURIED_SULFURAS_STOCK = 90003

# --- Scales (first guesses; tune in game, one number each) ---
CRACK_QUAD_YARDS = 29.4                 # groundcrack_fire_state at scale 1 (mesh bounds 29.4 x 29.4 x 0.0)
CRACKED_SCALE = 0.15                    # about 4.4 yd across (Garr is a x3 display: the playtest tunes it)
CRACKED_H_SCALE = 0.25                  # the heroic stacks: about 7.4 yd across
PORTAL_SCALE = 0.35                     # a large portal is about 10 yd tall at 1.0: about 3.5 yd tall
MAGMA_RADIUS_PER_SCALE = 2.9            # magmazone: Blackrock Spire's 10 yd pool is scale 3.448 (SVEN 90609)
LAVA_FLOOR_RADII = (17.0, 12.0)         # Geddon's tile radii (VISUALS-REPORT Part 2)
RING_RADIUS_PER_SCALE = 7.0 / 3.0       # FlameCircleEffect: stock Ring of Flame is scale 3.0 for a 7 yd radius
WALL_RADII = (30.0, 48.0, 60.0)         # the three band rims of ruling #18 A (edges 30, 48, 60 yd)
METEOR_TRAIL_SCALE = 1.5                # the stock "Flames (Stratholme Small)" scale (SVEN 4108)
HAMMER_CRACK_SCALE = 0.3                # about 8.8 yd across, under a hammer spawned at scale 4 to 6 (1.7 yd x 5)
HAMMER_EMBERS_SCALE = 1.0

# --- Models the effects name ---
MODEL_CRACK = "groundcrack_fire_state"      # Ascension asset, shipped in patch-M since Blackrock Depths
MODEL_MAGMA = "magmazone"                   # Ascension asset, shipped since Blackrock Spire
MODEL_FLAME_CIRCLE = "Spells\\FlameCircleEffect.mdx"                # stock (SVEN 3106)
MODEL_EMBERS = "world\\lordaeron\\stratholme\\passivedoodads\\fx\\stratholmefiresmokeembers.mdx"   # stock (SVEN 4108)
MODEL_PORTAL = "Spells\\Creature_SpellPortalLarge_{}.mdx"           # stock (SVEN 3595 Blue, 3593 Yellow, ...)
MODEL_SULFURAS = "mace_2h_sulfuras_d_01"                            # Ascension patch-TW item component
SHIPPED_ASSETS = (MODEL_CRACK, MODEL_MAGMA)                          # must be in SPELLS/ of the checkout

# --- Stock rows this script checks by id (--dry-run verifies them in the working copy) ---
STOCK_EFFECTS = {                      # SVEN id -> lowercase FileName
    3106: "spells\\flamecircleeffect.mdx",
    4108: "world\\lordaeron\\stratholme\\passivedoodads\\fx\\stratholmefiresmokeembers.mdx",
    3595: "spells\\creature_spellportallarge_blue.mdx",
    3593: "spells\\creature_spellportallarge_yellow.mdx",
    3591: "spells\\creature_spellportallarge_red.mdx",
    3594: "spells\\creature_spellportallarge_green.mdx",
    3592: "spells\\creature_spellportallarge_purple.mdx",
    90651: "spells\\groundcrack_fire_state.mdx",
    90609: "spells\\magmazone.mdx",
}
STOCK_GODI_FALLBACK_MODEL = "item\\objectcomponents\\weapon\\hammer_2h_standard_e_01.mdx"

# creature_model_info (server only), (DisplayID, BoundingRadius, CombatReach, Gender, DisplayID_Other_Gender): the
# values
# at object scale 1 INCLUDING the display row's own scale. A zero radius makes a unit unhittable (RB-10).
NEW_MODEL_INFO = (
    (CDI_BURIED_SULFURAS, 0.5, 1.0, 2, 0),
    (CDI_PORTAL_BLUE, 3.0, 5.0, 2, 0),
    (CDI_PORTAL_GOLD, 3.0, 5.0, 2, 0),
    (CDI_PORTAL_RED, 3.0, 5.0, 2, 0),
    (CDI_PORTAL_GREEN, 3.0, 5.0, 2, 0),
    (CDI_PORTAL_PURPLE, 3.0, 5.0, 2, 0),
    (CDI_STANDARD_SPEAR, 0.5, 1.5, 2, 0),   # the standard (display scale included)
    (29538, 2.0, 3.0, 0, 0),            # Shadow Weaver: the Salamander x2.0 black display, no row today
)
# Stock displays whose live rows are 0 / 0 and that no live creature wears (creature_template_model, 2026-12-23): a
# plain
# UPDATE of radius and reach keeps the live gender columns. 24931 is left alone on purpose (see the docstring).
STOCK_MODEL_INFO = (
    (12391, 2.5, 3.75),                 # Flame Caster: Salamander red x2.5 (radius = scale, reach = 1.5 x scale)
    (22814, 1.5, 2.0),                  # the rolling meteor: Meteor_Ball_Missile x2.0
)
MODEL_INFO_LEFT_STOCK = (24931,)        # the harpoon spear display: stock creature 27924 wears it with a 0 / 0 row

# GameObjectDisplayInfo boxes (the vertex bounds of the M2s, measured from the archives; the model is x1)
BURIED_SULFURAS_BOX = ((-0.66, -0.32, -0.45), (1.06, 0.33, 0.45))   # mace_2h_sulfuras_d_01, 1,156 vertices
STOCK_HAMMER_BOX = ((-0.57, -0.21, -0.39), (0.9, 0.22, 0.41))       # Hammer_2H_Standard_E_01, 283 vertices

# --- Assets: (archive, path in the archive, file name, True = EXTRA/ at its own path) ---
SULFURAS_ARCHIVE_DIR = "ITEM/OBJECTCOMPONENTS/WEAPON"
ASSET_ARCHIVE = "patch-TW"
SULFURAS_FILES = (
    f"{MODEL_SULFURAS}.m2",
    f"{MODEL_SULFURAS}00.skin",
    f"{MODEL_SULFURAS}original.blp",
)
# the model's own hard-coded layer, which the object skin slot takes over
SULFURAS_TEXTURE_SUFFIX = "ORIGINAL.BLP"
OBJECT_SKIN = 2                                 # M2 texture type of an item's own skin


def use_dbc_dir(path: Path) -> None:
    """Points this script and the shared helpers at another DBFilesClient (a writable scratch copy); the SPELLS and
    EXTRA
    folders are the siblings of that directory."""
    global DBC_DIR, SPELLS_DIR, EXTRA_DIR
    DBC_DIR = Path(path)
    SPELLS_DIR = DBC_DIR.parent / "SPELLS"
    EXTRA_DIR = DBC_DIR.parent / "EXTRA"
    _uldaman.DBC_DIR = DBC_DIR


def asset_paths() -> dict[str, Path]:
    """The three Sulfuras files by archive file name, at their working-copy path."""
    model, skin, texture = SULFURAS_FILES
    return {
        model: SPELLS_DIR / model,
        skin: SPELLS_DIR / skin,
        texture: EXTRA_DIR.joinpath(*SULFURAS_ARCHIVE_DIR.split("/"), texture),
    }


# --- Rows -------------------------------------------------------------------------------------------------------------


def _effect_rows() -> list[tuple[int, str, str, float]]:
    """(id, name, FileName, scale); AreaEffectSize 0 on all of them (a fixed size, not the radius)."""
    rows = [
        (SV_CRACKED, "Cracked", model_path(MODEL_CRACK), CRACKED_SCALE),
        (SV_CRACKED_H, "Cracked Heroic", model_path(MODEL_CRACK), CRACKED_H_SCALE),
    ]
    for sv, color in ((SV_PORTAL_BLUE, "Blue"), (SV_PORTAL_GOLD, "Yellow"), (SV_PORTAL_GREEN, "Green"),
                      (SV_PORTAL_PURPLE, "Purple")):
        rows.append((sv, f"Portal {color} State", MODEL_PORTAL.format(color), PORTAL_SCALE))
    for sv, radius in ((SV_LAVA_FLOOR_17, LAVA_FLOOR_RADII[0]), (SV_LAVA_FLOOR_12, LAVA_FLOOR_RADII[1])):
        scale = round(radius / MAGMA_RADIUS_PER_SCALE, 3)
        rows.append((sv, f"Lava Floor {radius:g} yd", model_path(MODEL_MAGMA), scale))
    for sv, radius in zip((SV_WALL_NEAR, SV_WALL_MIDDLE, SV_WALL_FAR), WALL_RADII):
        rows.append((sv, f"Wall of Fire {radius:g} yd", MODEL_FLAME_CIRCLE, round(radius / RING_RADIUS_PER_SCALE, 3)))
    rows += [
        (SV_METEOR_TRAIL, "Meteor Trail", MODEL_EMBERS, METEOR_TRAIL_SCALE),
        (SV_HAMMER_GLOW, "Buried Hammer Crack", model_path(MODEL_CRACK), HAMMER_CRACK_SCALE),
        (EFFECT_HAMMER_EMBERS, "Buried Hammer Embers", MODEL_EMBERS, HAMMER_EMBERS_SCALE),
    ]
    return rows


def build_effect_name_rows() -> list[dict]:
    return sorted((_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                        AreaEffectSize=0.0, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
                   for id_, name, file_name, scale in _effect_rows()), key=lambda r: r["ID"])


def build_kit_rows() -> list[dict]:
    """One kit per SpellVisual, each a single BASE effect of the same number (the glow's embers are a model attach on
    its
    kit)."""
    return [_kit_row(sv, BaseEffect=sv) for sv in SPELLVISUAL_IDS]


def build_spellvisual_rows() -> list[dict]:
    return [_state_visual(sv, sv) for sv in SPELLVISUAL_IDS]


def build_model_attach_rows() -> list[dict]:
    """SpellVisualKitModelAttach (client only): the buried hammer's embers on the base attachment."""
    return [_row(dbcfmt.SPELLVISUALKITMODELATTACH, ATTACH_HAMMER_EMBERS, ParentSpellVisualKitID=SV_HAMMER_GLOW,
                 SpellVisualEffectNameID=EFFECT_HAMMER_EMBERS, AttachmentID=BASE_ATTACHMENT)]


def build_creature_model_rows() -> list[dict]:
    """CreatureModelData: the buried Sulfuras and the five portals, each on its own model (Flags / SizeClass / BloodID
    as the proven-live marker rows, no collision box), and the standard: the stock doodad template row (as the Uldaman
    conduit) on the skull spear model with its real vertex bounds as GeoBox and a collision box."""
    rows = [_flat_model_row(CDI_BURIED_SULFURAS, MODEL_SULFURAS)]
    rows += [_flat_model_row(cmd, f"Creature_SpellPortalLarge_{color}") for cmd, color in PORTAL_DISPLAYS]
    standard = dict(_stock("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA,
                           {STANDARD_TEMPLATE_CMD})[STANDARD_TEMPLATE_CMD])
    (min_x, min_y, min_z), (max_x, max_y, max_z) = STANDARD_BOX
    standard.update(ID=CDI_STANDARD_SPEAR, ModelName=MODEL_STANDARD, CollisionWidth=STANDARD_COLLISION_WIDTH,
                    CollisionHeight=STANDARD_COLLISION_HEIGHT, GeoBoxMinX=float_to_bits(min_x),
                    GeoBoxMinY=float_to_bits(min_y), GeoBoxMinZ=float_to_bits(min_z),
                    GeoBoxMaxX=float_to_bits(max_x), GeoBoxMaxY=float_to_bits(max_y),
                    GeoBoxMaxZ=float_to_bits(max_z))
    rows.append(standard)
    return rows


def build_creature_display_rows() -> list[dict]:
    """The seven displays (model scale 1.0: the creature's own scale carries the size, e.g. 0.35 for a portal); the
    standard is the exception, its 5 yd height is the display's own scale (the creature's scale stays 1.0)."""
    return [_row(dbcfmt.CREATUREDISPLAYINFO, cdi, ModelID=cdi,
                 CreatureModelScale=STANDARD_DISPLAY_SCALE if cdi == CDI_STANDARD_SPEAR else 1.0,
                 CreatureModelAlpha=255, BloodLevel=1) for cdi in DISPLAY_IDS]


def build_gameobject_display_rows() -> list[dict]:
    (min_x, min_y, min_z), (max_x, max_y, max_z) = BURIED_SULFURAS_BOX
    (s_min_x, s_min_y, s_min_z), (s_max_x, s_max_y, s_max_z) = STOCK_HAMMER_BOX
    return [
        _row(dbcfmt.GAMEOBJECTDISPLAYINFO, GODI_BURIED_SULFURAS, ModelName=go_model_path(MODEL_SULFURAS),
             GeoBoxMinX=min_x, GeoBoxMinY=min_y, GeoBoxMinZ=min_z, GeoBoxMaxX=max_x, GeoBoxMaxY=max_y,
             GeoBoxMaxZ=max_z),
        _row(dbcfmt.GAMEOBJECTDISPLAYINFO, GODI_BURIED_SULFURAS_STOCK, ModelName=STOCK_GODI_FALLBACK_MODEL,
             GeoBoxMinX=s_min_x, GeoBoxMinY=s_min_y, GeoBoxMinZ=s_min_z, GeoBoxMaxX=s_max_x, GeoBoxMaxY=s_max_y,
             GeoBoxMaxZ=s_max_z),
    ]


def build_creature_model_info_sql() -> str:
    """The `creature_model_info` rows: INSERTs of the new displays (idempotent: deletes exactly its ids first) and plain
    UPDATEs of radius and reach for the stock displays whose rows are 0 / 0 (their rows exist in the base dump)."""
    ids = ", ".join(str(row[0]) for row in sorted(NEW_MODEL_INFO))
    values = ",\n".join(f"({d}, {radius}, {reach}, {gender}, {other})"
                        for d, radius, reach, gender, other in sorted(NEW_MODEL_INFO))
    columns = "(`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, `DisplayID_Other_Gender`)"
    updates = [f"UPDATE `creature_model_info` SET `BoundingRadius` = {radius}, `CombatReach` = {reach} "
               f"WHERE `DisplayID` = {d};" for d, radius, reach in sorted(STOCK_MODEL_INFO)]
    return "\n".join([
        f"DELETE FROM `creature_model_info` WHERE `DisplayID` IN ({ids});",
        f"INSERT INTO `creature_model_info` {columns} VALUES\n{values};",
        "",
        *updates,
    ])


# --- The one model edit
# ------------------------------------------------------------------------------------------------


def _texture_entries(data: bytes) -> list[tuple[int, int, int, int, int]]:
    """(entry offset, type, flags, name length, name offset) of every texture of an M2 (the 3.3.5 header)."""
    count = m2_patch._u32(data, m2_patch.OFS_TEXTURES)
    ofs = m2_patch._u32(data, m2_patch.OFS_TEXTURES + 4)
    m2_patch._span(data, ofs, count * m2_patch.TEXTURE_SIZE, "textures")
    entries = []
    for i in range(count):
        at = ofs + i * m2_patch.TEXTURE_SIZE
        entries.append((at, *struct.unpack_from("<IIII", data, at)))
    return entries


def texture_names(data: bytes) -> list[tuple[int, str]]:
    """(type, hard-coded path or "") of every texture, in file order."""
    names = []
    for _at, kind, _flags, length, name_ofs in _texture_entries(data):
        raw = data[name_ofs:name_ofs + length].split(b"\0", 1)[0] if length else b""
        names.append((kind, raw.decode("ascii")))
    return names


def harden_object_skin(data: bytes) -> bytes:
    """Turns the one object-skin texture (type 2, no name) of the Sulfuras model into a hard-coded path to the model's
    own
    `...ORIGINAL.BLP` (the entry's type, name length and name offset; same file length). Idempotent: a model with no
    type-2
    entry is returned unchanged. Anything else than the exact shape (one type-2 entry, one type-0 entry ending in the
    ORIGINAL name) raises."""
    if data[:4] != b"MD20":
        raise m2_patch.M2Error("not an M2 (no MD20 magic)")
    entries = _texture_entries(data)
    object_skins = [e for e in entries if e[1] == OBJECT_SKIN]
    if not object_skins:
        return data
    if len(object_skins) != 1 or object_skins[0][3] != 0:
        raise m2_patch.M2Error("expected exactly one nameless object-skin texture")
    named = [e for e in entries if e[1] == 0 and e[3]
             and data[e[4]:e[4] + e[3]].split(b"\0", 1)[0].upper().endswith(SULFURAS_TEXTURE_SUFFIX.encode())]
    if not named:
        raise m2_patch.M2Error(f"no hard-coded texture ends in {SULFURAS_TEXTURE_SUFFIX}")
    at = object_skins[0][0]
    _at, _kind, _flags, length, name_ofs = named[0]
    out = bytearray(data)
    struct.pack_into("<III", out, at, 0, object_skins[0][2], length)
    struct.pack_into("<I", out, at + 12, name_ofs)
    return bytes(out)


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/molten_core/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "molten_core" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("molten_core_visuals", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check_stock_ids() -> list[str]:
    """Confirms every stock or shipped id `_visuals.py` names (and the stock rows and effects this script reuses) exists
    in the working copy; returns one-line notes. A missing id raises SystemExit naming it."""
    visuals = _load_visuals()
    _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(visuals.STOCK_SPELL_VISUALS) | set(visuals.SHIPPED_SPELL_VISUALS))
    effects = _stock("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, set(STOCK_EFFECTS))
    for effect, wanted in STOCK_EFFECTS.items():
        if effects[effect]["FileName"].lower() != wanted:
            raise SystemExit(f"stock SVEN {effect} is not {wanted}")
    stock_displays = set(visuals.STOCK_CREATURE_DISPLAYS) | set(visuals.SHIPPED_CREATURE_DISPLAYS)
    _stock("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO,
           stock_displays | {d for d, *_ in STOCK_MODEL_INFO} | set(MODEL_INFO_LEFT_STOCK) | {29538})
    _stock("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO, set(visuals.STOCK_GAMEOBJECT_DISPLAYS))
    return [f"{len(set(visuals.STOCK_SPELL_VISUALS))} stock + {len(set(visuals.SHIPPED_SPELL_VISUALS))} shipped "
            f"SpellVisual ids, {len(visuals.STOCK_CREATURE_DISPLAYS)} stock + "
            f"{len(visuals.SHIPPED_CREATURE_DISPLAYS)} shipped CreatureDisplayInfo ids and "
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} stock GameObjectDisplayInfo ids exist (plus the stock effects "
            f"and the model-info displays the rows reuse)"]


def check_shipped_assets() -> list[str]:
    """The shipped Ascension models the effects name that must already sit in SPELLS/ (packed by an earlier patch-M)."""
    return [f"{name}.m2" for name in SHIPPED_ASSETS if not (SPELLS_DIR / f"{name}.m2").is_file()]


_BUILDERS = (
    ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows, VISUAL_BLOCK),
    ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows, VISUAL_BLOCK),
    ("SpellVisualKitModelAttach.dbc", dbcfmt.SPELLVISUALKITMODELATTACH, build_model_attach_rows, VISUAL_BLOCK),
    ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows, VISUAL_BLOCK),
    ("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, build_creature_model_rows, DISPLAY_BLOCK),
    ("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, build_creature_display_rows, DISPLAY_BLOCK),
    ("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO, build_gameobject_display_rows, GODI_BLOCK),
)


def _check_block(rows: list[dict], block: dict, what: str) -> None:
    for row in rows:
        if not block["start"] <= row["ID"] <= block["end"]:
            raise SystemExit(f"{what} id {row['ID']} is outside the molten_core block {block}")


def check_no_collisions() -> None:
    """The ids this script mints must be free in the working copy or already equal to its own rows (a merge replaces
    rows silently, so a foreign row in a reserved block would be lost). The markers patch's own rows of the old slice
    90500-90699 are the only ones that may be there, and those are named bm_* (never ours)."""
    for filename, table, builder, block in _BUILDERS:
        mine = {r["ID"]: r for r in builder()}
        for row in dbcfile.read_dbc(DBC_DIR / filename, table):
            if row["ID"] in mine and not _same_row(row, mine[row["ID"]]):
                raise SystemExit(f"{filename}: id {row['ID']} already holds a different row")
            if block["start"] <= row["ID"] <= block["end"] and row["ID"] not in mine:
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the molten_core block")


# CreatureModelData columns the DBC format reads as raw words ('x') but the world DB stores as FLOAT: a row copied from
# a stock row carries the float's bit pattern as an integer, which the SQL must turn back into the number.
MODEL_FLOAT_COLUMNS = ("FootprintTextureLength", "FootprintTextureWidth", "FootprintParticleScale", "GeoBoxMinX",
                       "GeoBoxMinY", "GeoBoxMinZ", "GeoBoxMaxX", "GeoBoxMaxY", "GeoBoxMaxZ", "WorldEffectScale",
                       "AttachedEffectScale", "MissileCollisionRadius", "MissileCollisionPush",
                       "MissileCollisionRaise")


def float_to_bits(value: float) -> int:
    return struct.unpack("<I", struct.pack("<f", value))[0]


def bits_to_float(word: int) -> float:
    return round(struct.unpack("<f", struct.pack("<I", int(word) & 0xFFFFFFFF))[0], 6)


def _float_columns(row: dict) -> dict:
    """The row with every integer in a FLOAT column of the world table read as that float's bits (0 stays 0)."""
    out = dict(row)
    for column in MODEL_FLOAT_COLUMNS:
        value = out.get(column)
        if isinstance(value, int) and value:
            out[column] = bits_to_float(value)
    return out


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual, CreatureModelData, CreatureDisplayInfo and GameObjectDisplayInfo (the kit,
    effect
    and attach tables are client-only) plus the creature_model_info rows (right after the display rows, RB skill rule
    5).
    Range-deletes exactly the ids this script spans, so a rerun is idempotent."""
    blocks = []
    for table, builder in ((dbcfmt.SPELLVISUAL, build_spellvisual_rows),
                           (dbcfmt.CREATUREMODELDATA, build_creature_model_rows),
                           (dbcfmt.CREATUREDISPLAYINFO, build_creature_display_rows),
                           (dbcfmt.GAMEOBJECTDISPLAYINFO, build_gameobject_display_rows)):
        built = _signed(builder())
        if table is dbcfmt.CREATUREMODELDATA:
            built = [_float_columns(row) for row in built]
        built_ids = [r["ID"] for r in built]
        blocks.append(_table_block(table, {"start": min(built_ids), "end": max(built_ids)}, built, []))
        if table is dbcfmt.CREATUREDISPLAYINFO:
            blocks.append(build_creature_model_info_sql())
    return _wrap_sql("\n\n".join(blocks)) + "\n"


# --- Extraction -------------------------------------------------------------------------------------------------------


def extract_assets() -> None:
    """Pulls the Sulfuras files from the read-only Ascension backup into the working copy (files already present are
    kept), then applies the object-skin edit to the model in place."""
    added = 0
    with tempfile.TemporaryDirectory() as tmp:
        workdir = Path(tmp)
        for name, dest in asset_paths().items():
            if not dest.is_file():
                _extract_one(ASSET_ARCHIVE, f"{SULFURAS_ARCHIVE_DIR}/{name}", dest, workdir)
                added += 1
    model = asset_paths()[SULFURAS_FILES[0]]
    data = model.read_bytes()
    hardened = harden_object_skin(data)
    if hardened != data:
        model.write_bytes(hardened)
        print(f"{model.name}: object-skin texture turned into a hard-coded ORIGINAL.BLP path")
    print(f"extracted {added} asset(s) (0 means everything was already there); Ascension source {ASCENSION_DATA}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sql-out", type=Path, default=None,
                        help="Write the matching server-side SQL migration to this path (see module docstring).")
    parser.add_argument("--sql-only", type=Path, default=None,
                        help="Write only the SQL migration to this path: no working-copy merge.")
    parser.add_argument("--dry-run", action="store_true",
                        help="Print the rows, the stock-id and asset checks and the SQL; write nothing.")
    parser.add_argument("--extract", action="store_true",
                        help="Pull the missing Sulfuras assets from the Ascension backup into the working copy, then "
                             "stop.")
    parser.add_argument("--dbc-dir", type=Path, default=None,
                        help="DBFilesClient to read (a writable scratch copy; SPELLS/ and EXTRA/ are its siblings); "
                             "default MCORE_VFX_DBC_DIR, then the checkout's var/model-visual-dbc/DBFilesClient.")
    args = parser.parse_args()
    chosen = args.dbc_dir or (Path(os.environ["MCORE_VFX_DBC_DIR"]) if os.environ.get("MCORE_VFX_DBC_DIR") else None)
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

    missing = [str(p) for p in asset_paths().values() if not p.is_file()]
    if args.dry_run:
        for note in check_stock_ids():
            print("stock:", note)
        check_no_collisions()
        print("no foreign row in the minted id blocks of the working copy")
        for what, rows, _block in built:
            for row in rows:
                print(f"{what}:", {k: v for k, v in row.items() if v and v != NOFIELD or k == "ID"})
        print("assets packed by build_patch_m.py (MISSING = run --extract):")
        for name, path in asset_paths().items():
            print(f"  {path} ({path.stat().st_size} bytes)" if path.is_file() else f"  {path} MISSING")
        print("shipped models the effects name (must already be in SPELLS/):",
              check_shipped_assets() or "all present")
        print(build_pending_sql())
        return

    if missing:
        raise SystemExit(f"missing assets: {missing} - run with --extract first (see docstring)")
    absent = check_shipped_assets()
    if absent:
        raise SystemExit(f"shipped models missing from {SPELLS_DIR}: {absent}")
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
