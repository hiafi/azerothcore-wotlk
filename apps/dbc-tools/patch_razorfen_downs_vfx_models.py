#!/usr/bin/env python3
"""
One-off DBC content patch: the client visuals the Razorfen Downs build needs (Razorfen Downs build, WP V; handoff
.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.10 with the user rulings of s7 #31 A, #37 A and
the VISUALS-REPORT.md picks). Same shape as patch_blackfathom_deeps_vfx_models.py (whose helpers it shares). Looks that
have a stock or shipped fallback name it in source/npcs/razorfen_downs/_visuals.py (`*_FALLBACK`).

Boundary (RB-111): this script reads the working-copy DBCs, writes only (a) those working-copy DBCs (gitignored,
var/model-visual-dbc/) and (b) the SQL file named by --sql-out / --sql-only. No database, no secret, no docker, no
server, no asset (every model is stock).

ID blocks (ids.yaml reservation `razorfen_downs`):
- SpellVisual / SpellVisualKit / SpellVisualEffectName / SpellVisualKitModelAttach 94140-94169. Used: SpellVisual
  94140-94151 and 94153; Kit, EffectName and ModelAttach only where a row needs one (the numbers equal the
  SpellVisual's). 94152 (Frenzy State, optional) is not minted: the stock SV 870 is the pick. 94152 and 94154-94169
  stay free.
- CreatureModelData / CreatureDisplayInfo 90400-90419: none minted (every wave unit is a stock display; the end NPC
  is Krasus's stock display at a server scale, ruling #33 A; ruling #33 C would mint one here).
- GameObjectDisplayInfo and SoundEntries: none (the Phylactery is stock GODI 8365, ruling #36 A).

What it mints (every look unconfirmed until seen in game; scales are first guesses, one number each):
- SV 94140 Flame Strike: a copy of SV 8989 (Flame Strike 36731) whose ground flame (Flamestrike_Impact_Base, stock scale
  1.5, about 23 yd across) is scale 0.65 (about 10 yd across, a 5 yd circle), with the Fire_Precast_Hand precast kit
  4451 added.
- SV 94141 Flame Breath: a copy of SV 1483 (Flame Breath 9573) whose breath (dragonflamebreath, stock reach 104 yd) is
  scale 0.38 (about 40 yd, ruling #20) in a copy of cast kit 4450; the Immolate State on the caster is dropped. The
  stock kit holds the breath in SpecialEffect_1 (M2 attachment 23), which the invisible stalker's model lacks, so it
  never showed; a SpellVisualKitModelAttach row puts it on the base instead, pitched down from the mouth (11.5 yd up)
  onto the floor.
- SV 94142 Belch burst: SV 118's `Poison_Cloud_Grobbulus` InstantArea at 0.5 (about a 10 yd circle).
- SV 94143 Bone Burst: SV 963's `FireNova_Area` InstantArea at 0.45 (about 5 yd; the nova itself is about 11.5 yd).
- SV 94144 strand: a copy of SV 14782 (Web Beam 69887) with its cast kit moved into a ChannelKit (a copy of kit 13648,
  chain 970 `Beam_WebWhite`, a white web cord 0.25 yd wide). Wired as Uldaman's arc look: a DUMMY aura with a duration,
  IS_CHANNELED, cast by one stalker at the other (ruling #31 A). The BM Line 2 yd wide is the floor read.
- SV 94145 Pounce impact: a copy of SV 3942 without its cast kit (anim 170, absent on quilboars and the CryptFiend) and
  without the StunSwirl State (nothing stuns): the BloodyExplosion impact only.
- SV 94146 / 94147 storm States: `Blizzard_Spawn` (+-10.7 yd at 1.0) as a BaseEffect State on a stalker at 0.55 (a 6
  yd radius, ruling #26) and 0.235 (5 yd across, a 2.5 yd radius, ruling #25 A).
- SV 94148 Death and Decay State: `DeathAndDecay_Area_Runes` (a 7.6 yd mesh) at 2.1 on a stalker (about a 8 yd radius).
- SV 94149 spectre Frost Nova: a copy of SV 17 (Frost Nova) whose cast kit is a copy of kit 160 with `Frost_Nova_area`
  (+-13 yd) at 0.62 (an 8 yd radius); the large Frozen State is dropped.
- SV 94150 shadow burst: `shadow_nova_area_noprojection` (+-12 yd) at 0.65 (about 8 yd) as an InstantArea, in a copy
  of kit 7392 (the stock WorldEffect kit, sound 10065).
- SV 94151 Frost Armor State: a copy of SV 124 plus a State kit (an ice-blue body tint and the FrostArmor_Low_Head).
- SV 94153 Flame Spit: a copy of SV 516 (Fireball) thrown at a point: no hand precast and no unit impact, and Fire
  Blast's burst (stock effect 3841, Fire_ImpactDD_Chest at 2.0, about 4.7 yd) with its sound where it lands.
No creature, game object or sound row. The server `creature_model_info` row of the Patron display (CDI 4755, which has a
0/0 row today) goes in the same SQL.

SpellVisual is server-loaded, so `--sql-out PATH` (or `--sql-only PATH`, which writes the SQL without touching the
working copy) emits its overlay (the kit, effect and model attach tables are client-only) plus the model info row.

Usage:
    cd apps/dbc-tools
    python3 patch_razorfen_downs_vfx_models.py --dry-run     # print rows + checks + SQL, write nothing
    python3 patch_razorfen_downs_vfx_models.py --sql-only \
        ../../data/sql/updates/pending_db_world/rev_visuals_razorfen_downs_idol_fire.sql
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
from patch_uldaman_vfx_models import TINT_DURATION_MS, _check_block, _same_row, _signed, _state_visual, _stock

# Razorfen Downs blocks (ids.yaml `reservations: razorfen_downs:`).
VISUAL_BLOCK = {"start": 94140, "end": 94169}
DISPLAY_BLOCK = {"start": 90400, "end": 90419}

# --- SpellVisual ids (SpellVisual = Kit = EffectName number where they have them) ---
SV_STRIKE = 94140
SV_BREATH = 94141
SV_BELCH_BURST = 94142
SV_BONE_BURST = 94143
SV_STRAND = 94144
SV_POUNCE = 94145
SV_STORM_6 = 94146
SV_STORM_5 = 94147
SV_DECAY = 94148
SV_FROST_NOVA_8 = 94149
SV_SHADOW_BURST = 94150
SV_FROST_ARMOR = 94151
SV_FLAME_SPIT = 94153

# --- SpellVisualKit ids (none for SV 94145: it keeps a stock impact kit) ---
KIT_STRIKE = 94140
KIT_BREATH = 94141
KIT_BELCH_BURST = 94142
KIT_BONE_BURST = 94143
KIT_STRAND = 94144
KIT_STORM_6 = 94146
KIT_STORM_5 = 94147
KIT_DECAY = 94148
KIT_FROST_NOVA_8 = 94149
KIT_SHADOW_BURST = 94150
KIT_FROST_ARMOR = 94151
KIT_FLAME_SPIT = 94153

# --- SpellVisualEffectName ids (the strand's chain 970 is a SpellChainEffects row: stock, not an effect name) ---
EFFECT_STRIKE = 94140
EFFECT_BREATH = 94141
EFFECT_BELCH_BURST = 94142
EFFECT_BONE_BURST = 94143
EFFECT_STORM_6 = 94146
EFFECT_STORM_5 = 94147
EFFECT_DECAY = 94148
EFFECT_FROST_NOVA_8 = 94149
EFFECT_SHADOW_BURST = 94150

# --- SpellVisualKitModelAttach ids ---
ATTACH_BREATH = 94141

# --- Scales (first guesses; tune in game, one number each) ---
STRIKE_SCALE = 0.65                     # Flamestrike_Impact_Base: about 23 yd at 1.5, so about 10 yd at 0.65
BREATH_SCALE = 0.38                     # dragonflamebreath: 104 yd at 1.0 (VR), about 40 yd at 0.38 (ruling #20)
BELCH_BURST_SCALE = 0.5                 # Poison_Cloud_Grobbulus: bbox +-21 yd at 1.0, about 10 yd at 0.5
BONE_BURST_SCALE = 0.45                 # FireNova_Area: +-11.5 yd at 1.0, about 5 yd at 0.45
STORM_6_SCALE = 0.55                    # Blizzard_Spawn: +-10.7 yd at 1.0, about 6 yd at 0.55
STORM_5_SCALE = 0.235                   # Blizzard_Spawn: about 2.5 yd radius (5 yd across, ruling #25 A)
DECAY_SCALE = 2.1                       # DeathAndDecay_Area_Runes: a 7.6 yd mesh, so about 16 yd across at 2.1
FROST_NOVA_8_SCALE = 0.62               # Frost_Nova_area: +-13 yd at 1.0, about 8 yd at 0.62
SHADOW_BURST_SCALE = 0.65               # shadow_nova_area_noprojection: +-12 yd at 1.0, about 8 yd at 0.65
BREATH_PITCH = 0.49                     # radians, positive is down (stock: Onyxia's airborne Breath 17086, 0.61): the
                                        # flame's axis meets the floor about 21 yd out from a mouth 11.5 yd up
FROST_ARMOR_TINT = 0x66AAFF             # the ice-blue body tint (the Frost Nova State's 6666FF, lighter)

# --- Stock rows this script copies or reuses by id (--dry-run verifies them in the working copy) ---
STOCK_SV_STRIKE = 8989                  # Flame Strike 36731: Impact 5371, State 235 (Immolate), PersistentArea 9365
STOCK_SV_BREATH = 1483                  # Flame Breath 9573: Precast 4451, Cast 4450, Impact 76, State 235
STOCK_SV_CLOUD = 118                    # Slime Pool 66882: InstantArea 9174 (Poison_Cloud_Grobbulus)
STOCK_SV_NOVA = 963                     # Fire Nova 12470: Precast 60, Cast 984, State 985, InstantArea 2064
STOCK_SV_WEB = 14782                    # Web Beam 69887: Cast 13648 (chain 970), attachments 6 to 2
STOCK_SV_POUNCE = 3942                  # Pounce 9005: Cast 3331 (anim 170), Impact 220, State 33 (StunSwirl)
STOCK_SV_FROST_NOVA = 17                # Frost Nova: Precast 195, Cast 160, State 285
STOCK_SV_FROST_ARMOR = 124              # Frost Armor 12556: Precast 194, Cast 203, Impact 222
STOCK_SV_FIREBALL = 516                 # Fireball 12466: Fireball_Missile_High, sounds
STOCK_KIT_STRIKE_AREA = 9365            # BaseEffect 3381 (Flamestrike_Impact_Base 1.5), sound 3077
STOCK_KIT_BREATH_CAST = 4450            # anim 53, SpecialEffect_1 2382 (dragonflamebreath), sound 5057
STOCK_KIT_WEB_CAST = 13648              # chain 970 Beam_WebWhite
STOCK_KIT_FROST_NOVA_CAST = 160         # anim 54, BaseEffect 282 (Frost_Nova_area), sound 3076
STOCK_KIT_SHADOW_WORLD = 7392           # WorldEffect 3112, sound 10065
STOCK_EFFECT_FIRE_BLAST = 3841          # Fire Blast's Fire_ImpactDD_Chest at scale 2.0
FIRE_BLAST_SOUND = 1507                 # Fire Blast 2136's impact sound (kit 728)
BASE_ATTACHMENT = 19                    # SpellVisualKitModelAttach attachment id of the base (the stalker has it)
PRECAST_FIRE_HAND_KIT = 4451            # Fire_Precast_Hand, anim 51
STOCK_EFFECTS = {                       # SVEN id -> lowercase FileName
    3381: "spells\\flamestrike_impact_base.mdx",
    2382: "spells\\dragonflamebreath.mdx",
    3031: "spells\\poison_cloud_grobbulus.mdx",
    714: "spells\\firenova_area.mdx",
    5721: "spells\\blizzard_spawn.mdx",
    3695: "spells\\deathanddecay_area_runes.mdx",
    282: "spells\\frost_nova_area.mdx",
    3112: "spells\\shadow_nova_area_noprojection.mdx",
    238: "spells\\frostarmor_low_head.mdx",
    STOCK_EFFECT_FIRE_BLAST: "spells\\fire_impactdd_chest.mdx",
}
STOCK_SOURCE_VISUALS = (STOCK_SV_STRIKE, STOCK_SV_BREATH, STOCK_SV_CLOUD, STOCK_SV_NOVA, STOCK_SV_WEB,
                        STOCK_SV_POUNCE, STOCK_SV_FROST_NOVA, STOCK_SV_FROST_ARMOR, STOCK_SV_FIREBALL)
STOCK_SOURCE_KITS = (STOCK_KIT_STRIKE_AREA, STOCK_KIT_BREATH_CAST, STOCK_KIT_WEB_CAST, STOCK_KIT_FROST_NOVA_CAST,
                     STOCK_KIT_SHADOW_WORLD, PRECAST_FIRE_HAND_KIT)

# creature_model_info (server only), (DisplayID, BoundingRadius, CombatReach, Gender, DisplayID_Other_Gender): the
# values at object scale 1. The Patron's CDI 4755 (QuillBoar Death's Head x1.0) has a 0/0 row in the live table (a
# zero radius makes a unit unhittable, RB-10): 0.348 / 1.5 is the quilboar base the 4645 and 4758 rows scale from.
# Gender 0 as the other quilboar rows (4758, 6109).
PATRON_DISPLAY = 4755
NEW_MODEL_INFO = (
    (PATRON_DISPLAY, 0.348, 1.5, 0, 0),
)


def use_dbc_dir(path: Path) -> None:
    """Points this script and the shared helpers at another DBFilesClient (a writable scratch copy)."""
    global DBC_DIR
    DBC_DIR = Path(path)
    _uldaman.DBC_DIR = DBC_DIR


# --- Rows -------------------------------------------------------------------------------------------------------------


def _effect_rows() -> list[tuple[int, str, str, float, float]]:
    """(id, name, FileName, scale, AreaEffectSize). AreaEffectSize as the stock rows (1.0; the Fire Nova area's 0.0)."""
    return [
        (EFFECT_STRIKE, "Idol Flame Strike", "Spells\\Flamestrike_Impact_Base.mdx", STRIKE_SCALE, 1.0),
        (EFFECT_BREATH, "Idol Flame Breath", "spells\\dragonflamebreath.mdx", BREATH_SCALE, 1.0),
        (EFFECT_BELCH_BURST, "Belch Burst", "Spells\\Poison_Cloud_Grobbulus.mdx", BELCH_BURST_SCALE, 1.0),
        (EFFECT_BONE_BURST, "Bone Burst", "Spells\\FireNova_Area.mdx", BONE_BURST_SCALE, 0.0),
        (EFFECT_STORM_6, "Blizzard Storm 6", "Spells\\Blizzard_Spawn.mdx", STORM_6_SCALE, 1.0),
        (EFFECT_STORM_5, "Ramp Storm 5", "Spells\\Blizzard_Spawn.mdx", STORM_5_SCALE, 1.0),
        (EFFECT_DECAY, "Death and Decay State", "Spells\\DeathAndDecay_Area_Runes.mdx", DECAY_SCALE, 1.0),
        (EFFECT_FROST_NOVA_8, "Frost Nova 8", "Spells\\Frost_Nova_area.mdx", FROST_NOVA_8_SCALE, 1.0),
        (EFFECT_SHADOW_BURST, "Shadow Burst 8", "spells\\shadow_nova_area_noprojection.mdx", SHADOW_BURST_SCALE, 1.0),
    ]


def build_effect_name_rows() -> list[dict]:
    return sorted((_row(dbcfmt.SPELLVISUALEFFECTNAME, id_, Name=f"{name} (Custom)", FileName=file_name,
                        AreaEffectSize=area, Scale=scale, MinAllowedScale=0.01, MaxAllowedScale=100.0)
                   for id_, name, file_name, scale, area in _effect_rows()), key=lambda r: r["ID"])


def build_kit_rows() -> list[dict]:
    """The new kits, sorted by id: the strike's ground flame (kit 9365 with the 0.65 flame), the breath cast (kit 4450
    without its special effect: build_model_attach_rows holds the 0.38 breath), the belch cloud, the bone nova, the
    strand channel (kit 13648 as is), the storms, Death and Decay, the spectre nova cast (kit 160 with the 0.62 area),
    the shadow burst (kit 7392 with the 0.65 area), the Frost Armor State and the Flame Spit's burst."""
    stock = _stock("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, set(STOCK_SOURCE_KITS))
    strike = dict(stock[STOCK_KIT_STRIKE_AREA])
    strike.update(ID=KIT_STRIKE, BaseEffect=EFFECT_STRIKE)
    breath = dict(stock[STOCK_KIT_BREATH_CAST])
    breath.update(ID=KIT_BREATH, SpecialEffect_1=0)
    strand = dict(stock[STOCK_KIT_WEB_CAST])
    strand.update(ID=KIT_STRAND)
    nova = dict(stock[STOCK_KIT_FROST_NOVA_CAST])
    nova.update(ID=KIT_FROST_NOVA_8, BaseEffect=EFFECT_FROST_NOVA_8)
    shadow = dict(stock[STOCK_KIT_SHADOW_WORLD])
    shadow.update(ID=KIT_SHADOW_BURST, WorldEffect=EFFECT_SHADOW_BURST)
    armor = _kit_row(KIT_FROST_ARMOR, HeadEffect=238, CharProc_1=1, CharParamZero_1=float(FROST_ARMOR_TINT),
                     CharParamOne_1=TINT_DURATION_MS, CharParamTwo_1=TINT_DURATION_MS)
    rows = [
        strike, breath,
        _kit_row(KIT_BELCH_BURST, WorldEffect=EFFECT_BELCH_BURST),
        _kit_row(KIT_BONE_BURST, WorldEffect=EFFECT_BONE_BURST),
        strand,
        _kit_row(KIT_STORM_6, BaseEffect=EFFECT_STORM_6),
        _kit_row(KIT_STORM_5, BaseEffect=EFFECT_STORM_5),
        _kit_row(KIT_DECAY, BaseEffect=EFFECT_DECAY),
        nova, shadow, armor,
        _kit_row(KIT_FLAME_SPIT, WorldEffect=STOCK_EFFECT_FIRE_BLAST, SoundID=FIRE_BLAST_SOUND),
    ]
    return sorted(rows, key=lambda r: r["ID"])


def build_spellvisual_rows() -> list[dict]:
    stock = _stock("SpellVisual.dbc", dbcfmt.SPELLVISUAL, set(STOCK_SOURCE_VISUALS))
    rows = [
        _copy_visual(stock[STOCK_SV_STRIKE], SV_STRIKE, PrecastKit=PRECAST_FIRE_HAND_KIT, PersistentAreaKit=KIT_STRIKE),
        _copy_visual(stock[STOCK_SV_BREATH], SV_BREATH, CastKit=KIT_BREATH, StateKit=0),
        _row(dbcfmt.SPELLVISUAL, SV_BELCH_BURST, InstantAreaKit=KIT_BELCH_BURST, MissileAttachment=NO_ATTACHMENT),
        _row(dbcfmt.SPELLVISUAL, SV_BONE_BURST, InstantAreaKit=KIT_BONE_BURST, MissileAttachment=NO_ATTACHMENT),
        _copy_visual(stock[STOCK_SV_WEB], SV_STRAND, CastKit=0, ChannelKit=KIT_STRAND),
        _copy_visual(stock[STOCK_SV_POUNCE], SV_POUNCE, CastKit=0, StateKit=0),
        _state_visual(SV_STORM_6, KIT_STORM_6),
        _state_visual(SV_STORM_5, KIT_STORM_5),
        _state_visual(SV_DECAY, KIT_DECAY),
        _copy_visual(stock[STOCK_SV_FROST_NOVA], SV_FROST_NOVA_8, CastKit=KIT_FROST_NOVA_8, StateKit=0),
        _row(dbcfmt.SPELLVISUAL, SV_SHADOW_BURST, InstantAreaKit=KIT_SHADOW_BURST, MissileAttachment=NO_ATTACHMENT),
        _copy_visual(stock[STOCK_SV_FROST_ARMOR], SV_FROST_ARMOR, StateKit=KIT_FROST_ARMOR),
        _copy_visual(stock[STOCK_SV_FIREBALL], SV_FLAME_SPIT, PrecastKit=0, CastKit=0, ImpactKit=0,
                     ImpactAreaKit=KIT_FLAME_SPIT),
    ]
    return sorted(rows, key=lambda r: r["ID"])


def build_model_attach_rows() -> list[dict]:
    """SpellVisualKitModelAttach (client only): the breath on the stalker's base, pitched down onto the floor."""
    return [_row(dbcfmt.SPELLVISUALKITMODELATTACH, ATTACH_BREATH, ParentSpellVisualKitID=KIT_BREATH,
                 SpellVisualEffectNameID=EFFECT_BREATH, AttachmentID=BASE_ATTACHMENT, Pitch=BREATH_PITCH)]


def build_creature_model_rows() -> list[dict]:
    """No CreatureModelData is minted (every look is a stock display)."""
    return []


def build_creature_display_rows() -> list[dict]:
    """No CreatureDisplayInfo is minted (ruling #33 A; ruling #33 C would use 90400-90419)."""
    return []


def build_creature_model_info_sql() -> str:
    """The `creature_model_info` row of the Patron display (idempotent: deletes exactly its ids first)."""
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
    """source/npcs/razorfen_downs/_visuals.py by path (source/ is not a package): the ids the boss files use."""
    path = Path(__file__).resolve().parent / "source" / "npcs" / "razorfen_downs" / "_visuals.py"
    spec = importlib.util.spec_from_file_location("razorfen_downs_visuals", path)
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
    _stock("CreatureDisplayInfo.dbc", dbcfmt.CREATUREDISPLAYINFO, set(visuals.STOCK_CREATURE_DISPLAYS))
    _stock("GameObjectDisplayInfo.dbc", dbcfmt.GAMEOBJECTDISPLAYINFO, set(visuals.STOCK_GAMEOBJECT_DISPLAYS))
    return [f"{len(set(visuals.STOCK_SPELL_VISUALS))} stock + {len(set(visuals.SHIPPED_SPELL_VISUALS))} shipped "
            f"SpellVisual ids, {len(visuals.STOCK_CREATURE_DISPLAYS)} stock CreatureDisplayInfo ids and "
            f"{len(visuals.STOCK_GAMEOBJECT_DISPLAYS)} stock GameObjectDisplayInfo ids exist (plus the stock source "
            f"rows, kits and effects the rows copy)"]


_BUILDERS = (
    ("SpellVisualEffectName.dbc", dbcfmt.SPELLVISUALEFFECTNAME, build_effect_name_rows, VISUAL_BLOCK),
    ("SpellVisualKit.dbc", dbcfmt.SPELLVISUALKIT, build_kit_rows, VISUAL_BLOCK),
    ("SpellVisualKitModelAttach.dbc", dbcfmt.SPELLVISUALKITMODELATTACH, build_model_attach_rows, VISUAL_BLOCK),
    ("SpellVisual.dbc", dbcfmt.SPELLVISUAL, build_spellvisual_rows, VISUAL_BLOCK),
)
# Rows of this script whose content changed after a deploy: the working copy may still hold the older version.
RETUNED_ROWS = frozenset({("SpellVisualKit.dbc", KIT_BREATH)})


def check_no_collisions() -> None:
    """The ids this script mints must be free in the working copy or already equal to its own rows, a RETUNED_ROWS one
    excepted (a merge replaces rows silently, so a foreign row in a reserved block would be lost). The display block
    must hold nothing of ours."""
    for filename, table, builder, block in _BUILDERS:
        mine = {r["ID"]: r for r in builder()}
        for row in dbcfile.read_dbc(DBC_DIR / filename, table):
            if (row["ID"] in mine and not _same_row(row, mine[row["ID"]])
                    and (filename, row["ID"]) not in RETUNED_ROWS):
                raise SystemExit(f"{filename}: id {row['ID']} already holds a different row")
            if block["start"] <= row["ID"] <= block["end"] and row["ID"] not in mine:
                raise SystemExit(f"{filename}: foreign row {row['ID']} inside the razorfen_downs block")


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
    """Server-side overlay: SpellVisual (the kit and effect tables are client-only) plus the Patron's
    creature_model_info row (RB skill rule 5: after any display rows, of which there are none). Range-deletes exactly
    the ids this script spans, so a rerun is idempotent."""
    built = _signed(build_spellvisual_rows())
    built_ids = [r["ID"] for r in built]
    blocks = [_table_block(dbcfmt.SPELLVISUAL, {"start": min(built_ids), "end": max(built_ids)}, built, []),
              build_creature_model_info_sql()]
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
                        help="DBFilesClient to read (a writable scratch copy); default RFD_VFX_DBC_DIR, then the "
                             "checkout's var/model-visual-dbc/DBFilesClient.")
    args = parser.parse_args()
    chosen = args.dbc_dir or (Path(os.environ["RFD_VFX_DBC_DIR"]) if os.environ.get("RFD_VFX_DBC_DIR") else None)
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
