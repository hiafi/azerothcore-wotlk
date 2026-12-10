#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the Razorfen Kraul build needs (Razorfen Kraul build, WP V; handoff
.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.10 with the user rulings of s7.4 #26 A and #27 A;
picks VISUALS-REPORT.md "Part 2: new rows"). Same shape as patch_wailing_caverns_vfx_models.py (whose helpers it
shares): DBC rows only, no Ascension asset, no `--extract`; patch-M carries the DBCs. Every minted look has a stock or
shipped fallback in source/npcs/razorfen_kraul/_visuals.py (`*_FALLBACK`).

ID blocks (ids.yaml reservation `razorfen_kraul`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName 94080-94109. Used: SpellVisual 94080-94083; Kit 94080-94083;
  EffectName 94081 and 94083 (the numbers equal the SpellVisual's; the vial's missile rides stock EffectName 6042).
  94084-94092 (the optional rows of VR Part 2) are NOT minted: the shipped fallbacks stand until the playtest says
  otherwise.
- CreatureModelData / CreatureDisplayInfo 90995-90999: none minted (ruling #26 A: no Ascension skull banner or quilboar
  totem). GameObjectDisplayInfo and SoundEntries: none (stock GODI and sound kits).

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- SV 94080 Phlogiston Vial: a copy of Slime Puddle (SV 14859: thrown lab bottle, arc 2024, no pose change) whose
  missile is the ORANGE bottle (EN 6042, `Icecrown_LabBottle_02`, scale 2) and whose cast kit is anim 53 plus the
  throw sound 7140, with no impact puff (the lasting half is SV 94081). Roogug's Pour.
- SV 94081 Slick Area (PersistentAreaKit) and SV 94082 Slick State (StateKit): the amber `goo_flow_stateyellow` quad at
  scale 0.2092 (the quad is 47.8 yd, so a 10 yd diameter, a 5 yd radius), copies of the Deadmines goo rows SV 90342 /
  90343. Roogug's unlit slick (area form for a dynamic object, State form for a stalker).
- SV 94083 Belch 20: a copy of Fire Brew belch (SV 10940) whose breath effect is `FlameBreath` at scale 1.6 (reach
  about 20 yd; the stock kit is scale 0.5, a 6 yd puff) and whose cast anim is 53, belch sound 11880 kept. Phlogiston
  Belch.

SpellVisual is server-loaded, so `--sql-out PATH` emits its overlay (SpellVisualKit and SpellVisualEffectName are
client-only).

The working-copy DBFilesClient is read from `--dbc-dir PATH` (or the RFK_VFX_DBC_DIR environment variable); the
default is this checkout's var/model-visual-dbc/DBFilesClient. A dungeon build points it at a writable scratch copy,
never at the shared checkout's.

Usage:
    cd apps/dbc-tools
    python3 patch_razorfen_kraul_vfx_models.py --dbc-dir SCRATCH/DBFilesClient --dry-run   # rows + checks + SQL
    python3 patch_razorfen_kraul_vfx_models.py --sql-out ../../data/sql/updates/pending_db_world/rev_<ts>.sql
then build_patch_m.py (patch-M.mpq carries the DBCs). The orchestrator runs the last two at deploy.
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
from patch_priest_vfx_models import DBC_DIR, NOFIELD, _merge, _row
from patch_uldaman_vfx_models import _check_block, _same_row, _signed, _stock

# Razorfen Kraul blocks (ids.yaml `reservations: razorfen_kraul:`).
VISUAL_BLOCK = {"start": 94080, "end": 94109}
DISPLAY_BLOCK = {"start": 90995, "end": 90999}

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_PHLOGISTON_VIAL = 94080
SV_SLICK_AREA = 94081
SV_SLICK_STATE = 94082
SV_BELCH_20 = 94083

# --- SpellVisualKit ids ---
KIT_PHLOGISTON_VIAL = 94080
KIT_SLICK_AREA = 94081
KIT_SLICK_STATE = 94082
KIT_BELCH_20 = 94083

# --- SpellVisualEffectName ids (the vial's missile is stock EN 6042) ---
EFFECT_SLICK = 94081
EFFECT_BELCH_20 = 94083

# --- Scales and anims (first guesses; tune in game, one number each) ---
SLICK_SCALE = 0.2092                    # goo_flow_stateyellow quad 47.8 yd: 10 yd diameter, a 5 yd radius
BELCH_SCALE = 1.6                       # FlameBreath: emitter reach x -0.3 to 12.5 at scale 1, about 20 yd at 1.6
VIAL_ANIM = 53                          # the quilboar's throw / cast pose (every quilboar model has 53)
BELCH_ANIM = 53
VIAL_MISSILE_EFFECT = 6042              # stock "Orange Bottle (Potion)" Icecrown_LabBottle_02 at scale 2

# --- Stock rows this script copies or reuses by id (--dry-run verifies them in the working copy) ---
STOCK_SV_VIAL = 14859                   # Slime Puddle: cast kit 13706 (anim 107, sound 7140), EN 6040, impact 13708
STOCK_SV_SLICK_AREA = 90342             # Deadmines goo: PersistentAreaKit 90342 (WorldEffect 90341)
STOCK_SV_SLICK_STATE = 90343            # Deadmines goo: StateKit 90343 (BaseEffect 90341)
STOCK_SV_BELCH = 10940                  # Fire Brew belch: cast kit 10091 (anim 64, BreathEffect 4169, sound 11880)
KIT_VIAL_SOURCE = 13706
KIT_SLICK_AREA_SOURCE = 90342
KIT_SLICK_STATE_SOURCE = 90343
KIT_BELCH_SOURCE = 10091
STOCK_EFFECTS = {                       # SVEN id -> lowercase FileName
    6042: "world\\expansion02\\doodads\\icecrown\\lab items\\icecrown_labbottle_02.mdx",
    1345: "spells\\flamebreath.mdx",
}
STOCK_SOURCE_VISUALS = (STOCK_SV_VIAL, STOCK_SV_SLICK_AREA, STOCK_SV_SLICK_STATE, STOCK_SV_BELCH)
STOCK_SOURCE_KITS = (KIT_VIAL_SOURCE, KIT_SLICK_AREA_SOURCE, KIT_SLICK_STATE_SOURCE, KIT_BELCH_SOURCE)

# --- Rows ---


def use_dbc_dir(path: Path) -> None:
    """Points this script and the shared helpers at another DBFilesClient (a writable scratch copy)."""
    global DBC_DIR
    DBC_DIR = Path(path)
    _uldaman.DBC_DIR = DBC_DIR


def build_effect_name_rows() -> list[dict]:
    """The two scaled effects: the amber goo quad and the 1.6 flame breath."""
    return [
        _row(dbcfmt.SPELLVISUALEFFECTNAME, EFFECT_SLICK, Name="Phlogiston Slick 5 yd (Custom)",
             FileName="SPELLS\\goo_flow_stateyellow.mdx", Scale=SLICK_SCALE, MinAllowedScale=0.01,
             MaxAllowedScale=100.0),
        _row(dbcfmt.SPELLVISUALEFFECTNAME, EFFECT_BELCH_20, Name="Phlogiston Belch 20 yd (Custom)",
             FileName="Spells\\FlameBreath.mdx", AreaEffectSize=1.0, Scale=BELCH_SCALE, MinAllowedScale=0.01,
             MaxAllowedScale=100.0),
    ]


def build_kit_rows() -> list[dict]:
    """The vial's cast (kit 13706 with the quilboar's anim), the two slick kits (stock goo kits on the amber effect)
    and the belch cast (kit 10091 with the scaled breath and anim 53)."""
    stock = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, set(STOCK_SOURCE_KITS))
    vial = dict(stock[KIT_VIAL_SOURCE])
    vial.update(ID=KIT_PHLOGISTON_VIAL, AnimID=VIAL_ANIM)
    area = dict(stock[KIT_SLICK_AREA_SOURCE])
    area.update(ID=KIT_SLICK_AREA, WorldEffect=EFFECT_SLICK)
    state = dict(stock[KIT_SLICK_STATE_SOURCE])
    state.update(ID=KIT_SLICK_STATE, BaseEffect=EFFECT_SLICK)
    belch = dict(stock[KIT_BELCH_SOURCE])
    belch.update(ID=KIT_BELCH_20, AnimID=BELCH_ANIM, BreathEffect=EFFECT_BELCH_20)
    return sorted([vial, area, state, belch], key=lambda r: r["ID"])


