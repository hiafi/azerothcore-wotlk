"""
The Molten Core list C items (the gear stage, LIST-C: Majordomo Executus and Ragnaros): source/items/
molten_core_list_c.py, 22 stock items altered (10 of Majordomo, 12 of Ragnaros; no add).

Checks:
  - the list: 22 items on the `raid_t1` ladder, keys `mc_` (this test selects its own keys, never a prefix, because
    lists A and B share it), one declaration per stock entry, the bosses' counts (Majordomo 10, Ragnaros 12), declared
    boss by boss in the HANDOFF table's order (the write run mints entries 77584-77605 in that order);
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/molten-core-rework.md
    ## Loot names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    MOLTEN_CORE_GEAR_DOCS_DIR to the docs root, the test appends `dungeons/` itself) the hub's 86-row list and the
    tracker copy docs/dungeons/raid-loot-t1.md "### Molten Core" are parsed: the two agree row for row (per boss
    8/8/8/8/8/8/8/8/10/12) and this file's 22 rows equal this file's tables (names, entries, boss, call, type, slot,
    stats);
  - the doc's type and slot: the stock row has the class, subclass and InventoryType the doc names, and no declaration
    overrides one;
  - levels: every declaration passes `ilvl=66` and `quality=EPIC` (G1; the Heroic tier is 76 Epic with the stock 0x8
    flag), the stock required level 60 stays (the seven rows that were lifted are other lists'), Bind on Pickup on
    both tiers, no set (G8: neither row of this file carries one), the stock flags kept (the four unique-equipped
    rows 18805, 17063, 19138 and 18815 keep 0x80000 on both tiers) and maxcount 1 on Perdition's Blade;
  - every shape the list names exists (shapes 114 Crit/Versatility/Proc and 115 Versatility/Mastery/CDH come from
    rev_molten_core_gear_shapes.sql, G9 A), jewelry and the primary-less trinket carry secondaries only, the tank
    pieces and no socket anywhere (Majordomo and Ragnaros have no adds: section 14.7 default);
  - the cleared columns: the resistance lines of the eight stock rows that carry one (11 lines in all) read 0 on both
    tiers; no random property, class or race bit;
  - the weapons' speed and DPS against stock and the G10 lift (a Normal tier more than 10% under its stock DPS is
    lifted with `tier_extra_dps`, never above the item's own Heroic DPS), the shield's armor and block, the caster
    two-hander's weapon spell power;
  - the effects: five items name their FX spell (molten_core_effects.py: Cauterizing Band, Essence of the Pure Flame,
    Perdition's Blade, Spinal Reaper, Bonereaver's Edge), declared at the Heroic tier, `scale="budget"` except Spinal
    Reaper's plain restore, every tier's row carries exactly that one spell, pay the 0.7 discount and share one
    unique-equipped limit category across the two tiers (nobody else of the list does), and no stock effect spell
    (23266, 23267, 21185, 15806, 21153) sits on any tier; the six stock Equip stat spells fold into the budget;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding, class mask, resistances) are pinned only while no lock line holds one of this list's keys; names
exclude this list's own minted entries; built DPS are literals; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_molten_core_list_c_items.py
"""

from __future__ import annotations

import copy
import os
import re
import sys
import unittest
from dataclasses import dataclass
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl.items import NULL_PRIMARY_SHAPE, Quality, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

