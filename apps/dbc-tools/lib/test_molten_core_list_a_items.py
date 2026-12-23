"""
The Molten Core list A items (gear stage MC-LIST-A: Lucifron, Magmadar, Gehennas, Garr):
source/items/molten_core_list_a.py.

Checks:
  - the list: 32 items on the `RAID_T1` ladder, keys `mc_` (list B, list C and the hard mode list share the prefix, so
    this test selects its own keys, never a prefix), one declaration per stock entry (20 `base=` items, 12 new), the
    bosses' counts (8 / 8 / 8 / 8), declared boss by boss in route order and in the HANDOFF table's order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/molten-core-rework.md
    ## Loot names for it (Stamina is everywhere, so it is left out); the Right Claw is Agility alone, as the doc says
    (D1 A replaced G5's Crit: `primary_only=True`, the LS2 opt-out, pinned by its own test); when the nested docs repo
    is present (set MOLTEN_CORE_GEAR_DOCS_DIR to the docs root, the test appends `dungeons/` itself) the hub's table
    and the loot copy docs/dungeons/raid-loot-t1.md "### Molten Core" are parsed: the two agree row for row (86 rows)
    and this file's table equals the rows of its four bosses (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - levels: every Normal tier is 66 Epic and every Heroic tier 76 Epic with the Heroic flag, required level 60 on every
    tier of every item (the seven below-60 stock rows of HANDOFF 12.1 are three in this list), Bind on Pickup on every
    tier; the stock rows are pinned from a live read (2026-12-22, before the write run only);
  - every shape the list names exists; jewelry carries secondaries only; the tank stats sit on the four tank pieces;
  - sockets: exactly the four picks (colors and bonuses), on both tiers, nowhere else;
  - the alter columns: the three Fire and Shadow resistances cleared, no random property, AllowableClass and
    AllowableRace -1, FlagsExtra 0, the three unique-equipped flags kept, set 261 kept on the Right Claw only, maxcount
    1 on the Right Claw and the Sorcerous Dagger;
  - the effects: the seven items name a `scale="budget"` spell of molten_core_effects.py; no stock effect spell stays
    on any tier, no other item has a spell; the 0.7 discount and the shared limit category;
  - weapons: speed, built DPS per tier, the G10 lifts (none are needed), the Heroic tier above the Normal one;
  - the materialized rows: every shape stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration and in the quest reward lock, not
    one of this stage's 58 stock bases, not a crafted-set look, not one of the two BWL ids, and (when the docs are
    present) not named in the unbuilt designs.

Every check passes before and after the write run (RB-109, HANDOFF section 14): stock values (levels, stats, flags,
spell slots, bonding, resistances) are pinned only while no lock line holds one of this list's keys; names exclude this
list's own minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_molten_core_list_a_items.py
"""

from __future__ import annotations

import glob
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
DUNGEONS_DIR = DOCS_DIR / "dungeons"

