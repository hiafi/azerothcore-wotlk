#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the reworked Stormwind Stockade bosses need (Stormwind Stockade build,
WP V; handoff .agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md s3.10, picks
stormwind-stockade-build.VISUALS-REPORT.md "Part 2: new rows"). Same shape as patch_uldaman_vfx_models.py (whose row
helpers and asset extraction it shares).

ID blocks (ids.yaml reservation `stormwind_stockade`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName: 90950-90999. Used: SpellVisual 90950-90958; Kit 90950-90958;
  EffectName 90950-90955 and 90957 (90956 is a tint kit and 90958 a chain kit, neither with an effect). This is the
  LAST free block of ids.yaml's 90001-90999 SpellVisual range: the next build widens the range before it reserves a
  slice.
- CreatureModelData / CreatureDisplayInfo (90950-90979), GameObjectDisplayInfo (90095-90099) and SoundEntries
  (90181-90185): none minted (every creature, object and sound look is a stock or shipped row).

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- SV 90950 / 90951 the smoke cloud (Bazil's clouds, Marzon's escape) and the room smoke (Lights Out): a StateKit on the
  Base, BaseEffect = the Ascension Tol Dagor smoke bomb State (a 41.3 yd ground quad with four smoke emitters) at scale
  0.25 (about 10 yd across) and 0.6 (about 25 yd across). Fallback SV 14902 (the stock whiteradiationfog).
- SV 90952 / 90953 the lantern lights (5 yd and 8 yd): a StateKit on the Base, BaseEffect = the stock flare_state_base
  (a 13.9 yd quad) at scale 0.72 and 1.15. A bright patch, not a light source. Fallback SV 90603 (the torch) alone.
- SV 90954 chains on a guard (optional): a StateKit on the chest, ChestEffect = the Ascension Custom_Chains_Chest
  (1.54 x 1.43 x 0.87 yd). Fallback SV 12156 (the stock iron chain beam) alone.
- SV 90955 the Flurry's blades (optional): a StateKit on the Base, BaseEffect = the Ascension rogue_bladeflurry at
  scale 1.5. Fallback SV 90376 (the Rogue rework's Fan of Knives).
- SV 90956 Shrouded (optional): a StateKit with a gray body tint 0x7E7E7E (CharProc 1: the mechanism of Uldaman's
  SV 90812), no particles. Fallback SV 1845 (the stock Stoned tint).
- SV 90957 the powder spark (optional): a StateKit, BaseEffect = the stock stratholmefiresmokeembers x0.35 (stock SVEN
  3899, Kam's SV 10141 look) and SpecialEffect 1 = the stock sparktrail at 0.5 (EffectName 90957). Fallback SV 10141.
- SV 90958 Kam's fuse rope (Stockade playtest PT1, user 2026-12-18): a StateKit whose char proc 0 draws the stock
  SpellChainEffects 267, the rope of Rope Beam 43368 (SV 9759 draws it from its ChannelKit 8284, so it needs a
  channel); laid out like the stock iron chain StateKit 11232 of SV 12156 (chain 621), which the Stockade's chains
  already draw from a stalker to its holder. No channel to keep up. Fallback SV 12156.

SpellVisual is server-loaded, so `--sql-out PATH` emits its overlay (SpellVisualKit and SpellVisualEffectName are
client-only). No creature display is minted, so no creature_model_info row is needed.

Assets (gitignored working copies; `--extract` pulls them from the read-only Ascension backup into
var/model-visual-dbc/SPELLS/, where build_patch_m.py packs them into patch-M): 3 models, their 3 skins and the textures
they name that the working copy lacks, all from patch-N. If an Ascension file is missing in the backup, --extract stops
with its name; every row has a stock or shipped fallback and the boss files wire it with one constant (`*_FALLBACK` /
`*_ALT` in _visuals.py).

Usage:
    cd apps/dbc-tools
    python3 patch_stormwind_stockade_vfx_models.py --extract     # once: pull the Ascension assets
    python3 patch_stormwind_stockade_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_stormwind_stockade_vfx_models.py --sql-out ../../data/sql/updates/pending_db_world/<rev>.sql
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

# Stormwind Stockade block (ids.yaml `reservations: stormwind_stockade:`).
VISUAL_BLOCK = {"start": 90950, "end": 90999}

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_SMOKE_CLOUD = 90950
SV_ROOM_SMOKE = 90951
SV_LANTERN_5 = 90952
SV_LANTERN_8 = 90953
SV_CHAINS_CHEST = 90954
SV_BLADE_FLURRY = 90955
SV_SHROUDED = 90956
SV_POWDER_SPARK = 90957
SV_FUSE_ROPE = 90958

# --- SpellVisualKit ids ---
KIT_SMOKE_CLOUD = 90950
KIT_ROOM_SMOKE = 90951
KIT_LANTERN_5 = 90952
KIT_LANTERN_8 = 90953
KIT_CHAINS_CHEST = 90954
KIT_BLADE_FLURRY = 90955
KIT_SHROUDED = 90956
KIT_POWDER_SPARK = 90957
KIT_FUSE_ROPE = 90958

# --- SpellVisualEffectName ids (90956 is a tint-only kit: no effect row) ---
EFFECT_SMOKE_CLOUD = 90950
EFFECT_ROOM_SMOKE = 90951
EFFECT_LANTERN_5 = 90952
EFFECT_LANTERN_8 = 90953
EFFECT_CHAINS_CHEST = 90954
EFFECT_BLADE_FLURRY = 90955
EFFECT_SPARKTRAIL = 90957

# --- Tints and scales (first guesses; tune in game, one number each) ---
SHROUDED_TINT = 0x7E7E7E               # CharProc 1 body tint (RGB as the Glowy rows store it: 0xFF0000 is red)
TINT_DURATION_MS = 10000000.0          # CharParamOne / Two of every stock Glowy tint kit
SMOKE_CLOUD_SCALE = 0.25               # the 41.3 yd Tol Dagor quad at 0.25 is about 10 yd across
ROOM_SMOKE_SCALE = 0.6                 # about 25 yd across (Lights Out)
LANTERN_5_SCALE = 0.72                 # flare_state_base is a 13.9 yd quad: about 10 yd across (5 yd radius)
LANTERN_8_SCALE = 1.15                 # about 16 yd across (8 yd radius)
CHAINS_SCALE = 1.0
BLADE_FLURRY_SCALE = 1.5
SPARKTRAIL_SCALE = 0.5                 # stock SVEN 5106 is the same 0.5 sparktrail

# Stock rows this script reuses by id (--dry-run verifies them in the working copy).
STOCK_EFFECTS = {                      # SVEN id -> lowercase FileName
    3899: "world\\lordaeron\\stratholme\\passivedoodads\\fx\\stratholmefiresmokeembers.mdx",   # x0.35 embers
    5106: "spells\\sparktrail.mdx",                                                              # x0.5 spark trail
}
EMBERS_EFFECT = 3899                   # Base of the powder spark (the same effect Kam's SV 10141 uses)
# The fuse rope's chain: a State kit's char proc 0 draws the SpellChainEffects row in its first param (stock kit 11232:
# proc 0, param 621, the iron chain, and param two 1). 267 is the rope stock kit 8284 (SV 9759's channel) draws.
ROPE_CHAIN_EFFECT = 267
STOCK_ROPE_KIT = 8284                  # Rope Beam 43368's ChannelKit (SV 9759): char proc 0, param 267
STOCK_CHAIN_STATE_KIT = 11232          # Obedience Chains' StateKit (SV 12156): the State chain layout this kit copies
ROPE_DESTINATION_ATTACHMENT = 1        # SV 12156's MissileDestinationAttachment (its MissileAttachment is none)
FLARE_MODEL = "spells\\flare_state_base.mdx"      # stock: lowercase like the stock rows
SPARKTRAIL_MODEL = "spells\\sparktrail.mdx"

# --- Assets: (archive, path in the archive) ---
MODEL_SMOKE = "8fx_toldagor_jeshowlis_smokebomb_state"
MODEL_CHAINS = "Custom_Chains_Chest"
MODEL_FLURRY = "rogue_bladeflurry"
MODELS = (MODEL_SMOKE, MODEL_CHAINS, MODEL_FLURRY)
# Each model's hard-coded texture paths, in texture order, lowercase (read from the Ascension M2s; pinned by the
# test). Three kinds: shipped (extracted below), already in the working copy (kept, not re-extracted) and stock.
MODEL_TEXTURES = {
    MODEL_SMOKE: ("spells\\shockwave_sha.blp", "spells\\caustic_medfreq.blp", "spells\\smoke_puffy_mask_blendadd22.blp",
                  "spells\\smoke_wispy_desat.blp", "spells\\cloud_puffysofter_gorgrond_light.blp",
                  "spells\\7fx_alphamask_glow_black.blp", "spells\\ember_offset_streak.blp", "spells\\white8x8.blp",
                  "spells\\flare1_tc_holy2tone2.blp"),
    MODEL_CHAINS: ("world\\azeroth\\deadmines\\passivedoodads\\goblinmeltingpot\\meltingpotchain.blp",),
    MODEL_FLURRY: ("spells\\handle_sword1h_01.blp", "spells\\blade_sword1h_01.blp", "spells\\white8x8.blp",
                   "spells\\t_vfx_ring_bow_a.blp", "spells\\fire_sparse_pieces_green.blp"),
}
WORKING_COPY_TEXTURES = ("spells\\caustic_medfreq.blp", "spells\\smoke_puffy_mask_blendadd22.blp",
                         "spells\\ember_offset_streak.blp", "spells\\white8x8.blp")
STOCK_TEXTURES = ("world\\azeroth\\deadmines\\passivedoodads\\goblinmeltingpot\\meltingpotchain.blp",
                  "spells\\t_vfx_ring_bow_a.blp")
# The textures this patch ships (extracted from patch-N, packed into patch-M): the rest are kept or stock.
TEXTURES = tuple(dict.fromkeys(
    Path(path.replace("\\", "/")).stem for paths in MODEL_TEXTURES.values() for path in paths
    if path not in WORKING_COPY_TEXTURES and path not in STOCK_TEXTURES))
SPELLS_ASSETS = [
    *[("patch-N", f"SPELLS/{model}.m2") for model in MODELS],
    *[("patch-N", f"SPELLS/{model}00.skin") for model in MODELS],
    *[("patch-N", f"SPELLS/{name}.blp") for name in TEXTURES],
]
OPTIONAL_MODELS = (MODEL_CHAINS, MODEL_FLURRY)    # rows 90954 / 90955 (each has a stock or shipped fallback)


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
        (EFFECT_SMOKE_CLOUD, "Stockade Smoke Cloud State", model_path(MODEL_SMOKE), SMOKE_CLOUD_SCALE),
        (EFFECT_ROOM_SMOKE, "Stockade Room Smoke State", model_path(MODEL_SMOKE), ROOM_SMOKE_SCALE),
        (EFFECT_LANTERN_5, "Stockade Lantern Light 5 yd", FLARE_MODEL, LANTERN_5_SCALE),
        (EFFECT_LANTERN_8, "Stockade Lantern Light 8 yd", FLARE_MODEL, LANTERN_8_SCALE),
        (EFFECT_CHAINS_CHEST, "Stockade Chains Chest State", model_path(MODEL_CHAINS), CHAINS_SCALE),
        (EFFECT_BLADE_FLURRY, "Stockade Blade Flurry State", model_path(MODEL_FLURRY), BLADE_FLURRY_SCALE),
        (EFFECT_SPARKTRAIL, "Stockade Powder Spark Trail", SPARKTRAIL_MODEL, SPARKTRAIL_SCALE),
    ]


def build_effect_name_rows() -> list[dict]:
    return [_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                 AreaEffectSize=0.0, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
            for id_, name, file_name, scale in _effect_rows()]


def _tint_kit(id_: int, color: int, **effects) -> dict:
    """A StateKit that tints the whole body (CharProc 1: the Glowy mechanism) with optional effect attachments."""
    return _kit_row(id_, CharProc_1=1, CharParamZero_1=float(color), CharParamOne_1=TINT_DURATION_MS,
                    CharParamTwo_1=TINT_DURATION_MS, **effects)


def build_kit_rows() -> list[dict]:
    """The two smokes, the two lanterns, the chains (chest), the Flurry blades, the Shrouded tint, the powder spark
    (embers on the Base plus the spark trail as Special effect 1) and the fuse rope (the rope chain). Sorted by id."""
    rows = [
        _kit_row(KIT_SMOKE_CLOUD, BaseEffect=EFFECT_SMOKE_CLOUD),
        _kit_row(KIT_ROOM_SMOKE, BaseEffect=EFFECT_ROOM_SMOKE),
        _kit_row(KIT_LANTERN_5, BaseEffect=EFFECT_LANTERN_5),
        _kit_row(KIT_LANTERN_8, BaseEffect=EFFECT_LANTERN_8),
        _kit_row(KIT_CHAINS_CHEST, ChestEffect=EFFECT_CHAINS_CHEST),
        _kit_row(KIT_BLADE_FLURRY, BaseEffect=EFFECT_BLADE_FLURRY),
        _tint_kit(KIT_SHROUDED, SHROUDED_TINT),
        _kit_row(KIT_POWDER_SPARK, BaseEffect=EMBERS_EFFECT, SpecialEffect_1=EFFECT_SPARKTRAIL),
        _kit_row(KIT_FUSE_ROPE, CharProc_1=0, CharParamZero_1=float(ROPE_CHAIN_EFFECT), CharParamTwo_1=1.0),
    ]
    return sorted(rows, key=lambda r: r["ID"])


def _state_visual(id_: int, kit: int, *, destination: int = 0) -> dict:
    row = _row(dbcfmt.SPELLVISUAL, id_, MissileAttachment=NO_ATTACHMENT, MissileDestinationAttachment=destination)
    row["StateKit"] = kit
    return row


def build_spellvisual_rows() -> list[dict]:
    rows = [
        _state_visual(SV_SMOKE_CLOUD, KIT_SMOKE_CLOUD),
        _state_visual(SV_ROOM_SMOKE, KIT_ROOM_SMOKE),
        _state_visual(SV_LANTERN_5, KIT_LANTERN_5),
        _state_visual(SV_LANTERN_8, KIT_LANTERN_8),
        _state_visual(SV_CHAINS_CHEST, KIT_CHAINS_CHEST),
        _state_visual(SV_BLADE_FLURRY, KIT_BLADE_FLURRY),
        _state_visual(SV_SHROUDED, KIT_SHROUDED),
        _state_visual(SV_POWDER_SPARK, KIT_POWDER_SPARK),
        _state_visual(SV_FUSE_ROPE, KIT_FUSE_ROPE, destination=ROPE_DESTINATION_ATTACHMENT),
    ]
    return sorted(rows, key=lambda r: r["ID"])


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/stormwind_stockade/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "stormwind_stockade" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("stormwind_stockade_visuals", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check_stock_ids() -> list[str]:
    """Confirms every stock or shipped id `_visuals.py` names (and the stock effects this script reuses) exists in
    the working copy; returns one-line notes."""
    visuals = _load_visuals()
    _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(visuals.STOCK_SPELL_VISUALS) | set(visuals.SHIPPED_SPELL_VISUALS))
    effects = _stock("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, set(STOCK_EFFECTS))
    for effect, wanted in STOCK_EFFECTS.items():
        if effects[effect]["FileName"].lower() != wanted:
            raise SystemExit(f"stock SVEN {effect} is not {wanted}")
    kits = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, {STOCK_ROPE_KIT, STOCK_CHAIN_STATE_KIT})
    rope = kits[STOCK_ROPE_KIT]
    if (rope["CharProc_1"], rope["CharParamZero_1"]) != (0, float(ROPE_CHAIN_EFFECT)):
        raise SystemExit(f"stock kit {STOCK_ROPE_KIT} no longer draws chain {ROPE_CHAIN_EFFECT}")
    if kits[STOCK_CHAIN_STATE_KIT]["CharProc_1"] != 0:
        raise SystemExit(f"stock kit {STOCK_CHAIN_STATE_KIT} is not a char proc 0 chain")
    _stock("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO,
           set(visuals.STOCK_CREATURE_DISPLAYS) | set(visuals.SHIPPED_CREATURE_DISPLAYS))
    _stock("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO, set(visuals.STOCK_GAMEOBJECT_DISPLAYS))
    return [f"{len(set(visuals.STOCK_SPELL_VISUALS))} stock + {len(set(visuals.SHIPPED_SPELL_VISUALS))} shipped "
            f"SpellVisual ids, {len(visuals.STOCK_CREATURE_DISPLAYS)} stock + "
            f"{len(visuals.SHIPPED_CREATURE_DISPLAYS)} shipped CreatureDisplayInfo ids and "
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} GameObjectDisplayInfo ids exist (plus the stock effects "
            f"{sorted(STOCK_EFFECTS)} the rows reuse)"]


def _same_row(a: dict, b: dict) -> bool:
    """The rows are equal, with floats compared as the DBC stores them (float32: 0.01 reads back as 0.00999...)."""
    return a.keys() == b.keys() and all(
        math.isclose(a[k], b[k], rel_tol=1e-6, abs_tol=1e-7) if isinstance(a[k], float) else a[k] == b[k] for k in a)


def check_no_collisions() -> None:
    """The ids this script mints must be free in the working copy or already equal to its own rows (a merge replaces
    rows silently, so a foreign row in a reserved block would be lost)."""
    for filename, table, builder in (
            ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows),
            ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows),
            ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows)):
        mine = {r["ID"]: r for r in builder()}
        for row in dbcfile.read_dbc(DBC_DIR / filename, table):
            if row["ID"] in mine and not _same_row(row, mine[row["ID"]]):
                raise SystemExit(f"{filename}: id {row['ID']} already holds a different row")
            if VISUAL_BLOCK["start"] <= row["ID"] <= VISUAL_BLOCK["end"] and row["ID"] not in mine:
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the stormwind_stockade block")


