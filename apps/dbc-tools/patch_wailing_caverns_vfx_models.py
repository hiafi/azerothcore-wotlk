#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the Wailing Caverns build needs (Wailing Caverns build, WP V; handoff
.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.10 with the user rulings of s10 #25 to #27;
picks VISUALS-REPORT.md "Part 2: new rows"). Same shape as patch_dire_maul_vfx_models.py (whose helpers it shares), but
smaller: no Ascension asset ships, so there is no `--extract` and nothing to pack beyond the DBC rows (patch-M).
Every minted look has a stock fallback in source/npcs/wailing_caverns/_visuals.py (`*_ALT`).

ID blocks (ids.yaml reservation `wailing_caverns`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName 94050-94079. Used: SpellVisual 94050-94052; Kit 94050-94052 and
  EffectName 94050 and 94052 (the numbers equal the SpellVisual's).
- GameObjectDisplayInfo 90070-90074. Used: 90070 (the Thunderspine rod) and 90071 (the green portal).
- CreatureModelData / CreatureDisplayInfo 90990-90994: none minted. Ruling #26 B (amended): Kresh keeps the stock
  turtle (CDI 5126), so no Ascension Ancient Sea Turtle, no new display, no model info row, no `.anim` packing; the
  block stays reserved. Ruling #27 A (amended): the Fragment's red wisp is the stock CDI 20594 (WispRed, particle color
  350), so no row for that either.
- SoundEntries: none (the Wailing Caverns reservation holds none; every sound rides a stock kit).

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- SV 94050 Ancient Shell: a copy of the Shell Shield State (SV 7425, kit 6461, `ShellShield_State_Base` 4.0 x 7.1 x 6.1
  yd at scale 1) with the effect at scale 0.6, so the bubble fits a 4.4 yd turtle instead of a dome over the room
  (VR flag 8).
- SV 94051 Slam: a copy of Ground Slam (SV 8083: `ThunderClap_Cast_Base` ring, shake 6) whose precast plays anim 53 (a
  bog beast has 53 and 54, not the 118 of the stock precast) (VR "Verdan's Slam").
- SV 94052 Mist Breath: a copy of Poison Breath (SV 10683) whose breath cast is `acidcloudbreath` at scale 2 (the
  stock scale 1 reaches about 12 yd, the spec's cone 25 yd).
- GODI 90070 `WC_DruidOfTheThunderSpine` (2.4 x 0.9 x 3.6 yd) for the Lightning Rod; GODI 90071
  `Spells\\Creature_SpellPortal_Green` (1.6 x 5.0 x 4.2 yd), the Shared Dream's green portal as a game object. Both are
  stock models, geo boxes from the M2 bounds read from common-2.MPQ, no vmap collision.

SpellVisual and GameObjectDisplayInfo are server-loaded, so `--sql-out PATH` emits their overlays (SpellVisualKit and
SpellVisualEffectName are client-only).

Usage:
    cd apps/dbc-tools
    python3 patch_wailing_caverns_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_wailing_caverns_vfx_models.py --sql-out ../../data/sql/updates/pending_db_world/rev_<ts>.sql
then build_patch_m.py (patch-M.mpq carries the DBCs). The orchestrator runs the last two at deploy.
"""

from __future__ import annotations

import argparse
import importlib.util
from pathlib import Path

from lib import dbcfile, dbcfmt
from lib.sql_out import _table_block
from patch_dire_maul_vfx_models import _copy_visual
from patch_priest_vfx_models import DBC_DIR, NOFIELD, _kit_row, _merge, _row
from patch_uldaman_vfx_models import _check_block, _same_row, _signed, _stock

# Wailing Caverns blocks (ids.yaml `reservations: wailing_caverns:`).
VISUAL_BLOCK = {"start": 94050, "end": 94079}
DISPLAY_BLOCK = {"start": 90990, "end": 90994}
GODI_BLOCK = {"start": 90070, "end": 90074}

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_ANCIENT_SHELL = 94050
SV_VERDAN_SLAM = 94051
SV_MIST_BREATH = 94052

# --- SpellVisualKit ids ---
KIT_ANCIENT_SHELL = 94050
KIT_VERDAN_SLAM = 94051
KIT_MIST_BREATH = 94052

# --- SpellVisualEffectName ids (the slam rides stock effects) ---
EFFECT_ANCIENT_SHELL = 94050
EFFECT_MIST_BREATH = 94052

# --- GameObjectDisplayInfo ids ---
GODI_THUNDERSPINE = 90070
GODI_DREAM_PORTAL = 90071

# --- Scales (first guesses; tune in game, one number each) ---
ANCIENT_SHELL_SCALE = 0.6
MIST_BREATH_SCALE = 2.0

# --- Stock rows this script copies or reuses by id (--dry-run verifies them in the working copy) ---
STOCK_SV_SHELL = 7425                  # Shell Shield: State kit 6461 (BaseEffect 3471 ShellShield_State_Base)
STOCK_SV_SLAM = 8083                   # Ground Slam: precast kit 6908 (anim 118), cast kit 6909 (ring + shake 6)
STOCK_SV_BREATH = 10683                # Poison Breath: precast 726, cast 9830 (acidcloudbreath), impact 3031, state 221
KIT_SHELL_SOURCE = 6461
KIT_SLAM_PRECAST_SOURCE = 6908
KIT_BREATH_CAST_SOURCE = 9830
SLAM_PRECAST_ANIM = 53                 # the bog beast has 53 and 54 (VR); the stock precast anim 118 is not on it
STOCK_EFFECTS = {                      # SVEN id -> lowercase FileName
    3471: "spells\\shellshield_state_base.mdx",
    2979: "spells\\acidcloudbreath.mdx",
}
STOCK_SOURCE_VISUALS = (STOCK_SV_SHELL, STOCK_SV_SLAM, STOCK_SV_BREATH)
STOCK_SOURCE_KITS = (KIT_SHELL_SOURCE, KIT_SLAM_PRECAST_SOURCE, KIT_BREATH_CAST_SOURCE)

# GameObjectDisplayInfo: (id, ModelName as the stock rows spell it, geo box min xyz, max xyz). The boxes are the M2
# header bounding boxes read from common-2.MPQ (2.45 x 0.88 x 3.65 and 1.60 x 4.98 x 4.16 yd, VR "Wailing Caverns
# materials"; the portal's model file is SPELLS\Creature_SpellPortal_Green.m2).
GO_DISPLAYS = (
    (GODI_THUNDERSPINE,
     "World\\Kalimdor\\WailingCaverns\\PassiveDoodads\\FangDruids\\WC_DruidOfTheThunderSpine.mdx",
     (-1.2208, -0.1500, -0.0590), (1.2318, 0.7322, 3.5938)),
    (GODI_DREAM_PORTAL, "Spells\\Creature_SpellPortal_Green.mdx",
     (-0.7993, -2.5327, -0.1705), (0.7994, 2.4474, 3.9922)),
)

# --- Rows ---


def build_effect_name_rows() -> list[dict]:
    """The two scaled copies of stock effects; AreaEffectSize as the stock rows carry it (1.0 for the shell, 0 for the
    breath)."""
    return [
        _row(dbcfmt.SPELLVISUALEFFECTNAME, EFFECT_ANCIENT_SHELL, Name="Ancient Shell (Custom)",
             FileName="Spells\\ShellShield_State_Base.mdx", AreaEffectSize=1.0, Scale=ANCIENT_SHELL_SCALE,
             MinAllowedScale=0.01, MaxAllowedScale=100.0),
        _row(dbcfmt.SPELLVISUALEFFECTNAME, EFFECT_MIST_BREATH, Name="Mist Breath (Custom)",
             FileName="spells\\acidcloudbreath.mdx", AreaEffectSize=0.0, Scale=MIST_BREATH_SCALE,
             MinAllowedScale=0.01, MaxAllowedScale=100.0),
    ]


def build_kit_rows() -> list[dict]:
    """The shell State (kit 6461 with the scaled effect), the slam precast (anim 53 only) and the breath cast (kit
    9830 with the scaled effect)."""
    stock = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, set(STOCK_SOURCE_KITS))
    shell = dict(stock[KIT_SHELL_SOURCE])
    shell.update(ID=KIT_ANCIENT_SHELL, BaseEffect=EFFECT_ANCIENT_SHELL)
    breath = dict(stock[KIT_BREATH_CAST_SOURCE])
    breath.update(ID=KIT_MIST_BREATH, BreathEffect=EFFECT_MIST_BREATH)
    slam = _kit_row(KIT_VERDAN_SLAM, AnimID=SLAM_PRECAST_ANIM)
    return sorted([shell, slam, breath], key=lambda r: r["ID"])


def build_spellvisual_rows() -> list[dict]:
    stock = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(STOCK_SOURCE_VISUALS))
    return [
        _copy_visual(stock[STOCK_SV_SHELL], SV_ANCIENT_SHELL, StateKit=KIT_ANCIENT_SHELL),
        _copy_visual(stock[STOCK_SV_SLAM], SV_VERDAN_SLAM, PrecastKit=KIT_VERDAN_SLAM),
        _copy_visual(stock[STOCK_SV_BREATH], SV_MIST_BREATH, CastKit=KIT_MIST_BREATH),
    ]


def build_gameobject_display_rows() -> list[dict]:
    rows = []
    for id_, name, (min_x, min_y, min_z), (max_x, max_y, max_z) in GO_DISPLAYS:
        rows.append(_row(dbcfmt.GAMEOBJECTDISPLAYINFO, id_, ModelName=name, GeoBoxMinX=min_x, GeoBoxMinY=min_y,
                         GeoBoxMinZ=min_z, GeoBoxMaxX=max_x, GeoBoxMaxY=max_y, GeoBoxMaxZ=max_z))
    return sorted(rows, key=lambda r: r["ID"])


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/wailing_caverns/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "wailing_caverns" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("wailing_caverns_visuals", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check_stock_ids() -> list[str]:
    """Confirms every stock or shipped id `_visuals.py` names (and the stock rows this script copies) exists in the
    working copy; returns one-line notes."""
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
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} GameObjectDisplayInfo ids exist (plus the stock source kits "
            f"and effects the rows copy)"]


_BUILDERS = (
    ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows, VISUAL_BLOCK),
    ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows, VISUAL_BLOCK),
    ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows, VISUAL_BLOCK),
    ("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO, build_gameobject_display_rows, GODI_BLOCK),
)
# Reserved but unused (ruling #26 B amended): a foreign row in the display block would still be a collision.
_RESERVED_ONLY = (
    ("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, DISPLAY_BLOCK),
    ("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, DISPLAY_BLOCK),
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
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the wailing_caverns block")
    for filename, table, block in _RESERVED_ONLY:
        for row in dbcfile.read_dbc(DBC_DIR / filename, table):
            if block["start"] <= row["ID"] <= block["end"]:
                raise SystemExit(f"{filename}: row {row['ID']} inside the unused wailing_caverns display block")


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual and GameObjectDisplayInfo (the kit and effect tables are client-only; no
    creature display is minted, so no creature_model_info row either). Range-deletes exactly the ids this script
    spans, so a rerun is idempotent."""
    blocks = []
    for table, builder in ((dbcfmt.SPELLVISUAL, build_spellvisual_rows),
                           (dbcfmt.GAMEOBJECTDISPLAYINFO, build_gameobject_display_rows)):
        built = _signed(builder())
        built_ids = [r["ID"] for r in built]
        blocks.append(_table_block(table, {"start": min(built_ids), "end": max(built_ids)}, built, []))
    return "\n\n".join(blocks) + "\n"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sql-out", type=Path, default=None,
                        help="Write the matching server-side SQL migration to this path (see module docstring).")
    parser.add_argument("--dry-run", action="store_true",
                        help="Print the rows, the stock-id checks and the SQL; write nothing.")
    args = parser.parse_args()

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
