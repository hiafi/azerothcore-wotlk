"""
The Dire Maul East boss list items (wave 6 dungeon items): source/items/dire_maul_east.py.

Checks:
  - the list: 27 items on the dungeon ladder, keys `dmaul_` (the hard mode items are `dmaul_hm_`, another file, and
    this test selects its own keys, never a prefix: the West and North lists share it), one declaration per stock
    entry (25 `base=` items, 2 new), the bosses' counts (Zevrim Thornhoof 6, Hydrospawn 6, Lethtendris 5, Alzzin the
    Wildshaper 10);
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/dire-maul-rework.md ##
    Loot "The list, by type and slot" names for it (Stamina is everywhere, so it is left out); when the nested docs
    repo is present (set DIRE_MAUL_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree), the hub's table and
    the loot copy docs/dungeons/dungeon-loot-vanilla.md "### Dire Maul" are parsed and compared with this file's
    tables (names, boss, call, type, slot, stats): the two docs agree;
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one;
  - the Normal level of every item: a new item takes its boss's highest stock item level (QUESTIONS G1 A: 58 for both)
    and required level the item level - 5; a stock item keeps its stock level and required level (pinned from a live
    read, 2026-12-07); Normal is Rare (the six Uncommon stock rows are raised), Heroic 66 Epic up (66 / 76 / 86 / 96),
    Bind on Pickup on every tier;
  - every shape the list names exists (the new Crit/Haste/CDH, shape 105, is in the pending itemization file);
  - jewelry carries secondaries only, the socket picks (trinkets, jewelry, two-handers, relics and the wand never;
    Normal tiers never), new items Bind on Pickup with a look, the cleared and kept stock columns, the declared
    multipliers, the no-ammo bow;
  - the jewelry sets: the four pieces carry their ItemSet id on every tier, the three rings are unique-equipped;
  - the effects: Pimgib's Collar and Razor Gauntlets name a spell of dire_maul_effects.py in the right trigger on
    every tier, every effect item pays the 0.7 discount and has a shared unique-equipped limit category;
  - the stock spell slots (every one absorbed or replaced), the stock stat lines the alters remove;
  - the weapons: the DPS of each weapon on both tiers against the stock rows and the frozen role cells;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_east_items.py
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

ZEVRIM, HYDROSPAWN, LETHTENDRIS, ALZZIN = "Zevrim", "Hydrospawn", "Lethtendris", "Alzzin"
BOSS_COUNT = {ZEVRIM: 6, HYDROSPAWN: 6, LETHTENDRIS: 5, ALZZIN: 10}
# The Normal item level of a new item per boss (QUESTIONS G1 A, ruled by the user 2026-12-07): the
# highest stock item level of the boss's list (live item_template 2026-12-07: all of Zevrim's and Hydrospawn's stock
# items are 58 / 53). Required level is the item level - 5. G1 B / C would change the two lines in
# source/items/dire_maul_east.py and here (B: the boss's lowest, also 58; C: 60 / 55 on all nine adds of the dungeon).
BOSS_LEVEL = {ZEVRIM: 58, HYDROSPAWN: 58}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "dmaul_helm_of_awareness": (ZEVRIM, 18313, "Str Dodge Mastery"),
    "dmaul_fervent_helm": (ZEVRIM, 18319, "Agi Haste Vers"),
    "dmaul_satyrs_bow": (ZEVRIM, 18323, "Agi Crit"),
    "dmaul_gloves_of_shadowy_mist": (ZEVRIM, 18306, "Int Crit Proc"),
    "dmaul_clever_hat": (ZEVRIM, 18308, "Int Haste CDH"),
    "dmaul_idol_of_the_stolen_bark": (ZEVRIM, None, "Agi Dodge Mastery"),
    "dmaul_tempest_talisman": (HYDROSPAWN, 18317, "Crit Vers"),
    "dmaul_waterspout_boots": (HYDROSPAWN, 18322, "Spi Haste Mastery"),
    "dmaul_waveslicer": (HYDROSPAWN, 18324, "Str Crit"),
    "dmaul_breakwater_legguards": (HYDROSPAWN, 18305, "Str Parry Vers"),
    "dmaul_riptide_shoes": (HYDROSPAWN, 18307, "Int Haste Vers"),
    "dmaul_totem_of_the_undertow": (HYDROSPAWN, None, "Int Crit CDH"),
    "dmaul_queldorei_channeling_rod": (LETHTENDRIS, 18311, "Spi Crit Haste CDH"),
    "dmaul_lethtendriss_wand": (LETHTENDRIS, 18301, "Int Proc"),
    "dmaul_band_of_vigor": (LETHTENDRIS, 18302, "Crit Mastery"),
    "dmaul_felhide_cap": (LETHTENDRIS, 18325, "Agi Crit Vers"),
    "dmaul_pimgibs_collar": (LETHTENDRIS, 18354, "Int Proc"),
    "dmaul_gloves_of_restoration": (ALZZIN, 18309, "Spi Crit Mastery"),
    "dmaul_fiendish_machete": (ALZZIN, 18310, "Agi Proc"),
    "dmaul_energized_chestplate": (ALZZIN, 18312, "Int Crit Haste Mastery"),
    "dmaul_ring_of_demonic_guile": (ALZZIN, 18314, "Haste Proc"),
    "dmaul_ring_of_demonic_potency": (ALZZIN, 18315, "Vers Mastery"),
    "dmaul_merciful_greaves": (ALZZIN, 18318, "Int Crit Vers"),
    "dmaul_energetic_rod": (ALZZIN, 18321, "Int Haste"),
    "dmaul_razor_gauntlets": (ALZZIN, 18326, "Str Crit Proc"),
    "dmaul_whipvine_cord": (ALZZIN, 18327, "Spi Mastery Vers"),
    "dmaul_shadewood_cloak": (ALZZIN, 18328, "Str Crit Vers"),
}
NAMES = {
    "dmaul_helm_of_awareness": "Helm of Awareness",
    "dmaul_fervent_helm": "Fervent Helm",
    "dmaul_satyrs_bow": "Satyr's Bow",
    "dmaul_gloves_of_shadowy_mist": "Gloves of Shadowy Mist",
    "dmaul_clever_hat": "Clever Hat",
    "dmaul_idol_of_the_stolen_bark": "Idol of the Stolen Bark",
    "dmaul_tempest_talisman": "Tempest Talisman",
    "dmaul_waterspout_boots": "Waterspout Boots",
    "dmaul_waveslicer": "Waveslicer",
    "dmaul_breakwater_legguards": "Breakwater Legguards",
    "dmaul_riptide_shoes": "Riptide Shoes",
    "dmaul_totem_of_the_undertow": "Totem of the Undertow",
    "dmaul_queldorei_channeling_rod": "Quel'dorei Channeling Rod",
    "dmaul_lethtendriss_wand": "Lethtendris's Wand",
    "dmaul_band_of_vigor": "Band of Vigor",
    "dmaul_felhide_cap": "Felhide Cap",
    "dmaul_pimgibs_collar": "Pimgib's Collar",
    "dmaul_gloves_of_restoration": "Gloves of Restoration",
    "dmaul_fiendish_machete": "Fiendish Machete",
    "dmaul_energized_chestplate": "Energized Chestplate",
    "dmaul_ring_of_demonic_guile": "Ring of Demonic Guile",
    "dmaul_ring_of_demonic_potency": "Ring of Demonic Potency",
    "dmaul_merciful_greaves": "Merciful Greaves",
    "dmaul_energetic_rod": "Energetic Rod",
    "dmaul_razor_gauntlets": "Razor Gauntlets",
    "dmaul_whipvine_cord": "Whipvine Cord",
    "dmaul_shadewood_cloak": "Shadewood Cloak",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "dmaul_helm_of_awareness": ("Plate", "Head"),
    "dmaul_fervent_helm": ("Mail", "Head"),
    "dmaul_satyrs_bow": ("Bow", "Ranged"),
    "dmaul_gloves_of_shadowy_mist": ("Cloth", "Hands"),
    "dmaul_clever_hat": ("Leather", "Head"),
    "dmaul_idol_of_the_stolen_bark": ("Relic", "Relic"),
    "dmaul_tempest_talisman": ("Neck", "Neck"),
    "dmaul_waterspout_boots": ("Leather", "Feet"),
    "dmaul_waveslicer": ("Axe", "Two-hand"),
    "dmaul_breakwater_legguards": ("Plate", "Legs"),
    "dmaul_riptide_shoes": ("Cloth", "Feet"),
    "dmaul_totem_of_the_undertow": ("Relic", "Relic"),
    "dmaul_queldorei_channeling_rod": ("Staff", "Two-hand"),
    "dmaul_lethtendriss_wand": ("Wand", "Ranged"),
    "dmaul_band_of_vigor": ("Ring", "Finger"),
    "dmaul_felhide_cap": ("Leather", "Head"),
    "dmaul_pimgibs_collar": ("Trinket", "Trinket"),
    "dmaul_gloves_of_restoration": ("Leather", "Hands"),
    "dmaul_fiendish_machete": ("Sword", "One-hand"),
    "dmaul_energized_chestplate": ("Plate", "Chest"),
    "dmaul_ring_of_demonic_guile": ("Ring", "Finger"),
    "dmaul_ring_of_demonic_potency": ("Ring", "Finger"),
    "dmaul_merciful_greaves": ("Mail", "Feet"),
    "dmaul_energetic_rod": ("Mace", "Main-hand"),
    "dmaul_razor_gauntlets": ("Plate", "Hands"),
    "dmaul_whipvine_cord": ("Cloth", "Waist"),
    "dmaul_shadewood_cloak": ("Cloak", "Back"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Plate", "Head"): {(4, 4, 1)}, ("Plate", "Legs"): {(4, 4, 7)}, ("Plate", "Chest"): {(4, 4, 5), (4, 4, 20)},
    ("Plate", "Hands"): {(4, 4, 10)},
    ("Mail", "Head"): {(4, 3, 1)}, ("Mail", "Feet"): {(4, 3, 8)},
    ("Leather", "Head"): {(4, 2, 1)}, ("Leather", "Feet"): {(4, 2, 8)}, ("Leather", "Hands"): {(4, 2, 10)},
    ("Cloth", "Hands"): {(4, 1, 10)}, ("Cloth", "Feet"): {(4, 1, 8)}, ("Cloth", "Waist"): {(4, 1, 6)},
    ("Cloak", "Back"): {(4, 1, 16)}, ("Neck", "Neck"): {(4, 0, 2)}, ("Ring", "Finger"): {(4, 0, 11)},
    ("Trinket", "Trinket"): {(4, 0, 12)}, ("Relic", "Relic"): {(4, 7, 28), (4, 8, 28), (4, 9, 28)},
    ("Axe", "Two-hand"): {(2, 1, 17)}, ("Staff", "Two-hand"): {(2, 10, 17)}, ("Sword", "One-hand"): {(2, 7, 13)},
    ("Mace", "Main-hand"): {(2, 4, 21)}, ("Bow", "Ranged"): {(2, 2, 15)}, ("Wand", "Ranged"): {(2, 19, 26)},
}
# The relic subclass the doc's "bear relic" / "elemental relic" calls for (idol 8, totem 9).
RELIC_SUBCLASS = {"dmaul_idol_of_the_stolen_bark": 8, "dmaul_totem_of_the_undertow": 9}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree). The hub spells
# the wing after the boss ("Zevrim Thornhoof (East)"); the copy does not.
DOC_BOSS = {"Zevrim Thornhoof": ZEVRIM, "Hydrospawn": HYDROSPAWN, "Lethtendris": LETHTENDRIS,
            "Alzzin the Wildshaper": ALZZIN}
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

# The one shape this list added: the rule-free Even trio of Crit, Haste and Cooldown Haste, in the pending itemization
# file `rev_dire_maul_gear_shapes.sql` (ids from 105). Name: (shape id, item_template stat types).
NEW_SHAPES = {"Crit/Haste/CDH": (105, [32, 36, 24])}
NEW_SHAPE_USERS = {"Crit/Haste/CDH": {"dmaul_queldorei_channeling_rod"}}

# The 25 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# The live stock rows, read 2026-12-07 (HANDOFF 1.3 and 3.1): (item level, required level, quality). Zevrim's and
# Hydrospawn's are all 58 / 53; Lethtendris's 58 / 53 with Pimgib's Collar 60 / 55; Alzzin's 59 / 54. Quality 2 is the
# six Uncommon rows (Rare on Normal after the change); the write run rewrites them, so the quality is pinned only
# before it.
STOCK_ROWS = {
    18313: (58, 53, 3), 18319: (58, 53, 3), 18323: (58, 53, 3), 18306: (58, 53, 2), 18308: (58, 53, 2),
    18317: (58, 53, 3), 18322: (58, 53, 3), 18324: (58, 53, 3), 18305: (58, 53, 2), 18307: (58, 53, 2),
    18311: (58, 53, 3), 18301: (58, 53, 2), 18302: (58, 53, 2), 18325: (58, 53, 3), 18354: (60, 55, 3),
    18309: (59, 54, 3), 18310: (59, 54, 3), 18312: (59, 54, 3), 18314: (59, 54, 3), 18315: (59, 54, 3),
    18318: (59, 54, 3), 18321: (59, 54, 3), 18326: (59, 54, 3), 18327: (59, 54, 3), 18328: (59, 54, 3),
}
UNCOMMON = {18306, 18308, 18305, 18307, 18301, 18302}  # the six that become Rare on Normal
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats (Hit 31, Defense 12, Spell Power
# 45, Spirit lines on the wrong gear, flat Strength/Intellect) the shapes replace. Pinned only before the write run.
STOCK_STATS = {
    18301: (), 18302: ((4, 8), (7, 7), (3, 7)), 18305: ((4, 12),), 18306: ((7, 12),), 18307: ((5, 12),),
    18308: ((5, 11), (7, 10)), 18309: ((5, 9), (45, 20), (7, 11)), 18310: ((3, 19), (7, 8)),
    18311: ((5, 22), (6, 10), (7, 14)), 18312: ((4, 18), (5, 17), (7, 14)), 18313: ((13, 32), (7, 14)),
    18314: ((5, 20), (7, 8)), 18315: ((7, 10),), 18317: ((5, 5), (6, 4), (32, 9), (7, 8)),
    18318: ((5, 16), (45, 12), (7, 11)), 18319: ((7, 14),), 18321: ((5, 6), (45, 18), (7, 8)),
    18322: ((5, 5), (6, 4), (45, 18), (7, 11)), 18323: ((3, 2), (31, 8), (7, 8)), 18324: ((4, 17), (32, 9), (7, 14)),
    18325: ((3, 32), (7, 14)), 18326: ((4, 26), (7, 11)), 18327: ((5, 10), (45, 19), (7, 11)),
    18328: ((4, 20), (7, 8)), 18354: (),
}
# The stock resistances the alters clear (entry -> {column: value}); every other stock row of the list has none.
STOCK_RESISTANCES = {18325: {"fire_res": 8, "shadow_res": 8}, 18328: {"nature_res": 7}}
# The stock weapons' damage per second from the live rows (dps = average damage / delay).
STOCK_DPS = {18301: 50.88, 18310: 38.75, 18311: 49.64, 18321: 38.70, 18323: 38.13, 18324: 49.68}
# Stock spell slots: (slot, spell id, trigger) per entry from the live rows. Every one is absorbed into the budget or
# replaced by the effect item's spell (Pimgib's Collar 22855 and Razor Gauntlets 20886 by their rebuilt effects).
STOCK_SPELLS = {
    18301: ((1, 9415, 1),), 18305: ((1, 13665, 1),), 18306: ((1, 9344, 1),), 18307: ((1, 9344, 1),),
    18308: ((1, 21364, 1),), 18310: ((1, 22836, 1),), 18311: ((1, 21629, 1),), 18312: ((1, 21363, 1),),
    18314: ((1, 21626, 1),), 18315: ((1, 21598, 1),), 18319: ((1, 21601, 1),), 18326: ((1, 20886, 1),),
    18327: ((1, 21626, 1),), 18354: ((1, 22855, 1),),
}

# One socketed standalone piece per boss (the doc names none: designer question). The first socket is red, blue on tank
# gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge).
SOCKETS = {
    "dmaul_helm_of_awareness": (B,),          # Zevrim, Plate Tank head
    "dmaul_waterspout_boots": (R,),           # Hydrospawn, Leather Spirit feet
    "dmaul_felhide_cap": (R,),                # Lethtendris, Leather Agility head
    "dmaul_energized_chestplate": (R,),       # Alzzin, Plate Intellect chest
}
BONUS = {
    "dmaul_helm_of_awareness": 2871, "dmaul_waterspout_boots": 3267, "dmaul_felhide_cap": 2874,
    "dmaul_energized_chestplate": 2874,
}
TANK_SOCKETS = {"dmaul_helm_of_awareness"}
NEVER_SOCKETS = {"dmaul_idol_of_the_stolen_bark", "dmaul_totem_of_the_undertow", "dmaul_pimgibs_collar",
                 "dmaul_satyrs_bow", "dmaul_waveslicer", "dmaul_queldorei_channeling_rod", "dmaul_lethtendriss_wand",
                 "dmaul_tempest_talisman", "dmaul_band_of_vigor", "dmaul_ring_of_demonic_guile",
                 "dmaul_ring_of_demonic_potency"}
# Jewelry (ring, neck) carries secondaries only.
JEWELRY = {"dmaul_tempest_talisman", "dmaul_band_of_vigor", "dmaul_ring_of_demonic_guile",
           "dmaul_ring_of_demonic_potency"}
NO_PRIMARY = JEWELRY
# The jewelry sets: key -> ItemSet id (HANDOFF 4.2). The three rings are unique-equipped across tiers (G3 A).
SET_PIECES = {
    "dmaul_tempest_talisman": 1015, "dmaul_band_of_vigor": 1017, "dmaul_ring_of_demonic_guile": 1016,
    "dmaul_ring_of_demonic_potency": 1014,
}
SET_RINGS = {"dmaul_band_of_vigor", "dmaul_ring_of_demonic_guile", "dmaul_ring_of_demonic_potency"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {"dmaul_idol_of_the_stolen_bark": 27989, "dmaul_totem_of_the_undertow": 28066}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item and `itemset` on a set
# piece.
CLEARED = {
    "dmaul_fervent_helm": {"RandomProperty": 0}, "dmaul_satyrs_bow": {"ammo_type": 0},
    "dmaul_felhide_cap": {"fire_res": 0, "shadow_res": 0}, "dmaul_shadewood_cloak": {"nature_res": 0},
    "dmaul_pimgibs_collar": {"AllowableClass": -1},
}
# The two weapons below level 60 that take the 60-100 cell on every tier (a caster main-hand, a bow).
DECLARED_MULTS = {"dmaul_energetic_rod": 0.445, "dmaul_satyrs_bow": 0.405}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system; the weapons read small).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "dmaul_satyrs_bow": (46.19, 57.14),
    "dmaul_waveslicer": (48.74, 61.11),
    "dmaul_queldorei_channeling_rod": (46.19, 57.14),
    "dmaul_lethtendriss_wand": (36.96, 45.71),
    "dmaul_fiendish_machete": (38.80, 47.95),
    "dmaul_energetic_rod": (38.80, 48.00),
}

# Effect items. key -> the item spell's trigger (both are Equip auras) and the spell id the declaration names
# (dire_maul_effects.py: the item spell of each family, never a helper). The list effects' slice of the
# `dire_maul_items` reservation is 217040-217069.
EFFECT_KEYS = {
    "dmaul_pimgibs_collar": SpellTrigger.ON_EQUIP,
    "dmaul_razor_gauntlets": SpellTrigger.ON_EQUIP,
}
EFFECT_SPELLS = {"dmaul_pimgibs_collar": 217040, "dmaul_razor_gauntlets": 217051}
EFFECT_SPELL_SLICE = range(217040, 217070)
# Pimgib's Collar's stock class restriction (a warlock-only mask, live 2026-12-07) is cleared: the effect is for every
# class. Every other stock row of the list is -1 already.
STOCK_ALLOWABLE_CLASS = {18354: 31488}


def _boss_levels(boss: str) -> tuple[int, int]:
    """(item level, required level) of a new item on `boss`."""
    return BOSS_LEVEL[boss], BOSS_LEVEL[boss] - REQUIRED_GAP


def stat_names(decl) -> set[str]:
    """The stats a declaration's shapes name, as the doc spells them (Stamina left out)."""
    names = set()
    for shape in (decl.primary, decl.secondary):
        if shape is None or shape == NULL_PRIMARY_SHAPE:
            continue
        shape = shape.split(",")[0]  # "Proc/Crit/Mastery, Proc lead" names the stats before the comma
        for part in shape.replace(" (Solo)", "").replace(" (Any)", "").split("/"):
            names.add(part.strip())
    return names


