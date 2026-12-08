"""
The Dire Maul West boss list items (wave 6 dungeon items): source/items/dire_maul_west.py.

Checks:
  - the list: 35 items on the dungeon ladder, keys `dmaul_` (the hard mode items are `dmaul_hm_`, another file), one
    declaration per stock entry (33 `base=` items, 2 new), the bosses' counts (Tendris Warpwood 5, Illyanna Ravenoak 4,
    Magister Kalendris 5, Prince Tortheldrin 11, Immol'thar 10), declared boss by boss in kill order (the Prince before
    Immol'thar, ruling 47);
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/dire-maul-rework.md ## Loot
    "The list, by type and slot" names for it (Stamina is everywhere, so it is left out); when the nested docs repo is
    present (set DIRE_MAUL_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's table and the loot
    copy docs/dungeons/dungeon-loot-vanilla.md "### Dire Maul" are parsed and compared with this file's tables (names,
    boss, call, type, slot, stats): the two docs agree on the 35 West rows;
  - the stock rows are pinned from the live read of 2026-12-07 (STOCK_ROWS), and the doc's type and slot: the look donor
    (`like=`) or the stock entry (`base=`) has the class, subclass and InventoryType the doc names; the one slot change
    is Distracting Dagger's InventoryType 22 -> 13;
  - the Normal level of every item: a new item takes its boss's highest stock level (QUESTIONS G1 A: Tendris 61 / 56,
    the Prince 62 / 57), a stock item keeps its stock level; Normal is Rare (the six Uncommon stock rows are raised),
    Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists (the new "Parry/Proc (Any)", shape 108, is in the pending itemization file);
  - jewelry carries secondaries only, the three set pieces' `itemset` on every tier and the ring's unique flag, the
    socket picks, the cleared stock columns, the no-ammo crossbow;
  - the effects: Mindtap Talisman and Vigilance Charm name a `scale="budget"` spell of dire_maul_effects.py in the
    right trigger on every tier, every effect item pays the 0.7 discount, every other stock spell slot is absorbed;
  - the weapons: the DPS of each weapon on both tiers against the stock rows and the frozen role cells;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_west_items.py
"""

from __future__ import annotations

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
from lib.dsl.items import NULL_PRIMARY_SHAPE, Quality, Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

