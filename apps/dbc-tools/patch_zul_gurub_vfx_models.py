#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the Zul'Gurub raid build needs (Zul'Gurub build, WP V; handoff
.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.10, picks VISUALS-REPORT.md "Part 2: new rows", rulings
s7 #25 to #28, Df-24 to Df-26). Same shape as patch_world_bosses_vfx_models.py and patch_uldaman_vfx_models.py (whose
helpers it shares). None of the rows is required: every look has a stock or shipped fallback in
source/npcs/zul_gurub/_visuals.py (`*_FALLBACK`).

ID blocks (ids.yaml reservation `zul_gurub`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName 90900-90949. Used: SpellVisual 90900-90905; Kit 90900-90905;
  EffectName 90900 only.
- CreatureModelData / CreatureDisplayInfo 90920-90949. Used: CreatureDisplayInfo 90920-90929; CreatureModelData 90927
  (the void disc; the others share the stock model rows).
- GameObjectDisplayInfo 90085-90094 and SoundEntries 90171-90180 stay unused reserves (every altar, egg and cocoon is a
  stock display).

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- SV 90900 Liquid Fire 6 yd: a StateKit with SVEN 90900, SPELLS\\flamezone at scale 1.65 (the Stratholme rungs are 3.7
  yd per scale: 10 yd at 2.7, 8 yd at 2.2) on the base. Fallback SV 90508 (8 yd) or SV 90608 (lava 6 yd).
- SV 90901 / 90902 red and purple ghost auras: a StateKit with the stock RedGhost_state (SVEN 3034) / PurpleGhost_state
  (SVEN 3318) on the base. Fallback SV 886.
- SV 90903 / 90904 / 90905 the three Marks: a StateKit with CatMark_Red / Blue / Green (SVEN 6519 / 6544 / 6495) over
  the head. Fallback SV 7262, the white Mark.
- CDI 90920-90923 spirit copies of the Venoxis, Thekal, Lor'Khan and Zath displays at CreatureModelAlpha 128 (the
  Scarlet Monastery spectre precedent: the model, the extended display and the textures stay the base's).
- CDI 90924 / 90925 the two hard mode tigers: TigonMale (stock model row 2091) with the skins Sha'keerSkinTan and
  CATMANSKIN_BLACK at row scales 2.3 and 2.0.
- CDI 90926 Arlokk's shadow clone: TigonFemale (stock model row 2131), black skin, alpha 128, row scale 1.5.
- CDI 90927 + CMD 90927 the void disc: the Ascension `target_void_state_projected` quad (9.6 yd across, scale radius /
  4.8) for Hakkar's spoiled pool. The one Ascension asset (patch-N archive): the model, its skin and `targetarea_voida`
  (`targetarea_everybase` is already in the working copy).
- CDI 90928 Hir'eek's shade: a copy of the Jeklik bat display at alpha 128.
- CDI 90929 Arlokk's troll form: a copy of CDI 15218 with its own model info 0.43 / 2.1 (the stock row carries the
  panther's 2 / 5, Df-26).

creature_model_info (server only), in the same SQL right after the display rows (RB-10: a display without its model
info never spawns): one row per minted display, and a plain UPDATE of radius and reach for the stock boss-form displays
whose rows are 0 / 0 or have no reach today (VR flag 11, Df-26) and that only Zul'Gurub creatures wear: the bat 15191,
spider 15226, tiger 14792, panther 15013, the Lasher illusion 15296 and Wushoolay 15269. The snake 15102, the cobra
14558 and the Spectral Tiger 28871 keep their stock 0 / 0 rows: other creatures wear them (Muddled Prophet of Sseratus
28151, Serpent 18740, the tameable Gondria 33776; R-INST m3). Values are AT OBJECT SCALE 1 (see _visuals.py "SCALES");
the genders are the live rows' own and are not written.

SpellVisual, CreatureModelData and CreatureDisplayInfo are server-loaded, so `--sql-out PATH` emits their overlays
(SpellVisualKit and SpellVisualEffectName are client-only). No stock display is edited in the DBCs.

Assets (gitignored working copies; `--extract` pulls them from the read-only Ascension backup into
var/model-visual-dbc/SPELLS/, where build_patch_m.py packs them into patch-M): `target_void_state_projected.m2`, its
skin and `targetarea_voida.blp`. If an Ascension file is missing in the backup, --extract stops with its name; the
void disc has a shipped fallback (SV 90605) and the boss file wires it with one constant.

Usage:
    cd apps/dbc-tools
    python3 patch_zul_gurub_vfx_models.py --extract     # once: pull the Ascension assets
    python3 patch_zul_gurub_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_zul_gurub_vfx_models.py --sql-out ../../data/sql/updates/pending_db_world/rev_<ts>.sql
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
from patch_rogue_vfx_models import ASCENSION_DATA, SPELLS_DIR, _extract_one
from patch_uldaman_vfx_models import _check_block, _flat_model_row, _same_row, _signed, _state_visual, _stock

# Zul'Gurub blocks (ids.yaml `reservations: zul_gurub:`).
VISUAL_BLOCK = {"start": 90900, "end": 90949}
DISPLAY_BLOCK = {"start": 90920, "end": 90949}

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_LIQUID_FIRE_6 = 90900
SV_GHOST_AURA_RED = 90901
SV_GHOST_AURA_PURPLE = 90902
SV_CAT_MARK_RED = 90903
SV_CAT_MARK_BLUE = 90904
SV_CAT_MARK_GREEN = 90905

# --- SpellVisualKit ids ---
KIT_LIQUID_FIRE_6 = 90900
KIT_GHOST_AURA_RED = 90901
KIT_GHOST_AURA_PURPLE = 90902
KIT_CAT_MARK_RED = 90903
KIT_CAT_MARK_BLUE = 90904
KIT_CAT_MARK_GREEN = 90905

# --- SpellVisualEffectName ids ---
EFFECT_LIQUID_FIRE_6 = 90900

# --- CreatureDisplayInfo / CreatureModelData ids ---
CDI_SPIRIT_VENOXIS = 90920
CDI_SPIRIT_THEKAL = 90921
CDI_SPIRIT_LORKHAN = 90922
CDI_SPIRIT_ZATH = 90923
CDI_LORKHAN_TIGER = 90924
CDI_ZATH_TIGER = 90925
CDI_ARLOKK_CLONE = 90926
CDI_VOID_DISC = 90927
CDI_HIREEK_SHADE = 90928
CDI_ARLOKK_TROLL = 90929
CMD_VOID_DISC = 90927

# --- Scales (first guesses; tune in game, one number each) ---
FLAMEZONE_6_SCALE = 1.65               # 6 / 3.7: the Stratholme flamezone is 3.7 yd of radius per scale 1
SPIRIT_ALPHA = 128                     # CreatureModelAlpha of every spirit and shade copy (the SM spectre precedent)

# --- Stock rows this script reuses by id (--dry-run verifies them in the working copy) ---
STOCK_EFFECTS = {                      # SVEN id -> lowercase FileName
    3034: "spells\\redghost_state.mdx",
    3318: "spells\\purpleghost_state.mdx",
    6495: "spells\\catmark_green.mdx",
    6519: "spells\\catmark_red.mdx",
    6544: "spells\\catmark_blue.mdx",
}
MODEL_FLAMEZONE = "flamezone"          # the Stratholme rows' model (SPELLS\\flamezone.mdx)
MODEL_VOID_DISC = "target_void_state_projected"
MODEL_TEXTURES_VOID = ("targetarea_voida", "targetarea_everybase")   # in the model's own texture order

# Display copies: (new CDI, stock CDI it copies, field overrides).
SPIRIT_COPIES = (
    (CDI_SPIRIT_VENOXIS, 15217, {"CreatureModelAlpha": SPIRIT_ALPHA}),
    (CDI_SPIRIT_THEKAL, 15216, {"CreatureModelAlpha": SPIRIT_ALPHA}),
    (CDI_SPIRIT_LORKHAN, 11219, {"CreatureModelAlpha": SPIRIT_ALPHA}),
    (CDI_SPIRIT_ZATH, 11189, {"CreatureModelAlpha": SPIRIT_ALPHA}),
    (CDI_HIREEK_SHADE, 15191, {"CreatureModelAlpha": SPIRIT_ALPHA}),
)
TIGER_COPIES = (
    (CDI_LORKHAN_TIGER, 14792, {"TextureVariation_1": "Sha'keerSkinTan", "CreatureModelScale": 2.3}),
    (CDI_ZATH_TIGER, 14792, {"TextureVariation_1": "CATMANSKIN_BLACK", "CreatureModelScale": 2.0}),
    (CDI_ARLOKK_CLONE, 15013, {"CreatureModelAlpha": SPIRIT_ALPHA, "CreatureModelScale": 1.5}),
)
TROLL_COPIES = ((CDI_ARLOKK_TROLL, 15218, {}),)
DISPLAY_COPIES = (*SPIRIT_COPIES, *TIGER_COPIES, *TROLL_COPIES)
STOCK_DISPLAY_SOURCES = tuple(sorted({src for _, src, _ in DISPLAY_COPIES}))
TIGON_MALE_MODEL = 2091                # the stock CreatureModelData rows the tiger copies share
TIGON_FEMALE_MODEL = 2131

# creature_model_info (DisplayID, BoundingRadius, CombatReach, Gender, DisplayID_Other_Gender). Radius and reach are AT
# OBJECT SCALE 1 (the core multiplies by the object scale; the cobra at Hethiss's 2.0 is 3.0 / 5.0). Troll forms use
# the stock troll ratios (0.306 / 1.5 per scale; a x1.4 troll is 0.4284 / 2.1); the other forms are guesses from the
# measured mesh bounds (VISUALS-REPORT "Boss models") on the scale of the shipped form rows, tuned in game.
NEW_MODEL_INFO = (
    (CDI_SPIRIT_VENOXIS, 0.4284, 2.1, 0, 0),
    (CDI_SPIRIT_THEKAL, 0.4284, 2.1, 0, 0),
    (CDI_SPIRIT_LORKHAN, 0.3672, 1.8, 1, 0),
    (CDI_SPIRIT_ZATH, 0.3672, 1.8, 0, 0),
    (CDI_LORKHAN_TIGER, 1.5, 2.9, 0, 0),
    (CDI_ZATH_TIGER, 1.3, 2.6, 0, 0),
    (CDI_ARLOKK_CLONE, 1.0, 2.0, 1, 0),
    (CDI_VOID_DISC, 0.5, 0.5, 2, 0),
    (CDI_HIREEK_SHADE, 1.5, 3.5, 1, 0),
    (CDI_ARLOKK_TROLL, 0.43, 2.1, 1, 0),
)
# Stock displays whose live rows are 0 / 0 (or reach 0) and that only Zul'Gurub creatures wear (live
# creature_template_model, 2026-12-04): a plain UPDATE of radius and reach keeps the live gender columns. 14558 (Serpent
# 18740), 15102 (Muddled Prophet of Sseratus 28151) and 28871 (Gondria 33776, tameable) are shared with the open world,
# so they stay stock (R-INST m3).
STOCK_MODEL_INFO = (
    (14792, 1.6, 3.0, 0, 0),           # Thekal's tiger x2.5
    (15013, 1.3, 2.6, 1, 0),           # Arlokk's panther x2
    (15191, 1.5, 3.5, 1, 0),           # Jeklik's bat x2
    (15226, 2.2, 5.0, 1, 0),           # Mar'li's spider x2
    (15269, 0.612, 3.0, 0, 0),         # Wushoolay, a troll x2.0 (the reach was 0)
    (15296, 1.5, 3.0, 2, 0),           # the Lasher illusion
)
SHARED_STOCK_DISPLAYS = (14558, 15102, 28871)   # never written here (worn outside Zul'Gurub)

# --- Assets: (archive, path in the archive) ---
SPELLS_ASSETS = [
    ("patch-N", f"SPELLS/{MODEL_VOID_DISC}.m2"),
    ("patch-N", f"SPELLS/{MODEL_VOID_DISC}00.skin"),
    ("patch-N", "SPELLS/targetarea_voida.blp"),
]
EXISTING_TEXTURES = ("targetarea_everybase",)   # the nature disc shipped it already (patch_gnomeregan_vfx_models.py)


def _asset_paths() -> list[Path]:
    return [SPELLS_DIR / Path(p).name for _, p in SPELLS_ASSETS]


def _effect_rows() -> list[tuple[int, str, str, float]]:
    """(id, name, FileName, scale) of every effect; AreaEffectSize 0 on all of them (a fixed size, not the radius)."""
    return [(EFFECT_LIQUID_FIRE_6, "Liquid Fire 6 yd", model_path(MODEL_FLAMEZONE), FLAMEZONE_6_SCALE)]


def build_effect_name_rows() -> list[dict]:
    return [_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                 AreaEffectSize=0.0, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
            for id_, name, file_name, scale in _effect_rows()]


def build_kit_rows() -> list[dict]:
    """The six new kits, sorted by id: the Liquid Fire zone, the two ghost auras and the three Marks (every one a
    single effect on the base or the head)."""
    rows = [
        _kit_row(KIT_LIQUID_FIRE_6, BaseEffect=EFFECT_LIQUID_FIRE_6),
        _kit_row(KIT_GHOST_AURA_RED, BaseEffect=3034),
        _kit_row(KIT_GHOST_AURA_PURPLE, BaseEffect=3318),
        _kit_row(KIT_CAT_MARK_RED, HeadEffect=6519),
        _kit_row(KIT_CAT_MARK_BLUE, HeadEffect=6544),
        _kit_row(KIT_CAT_MARK_GREEN, HeadEffect=6495),
    ]
    return sorted(rows, key=lambda r: r["ID"])


def build_spellvisual_rows() -> list[dict]:
    rows = [_state_visual(SV_LIQUID_FIRE_6, KIT_LIQUID_FIRE_6),
            _state_visual(SV_GHOST_AURA_RED, KIT_GHOST_AURA_RED),
            _state_visual(SV_GHOST_AURA_PURPLE, KIT_GHOST_AURA_PURPLE),
            _state_visual(SV_CAT_MARK_RED, KIT_CAT_MARK_RED),
            _state_visual(SV_CAT_MARK_BLUE, KIT_CAT_MARK_BLUE),
            _state_visual(SV_CAT_MARK_GREEN, KIT_CAT_MARK_GREEN)]
    return sorted(rows, key=lambda r: r["ID"])


def build_creature_model_rows() -> list[dict]:
    """CreatureModelData: only the void disc (a flat quad used as a creature model, Flags / SizeClass / BloodID as the
    proven-live marker rows, no collision box). Every other display shares a stock model row."""
    return [_flat_model_row(CMD_VOID_DISC, MODEL_VOID_DISC)]


def build_creature_display_rows() -> list[dict]:
    """The ten displays: the copies of stock rows (model, extended display and textures stay the base's unless the
    override names them) and the void disc (model scale 1.0: the creature scale carries the radius, scale = r / 4.8)."""
    stock = _stock("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, set(STOCK_DISPLAY_SOURCES))
    rows = []
    for cdi, src, overrides in DISPLAY_COPIES:
        row = dict(stock[src])
        row["ID"] = cdi
        row.update(overrides)
        rows.append(row)
    rows.append(_row(dbcfmt.CREATUREDISPLAYINFO, CDI_VOID_DISC, ModelID=CMD_VOID_DISC, CreatureModelScale=1.0,
                     CreatureModelAlpha=255, BloodLevel=1))
    return sorted(rows, key=lambda r: r["ID"])


def build_creature_model_info_sql() -> str:
    """The `creature_model_info` rows: the ten minted displays (idempotent: deletes exactly its ids first), then one
    plain UPDATE of radius and reach per stock form display (their live rows exist; a fresh database has them too)."""
    shared = {d for d, *_ in STOCK_MODEL_INFO} & set(SHARED_STOCK_DISPLAYS)
    if shared:
        raise SystemExit(f"creature_model_info: displays worn outside Zul'Gurub must stay stock: {sorted(shared)}")
    ids = ", ".join(str(row[0]) for row in sorted(NEW_MODEL_INFO))
    values = ",\n".join(f"({d}, {radius}, {reach}, {gender}, {other})"
                        for d, radius, reach, gender, other in sorted(NEW_MODEL_INFO))
    columns = "(`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, `DisplayID_Other_Gender`)"
    updates = [f"UPDATE `creature_model_info` SET `BoundingRadius` = {radius}, `CombatReach` = {reach} "
               f"WHERE `DisplayID` = {d};"
               for d, radius, reach, _gender, _other in sorted(STOCK_MODEL_INFO)]
    return "\n".join([
        f"DELETE FROM `creature_model_info` WHERE `DisplayID` IN ({ids});",
        f"INSERT INTO `creature_model_info` {columns} VALUES\n{values};",
        "",
        *updates,
    ])


# --- Checks -----------------------------------------------------------------------------------------------------------


def _load_visuals():
    """source/npcs/zul_gurub/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "zul_gurub" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("zul_gurub_visuals", path)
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
           set(visuals.STOCK_CREATURE_DISPLAYS) | set(visuals.SHIPPED_CREATURE_DISPLAYS)
           | {d for d, *_ in STOCK_MODEL_INFO})
    _stock("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO, set(visuals.STOCK_GAMEOBJECT_DISPLAYS))
    models = _stock("CreatureModelData.dbc", dbcfmt.CREATUREMODELDATA, {TIGON_MALE_MODEL, TIGON_FEMALE_MODEL})
    if "tigonmale" not in models[TIGON_MALE_MODEL]["ModelName"].lower() or \
            "tigonfemale" not in models[TIGON_FEMALE_MODEL]["ModelName"].lower():
        raise SystemExit("stock model rows 2091 / 2131 are not the Tigon male / female")
    sources = _stock("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, set(STOCK_DISPLAY_SOURCES))
    for cdi, src, _ in TIGER_COPIES:
        want = TIGON_FEMALE_MODEL if src == 15013 else TIGON_MALE_MODEL
        if sources[src]["ModelID"] != want:
            raise SystemExit(f"stock display {src} (copied as {cdi}) is not on model row {want}")
    return [f"{len(set(visuals.STOCK_SPELL_VISUALS))} stock + {len(set(visuals.SHIPPED_SPELL_VISUALS))} shipped "
            f"SpellVisual ids, {len(visuals.STOCK_CREATURE_DISPLAYS)} stock + "
            f"{len(visuals.SHIPPED_CREATURE_DISPLAYS)} shipped CreatureDisplayInfo ids and "
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} GameObjectDisplayInfo ids exist (plus the stock kits, effect "
            f"models, Tigon model rows and the {len(STOCK_DISPLAY_SOURCES)} copied display rows the rows reuse)"]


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
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the zul_gurub block")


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