LUCIFRON, MAGMADAR, GEHENNAS, GARR = "Lucifron", "Magmadar", "Gehennas", "Garr"
BOSS_COUNT = {LUCIFRON: 8, MAGMADAR: 8, GEHENNAS: 8, GARR: 8}
BOSS_ORDER = [LUCIFRON, MAGMADAR, GEHENNAS, GARR]

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order), in the HANDOFF table's order.
LIST = {
    "mc_cuffs_of_the_unwoven_curse": (LUCIFRON, None, "Int Mastery Proc"),
    "mc_manastorm_leggings": (LUCIFRON, 18872, "Spi Mastery Proc"),
    "mc_choker_of_enlightenment": (LUCIFRON, 17109, "CDH Proc"),
    "mc_heavy_dark_iron_ring": (LUCIFRON, 18879, "Vers"),
    "mc_lucifrons_lifted_doom": (LUCIFRON, None, "Int Vers"),
    "mc_doomspitter": (LUCIFRON, None, "Agi Vers Proc"),
    "mc_crimson_shocker": (LUCIFRON, 17077, "Int Mastery CDH"),
    "mc_libram_of_lifted_curses": (LUCIFRON, None, "Int CDH"),
    "mc_belt_of_the_unfrenzied_hound": (MAGMADAR, None, "Agi Dodge Vers"),
    "mc_bracers_of_the_quenched_rune": (MAGMADAR, None, "Int CDH Vers"),
    "mc_medallion_of_steadfast_might": (MAGMADAR, 17065, "Haste Vers"),
    "mc_frenzied_hounds_fang": (MAGMADAR, None, "Agi Proc"),
    "mc_eskhandars_right_claw": (MAGMADAR, 18203, "Agi"),
    "mc_earthshaker": (MAGMADAR, 17073, "Str Vers"),
    "mc_strikers_mark": (MAGMADAR, 17069, "Agi Crit Vers"),
    "mc_idol_of_the_frenzied_pack": (MAGMADAR, None, "Agi Mastery"),
    "mc_robe_of_volatile_power": (GEHENNAS, 19145, "Int Crit Proc"),
    "mc_wraps_of_the_burned_off_curse": (GEHENNAS, None, "Spi Vers CDH"),
    "mc_cord_of_the_doused_rune": (GEHENNAS, None, "Spi Crit Proc"),
    "mc_sabatons_of_the_flamewalker": (GEHENNAS, 19144, "Agi Mastery CDH"),
    "mc_flamewaker_legplates": (GEHENNAS, 18861, "Str Dodge Mastery"),
    "mc_cloak_of_rained_ash": (GEHENNAS, None, "Spi Vers Proc"),
    "mc_ring_of_spell_power": (GEHENNAS, 19147, "Proc"),
    "mc_sorcerous_dagger": (GEHENNAS, 18878, "Int Mastery CDH"),
    "mc_deep_earth_spaulders": (GARR, 18829, "Int Vers CDH"),
    "mc_rubble_bound_bracers": (GARR, None, "Str Dodge Mastery"),
    "mc_magma_tempered_boots": (GARR, 18824, "Int Mastery Proc"),
    "mc_quick_strike_ring": (GARR, 18821, "Haste CDH"),
    "mc_gutgore_ripper": (GARR, 17071, "Agi Vers"),
    "mc_aurastone_hammer": (GARR, 17105, "Spi Vers CDH"),
    "mc_brutality_blade": (GARR, 18832, "Agi Crit Vers"),
    "mc_drillborer_disk": (GARR, 17066, "Str Block"),
}
# Ruled gains over the doc's stat cell: none. G5 A gave the Right Claw Crit (Solo); the user's ruling after wave 1
# (D1 A, 2026-12-22) took it back, so the Claw reads as the doc says, "Agility; keeps its haste proc".
RULED_GAINS: dict[str, set[str]] = {}
# The Right Claw's materialized item_template stat lines with the opt-out, (stat type, value): Agility 3 takes the whole
# budget, Stamina 7 is the tier's baseline.
CLAW_STAT_LINES = {"normal": [(3, 8), (7, 11)], "heroic": [(3, 9), (7, 14)]}
NAMES = {
    "mc_cuffs_of_the_unwoven_curse": "Cuffs of the Unwoven Curse",
    "mc_manastorm_leggings": "Manastorm Leggings",
    "mc_choker_of_enlightenment": "Choker of Enlightenment",
    "mc_heavy_dark_iron_ring": "Heavy Dark Iron Ring",
    "mc_lucifrons_lifted_doom": "Lucifron's Lifted Doom",
    "mc_doomspitter": "Doomspitter",
    "mc_crimson_shocker": "Crimson Shocker",
    "mc_libram_of_lifted_curses": "Libram of Lifted Curses",
    "mc_belt_of_the_unfrenzied_hound": "Belt of the Unfrenzied Hound",
    "mc_bracers_of_the_quenched_rune": "Bracers of the Quenched Rune",
    "mc_medallion_of_steadfast_might": "Medallion of Steadfast Might",
    "mc_frenzied_hounds_fang": "Frenzied Hound's Fang",
    "mc_eskhandars_right_claw": "Eskhandar's Right Claw",
    "mc_earthshaker": "Earthshaker",
    "mc_strikers_mark": "Striker's Mark",
    "mc_idol_of_the_frenzied_pack": "Idol of the Frenzied Pack",
    "mc_robe_of_volatile_power": "Robe of Volatile Power",
    "mc_wraps_of_the_burned_off_curse": "Wraps of the Burned-Off Curse",
    "mc_cord_of_the_doused_rune": "Cord of the Doused Rune",
    "mc_sabatons_of_the_flamewalker": "Sabatons of the Flamewalker",
    "mc_flamewaker_legplates": "Flamewaker Legplates",
    "mc_cloak_of_rained_ash": "Cloak of Rained Ash",
    "mc_ring_of_spell_power": "Ring of Spell Power",
    "mc_sorcerous_dagger": "Sorcerous Dagger",
    "mc_deep_earth_spaulders": "Deep Earth Spaulders",
    "mc_rubble_bound_bracers": "Rubble-Bound Bracers",
    "mc_magma_tempered_boots": "Magma Tempered Boots",
    "mc_quick_strike_ring": "Quick Strike Ring",
    "mc_gutgore_ripper": "Gutgore Ripper",
    "mc_aurastone_hammer": "Aurastone Hammer",
    "mc_brutality_blade": "Brutality Blade",
    "mc_drillborer_disk": "Drillborer Disk",
}
# The doc's (Type, Slot) cells per item (the doc's spelling).
TYPES = {
    "mc_cuffs_of_the_unwoven_curse": ("Cloth", "Wrist"),
    "mc_manastorm_leggings": ("Cloth", "Legs"),
    "mc_choker_of_enlightenment": ("Neck", "Neck"),
    "mc_heavy_dark_iron_ring": ("Ring", "Finger"),
    "mc_lucifrons_lifted_doom": ("Trinket", "Trinket"),
    "mc_doomspitter": ("Crossbow", "Ranged"),
    "mc_crimson_shocker": ("Wand", "Ranged"),
    "mc_libram_of_lifted_curses": ("Relic", "Relic"),
    "mc_belt_of_the_unfrenzied_hound": ("Leather", "Waist"),
    "mc_bracers_of_the_quenched_rune": ("Plate", "Wrist"),
    "mc_medallion_of_steadfast_might": ("Neck", "Neck"),
    "mc_frenzied_hounds_fang": ("Trinket", "Trinket"),
    "mc_eskhandars_right_claw": ("Fist weapon", "Main-hand"),
    "mc_earthshaker": ("Mace", "Two-hand"),
    "mc_strikers_mark": ("Bow", "Ranged"),
    "mc_idol_of_the_frenzied_pack": ("Relic", "Relic"),
    "mc_robe_of_volatile_power": ("Cloth", "Chest"),
    "mc_wraps_of_the_burned_off_curse": ("Cloth", "Wrist"),
    "mc_cord_of_the_doused_rune": ("Leather", "Waist"),
    "mc_sabatons_of_the_flamewalker": ("Mail", "Feet"),
    "mc_flamewaker_legplates": ("Plate", "Legs"),
    "mc_cloak_of_rained_ash": ("Cloak", "Back"),
    "mc_ring_of_spell_power": ("Ring", "Finger"),
    "mc_sorcerous_dagger": ("Dagger", "Main-hand"),
    "mc_deep_earth_spaulders": ("Mail", "Shoulder"),
    "mc_rubble_bound_bracers": ("Plate", "Wrist"),
    "mc_magma_tempered_boots": ("Plate", "Feet"),
    "mc_quick_strike_ring": ("Ring", "Finger"),
    "mc_gutgore_ripper": ("Dagger", "One-hand"),
    "mc_aurastone_hammer": ("Mace", "Main-hand"),
    "mc_brutality_blade": ("Sword", "One-hand"),
    "mc_drillborer_disk": ("Shield", "Off-hand"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Cloth", "Wrist"): {(4, 1, 9)},
    ("Cloth", "Legs"): {(4, 1, 7)},
    ("Cloth", "Chest"): {(4, 1, 20), (4, 1, 5)},
    ("Neck", "Neck"): {(4, 0, 2)},
    ("Ring", "Finger"): {(4, 0, 11)},
    ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Crossbow", "Ranged"): {(2, 18, 26)},
    ("Wand", "Ranged"): {(2, 19, 26)},
    ("Bow", "Ranged"): {(2, 2, 15)},
    ("Relic", "Relic"): {(4, 7, 28), (4, 8, 28)},
    ("Leather", "Waist"): {(4, 2, 6)},
    ("Plate", "Wrist"): {(4, 4, 9)},
    ("Plate", "Legs"): {(4, 4, 7)},
    ("Plate", "Feet"): {(4, 4, 8)},
    ("Mail", "Feet"): {(4, 3, 8)},
    ("Mail", "Shoulder"): {(4, 3, 3)},
    ("Cloak", "Back"): {(4, 1, 16)},
    ("Fist weapon", "Main-hand"): {(2, 13, 21)},
    ("Mace", "Two-hand"): {(2, 5, 17)},
    ("Mace", "Main-hand"): {(2, 4, 21)},
    ("Dagger", "Main-hand"): {(2, 15, 21)},
    ("Dagger", "One-hand"): {(2, 15, 13)},
    ("Sword", "One-hand"): {(2, 7, 13)},
    ("Shield", "Off-hand"): {(4, 6, 14)},
}
# The doc's Boss column spelling -> this file's boss keys (the hub and the tracker agree).
DOC_BOSS = {"Lucifron": LUCIFRON, "Magmadar": MAGMADAR, "Gehennas": GEHENNAS, "Garr": GARR}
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

# The 20 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# This stage's 58 stock bases (the 57 list rows and Thunderstrike 17223): never a look donor (HANDOFF 14.8). Lists B and
# C own the other 38.
STAGE_STOCK = STOCK_ENTRIES | {
    17063, 17072, 17074, 17076, 17082, 17102, 17103, 17104, 17106, 17107, 17110, 17223,                    # B and C
    18803, 18805, 18806, 18808, 18809, 18810, 18811, 18812, 18814, 18815, 18816, 18817, 18820, 18822,
    18823, 18842, 18870, 18875, 19136, 19137, 19138, 19139, 19140, 19142, 19143, 19146,
}
# The live stock rows, read 2026-12-22: (item level, required level, quality). All Epic, Bind on Pickup.
STOCK_ROWS = {17065: (68, 60, 4), 17066: (67, 60, 4), 17069: (69, 60, 4), 17071: (69, 60, 4), 17073: (66, 60, 4),
              17077: (63, 58, 4), 17105: (69, 60, 4), 17109: (65, 60, 4), 18203: (66, 60, 4), 18821: (67, 60, 4),
              18824: (70, 60, 4), 18829: (71, 60, 4), 18832: (70, 60, 4), 18861: (61, 56, 4), 18872: (63, 58, 4),
              18878: (65, 60, 4), 18879: (66, 60, 4), 19144: (68, 60, 4), 19145: (66, 60, 4), 19147: (66, 60, 4)}
# The rows below the level cap: their required level is lifted to 60 (HANDOFF 12.1; three of the seven are here).
BELOW_CAP = {17077: 58, 18861: 56, 18872: 58}
# flags (live 2026-12-22): three rings and blades carry the unique-equipped bit 0x80000 and stay so; no other row has a
# Flags or FlagsExtra bit, a race or class restriction, a suffix or a random property.
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS} | {18821: 524288, 18832: 524288, 18879: 524288}
UNIQUE_FLAG = 0x80000
STOCK_ITEMSET = {entry: 0 for entry in STOCK_ROWS} | {18203: 261}
STOCK_MAXCOUNT = {entry: 0 for entry in STOCK_ROWS} | {18203: 1, 18878: 1}
# The live stock rows' stat lines (stat type, value) before the alters, the dead lines the shapes replace.
STOCK_STATS = {
    17065: ((4, 8), (13, 11), (12, 11), (7, 12)),          # Strength 8, Dodge 11, Defense 11, Stamina 12
    17066: ((15, 13), (7, 11)),                            # Block 13, Stamina 11
    17069: ((31, 15), (7, 12)),                            # Hit 15, Stamina 12
    17071: (),
    17073: (),
    17077: ((5, 15), (7, 10)),                             # Intellect 15, Stamina 10
    17105: ((5, 19), (45, 47), (7, 12)),                   # Intellect 19, Spell Power 47, Stamina 12
    17109: ((5, 8), (6, 8), (45, 15), (7, 11)),            # Intellect 8, Spirit 8, Spell Power 15, Stamina 11
    18203: ((3, 15), (7, 11)),                             # Agility 15, Stamina 11
    18821: ((4, 8), (32, 22), (7, 11)),                    # Strength 8, Crit 22, Stamina 11
    18824: ((5, 19), (6, 13), (45, 10), (7, 17)),          # Intellect 19, Spirit 13, Spell Power 10, Stamina 17
    18829: ((5, 10), (6, 6), (45, 29), (7, 17)),           # Intellect 10, Spirit 6, Spell Power 29, Stamina 17
    18832: ((3, 4), (4, 4), (32, 6), (7, 12)),             # Agility 4, Strength 4, Crit 6, Stamina 12
    18861: ((4, 29), (13, 20), (7, 17)),                   # Strength 29, Dodge 20, Stamina 17
    18872: ((5, 51), (7, 18)),                             # Intellect 51, Stamina 18
    18878: ((5, 28), (45, 33), (7, 11)),                   # Intellect 28, Spell Power 33, Stamina 11
    18879: ((7, 20),),                                     # Stamina 20
    19144: ((5, 40), (7, 16)),                             # Intellect 40, Stamina 16
    19145: ((5, 15), (7, 10), (6, 10), (32, 28)),          # Intellect 15, Stamina 10, Spirit 10, Crit 28
    19147: (),
}
# armor and block of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over
# by accident)
STOCK_ARMOR = {17065: 0, 17066: 2918, 17069: 0, 17071: 0, 17073: 0, 17077: 0, 17105: 0, 17109: 0, 18203: 0, 18821: 0,
               18824: 622, 18829: 392, 18832: 0, 18861: 695, 18872: 95, 18878: 0, 18879: 110, 19144: 358, 19145: 116,
               19147: 0}