def build_spellvisual_rows() -> list[dict]:
    stock = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(STOCK_SOURCE_VISUALS))
    return [
        _copy_visual(stock[STOCK_SV_VIAL], SV_PHLOGISTON_VIAL, CastKit=KIT_PHLOGISTON_VIAL,
                     MissileModel=VIAL_MISSILE_EFFECT, ImpactAreaKit=0),
        _copy_visual(stock[STOCK_SV_SLICK_AREA], SV_SLICK_AREA, PersistentAreaKit=KIT_SLICK_AREA),
        _copy_visual(stock[STOCK_SV_SLICK_STATE], SV_SLICK_STATE, StateKit=KIT_SLICK_STATE),
        _copy_visual(stock[STOCK_SV_BELCH], SV_BELCH_20, CastKit=KIT_BELCH_20),
    ]


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/razorfen_kraul/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "razorfen_kraul" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("razorfen_kraul_visuals", path)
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
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} GameObjectDisplayInfo ids exist (plus the stock source kits "
            f"and effects the rows copy)"]


_BUILDERS = (
    ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows, VISUAL_BLOCK),
    ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows, VISUAL_BLOCK),
    ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows, VISUAL_BLOCK),
)
# Reserved but unused (ruling #26 A): a foreign row in the display block would still be a collision.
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
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the razorfen_kraul block")
    for filename, table, block in _RESERVED_ONLY:
        for row in dbcfile.read_dbc(DBC_DIR / filename, table):
            if block["start"] <= row["ID"] <= block["end"]:
                raise SystemExit(f"{filename}: row {row['ID']} inside the unused razorfen_kraul display block")


def build_pending_sql() -> str:
    """Server-side overlay: SpellVisual only (the kit and effect tables are client-only; no creature or game object
    display is minted). Range-deletes exactly the ids this script spans, so a rerun is idempotent."""
    built = _signed(build_spellvisual_rows())
    built_ids = [r["ID"] for r in built]
    return _table_block(dbcfmt.SPELLVISUAL, {"start": min(built_ids), "end": max(built_ids)}, built, []) + "\n"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sql-out", type=Path, default=None,
                        help="Write the matching server-side SQL migration to this path (see module docstring).")
    parser.add_argument("--dry-run", action="store_true",
                        help="Print the rows, the stock-id checks and the SQL; write nothing.")
    parser.add_argument("--dbc-dir", type=Path, default=None,
                        help="DBFilesClient to read (a writable scratch copy); default RFK_VFX_DBC_DIR, then the "
                             "checkout's var/model-visual-dbc/DBFilesClient.")
    args = parser.parse_args()
    chosen = args.dbc_dir or (Path(os.environ["RFK_VFX_DBC_DIR"]) if os.environ.get("RFK_VFX_DBC_DIR") else None)
    if chosen:
        use_dbc_dir(chosen)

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
