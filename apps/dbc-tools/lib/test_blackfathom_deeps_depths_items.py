"""
The Blackfathom Deeps depths list items (gear stage BFDG-LIST-D: Lorgus Jett, Twilight Lord Kelris, Old Serra'kis and
Aku'mai): source/items/blackfathom_deeps_depths.py.

Checks:
  - the list: 25 items on the dungeon ladder, keys `bfd_` (the hard mode items are `bfd_hm_`, the quest rewards `bfdq_`;
    this test selects its own keys, never a prefix, because the shallows list shares it), one declaration per stock
    entry (8 `base=` items, 17 new), the bosses' counts (Lorgus Jett 5, Kelris 6, Old Serra'kis 6, Aku'mai 8), declared
    boss by boss in kill order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/blackfathom-deeps-rework.md
    ## Loot "Loot list" names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present
    (set BLACKFATHOM_DEEPS_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's table and the loot
    copy docs/dungeons/dungeon-loot-vanilla.md "### Blackfathom Deeps" are parsed: the two docs agree row for row (46
    rows) and this file's tables equal the rows of its four bosses (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5 (Lorgus Jett's five at 28 / 23: QUESTIONS G1 A, ruled by the user 2026-12-11); a stock item keeps its
    stock level and required level (pinned from a live read, 2026-12-11, before the write run); Normal is Rare, Heroic
    66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists (no new shape is needed here: shape 110 is the shallows list's);
  - jewelry carries secondaries only, the socket picks, new items Bind on Pickup with a look, the weapons' speed, the
    declared multiplier, the relics' subclass;
  - the effects: Twilight Dreamstone, Fang of Aku'mai, Bite of Serra'kis and Strike of the Hydra name a
    `scale="budget"` spell of blackfathom_deeps_effects.py inside the list effects' slice, pay the 0.7 discount and want
    a limit category; no other item has a spell; the two rebuilt weapon procs replace the stock slots (8313 and 13526,
    which stay untouched);
  - the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration, not one of this dungeon's 15
    stock entries or its keepers (the world rares), not a crafted-set look, and (when the docs are present) not named in
    the Razorfen Downs, Maraudon, T1 raid loot or T1 raid set designs.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding) are pinned only while no lock line holds one of this list's keys; names exclude this list's own
minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_depths_items.py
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
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

DOCS_DIR = Path(os.environ.get("BLACKFATHOM_DEEPS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DUNGEONS_DIR = DOCS_DIR / "dungeons"
R = Socket.RED

LORGUS, KELRIS, SERAKIS, AKUMAI = "Lorgus Jett", "Kelris", "Serakis", "Akumai"
BOSS_COUNT = {LORGUS: 5, KELRIS: 6, SERAKIS: 6, AKUMAI: 8}
BOSS_ORDER = [LORGUS, KELRIS, SERAKIS, AKUMAI]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-11), required level the item level - 5. Lorgus Jett has no stock item: QUESTIONS G1 A (user 2026-12-11) gives
# him Gelihast's 28 / 23. A G1 change is one line in source/items/blackfathom_deeps_depths.py and one here.
BOSS_LEVEL = {LORGUS: 28, KELRIS: 29, SERAKIS: 29, AKUMAI: 31}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "bfd_stormcall_shoulderguards": (LORGUS, None, "Int Mastery Proc"),
    "bfd_earthed_sabatons": (LORGUS, None, "Int Vers CDH"),
    "bfd_jetts_overloaded_mace": (LORGUS, None, "Int Mastery Haste"),
    "bfd_static_loop": (LORGUS, None, "Mastery Proc"),
    "bfd_totem_of_the_full_charge": (LORGUS, None, "Agi Haste Proc"),
    "bfd_rod_of_the_sleepwalker": (KELRIS, 1155, "Spi Haste CDH"),
    "bfd_gaze_dreamer_pants": (KELRIS, 6903, "Int Mastery Vers Crit"),
    "bfd_dreamers_cowl": (KELRIS, None, "Int Crit Mastery"),
    "bfd_nightmares_edge": (KELRIS, None, "Agi Crit Proc"),
    "bfd_lucid_pendant": (KELRIS, None, "Crit CDH"),
    "bfd_twilight_dreamstone": (KELRIS, None, "Int Mastery"),
    "bfd_glowing_thresher_cape": (SERAKIS, 6901, "Spi Haste Vers"),
    "bfd_bands_of_serrakis": (SERAKIS, 6902, "Agi Dodge Vers"),
    "bfd_bite_of_serrakis": (SERAKIS, 6904, "Agi Haste"),
    "bfd_threshfin_hide_legguards": (SERAKIS, None, "Agi Crit Proc"),
    "bfd_murkwater_coif": (SERAKIS, None, "Agi Crit Vers Haste"),
    "bfd_idol_of_the_thresher": (SERAKIS, None, "Agi Crit Mastery"),
    "bfd_strike_of_the_hydra": (AKUMAI, 6909, "Str Proc"),
    "bfd_leech_pants": (AKUMAI, 6910, "Spi Crit Haste"),
    "bfd_moss_cinch": (AKUMAI, 6911, "Spi Vers Mastery"),
    "bfd_corroded_scale_breastplate": (AKUMAI, None, "Str Haste Mastery Crit"),
    "bfd_slippers_of_clean_water": (AKUMAI, None, "Spi Mastery CDH"),
    "bfd_hydrascale_cloak": (AKUMAI, None, "Agi Crit Mastery"),
    "bfd_libram_of_the_sunken_moon": (AKUMAI, None, "Int Haste Crit"),
    "bfd_fang_of_akumai": (AKUMAI, None, "Str Crit"),
}
NAMES = {
    "bfd_stormcall_shoulderguards": "Stormcall Shoulderguards",
    "bfd_earthed_sabatons": "Earthed Sabatons",
    "bfd_jetts_overloaded_mace": "Jett's Overloaded Mace",
    "bfd_static_loop": "Static Loop",
    "bfd_totem_of_the_full_charge": "Totem of the Full Charge",
    "bfd_rod_of_the_sleepwalker": "Rod of the Sleepwalker",
    "bfd_gaze_dreamer_pants": "Gaze Dreamer Pants",
    "bfd_dreamers_cowl": "Dreamer's Cowl",
    "bfd_nightmares_edge": "Nightmare's Edge",
    "bfd_lucid_pendant": "Lucid Pendant",
    "bfd_twilight_dreamstone": "Twilight Dreamstone",
    "bfd_glowing_thresher_cape": "Glowing Thresher Cape",
    "bfd_bands_of_serrakis": "Bands of Serra'kis",
    "bfd_bite_of_serrakis": "Bite of Serra'kis",
    "bfd_threshfin_hide_legguards": "Threshfin Hide Legguards",
    "bfd_murkwater_coif": "Murkwater Coif",
    "bfd_idol_of_the_thresher": "Idol of the Thresher",
    "bfd_strike_of_the_hydra": "Strike of the Hydra",
    "bfd_leech_pants": "Leech Pants",
    "bfd_moss_cinch": "Moss Cinch",
    "bfd_corroded_scale_breastplate": "Corroded Scale Breastplate",
    "bfd_slippers_of_clean_water": "Slippers of Clean Water",
    "bfd_hydrascale_cloak": "Hydrascale Cloak",
    "bfd_libram_of_the_sunken_moon": "Libram of the Sunken Moon",
    "bfd_fang_of_akumai": "Fang of Aku'mai",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "bfd_stormcall_shoulderguards": ("Mail", "Shoulder"),
    "bfd_earthed_sabatons": ("Plate", "Feet"),
    "bfd_jetts_overloaded_mace": ("Mace", "One-hand"),
    "bfd_static_loop": ("Ring", "Finger"),
    "bfd_totem_of_the_full_charge": ("Relic", "Relic"),
    "bfd_rod_of_the_sleepwalker": ("Staff", "Two-hand"),
    "bfd_gaze_dreamer_pants": ("Cloth", "Legs"),
    "bfd_dreamers_cowl": ("Leather", "Head"),
    "bfd_nightmares_edge": ("Dagger", "One-hand"),
    "bfd_lucid_pendant": ("Neck", "Neck"),
    "bfd_twilight_dreamstone": ("Trinket", "Trinket"),
    "bfd_glowing_thresher_cape": ("Cloak", "Back"),
    "bfd_bands_of_serrakis": ("Leather", "Wrist"),
    "bfd_bite_of_serrakis": ("Dagger", "One-hand"),
    "bfd_threshfin_hide_legguards": ("Leather", "Legs"),
    "bfd_murkwater_coif": ("Mail", "Head"),
    "bfd_idol_of_the_thresher": ("Relic", "Relic"),
    "bfd_strike_of_the_hydra": ("Sword", "Two-hand"),
    "bfd_leech_pants": ("Cloth", "Legs"),
    "bfd_moss_cinch": ("Leather", "Waist"),
    "bfd_corroded_scale_breastplate": ("Plate", "Chest"),
    "bfd_slippers_of_clean_water": ("Cloth", "Feet"),
    "bfd_hydrascale_cloak": ("Cloak", "Back"),
    "bfd_libram_of_the_sunken_moon": ("Relic", "Relic"),
    "bfd_fang_of_akumai": ("Trinket", "Trinket"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Mail", "Shoulder"): {(4, 3, 3)}, ("Mail", "Head"): {(4, 3, 1)},
    ("Plate", "Feet"): {(4, 4, 8)}, ("Plate", "Chest"): {(4, 4, 5)},
    ("Leather", "Head"): {(4, 2, 1)}, ("Leather", "Wrist"): {(4, 2, 9)}, ("Leather", "Legs"): {(4, 2, 7)},
    ("Leather", "Waist"): {(4, 2, 6)},
    ("Cloth", "Legs"): {(4, 1, 7)}, ("Cloth", "Feet"): {(4, 1, 8)},
    ("Cloak", "Back"): {(4, 1, 16)},
    ("Ring", "Finger"): {(4, 0, 11)}, ("Neck", "Neck"): {(4, 0, 2)}, ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Relic", "Relic"): {(4, 7, 28), (4, 8, 28), (4, 9, 28)},
    ("Mace", "One-hand"): {(2, 4, 13), (2, 4, 21)}, ("Dagger", "One-hand"): {(2, 15, 13)},
    ("Staff", "Two-hand"): {(2, 10, 17)}, ("Sword", "Two-hand"): {(2, 8, 17)},
}
# The relic subclass the doc's names call for: a totem (9, enhancement), an idol (8, feral) and a libram (7, holy).
RELIC_SUBCLASS = {"bfd_totem_of_the_full_charge": 9, "bfd_idol_of_the_thresher": 8,
                  "bfd_libram_of_the_sunken_moon": 7}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Lorgus Jett": LORGUS, "Twilight Lord Kelris": KELRIS, "Old Serra'kis": SERAKIS, "Aku'mai": AKUMAI}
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

# The 8 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# This dungeon's 15 stock entries (the shallows list's seven and this list's eight): never a look donor (HANDOFF 3.3
# (d)). The world rares that stay and roll on top (Baron Aquanis 1454, 1481, 1491, 2271, 3414, 3416; Lorgus Jett 1454,
# 1486, 2271, 3413 to 3417) are keepers too: never a donor.
ALL_STOCK_15 = {6907, 6908, 888, 3078, 11121, 6905, 6906} | STOCK_ENTRIES
KEEPERS = {1454, 1481, 1486, 1491, 2271, 3413, 3414, 3415, 3416, 3417}
# The live stock rows, read 2026-12-11 (HANDOFF 1.3): (item level, required level, quality). All Rare; the required
# level is the item level - 5 on every one but Strike of the Hydra, Leech Pants and Moss Cinch (24, item level 31).
STOCK_ROWS = {1155: (29, 24, 3), 6903: (28, 23, 3), 6901: (29, 24, 3), 6902: (27, 22, 3), 6904: (28, 23, 3),
              6909: (31, 24, 3), 6910: (31, 24, 3), 6911: (31, 24, 3)}
# bonding (live 2026-12-11): Bind on Pickup (1) on all eight.
STOCK_BONDING = {entry: 1 for entry in STOCK_ROWS}
# no stock row is in a set, none has a Flags bit
STOCK_ITEMSET = {entry: 0 for entry in STOCK_ROWS}
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    1155: ((5, 6), (6, 6), (7, 11)),                    # Intellect 6, Spirit 6, Stamina 11
    6903: ((5, 4), (6, 3), (45, 6), (7, 11)),           # Intellect 4, Spirit 3, Spell Power 6, Stamina 11
    6901: ((6, 5), (5, 2), (7, 6)),                     # Spirit 5, Intellect 2, Stamina 6
    6902: ((4, 3), (3, 4), (7, 6)),                     # Strength 3, Agility 4, Stamina 6
    6904: (),                                           # no stats
    6909: (),                                           # no stats
    6910: ((5, 4), (6, 10), (7, 12)),                   # Intellect 4, Spirit 10, Stamina 12
    6911: ((5, 10), (7, 9)),                            # Intellect 10, Stamina 9
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident)
STOCK_ARMOR = {1155: 0, 6903: 36, 6901: 21, 6902: 39, 6904: 0, 6909: 0, 6910: 39, 6911: 56}
# The stock weapons (delay ms, min, max) and their DPS: the report's comparison (Rod of the Sleepwalker 23.8, Bite of
# Serra'kis 17.7, Strike of the Hydra 25.6).
STOCK_WEAPONS = {1155: (2800, 46.55, 86.45), 6904: (1300, 16.0, 30.0), 6909: (3300, 67.0, 102.0)}
# The two rebuilt weapon procs' stock spell slots (live 2026-12-11): entry -> (spell id, trigger, procs a minute). Both
# are dropped by the alters (the rebuilt spell takes the slot) and the stock spells stay untouched.
STOCK_PROC_SLOTS = {6904: (8313, 2, 2.2), 6909: (13526, 2, 1.0)}

# One socketed standalone armor piece per boss (the doc names none: designer question). The first socket is red, blue on
# tank gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge), by the first secondary.
SOCKETS = {
    "bfd_stormcall_shoulderguards": (R,),     # Lorgus Jett, Mail Intellect shoulder, Mastery first (takes Haste)
    "bfd_dreamers_cowl": (R,),                # Kelris, Leather Intellect head, Crit first
    "bfd_threshfin_hide_legguards": (R,),     # Old Serra'kis, Leather Agility legs, Crit first
    "bfd_corroded_scale_breastplate": (R,),   # Aku'mai, Plate Strength chest, Haste first
}
BONUS = {
    "bfd_stormcall_shoulderguards": 3267, "bfd_dreamers_cowl": 2874, "bfd_threshfin_hide_legguards": 2874,
    "bfd_corroded_scale_breastplate": 3267,
}
# The stock +4 enchant by the first secondary (Mastery, Haste, CDH take Haste; Versatility and Proc take Crit).
BONUS_BY_FIRST = {"Crit": 2874, "Haste": 3267, "Mastery": 3267, "CDH": 3267, "Vers": 2874, "Proc": 2874,
                  "Dodge": 2871, "Parry": 2871}
# Two-handers, trinkets, jewelry, relics, ranged weapons never carry a socket; the alters carry none.
NEVER_SOCKETS = {"bfd_rod_of_the_sleepwalker", "bfd_strike_of_the_hydra", "bfd_static_loop", "bfd_lucid_pendant",
                 "bfd_twilight_dreamstone", "bfd_fang_of_akumai", "bfd_totem_of_the_full_charge",
                 "bfd_idol_of_the_thresher", "bfd_libram_of_the_sunken_moon"}
# Jewelry (ring, neck) carries secondaries only.
JEWELRY = {"bfd_static_loop", "bfd_lucid_pendant"}
NO_PRIMARY = JEWELRY
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "bfd_stormcall_shoulderguards": 13131, "bfd_earthed_sabatons": 20128, "bfd_jetts_overloaded_mace": 13048,
    "bfd_static_loop": 13097, "bfd_totem_of_the_full_charge": 28248, "bfd_dreamers_cowl": 3020,
    "bfd_nightmares_edge": 2912, "bfd_lucid_pendant": 12047, "bfd_twilight_dreamstone": 19339,
    "bfd_threshfin_hide_legguards": 3022, "bfd_murkwater_coif": 10408, "bfd_idol_of_the_thresher": 28372,
    "bfd_corroded_scale_breastplate": 14915, "bfd_slippers_of_clean_water": 14195, "bfd_hydrascale_cloak": 4706,
    "bfd_libram_of_the_sunken_moon": 28592, "bfd_fang_of_akumai": 19342,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: none (no ranged weapon
# in this list).
CLEARED: dict[str, dict] = {}
# The caster one-hander below level 60 that takes the 60-100 cell on every tier.
DECLARED_MULTS = {"bfd_jetts_overloaded_mace": 0.445}
WEAPONS = {"bfd_jetts_overloaded_mace", "bfd_rod_of_the_sleepwalker", "bfd_nightmares_edge", "bfd_bite_of_serrakis",
           "bfd_strike_of_the_hydra"}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system); the stock DPS is in
# STOCK_WEAPONS for the three alters.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "bfd_jetts_overloaded_mace": (17.50, 48.00),
    "bfd_rod_of_the_sleepwalker": (22.89, 57.14),
    "bfd_nightmares_edge": (18.22, 47.95),
    "bfd_bite_of_serrakis": (17.50, 47.95),
    "bfd_strike_of_the_hydra": (24.16, 61.11),
}

# Effect items. key -> the item spell's trigger (blackfathom_deeps_effects.py: the item spell of the family, never a
# helper). The list effects' slice of the `blackfathom_deeps_items` reservation is 218760-218799.
EFFECT_KEYS = {
    "bfd_twilight_dreamstone": SpellTrigger.USE,
    "bfd_bite_of_serrakis": SpellTrigger.ON_EQUIP,
    "bfd_strike_of_the_hydra": SpellTrigger.ON_EQUIP,
    "bfd_fang_of_akumai": SpellTrigger.ON_EQUIP,
}
# The item spell of each effect (blackfathom_deeps_effects.py): Lucid (the Dreamstone's Use) and the three melee proc
# auras. The payouts (Poison, Corrosive Poison, Corrode) are triggered spells, never the item's own.
EFFECT_SPELLS = {
    "bfd_twilight_dreamstone": 218766, "bfd_bite_of_serrakis": 218767, "bfd_strike_of_the_hydra": 218769,
    "bfd_fang_of_akumai": 218771,
}
EFFECT_SPELL_SLICE = range(218760, 218800)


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
    """{short stat names} of a doc stats cell ("Agility, Crit; Defense goes" -> {Agi, Crit})."""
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


class BlackfathomDeepsDepthsItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text): the shallows list included
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 25)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 8)
        self.assertEqual(len(self.decls) - len(bases), 17)  # seventeen new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("bfd_") and not key.startswith(("bfd_hm_", "bfdq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared boss by boss in kill order (Lorgus Jett, Kelris, Old Serra'kis, Aku'mai), in this file's table order
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 25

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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree row for row (all 46 rows), and this
        file's names, boss, call, type, slot and stats equal the rows of its four bosses. The docs/ checkout is a
        nested private repo and may be absent (CI): a skip."""
        main = DUNGEONS_DIR / "blackfathom-deeps-rework.md"
        copy = DUNGEONS_DIR / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/blackfathom-deeps-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        hub_rows = _table(main, r"^### Loot list", r"^\*\*Hard mode|^## |^### (?!Loot list)", 6)
        copy_rows = _table(copy, r"^### Blackfathom Deeps\s*$", r"^\*\*Hard mode", 6)
        self.assertEqual(len(hub_rows), 46)
        self.assertEqual(hub_rows, copy_rows)  # the hub and the tracker agree on every row
        parsed = {}
        for cells in hub_rows:
            boss, item, call, kind, slot, stats = cells[:6]
            if boss not in DOC_BOSS:
                continue
            parsed[item.strip("*")] = (DOC_BOSS[boss], call, kind, slot, _short(stats))
        self.assertEqual(set(parsed), set(by_name))
        for name, (boss, call, kind, slot, stats) in parsed.items():
            key = by_name[name]
            self.assertEqual(boss, LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. No alter changes its slot (the staff stays a two-hander 17, the daggers one-hand
        13)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
            if key in RELIC_SUBCLASS:
                self.assertEqual(got, (4, RELIC_SUBCLASS[key], 28), key)
        for key, inv in (("bfd_rod_of_the_sleepwalker", 17), ("bfd_strike_of_the_hydra", 17),
                         ("bfd_bite_of_serrakis", 13), ("bfd_nightmares_edge", 13),
                         ("bfd_jetts_overloaded_mace", 13)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        if not self.written:
            for entry, inv in ((1155, 17), (6909, 17), (6904, 13)):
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
            self.assertEqual(decl.ilvl, BOSS_LEVEL[LIST[key][0]], key)  # the boss's highest stock level
            self.assertIsNone(decl.required_level, key)  # the DSL default, item level - 5
            self.assertEqual(decl.quality, Quality.RARE, key)  # Rare on Normal, never Uncommon or Epic

    def test_stock_levels(self):
        """A stock item keeps its stock level and required level, so no declaration sets a level; the stock rows are
        Rare, Bind on Pickup, with no suffix, no random property, no resistance, no class restriction, no set and no
        limit category (pinned before the write run only)."""
        self.assertEqual(set(STOCK_ROWS), STOCK_ENTRIES)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            level, required, quality = STOCK_ROWS[decl.base]
            self.assertIsNone(decl.ilvl, key)
            self.assertIsNone(decl.required_level, key)
            self.assertIsNone(decl.quality, key)  # every stock row is Rare already
            self.assertEqual(decl.overrides, (), key)
            if self.written:
                continue  # the write run rewrote the live rows (cleared columns)
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(int(row["bonding"]), STOCK_BONDING[decl.base], key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["RandomProperty"]), 0, key)
            self.assertEqual(int(row["itemset"]), STOCK_ITEMSET[decl.base], key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR[decl.base], key)
            self.assertEqual(int(row["block"]), 0, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list: Kelris 29, Old Serra'kis 29 and Aku'mai
        31; Lorgus Jett has no stock item and takes Gelihast's 28 (QUESTIONS G1 A, ruled by the user 2026-12-11);
        required level the item level - 5 for all four."""
        for boss in (KELRIS, SERAKIS, AKUMAI):
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertEqual([s for _, (b, s, _) in LIST.items() if b == LORGUS and s is not None], [])  # no stock item
        # G1 A: Gelihast's list is the nearest stocked boss on the route (its Algae Fists are 28 / 23, live 2026-12-11)
        self.assertEqual(BOSS_LEVEL[LORGUS], 28)
        if not self.written:
            self.assertEqual(int(self.rows[6906]["ItemLevel"]), BOSS_LEVEL[LORGUS])
        levels = {LORGUS: (28, 23), KELRIS: (29, 24), SERAKIS: (29, 24), AKUMAI: (31, 26)}
        for boss, (level, required) in levels.items():
            self.assertEqual(_boss_levels(boss), (level, required), boss)
        # Aku'mai's stock rows need only 24 (item level 31): her adds still take 31 / 26, as Mutanus's and Charlga's did
        self.assertEqual({e: STOCK_ROWS[e][1] for e in (6909, 6910, 6911)}, {6909: 24, 6910: 24, 6911: 24})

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
                self.assertEqual(int(built.row["bonding"]), 1, f"{key} {tier}")  # BoP on every tier
            self.assertTrue(int(self.built[key]["heroic"].row["Flags"]) & 0x8, key)  # the stock Heroic flag
            self.assertFalse(int(normal.row["Flags"]) & 0x8, key)
        # Lorgus Jett's five new items (G1 A): 28 / 23
        for key, (boss, _, _) in LIST.items():
            if boss == LORGUS:
                row = self.built[key]["normal"].row
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"])), (28, 23), key)

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog; none of them is the new shape 110 (the shallows list's
        Oracle's Tidewrap)."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
                    self.assertLessEqual(by_name[name]["shape_id"], 109, f"{key}: {name}")
        # the three-secondary shapes: Gaze Dreamer Pants 45, Murkwater Coif 44, Corroded Scale Breastplate 42
        self.assertEqual({k: d.secondary for k, d in self.decls.items() if d.secondary.count("/") == 2},
                         {"bfd_gaze_dreamer_pants": "Crit/Mastery/Versatility",
                          "bfd_murkwater_coif": "Crit/Haste/Versatility",
                          "bfd_corroded_scale_breastplate": "Crit/Haste/Mastery"})
        self.assertEqual(by_name["Crit/Mastery/Versatility"]["shape_id"], 45)
        self.assertEqual(by_name["Crit/Haste/Versatility"]["shape_id"], 44)
        self.assertEqual(by_name["Crit/Haste/Mastery"]["shape_id"], 42)
        self.assertEqual(by_name["CDH/Versatility"]["shape_id"], 74)
        self.assertEqual(by_name["Mastery/CDH"]["shape_id"], 84)
        self.assertEqual(by_name["Dodge/Versatility"]["shape_id"], 87)
        self.assertEqual(self.decls["bfd_earthed_sabatons"].secondary, "CDH/Versatility")
        self.assertEqual(self.decls["bfd_bands_of_serrakis"].secondary, "Dodge/Versatility")

    def test_secondary_counts(self):
        """The list's secondary split: four items with one secondary (Twilight Dreamstone, Bite of Serra'kis, Strike of
        the Hydra, Fang of Aku'mai), eighteen with two (the ring and the neck included) and three with three (Gaze
        Dreamer Pants, Murkwater Coif, Corroded Scale Breastplate)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[1]), sorted(("bfd_twilight_dreamstone", "bfd_bite_of_serrakis",
                                                      "bfd_strike_of_the_hydra", "bfd_fang_of_akumai")))
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 4, 2: 18, 3: 3})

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
        """Dodge, Parry and Block go on tank gear only (the shape rules check the rest): Bands of Serra'kis, a Leather
        Tank piece (Agility primary)."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                self.assertEqual(decl.primary, "Agility (Solo)", key)
        self.assertEqual(tank, {"bfd_bands_of_serrakis"})

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, relics, jewelry, trinkets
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
        # the bonus follows the first secondary in the doc's order
        for key, bonus in BONUS.items():
            first = LIST[key][2].split()[1]
            self.assertEqual(bonus, BONUS_BY_FIRST[first], key)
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
        """The list changes no stock entry's class, subclass or slot, flag or set: the only column a declaration sets
        is Bind on Pickup on every new item. A stock entry declares none."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(CLEARED.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
            self.assertNotIn("itemset", columns, key)
            self.assertNotIn("Flags", columns, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})
        # no unique flag and no set on any built row (the effect items get a limit category, minted at the write run)
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertFalse(int(built.row["Flags"]) & 0x80000, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix and no class restriction."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")

    def test_no_ranged_weapon(self):
        """This list has no bow, gun, crossbow or wand (those are the shallows'): no item sets an ammo type."""
        for key, decl in self.decls.items():
            self.assertNotIn("ammo_type", dict(decl.columns), key)
            self.assertNotEqual(TYPES[key][1], "Ranged", key)

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the caster one-hander (an Intellect primary) takes the 60-100 physical cell on every tier
        mace = self.decls["bfd_jetts_overloaded_mace"]
        self.assertEqual(mace.primary, "Intellect (Solo)")
        for tier, built in self.built["bfd_jetts_overloaded_mace"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.445, tier)
        # the bucket-step check accepted every other weapon on its live role cell
        for key in WEAPONS - set(DECLARED_MULTS):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_new_effects(self):
        """The four effect items declare `spells=` naming a `scale="budget"` spell of blackfathom_deeps_effects.py, in
        the list effects' slice 218760-218799, the item spell of its family (never a helper), every tier's row carrying
        exactly that one spell on slot 1 (the per-tier copies are made at the write run); nobody else declares a spell,
        keeps one or absorbs one."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, EFFECT_SPELLS[key], key)
            self.assertEqual(spell.cooldown, -1, key)  # an Equip aura has none; a Use keeps the spell's own 2 min
            self.assertEqual(spell.scale, "budget", key)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in blackfathom_deeps_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({EFFECT_SPELLS[k] for k in EFFECT_KEYS}), 4)  # four different spells
        # the Dreamstone is the one Use (a positive self aura, so the bots press it); the three others are Equip auras
        self.assertEqual({k for k, t in EFFECT_KEYS.items() if t == SpellTrigger.USE}, {"bfd_twilight_dreamstone"})
        # no other tier row of the list has a spell slot (nothing is kept or absorbed)
        for key, tiers in self.built.items():
            if key in EFFECT_KEYS:
                continue
            for tier, built in tiers.items():
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 0, f"{key} {tier}")

    def test_the_rebuilt_weapon_procs_replace_the_stock_slots(self):
        """Bite of Serra'kis (Poison 8313, 2.2 procs a minute) and Strike of the Hydra (Corrosive Poison 13526, 1 proc
        a minute) lose their stock Chance on hit slot and take the rebuilt spell in its place on every tier; the stock
        spells are never edited (the live rows are pinned before the write run, and neither stock id is a spell this
        repo declares)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key, entry in (("bfd_bite_of_serrakis", 6904), ("bfd_strike_of_the_hydra", 6909)):
            stock = STOCK_PROC_SLOTS[entry][0]
            self.assertNotIn(stock, spell_ids, key)  # the stock spell is untouched: no declaration here owns it
            self.assertNotEqual(self.decls[key].spells[0].spell_id, stock, key)
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["spellid_1"]), EFFECT_SPELLS[key], f"{key} {tier}")
                for n in range(1, 6):
                    self.assertNotEqual(int(built.row[f"spellid_{n}"]), stock, f"{key} {tier}")
                # the stock slot's procs a minute are gone with it: the rebuilt proc is an Equip aura, a flat chance
                self.assertEqual(float(built.row["spellppmRate_1"]), 0.0, f"{key} {tier}")
                self.assertEqual(int(built.row["spelltrigger_1"]), int(SpellTrigger.ON_EQUIP), f"{key} {tier}")
        if not self.written:
            for entry, (spell, trigger, ppm) in STOCK_PROC_SLOTS.items():
                row = self.rows[entry]
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"])),
                                 (spell, trigger, ppm), entry)
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), entry)

    def test_no_other_stock_spell_slot(self):
        """No other stock row of the eight alters has a spell slot (live item_template 2026-12-11), so no declaration
        keeps or absorbs one beyond the two rebuilt procs."""
        if not self.written:
            for entry in STOCK_ENTRIES - set(STOCK_PROC_SLOTS):
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)

    def test_the_effect_discount_and_limit_category(self):
        """The four effect items pay 0.7 of their budget on every tier (the weapons their role cell times 0.7) and want
        a shared unique-equipped limit category (the write run mints it): nobody else does (G18 A: no wearer
        dual-wields two Bites of Serra'kis, of any tiers)."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECT_KEYS))
        for key in EFFECT_KEYS:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if key == "bfd_bite_of_serrakis":  # the dagger's role cell x 0.7 (0.718 x 0.7 on Normal, 0.445 x 0.7)
                    self.assertAlmostEqual(mult, {"normal": 0.5026}.get(tier, 0.3115), places=4, msg=f"{key} {tier}")
                elif key == "bfd_strike_of_the_hydra":  # the two-hander's role cell x 0.7 (1.0, then 0.791)
                    self.assertAlmostEqual(mult, {"normal": 0.7}.get(tier, 0.5537), places=4, msg=f"{key} {tier}")
                else:
                    self.assertEqual(mult, 0.7, f"{key} {tier}")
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
        """The cells the weapons read exist in the lock (the earlier lists froze them); no physical fallback was
        needed."""
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the donor's or the stock row's, the Heroic
        tier reads more than the Normal one, none is zero, the three alters' stock DPS is pinned (before the write run)
        and the built DPS is pinned."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(weapons, WEAPONS)
        for key in weapons:
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            source = decl.base if decl.base is not None else decl.like
            self.assertEqual(int(normal.row["delay"]), int(self.rows[source]["delay"]), key)
            self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
            self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        self.assertEqual(set(BUILT_DPS), weapons)
        if not self.written:
            for entry, (delay, low, high) in STOCK_WEAPONS.items():
                row = self.rows[entry]
                self.assertEqual(int(row["delay"]), delay, entry)
                self.assertAlmostEqual(float(row["dmg_min1"]), low, places=2, msg=entry)
                self.assertAlmostEqual(float(row["dmg_max1"]), high, places=2, msg=entry)
        # armor, relics, trinkets and jewelry carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Intellect on Spirit pieces, Spirit and Spell Power on Intellect pieces, flat
        Strength on an Agility leather piece) are not on any built row: each built row carries exactly the new shapes'
        stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("bfd_rod_of_the_sleepwalker", {"Spi", "Haste", "CDH"}),  # Intellect goes
                            ("bfd_gaze_dreamer_pants", {"Int", "Mastery", "Vers", "Crit"}),  # Spirit, SP go
                            ("bfd_glowing_thresher_cape", {"Spi", "Haste", "Vers"}),  # Intellect goes
                            ("bfd_bands_of_serrakis", {"Agi", "Dodge", "Vers"}),  # Strength goes
                            ("bfd_bite_of_serrakis", {"Agi", "Haste"}),
                            ("bfd_strike_of_the_hydra", {"Str", "Proc"}),
                            ("bfd_leech_pants", {"Spi", "Crit", "Haste"}),  # Intellect goes
                            ("bfd_moss_cinch", {"Spi", "Vers", "Mastery"})):  # was Intellect
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Int", self.built["bfd_rod_of_the_sleepwalker"][tier].stats, tier)
            self.assertNotIn("Spi", self.built["bfd_gaze_dreamer_pants"][tier].stats, tier)
            self.assertNotIn("Int", self.built["bfd_glowing_thresher_cape"][tier].stats, tier)
            self.assertNotIn("Str", self.built["bfd_bands_of_serrakis"][tier].stats, tier)
            self.assertNotIn("Int", self.built["bfd_leech_pants"][tier].stats, tier)
            self.assertNotIn("Int", self.built["bfd_moss_cinch"][tier].stats, tier)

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
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay): a
        stock item of the doc's type, never another declaration's donor or stock entry (the shallows list's included),
        one of this dungeon's 15 stock entries or its keepers (the world rares), nor a crafted set look donor
        (`lib/crafting_sets_data.py`); and, when the docs are present, nobody the unbuilt Razorfen Downs, Maraudon, T1
        raid loot or T1 raid set designs name. The visuals are unverified offline. Stats only: the donor's Equip spell
        is not copied (a new item copies the look columns, not spells)."""
        self.assertEqual(len(DONORS), 17)
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
        self.assertEqual(len(set(DONORS.values())), 17)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & ALL_STOCK_15)
        self.assertFalse(set(DONORS.values()) & KEEPERS)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
        # (b) the unbuilt designs keep or use these entries: none of the donors' names appears in them
        unbuilt = [DUNGEONS_DIR / name for name in ("razorfen-downs-rework.md", "maraudon-rework.md",
                                                   "raid-loot-t1.md", "raid-sets-t1.md")]
        if all(path.is_file() for path in unbuilt):
            text = "\n".join(path.read_text(encoding="utf-8") for path in unbuilt).lower()
            for key, donor in DONORS.items():
                self.assertNotIn(self.rows[donor]["name"].lower(), text, f"{key}: donor {donor}")


if __name__ == "__main__":
    unittest.main()