STOCK_BLOCK = {entry: 0 for entry in STOCK_ROWS} | {17066: 60}
# The resistances three stock rows carry (live 2026-12-22): the alter clears each on every tier.
STOCK_RESISTANCES = {17077: {"fire_res": 10}, 18824: {"fire_res": 8}, 18861: {"fire_res": 11, "shadow_res": 11}}
# The stock weapons (delay ms, min, max) and their DPS.
STOCK_WEAPONS = {
    18203: (1500, 50.4, 93.6), 17071: (1800, 63.0, 119.0), 17073: (3500, 175.0, 263.0), 17069: (2500, 84.7, 157.3),
    17077: (2000, 66.934, 124.306), 17105: (2700, 97.4673, 181.011), 18832: (2500, 90.3, 167.7),
    18878: (1400, 49.4508, 91.8372),
}
STOCK_DPS = {"mc_eskhandars_right_claw": 48.0, "mc_gutgore_ripper": 50.56, "mc_earthshaker": 62.57,
             "mc_strikers_mark": 48.4, "mc_crimson_shocker": 47.81, "mc_aurastone_hammer": 51.57,
             "mc_brutality_blade": 51.6, "mc_sorcerous_dagger": 50.46}
# The stock spell slots (live 2026-12-22): entry -> {slot: (spell id, trigger)}. The effect items' slots are replaced by
# FX's spells; every other row's slots are absorbed by the budget.
STOCK_SPELL_SLOTS = {
    17066: {1: (15438, 1), 3: (22852, 1)}, 17069: {1: (9332, 1)}, 17071: {1: (21151, 2)},
    17073: {1: (21152, 2), 2: (9332, 1)}, 17105: {1: (21363, 1)}, 18203: {1: (22640, 2)}, 18821: {2: (9336, 1)},
    18872: {1: (21640, 1)}, 18879: {1: (13383, 1)}, 19144: {1: (9336, 1)}, 19145: {2: (14047, 1)},
    19147: {1: (18050, 1)},
}
STOCK_SPELL_IDS = {spell for slots in STOCK_SPELL_SLOTS.values() for spell, _ in slots.values()}

# Sockets (G17): key -> (colors, bonus enchant). Red 2, blue 8 (the Socket enum values).
SOCKETS = {
    "mc_cuffs_of_the_unwoven_curse": ((2,), 3267),        # red, +4 Haste (Mastery first)
    "mc_belt_of_the_unfrenzied_hound": ((8,), 2871),      # blue, +4 Dodge (a tank belt)
    "mc_cord_of_the_doused_rune": ((2,), 2874),           # red, +4 Crit (Crit first)
    "mc_rubble_bound_bracers": ((8,), 2871),              # blue, +4 Dodge (a tank piece)
}
# Two-handers, trinkets, jewelry, shields, relics and ranged weapons never carry a socket (HANDOFF 14.7).
NEVER_SOCKETS = {"mc_choker_of_enlightenment", "mc_heavy_dark_iron_ring", "mc_lucifrons_lifted_doom",
                 "mc_doomspitter", "mc_crimson_shocker", "mc_libram_of_lifted_curses",
                 "mc_medallion_of_steadfast_might", "mc_frenzied_hounds_fang", "mc_earthshaker", "mc_strikers_mark",
                 "mc_idol_of_the_frenzied_pack", "mc_ring_of_spell_power", "mc_quick_strike_ring",
                 "mc_drillborer_disk"}
# The primary-less items carry secondaries only: the two necks and the three rings.
NO_PRIMARY = {"mc_choker_of_enlightenment", "mc_heavy_dark_iron_ring", "mc_medallion_of_steadfast_might",
              "mc_ring_of_spell_power", "mc_quick_strike_ring"}