def _short(stats_cell: str) -> set[str]:
    """{short stat names} of a doc stats cell ("Agility, Crit; Hit goes" -> {Agi, Crit})."""
    return {DOC_STATS[s.strip()] for s in stats_cell.split(";")[0].split(",")}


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


class DireMaulEastItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text)
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 27)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 25)
        self.assertEqual(len(self.decls) - len(bases), 2)  # two new items: the relics
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("dmaul_") and not key.startswith("dmaul_hm_"), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # the list is declared boss by boss in kill order (Zevrim, Hydrospawn, Lethtendris, Alzzin)
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b],
                         [ZEVRIM, HYDROSPAWN, LETHTENDRIS, ALZZIN])

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 27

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
        """The hub doc's list and the dungeon-loot copy, parsed: names, boss, call, type, slot and stats equal this
        file's tables, and the two docs agree. The docs/ checkout is a nested private repo and may be absent (CI): a
        skip."""
        main = DOCS_DIR / "dungeons" / "dire-maul-rework.md"
        copy = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/dire-maul-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Type | Slot | Stats | Item | Call | Boss (the new items are bold; the boss names its wing)
        parsed = {}
        for cells in _table(main, r"^### The list, by type and slot", r"^### Hard mode lists", 6):
            kind, slot, stats, item, call, boss = cells[:6]
            if not boss.endswith("(East)"):
                continue
            parsed[item.strip("*")] = (DOC_BOSS[boss.replace(" (East)", "")], call, kind, slot, _short(stats))
        self.assertEqual(set(parsed), set(by_name))
        # the tracker copy: Boss | Item | Call | Type | Slot | Stats
        copied = {}
        for cells in _table(copy, r"^### Dire Maul\s*$", r"^\*\*Hard mode", 6):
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
        no declaration overrides one."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
            if key in RELIC_SUBCLASS:
                self.assertEqual(got, (4, RELIC_SUBCLASS[key], 28), key)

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

    def test_new_items(self):
        for key, decl in self.decls.items():
            if decl.base is not None:
                continue
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # a new boss item binds on pickup
            self.assertIsNotNone(decl.like, key)
            self.assertEqual(decl.name, NAMES[key], key)
            self.assertEqual(decl.ilvl, BOSS_LEVEL[LIST[key][0]], key)  # the boss's highest stock level (G1 A)
            self.assertIsNone(decl.required_level, key)  # defaults to the item level - 5
            self.assertIn(decl.quality, (None, Quality.RARE), key)

    def test_stock_levels(self):
        """A stock item keeps its stock level and required level, so no declaration sets a level; the stock rows are
        Bind on Pickup with no suffix and no set (the random property of Fervent Helm and the resistances of Felhide Cap
        and Shadewood Cloak are cleared by the declaration); only the six Uncommon rows pass `quality=RARE`."""
        self.assertEqual(set(STOCK_ROWS), STOCK_ENTRIES)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            level, required, quality = STOCK_ROWS[decl.base]
            self.assertIsNone(decl.ilvl, key)
            self.assertIsNone(decl.required_level, key)
            self.assertEqual(decl.quality, Quality.RARE if decl.base in UNCOMMON else None, key)
            self.assertEqual(decl.overrides, (), key)  # nothing to turn into Bind on Pickup on the higher tiers
            if self.written:
                continue  # the write run rewrote the live rows (quality, sets, cleared columns)
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["itemset"]), 0, key)
            self.assertEqual(int(row["AllowableClass"]), STOCK_ALLOWABLE_CLASS.get(decl.base, -1), key)
            self.assertEqual(int(row["RandomProperty"]), 3441 if decl.base == 18319 else 0, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), STOCK_RESISTANCES.get(decl.base, {}).get(column, 0),
                                 f"{key} {column}")

    def test_uncommon_rows_become_rare(self):
        """The 6 Uncommon stock rows (hub ruling 115: green items become rare on normal) are the ones that declare
        `quality=RARE`; every other stock row of the list is Rare already."""
        self.assertEqual({d.base for d in self.decls.values() if d.quality is not None}, UNCOMMON)
        self.assertEqual(len(UNCOMMON), 6)
        self.assertEqual({e for e, (_, _, q) in STOCK_ROWS.items() if q == 2}, UNCOMMON)

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list (QUESTIONS G1 A): the Idol 58 (Zevrim's
        five are all 58) and the Totem 58 (Hydrospawn's five)."""
        for boss in (ZEVRIM, HYDROSPAWN):
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertEqual({b for b, s, _ in LIST.values() if s is None}, set(BOSS_LEVEL))

    def test_resolved_levels(self):
        """Each tier row: Normal at the rule's level (item level and required level) and Rare (Epic never on Normal);
        Heroic 66 and the three empowered steps Epic at required level 60; Bind on Pickup on every tier."""
        for key, decl in self.decls.items():
            want = _boss_levels(LIST[key][0]) if decl.base is None else STOCK_ROWS[decl.base][:2]
            normal = self.built[key]["normal"]
            self.assertEqual((normal.plan["ilvl"], normal.plan["required"]), want, key)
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
        # the one item with three secondaries and no Even shape: Crit / Haste / CDH; the other trio is the stock 42
        self.assertEqual({k for k, d in self.decls.items() if d.secondary == "Crit/Haste/Mastery"},
                         {"dmaul_energized_chestplate"})

    def test_secondary_counts(self):
        """The list's secondary split: six items with one secondary (the bow, the axe, the wand, the machete, the mace
        and Pimgib's Collar), nineteen with two and two with three (the staff and the chestplate)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 6, 2: 19, 3: 2})

    def test_jewelry(self):
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
            self.assertEqual(TYPES[key][1] in ("Finger", "Neck"), key in JEWELRY, key)

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on tank gear only (a Strength primary here, the Agility relic's Dodge aside: the
        shape rules check the rest)."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                self.assertIn(decl.primary, ("Strength (Solo)", "Agility (Solo)"), key)
        self.assertEqual(tank, {"dmaul_helm_of_awareness", "dmaul_idol_of_the_stolen_bark",
                                "dmaul_breakwater_legguards"})
        self.assertEqual(self.decls["dmaul_helm_of_awareness"].primary, "Strength (Solo)")  # stock has no primary
        self.assertEqual(self.decls["dmaul_idol_of_the_stolen_bark"].primary, "Agility (Solo)")  # the bear relic

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS | set(SET_PIECES):
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, relics, wands, jewelry, trinkets never
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1],
                                 ("Two-hand", "Off-hand", "Relic", "Ranged", "Trinket", "Finger", "Neck"), key)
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
        """The list changes no stock entry's class, subclass or slot; the only columns a declaration sets are the
        cleared ones (random property, resistances, a bow's ammo), the set id of a set piece and, on a new item, Bind on
        Pickup."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(CLEARED.get(key, {}))
            if key in SET_PIECES:
                want["itemset"] = SET_PIECES[key]
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property and no class restriction: the stock rows
        that carried one (Fervent Helm 3441, Felhide Cap and Shadewood Cloak's resistances, Pimgib's Collar's warlock
        mask) lose it."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")  # no class restriction

    def test_ranged_weapons(self):
        """The bow needs no ammo (hunter rework Q3); the wand carries no ammo column; the ranged slot holds exactly
        the bow and the wand."""
        bow = self.decls["dmaul_satyrs_bow"]
        self.assertEqual(dict(bow.columns)["ammo_type"], 0)
        ranged = {k for k, t in TYPES.items() if t[1] == "Ranged"}
        self.assertEqual(ranged, {"dmaul_satyrs_bow", "dmaul_lethtendriss_wand"})
        for key in ranged:
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the caster main-hand (InventoryType 21, an Intellect primary) takes the 60-100 physical cell; the bow
        # (InventoryType 15) takes the 60-100 bow cell; no other main-hand is a caster weapon
        rod = self.decls["dmaul_energetic_rod"]
        self.assertEqual(int(self.rows[rod.base]["InventoryType"]), 21)
        self.assertEqual(rod.primary, "Intellect (Solo)")
        self.assertEqual(int(self.rows[self.decls["dmaul_satyrs_bow"].base]["InventoryType"]), 15)
        for tier, built in self.built["dmaul_energetic_rod"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.445, tier)
        for tier, built in self.built["dmaul_satyrs_bow"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.405, tier)

    # --- the jewelry sets -----------------------------------------------------------------------------------------

    def test_the_set_pieces(self):
        """The four pieces carry their ItemSet id on every tier (the server counts worn pieces by `itemset`; ids
        1014-1017 are dire_maul_sets.py's) and pay the 0.9 set discount, the three rings are unique-equipped across
        tiers (G3 A: one ring cannot complete a set), the neck needs nothing (one neck slot), and no other item of the
        list is a set piece."""
        for key, decl in self.decls.items():
            if key in SET_PIECES:
                self.assertEqual(dict(decl.columns)["itemset"], SET_PIECES[key], key)
                for tier, built in self.built[key].items():
                    self.assertEqual(int(built.row["itemset"]), SET_PIECES[key], f"{key} {tier}")
                    self.assertAlmostEqual(float(built.breakdown["set_discount"]), 0.9, msg=f"{key} {tier}")
            else:
                self.assertNotIn("itemset", dict(decl.columns), key)
                for tier, built in self.built[key].items():
                    self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                    self.assertAlmostEqual(float(built.breakdown["set_discount"]), 1.0, msg=f"{key} {tier}")
        self.assertEqual({k for k, d in self.decls.items() if d.unique_equip}, SET_RINGS)
        self.assertEqual(sorted(SET_PIECES.values()), [1014, 1015, 1016, 1017])
        # the three rings sit in three different sets; their partners are in the West and North lists
        self.assertEqual(len({SET_PIECES[k] for k in SET_RINGS}), 3)
        self.assertEqual(TYPES["dmaul_tempest_talisman"], ("Neck", "Neck"))
        for key in SET_RINGS:
            self.assertEqual(TYPES[key][1], "Finger", key)

    def test_the_stock_spell_slots_are_absorbed(self):
        """Every stock spell slot of the 25 stock rows is folded into the budget (`absorbed_spell_slots`) or replaced by
        an effect: no declaration keeps a stock spell. The stock entry keeps the slot in the database (the server
        clears it at boot, lib/item_emit.py), every minted tier has it cleared, and the two effect items carry their
        own spell instead."""
        if not self.written:
            for entry, slots in STOCK_SPELLS.items():
                row = self.rows[entry]
                got = tuple((n, int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"])) for n in range(1, 6)
                            if int(row[f"spellid_{n}"]))
                self.assertEqual(got, slots, entry)
            for entry in STOCK_ENTRIES - set(STOCK_SPELLS):
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())  # nothing is kept
        for key, decl in self.decls.items():
            if decl.base is None or key in EFFECT_KEYS:
                continue
            stock = STOCK_SPELLS.get(decl.base, ())
            for tier, built in self.built[key].items():
                absorbed = int(built.plan["itemization"].get("absorbed_spell_slots", 0))
                self.assertEqual(absorbed, len(stock), f"{key} {tier}")
                slots = tuple((n, int(built.row[f"spellid_{n}"]), int(built.row[f"spelltrigger_{n}"]))
                              for n in range(1, 6) if int(built.row[f"spellid_{n}"]))
                if tier == "normal":
                    self.assertEqual(slots, stock if not self.written else slots, f"{key} {tier}")
                else:
                    self.assertEqual(slots, (), f"{key} {tier}")  # a minted tier has the absorbed slot cleared
        for key in EFFECT_KEYS:  # the stock Equip (22855, 20886) is replaced, not kept
            self.assertIn(STOCK_SPELLS[self.decls[key].base][0][1], (22855, 20886), key)
            self.assertNotEqual(self.decls[key].spells[0].spell_id, STOCK_SPELLS[self.decls[key].base][0][1], key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_new_effects(self):
        """Pimgib's Collar and Razor Gauntlets declare `spells=` naming a `scale="budget"` Equip spell of
        dire_maul_effects.py, in the list slice 217040-217069, the item spell of its family (never a helper), every
        tier's row carrying exactly that one spell on slot 1 (the per-tier copies are made at the write run)."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, EFFECT_SPELLS[key], key)
            self.assertEqual(spell.cooldown, -1, key)  # an Equip aura has no cooldown
            self.assertEqual(spell.scale, "budget", key)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in dire_maul_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({EFFECT_SPELLS[k] for k in EFFECT_KEYS}), 2)  # two different spells
        # no other declaration of this list writes its own spells
        for key, decl in self.decls.items():
            if key not in EFFECT_KEYS:
                self.assertIsNone(decl.spells, key)

    def test_the_effect_discount_and_limit_categories(self):
        """Each effect item pays 0.7 of its budget on every tier (the trinket 0.7, the plate hands 0.7), and exactly
        these two effect items plus the three set rings (`unique_equip=True`, G3 A) want a shared unique-equipped limit
        category (the write run mints them): nobody else passes `unique_equip`, the neck needs none."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)},
                         set(EFFECT_KEYS) | SET_RINGS)
        for key in EFFECT_KEYS:
            for tier, built in self.built[key].items():
                self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.7, f"{key} {tier}")
        for key, decl in self.decls.items():
            self.assertEqual(decl.unique_equip, True if key in SET_RINGS else None, key)
            self.assertNotIn("ItemLimitCategory", dict(decl.columns), key)
        lock = TOOL_ROOT / "source" / "items" / "item_limit_ids.lock"
        if lock.is_file() and not self.written:
            text = lock.read_text(encoding="utf-8")
            for key in LIST:
                self.assertNotIn(f" {key}", text, key)  # the write run mints the limit categories

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells_are_frozen(self):
        """The 60-100 cells the two declared multipliers stand for exist in the lock (the earlier lists froze them); no
        physical fallback was needed."""
        frozen_now = self.cells.frozen
        self.assertIn(("physical", 13, 3, 1), frozen_now)
        self.assertIn(("physical", 15, 3, 1), frozen_now)
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps_against_stock(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock's, the Heroic tier reads more
        than the Normal one, none is zero, and the built DPS is pinned."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(len(weapons), 6)  # the bow, axe, wand, staff, sword and mace
        for key in weapons:
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            self.assertEqual(int(normal.row["delay"]), int(self.rows[decl.base]["delay"]), key)
            if not self.written:
                row = self.rows[decl.base]
                stock = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (int(row["delay"]) / 1000)
                self.assertAlmostEqual(stock, STOCK_DPS[decl.base], delta=0.1, msg=key)
            if key in BUILT_DPS:
                self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
                self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        self.assertEqual(set(BUILT_DPS), weapons)
        # armor and jewelry carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Hit, Spell Power, flat Strength on Agility gear and the like) are not on any
        built row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        bow = self.built["dmaul_satyrs_bow"]  # Hit goes
        for tier in TIERS:
            self.assertNotIn("Hit", bow[tier].stats, tier)
            self.assertEqual(set(bow[tier].stats), {"Agi", "Crit"}, tier)
        helm = self.built["dmaul_helm_of_awareness"]  # stock has no primary
        for tier in TIERS:
            self.assertIn("Str", helm[tier].stats, tier)
        for tier in TIERS:
            self.assertNotIn("SP", self.built["dmaul_queldorei_channeling_rod"][tier].stats, tier)
            self.assertNotIn("Int", self.built["dmaul_queldorei_channeling_rod"][tier].stats, tier)

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it); every item carries
        Stamina."""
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
        """Hit, Defense, MP5, Attack Power and Spell Power are not stats of any materialized armor piece or jewelry
        (a caster weapon's off-budget Spell Power line aside)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                types = {int(built.row[f"stat_type{n}"]) for n in range(1, 11) if int(built.row[f"stat_value{n}"])}
                if built.breakdown["weapon_spell_power"] > 0:
                    types.discard(45)
                self.assertFalse(types & DEAD_STATS, f"{key} {tier}: {sorted(types & DEAD_STATS)}")

    def test_the_heroic_tier_reads_more(self):
        """Every Heroic stat line reads at least as much as its Normal one, and each empowered tier at least as much
        as the one below it."""
        for key, tiers in self.built.items():
            for stat, value in tiers["normal"].stats.items():
                self.assertGreaterEqual(tiers["heroic"].stats[stat], value, f"{key} {stat}")
            for lower, upper in zip(TIERS[1:], TIERS[2:]):
                for stat, value in tiers[lower].stats.items():
                    self.assertGreaterEqual(tiers[upper].stats[stat], value, f"{key} {upper} {stat}")

    # --- look donors ----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay,
        bonding): a relic of the right subclass, never another declaration's donor or stock entry nor a crafted set
        look donor (`lib/crafting_sets_data.py`); the visuals are unverified offline. Stats only: the donor's Equip
        spell is not copied (a new item copies the look columns, not spells)."""
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            self.assertEqual((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])),
                             (4, RELIC_SUBCLASS[key], 28), key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
            for tier, built in self.built[key].items():
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        self.assertEqual(len(set(DONORS.values())), 2)
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & STOCK_ENTRIES)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)


if __name__ == "__main__":
    unittest.main()