def _signed(rows: list[dict]) -> list[dict]:
    """The DBC holds signed columns (MissileAttachment -1) as unsigned; the server columns are signed ints, so
    4294967295 would overflow."""
    return [{k: (v - (1 << 32) if isinstance(v, int) and v >= 1 << 31 else v) for k, v in r.items()} for r in rows]


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual only (the kit and effect tables are client-only). Range-deletes exactly the
    ids this script spans, so a rerun is idempotent."""
    built = _signed(build_spellvisual_rows())
    ids = [r["ID"] for r in built]
    return _table_block(dbcfmt.SPELLVISUAL, {"start": min(ids), "end": max(ids)}, built, []) + "\n"


def _check_block(rows: list[dict], what: str) -> None:
    for row in rows:
        if not VISUAL_BLOCK["start"] <= row["ID"] <= VISUAL_BLOCK["end"]:
            raise SystemExit(f"{what} id {row['ID']} is outside the stormwind_stockade block {VISUAL_BLOCK}")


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
    for rows, what in ((effect_rows, "SpellVisualEffectName"), (kit_rows, "SpellVisualKit"),
                       (visual_rows, "SpellVisual")):
        _check_block(rows, what)

    if args.dry_run:
        for note in check_stock_ids():
            print("stock:", note)
        check_no_collisions()
        print("no foreign row in the minted id block of the working copy")
        for row in effect_rows:
            print("SpellVisualEffectName:", row)
        for row in kit_rows:
            print("SpellVisualKit (non-zero fields):", {k: v for k, v in row.items() if v and v != 4294967295})
        for row in visual_rows:
            print("SpellVisual (non-zero fields):", {k: v for k, v in row.items() if v})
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
    print(f"added {added} row(s) across the 3 working-copy DBCs (0 means everything already existed)")

    if args.sql_out:
        args.sql_out.write_text(build_pending_sql())
        print(f"wrote server-side SQL -> {args.sql_out}")


if __name__ == "__main__":
    main()