DOCS_DIR = Path(os.environ.get("MOLTEN_CORE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC_DUNGEONS = DOCS_DIR / "dungeons"

MAJORDOMO, RAGNAROS = "Majordomo Executus", "Ragnaros"
BOSS_COUNT = {MAJORDOMO: 10, RAGNAROS: 12}
BOSS_ORDER = [MAJORDOMO, RAGNAROS]
ILVL = 66

# key -> (boss, stock entry, the doc's stats in the doc's order).
LIST = {
    "mc_gloves_of_the_hypnotic_flame": (MAJORDOMO, 18808, "Spi Haste Proc"),
    "mc_sash_of_whispered_secrets": (MAJORDOMO, 18809, "Spi Crit CDH"),
    "mc_fireguard_shoulders": (MAJORDOMO, 19139, "Agi Dodge Mastery"),
    "mc_wild_growth_spaulders": (MAJORDOMO, 18810, "Int Vers CDH"),
    "mc_wristguards_of_true_flight": (MAJORDOMO, 18812, "Agi Haste Proc"),
    "mc_core_forged_greaves": (MAJORDOMO, 18806, "Str Parry Vers"),
    "mc_fireproof_cloak": (MAJORDOMO, 18811, "Int Vers Mastery"),
    "mc_cauterizing_band": (MAJORDOMO, 19140, "Mastery"),
    "mc_core_hound_tooth": (MAJORDOMO, 18805, "Agi Crit Proc"),
    "mc_finkles_lava_dredger": (MAJORDOMO, 18803, "Int Mastery CDH"),
    "mc_crown_of_destruction": (RAGNAROS, 18817, "Agi Crit Proc"),
    "mc_onslaught_girdle": (RAGNAROS, 19137, "Str Crit CDH"),
    "mc_cloak_of_the_shrouded_mists": (RAGNAROS, 17102, "Agi Vers Proc"),
    "mc_dragons_blood_cape": (RAGNAROS, 17107, "Str Dodge Vers"),
    "mc_choker_of_the_fire_lord": (RAGNAROS, 18814, "Mastery Proc"),
    "mc_band_of_accuria": (RAGNAROS, 17063, "Crit Vers Proc"),
    "mc_band_of_sulfuras": (RAGNAROS, 19138, "Vers Mastery CDH"),
    "mc_essence_of_the_pure_flame": (RAGNAROS, 18815, "Dodge Mastery"),
    "mc_perditions_blade": (RAGNAROS, 18816, "Agi CDH"),
    "mc_spinal_reaper": (RAGNAROS, 17104, "Str Proc"),
    "mc_bonereavers_edge": (RAGNAROS, 17076, "Str Crit"),
    "mc_malistars_defender": (RAGNAROS, 17106, "Int Vers CDH"),
}
NAMES = {
    "mc_gloves_of_the_hypnotic_flame": "Gloves of the Hypnotic Flame",
    "mc_sash_of_whispered_secrets": "Sash of Whispered Secrets",
    "mc_fireguard_shoulders": "Fireguard Shoulders",
    "mc_wild_growth_spaulders": "Wild Growth Spaulders",
    "mc_wristguards_of_true_flight": "Wristguards of True Flight",
    "mc_core_forged_greaves": "Core Forged Greaves",
    "mc_fireproof_cloak": "Fireproof Cloak",
    "mc_cauterizing_band": "Cauterizing Band",
    "mc_core_hound_tooth": "Core Hound Tooth",
    "mc_finkles_lava_dredger": "Finkle's Lava Dredger",
    "mc_crown_of_destruction": "Crown of Destruction",
    "mc_onslaught_girdle": "Onslaught Girdle",
    "mc_cloak_of_the_shrouded_mists": "Cloak of the Shrouded Mists",
    "mc_dragons_blood_cape": "Dragon's Blood Cape",
    "mc_choker_of_the_fire_lord": "Choker of the Fire Lord",
    "mc_band_of_accuria": "Band of Accuria",
    "mc_band_of_sulfuras": "Band of Sulfuras",
    "mc_essence_of_the_pure_flame": "Essence of the Pure Flame",
    "mc_perditions_blade": "Perdition's Blade",
    "mc_spinal_reaper": "Spinal Reaper",
    "mc_bonereavers_edge": "Bonereaver's Edge",
    "mc_malistars_defender": "Malistar's Defender",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling) and the (class, subclass, InventoryType) they allow.
TYPES = {
    "mc_gloves_of_the_hypnotic_flame": ("Cloth", "Hands"),
    "mc_sash_of_whispered_secrets": ("Cloth", "Waist"),
    "mc_fireguard_shoulders": ("Leather", "Shoulder"),
    "mc_wild_growth_spaulders": ("Leather", "Shoulder"),
    "mc_wristguards_of_true_flight": ("Mail", "Wrist"),
    "mc_core_forged_greaves": ("Plate", "Feet"),
    "mc_fireproof_cloak": ("Cloak", "Back"),
    "mc_cauterizing_band": ("Ring", "Finger"),
    "mc_core_hound_tooth": ("Dagger", "One-hand"),
    "mc_finkles_lava_dredger": ("Mace", "Two-hand"),
    "mc_crown_of_destruction": ("Mail", "Head"),
    "mc_onslaught_girdle": ("Plate", "Waist"),
    "mc_cloak_of_the_shrouded_mists": ("Cloak", "Back"),
    "mc_dragons_blood_cape": ("Cloak", "Back"),
    "mc_choker_of_the_fire_lord": ("Neck", "Neck"),
    "mc_band_of_accuria": ("Ring", "Finger"),
    "mc_band_of_sulfuras": ("Ring", "Finger"),
    "mc_essence_of_the_pure_flame": ("Trinket", "Trinket"),
    "mc_perditions_blade": ("Dagger", "One-hand"),
    "mc_spinal_reaper": ("Axe", "Two-hand"),
    "mc_bonereavers_edge": ("Sword", "Two-hand"),
    "mc_malistars_defender": ("Shield", "Off-hand"),
}
DOC_TYPES = {
    ("Cloth", "Hands"): {(4, 1, 10)}, ("Cloth", "Waist"): {(4, 1, 6)}, ("Leather", "Shoulder"): {(4, 2, 3)},
    ("Mail", "Wrist"): {(4, 3, 9)}, ("Plate", "Feet"): {(4, 4, 8)}, ("Cloak", "Back"): {(4, 1, 16)},
    ("Ring", "Finger"): {(4, 0, 11)}, ("Dagger", "One-hand"): {(2, 15, 13)}, ("Mace", "Two-hand"): {(2, 5, 17)},
    ("Mail", "Head"): {(4, 3, 1)}, ("Plate", "Waist"): {(4, 4, 6)}, ("Neck", "Neck"): {(4, 0, 2)},
    ("Trinket", "Trinket"): {(4, 0, 12)}, ("Axe", "Two-hand"): {(2, 1, 17)}, ("Sword", "Two-hand"): {(2, 8, 17)},
    ("Shield", "Off-hand"): {(4, 6, 14)},
}
# The hub doc's and the tracker's Boss column spelling.
DOC_BOSS = {"Majordomo Executus": MAJORDOMO, "Ragnaros": RAGNAROS}
# Every boss of the 86-row list with its row count (the doc: eight on each of the first eight bosses, ten in the Cache
# of the Firelord and twelve on Ragnaros).
DOC_BOSS_COUNTS = {"Lucifron": 8, "Magmadar": 8, "Gehennas": 8, "Garr": 8, "Shazzrah": 8, "Baron Geddon": 8,
                   "Sulfuron Harbinger": 8, "Golemagg": 8, "Majordomo Executus": 10, "Ragnaros": 12}
STAT_NAMES = {"Str": "Strength", "Agi": "Agility", "Int": "Intellect", "Spi": "Spirit", "Crit": "Crit",
              "Haste": "Haste", "Mastery": "Mastery", "Vers": "Versatility", "CDH": "CDH", "Proc": "Proc",
              "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
DOC_STATS = {"Strength": "Str", "Agility": "Agi", "Intellect": "Int", "Spirit": "Spi", "Crit": "Crit", "Haste": "Haste",
             "Mastery": "Mastery", "Versatility": "Vers", "Cooldown Haste": "CDH", "Proc Chance": "Proc",
             "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
PRIMARIES = {"Strength", "Agility", "Intellect", "Spirit"}
# item_template stat_type -> short name (the materialized rows).
STAT_TYPES = {3: "Agi", 4: "Str", 5: "Int", 6: "Spi", 7: "Sta", 13: "Dodge", 14: "Parry", 15: "Block", 22: "Mastery",
              23: "Vers", 24: "CDH", 32: "Crit", 33: "Proc", 36: "Haste", 45: "SP"}

# The two three-secondary ring shapes G9 A adds (rev_molten_core_gear_shapes.sql): name -> (shape id, stat types).
GEAR_SHAPES = {"Crit/Versatility/Proc": (114, [32, 23, 33]), "Versatility/Mastery/CDH": (115, [23, 22, 24])}

# The 22 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values()}
BASE_BY_KEY = {key: stock for key, (_, stock, _) in LIST.items()}
# The live stock rows, read 2026-12-22 (HANDOFF section 12): (item level, required level, quality). All Epic, Bind on
# Pickup, required level 60, no set, no limit category, AllowableClass and AllowableRace -1, FlagsExtra 0.
STOCK_ROWS = {
    18808: (70, 60, 4), 18809: (71, 60, 4), 19139: (71, 60, 4), 18810: (71, 60, 4), 18812: (71, 60, 4),
    18806: (70, 60, 4), 18811: (71, 60, 4), 19140: (71, 60, 4), 18805: (70, 60, 4), 18803: (70, 60, 4),
    18817: (76, 60, 4), 19137: (78, 60, 4), 17102: (74, 60, 4), 17107: (73, 60, 4), 18814: (78, 60, 4),
    17063: (78, 60, 4), 19138: (78, 60, 4), 18815: (75, 60, 4), 18816: (77, 60, 4), 17104: (76, 60, 4),
    17076: (77, 60, 4), 17106: (75, 60, 4),
}
# The stock Flags column (kept): 524288 is unique-equipped (the per-entry flag; the effect item's limit category is
# added next to it by the write run).
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS} | {18805: 524288, 17063: 524288, 19138: 524288, 18815: 524288}
STOCK_MAXCOUNT = {entry: 0 for entry in STOCK_ROWS} | {18816: 1}
# The stock stat lines (stat type, value) before the alters: the dead stats the shapes replace. (Stamina included.)
STOCK_STATS = {
    18808: ((5, 18), (6, 7), (45, 19), (7, 17)), 18809: ((45, 48), (7, 17)), 19139: ((7, 28),),
    18810: ((5, 10), (6, 8), (45, 27), (7, 17)), 18812: ((3, 17), (5, 5), (31, 9), (7, 12)),
    18806: ((12, 41), (7, 17)), 18811: ((5, 16), (6, 15), (7, 12)), 19140: ((5, 11), (45, 23), (7, 12)),
    18805: ((32, 15), (7, 12)), 18803: ((5, 55), (7, 22)), 18817: ((5, 11), (6, 11), (32, 35), (7, 24)),
    19137: ((4, 24), (32, 11), (31, 8), (7, 18)), 17102: ((3, 32), (7, 14)), 17107: ((4, 31), (7, 13)),
    18814: ((5, 6), (45, 30), (7, 14)), 17063: ((3, 12), (31, 20), (7, 14)), 19138: ((5, 22), (6, 10), (7, 14)),
    18815: (), 18816: (), 17104: (), 17076: ((32, 29), (7, 24)), 17106: ((5, 24), (7, 14)),
}
# The stock resistance lines (holy, fire, nature, frost, shadow, arcane): the eight rows that carry one.
STOCK_RESISTANCE = {
    19139: {"fire_res": 22}, 18806: {"fire_res": 12, "shadow_res": 8}, 18811: {"fire_res": 18},
    18803: {"fire_res": 15}, 18817: {"fire_res": 10}, 17102: {"fire_res": 6, "nature_res": 6},
    17107: {"fire_res": 5, "shadow_res": 5, "arcane_res": 5},
}
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")
# The stock armor of the armor rows (the budget replaces it on every tier; pinned to show nothing carries over by
# accident) and the shield's block value.
STOCK_ARMOR = {18808: 76, 18809: 70, 19139: 182, 18810: 202, 18812: 228, 18806: 622, 18811: 62, 18817: 448,
               19137: 564, 17102: 65, 17107: 64, 17106: 3244}
STOCK_BLOCK = {17106: 68}
# The stock weapons (delay ms, min, max, damage type) and their DPS: Core Hound Tooth 51.25, Finkle's Lava Dredger
# 51.85, Perdition's Blade 58.33, Spinal Reaper 74.71, Bonereaver's Edge 75.88 (HANDOFF 14.6).
STOCK_WEAPONS = {
    18805: (1600, 57.4, 106.6, 0), 18803: (2900, 105.256, 195.475, 0), 18816: (1800, 73.0, 137.0, 0),
    17104: (3400, 203.0, 305.0, 0), 17076: (3400, 180.594, 335.39, 0),
}
STOCK_DPS = {entry: (low + high) / 2 / (delay / 1000) for entry, (delay, low, high, _) in STOCK_WEAPONS.items()}
# The stock spell slots (live 2026-12-22): entry -> {slot: (spell id, trigger, procs a minute)}.
STOCK_EQUIP_SLOTS = {  # the stat Equips the budget absorbs: nothing of the list keeps them
    18809: {2: (21599, 1, 0.0)}, 18805: {2: (9331, 1, 0.0)}, 18803: {1: (21365, 1, 0.0)}, 18817: {2: (15810, 1, 0.0)},
    17063: {2: (9329, 1, 0.0)}, 17106: {1: (21365, 1, 0.0)},
}
# The stock effects the five FX spells replace: entry -> {slot: (spell id, trigger, procs a minute)}.
STOCK_EFFECT_SLOTS = {
    18815: {1: (23266, 1, 0.0)}, 18816: {1: (23267, 2, 2.2)}, 17104: {1: (21185, 1, 0.0), 2: (15806, 1, 0.0)},
    17076: {1: (21153, 2, 2.0)},
}
STOCK_EFFECT_SPELLS = {23266, 23267, 21185, 15806, 21153}
# What generate.py makes of a stock Equip stat slot: the minted tiers clear it, the stock entry (the Normal tier) keeps
# it in the database. The six rows below carry one.
ABSORBED_KEYS = {"mc_sash_of_whispered_secrets", "mc_core_hound_tooth", "mc_finkles_lava_dredger",
                 "mc_crown_of_destruction", "mc_band_of_accuria", "mc_malistars_defender"}

# Jewelry and the primary-less trinket carry secondaries only.
JEWELRY = {"mc_cauterizing_band", "mc_choker_of_the_fire_lord", "mc_band_of_accuria", "mc_band_of_sulfuras"}
NO_PRIMARY = JEWELRY | {"mc_essence_of_the_pure_flame"}
# The tank pieces: Parry or Dodge on a Strength or Agility armor piece, and the tank trinket.
TANK = {"mc_fireguard_shoulders", "mc_core_forged_greaves", "mc_dragons_blood_cape", "mc_essence_of_the_pure_flame"}
# Columns a declaration sets beyond the ladder (key -> columns): the cleared resistance lines.
CLEARED_COLUMNS = {
    "mc_fireguard_shoulders": {"fire_res": 0}, "mc_core_forged_greaves": {"fire_res": 0, "shadow_res": 0},
    "mc_fireproof_cloak": {"fire_res": 0}, "mc_finkles_lava_dredger": {"fire_res": 0},
    "mc_crown_of_destruction": {"fire_res": 0}, "mc_cloak_of_the_shrouded_mists": {"fire_res": 0, "nature_res": 0},
    "mc_dragons_blood_cape": {"fire_res": 0, "shadow_res": 0, "arcane_res": 0},
}
# The unbuilt designs' docs: nothing here is a look donor (no new item), so only the stat rows matter.

TIERS = ("normal", "heroic")
TIER_LEVELS = {"normal": 66, "heroic": 76}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)

# The G10 lifts: the Normal tier more than 10% under its stock DPS takes `tier_extra_dps`, never above the item's own
# Heroic DPS (HANDOFF 14.6). key -> the fraction of the Normal baseline.
TIER_EXTRA_DPS: dict[str, tuple[tuple[str, float], ...]] = {
    "mc_perditions_blade": (("normal", 0.10),),
    "mc_spinal_reaper": (("normal", 0.275),),
    "mc_bonereavers_edge": (("normal", 0.275),),
}
# Built Normal and Heroic DPS per weapon, measured 2026-12-22 with the frozen role cells. A literal, never the live row
# (after the write run the live rows carry the built damage, RB-109).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "mc_core_hound_tooth": (47.95, 57.31),
    "mc_finkles_lava_dredger": (57.14, 68.29),
    "mc_perditions_blade": (52.80, 57.31),
    "mc_spinal_reaper": (72.85, 73.04),
    "mc_bonereavers_edge": (72.85, 73.04),
}
WEAPONS = {"mc_core_hound_tooth", "mc_finkles_lava_dredger", "mc_perditions_blade", "mc_spinal_reaper",
           "mc_bonereavers_edge"}

# Effect items: key -> (FX spell id, trigger, scaled). The FX spells are molten_core_effects.py's item spells (see
# MC-FX-EFFECTS-READY.txt), in the list effects' slice 224600-224679.
EFFECTS: dict[str, tuple[int, SpellTrigger, bool]] = {
    "mc_cauterizing_band": (224626, SpellTrigger.ON_EQUIP, True),
    "mc_essence_of_the_pure_flame": (224628, SpellTrigger.ON_EQUIP, True),
    "mc_perditions_blade": (224630, SpellTrigger.ON_EQUIP, True),
    "mc_spinal_reaper": (224632, SpellTrigger.ON_EQUIP, False),  # a plain restore: the copy builder scales nothing
    "mc_bonereavers_edge": (224634, SpellTrigger.ON_EQUIP, True),
}
EFFECT_SPELL_SLICE = range(224600, 224680)


@dataclass
class Built:
    """One item tier as generate.py builds it (`item_emit.build`)."""

    row: dict
    plan: dict
    breakdown: dict
    stats: dict  # stat type short name -> value, Stamina and zero lines left out

    @property
    def dps(self) -> float:
        delay = int(self.row["delay"])
        return (float(self.row["dmg_min1"]) + float(self.row["dmg_max1"])) / 2 / (delay / 1000) if delay else 0.0


def stat_names(decl) -> set[str]:
    """The stats a declaration's shapes name, as the doc spells them (Stamina left out)."""
    names = set()
    for shape in (decl.primary, decl.secondary):
        if shape is None or shape == NULL_PRIMARY_SHAPE:
            continue
        for part in shape.replace(" (Solo)", "").replace(" (Any)", "").split("/"):
            names.add(part.strip())
    return names


def _short(stats_cell: str) -> set[str]:
    """{short stat names} of a doc stats cell ("Mastery; proc: ..." -> {Mastery}); the doc's "extra Stamina" is
    Stamina's own quarter more, not a stat of the shape."""
    return {DOC_STATS[s.strip()] for s in stats_cell.split(";")[0].split(",") if s.strip() != "extra Stamina"}


def _table(path: Path, start_re: str, stop_re: str, width: int) -> list[list[str]]:
    """The rows (cell lists) of the markdown table that follows the line matching `start_re`."""
    lines = path.read_text(encoding="utf-8").splitlines()
    start = next(i for i, line in enumerate(lines) if re.match(start_re, line))
    rows = []
    for line in lines[start + 1:]:
        if re.match(stop_re, line):
            break
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < width or cells[0] in ("Type", "Boss") or set(cells[0]) <= {"-", " "}:
            continue
        rows.append(cells)
    return rows


def _parse_item(cell: str) -> tuple[str, int | None]:
    """("Gloves of the Hypnotic Flame", 18808) from "Gloves of the Hypnotic Flame 18808" (an add has no entry)."""
    cell = cell.strip("*")
    match = re.fullmatch(r"(.*?)\s+(\d{4,5})", cell)
    return (match.group(1), int(match.group(2))) if match else (cell, None)


def materialize(decls: dict):
    """({key: {tier name: Built}}, the FrozenRoleCells used, the `item_emit.build` emission, {key: ResolvedItem}): each
    item resolved the way `item_variants.expand` does it (the frozen role cells lock, the physical cells a caster
    weapon reads, the effect discount, sockets) with a synthetic entry for every minted tier (the write run mints the
    real ones). A copy of an effect spell for the non-reference tiers is not built here (`ResolvedTier.spells` stays
    None: the declaration's spell). Ids are synthetic, so nothing here depends on the lock or on the write state."""
    from lib import item_emit, item_variants, weapon_spell_power  # noqa: PLC0415

    tables, catalog = item_variants.load_itemization_tables()
    live_rows = id_blocks.spell_tables.load_live_item_template_rows()
    cells = item_variants.FrozenRoleCells(
        item_variants.RoleCells(), item_variants.parse_cells_lock(item_variants.CELLS_LOCK_PATH.read_text()),
    )
    cells.physical = weapon_spell_power.PhysicalCells(dict(cells.frozen), cells.live)
    shape_index = item_variants._shape_index(catalog)
    columns = tuple(id_blocks.spell_tables.ITEM_TEMPLATE_COLUMNS)
    defaults = id_blocks.spell_tables.ITEM_TEMPLATE_DEFAULTS
    items, resolved = [], {}
    synthetic = 80_000_000
    for key, decl in decls.items():
        errors, warnings = [], []
        result = item_variants._resolve_item(decl, live_rows, tables, catalog, shape_index, columns, errors, warnings,
                                             cells)
        if result is None or errors:
            raise AssertionError(f"{key}: does not resolve: {errors}")
        if warnings:
            raise AssertionError(f"{key}: warnings: {warnings}")
        item, plans = result
        variant_base = None
        for plan in plans:
            spec = plan["spec"]
            if plan["first"] and decl.base is not None:
                entry = decl.base
            else:
                entry, synthetic = synthetic, synthetic + 1
            item.tiers.append(item_variants.ResolvedTier(
                key=key, tier=spec.name, label=spec.label, entry=entry, stock=plan["first"] and decl.base is not None,
                ilvl=plan["ilvl"], quality=plan["quality"], required_level=plan["required"],
                heroic_flag=spec.heroic_flag, variant_base=variant_base, itemization=plan["itemization"],
                columns=plan["columns"], baselines=plan["baselines"], number=plan["number"], sockets=plan["sockets"],
                max_durability=plan["max_durability"], budget_source=plan["budget_source"],
                spell_power_mult=plan["spell_power_mult"]))
            if variant_base is None:
                variant_base = entry
        items.append(item)
        resolved[key] = item
    emission = item_emit.build(item_variants.ItemExpansion(items=items, tables=tables, catalog=catalog),
                               columns=columns, defaults=defaults)
    if emission.errors:
        raise AssertionError(f"item_emit.build: {emission.errors}")
    out = {}
    for rows in emission.tiers:
        stats = {STAT_TYPES[a["stat_type"]]: a["rounded"] for a in rows.breakdown["allocations"] if a["rounded"]}
        plan = {"ilvl": rows.tier.ilvl, "quality": rows.tier.quality, "required": rows.tier.required_level,
                "itemization": rows.tier.itemization}
        out.setdefault(rows.tier.key, {})[rows.tier.tier] = Built(rows.row, plan, rows.breakdown, stats)
    return out, cells, emission, resolved


def _lock_entries() -> set[int]:
    """Entries item_ids.lock holds for this file's keys (empty before the write run)."""
    lock = TOOL_ROOT / "source" / "items" / "item_ids.lock"
    return {int(entry) for entry, key, *_ in (line.split() for line in lock.read_text().splitlines() if line.strip())
            if key in LIST}


def _shape_catalog() -> dict:
    """{shape name: shape} of the itemization catalog as generate.py loads it (live tables plus pending revs)."""
    from lib import item_variants  # noqa: PLC0415

    _, catalog = item_variants.load_itemization_tables()
    return {shape["name"]: shape for shape in catalog.values()}


class MoltenCoreListCItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # a copy taken first: the overlay's cached rows may be edited in place by the resolver
        cls.rows = copy.deepcopy(id_blocks.spell_tables.load_live_item_template_rows())
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.shapes = _shape_catalog()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner check (a variable `like=` or `base=`
        # would slip past a grep of the source text): lists A and B and the hard mode list included
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    def _wanted_stats(self, key: str) -> set[str]:
        """The short stat names the built rows of `key` carry."""
        return set(LIST[key][2].split())

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 22)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values()]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertNotIn(None, bases)  # no add: every row is a stock alter
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "raid_t1", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertIsNone(decl.like, key)
            self.assertTrue(key.startswith("mc_") and not key.startswith(("mc_token_", "mchm_")), key)
        # declared boss by boss in the HANDOFF table's order (Majordomo, then Ragnaros); the write run mints in it
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 22

    def test_the_doc_stats(self):
        for key, (_, _, stats) in LIST.items():
            wanted = {STAT_NAMES[s] for s in stats.split()}
            decl = self.decls[key]
            self.assertEqual(stat_names(decl), wanted, key)
            # a primary shape names exactly one primary; a secondary shape only secondaries
            if decl.primary is not None:
                self.assertEqual(len(stat_names(decl) & PRIMARIES), 1, key)
            else:
                self.assertEqual(len(stat_names(decl) & PRIMARIES), 0, key)
            self.assertFalse(
                set(decl.secondary.replace(" (Solo)", "").replace(" (Any)", "").split("/")) & PRIMARIES, key)

    def test_the_doc_tables_when_present(self):
        """The hub doc's 86-row list and the tracker copy, parsed: the two agree on all 86 rows (per boss
        8/8/8/8/8/8/8/8/10/12), and this file's 22 rows equal this file's tables (names, entries, boss, call, type,
        slot, stats). The docs/ checkout is a nested private repo and may be absent (CI): a skip."""
        main = DOC_DUNGEONS / "molten-core-rework.md"
        copy = DOC_DUNGEONS / "raid-loot-t1.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/molten-core-rework.md is not checked out here")
        by_name = {(NAMES[key], LIST[key][1]): key for key in LIST}
        parsed, copied = {}, {}
        # the hub: Type | Slot | Stats | Item | Boss | Call
        for cells in _table(main, r"^\| Type \| Slot \| Stats \| Item \| Boss \| Call", r"^\*\*Hard mode", 6):
            kind, slot, stats, item, boss, call = cells[:6]
            parsed[_parse_item(item)] = (boss, call, (kind, slot), _short(stats))
        # the tracker: Boss | Item | Call | Type | Slot | Stats
        for cells in _table(copy, r"^### Molten Core", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            copied[_parse_item(item)] = (boss, call, (kind, slot), _short(stats))
        self.assertEqual(len(parsed), 86)
        self.assertEqual(parsed.keys(), copied.keys())
        for ident in parsed:  # the two docs agree on every row (the tracker spells "Cloak" as the hub does)
            self.assertEqual(parsed[ident][0], copied[ident][0], ident)
            self.assertEqual(parsed[ident][1], copied[ident][1], ident)
            self.assertEqual(parsed[ident][3], copied[ident][3], ident)
        per_boss = {}
        for boss, *_ in parsed.values():
            per_boss[boss] = per_boss.get(boss, 0) + 1
        self.assertEqual(per_boss, DOC_BOSS_COUNTS)
        mine = {ident: row for ident, row in parsed.items() if row[0] in DOC_BOSS}
        self.assertEqual(set(mine), set(by_name))
        for ident, (boss, call, type_slot, stats) in mine.items():
            key = by_name[ident]
            self.assertEqual(DOC_BOSS[boss], LIST[key][0], key)
            self.assertEqual(call, "Alter", key)  # all 22 are stock alters
            self.assertEqual(type_slot, TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """The stock row is of the doc's type and no declaration overrides class, subclass or slot: nothing changes slot
        (the shield stays 14, the two-handers 17, the dagger 13, the trinket 12)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
            for tier, built in self.built[key].items():
                self.assertEqual((int(built.row["class"]), int(built.row["subclass"]),
                                  int(built.row["InventoryType"])), got, f"{key} {tier}")

    def test_stock_names(self):
        """A stock entry's live name is the doc's (the write run renames none)."""
        for key, decl in self.decls.items():
            self.assertEqual(self.rows[decl.base]["name"], NAMES[key], key)
        self.assertEqual(len(set(NAMES.values())), 22)

    # --- levels ---------------------------------------------------------------------------------------------------

    def test_stock_levels(self):
        """Every declaration passes `ilvl=66` and `quality=EPIC` (G1: the stock level, 70 to 78, is replaced) and no
        required level (every row is 60 already; the seven rows lifted from below 60 are other lists'). Pinned from the
        live rows before the write run only: Epic, Bind on Pickup, required level 60, no set, no limit category, no
        class or race bit, FlagsExtra 0, the stock Flags and maxcount."""
        self.assertEqual(set(STOCK_ROWS), STOCK_ENTRIES)
        for key, decl in self.decls.items():
            self.assertEqual((decl.ilvl, int(decl.quality)), (ILVL, int(Quality.EPIC)), key)
            self.assertIsNone(decl.required_level, key)
            self.assertEqual(decl.overrides, (), key)
            if self.written:
                continue  # the write run rewrote the live rows
            row = self.rows[decl.base]
            level, required, quality = STOCK_ROWS[decl.base]
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["RandomProperty"]), 0, key)
            self.assertEqual(int(row["itemset"]), 0, key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)
            self.assertEqual(int(row["AllowableRace"]), -1, key)
            self.assertEqual(int(row["FlagsExtra"]), 0, key)
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)
            self.assertEqual(int(row["maxcount"]), STOCK_MAXCOUNT[decl.base], key)
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR.get(decl.base, 0), key)
            self.assertEqual(int(row["block"]), STOCK_BLOCK.get(decl.base, 0), key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), STOCK_RESISTANCE.get(decl.base, {}).get(column, 0),
                                 f"{key} {column}")

    def test_resolved_levels(self):
        """Each tier row: Normal 66 and Heroic 76, both Epic at required level 60 (the stock level), Bind on Pickup on
        both tiers, the Heroic tier with the stock 0x8 flag and Normal without it."""
        for key in self.decls:
            self.assertEqual(set(self.built[key]), set(TIERS), key)
            for tier, level in TIER_LEVELS.items():
                row = self.built[key][tier].row
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                                 (level, 60, int(Quality.EPIC)), f"{key} {tier}")
                self.assertEqual(int(row["bonding"]), 1, f"{key} {tier}")
            self.assertTrue(int(self.built[key]["heroic"].row["Flags"]) & 0x8, key)
            self.assertFalse(int(self.built[key]["normal"].row["Flags"]) & 0x8, key)

    def test_tier_labels(self):
        """22 Normal label rows, none on the Heroic tier (its flag prints the client's own line)."""
        self.assertEqual(sorted(set(self.emission.labels.values())), ["Normal"])
        self.assertEqual(len(self.emission.labels), 22)
        entries = {int(self.built[k]["normal"].row["entry"]) for k in self.decls}
        self.assertEqual(set(self.emission.labels), entries)

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog; shapes 114 and 115 are the gear shape rev's (G9 A)."""
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, self.shapes, f"{key}: {name}")
        for name, (shape_id, stats) in GEAR_SHAPES.items():
            self.assertEqual(self.shapes[name]["shape_id"], shape_id, name)
            self.assertEqual(list(self.shapes[name]["stats"]), stats, name)
        self.assertEqual(self.decls["mc_band_of_accuria"].secondary, "Crit/Versatility/Proc")
        self.assertEqual(self.decls["mc_band_of_sulfuras"].secondary, "Versatility/Mastery/CDH")
        # the two shapes the HANDOFF numbers: the Core Forged Greaves' Parry/Versatility and Essence's Dodge/Mastery
        self.assertEqual(self.shapes[self.decls["mc_core_forged_greaves"].secondary]["shape_id"], 83)
        self.assertEqual(self.shapes[self.decls["mc_essence_of_the_pure_flame"].secondary]["shape_id"], 89)

    def test_jewelry_and_the_primary_less_trinket(self):
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            if key in JEWELRY:
                self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
            self.assertEqual(TYPES[key][1] in ("Finger", "Neck"), key in JEWELRY, key)
        # the tank trinket takes the rule-free "Any" pair (a Dodge shape with no primary to match)
        self.assertEqual(self.decls["mc_essence_of_the_pure_flame"].secondary, "Dodge/Mastery (Any)")

    def test_tank_pieces(self):
        """Dodge and Parry go on the four tank rows only (Fireguard Shoulders: Agility, Dodge, Mastery; Core Forged
        Greaves: Strength, Parry, Versatility; Dragon's Blood Cape: Strength, Dodge, Versatility; Essence of the Pure
        Flame: Dodge, Mastery); no Block anywhere on this list."""
        tank = set()
        for key, decl in self.decls.items():
            self.assertNotRegex(decl.secondary, r"Block", key)
            if re.search(r"Dodge|Parry", decl.secondary):
                tank.add(key)
        self.assertEqual(tank, TANK)
        for key, primary in (("mc_fireguard_shoulders", "Agility (Solo)"),
                             ("mc_core_forged_greaves", "Strength (Solo)"),
                             ("mc_dragons_blood_cape", "Strength (Solo)")):
            self.assertEqual(self.decls[key].primary, primary, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_no_sockets(self):
        """Majordomo and Ragnaros have no adds, so no socket anywhere (HANDOFF 14.7: an alter keeps its stock shape):
        no declaration passes one and no built tier carries a socket color or bonus."""
        for key, decl in self.decls.items():
            self.assertIsNone(decl.sockets, key)
            self.assertIsNone(decl.socket_bonus, key)
            for tier, built in self.built[key].items():
                colors = tuple(int(built.row[f"socketColor_{n}"]) for n in (1, 2, 3))
                self.assertEqual(colors, (0, 0, 0), f"{key} {tier}")
                self.assertEqual(int(built.row["socketBonus"]), 0, f"{key} {tier}")

    def test_column_edits(self):
        """The only columns a declaration sets are the cleared resistance lines: no flag, set, race, class or random
        property edit (G8: no row of this file carries a set; the stock Flags stay)."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            self.assertEqual(columns, CLEARED_COLUMNS.get(key, {}), key)
            for column in ("itemset", "Flags", "FlagsExtra", "AllowableRace", "AllowableClass", "RandomProperty",
                           "bonding", "maxcount"):
                self.assertNotIn(column, columns, key)
        # every resistance line the stock rows carry is cleared by a declaration
        for entry, lines in STOCK_RESISTANCE.items():
            key = next(k for k, b in BASE_BY_KEY.items() if b == entry)
            self.assertEqual({c: 0 for c in lines}, CLEARED_COLUMNS[key], key)
        self.assertEqual({k: d.keep_spells for k, d in self.decls.items() if d.keep_spells}, {})  # nothing is kept

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix, no class or race restriction,
        no item set, FlagsExtra 0, the stock Flags (the four unique-equipped rows keep 0x80000 on both tiers, the
        Heroic tier adds 0x8) and maxcount 1 on Perdition's Blade only."""
        for key, tiers in self.built.items():
            stock = LIST[key][1]
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableRace"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row["FlagsExtra"]), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertAlmostEqual(float(built.breakdown["set_discount"]), 1.0, msg=f"{key} {tier}")
                want = STOCK_FLAGS[stock] | (0x8 if tier == "heroic" else 0)
                self.assertEqual(int(built.row["Flags"]), want, f"{key} {tier}")
                self.assertEqual(int(built.row["maxcount"]), STOCK_MAXCOUNT[stock], f"{key} {tier}")
        self.assertEqual({k for k, (_, s, _) in LIST.items() if STOCK_FLAGS[s] & 0x80000},
                         {"mc_core_hound_tooth", "mc_band_of_accuria", "mc_band_of_sulfuras",
                          "mc_essence_of_the_pure_flame"})

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock row's, the Heroic tier reads more
        than the Normal one (a lifted Normal tier at most equal to it: never above the item's own Heroic tier, G10),
        none is zero, the built DPS is pinned, and no Normal tier is more than 10% under its stock DPS unless it
        declares the G10 lift. The stock rows are pinned before the write run only."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(weapons, WEAPONS)
        for key in sorted(weapons):
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            lifted = key in TIER_EXTRA_DPS
            if lifted:
                self.assertLessEqual(normal.dps, heroic.dps, key)  # the lift is capped at the Heroic tier
                self.assertLess(normal.dps, STOCK_DPS[decl.base] * 1.0, key)  # lifted toward stock, never above it
                self.assertGreaterEqual(normal.dps, 0.9 * STOCK_DPS[decl.base], f"{key}: the lift reaches the band")
            else:
                self.assertGreater(heroic.dps, normal.dps, key)
                self.assertGreaterEqual(normal.dps, 0.9 * STOCK_DPS[decl.base], f"{key}: G10 would lift Normal")
            self.assertEqual(int(normal.row["delay"]), STOCK_WEAPONS[decl.base][0], key)
            self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
            self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["dmg_type1"]), STOCK_WEAPONS[decl.base][3], f"{key} {tier}")
                self.assertEqual(int(built.row["delay"]), STOCK_WEAPONS[decl.base][0], f"{key} {tier}")
        self.assertEqual({k: d.tier_extra_dps for k, d in self.decls.items() if d.tier_extra_dps},
                         {k: v for k, v in TIER_EXTRA_DPS.items()})
        if not self.written:
            for entry, (delay, low, high, damage_type) in STOCK_WEAPONS.items():
                row = self.rows[entry]
                self.assertEqual(int(row["delay"]), delay, entry)
                self.assertAlmostEqual(float(row["dmg_min1"]), low, places=2, msg=entry)
                self.assertAlmostEqual(float(row["dmg_max1"]), high, places=2, msg=entry)
                self.assertEqual(int(row["dmg_type1"]), damage_type, entry)
        # armor, jewelry, trinkets and the shield carry no weapon fields
        for key in set(self.built) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_declared_multipliers(self):
        """The role cells are the frozen ones: no budget multiplier, extra DPS or free DPS is declared; the only weapon
        declaration besides the shapes is the G10 lift, and every cell this list reads is in the cells lock already
        (no new line for INT to append, no fallback to the live physical cell)."""
        self.assertEqual({k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}, {})
        self.assertEqual({k: d.extra_dps for k, d in self.decls.items() if d.extra_dps is not None}, {})
        self.assertEqual({k: d.free_dps for k, d in self.decls.items() if d.free_dps}, {})
        self.assertEqual(self.cells.physical.fallbacks, {})
        self.assertEqual(self.cells.appended, {})

    def test_the_caster_two_hander_carries_weapon_spell_power(self):
        """Finkle's Lava Dredger (Intellect two-hand mace) reads the physical cell and carries its Spell Power off
        budget
        (weapon scaling WS0b); no other weapon of the list does."""
        for tier, built in self.built["mc_finkles_lava_dredger"].items():
            self.assertGreater(built.breakdown["weapon_spell_power"], 0, tier)
        for key in WEAPONS - {"mc_finkles_lava_dredger"}:
            for tier, built in self.built[key].items():
                self.assertEqual(built.breakdown["weapon_spell_power"], 0, f"{key} {tier}")

    def test_the_shield(self):
        """Malistar's Defender stays a shield: armor and block on every tier."""
        for tier, built in self.built["mc_malistars_defender"].items():
            self.assertGreater(int(built.row["armor"]), 0, tier)
            self.assertGreater(int(built.row["block"]), 0, tier)

    # --- the stock stat lines, the stock spell slots, the effects -------------------------------------------------

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Hit, Defense, spell power, the wrong primaries) are not on any built row: each
        built row carries exactly the shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key in LIST:
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), self._wanted_stats(key), f"{key} {tier}")
        for tier in TIERS:  # the cases the doc names: Hit and Defense go, spell power goes
            self.assertNotIn("Hit", self.built["mc_wristguards_of_true_flight"][tier].stats, tier)
            self.assertNotIn("Def", self.built["mc_core_forged_greaves"][tier].stats, tier)
            self.assertNotIn("Int", self.built["mc_wristguards_of_true_flight"][tier].stats, tier)
            self.assertNotIn("Int", self.built["mc_gloves_of_the_hypnotic_flame"][tier].stats, tier)

    def test_the_effects(self):
        """The five effect items declare `spells=` naming their FX item spell (molten_core_effects.py), the Equip
        spell of its family (never a payout or a helper), in the list effects' slice 224600-224679, `scale="budget"`
        except Spinal Reaper's plain restore, every tier's row carrying exactly that one spell on slot 1; nobody else
        of this list declares one and no other declaration declares these spells."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECTS))
        for key, (spell_id, trigger, scaled) in EFFECTS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, spell_id, key)
            self.assertEqual(spell.scale, "budget" if scaled else None, key)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in molten_core_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"])), (spell_id, int(trigger)),
                                 f"{key} {tier}")
                self.assertEqual(float(row["spellppmRate_1"]), 0.0, f"{key} {tier}")  # flat chance + ICD, never PPM
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({v[0] for v in EFFECTS.values()}), len(EFFECTS))  # different spells
        taken = {s.spell_id for d in self.others if d.spells for s in d.spells}
        self.assertFalse(taken & {v[0] for v in EFFECTS.values()})  # nobody else declares them
        self.assertEqual(sorted(EFFECTS), sorted(k for k in LIST if LIST[k][1] in {19140, 18815, 18816, 17104,
                                                                                   17076}))

    def test_no_stock_effect_spell_stays(self):
        """G19: no stock effect spell is kept on any tier of an effect item (the Normal tier is the stock entry, whose
        database row keeps the stock slot until the write run replaces it; the built row never does), and no declaration
        owns or edits a stock spell."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        self.assertFalse(STOCK_EFFECT_SPELLS & spell_ids, "a stock effect spell is declared (edited) in source")
        for key in EFFECTS:
            for tier, built in self.built[key].items():
                slots = {int(built.row[f"spellid_{n}"]) for n in range(1, 6)}
                self.assertFalse(slots & STOCK_EFFECT_SPELLS, f"{key} {tier}")
        if not self.written:
            for entry, slots in STOCK_EFFECT_SLOTS.items():
                row = self.rows[entry]
                for n, (spell, trigger, ppm) in slots.items():
                    self.assertEqual((int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"]),
                                      float(row[f"spellppmRate_{n}"])), (spell, trigger, ppm), (entry, n))

    def test_the_stat_equips_fold_into_the_budget(self):
        """The six stock Equip stat spells (21599, 9331, 21365 on two rows, 15810, 9329) fold into the budget
        (`absorbed_spell_slots`, the default; the doc lists stats only): every minted tier has the slot cleared (the
        stock entry, the Normal tier, keeps it in the database and the server clears it at boot), no declaration keeps
        or owns them, and the stock spells (each shared with other stock items) stay untouched."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key in ABSORBED_KEYS:
            entry = BASE_BY_KEY[key]
            for slot, (stock, *_rest) in STOCK_EQUIP_SLOTS[entry].items():
                self.assertNotIn(stock, spell_ids, key)
            self.assertIsNone(self.decls[key].spells, key)
            self.assertFalse(self.decls[key].keep_spells, key)
            stocks = {spell for spell, *_ in STOCK_EQUIP_SLOTS[entry].values()}
            for tier, built in self.built[key].items():
                slots = {int(built.row[f"spellid_{n}"]) for n in range(1, 6)} - {0}
                if tier == "normal":
                    self.assertLessEqual(slots, stocks, f"{key} {tier}")  # the stock entry may keep it in the database
                else:
                    self.assertEqual(slots, set(), f"{key} {tier}")
        if not self.written:
            for entry, slots in STOCK_EQUIP_SLOTS.items():
                row = self.rows[entry]
                for n, (spell, trigger, ppm) in slots.items():
                    self.assertEqual((int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"]),
                                      float(row[f"spellppmRate_{n}"])), (spell, trigger, ppm), (entry, n))
            # the other rows have no spell slot of their own (an empty trigger-only slot is harmless)
            quiet = STOCK_ENTRIES - set(STOCK_EQUIP_SLOTS) - set(STOCK_EFFECT_SLOTS)
            for entry in quiet:
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)
        # the rest of the list has nothing to absorb or replace and carries no spell on any tier
        for key in set(self.decls) - set(EFFECTS) - ABSORBED_KEYS:
            for tier, built in self.built[key].items():
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")

    def test_the_effect_discount_and_limit_category(self):
        """The five effect items pay 0.7 of their budget on both tiers and want a shared unique-equipped limit category
        (the write run mints it: limit categories 1261-1265 in declaration order, HANDOFF section 13); nobody else of
        the list does (the three unique-equipped rows without an effect keep their stock flag instead)."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECTS))
        for key in EFFECTS:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                self.assertLessEqual(mult, 0.7, f"{key} {tier}")
        for key, decl in self.decls.items():
            self.assertIsNone(decl.unique_equip, key)
            self.assertNotIn("ItemLimitCategory", dict(decl.columns), key)
        lock = TOOL_ROOT / "source" / "items" / "item_limit_ids.lock"
        if lock.is_file() and not self.written:
            text = lock.read_text(encoding="utf-8")
            for key in LIST:
                self.assertNotRegex(text, rf"\s{key}\b", key)  # the write run mints the limit category

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it); every item carries
        Stamina."""
        assert_shape_stats_on_every_tier(self, self.decls)
        for key, decl in self.decls.items():
            wanted = set()
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    wanted |= {STAT_TYPES[s] for s in self.shapes[name]["stats"]}
            wanted.discard("SP")
            for tier, built in self.built[key].items():
                self.assertEqual(sorted(wanted - set(built.stats)), [],
                                 f"{key} {tier}: a shape stat rounds to 0 ({built.stats})")
                self.assertEqual(set(built.stats), wanted, f"{key} {tier}")
                stamina = [int(built.row[f"stat_value{n}"]) for n in range(1, 11)
                           if int(built.row[f"stat_type{n}"]) == 7]
                self.assertTrue(stamina and stamina[0] > 0, f"{key} {tier}: no Stamina line")

    def test_no_dead_stats(self):
        """Hit, Defense, MP5, Attack Power and Spell Power are not stats of any materialized armor piece, jewelry or
        trinket (a caster weapon's off-budget Spell Power line aside)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                types = {int(built.row[f"stat_type{n}"]) for n in range(1, 11) if int(built.row[f"stat_value{n}"])}
                if built.breakdown["weapon_spell_power"] > 0:
                    types.discard(45)
                self.assertFalse(types & DEAD_STATS, f"{key} {tier}: {sorted(types & DEAD_STATS)}")

    def test_the_heroic_tier_reads_more(self):
        """Every Heroic stat line reads at least as much as its Normal one."""
        for key, tiers in self.built.items():
            for stat, value in tiers["normal"].stats.items():
                self.assertGreaterEqual(tiers["heroic"].stats[stat], value, f"{key} {stat}")


if __name__ == "__main__":
    unittest.main()