# Tank stats (Dodge, Parry, Block) sit on the four tank pieces the doc names, never on jewelry.
TANK_STAT_KEYS = {"mc_belt_of_the_unfrenzied_hound", "mc_flamewaker_legplates", "mc_rubble_bound_bracers",
                  "mc_drillborer_disk"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "mc_cuffs_of_the_unwoven_curse": 22667, "mc_lucifrons_lifted_doom": 833, "mc_doomspitter": 20599,
    "mc_libram_of_lifted_curses": 29388, "mc_belt_of_the_unfrenzied_hound": 21675,
    "mc_bracers_of_the_quenched_rune": 19578, "mc_frenzied_hounds_fang": 17904, "mc_idol_of_the_frenzied_pack": 29390,
    "mc_wraps_of_the_burned_off_curse": 19595, "mc_cord_of_the_doused_rune": 16458, "mc_cloak_of_rained_ash": 19526,
    "mc_rubble_bound_bracers": 16546,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: the three resistance
# clears and the bow and the crossbow need no ammo.
CLEARED: dict[str, dict] = {
    "mc_crimson_shocker": {"fire_res": 0}, "mc_flamewaker_legplates": {"fire_res": 0, "shadow_res": 0},
    "mc_magma_tempered_boots": {"fire_res": 0}, "mc_doomspitter": {"ammo_type": 0},
    "mc_strikers_mark": {"ammo_type": 0},
}
RESISTANCE_KEYS = {"mc_crimson_shocker", "mc_flamewaker_legplates", "mc_magma_tempered_boots"}
# No declared multiplier: the bucket-step check passes every weapon on its live role cell; no declared extra DPS.
DECLARED_MULTS: dict[str, float] = {}
DECLARED_EXTRA_DPS: dict[str, float] = {}
WEAPONS = {"mc_doomspitter", "mc_crimson_shocker", "mc_eskhandars_right_claw", "mc_earthshaker", "mc_strikers_mark",
           "mc_sorcerous_dagger", "mc_gutgore_ripper", "mc_aurastone_hammer", "mc_brutality_blade"}
# G10 A: a Normal weapon tier more than 10% under its stock DPS is lifted with `tier_extra_dps`, never above the item's
# own Heroic DPS. None is needed in this list: every stock weapon's Normal tier is within 10% of its stock DPS (the
# furthest, the Brutality Blade, is 7.0% under).
TIER_EXTRA_DPS: dict[str, dict] = {}

TIERS = ("normal", "heroic")
TIER_LEVELS = {"normal": 66, "heroic": 76}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system, plus the lifts, none here).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "mc_doomspitter": (57.1, 68.3),             # the crossbow cell (no stock)
    "mc_crimson_shocker": (45.7, 54.6),         # stock 47.81 (4.4% under): the wand cell
    "mc_eskhandars_right_claw": (48.0, 57.3),   # stock 48.0: the fist cell
    "mc_earthshaker": (61.1, 73.0),             # stock 62.57 (2.4% under): the two-hand cell
    "mc_strikers_mark": (57.1, 68.3),           # stock 48.4: the bow cell, above stock
    "mc_sorcerous_dagger": (48.0, 57.4),        # stock 50.46 (4.9% under)
    "mc_gutgore_ripper": (48.0, 57.3),          # stock 50.56 (5.1% under)
    "mc_aurastone_hammer": (48.0, 57.4),        # stock 51.57 (6.9% under)
    "mc_brutality_blade": (48.0, 57.3),         # stock 51.6 (7.0% under)
}

# Effect items. key -> the item spell's trigger (molten_core_effects.py: the item spell of the family, never a payout
# or a helper spell; FX's READY file, 2026-12-22). Earthshaker's spell is unscaled (a stun: nothing to scale), the other
# six are `scale="budget"` declared at the Heroic tier.
EFFECT_KEYS: dict[str, SpellTrigger] = {
    "mc_lucifrons_lifted_doom": SpellTrigger.USE,
    "mc_frenzied_hounds_fang": SpellTrigger.ON_EQUIP,
    "mc_earthshaker": SpellTrigger.ON_EQUIP,
    "mc_eskhandars_right_claw": SpellTrigger.ON_EQUIP,
    "mc_ring_of_spell_power": SpellTrigger.ON_EQUIP,
    "mc_gutgore_ripper": SpellTrigger.ON_EQUIP,
    "mc_drillborer_disk": SpellTrigger.ON_EQUIP,
}
EFFECT_SPELLS: dict[str, int] = {
    "mc_lucifrons_lifted_doom": 224600, "mc_frenzied_hounds_fang": 224602, "mc_earthshaker": 224604,
    "mc_eskhandars_right_claw": 224606, "mc_ring_of_spell_power": 224608, "mc_gutgore_ripper": 224610,
    "mc_drillborer_disk": 224612,
}
UNSCALED_EFFECTS = {"mc_earthshaker"}
EFFECT_SPELL_SLICE = range(224600, 224680)  # FX's slice of the `molten_core_items` reservation
EFFECT_ITEMS = set(EFFECT_KEYS)
# The budget multiplier per tier: the role cell (weapons) times the 0.7 effect discount (the Right Claw also pays the
# 0.9 set discount is a separate factor the emitter applies to the set row). The weapons: Earthshaker the two-hand cell
# 0.791 x 0.7, the Right Claw its live conversion 0.453 x 0.7, Gutgore the one-hand cell x 0.7; the shield the tank
# shield cell x 0.7.
EFFECT_MULTS: dict[str, dict[str, float]] = {
    "mc_lucifrons_lifted_doom": {"normal": 0.7, "heroic": 0.7},
    "mc_frenzied_hounds_fang": {"normal": 0.7, "heroic": 0.7},
    "mc_earthshaker": {"normal": 0.5537, "heroic": 0.5537},
    "mc_eskhandars_right_claw": {"normal": 0.3171, "heroic": 0.3171},
    "mc_ring_of_spell_power": {"normal": 0.7, "heroic": 0.7},
    "mc_gutgore_ripper": {"normal": 0.3115, "heroic": 0.3115},
    "mc_drillborer_disk": {"normal": 0.2954, "heroic": 0.2954},
}

# The crafted-set look donors and the two BWL ids on the T2 donor checklist (never donors).
BWL_DONORS = {19339, 19342}
# The unbuilt designs whose entries a look donor must not take (HANDOFF 14.8): every Molten Core design, the T1 raid
# loot and sets, the T2 dragons.
UNBUILT_DESIGN_GLOBS = ("molten-core-*.md", "raid-loot-t1.md", "raid-sets-t1.md", "t2-dragons-rework.md")


def _short(stats_cell: str) -> set[str]:
    """{short stat names} of a doc stats cell ("Agility, Crit; keeps its proc" -> {Agi, Crit}); "extra Stamina" is no
    shape stat and is left out."""
    return {DOC_STATS[s.strip()] for s in stats_cell.split(";")[0].split(",") if s.strip() in DOC_STATS}


def stat_names(decl) -> set[str]:
    """The stats a declaration's shapes name, as the doc spells them (Stamina left out)."""
    names = set()
    for shape in (decl.primary, decl.secondary):
        if shape is None or shape == NULL_PRIMARY_SHAPE:
            continue
        shape = shape.split(",")[0]
        for part in shape.replace(" (Solo)", "").replace(" (Any)", "").split("/"):
            names.add(part.strip())
    return names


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