DOCS_DIR = Path(os.environ.get("DIRE_MAUL_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
R, B = Socket.RED, Socket.BLUE

TENDRIS, ILLYANNA, KALENDRIS, PRINCE, IMMOLTHAR = "Tendris", "Illyanna", "Kalendris", "Prince", "Immolthar"
BOSS_COUNT = {TENDRIS: 5, ILLYANNA: 4, KALENDRIS: 5, PRINCE: 11, IMMOLTHAR: 10}
# The Normal item level of a new item per boss (QUESTIONS G1 A, ruled by the user 2026-12-07): the
# highest stock item level among the boss's stock items (the Gnomeregan G1 B rule; live item_template 2026-12-07).
# Required level is the item level - 5. G1 B (the lowest) gives the same two values; G1 C would be 60 / 55 for both.
BOSS_LEVEL = {TENDRIS: 61, PRINCE: 62}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "dmaul_petrified_bark_shield": (TENDRIS, 18352, "Str Block Mastery"),
    "dmaul_stoneflower_staff": (TENDRIS, 18353, "Int Crit"),
    "dmaul_tanglemoss_leggings": (TENDRIS, 18390, "Spi Crit CDH"),
    "dmaul_warpwood_binding": (TENDRIS, 18393, "Agi Crit Mastery"),
    "dmaul_idol_of_the_ironbark": (TENDRIS, None, "Spi Haste Vers"),
    "dmaul_well_balanced_axe": (ILLYANNA, 18347, "Agi Vers"),
    "dmaul_gauntlets_of_accuracy": (ILLYANNA, 18349, "Agi Crit Proc"),
    "dmaul_force_imbued_gauntlets": (ILLYANNA, 18383, "Str Dodge Vers"),
    "dmaul_padres_trousers": (ILLYANNA, 18386, "Spi Haste Mastery"),
    "dmaul_mindtap_talisman": (KALENDRIS, 18371, "Int CDH"),
    "dmaul_flamescarred_shoulders": (KALENDRIS, 18374, "Agi Haste Mastery"),
    "dmaul_elder_magus_pendant": (KALENDRIS, 18397, "Crit CDH"),
    "dmaul_amplifying_cloak": (KALENDRIS, 18350, "Int Haste Proc"),
    "dmaul_magically_sealed_bracers": (KALENDRIS, 18351, "Str Parry Mastery"),
    "dmaul_chestplate_of_tranquility": (PRINCE, 18373, "Int Haste Mastery Vers"),
    "dmaul_bracers_of_the_eclipse": (PRINCE, 18375, "Agi Crit CDH"),
    "dmaul_timeworn_mace": (PRINCE, 18376, "Str Mastery"),
    "dmaul_silvermoon_leggings": (PRINCE, 18378, "Int Haste CDH"),
    "dmaul_eldritch_reinforced_legplates": (PRINCE, 18380, "Str Crit Haste"),
    "dmaul_fluctuating_cloak": (PRINCE, 18382, "Agi Dodge Vers"),
    "dmaul_stoneshatter": (PRINCE, 18388, "Agi Mastery"),
    "dmaul_distracting_dagger": (PRINCE, 18392, "Agi Parry Proc"),
    "dmaul_emerald_flame_ring": (PRINCE, 18395, "Haste Mastery"),
    "dmaul_mind_carver": (PRINCE, 18396, "Int Vers"),
    "dmaul_libram_of_the_shendralar": (PRINCE, None, "Int Haste Mastery"),
    "dmaul_vigilance_charm": (IMMOLTHAR, 18370, "Dodge Vers"),
    "dmaul_blade_of_the_new_moon": (IMMOLTHAR, 18372, "Int Proc"),
    "dmaul_quickdraw_gloves": (IMMOLTHAR, 18377, "Agi Dodge"),
    "dmaul_odious_greaves": (IMMOLTHAR, 18379, "Agi Haste Proc"),
    "dmaul_evil_eye_pendant": (IMMOLTHAR, 18381, "Vers CDH"),
    "dmaul_bile_etched_spaulders": (IMMOLTHAR, 18384, "Str Parry CDH"),
    "dmaul_robe_of_everlasting_night": (IMMOLTHAR, 18385, "Int Crit Haste Mastery"),
    "dmaul_cloak_of_the_cosmos": (IMMOLTHAR, 18389, "Spi Crit CDH"),
    "dmaul_eyestalk_cord": (IMMOLTHAR, 18391, "Spi Vers Proc"),
    "dmaul_demon_howl_wristguards": (IMMOLTHAR, 18394, "Agi Crit Vers"),
}
NAMES = {
    "dmaul_petrified_bark_shield": "Petrified Bark Shield",
    "dmaul_stoneflower_staff": "Stoneflower Staff",
    "dmaul_tanglemoss_leggings": "Tanglemoss Leggings",
    "dmaul_warpwood_binding": "Warpwood Binding",
    "dmaul_idol_of_the_ironbark": "Idol of the Ironbark",
    "dmaul_well_balanced_axe": "Well Balanced Axe",
    "dmaul_gauntlets_of_accuracy": "Gauntlets of Accuracy",
    "dmaul_force_imbued_gauntlets": "Force Imbued Gauntlets",
    "dmaul_padres_trousers": "Padre's Trousers",
    "dmaul_mindtap_talisman": "Mindtap Talisman",
    "dmaul_flamescarred_shoulders": "Flamescarred Shoulders",
    "dmaul_elder_magus_pendant": "Elder Magus Pendant",
    "dmaul_amplifying_cloak": "Amplifying Cloak",
    "dmaul_magically_sealed_bracers": "Magically Sealed Bracers",
    "dmaul_chestplate_of_tranquility": "Chestplate of Tranquility",
    "dmaul_bracers_of_the_eclipse": "Bracers of the Eclipse",
    "dmaul_timeworn_mace": "Timeworn Mace",
    "dmaul_silvermoon_leggings": "Silvermoon Leggings",
    "dmaul_eldritch_reinforced_legplates": "Eldritch Reinforced Legplates",
    "dmaul_fluctuating_cloak": "Fluctuating Cloak",
    "dmaul_stoneshatter": "Stoneshatter",
    "dmaul_distracting_dagger": "Distracting Dagger",
    "dmaul_emerald_flame_ring": "Emerald Flame Ring",
    "dmaul_mind_carver": "Mind Carver",
    "dmaul_libram_of_the_shendralar": "Libram of the Shen'dralar",
    "dmaul_vigilance_charm": "Vigilance Charm",
    "dmaul_blade_of_the_new_moon": "Blade of the New Moon",
    "dmaul_quickdraw_gloves": "Quickdraw Gloves",
    "dmaul_odious_greaves": "Odious Greaves",
    "dmaul_evil_eye_pendant": "Evil Eye Pendant",
    "dmaul_bile_etched_spaulders": "Bile-etched Spaulders",
    "dmaul_robe_of_everlasting_night": "Robe of Everlasting Night",
    "dmaul_cloak_of_the_cosmos": "Cloak of the Cosmos",
    "dmaul_eyestalk_cord": "Eyestalk Cord",
    "dmaul_demon_howl_wristguards": "Demon Howl Wristguards",
}
# The doc's (Type, Slot) cells per item (the hub's spelling).
TYPES = {
    "dmaul_petrified_bark_shield": ("Shield", "Off-hand"),
    "dmaul_stoneflower_staff": ("Staff", "Two-hand"),
    "dmaul_tanglemoss_leggings": ("Leather", "Legs"),
    "dmaul_warpwood_binding": ("Mail", "Waist"),
    "dmaul_idol_of_the_ironbark": ("Relic", "Relic"),
    "dmaul_well_balanced_axe": ("Axe", "One-hand"),
    "dmaul_gauntlets_of_accuracy": ("Mail", "Hands"),
    "dmaul_force_imbued_gauntlets": ("Plate", "Hands"),
    "dmaul_padres_trousers": ("Cloth", "Legs"),
    "dmaul_mindtap_talisman": ("Trinket", "Trinket"),
    "dmaul_flamescarred_shoulders": ("Leather", "Shoulder"),
    "dmaul_elder_magus_pendant": ("Neck", "Neck"),
    "dmaul_amplifying_cloak": ("Cloak", "Back"),
    "dmaul_magically_sealed_bracers": ("Plate", "Wrist"),
    "dmaul_chestplate_of_tranquility": ("Leather", "Chest"),
    "dmaul_bracers_of_the_eclipse": ("Leather", "Wrist"),
    "dmaul_timeworn_mace": ("Mace", "One-hand"),
    "dmaul_silvermoon_leggings": ("Mail", "Legs"),
    "dmaul_eldritch_reinforced_legplates": ("Plate", "Legs"),
    "dmaul_fluctuating_cloak": ("Cloak", "Back"),
    "dmaul_stoneshatter": ("Crossbow", "Ranged"),
    "dmaul_distracting_dagger": ("Dagger", "One-hand"),
    "dmaul_emerald_flame_ring": ("Ring", "Finger"),
    "dmaul_mind_carver": ("Sword", "Main-hand"),
    "dmaul_libram_of_the_shendralar": ("Relic", "Relic"),
    "dmaul_vigilance_charm": ("Trinket", "Trinket"),
    "dmaul_blade_of_the_new_moon": ("Dagger", "One-hand"),
    "dmaul_quickdraw_gloves": ("Leather", "Hands"),
    "dmaul_odious_greaves": ("Mail", "Feet"),
    "dmaul_evil_eye_pendant": ("Neck", "Neck"),
    "dmaul_bile_etched_spaulders": ("Plate", "Shoulder"),
    "dmaul_robe_of_everlasting_night": ("Cloth", "Chest"),
    "dmaul_cloak_of_the_cosmos": ("Cloak", "Back"),
    "dmaul_eyestalk_cord": ("Leather", "Waist"),
    "dmaul_demon_howl_wristguards": ("Mail", "Wrist"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Cloth", "Legs"): {(4, 1, 7)}, ("Cloth", "Chest"): {(4, 1, 5), (4, 1, 20)},
    ("Leather", "Legs"): {(4, 2, 7)}, ("Leather", "Shoulder"): {(4, 2, 3)},
    ("Leather", "Chest"): {(4, 2, 5), (4, 2, 20)},
    ("Leather", "Wrist"): {(4, 2, 9)}, ("Leather", "Hands"): {(4, 2, 10)}, ("Leather", "Waist"): {(4, 2, 6)},
    ("Mail", "Waist"): {(4, 3, 6)}, ("Mail", "Hands"): {(4, 3, 10)}, ("Mail", "Legs"): {(4, 3, 7)},
    ("Mail", "Feet"): {(4, 3, 8)}, ("Mail", "Wrist"): {(4, 3, 9)},
    ("Plate", "Hands"): {(4, 4, 10)}, ("Plate", "Wrist"): {(4, 4, 9)}, ("Plate", "Legs"): {(4, 4, 7)},
    ("Plate", "Shoulder"): {(4, 4, 3)},
    ("Cloak", "Back"): {(4, 1, 16)}, ("Neck", "Neck"): {(4, 0, 2)}, ("Ring", "Finger"): {(4, 0, 11)},
    ("Trinket", "Trinket"): {(4, 0, 12)}, ("Shield", "Off-hand"): {(4, 6, 14)},
    ("Relic", "Relic"): {(4, 7, 28), (4, 8, 28)},  # a libram (7) or an idol (8)
    ("Axe", "One-hand"): {(2, 0, 13)}, ("Mace", "One-hand"): {(2, 4, 13)},
    ("Dagger", "One-hand"): {(2, 15, 13), (2, 15, 22)},
    ("Sword", "Main-hand"): {(2, 7, 21)}, ("Staff", "Two-hand"): {(2, 10, 17)}, ("Crossbow", "Ranged"): {(2, 18, 26)},
}
# The hub's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Tendris Warpwood": TENDRIS, "Illyanna Ravenoak": ILLYANNA, "Magister Kalendris": KALENDRIS,
            "Prince Tortheldrin": PRINCE, "Immol'thar": IMMOLTHAR}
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

# The one shape this list added, in the pending itemization file `rev_dire_maul_gear_shapes.sql` (ids from 105): the
# rule-free copy of 77 Parry/Proc (a Strength rule), like 83 Parry/Versatility (Any) and 104 Parry/Mastery (Any).
# Name: (shape id, item_template stat types).
NEW_SHAPES = {"Parry/Proc (Any)": (108, [14, 33])}
NEW_SHAPE_USERS = {"Parry/Proc (Any)": {"dmaul_distracting_dagger"}}

# The 33 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# The six Uncommon stock rows (Rare on Normal: `quality=RARE`); every other stock row is Rare already.
UNCOMMON = {"dmaul_petrified_bark_shield", "dmaul_stoneflower_staff", "dmaul_well_balanced_axe",
            "dmaul_gauntlets_of_accuracy", "dmaul_amplifying_cloak", "dmaul_magically_sealed_bracers"}
# The live stock rows, read 2026-12-07 (HANDOFF 1.3 and 3.4; the write run rewrites them, so the pins are checked only
# before it): entry -> (Quality, ItemLevel, RequiredLevel, (class, subclass, InventoryType), stat lines (type, value),
# spell slots (spell id, trigger), weapon DPS, Fire resistance, RandomProperty).
STOCK_ROWS = {
    18347: (2, 61, 56, (2, 0, 13), ((3, 11),), (), 36.32, 0, 0),  # Well Balanced Axe
    18349: (2, 61, 56, (4, 3, 10), ((3, 15),), ((15464, 1),), 0, 0, 0),  # Gauntlets of Accuracy
    18350: (2, 61, 56, (4, 1, 16), (), ((9346, 1),), 0, 0, 0),  # Amplifying Cloak
    18351: (2, 61, 56, (4, 4, 9), (), ((7516, 1),), 0, 0, 0),  # Magically Sealed Bracers
    18352: (2, 61, 56, (4, 6, 14), (), ((22852, 1),), 0, 0, 0),  # Petrified Bark Shield
    18353: (2, 61, 56, (2, 10, 17), ((5, 24),), ((18384, 1),), 47.33, 0, 0),  # Stoneflower Staff
    18370: (3, 62, 57, (4, 0, 12), (), ((13670, 1),), 0, 0, 0),  # Vigilance Charm
    18371: (3, 61, 56, (4, 0, 12), (), ((21366, 1),), 0, 0, 0),  # Mindtap Talisman
    18372: (3, 62, 57, (2, 15, 13), ((45, 15), (7, 9)), (), 45.71, 0, 0),  # Blade of the New Moon
    18373: (3, 62, 57, (4, 2, 5), ((5, 20), (6, 6), (45, 22), (7, 15)), (), 0, 0, 0),  # Chestplate of Tranquility
    18374: (3, 62, 57, (4, 2, 3), ((3, 17), (4, 17), (7, 11)), (), 0, 10, 0),  # Flamescarred Shoulders
    18375: (3, 62, 57, (4, 2, 9), ((3, 25), (7, 9)), ((14027, 1),), 0, 0, 0),  # Bracers of the Eclipse
    18376: (3, 62, 57, (2, 4, 13), ((4, 16), (7, 9)), (), 40.68, 0, 0),  # Timeworn Mace
    18377: (3, 62, 57, (4, 2, 10), ((3, 10), (4, 9), (13, 15), (7, 11)), (), 0, 0, 0),  # Quickdraw Gloves
    18378: (3, 62, 57, (4, 3, 7), ((5, 15), (6, 9), (3, 6), (45, 17), (7, 15)), (), 0, 0, 0),  # Silvermoon Leggings
    18379: (3, 62, 57, (4, 3, 8), ((5, 34), (7, 11)), ((9332, 1),), 0, 0, 0),  # Odious Greaves
    18380: (3, 62, 57, (4, 4, 7), ((4, 18), (3, 11), (32, 16), (7, 15)), (), 0, 0, 0),  # Eldritch Reinforced Legplates
    18381: (3, 62, 57, (4, 0, 2), ((3, 15), (12, 10), (7, 9)), (), 0, 0, 0),  # Evil Eye Pendant
    18382: (3, 62, 57, (4, 1, 16), (), ((21347, 1),), 0, 0, 3458),  # Fluctuating Cloak
    18383: (3, 61, 56, (4, 4, 10), ((12, 33), (7, 11)), (), 0, 0, 0),  # Force Imbued Gauntlets
    18384: (3, 62, 57, (4, 4, 3), ((4, 18), (5, 6), (12, 10), (7, 11)), (), 0, 0, 0),  # Bile-etched Spaulders
    18385: (3, 62, 57, (4, 1, 20), ((5, 14), (6, 5), (45, 30), (7, 15)), (), 0, 0, 0),  # Robe of Everlasting Night
    18386: (3, 61, 56, (4, 1, 7), ((5, 23), (45, 25), (7, 15)), ((21626, 1),), 0, 0, 0),  # Padre's Trousers
    18388: (3, 62, 57, (2, 18, 26), ((32, 16), (7, 9)), (), 40.34, 0, 0),  # Stoneshatter
    18389: (3, 62, 57, (4, 1, 16), ((5, 12), (45, 15), (7, 9)), (), 0, 0, 0),  # Cloak of the Cosmos
    18390: (3, 61, 57, (4, 2, 7), ((5, 19), (6, 12), (32, 13), (7, 15)), (), 0, 0, 0),  # Tanglemoss Leggings
    18391: (3, 62, 57, (4, 2, 6), ((5, 16), (45, 21), (7, 11)), (), 0, 0, 0),  # Eyestalk Cord
    18392: (3, 62, 57, (2, 15, 22), ((37, 16), (7, 9)), (), 40.77, 0, 0),  # Distracting Dagger
    18393: (3, 61, 56, (4, 3, 6), ((3, 13), (5, 8), (32, 12), (7, 11)), (), 0, 0, 0),  # Warpwood Binding
    18394: (3, 62, 57, (4, 3, 9), ((7, 17),), ((9142, 1),), 0, 0, 0),  # Demon Howl Wristguards
    18395: (3, 62, 57, (4, 0, 11), ((5, 11), (6, 8), (45, 7), (7, 9)), (), 0, 0, 0),  # Emerald Flame Ring
    18396: (3, 62, 57, (2, 7, 21), ((5, 22), (45, 32), (7, 9)), (), 45.71, 0, 0),  # Mind Carver
    18397: (3, 61, 56, (4, 0, 2), ((5, 15), (6, 10), (7, 9)), (), 0, 10, 0),  # Elder Magus Pendant
}

# One socketed standalone piece per boss (the doc names none: designer question). The first socket is red, blue on tank
# gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge).
SOCKETS = {
    "dmaul_warpwood_binding": (R,),                # Tendris, Mail Agility waist
    "dmaul_force_imbued_gauntlets": (B,),          # Illyanna, Plate Tank hands
    "dmaul_flamescarred_shoulders": (R,),          # Kalendris, Leather Agility shoulder
    "dmaul_eldritch_reinforced_legplates": (R,),   # the Prince, Plate Strength legs
    "dmaul_robe_of_everlasting_night": (R,),       # Immol'thar, Cloth Intellect chest
}
BONUS = {
    "dmaul_warpwood_binding": 2874, "dmaul_force_imbued_gauntlets": 2871, "dmaul_flamescarred_shoulders": 3267,
    "dmaul_eldritch_reinforced_legplates": 2874, "dmaul_robe_of_everlasting_night": 2874,
}
TANK_SOCKETS = {"dmaul_force_imbued_gauntlets"}
TRINKETS = {"dmaul_mindtap_talisman", "dmaul_vigilance_charm"}
# Jewelry (ring, neck) and the primary-less tank trinket carry secondaries only.
JEWELRY = {"dmaul_elder_magus_pendant", "dmaul_emerald_flame_ring", "dmaul_evil_eye_pendant"}
NO_PRIMARY = JEWELRY | {"dmaul_vigilance_charm"}
RELICS = {"dmaul_idol_of_the_ironbark", "dmaul_libram_of_the_shendralar"}
# The jewelry set pieces (dire_maul_sets.py declares the ItemSet rows): key -> ItemSet id; the ring is unique-equipped.
SET_PIECES = {"dmaul_evil_eye_pendant": 1014, "dmaul_emerald_flame_ring": 1015, "dmaul_elder_magus_pendant": 1016}
UNIQUE_RINGS = {"dmaul_emerald_flame_ring"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {"dmaul_idol_of_the_ironbark": 23004, "dmaul_libram_of_the_shendralar": 27949}
DONOR_SUBCLASS = {"dmaul_idol_of_the_ironbark": 8, "dmaul_libram_of_the_shendralar": 7}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item and `itemset`.
COLUMNS = {
    "dmaul_flamescarred_shoulders": {"fire_res": 0},
    "dmaul_elder_magus_pendant": {"fire_res": 0},
    "dmaul_fluctuating_cloak": {"RandomProperty": 0},
    "dmaul_stoneshatter": {"ammo_type": 0},
    "dmaul_distracting_dagger": {"InventoryType": 13},
}

# Effect items. key -> the item spell's trigger (0 Use, 1 Equip) and the spell id the declaration names
# (dire_maul_effects.py: the item spell of each family, never a helper).
EFFECT_KEYS = {
    "dmaul_mindtap_talisman": SpellTrigger.ON_EQUIP,
    "dmaul_vigilance_charm": SpellTrigger.USE,
}
EFFECT_SPELLS = {
    "dmaul_mindtap_talisman": 217043,
    "dmaul_vigilance_charm": 217045,
}
EFFECT_SPELL_SLICE = range(217040, 217070)  # the list effects' slice of the dire_maul_items reservation

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 37, 38, 43, 45}  # Defense, Hit, Expertise, Attack Power, MP5, Spell Power (stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system). Stock DPS in STOCK_ROWS: the
# staff 47.33, the axe 36.32, the mace 40.68, the crossbow 40.34, the dagger 40.77 (Distracting), the sword 45.71
# and the Blade 45.71.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "dmaul_stoneflower_staff": (46.19, 57.14),
    "dmaul_well_balanced_axe": (40.0, 47.95),
    "dmaul_timeworn_mace": (40.68, 47.95),
    "dmaul_stoneshatter": (46.19, 57.14),
    "dmaul_distracting_dagger": (40.68, 48.0),
    "dmaul_mind_carver": (40.68, 48.0),
    "dmaul_blade_of_the_new_moon": (40.68, 48.0),
}


