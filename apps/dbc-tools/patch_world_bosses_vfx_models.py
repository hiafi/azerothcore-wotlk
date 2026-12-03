#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the reworked T1 world bosses need (T1 world bosses build, WP V; handoff
.agents/plans/world-bosses-t1-build/world-bosses-t1-build.HANDOFF.md s3.10, picks VISUALS-REPORT.md "Part 2: new
rows", rulings s7 #23 A and #24 A). Same shape as patch_uldaman_vfx_models.py (whose helpers it shares).

ID block (ids.yaml reservation `world_bosses_t1`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName: 90850-90899. Used: SpellVisual 90850-90857; Kit 90850-90855
  (kit 90853 is the Implosion cast kit, kit 90854 the Siphoned Soul state); EffectName 90852, 90853 and 90855.
- CreatureModelData / CreatureDisplayInfo 90900-90919: none minted (ruling #24 A, no purple wisp row), and no
  creature_model_info rows. The 0.20 donut marker displays (18, patch-M too) belong to the BM stage's own script.

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- SV 90850 Frost glow: a StateKit with Ice_Precast_High_Hand (SVEN 126) on both hands and Ice_Precast_Uber_Head
  (SVEN 54) on the head, no tint. Fallback Glowy Blue SV 6589.
- SV 90851 Fire glow: Fire_Precast_Hand (SVEN 287) on both hands and FireNova_State (SVEN 715) on the base, no tint.
  Fallback Glowy Red SV 6539 / Glowy Orange SV 6591.
- SV 90852 Arcane glow (Ascension): Magic_PreCast_Hand (SVEN 272) on both hands and the violet nova State (SVEN 90852,
  `nova_arcane_pink` at scale ARCANE_GLOW_NOVA_SCALE) on the base. Fallback the Uldaman SV 90804.
- SV 90853 Implosion cast (Ascension): a copy of SV 965 (the Vacuum dome) whose cast kit (a copy of kit 1004) swaps the
  blue ArcaneExplosion_Base (SVEN 734) for the violet nova (SVEN 90853, `nova_arcane_pink` at scale
  IMPLOSION_NOVA_SCALE).
  Fallback SV 965.
- SV 90854 Siphoned Soul: a state-only SpellVisual on kit 90854, a copy of kit 949 (SoulFunnel_Impact_Chest, tint
  0xBA2CBA). Fallback SV 12656 as is.
- SV 90855 Fel rift ground: a StateKit with Fel_FlameCircleEffect (SVEN 90855, a copy of SVEN 3252 at scale
  FEL_RING_SCALE) on the base. Fallback SV 10491 alone.
- SV 90856 Frost Breath slow: a state-only visual (StateKit 3531, SV 675's Ice_Precast_Uber_Head state) with no
  precast, cast or impact kit: BM casts the slow rider once per player the cone hits, and a copy of SV 5940 would replay
  the breath's own particles at every hit player.
- SV 90857 Visual-only Inferno: a copy of SV 4859 without the hand kits (precast 217, cast 218) and the StunSwirl state
  (kit 349), so the visual stays a meteor impact (kit 117 plus the area kit 9166).

SpellVisual is server-loaded, so `--sql-out PATH` emits its overlay (SpellVisualKit and SpellVisualEffectName are
client-only). No stock display is edited.

Assets (gitignored working copies; `--extract` pulls them from the read-only Ascension backup into
var/model-visual-dbc/SPELLS/, where build_patch_m.py packs them into patch-M): `nova_arcane_pink.m2`, its skin and the
four textures it names that are not stock or already shipped (`t_vfx_flare09` is stock, `t_vfx_flar_blur_64` is already
in the working copy). If an Ascension file is missing in the backup, --extract stops with its name; the two Ascension
rows have stock or shipped fallbacks and the boss files wire them with one constant (`*_FALLBACK` in _visuals.py).

Usage:
    cd apps/dbc-tools
    python3 patch_world_bosses_vfx_models.py --extract     # once: pull the Ascension assets
    python3 patch_world_bosses_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_world_bosses_vfx_models.py --sql-out ../../data/sql/updates/pending_db_world/rev_<ts>.sql
then build_patch_m.py (patch-M.mpq carries the DBCs and SPELLS\\). The orchestrator runs the last two at deploy.
"""

from __future__ import annotations

import argparse
import importlib.util
import tempfile
from pathlib import Path

from lib import dbcfile, dbcfmt
from lib.sql_out import _table_block
from patch_priest_vfx_models import DBC_DIR, _kit_row, _merge, _row, model_path
from patch_rogue_vfx_models import ASCENSION_DATA, NO_ATTACHMENT, SPELLS_DIR, _extract_one
from patch_uldaman_vfx_models import _check_block, _same_row, _signed, _state_visual, _stock

# World bosses block (ids.yaml `reservations: world_bosses_t1:`).
VISUAL_BLOCK = {"start": 90850, "end": 90899}

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_FROST_GLOW = 90850
SV_FIRE_GLOW = 90851
SV_ARCANE_GLOW = 90852
SV_IMPLOSION_CAST = 90853
SV_SIPHONED_SOUL = 90854
SV_FEL_RIFT_GROUND = 90855
SV_FROST_BREATH_SLOW = 90856
SV_INFERNO_VISUAL = 90857

# --- SpellVisualKit ids ---
KIT_FROST_GLOW = 90850
KIT_FIRE_GLOW = 90851
KIT_ARCANE_GLOW = 90852
KIT_IMPLOSION_CAST = 90853
KIT_SIPHONED_SOUL = 90854
KIT_FEL_RIFT_GROUND = 90855

# --- SpellVisualEffectName ids ---
EFFECT_ARCANE_GLOW_NOVA = 90852
EFFECT_IMPLOSION_NOVA = 90853
EFFECT_FEL_RING = 90855

# --- Scales (first guesses; tune in game, one number each) ---
# nova_arcane_pink is a particle-only Ascension nova (extent unmeasured); the state glow is a small nova under his
# feet (he is a 1.75 model, so an attached effect already scales), the cast nova a large one for the 3 s Implosion.
ARCANE_GLOW_NOVA_SCALE = 1.0
IMPLOSION_NOVA_SCALE = 2.0
FEL_RING_SCALE = 2.0                   # stock SVEN 3769 is the same model at 2.0

# --- Stock rows this script reuses by id (--dry-run verifies them in the working copy) ---
STOCK_EFFECTS = {                      # SVEN id -> lowercase FileName
    54: "spells\\ice_precast_uber_head.mdx",
    126: "spells\\ice_precast_high_hand.mdx",
    272: "spells\\magic_precast_hand.mdx",
    287: "spells\\fire_precast_hand.mdx",
    715: "spells\\firenova_state.mdx",
    734: "spells\\arcaneexplosion_base.mdx",
    3252: "spells\\fel_flamecircleeffect.mdx",
}
VACUUM_SV = 965                        # source of SV 90853
VACUUM_CAST_KIT = 1004                 # BaseEffect 734 (ArcaneExplosion_Base)
VACUUM_STOCK_BASE_EFFECT = 734
SOUL_FUNNEL_KIT = 949                  # source of kit 90854
FEL_RING_SOURCE_EFFECT = 3252
FROST_SLOW_STATE_SV = 675              # its StateKit (3531) is SV 90856's whole look (a state-only visual)
INFERNO_SV = 4859
INFERNO_DROPPED = ("PrecastKit", "CastKit", "StateKit")

# --- Assets: (archive, path in the archive) ---
MODEL_NOVA = "nova_arcane_pink"
# The model's hard-coded texture names, in texture order (read from the Ascension M2; pinned by the test). Only the
# ones in NEW_TEXTURES ship: t_vfx_flare09 is stock and t_vfx_flar_blur_64 is already in patch-M.
MODEL_TEXTURES = ("t_vfx_flare09", "t_vfx_flar_blur_64", "8fx_shockwave_ringsolid_wave_reverse",
                  "starfield_pink_mod2x", "smoke_puffy_mask_blendadd22", "electric_liquid_purple_a_doublealpha")
NEW_TEXTURES = ("8fx_shockwave_ringsolid_wave_reverse", "starfield_pink_mod2x", "smoke_puffy_mask_blendadd22",
                "electric_liquid_purple_a_doublealpha")
SPELLS_ASSETS = [
    ("patch-N", f"SPELLS/{MODEL_NOVA}.m2"),
    ("patch-N", f"SPELLS/{MODEL_NOVA}00.skin"),
    *[("patch-N", f"SPELLS/{name}.blp") for name in NEW_TEXTURES],
]


def _asset_paths() -> list[Path]:
    return [SPELLS_DIR / Path(p).name for _, p in SPELLS_ASSETS]


def _effect_rows() -> list[tuple[int, str, str, float]]:
    """(id, name, FileName, scale) of every effect; AreaEffectSize 0 on all of them (a fixed size, not the radius)."""
    return [
        (EFFECT_ARCANE_GLOW_NOVA, "Arcane Glow Nova State", model_path(MODEL_NOVA), ARCANE_GLOW_NOVA_SCALE),
        (EFFECT_IMPLOSION_NOVA, "Implosion Nova", model_path(MODEL_NOVA), IMPLOSION_NOVA_SCALE),
        (EFFECT_FEL_RING, "Fel Rift Ring State", "Spells\\Fel_FlameCircleEffect.mdx", FEL_RING_SCALE),
    ]


def build_effect_name_rows() -> list[dict]:
    return [_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                 AreaEffectSize=0.0, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
            for id_, name, file_name, scale in _effect_rows()]


def build_kit_rows() -> list[dict]:
    """The six new kits, sorted by id: the three glows, the Implosion cast kit (a copy of kit 1004 with the violet
    base), the Siphoned Soul state (a copy of kit 949) and the fel ring state."""
    stock = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, {VACUUM_CAST_KIT, SOUL_FUNNEL_KIT})
    cast = dict(stock[VACUUM_CAST_KIT])
    if cast["BaseEffect"] != VACUUM_STOCK_BASE_EFFECT:
        raise SystemExit(f"stock kit {VACUUM_CAST_KIT} base effect is {cast['BaseEffect']}, expected "
                         f"{VACUUM_STOCK_BASE_EFFECT}")
    cast["ID"] = KIT_IMPLOSION_CAST
    cast["BaseEffect"] = EFFECT_IMPLOSION_NOVA
    soul = dict(stock[SOUL_FUNNEL_KIT])
    soul["ID"] = KIT_SIPHONED_SOUL
    rows = [
        _kit_row(KIT_FROST_GLOW, LeftHandEffect=126, RightHandEffect=126, HeadEffect=54),
        _kit_row(KIT_FIRE_GLOW, LeftHandEffect=287, RightHandEffect=287, BaseEffect=715),
        _kit_row(KIT_ARCANE_GLOW, LeftHandEffect=272, RightHandEffect=272, BaseEffect=EFFECT_ARCANE_GLOW_NOVA),
        cast,
        soul,
        _kit_row(KIT_FEL_RIFT_GROUND, BaseEffect=EFFECT_FEL_RING),
    ]
    return sorted(rows, key=lambda r: r["ID"])


def build_spellvisual_rows() -> list[dict]:
    stock = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, {VACUUM_SV, FROST_SLOW_STATE_SV, INFERNO_SV})
    implosion = dict(stock[VACUUM_SV])
    implosion["ID"] = SV_IMPLOSION_CAST
    implosion["CastKit"] = KIT_IMPLOSION_CAST
    inferno = dict(stock[INFERNO_SV])
    inferno["ID"] = SV_INFERNO_VISUAL
    for field in INFERNO_DROPPED:
        inferno[field] = 0
    rows = [
        _state_visual(SV_FROST_GLOW, KIT_FROST_GLOW),
        _state_visual(SV_FIRE_GLOW, KIT_FIRE_GLOW),
        _state_visual(SV_ARCANE_GLOW, KIT_ARCANE_GLOW),
        implosion,
        _state_visual(SV_SIPHONED_SOUL, KIT_SIPHONED_SOUL),
        _state_visual(SV_FEL_RIFT_GROUND, KIT_FEL_RIFT_GROUND),
        _state_visual(SV_FROST_BREATH_SLOW, stock[FROST_SLOW_STATE_SV]["StateKit"]),
        inferno,
    ]
    return sorted(rows, key=lambda r: r["ID"])


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/world_bosses_t1/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "world_bosses_t1" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("world_bosses_t1_visuals", path)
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
    return [f"{len(set(visuals.STOCK_SPELL_VISUALS))} stock + {len(set(visuals.SHIPPED_SPELL_VISUALS))} shipped "
            f"SpellVisual ids and {len(visuals.STOCK_CREATURE_DISPLAYS)} stock + "
            f"{len(visuals.SHIPPED_CREATURE_DISPLAYS)} shipped CreatureDisplayInfo ids exist (plus the stock kits "
            f"and effect models the rows reuse)"]


def check_no_collisions() -> None:
    """The ids this script mints must be free in the working copy or already equal to its own rows (a merge replaces
    rows silently, so a foreign row in the reserved block would be lost)."""
    for filename, table, builder in (
            ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows),
            ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows),
            ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows)):
        mine = {r["ID"]: r for r in builder()}
        for row in dbcfile.read_dbc(DBC_DIR / filename, table):
            if row["ID"] in mine and not _same_row(row, mine[row["ID"]]):
                raise SystemExit(f"{filename}: id {row['ID']} already holds a different row")
            if VISUAL_BLOCK["start"] <= row["ID"] <= VISUAL_BLOCK["end"] and row["ID"] not in mine:
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the world_bosses_t1 block")


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual only (Kit and EffectName are client-only). Range-deletes exactly the ids this
    script spans, so a rerun is idempotent."""
    built = _signed(build_spellvisual_rows())
    ids = [r["ID"] for r in built]
    return _table_block(dbcfmt.SPELLVISUAL, {"start": min(ids), "end": max(ids)}, built, []) + "\n"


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
        _check_block(rows, VISUAL_BLOCK, what)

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