def _item_name(cell: str) -> str:
    """The doc's item cell without bold marks and the stock entry number ("Robe of Volatile Power 19145")."""
    return re.sub(r"\s+\d+$", "", cell.strip().strip("*").strip())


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


def materialize(decls: dict):
    """({key: {tier name: Built}}, the FrozenRoleCells used, the `item_emit.build` emission, {key: ResolvedItem}): each
    item resolved the way `item_variants.expand` does it (the frozen role cells lock, the physical cells a caster
    weapon reads, the effect discount, sockets) with a synthetic entry for every minted tier and new item (the write
    run mints the real ones). A copy of an effect spell for the non-reference tiers is not built here
    (`ResolvedTier.spells` stays None: the declaration's 76 spell)."""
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


def _quest_reward_entries() -> set[int]:
    """The stock entries source/items/quest_rewards.lock hands to the quest reward declarations (a look donor never
    takes one: the alter owns the entry)."""
    lock = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
    return {int(line.split()[0]) for line in lock.read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.startswith("#") and line.split()[0].isdigit()}


class MoltenCoreListAItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text): lists B and C and the hard mode list included
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 32)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 20)  # 19 alters and the Right Claw ("Keep" in the tracker)
        self.assertEqual(len(self.decls) - len(bases), 12)  # twelve new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "raid_t1", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("mc_") and not key.startswith(("mc_token", "mchm_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared boss by boss in route order (Lucifron, Magmadar, Gehennas, Garr), in this file's table order
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertFalse(STOCK_ENTRIES & _quest_reward_entries(), "a quest reward lock line owns a list entry")
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 32

    def test_the_doc_stats(self):
        for key, (_, _, stats) in LIST.items():
            wanted = {STAT_NAMES[s] for s in stats.split()} | RULED_GAINS.get(key, set())
            decl = self.decls[key]
            self.assertEqual(stat_names(decl), wanted, key)
            # a primary shape names exactly one primary; a secondary shape only secondaries
            if decl.primary is not None:
                self.assertEqual(len(stat_names(decl) & PRIMARIES), 1, key)
            else:
                self.assertEqual(len(stat_names(decl) & PRIMARIES), 0, key)
            secondary = (decl.secondary or "").split(",")[0]
            self.assertFalse(set(secondary.replace(" (Solo)", "").replace(" (Any)", "").split("/")) & PRIMARIES, key)

    def test_the_doc_tables_when_present(self):
        """The hub doc's list and the raid-loot tracker's copy, parsed: the two agree row for row (all 86 rows), and
        this file's names, boss, call, type, slot and stats equal the rows of its four bosses. The docs/ checkout is a
        nested private repo and may be absent (CI): a skip. MOLTEN_CORE_GEAR_DOCS_DIR names the docs root."""
        main = DUNGEONS_DIR / "molten-core-rework.md"
        copy = DUNGEONS_DIR / "raid-loot-t1.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/molten-core-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub's table is Type | Slot | Stats | Item | Boss | Call; the tracker's is Boss | Item | Call | Type | Slot
        # | Stats (new items are bold, stock items carry their entry)
        hub = [(c[4], _item_name(c[3]), c[5], c[0], c[1], _short(c[2]))
               for c in _table(main, r"^\| Type \| Slot \| Stats \| Item \| Boss \| Call \|", r"^\*\*Hard mode", 6)]
        tracker = [(c[0], _item_name(c[1]), c[2], c[3], c[4], _short(c[5]))
                   for c in _table(copy, r"^### Molten Core\s*$", r"^\*\*Hard mode", 6)]
        self.assertEqual(len(hub), 86)
        self.assertEqual(sorted(hub, key=lambda r: r[1]), sorted(tracker, key=lambda r: r[1]))  # the two agree
        parsed = {item: (DOC_BOSS[boss], call, kind, slot, stats)
                  for boss, item, call, kind, slot, stats in hub if boss in DOC_BOSS}
        self.assertEqual(set(parsed), set(by_name))
        for name, (boss, call, kind, slot, stats) in parsed.items():
            key = by_name[name]
            self.assertEqual(boss, LIST[key][0], key)
            self.assertEqual(call == "Add", LIST[key][1] is None, key)
            self.assertEqual(call == "Keep", key == "mc_eskhandars_right_claw", key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. No alter changes its slot."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        for key, inv in (("mc_eskhandars_right_claw", 21), ("mc_sorcerous_dagger", 21), ("mc_aurastone_hammer", 21),
                         ("mc_earthshaker", 17), ("mc_gutgore_ripper", 13), ("mc_brutality_blade", 13),
                         ("mc_drillborer_disk", 14), ("mc_doomspitter", 26), ("mc_crimson_shocker", 26),
                         ("mc_strikers_mark", 15), ("mc_libram_of_lifted_curses", 28),
                         ("mc_idol_of_the_frenzied_pack", 28), ("mc_robe_of_volatile_power", 20),
                         ("mc_cloak_of_rained_ash", 16), ("mc_lucifrons_lifted_doom", 12),
                         ("mc_frenzied_hounds_fang", 12)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        # the relics: the libram is subclass 7, the idol subclass 8
        for key, subclass in (("mc_libram_of_lifted_curses", 7), ("mc_idol_of_the_frenzied_pack", 8)):
            for tier, built in self.built[key].items():
                self.assertEqual((int(built.row["class"]), int(built.row["subclass"])), (4, subclass), f"{key} {tier}")
        if not self.written:
            for entry, inv in ((18872, 7), (17109, 2), (18879, 11), (17077, 26), (17065, 2), (18203, 21), (17073, 17),
                               (17069, 15), (19145, 20), (19144, 8), (18861, 7), (19147, 11), (18878, 21),
                               (18829, 3), (18824, 8), (18821, 11), (17071, 13), (17105, 21), (18832, 13),
                               (17066, 14)):
                self.assertEqual(int(self.rows[entry]["InventoryType"]), inv, entry)

    def test_stock_names(self):
        """A stock entry's live name is the doc's; a new item's name is free in the live item_template (this list's own
        minted entries excluded: after the write run they carry the same names)."""
        entries = _lock_entries()
        names = {row["name"] for entry, row in self.rows.items() if entry not in entries}
        for key, decl in self.decls.items():
            if decl.base is not None:
                self.assertEqual(self.rows[decl.base]["name"], NAMES[key], key)
            else:
                self.assertNotIn(NAMES[key], names, key)

    # --- levels ---------------------------------------------------------------------------------------------------

    def test_new_items(self):
        for key, decl in self.decls.items():
            if decl.base is not None:
                continue
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # a new boss item binds on pickup
            self.assertIsNotNone(decl.like, key)
            self.assertEqual(decl.name, NAMES[key], key)
            self.assertEqual(decl.ilvl, 66, key)
            self.assertEqual(decl.required_level, 60, key)  # the DSL default, item level - 5 = 61, is above the cap
            self.assertEqual(decl.quality, Quality.EPIC, key)

    def test_stock_levels(self):
        """A stock item is lifted or lowered to 66 Epic (G1): every declaration passes `ilvl=66` and `quality=EPIC`, and
        `required_level=60` exactly on the three rows below 60 (HANDOFF 12.1). The stock rows are Epic, Bind on Pickup,
        with no suffix, no random property, no class or race restriction, no FlagsExtra bit, no limit category (pinned
        before the write run only)."""
        self.assertEqual(set(STOCK_ROWS), STOCK_ENTRIES)
        self.assertEqual({e for e, (_, req, _) in STOCK_ROWS.items() if req < 60}, set(BELOW_CAP))
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            self.assertEqual(decl.ilvl, 66, key)
            self.assertEqual(decl.quality, Quality.EPIC, key)
            self.assertEqual(decl.required_level, 60 if decl.base in BELOW_CAP else None, key)
            self.assertEqual(decl.overrides, (), key)
            if self.written:
                continue  # the write run rewrote the live rows (cleared columns)
            row = self.rows[decl.base]
            level, required, quality = STOCK_ROWS[decl.base]
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["RandomProperty"]), 0, key)
            self.assertEqual(int(row["itemset"]), STOCK_ITEMSET[decl.base], key)
            self.assertEqual(int(row["maxcount"]), STOCK_MAXCOUNT[decl.base], key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)
            self.assertEqual(int(row["AllowableRace"]), -1, key)
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)
            self.assertEqual(int(row["FlagsExtra"]), 0, key)
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR[decl.base], key)
            self.assertEqual(int(row["block"]), STOCK_BLOCK[decl.base], key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), STOCK_RESISTANCES.get(decl.base, {}).get(column, 0),
                                 f"{key} {column}")

    def test_resolved_levels(self):
        """Each tier row: Normal 66 Epic and Heroic 76 Epic with the stock Heroic flag, required level 60 on every tier
        of every item (the three below-cap rows lifted), Bind on Pickup on every tier, two tiers only."""
        for key in self.decls:
            normal = self.built[key]["normal"]
            self.assertEqual(set(self.built[key]), set(TIERS), key)
            for tier, level in TIER_LEVELS.items():
                row = self.built[key][tier].row
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                                 (level, 60, int(Quality.EPIC)), f"{key} {tier}")
                self.assertEqual(int(row["bonding"]), 1, f"{key} {tier}")  # BoP on every tier
            self.assertTrue(int(self.built[key]["heroic"].row["Flags"]) & 0x8, key)  # the stock Heroic flag
            self.assertFalse(int(normal.row["Flags"]) & 0x8, key)

    # --- shapes ---------------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog under the id the live catalog gives it (no new shape is
        needed in this list)."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, by_name, f"{key}: {name}")
        for name, shape_id in (("Mastery/Proc", 75), ("Proc/CDH", 86), ("Versatility (Solo)", 28),
                               ("Versatility/Proc", 85), ("Mastery/CDH", 84), ("Dodge/Versatility", 87),
                               ("CDH/Versatility", 74), ("Haste/Versatility", 35), ("Proc (Solo)", 73),
                               ("Crit (Solo)", 25), ("Crit/Versatility", 32), ("Crit/Proc", 39),
                               ("Dodge/Mastery", 59), ("Haste/CDH", 38), ("Block (Solo)", 56), ("CDH (Solo)", 72),
                               ("Mastery (Solo)", 27), ("Mastery/Versatility", 36)):
            self.assertEqual(by_name[name]["shape_id"], shape_id, name)
        # the shape that carries a ring's two stats: Quick Strike Ring is shape 38
        self.assertEqual(self.decls["mc_quick_strike_ring"].secondary, "Haste/CDH")
        # no three-secondary shape on this list (the doc names at most two)
        self.assertEqual({k for k, d in self.decls.items() if (d.secondary or "").count("/") == 2}, set())

    def test_secondary_counts(self):
        """The list's secondary split: the Right Claw with none (D1 A), nine items with one secondary (the Solo
        secondaries) and twenty-two with two."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            secondaries += sorted(RULED_GAINS.get(key, set()))
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {0: 1, 1: 9, 2: 22})
        self.assertEqual(by_count[0], ["mc_eskhandars_right_claw"])
        self.assertEqual(set(by_count[1]), {
            "mc_heavy_dark_iron_ring", "mc_lucifrons_lifted_doom", "mc_libram_of_lifted_curses",
            "mc_frenzied_hounds_fang", "mc_earthshaker", "mc_idol_of_the_frenzied_pack",
            "mc_ring_of_spell_power", "mc_gutgore_ripper", "mc_drillborer_disk",
        })

    def test_primary_less_items(self):
        """The two necks and the three rings have no primary: secondaries only, share 0, and no tank stat on them
        (jewelry never carries Dodge, Parry, Block or MP5)."""
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
        # the trinkets and the relics are primary items (the doc names a primary for each)
        for key in ("mc_lucifrons_lifted_doom", "mc_frenzied_hounds_fang", "mc_libram_of_lifted_curses",
                    "mc_idol_of_the_frenzied_pack"):
            self.assertIsNotNone(self.decls[key].primary, key)

    def test_the_primary_only_claw(self):
        """The Right Claw is primary only (D1 A, user 2026-12-22): Agility and no secondary, `primary_only=True` (the
        opt-out of the level 60 LS2 Solo secondary), so both tiers keep primary_share 10000 and the freed budget is
        Agility (Normal 8, Heroic 9; Crit (Solo) at 8000 read 6 / Crit 2 and 7 / Crit 3). Nobody else in the list opts
        out or sets a share but the five jewelry rows (0). Set 261 and the rebuilt haste proc stay (other tests)."""
        shares = {k: d.primary_share for k, d in self.decls.items() if d.primary_share is not None}
        self.assertEqual(shares, {k: 0 for k in NO_PRIMARY})
        self.assertEqual({k for k, d in self.decls.items() if d.primary_only}, {"mc_eskhandars_right_claw"})
        claw = self.decls["mc_eskhandars_right_claw"]
        self.assertEqual((claw.primary, claw.secondary), ("Agility (Solo)", None))
        for tier in TIERS:
            built = self.built["mc_eskhandars_right_claw"][tier]
            self.assertEqual(int(built.plan["itemization"]["primary_share"]), 10000, tier)
            self.assertEqual(built.stats, {"Agi": CLAW_STAT_LINES[tier][0][1]}, tier)
            lines = sorted((int(built.row[f"stat_type{n}"]), int(built.row[f"stat_value{n}"])) for n in range(1, 11)
                           if int(built.row[f"stat_value{n}"]))
            self.assertEqual(lines, CLAW_STAT_LINES[tier], tier)
            self.assertEqual(int(built.row["itemset"]), 261, tier)

    def test_tank_stats(self):
        """Dodge and Block go on the four tank pieces the doc names and nowhere else in this list; each is a Strength
        piece except the Agility belt."""
        tank = {k for k, d in self.decls.items() if re.search(r"Dodge|Parry|Block", d.secondary or "")}
        self.assertEqual(tank, TANK_STAT_KEYS)
        for key in TANK_STAT_KEYS - {"mc_belt_of_the_unfrenzied_hound"}:
            self.assertEqual(self.decls[key].primary, "Strength (Solo)", key)
        self.assertEqual(self.decls["mc_belt_of_the_unfrenzied_hound"].primary, "Agility (Solo)")

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        """Exactly four sockets, one per boss, on an add that is a standalone armor piece: red on the two damage and
        healing pieces (+4 Haste on the Cuffs, +4 Crit on the Cord), blue on the two tank pieces (+4 Dodge), on both
        tiers. Nothing else carries one (two-handers, trinkets, jewelry, shields, ranged weapons, relics)."""
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.base is not None:
                self.assertIsNone(decl.sockets, key)  # the alters keep their stock shape: sockets are on the adds
        for key in self.decls:
            for tier, built in self.built[key].items():
                colors = tuple(int(built.row[f"socketColor_{n}"]) for n in (1, 2, 3))
                bonus = int(built.row["socketBonus"])
                if key in SOCKETS:
                    want, want_bonus = SOCKETS[key]
                    self.assertEqual(colors, want + (0,) * (3 - len(want)), f"{key} {tier}")
                    self.assertEqual(bonus, want_bonus, f"{key} {tier}")
                else:
                    self.assertEqual(colors, (0, 0, 0), f"{key} {tier}")
        # one per boss, on a new item
        self.assertEqual(sorted(LIST[k][0] for k in SOCKETS), sorted(BOSS_ORDER))
        self.assertTrue(all(LIST[k][1] is None for k in SOCKETS))

    def test_column_edits(self):
        """The list changes no stock entry's class, subclass, slot, flag or set: the only columns a declaration sets are
        Bind on Pickup on every new item, the resistance clears on the three rows that carry one and `ammo_type` 0 on
        the bow and the crossbow. The shape replaces the dead lines; the one `extra_stamina` is the Heavy Dark Iron
        Ring's."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(CLEARED.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            if key == "mc_doomspitter":
                want["ammo_type"] = 0
            self.assertEqual(columns, want, key)
            self.assertNotIn("itemset", columns, key)  # set 261 stays on the Right Claw (G8): no column on any row
            self.assertNotIn("Flags", columns, key)
            self.assertNotIn("AllowableClass", columns, key)
            self.assertNotIn("AllowableRace", columns, key)
            self.assertNotIn("FlagsExtra", columns, key)
        self.assertEqual({k for k, d in self.decls.items() if any(c in dict(d.columns) for c in RESISTANCES)},
                         RESISTANCE_KEYS)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina},
                         {"mc_heavy_dark_iron_ring": 0.25})

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix, no class restriction, and no
        race restriction or FlagsExtra bit (a faction or class bit would lock the item to one side); the bow and the
        crossbow need no ammo; the Right Claw alone keeps set 261 and the three flagged rows keep their unique bit."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableRace"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row.get("FlagsExtra") or 0), 0, f"{key} {tier}")
                if key in ("mc_doomspitter", "mc_strikers_mark"):
                    self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")
                # G8: set 261 stays on both tiers of the Right Claw; no other row is in a set
                self.assertEqual(int(built.row["itemset"]), 261 if key == "mc_eskhandars_right_claw" else 0,
                                 f"{key} {tier}")
                # the unique-equipped flag: the three stock rows keep it, nothing else carries it (the effect items
                # take a limit category at the write run instead)
                unique = key in ("mc_heavy_dark_iron_ring", "mc_quick_strike_ring", "mc_brutality_blade")
                self.assertEqual(bool(int(built.row["Flags"]) & UNIQUE_FLAG), unique, f"{key} {tier}")
                # maxcount 1 stays on the Right Claw and the Sorcerous Dagger (stock)
                maxcount = 1 if key in ("mc_eskhandars_right_claw", "mc_sorcerous_dagger") else 0
                self.assertEqual(int(built.row["maxcount"]), maxcount, f"{key} {tier}")
        if not self.written:
            for key in RESISTANCE_KEYS:
                entry = self.decls[key].base
                self.assertTrue(any(int(self.rows[entry][c]) for c in RESISTANCES), key)  # the stock row carried one

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the bucket-step check accepted every weapon on its live role cell
        for key in WEAPONS - set(DECLARED_MULTS):
            self.assertIsNone(self.decls[key].budget_mult, key)
        # nobody declares DPS
        extra = {k: d.extra_dps for k, d in self.decls.items() if d.extra_dps is not None}
        self.assertEqual(extra, DECLARED_EXTRA_DPS)
        # G10 A: the Normal DPS lifts are the only per-tier DPS declarations, on the Normal tier alone
        lifts = {k: dict(d.tier_extra_dps) for k, d in self.decls.items() if d.tier_extra_dps}
        self.assertEqual(lifts, TIER_EXTRA_DPS)
        for key, fractions in lifts.items():
            self.assertEqual(set(fractions), {"normal"}, key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_effect_items(self):
        """Seven items carry an effect: Lucifron's Lifted Doom (a Use), Frenzied Hound's Fang, Earthshaker, Eskhandar's
        Right Claw, Ring of Spell Power, Gutgore Ripper and Drillborer Disk (Equip procs); nobody else declares a spell
        or keeps one. Each names a spell of molten_core_effects.py in FX's slice 224600-224679, the item spell of its
        family (never a payout or a helper), `scale="budget"` except Earthshaker's stun, every tier's row carrying
        exactly that one spell on slot 1 (the per-tier copies are made at the write run)."""
        self.assertEqual({k for k, d in self.decls.items() if d.spells is not None}, set(EFFECT_KEYS))
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())
        self.assertEqual(len(EFFECT_KEYS), 7)
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, EFFECT_SPELLS[key], key)
            self.assertEqual(spell.scale, None if key in UNSCALED_EFFECTS else "budget", key)
            self.assertEqual(spell.charges, 0, key)
            self.assertEqual(spell.ppm, 0.0, key)  # no procs a minute: the proc data is the spell's own (G20)
            self.assertEqual(spell.cooldown, -1, key)  # the cooldown is on the spell, whatever the tier
            self.assertEqual((spell.category, spell.category_cooldown), (0, -1), key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in molten_core_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # FX's slice of the reservation
            if key not in UNSCALED_EFFECTS:  # a scaled spell carries its declaration (the copies are made from it)
                self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"])), (spell.spell_id, int(trigger)),
                                 f"{key} {tier}")
                self.assertEqual(float(row["spellppmRate_1"]), 0.0, f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")

    def test_no_stock_effect_spell_stays(self):
        """No stock effect spell stays on any tier of an effect item (G19): the seven rebuilt effects replace their
        stock slots (Thorns 15438 and the block value 22852, 9332, 21151, 21152, 22640, 18050) on every tier, including
        the stock Normal row, and no other row of the list carries a spell of its own. The seven stock stat spells the
        budget absorbs (21640, 21363, 9336 twice, 13383, 14047, 9332) are cleared on every minted Heroic tier; the stock
        Normal row keeps them in the database, as every `base=` item does (the server clears them at boot, lib/item_emit
        'Spells'). The stock spells are never edited (none is declared here: the live slots are pinned before the write
        run)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        self.assertFalse(STOCK_SPELL_IDS & spell_ids, "a stock spell this repo declares")
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                slots = {int(built.row[f"spellid_{n}"]) for n in range(1, 6)} - {0}
                if key in EFFECT_SPELLS:
                    self.assertEqual(slots, {EFFECT_SPELLS[key]}, f"{key} {tier}")  # no stock spell beside it
                elif tier == "normal" and self.decls[key].base is not None:
                    stock = {spell for spell, _ in STOCK_SPELL_SLOTS.get(self.decls[key].base, {}).values()}
                    self.assertEqual(slots, stock, f"{key} {tier}")  # the absorbed stat slot the server clears
                else:
                    self.assertEqual(slots, set(), f"{key} {tier}")
        self.assertEqual(self.decls["mc_lucifrons_lifted_doom"].spells[0].trigger, SpellTrigger.USE)
        if self.written:
            return
        for entry, slots in STOCK_SPELL_SLOTS.items():
            row = self.rows[entry]
            for slot, (spell, trigger) in slots.items():
                self.assertEqual((int(row[f"spellid_{slot}"]), int(row[f"spelltrigger_{slot}"])), (spell, trigger),
                                 f"{entry} slot {slot}")
            self.assertEqual({n for n in range(1, 6) if int(row[f"spellid_{n}"])}, set(slots), entry)
        for entry in STOCK_ENTRIES - set(STOCK_SPELL_SLOTS):  # no other stock row has a spell slot
            self.assertFalse(any(int(self.rows[entry][f"spellid_{n}"]) for n in range(1, 6)), entry)

    def test_the_effect_discount_and_limit_category(self):
        """The seven effect items pay 0.7 of their budget on every tier (the Right Claw also the 0.9 set discount) and
        want a shared unique-equipped limit category (the write run mints it): nobody else does. The three stock rows
        that carry the unique-equipped flag and no effect keep the flag instead (no limit category)."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, EFFECT_ITEMS)
        for key, tiers in EFFECT_MULTS.items():
            for tier, mult in tiers.items():
                self.assertAlmostEqual(float(self.built[key][tier].plan["itemization"]["budget_mult"]), mult, places=4,
                                       msg=f"{key} {tier}")
        self.assertEqual(set(EFFECT_MULTS), EFFECT_ITEMS)
        for key, decl in self.decls.items():
            self.assertIsNone(decl.unique_equip, key)
            self.assertNotIn("ItemLimitCategory", dict(decl.columns), key)
        lock = TOOL_ROOT / "source" / "items" / "item_limit_ids.lock"
        if lock.is_file() and not self.written:
            text = lock.read_text(encoding="utf-8")
            for key in LIST:
                self.assertNotIn(f" {key}", text, key)  # the write run mints the limit category

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells_are_frozen(self):
        """No physical fallback was needed: every cell the weapons read exists in the lock or resolves from the live
        cells (the write run freezes the new ones)."""
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the donor's or the stock row's, the Heroic
        tier reads more than the Normal one, none is zero, the stock DPS is pinned (before the write run) and the built
        DPS is pinned. G10 A: a Normal tier never reads more than 10% under its stock DPS unless the Heroic tier caps
        it, and a lift never tops the Heroic tier."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(weapons, WEAPONS)
        for key in weapons:
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            decl = self.decls[key]
            source = decl.base if decl.base is not None else decl.like
            self.assertEqual(int(normal.row["delay"]), int(self.rows[source]["delay"]), key)
            self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
            self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
            if key in STOCK_DPS:
                self.assertGreaterEqual(normal.dps, 0.9 * STOCK_DPS[key], key)
                self.assertLessEqual(normal.dps, heroic.dps, key)
        self.assertEqual(set(BUILT_DPS), weapons)
        if not self.written:
            for entry, (delay, low, high) in STOCK_WEAPONS.items():
                row = self.rows[entry]
                self.assertEqual(int(row["delay"]), delay, entry)
                self.assertAlmostEqual(float(row["dmg_min1"]), low, places=2, msg=entry)
                self.assertAlmostEqual(float(row["dmg_max1"]), high, places=2, msg=entry)
                dps = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (delay / 1000)
                key = next(k for k, (_, s, _) in LIST.items() if s == entry)
                self.assertAlmostEqual(dps, STOCK_DPS[key], delta=0.01, msg=entry)
        # armor, trinkets, jewelry, relics and the shield carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Strength or Spirit on a piece that wants another primary, Hit, Defense, spell
        power) are not on any built row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, (_, stock, stats) in LIST.items():
            wanted = set(stats.split()) | RULED_GAINS.get(key, set())
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Str", self.built["mc_quick_strike_ring"][tier].stats, tier)  # Strength goes
            self.assertNotIn("Str", self.built["mc_medallion_of_steadfast_might"][tier].stats, tier)

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it); every item carries
        Stamina."""
        assert_shape_stats_on_every_tier(self, self.decls)
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            wanted = set()
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    wanted |= {STAT_TYPES[s] for s in by_name[name]["stats"]}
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
        relic (a caster weapon's off-budget Spell Power line aside)."""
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

    def test_the_extra_stamina_ring(self):
        """The Heavy Dark Iron Ring carries a quarter more Stamina than the same slot's baseline on both tiers."""
        for tier in TIERS:
            built = self.built["mc_heavy_dark_iron_ring"][tier]
            baseline = self.built["mc_choker_of_enlightenment"][tier]

            def stamina(item):
                return next(int(item.row[f"stat_value{n}"]) for n in range(1, 11)
                            if int(item.row[f"stat_type{n}"]) == 7)

            self.assertGreater(stamina(built), stamina(baseline), tier)

    # --- look donors ----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay): a
        stock item of the doc's type, never another declaration's donor or stock entry (lists B and C and the hard mode
        list included: the registry holds every file), a quest reward lock entry, one of this stage's 58 stock bases,
        one of the two BWL ids on the T2 donor checklist, a crafted set look donor (`lib/crafting_sets_data.py`) nor a
        donor an unbuilt design names (the docs, when present). A stock Molten Core drop is a live read, in the report.
        The visuals are unverified offline. Stats only: the donor's Equip spell is not copied."""
        self.assertEqual(len(DONORS), 12)
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
            for tier, tier_built in self.built[key].items():
                if key not in EFFECT_KEYS:
                    self.assertFalse(any(int(tier_built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        self.assertEqual(len(set(DONORS.values())), 12)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & _quest_reward_entries(), "a donor a quest reward alter owns")
        self.assertFalse(set(DONORS.values()) & STAGE_STOCK)  # this stage's 58 bases
        self.assertFalse(set(DONORS.values()) & BWL_DONORS)  # the T2 donor checklist's two ids
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
        # no donor is an entry an unbuilt design keeps or uses (pinned by name when the docs are checked out)
        docs = [Path(p) for pattern in UNBUILT_DESIGN_GLOBS for p in glob.glob(str(DUNGEONS_DIR / pattern))]
        if len(docs) >= len(UNBUILT_DESIGN_GLOBS):
            text = "\n".join(path.read_text(encoding="utf-8") for path in docs).lower()
            for key, donor in DONORS.items():
                self.assertNotIn(self.rows[donor]["name"].lower(), text, f"{key}: donor {donor}")

    def test_relics_and_ranged_weapons(self):
        """The relics are stats only (no spell on any tier); the crossbow and the bow need no ammo and carry no
        socket; the wand is a wand (class 2, subclass 19)."""
        for key in ("mc_libram_of_lifted_curses", "mc_idol_of_the_frenzied_pack"):
            for tier, built in self.built[key].items():
                self.assertEqual((int(built.row["class"]), int(built.row["InventoryType"])), (4, 28), tier)
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        for key, subclass in (("mc_doomspitter", 18), ("mc_strikers_mark", 2), ("mc_crimson_shocker", 19)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["subclass"]), subclass, f"{key} {tier}")
                self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")


if __name__ == "__main__":
    unittest.main()