def _boss_levels(boss: str) -> tuple[int, int]:
    """(item level, required level) of a new item on `boss`."""
    return BOSS_LEVEL[boss], BOSS_LEVEL[boss] - REQUIRED_GAP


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


def _short(stats_cell: str) -> set[str]:
    """{short stat names} of a doc stats cell ("Agility, Crit; Hit goes" -> {Agi, Crit}); a note like "extra Stamina"
    is not a stat."""
    cells = [s.strip() for s in stats_cell.split(";")[0].split(",")]
    return {DOC_STATS[s] for s in cells if s in DOC_STATS}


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
    (`ResolvedTier.spells` stays None: the declaration's 66 spell)."""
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


class DireMaulWestItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations
                     if e["id"].startswith("dmaul_") and not e["id"].startswith("dmaul_hm_")
                     and e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every declaration of source/items (all files), for the one-owner and donor checks (a variable `like=` or
        # `base=` would slip past a grep of the source text)
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 35)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(set(bases), set(STOCK_ROWS))
        self.assertEqual(len(bases), 33)
        self.assertEqual(len(self.decls) - len(bases), 2)  # 2 new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # the list is declared boss by boss in kill order (ruling 47: the Prince before Immol'thar)
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b],
                         [TENDRIS, ILLYANNA, KALENDRIS, PRINCE, IMMOLTHAR])

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 35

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
                set(decl.secondary.split(",")[0].replace(" (Solo)", "").replace(" (Any)", "").split("/")) & PRIMARIES,
                key)

    def test_the_doc_tables_when_present(self):
        """The hub's list table and the dungeon-loot copy, parsed: names, boss, call, type, slot and stats equal this
        file's tables for the 35 West rows, and the two docs agree. The docs/ checkout is a nested private repo and
        may be absent (CI): a skip."""
        main = DOCS_DIR / "dungeons" / "dire-maul-rework.md"
        copy = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/dire-maul-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub: Type | Slot | Stats | Item | Call | Boss (the new items are bold; the West rows end "(West)")
        parsed = {}
        for cells in _table(main, r"^### The list, by type and slot", r"^### Hard mode lists", 6):
            kind, slot, stats, item, call, boss = cells[:6]
            if not boss.endswith("(West)"):
                continue
            parsed[item.strip("*")] = (DOC_BOSS[boss.replace(" (West)", "")], call, kind, slot, _short(stats))
        self.assertEqual(set(parsed), set(by_name))
        # the loot copy: Boss | Item | Call | Type | Slot | Stats (rows of the West bosses)
        copied = {}
        for cells in _table(copy, r"^### Dire Maul\s*$", r"^### ", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            if boss not in DOC_BOSS:
                continue
            copied[item.strip("*")] = (DOC_BOSS[boss], call, kind, slot, _short(stats))
        self.assertEqual(parsed, copied)  # the two docs agree on every row
        for name, (boss, call, kind, slot, stats) in parsed.items():
            key = by_name[name]
            self.assertEqual(boss, LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        the only column of the three a declaration sets is Distracting Dagger's InventoryType (off-hand 22 to
        one-hand 13: class and subclass stay)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            overridden = {"class", "subclass", "InventoryType"} & set(dict(decl.columns))
            self.assertEqual(overridden, {"InventoryType"} if key == "dmaul_distracting_dagger" else set(), key)
        if not self.written:
            self.assertEqual(int(self.rows[18392]["InventoryType"]), 22)  # the stock row is off-hand only
        for tier, built in self.built["dmaul_distracting_dagger"].items():
            self.assertEqual((int(built.row["class"]), int(built.row["subclass"]), int(built.row["InventoryType"])),
                             (2, 15, 13), tier)

    def test_stock_names(self):
        """A stock entry's live name is the doc's; a new item's name is free in the live item_template."""
        entries = _lock_entries()  # after the write run the new items are live under their own names
        names = {row["name"] for entry, row in self.rows.items() if entry not in entries}
        for key, decl in self.decls.items():
            if decl.base is not None:
                self.assertEqual(self.rows[decl.base]["name"], NAMES[key], key)
            else:
                self.assertNotIn(NAMES[key], names, key)

    # --- levels ---------------------------------------------------------------------------------------------------

    def test_stock_rows_are_pinned(self):
        """The live stock rows as read 2026-12-07 (the HANDOFF 1.3 read plus the columns the alters clear): quality,
        levels, type, stat lines, spell slots, weapon DPS, Fire resistance and random property. Checked before the
        write run only (it rewrites the rows)."""
        if self.written:
            self.skipTest("the write run has rewritten the live stock rows")
        for entry, (quality, ilvl, required, kind, stats, spells, dps, fire, random) in STOCK_ROWS.items():
            row = self.rows[entry]
            self.assertEqual((int(row["Quality"]), int(row["ItemLevel"]), int(row["RequiredLevel"])),
                             (quality, ilvl, required), entry)
            self.assertEqual((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])), kind, entry)
            got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                        if int(row[f"stat_value{n}"]))
            self.assertEqual(got, stats, entry)
            slots = tuple((int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"])) for n in range(1, 6)
                          if int(row[f"spellid_{n}"]))
            self.assertEqual(slots, spells, entry)
            delay = int(row["delay"])
            live_dps = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (delay / 1000) if delay else 0
            self.assertAlmostEqual(live_dps, dps, delta=0.1, msg=entry)
            self.assertEqual((int(row["fire_res"]), int(row["RandomProperty"])), (fire, random), entry)
            self.assertEqual(int(row["bonding"]), 1, entry)  # all 33 are Bind on Pickup already
            self.assertEqual((int(row["RandomSuffix"]), int(row["itemset"]), int(row["AllowableClass"])),
                             (0, 0, -1), entry)
            for column in RESISTANCES:
                if column != "fire_res":
                    self.assertEqual(int(row[column]), 0, f"{entry} {column}")

    def test_new_items(self):
        for key, decl in self.decls.items():
            if decl.base is not None:
                continue
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # a new boss item binds on pickup
            self.assertIsNotNone(decl.like, key)
            self.assertEqual(decl.name, NAMES[key], key)
            self.assertEqual(decl.ilvl, BOSS_LEVEL[LIST[key][0]], key)  # the boss's level (G1 A)
            self.assertIsNone(decl.required_level, key)  # defaults to the item level - 5
            self.assertIn(decl.quality, (None, Quality.RARE), key)

    def test_stock_levels_and_quality(self):
        """A stock item keeps its stock level and required level: none is moved, so no declaration sets a level; the
        six Uncommon rows (and only they) declare `quality=RARE`; every other stock row is Rare already."""
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            self.assertIsNone(decl.ilvl, key)
            self.assertIsNone(decl.required_level, key)
            self.assertEqual(decl.quality, Quality.RARE if key in UNCOMMON else None, key)
            self.assertEqual(decl.overrides, (), key)  # nothing to turn into Bind on Pickup on the higher tiers
            quality = STOCK_ROWS[decl.base][0]
            self.assertEqual(quality, 2 if key in UNCOMMON else 3, key)
        self.assertEqual(len(UNCOMMON), 6)

    def test_boss_levels(self):
        """The new items' levels are the highest stock level of their boss's stock items (the Gnomeregan G1 B rule,
        QUESTIONS G1 A): Tendris 61 (his four are all 61), the Prince 62 (his ten are all 62)."""
        for boss, level in BOSS_LEVEL.items():
            own = [STOCK_ROWS[s][1] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(level, max(own), boss)
        self.assertEqual({b for b, s, _ in LIST.values() if s is None}, set(BOSS_LEVEL))

    def test_resolved_levels(self):
        """Each tier row: Normal at the rule's level (item level and required level), Rare; Heroic 66 and the three
        empowered steps Epic at required level 60; Bind on Pickup on every tier."""
        for key, decl in self.decls.items():
            want = _boss_levels(LIST[key][0]) if decl.base is None else STOCK_ROWS[decl.base][1:3]
            normal = self.built[key]["normal"]
            self.assertEqual((normal.plan["ilvl"], normal.plan["required"]), tuple(want), key)
            self.assertEqual(int(normal.row["ItemLevel"]), want[0], key)
            self.assertEqual(int(normal.row["RequiredLevel"]), want[1], key)
            self.assertEqual(int(normal.row["Quality"]), int(Quality.RARE), key)
            self.assertEqual(set(self.built[key]), set(TIERS), key)
            for tier, level in TIER_LEVELS.items():
                row = self.built[key][tier].row
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                                 (level, 60, int(Quality.EPIC)), f"{key} {tier}")
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["bonding"]), 1, f"{key} {tier}")
            self.assertTrue(int(self.built[key]["heroic"].row["Flags"]) & 0x8, key)  # the stock Heroic flag
            self.assertFalse(int(normal.row["Flags"]) & 0x8, key)
        # Tanglemoss Leggings keeps its stock quirk: required 57 beside item level 61
        self.assertEqual(int(self.built["dmaul_tanglemoss_leggings"]["normal"].row["RequiredLevel"]), 57)

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        used = set()
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
                    used.add(name)
        # the shapes this list added (rev_dire_maul_gear_shapes.sql, ids 105 on) exist with the stats they were made for
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for name, (shape_id, stats) in NEW_SHAPES.items():
            self.assertEqual(by_name[name]["shape_id"], shape_id, name)
            self.assertEqual(list(by_name[name]["stats"]), stats, name)
        # every new shape is used by the list (a dead entry would hide a typo) and nothing else is missing
        self.assertTrue(set(NEW_SHAPES) <= used)
        for name, users in NEW_SHAPE_USERS.items():
            self.assertEqual({k for k, d in self.decls.items() if d.secondary == name}, users, name)
        # the two three-secondary items take the existing Even trio shapes
        self.assertEqual({k: d.secondary for k, d in self.decls.items() if len(LIST[k][2].split()) == 4
                          and LIST[k][1] is not None and d.primary is not None},
                         {"dmaul_chestplate_of_tranquility": "Haste/Mastery/Versatility",
                          "dmaul_robe_of_everlasting_night": "Crit/Haste/Mastery"})

    def test_jewelry(self):
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
        for key in JEWELRY:
            self.assertNotRegex(self.decls[key].secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
            self.assertEqual(TYPES[key][1] in ("Finger", "Neck"), key in JEWELRY, key)
        # the tank trinket with no primary takes the rule-free Dodge/Versatility shape
        self.assertEqual(self.decls["dmaul_vigilance_charm"].secondary, "Dodge/Versatility (Any)")

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on tank gear only (a Strength primary here, the Leather Tank gloves and the cloak
        an Agility one; the shape rules check the rest), the primary-less tank trinket aside."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                if key not in NO_PRIMARY:
                    self.assertIn(decl.primary, ("Strength (Solo)", "Agility (Solo)"), key)
        self.assertEqual(tank, {
            "dmaul_petrified_bark_shield", "dmaul_force_imbued_gauntlets", "dmaul_magically_sealed_bracers",
            "dmaul_fluctuating_cloak", "dmaul_distracting_dagger", "dmaul_vigilance_charm", "dmaul_quickdraw_gloves",
            "dmaul_bile_etched_spaulders"})

    def test_relics(self):
        """The two relics are stats only (no Equip), `like=` a stock relic of the right subclass (idol 8, libram 7),
        InventoryType 28, no socket."""
        for key in RELICS:
            decl = self.decls[key]
            row = self.rows[decl.like]
            self.assertEqual((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])),
                             (4, DONOR_SUBCLASS[key], 28), key)
            self.assertIsNone(decl.spells, key)
            self.assertFalse(decl.keep_spells, key)
            self.assertIsNone(decl.sockets, key)
            for tier, built in self.built[key].items():
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")

    # --- sets, sockets, columns -----------------------------------------------------------------------------------

    def test_set_pieces(self):
        """The three jewelry set pieces carry their ItemSet id on every tier (the server counts worn pieces by
        `item_template.itemset`); the ring is unique-equipped across its tiers (G3 A); nothing else sets either."""
        self.assertEqual({k: dict(d.columns).get("itemset") for k, d in self.decls.items()
                          if "itemset" in dict(d.columns)}, SET_PIECES)
        for key, set_id in SET_PIECES.items():
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["itemset"]), set_id, f"{key} {tier}")
                self.assertTrue(built.breakdown["is_set_piece"], f"{key} {tier}")
                self.assertEqual(built.breakdown["set_discount"], 0.9, f"{key} {tier}")  # the set discount, every tier
            self.assertEqual(self.decls[key].unique_equip, True if key in UNIQUE_RINGS else None, key)
        for key, decl in self.decls.items():
            if key not in SET_PIECES:
                for tier, built in self.built[key].items():
                    self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                    self.assertEqual(built.breakdown["set_discount"], 1.0, f"{key} {tier}")
        from lib import item_limits  # noqa: PLC0415

        wanting = {k for k, item in self.resolved.items() if item_limits.wants_limit(item)}
        self.assertEqual(wanting, set(EFFECT_KEYS) | UNIQUE_RINGS)

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in TRINKETS | JEWELRY | RELICS:
            self.assertIsNone(self.decls[key].sockets, key)  # trinkets, jewelry and relics never
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1], ("Two-hand", "Off-hand", "Ranged"), key)
        # exactly one socketed piece per boss
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
        self.assertEqual(per_boss, {boss: 1 for boss in BOSS_COUNT})
        for key, sockets in SOCKETS.items():  # the tank piece is blue, the damage and healing pieces red
            self.assertEqual(sockets, (B,) if key in TANK_SOCKETS else (R,), key)
        # the built rows: no socket on the Normal tier, the pick's color and bonus from Heroic up
        for key in self.decls:
            for tier, built in self.built[key].items():
                colors = tuple(int(built.row[f"socketColor_{n}"]) for n in (1, 2, 3))
                if key in SOCKETS and tier != "normal":
                    self.assertEqual(colors, (int(SOCKETS[key][0]), 0, 0), f"{key} {tier}")
                    self.assertEqual(int(built.row["socketBonus"]), BONUS[key], f"{key} {tier}")
                else:
                    self.assertEqual(colors, (0, 0, 0), f"{key} {tier}")

    def test_column_edits(self):
        """The list changes no stock entry's class or subclass; the only columns a declaration sets are the cleared
        ones (Fire resistance, a random property, a crossbow's ammo), Distracting Dagger's InventoryType, the set
        pieces' itemset and, on a new item, Bind on Pickup. They hold on every built tier."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            columns.pop("itemset", None)
            self.assertEqual(columns, {**({"bonding": 1} if decl.base is None else {}), **COLUMNS.get(key, {})}, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina},
                         {"dmaul_quickdraw_gloves": 0.25})
        for key, columns in COLUMNS.items():
            for tier, built in self.built[key].items():
                for column, value in columns.items():
                    self.assertEqual(int(built.row[column]), value, f"{key} {tier} {column}")

    def test_stock_extras_are_cleared(self):
        """No resistance and no random property survives on any built tier (the three stock rows that carried one,
        Flamescarred Shoulders, Elder Magus Pendant and Fluctuating Cloak, declare the clearing column)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                # a row carries a column only when a declaration or the tier minting sets it (the live stock rows
                # hold the rest: pinned in test_stock_rows_are_pinned)
                for column in (*RESISTANCES, "RandomProperty", "RandomSuffix"):
                    self.assertIn(built.row.get(column), (None, 0), f"{key} {tier} {column}")

    def test_ranged_weapons(self):
        """The crossbow needs no ammo (hunter rework Q3) on every built tier; the ranged slot holds exactly it."""
        crossbow = self.decls["dmaul_stoneshatter"]
        self.assertEqual(dict(crossbow.columns)["ammo_type"], 0)
        self.assertEqual({k for k, t in TYPES.items() if t[1] == "Ranged"}, {"dmaul_stoneshatter"})
        for tier, built in self.built["dmaul_stoneshatter"].items():
            self.assertEqual(int(built.row["ammo_type"]), 0, tier)

    def test_declared_multipliers(self):
        """No declared multiplier: all the weapons sit in the 60-100 bucket on every tier, so the frozen role cells
        decide (no Blackrock below-60 correction applies)."""
        self.assertEqual({k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}, {})

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_effects(self):
        """Mindtap Talisman and Vigilance Charm declare `spells=` naming a `scale="budget"` spell of
        dire_maul_effects.py in the right trigger, in the list slice 217040-217069, every tier's row carrying exactly
        that one spell on slot 1; no other item of the list declares a spell."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
        ids = set()
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, EFFECT_SPELLS[key], key)
            self.assertEqual(spell.scale, "budget", key)
            self.assertEqual(spell.charges, 0, key)
            self.assertEqual(spell.cooldown, -1, key)  # the spell's own cooldown (the Use's 2 min sits on the spell)
            self.assertEqual(spell.spell.cooldown_ms, 120000 if key == "dmaul_vigilance_charm" else 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in dire_maul_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            ids.add(spell.spell_id)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"])), (spell.spell_id, int(trigger)),
                                 f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len(ids), 2)  # two different spells

    def test_no_other_stock_spell_survives(self):
        """Every stock spell slot of the 33 stock rows is absorbed into the budget (`absorbed_spell_slots` = the stock
        slot count on every tier) or replaced by an effect item's own spell: no declaration keeps one. The stock entry
        keeps its columns in the database (the server clears them at boot); every minted tier has them cleared."""
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())
        stock_slots = {key: len(STOCK_ROWS[stock][5]) for key, (_, stock, _) in LIST.items() if stock is not None}
        folded = 0
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                if key in EFFECT_KEYS:
                    self.assertEqual(int(built.plan["itemization"]["absorbed_spell_slots"]), 0, f"{key} {tier}")
                    continue
                self.assertEqual(int(built.plan["itemization"]["absorbed_spell_slots"]), stock_slots.get(key, 0),
                                 f"{key} {tier}")
                if tier != "normal":  # a minted tier: the absorbed slots are cleared in its row
                    self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
            if key not in EFFECT_KEYS:
                folded += stock_slots.get(key, 0)
        # 12 stock rows carry a spell slot: 10 fold into the budget (the Hit and the flat Equips), 2 are replaced
        self.assertEqual(folded, 10)
        self.assertEqual(sum(1 for n in stock_slots.values() if n), 12)
        self.assertEqual({k for k in EFFECT_KEYS if stock_slots[k]}, set(EFFECT_KEYS))

    def test_the_effect_discount(self):
        """Each effect item pays 0.7 of its budget on every tier (the trinkets 0.7 flat); the effect discount is the
        shared constant."""
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        for key in EFFECT_KEYS:
            for tier, built in self.built[key].items():
                self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.7, f"{key} {tier}")

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_weapon_dps_against_stock(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock's, the Heroic tier reads more,
        none is zero, and the built DPS is pinned."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(len(weapons), 7)  # staff, axe, dagger x2, mace, crossbow, sword main-hand
        for key in weapons:
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            self.assertEqual(int(normal.row["delay"]), int(self.rows[decl.base]["delay"]), key)
            if key in BUILT_DPS:
                self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
                self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        if BUILT_DPS:
            self.assertEqual(set(BUILT_DPS), weapons)
        # armor and jewelry carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_role_cells_are_frozen(self):
        """Every weapon cell the list needs is frozen already (no fallback to the live median)."""
        self.assertEqual(self.cells.physical.fallbacks, {})

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it), and nothing else
        (the stock row's dead lines are gone); every item carries Stamina."""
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
                self.assertEqual(set(built.stats), wanted, f"{key} {tier}: {built.stats}")
                stamina = [int(built.row[f"stat_value{n}"]) for n in range(1, 11)
                           if int(built.row[f"stat_type{n}"]) == 7]
                self.assertTrue(stamina and stamina[0] > 0, f"{key} {tier}: no Stamina line")

    def test_no_dead_stats(self):
        """Hit, Defense, Expertise, MP5, Attack Power and Spell Power are not stats of any materialized armor piece or
        jewelry (a caster weapon's off-budget Spell Power line aside)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                types = {int(built.row[f"stat_type{n}"]) for n in range(1, 11) if int(built.row[f"stat_value{n}"])}
                if built.breakdown["weapon_spell_power"] > 0:
                    types.discard(45)
                self.assertFalse(types & DEAD_STATS, f"{key} {tier}: {sorted(types & DEAD_STATS)}")

    def test_the_heroic_tier_reads_more(self):
        """Every Heroic stat line reads at least as much as its Normal one, and each empowered tier at least as much
        as the one below it. The five socketed pieces are the one exception at the Heroic step: the socket's budget
        cost (ladders.py: sockets from Heroic up) takes the primary one point under the Normal tier's, since the
        Normal tier sits at the item's own 61 or 62 and Heroic is only 66 (secondaries do not dip). Reported."""
        for key, tiers in self.built.items():
            for stat, value in tiers["normal"].stats.items():
                slack = 1 if key in SOCKETS and stat in ("Str", "Agi", "Int", "Spi") else 0
                self.assertGreaterEqual(tiers["heroic"].stats[stat], value - slack, f"{key} {stat}")
            for lower, upper in zip(TIERS[1:], TIERS[2:]):
                for stat, value in tiers[lower].stats.items():
                    self.assertGreaterEqual(tiers[upper].stats[stat], value, f"{key} {upper} {stat}")

    # --- look donors ----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay,
        bonding): the right type and slot, never another declaration's donor or stock entry nor a crafted set look
        donor (`lib/crafting_sets_data.py`); the visuals are unverified offline."""
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            self.assertIn((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])),
                          DOC_TYPES[TYPES[key]], key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)  # a Bind on Equip donor still binds on pickup
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & STOCK_ENTRIES)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)


if __name__ == "__main__":
    unittest.main()
