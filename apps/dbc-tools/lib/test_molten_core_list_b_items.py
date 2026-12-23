"""
The Molten Core list B items (gear stage MC-LIST-B: Shazzrah, Baron Geddon, Sulfuron Harbinger and Golemagg, plus
Thunderstrike): source/items/molten_core_list_b.py.

Checks:
  - the list: 33 declarations on the raid ladder `RAID_T1`, keys `mc_` (the hard mode items are `mchm_`, the tokens
    `mc_token_`; this test selects its own keys, never a prefix, because lists A and C and the hard mode file share it),
    one declaration per stock entry (16 `base=` items, 17 new), the bosses' counts (Shazzrah 8, Baron Geddon 8,
    Sulfuron Harbinger 9 with Thunderstrike, Golemagg 8), declared boss by boss in route order, Thunderstrike right
    after Shadowstrike; Thunderstrike is the 87th row of the stage, not a list row;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/molten-core-rework.md
    ## Loot names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    MOLTEN_CORE_GEAR_DOCS_DIR to a docs/ checkout, the docs root, to run it from a worktree) the hub's table and the
    loot copy docs/dungeons/raid-loot-t1.md "### Molten Core" are parsed: the two docs agree row for row (86 rows) and
    this file's tables equal the rows of its four bosses (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - levels: every item is Epic at item level 66 on Normal and 76 on Heroic, required level 60 on every tier (HANDOFF
    12.1: the seven rows below 60 are lifted, here four of them), Bind on Pickup on every tier; a stock entry's live
    row is pinned before the write run only;
  - every shape the list names exists;
  - the primary-less pieces (the Pendant, Seal of the Archmagus, Shard of the Flame), the one tank piece, the four
    sockets (G17), no socket anywhere else;
  - the alter columns on every tier: no random property, no resistance, AllowableClass -1, FlagsExtra 0 and
    AllowableRace -1, Flags as the declaration says (the unique-equipped flag stays on the Seal and goes from the two
    effect trinkets), `itemset` 0 on Shard of the Flame only (G8);
  - the effects: six items name a `scale="budget"` spell of molten_core_effects.py inside the list effects' slice, pay
    the 0.7 discount and want a limit category; the stock slots are replaced or absorbed and no stock effect spell
    stays on any tier; both Shadowstrike tiers' Use names the same tier of Thunderstrike and the other way round;
  - the weapons: speed, role cells, the G10 Normal DPS floor;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration, not one of this stage's 58
    bases, not a crafted-set look, and (when the docs are present) not named in the Molten Core or T1 raid designs.

Every check passes before and after the write run (RB-109, HANDOFF section 14): stock values (levels, stats, flags,
spell slots, bonding) are pinned only while no lock line holds one of this list's keys; names exclude this list's own
minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_molten_core_list_b_items.py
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

from lib import item_key_refs  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl.items import NULL_PRIMARY_SHAPE, Quality, Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

# MOLTEN_CORE_GEAR_DOCS_DIR is the docs root (the tests append `dungeons/` themselves).
DOCS_DIR = Path(os.environ.get("MOLTEN_CORE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DUNGEONS_DIR = DOCS_DIR / "dungeons"

SHAZZRAH, GEDDON, SULFURON, GOLEMAGG = "Shazzrah", "Baron Geddon", "Sulfuron Harbinger", "Golemagg"
BOSS_COUNT = {SHAZZRAH: 8, GEDDON: 8, SULFURON: 9, GOLEMAGG: 8}  # Sulfuron's 9 are 8 list items and Thunderstrike
BOSS_ORDER = [SHAZZRAH, GEDDON, SULFURON, GOLEMAGG]
THUNDERSTRIKE = "mc_thunderstrike"
ILVL_NORMAL, ILVL_HEROIC, REQUIRED = 66, 76, 60

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "mc_aged_core_leather_gloves": (SHAZZRAH, 18823, "Agi Vers CDH"),
    "mc_belt_of_the_blink_step": (SHAZZRAH, None, "Agi Mastery Vers"),
    "mc_salamander_scale_pants": (SHAZZRAH, 18875, "Int Vers Proc"),
    "mc_helm_of_the_lifegiver": (SHAZZRAH, 18870, "Int Mastery CDH"),
    "mc_bracers_of_the_linked_gate": (SHAZZRAH, None, "Int Crit Proc"),
    "mc_pendant_of_the_counterspell": (SHAZZRAH, None, "Crit CDH"),
    "mc_shazzrahs_gate_shard": (SHAZZRAH, None, "Int Proc"),
    "mc_fire_runed_grimoire": (SHAZZRAH, 19142, "Int Mastery Proc"),
    "mc_mana_igniting_cord": (GEDDON, 19136, "Int CDH Proc"),
    "mc_cinderhide_wristwraps": (GEDDON, None, "Spi Mastery CDH"),
    "mc_girdle_of_the_second_detonation": (GEDDON, None, "Int Haste Proc"),
    "mc_flameguard_gauntlets": (GEDDON, 19143, "Str Crit Proc"),
    "mc_seal_of_the_archmagus": (GEDDON, 17110, "Crit Mastery CDH"),
    "mc_shard_of_the_flame": (GEDDON, 17082, "Vers Mastery"),
    "mc_talisman_of_ephemeral_power": (GEDDON, 18820, "Int Crit"),
    "mc_totem_of_the_living_bomb": (GEDDON, None, "Agi Proc"),
    "mc_mantle_of_the_dark_mending": (SULFURON, None, "Spi Mastery CDH"),
    "mc_wristguards_of_stability": (SULFURON, 19146, "Agi Crit Vers"),
    "mc_pauldrons_of_the_flame_standard": (SULFURON, None, "Str Mastery Proc"),
    "mc_drape_of_the_harbinger": (SULFURON, None, "Str Vers Proc"),
    "mc_flamewaker_priests_kris": (SULFURON, None, "Spi Mastery CDH"),
    "mc_flamewakers_hatchet": (SULFURON, None, "Agi Vers Proc"),
    "mc_harbingers_flameblade": (SULFURON, None, "Str Crit Vers"),
    "mc_shadowstrike": (SULFURON, 17074, "Agi CDH"),
    "mc_thunderstrike": (SULFURON, 17223, "Agi CDH"),  # Shadowstrike's line; not in the docs
    "mc_corehound_leash_girdle": (GOLEMAGG, None, "Agi Crit CDH"),
    "mc_magmaforged_vambraces": (GOLEMAGG, None, "Str Crit Vers"),
    "mc_link_of_the_burning_chain": (GOLEMAGG, None, "Str CDH"),
    "mc_golemaggs_knuckle": (GOLEMAGG, None, "Str Dodge Parry"),
    "mc_azuresong_mageblade": (GOLEMAGG, 17103, "Int Crit CDH"),
    "mc_obsidian_edged_blade": (GOLEMAGG, 18822, "Str Mastery CDH"),
    "mc_staff_of_dominance": (GOLEMAGG, 18842, "Int Vers Proc"),
    "mc_blastershot_launcher": (GOLEMAGG, 17072, "Agi Mastery Proc"),
}
NAMES = {
    "mc_aged_core_leather_gloves": "Aged Core Leather Gloves",
    "mc_belt_of_the_blink_step": "Belt of the Blink Step",
    "mc_salamander_scale_pants": "Salamander Scale Pants",
    "mc_helm_of_the_lifegiver": "Helm of the Lifegiver",
    "mc_bracers_of_the_linked_gate": "Bracers of the Linked Gate",
    "mc_pendant_of_the_counterspell": "Pendant of the Counterspell",
    "mc_shazzrahs_gate_shard": "Shazzrah's Gate Shard",
    "mc_fire_runed_grimoire": "Fire Runed Grimoire",
    "mc_mana_igniting_cord": "Mana Igniting Cord",
    "mc_cinderhide_wristwraps": "Cinderhide Wristwraps",
    "mc_girdle_of_the_second_detonation": "Girdle of the Second Detonation",
    "mc_flameguard_gauntlets": "Flameguard Gauntlets",
    "mc_seal_of_the_archmagus": "Seal of the Archmagus",
    "mc_shard_of_the_flame": "Shard of the Flame",
    "mc_talisman_of_ephemeral_power": "Talisman of Ephemeral Power",
    "mc_totem_of_the_living_bomb": "Totem of the Living Bomb",
    "mc_mantle_of_the_dark_mending": "Mantle of the Dark Mending",
    "mc_wristguards_of_stability": "Wristguards of Stability",
    "mc_pauldrons_of_the_flame_standard": "Pauldrons of the Flame Standard",
    "mc_drape_of_the_harbinger": "Drape of the Harbinger",
    "mc_flamewaker_priests_kris": "Flamewaker Priest's Kris",
    "mc_flamewakers_hatchet": "Flamewaker's Hatchet",
    "mc_harbingers_flameblade": "Harbinger's Flameblade",
    "mc_shadowstrike": "Shadowstrike",
    "mc_thunderstrike": "Thunderstrike",
    "mc_corehound_leash_girdle": "Corehound Leash Girdle",
    "mc_magmaforged_vambraces": "Magmaforged Vambraces",
    "mc_link_of_the_burning_chain": "Link of the Burning Chain",
    "mc_golemaggs_knuckle": "Golemagg's Knuckle",
    "mc_azuresong_mageblade": "Azuresong Mageblade",
    "mc_obsidian_edged_blade": "Obsidian Edged Blade",
    "mc_staff_of_dominance": "Staff of Dominance",
    "mc_blastershot_launcher": "Blastershot Launcher",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling); Thunderstrike mirrors Shadowstrike.
TYPES = {
    "mc_aged_core_leather_gloves": ("Leather", "Hands"),
    "mc_belt_of_the_blink_step": ("Leather", "Waist"),
    "mc_salamander_scale_pants": ("Leather", "Legs"),
    "mc_helm_of_the_lifegiver": ("Mail", "Head"),
    "mc_bracers_of_the_linked_gate": ("Mail", "Wrist"),
    "mc_pendant_of_the_counterspell": ("Neck", "Neck"),
    "mc_shazzrahs_gate_shard": ("Trinket", "Trinket"),
    "mc_fire_runed_grimoire": ("Held in off-hand", "Off-hand"),
    "mc_mana_igniting_cord": ("Cloth", "Waist"),
    "mc_cinderhide_wristwraps": ("Leather", "Wrist"),
    "mc_girdle_of_the_second_detonation": ("Mail", "Waist"),
    "mc_flameguard_gauntlets": ("Plate", "Hands"),
    "mc_seal_of_the_archmagus": ("Ring", "Finger"),
    "mc_shard_of_the_flame": ("Trinket", "Trinket"),
    "mc_talisman_of_ephemeral_power": ("Trinket", "Trinket"),
    "mc_totem_of_the_living_bomb": ("Relic", "Relic"),
    "mc_mantle_of_the_dark_mending": ("Cloth", "Shoulder"),
    "mc_wristguards_of_stability": ("Leather", "Wrist"),
    "mc_pauldrons_of_the_flame_standard": ("Plate", "Shoulder"),
    "mc_drape_of_the_harbinger": ("Cloak", "Back"),
    "mc_flamewaker_priests_kris": ("Dagger", "Main-hand"),
    "mc_flamewakers_hatchet": ("Axe", "One-hand"),
    "mc_harbingers_flameblade": ("Sword", "One-hand"),
    "mc_shadowstrike": ("Polearm", "Two-hand"),
    "mc_thunderstrike": ("Polearm", "Two-hand"),
    "mc_corehound_leash_girdle": ("Mail", "Waist"),
    "mc_magmaforged_vambraces": ("Plate", "Wrist"),
    "mc_link_of_the_burning_chain": ("Trinket", "Trinket"),
    "mc_golemaggs_knuckle": ("Mace", "One-hand"),
    "mc_azuresong_mageblade": ("Sword", "Main-hand"),
    "mc_obsidian_edged_blade": ("Sword", "Two-hand"),
    "mc_staff_of_dominance": ("Staff", "Two-hand"),
    "mc_blastershot_launcher": ("Gun", "Ranged"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Leather", "Hands"): {(4, 2, 10)},
    ("Leather", "Waist"): {(4, 2, 6)},
    ("Leather", "Legs"): {(4, 2, 7)},
    ("Leather", "Wrist"): {(4, 2, 9)},
    ("Mail", "Head"): {(4, 3, 1)},
    ("Mail", "Wrist"): {(4, 3, 9)},
    ("Mail", "Waist"): {(4, 3, 6)},
    ("Neck", "Neck"): {(4, 0, 2)},
    ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Held in off-hand", "Off-hand"): {(4, 0, 23)},
    ("Cloth", "Waist"): {(4, 1, 6)},
    ("Cloth", "Shoulder"): {(4, 1, 3)},
    ("Plate", "Hands"): {(4, 4, 10)},
    ("Plate", "Shoulder"): {(4, 4, 3)},
    ("Plate", "Wrist"): {(4, 4, 9)},
    ("Ring", "Finger"): {(4, 0, 11)},
    ("Relic", "Relic"): {(4, 9, 28)},
    ("Cloak", "Back"): {(4, 1, 16)},
    ("Dagger", "Main-hand"): {(2, 15, 21)},
    ("Axe", "One-hand"): {(2, 0, 13)},
    ("Sword", "One-hand"): {(2, 7, 13)},
    ("Polearm", "Two-hand"): {(2, 6, 17)},
    ("Mace", "One-hand"): {(2, 4, 13)},
    ("Sword", "Main-hand"): {(2, 7, 21)},
    ("Sword", "Two-hand"): {(2, 8, 17)},
    ("Staff", "Two-hand"): {(2, 10, 17)},
    ("Gun", "Ranged"): {(2, 3, 26)},
}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Shazzrah": SHAZZRAH, "Baron Geddon": GEDDON, "Sulfuron Harbinger": SULFURON, "Golemagg": GOLEMAGG}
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

# The 16 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# This stage's 58 bases (the 57 list rows and Thunderstrike): never a look donor (HANDOFF 14.8). Lists A and C own the
# other 42.
OTHER_BASES = {
    17063, 17065, 17066, 17069, 17071, 17073, 17076, 17077, 17102, 17104, 17105, 17106, 17107, 17109, 18203, 18803,
    18805, 18806, 18808, 18809, 18810, 18811, 18812, 18814, 18815, 18816, 18817, 18821, 18824, 18829, 18832, 18861,
    18872, 18878, 18879, 19137, 19138, 19139, 19140, 19144, 19145, 19147,
}
ALL_BASES = STOCK_ENTRIES | OTHER_BASES
# The live stock rows, read 2026-12-22: (item level, required level, quality). All Epic, Bind on Pickup, no random
# property, no class or race restriction, no FlagsExtra bit, no limit category, maxcount 0.
STOCK_ROWS = {
    18823: (69, 60, 4), 18875: (64, 59, 4), 18870: (62, 57, 4), 19142: (70, 60, 4), 19136: (71, 60, 4),
    19143: (69, 60, 4), 17110: (70, 60, 4), 17082: (74, 60, 4), 18820: (66, 60, 4), 19146: (65, 60, 4),
    17074: (63, 58, 4), 17223: (63, 58, 4), 17103: (71, 60, 4), 18822: (68, 60, 4), 18842: (70, 60, 4),
    17072: (70, 60, 4),
}
# The seven rows below required level 60 that the ladder does not lift (HANDOFF 12.1); four are in this list.
LIFTED_REQUIRED = {18875, 18870, 17074, 17223}
# Stock Flags (live 2026-12-22): 0x80000 unique-equipped on three; the polearms 0x440.
STOCK_FLAGS = {17082: 524288, 17110: 524288, 18820: 524352, 17074: 1088, 17223: 1088}
UNIQUE_FLAG = 0x80000
# Stock itemset: Shard of the Flame is in set 241 (G8).
STOCK_ITEMSET = {17082: 241}
# Stock resistances (live): item -> {column: value}; every other row has none.
STOCK_RESISTANCES = {
    18823: {"fire_res": 8, "shadow_res": 5}, 18875: {"fire_res": 10},
    17110: {"fire_res": 6, "nature_res": 6, "frost_res": 6, "shadow_res": 6, "arcane_res": 6},
}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    18823: ((4, 15), (37, 12), (32, 14), (7, 16)),   # Strength 15, Expertise 12, Crit 14, Stamina 16
    18875: ((5, 19), (45, 37), (7, 19)),             # Intellect 19, Spell Power 37, Stamina 19
    18870: ((5, 26), (6, 8), (45, 19), (7, 17)),     # Intellect 26, Spirit 8, Spell Power 19, Stamina 17
    19142: ((5, 20), (45, 11), (7, 12)),             # Intellect 20, Spell Power 11, Stamina 12
    19136: ((5, 13), (45, 20), (32, 11), (7, 17)),   # Intellect 13, Spell Power 20, Crit 11, Stamina 17
    19143: ((32, 41), (7, 16)),                      # Crit 41, Stamina 16
    17110: ((5, 15), (6, 15), (7, 12)),              # Intellect 15, Spirit 15, Stamina 12
    17082: (),                                       # no stats
    18820: (),
    19146: ((4, 29), (7, 11)),                       # Strength 29, Stamina 11
    17074: (),
    17223: (),
    17103: ((5, 12), (32, 14), (45, 40), (7, 12)),   # Intellect 12, Crit 14, Spell Power 40, Stamina 12
    18822: ((4, 20), (37, 9), (7, 21)),              # Strength 20, Expertise 9, Stamina 21
    18842: ((5, 20), (6, 8), (32, 8), (45, 22), (7, 22)),
    17072: ((32, 16), (7, 12)),                      # Crit 16, Stamina 12
}
# armor of the stock rows (the budget replaces them on every tier; no stock row of the 16 carries block)
STOCK_ARMOR = {18823: 163, 18875: 206, 18870: 384, 19136: 70, 19143: 558, 19146: 107}
# The stock weapons (delay ms, min, max) and their stock DPS (the G10 floor's reference).
STOCK_WEAPONS = {
    17074: (3100, 147.0, 221.0), 17223: (3100, 147.0, 221.0), 17103: (2400, 88.2, 163.8),
    18822: (3400, 154.01, 286.018), 18842: (2900, 105.256, 195.475), 17072: (2600, 89.5986, 166.397),
}
STOCK_DPS = {
    "mc_shadowstrike": 59.35, "mc_thunderstrike": 59.35, "mc_azuresong_mageblade": 52.5,
    "mc_obsidian_edged_blade": 64.71, "mc_staff_of_dominance": 51.85, "mc_blastershot_launcher": 49.23,
}
# The stock spell slots (live 2026-12-22): entry -> {slot: (spell id, trigger)}; only the non-empty ones.
STOCK_SLOTS = {
    17082: {1: (23210, 1)}, 17110: {1: (21361, 1)}, 18820: {1: (23271, 0)},
    17074: {1: (21170, 2), 2: (21180, 0)}, 17223: {1: (21179, 2), 2: (21181, 0)},
    18875: {2: (21365, 1)}, 19143: {2: (15813, 1)},
}
# The stock effect spells that stay on no tier of any item here (the replaced procs and Uses); the absorbed stat Equips
# (21365, 21361, 15813) are shared with other items and fold into the budget.
REPLACED_SPELLS = {23210, 23271, 21170, 21180, 21179, 21181}
# The items whose stock Equip folds into the budget with no replacement (`absorbed_spell_slots`).
ABSORBED = {"mc_salamander_scale_pants": 21365, "mc_flameguard_gauntlets": 15813, "mc_seal_of_the_archmagus": 21361}
# ... as a bitmask of the stock slots (bit n-1 for slot n): the pants' and the gauntlets' Equip sit in slot 2, the
# Seal's in slot 1 (STOCK_SLOTS).
ABSORBED_SLOTS = {"mc_salamander_scale_pants": 2, "mc_flameguard_gauntlets": 2, "mc_seal_of_the_archmagus": 1}

# Sockets (G17): key -> (colors, bonus enchant). The stock +4 ratings: Crit 2874, Haste 3267.
SOCKETS = {
    "mc_belt_of_the_blink_step": ((Socket.RED,), 3267),
    "mc_girdle_of_the_second_detonation": ((Socket.RED,), 3267),
    "mc_pauldrons_of_the_flame_standard": ((Socket.RED,), 3267),
    "mc_corehound_leash_girdle": ((Socket.RED,), 2874),
}
# Two-handers, trinkets, relics, jewelry, off-hands, ranged weapons and every one-hand weapon carry none.
NEVER_SOCKETS = {key for key, (_, _, _) in LIST.items() if key not in SOCKETS}
# The primary-less pieces carry secondaries only.
NO_PRIMARY = {"mc_pendant_of_the_counterspell", "mc_seal_of_the_archmagus", "mc_shard_of_the_flame"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "mc_belt_of_the_blink_step": 21609, "mc_bracers_of_the_linked_gate": 19582, "mc_pendant_of_the_counterspell": 19491,
    "mc_shazzrahs_gate_shard": 17909, "mc_cinderhide_wristwraps": 19587, "mc_girdle_of_the_second_detonation": 18676,
    "mc_totem_of_the_living_bomb": 29389, "mc_mantle_of_the_dark_mending": 32108,
    "mc_pauldrons_of_the_flame_standard": 20184, "mc_drape_of_the_harbinger": 20068,
    "mc_flamewaker_priests_kris": 20070, "mc_flamewakers_hatchet": 21242, "mc_harbingers_flameblade": 29124,
    "mc_corehound_leash_girdle": 16572, "mc_magmaforged_vambraces": 19112, "mc_link_of_the_burning_chain": 13966,
    "mc_golemaggs_knuckle": 18866,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item.
CLEARED = {
    "mc_aged_core_leather_gloves": {"fire_res": 0, "shadow_res": 0},
    "mc_salamander_scale_pants": {"fire_res": 0},
    "mc_seal_of_the_archmagus": {"fire_res": 0, "nature_res": 0, "frost_res": 0, "shadow_res": 0, "arcane_res": 0},
    "mc_shard_of_the_flame": {"itemset": 0, "Flags": 0},
    "mc_talisman_of_ephemeral_power": {"Flags": 0x40},
    "mc_blastershot_launcher": {"ammo_type": 0},
}
WEAPONS = {key for key, kind in TYPES.items() if next(iter(DOC_TYPES[kind]))[0] == 2}
# The two effect weapons pay 0.7 of their role cell; no weapon declares a multiplier of its own.
EFFECT_WEAPONS = {"mc_shadowstrike", "mc_thunderstrike"}

TIERS = ("normal", "heroic")
DEAD_STATS = {12, 31, 37, 38, 43, 45}  # Defense, Hit, Expertise, Attack Power, MP5, Spell Power (stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system; no G10 lift is needed).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "mc_flamewaker_priests_kris": (48.00, 57.37),
    "mc_flamewakers_hatchet": (47.95, 57.31),
    "mc_harbingers_flameblade": (47.95, 57.31),
    "mc_shadowstrike": (61.11, 73.04),
    "mc_thunderstrike": (61.11, 73.04),
    "mc_golemaggs_knuckle": (48.00, 57.37),
    "mc_azuresong_mageblade": (48.00, 57.37),
    "mc_obsidian_edged_blade": (61.11, 73.04),
    "mc_staff_of_dominance": (57.14, 68.29),
    "mc_blastershot_launcher": (57.14, 68.29),
}
# G10: a Normal weapon tier more than 10% under its stock DPS is lifted toward stock (tier_extra_dps), never above the
# item's own Heroic tier; none is needed here (Azuresong Mageblade, the closest, is 8.6% under).
TIER_LIFTS: dict[str, float] = {}

# Effect items: key -> the item spells in slot order (spell id, trigger); molten_core_effects.py
# (MC-FX-EFFECTS-READY.txt).
# The list effects' slice of the `molten_core_items` reservation is 224600-224679.
EFFECT_SLICE = range(224600, 224680)
EFFECTS: dict[str, tuple[tuple[int, SpellTrigger], ...]] = {
    "mc_shazzrahs_gate_shard": ((224614, SpellTrigger.ON_EQUIP),),
    "mc_shard_of_the_flame": ((224616, SpellTrigger.ON_EQUIP),),
    "mc_talisman_of_ephemeral_power": ((224618, SpellTrigger.USE),),
    "mc_shadowstrike": ((224619, SpellTrigger.ON_EQUIP), (224621, SpellTrigger.USE)),
    "mc_thunderstrike": ((224622, SpellTrigger.ON_EQUIP), (224624, SpellTrigger.USE)),
    "mc_link_of_the_burning_chain": ((224625, SpellTrigger.USE),),
}
# The transform Uses (CREATE_ITEM / SUMMON_CHANGE_ITEM): not buffs, so no aura; each names the partner's Heroic tier.
TRANSFORM_USES = {224621: "mc_thunderstrike", 224624: "mc_shadowstrike"}
TRANSFORM_CATEGORY, TRANSFORM_CATEGORY_COOLDOWN = 1150, 60000
# The Uses with an aura (bots press a positive Use that applies one, HANDOFF 14.10).
AURA_USES = {224618, 224625}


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
    """{short stat names} of a doc stats cell ("Agility, Crit; keeps its proc" -> {Agi, Crit})."""
    parts = [s.strip() for s in stats_cell.split(";")[0].split(",")]
    return {DOC_STATS[s] for s in parts if s != "extra Stamina"}  # another list's row may say "extra Stamina"


def _doc_name(cell: str) -> str:
    """An item cell of the docs: bold for an add, a trailing entry for a stock item."""
    return re.sub(r"\s+\d{4,5}$", "", cell.strip().strip("*").strip())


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
    (`ResolvedTier.spells` stays None: the declaration's 76 spell). Every cell the list reads is in the lock already
    (`cells.appended` is empty: the test pins it), so the numbers are the same before and after the write run."""
    from lib import item_emit, item_variants, weapon_spell_power  # noqa: PLC0415

    tables, catalog = item_variants.load_itemization_tables()
    live_rows = id_blocks.spell_tables.load_live_item_template_rows()
    lock_text = item_variants.CELLS_LOCK_PATH.read_text()
    cells = item_variants.FrozenRoleCells(item_variants.RoleCells(), item_variants.parse_cells_lock(lock_text))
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


def _slots(row) -> dict[int, tuple[int, int]]:
    """The non-empty spell slots of an item_template row: slot -> (spell id, trigger)."""
    return {n: (int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"])) for n in range(1, 6)
            if int(row[f"spellid_{n}"])}


class MoltenCoreListBItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text): lists A and C and the hard mode file included
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 33)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 16)  # 15 alters and Thunderstrike
        self.assertEqual(len(self.decls) - len(bases), 17)  # 17 new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "raid_t1", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("mc_") and not key.startswith(("mchm_", "mc_token_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared boss by boss in route order, in this file's table order
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_thunderstrike_is_the_87th_row(self):
        """Thunderstrike is declared right after Shadowstrike (the minted ids of HANDOFF 13 follow the order), is a
        stock `base=` on the same ladder, and is not a list row: 32 of the 33 are the approved list."""
        keys = list(self.decls)
        self.assertEqual(keys.index(THUNDERSTRIKE), keys.index("mc_shadowstrike") + 1)
        self.assertEqual(self.decls[THUNDERSTRIKE].base, 17223)
        self.assertEqual(len([k for k in self.decls if k != THUNDERSTRIKE]), 32)
        # the write run mints one Heroic row per stock base and a Normal plus a Heroic row per new item: 50
        minted = sum(len(d.ladder.tiers) - (1 if d.base is not None else 0) for d in self.decls.values())
        self.assertEqual(minted, 50)
        # each tier of the pair has the same shape (Shadowstrike's line)
        a, b = self.decls["mc_shadowstrike"], self.decls[THUNDERSTRIKE]
        self.assertEqual((a.primary, a.secondary, a.ilvl, a.quality, a.required_level),
                         (b.primary, b.secondary, b.ilvl, b.quality, b.required_level))

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 33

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
        """The hub doc's list and the raid loot copy, parsed: the two agree row for row (all 86 rows), and this file's
        names, boss, call, type, slot and stats equal the rows of its four bosses (Thunderstrike is in neither doc).
        The docs/ checkout is a nested private repo and may be absent (CI): a skip."""
        main = DUNGEONS_DIR / "molten-core-rework.md"
        copy = DUNGEONS_DIR / "raid-loot-t1.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/molten-core-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items() if key != THUNDERSTRIKE}
        # the hub doc: Type | Slot | Stats | Item | Boss | Call (the new items are bold, a stock item ends in its entry)
        hub = {}
        for cells in _table(main, r"^\| Type \| Slot \| Stats \| Item \| Boss \| Call \|", r"^\*\*Hard mode", 6):
            kind, slot, stats, item, boss, call = cells[:6]
            hub[_doc_name(item)] = (boss, call, kind, slot, stats)
        # the loot copy: Boss | Item | Call | Type | Slot | Stats
        tracker = {}
        for cells in _table(copy, r"^### Molten Core\s*$", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            tracker[_doc_name(item)] = (boss, call, kind, slot, stats)
        self.assertEqual(len(hub), 86)
        self.assertEqual(len(tracker), 86)
        self.assertEqual(set(hub), set(tracker))
        for name in hub:  # the hub and the tracker agree on every row
            self.assertEqual(hub[name][:4], tracker[name][:4], name)
            self.assertEqual(_short(hub[name][4]), _short(tracker[name][4]), name)
        parsed = {name: row for name, row in hub.items() if row[0] in DOC_BOSS}
        self.assertEqual(set(parsed), set(by_name))
        self.assertEqual(len(parsed), 32)
        for name, (boss, call, kind, slot, stats) in parsed.items():
            key = by_name[name]
            self.assertEqual(DOC_BOSS[boss], LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(_short(stats), set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. No alter changes its slot."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        for key, inv in (("mc_shadowstrike", 17), ("mc_thunderstrike", 17), ("mc_flamewaker_priests_kris", 21),
                         ("mc_azuresong_mageblade", 21), ("mc_staff_of_dominance", 17),
                         ("mc_obsidian_edged_blade", 17), ("mc_blastershot_launcher", 26),
                         ("mc_fire_runed_grimoire", 23), ("mc_totem_of_the_living_bomb", 28),
                         ("mc_helm_of_the_lifegiver", 1), ("mc_shard_of_the_flame", 12)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        self.assertEqual(int(self.built["mc_totem_of_the_living_bomb"]["normal"].row["subclass"]), 9)  # a shaman totem
        if not self.written:
            for entry in STOCK_ENTRIES:
                self.assertIn(int(self.rows[entry]["InventoryType"]), {i for t in DOC_TYPES.values() for _, _, i in t},
                              entry)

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
            self.assertEqual(decl.ilvl, ILVL_NORMAL, key)
            self.assertEqual(decl.required_level, REQUIRED, key)  # the default (ilvl - 5 = 61) is above the cap
            self.assertEqual(decl.quality, Quality.EPIC, key)

    def test_stock_levels(self):
        """Every stock item is declared at 66 Epic (G1, a stock row below 66 rises and one above falls) and passes
        required level 60 only where the stock row is below it (HANDOFF 12.1: Shadowstrike, Thunderstrike, Helm of the
        Lifegiver and Salamander Scale Pants). The live rows are Epic, Bind on Pickup, with no suffix, no random
        property, no class or race restriction, no FlagsExtra bit, no limit category and no maxcount (pinned before
        the write run only)."""
        self.assertEqual(set(STOCK_ROWS), STOCK_ENTRIES)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            level, required, quality = STOCK_ROWS[decl.base]
            self.assertEqual((decl.ilvl, decl.quality), (ILVL_NORMAL, Quality.EPIC), key)
            self.assertEqual(decl.required_level, REQUIRED if decl.base in LIFTED_REQUIRED else None, key)
            self.assertEqual(decl.overrides, (), key)
            if self.written:
                continue  # the write run rewrote the live rows (cleared columns)
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(decl.base in LIFTED_REQUIRED, required < REQUIRED, key)
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["RandomProperty"]), 0, key)  # none of the 16 carries a suffix
            self.assertEqual(int(row["itemset"]), STOCK_ITEMSET.get(decl.base, 0), key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)
            self.assertEqual(int(row["AllowableRace"]), -1, key)  # no faction bit
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS.get(decl.base, 0), key)
            self.assertEqual(int(row["FlagsExtra"]), 0, key)
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["maxcount"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR.get(decl.base, 0), key)
            self.assertEqual(int(row["block"]), 0, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), STOCK_RESISTANCES.get(decl.base, {}).get(column, 0),
                                 f"{key} {column}")

    def test_resolved_levels(self):
        """Each tier row: 66 Epic on Normal, 76 Epic on Heroic, required level 60 on both, Bind on Pickup, the stock
        0x8 flag on Heroic only."""
        for key in self.decls:
            self.assertEqual(set(self.built[key]), set(TIERS), key)
            for tier, level in (("normal", ILVL_NORMAL), ("heroic", ILVL_HEROIC)):
                built = self.built[key][tier]
                row = built.row
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                                 (level, REQUIRED, int(Quality.EPIC)), f"{key} {tier}")
                self.assertEqual((built.plan["ilvl"], built.plan["required"]), (level, REQUIRED), f"{key} {tier}")
                self.assertEqual(int(row["bonding"]), 1, f"{key} {tier}")  # BoP on every tier
            self.assertTrue(int(self.built[key]["heroic"].row["Flags"]) & 0x8, key)  # the stock Heroic flag
            self.assertFalse(int(self.built[key]["normal"].row["Flags"]) & 0x8, key)

    # --- shapes ---------------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog, with the id the live table gives it."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
        for name, shape_id in (("Agility (Solo)", 23), ("Strength (Solo)", 22), ("Intellect (Solo)", 24),
                               ("Spirit (Solo)", 71), ("Crit (Solo)", 25), ("Proc (Solo)", 73),
                               ("CDH (Solo)", 72), ("Crit/Versatility", 32), ("Mastery/Versatility", 36),
                               ("Crit/CDH", 37), ("Crit/Proc", 39), ("Haste/Proc", 40), ("CDH/Versatility", 74),
                               ("Mastery/Proc", 75), ("Mastery/CDH", 84), ("Versatility/Proc", 85),
                               ("Proc/CDH", 86), ("Dodge/Parry", 62), ("Crit/Mastery/CDH", 109)):
            self.assertEqual(by_name[name]["shape_id"], shape_id, name)

    def test_secondary_counts(self):
        """The list's secondary split, counted from the doc's stats, so a changed line shows."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[3]), ["mc_seal_of_the_archmagus"])
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 6, 2: 26, 3: 1})
        # one secondary: the primary-and-one pieces (the Solo-secondary trinkets, the Totem and the two polearms)
        self.assertEqual(sorted(by_count[1]), sorted([
            "mc_shazzrahs_gate_shard", "mc_talisman_of_ephemeral_power", "mc_totem_of_the_living_bomb",
            "mc_shadowstrike", "mc_thunderstrike", "mc_link_of_the_burning_chain"]))

    def test_primary_less_pieces(self):
        """The Pendant, Seal of the Archmagus and Shard of the Flame carry secondaries only, share 0 (the doc names no
        primary on a neck, a ring, and this trinket); every other item has a primary."""
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)  # jewelry and trinkets: no tank stat
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on Strength or Agility tank gear only (the shape rules check the rest): Golemagg's
        Knuckle, the Strength one-hand mace, is this list's one tank piece."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary or ""):
                tank.add(key)
                self.assertEqual(decl.primary, "Strength (Solo)", key)
        self.assertEqual(tank, {"mc_golemaggs_knuckle"})

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        """G17: one red socket on an add that is a standalone armor piece per boss, the bonus a stock +4 rating by the
        first secondary, on both tiers; no socket on any other item."""
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({LIST[k][0] for k in SOCKETS}, set(BOSS_ORDER))  # one per boss
        self.assertEqual(len(SOCKETS), 4)
        for key in SOCKETS:
            self.assertIsNone(self.decls[key].base, key)  # an add, never an alter
            self.assertEqual(TYPES[key][0] in ("Leather", "Mail", "Plate", "Cloth"), True, key)
            self.assertNotEqual(TYPES[key][1], "Trinket", key)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)
            self.assertIsNone(self.decls[key].socket_bonus, key)
        for key, decl in self.decls.items():
            for tier, built in self.built[key].items():
                colors = tuple(int(built.row[f"socketColor_{n}"]) for n in (1, 2, 3))
                if key in SOCKETS:
                    self.assertEqual(colors, (int(Socket.RED), 0, 0), f"{key} {tier}")
                    self.assertEqual(int(built.row["socketBonus"]), SOCKETS[key][1], f"{key} {tier}")
                else:
                    self.assertEqual(colors, (0, 0, 0), f"{key} {tier}")
                    self.assertEqual(int(built.row["socketBonus"]), 0, f"{key} {tier}")

    def test_column_edits(self):
        """The list changes no stock entry's class, subclass or slot: the columns a declaration sets are Bind on Pickup
        on every new item and the CLEARED ones (the stock resistances, the unique-equipped flag on the two effect
        trinkets, `itemset` 0 on Shard of the Flame, the gun's no-ammo). The shape replaces the dead lines (no
        `extra_stamina`)."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(CLEARED.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
            self.assertNotIn("AllowableClass", columns, key)
        self.assertEqual({k for k, d in self.decls.items() if "itemset" in dict(d.columns)}, {"mc_shard_of_the_flame"})
        self.assertEqual({k for k, d in self.decls.items() if d.extra_stamina}, set())
        # a stock resistance is cleared by a column on exactly the three stock rows that carry one
        cleared = {k for k, c in CLEARED.items() if any(col.endswith("_res") for col in c)}
        self.assertEqual({LIST[k][1] for k in cleared}, set(STOCK_RESISTANCES))
        for key in cleared:
            self.assertEqual({c for c in CLEARED[key] if c.endswith("_res")},
                             set(STOCK_RESISTANCES[LIST[key][1]]), key)

    def test_unique_flag_and_itemset(self):
        """G8 and HANDOFF 12.1: Seal of the Archmagus (no effect) keeps the stock unique-equipped flag on both tiers;
        the two effect trinkets that carry it lose it (the limit category replaces it); nothing else has it. Shard of
        the Flame leaves set 241 on both tiers; no other row of the list is in a set."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                flags = int(built.row["Flags"])
                self.assertEqual(bool(flags & UNIQUE_FLAG), key == "mc_seal_of_the_archmagus", f"{key} {tier}")
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
        talisman = self.built["mc_talisman_of_ephemeral_power"]
        self.assertEqual(int(talisman["normal"].row["Flags"]), 0x40)  # the stock 0x80040 minus 0x80000
        self.assertEqual(int(talisman["heroic"].row["Flags"]), 0x40 | 0x8)
        for key in ("mc_shadowstrike", THUNDERSTRIKE):
            self.assertEqual(int(self.built[key]["normal"].row["Flags"]), 1088, key)  # the polearms' stock flags stay
        if not self.written:
            self.assertEqual(int(self.rows[17082]["itemset"]), 241)  # the stock row is still in set 241

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix, no class restriction, and no
        race restriction or FlagsExtra bit (a faction bit would lock the item to one side)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableRace"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row.get("FlagsExtra") or 0), 0, f"{key} {tier}")

    def test_the_gun_needs_no_ammo(self):
        """The Blastershot Launcher is the only ranged weapon of the list and declares no ammo (ranged_weapons.py skips
        every entry an item declaration owns): every tier carries ammo type 0."""
        for key, decl in self.decls.items():
            if key == "mc_blastershot_launcher":
                self.assertEqual(dict(decl.columns)["ammo_type"], 0, key)
                for tier, built in self.built[key].items():
                    self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")
            else:
                self.assertNotIn("ammo_type", dict(decl.columns), key)

    def test_declared_multipliers(self):
        """No declaration sets a budget multiplier or extra DPS: every weapon keeps its live role cell (the bucket-step
        check passed each) and the two effect weapons pay 0.7 of it."""
        for key, decl in self.decls.items():
            self.assertIsNone(decl.budget_mult, key)
            self.assertIsNone(decl.extra_dps, key)
            self.assertFalse(decl.free_dps, key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_effects(self):
        """Six items declare `spells=` naming spells of molten_core_effects.py in the list effects' slice, each
        `scale="budget"`, in the order the READY file gives (an Equip proc before a transform Use); every tier's row
        carries exactly those spells on slots 1 (and 2), the per-tier copies being made at the write run; nobody else
        declares a spell, keeps one or has one in a spell slot (the absorbed Equips aside)."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECTS))
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())
        for key, wanted in EFFECTS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), len(wanted), key)
            for slot, (spell, (spell_id, trigger)) in enumerate(zip(decl.spells, wanted), start=1):
                self.assertEqual(spell.spell_id, spell_id, f"{key} slot {slot}")
                self.assertEqual(int(spell.trigger), int(trigger), f"{key} slot {slot}")
                self.assertEqual(spell.scale, "budget", f"{key} slot {slot}")
                self.assertEqual(spell.charges, 0, f"{key} slot {slot}")
                self.assertIn(spell.spell_id, spell_by_id, key)  # declared in molten_core_effects.py
                self.assertIn(spell.spell_id, EFFECT_SLICE, key)  # the list effects' slice of the reservation
                self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                self.assertEqual(_slots(built.row), {n: (i, int(t)) for n, (i, t) in enumerate(wanted, start=1)},
                                 f"{key} {tier}")
                self.assertEqual({float(built.row[f"spellppmRate_{n}"]) for n in range(1, 6)}, {0.0}, f"{key} {tier}")
        self.assertEqual(len({i for w in EFFECTS.values() for i, _ in w}), 8)  # eight different item spells
        # no other tier row of the list has a spell slot but the absorbed stock Equips of the Normal (stock) tier
        for key, tiers in self.built.items():
            if key in EFFECTS:
                continue
            for tier, built in tiers.items():
                if key in ABSORBED and tier == "normal":
                    continue  # the stock entry keeps its Equip in the database (the server clears it)
                self.assertEqual(_slots(built.row), {}, f"{key} {tier}")

    def test_the_uses_keep_their_own_cooldowns(self):
        """G26: every Use takes its cooldown from its spell (`use_spell` leaves -1, category 0): the Talisman 90 sec,
        the Link 2 min, the transforms category 1150 with a 60 sec category cooldown on the spell (stock), off the
        GCD; a Use in a scaled family has its own copy per tier (`scale="budget"`)."""
        for key, wanted in EFFECTS.items():
            for slot, (spell_id, trigger) in enumerate(wanted, start=1):
                if trigger != SpellTrigger.USE:
                    continue
                spell = self.decls[key].spells[slot - 1]
                self.assertEqual((spell.cooldown, spell.category, spell.category_cooldown), (-1, 0, -1), key)
                entry = next(e for e in self.reg.spells if int(e["id"]) == spell_id)["_spell"]
                if spell_id not in TRANSFORM_USES:
                    self.assertGreater(entry.cooldown_ms or 0, 0, f"{key}: the Use's own cooldown")
        cooldowns = {224618: 90000, 224625: 120000}
        for spell_id, cooldown in cooldowns.items():
            entry = next(e for e in self.reg.spells if int(e["id"]) == spell_id)["_spell"]
            self.assertEqual(entry.cooldown_ms, cooldown, spell_id)

    def test_the_uses_with_an_aura_read_positive(self):
        """G27: the Talisman's and the Link's Use carry an APPLY_AURA effect (the stat buff), so `IsPositive()` is true
        and a bot presses them (UseTrinketAction: a positive Use needs an aura); the two transforms are not buffs."""
        apply_aura = 6
        for spell_id in AURA_USES:
            entry = next(e for e in self.reg.spells if int(e["id"]) == spell_id)["_spell"]
            self.assertTrue(any(int(e.type) == apply_aura for e in entry.effects), spell_id)
        for spell_id in TRANSFORM_USES:
            entry = next(e for e in self.reg.spells if int(e["id"]) == spell_id)["_spell"]
            self.assertFalse(any(int(e.type) == apply_aura for e in entry.effects), spell_id)

    def test_the_transforms_name_their_partner_per_tier(self):
        """The two transform Uses carry the partner's key at the reference (Heroic) tier; the copy builder rewrites the
        Normal copy's reference to the partner's Normal tier (WP-0 lib change 1), so Normal Shadowstrike turns into
        the stock Thunderstrike 17223, Heroic Shadowstrike into the minted Heroic Thunderstrike, and the other way
        round (17074 and the minted Heroic Shadowstrike)."""
        from lib import item_spell_copies as copies  # noqa: PLC0415

        spells = [{**e, "_source_class": "items"} for e in self.reg.spells if e.get("_spell") is not None]
        index = copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        reference = self.decls["mc_shadowstrike"].ladder.effect_reference
        self.assertEqual(reference, "heroic")
        for spell_id, partner in TRANSFORM_USES.items():
            entry = next(e for e in self.reg.spells if int(e["id"]) == spell_id)["_spell"]
            self.assertEqual(entry.raw_overrides["EffectItemType_1"], item_key_refs.ref(partner, "heroic"), spell_id)
            made = copies.build_copies(index, [spell_id], {spell_id: spell_id + 100_000}, 0.9, "t", None, "normal",
                                       reference)[spell_id]
            self.assertEqual(made.raw_overrides["EffectItemType_1"], item_key_refs.ref(partner, "normal"), spell_id)
        # the resolve: the run's assignment holds a base= item's stock entry for its first tier (HANDOFF 15.3)
        entries = {("mc_shadowstrike", "normal"): 17074, ("mc_shadowstrike", "heroic"): 60001,
                   ("mc_thunderstrike", "normal"): 17223, ("mc_thunderstrike", "heroic"): 60002}
        probe = [{"id": 1, "raw_overrides": {"EffectItemType_1": item_key_refs.ref(partner, tier)}}
                 for partner in ("mc_shadowstrike", "mc_thunderstrike") for tier in ("normal", "heroic")]
        self.assertEqual(item_key_refs.resolve(probe, entries), [])
        self.assertEqual([p["raw_overrides"]["EffectItemType_1"] for p in probe], [17074, 60001, 17223, 60002])

    def test_the_pair_shares_the_transform_category(self):
        """Both Uses of both tiers sit in category 1150 with a 60 sec category cooldown on the spell, as the stock
        Uses 21180 and 21181 did, so a wearer cannot flip a polearm back and forth faster than once a minute."""
        for spell_id in TRANSFORM_USES:
            entry = next(e for e in self.reg.spells if int(e["id"]) == spell_id)["_spell"]
            self.assertEqual(int(entry.category), TRANSFORM_CATEGORY, spell_id)
            self.assertEqual(int(entry.category_cooldown_ms), TRANSFORM_CATEGORY_COOLDOWN, spell_id)

    def test_no_stock_effect_spell_stays(self):
        """G19: the stock effect spells the effect items replace (Vitality 23210, Ephemeral Power's 23271, the
        Drain Life 21170 and Chain Lightning 21179 procs, the two Uses 21180 and 21181) are declared by nobody and sit
        in no slot of any tier here; the stock spells are never edited (the live rows are pinned before the write
        run)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        self.assertFalse(REPLACED_SPELLS & spell_ids)
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertFalse({s for s, _ in _slots(built.row).values()} & REPLACED_SPELLS, f"{key} {tier}")
        if not self.written:
            for entry, slots in STOCK_SLOTS.items():
                self.assertEqual(_slots(self.rows[entry]), slots, entry)
            for entry in STOCK_ENTRIES - set(STOCK_SLOTS):
                self.assertEqual(_slots(self.rows[entry]), {}, entry)
            row = self.rows[18820]  # the stock Use's category 1141 / 15 sec is dropped with the stock slot
            self.assertEqual((int(row["spellcooldown_1"]), int(row["spellcategory_1"]),
                              int(row["spellcategorycooldown_1"])), (90000, 1141, 15000))
            row = self.rows[17074]
            self.assertEqual((int(row["spellcategory_2"]), int(row["spellcategorycooldown_2"])), (1150, 60000))

    def test_the_stock_equips_fold_into_the_budget(self):
        """Salamander Scale Pants (21365), Flameguard Gauntlets (15813) and Seal of the Archmagus (21361) carry a stock
        Equip stat spell that folds into the budget (`absorbed_spell_slots`, the default), so every minted tier has the
        slot cleared (the stock entry, the Normal tier, keeps it in the database and the server clears it at boot), no
        declaration keeps or owns it, and the stock spell (shared with other items) stays untouched."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key, stock in ABSORBED.items():
            self.assertNotIn(stock, spell_ids, key)
            self.assertIsNone(self.decls[key].spells, key)
            self.assertFalse(self.decls[key].keep_spells, key)
            for tier, built in self.built[key].items():
                if tier == "normal":
                    self.assertTrue(set(_slots(built.row).values()) <= {(stock, 1)}, f"{key} {tier}")
                else:
                    self.assertEqual(_slots(built.row), {}, f"{key} {tier}")
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), ABSORBED_SLOTS[key],
                                 f"{key} {tier}")

    def test_the_effect_discount_and_limit_category(self):
        """The six effect items pay 0.7 of their budget on every tier (the weapons their role cell times 0.7) and want a
        shared unique-equipped limit category (the write run mints the six, 1255 to 1260): nobody else does."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECTS))
        for key in EFFECTS:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if key in EFFECT_WEAPONS:  # the role cell times 0.7
                    self.assertAlmostEqual(mult, 0.791 * 0.7, places=3, msg=f"{key} {tier}")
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

    def test_relics_carry_no_spell_and_no_weapon_fields(self):
        """The totem is stats only: no spell slot, no damage, no delay, no armor, on every tier."""
        key = "mc_totem_of_the_living_bomb"
        self.assertIsNone(self.decls[key].spells, key)
        for tier, built in self.built[key].items():
            row = built.row
            self.assertEqual(_slots(row), {}, tier)
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, tier)
            self.assertEqual(int(row["delay"]), 0, tier)
            self.assertEqual(int(row["armor"]), 0, tier)

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells_are_frozen(self):
        """Every cell the list reads is in the lock already (no line is appended by a write run, so the numbers are the
        same before and after it); no physical fallback was needed."""
        self.assertEqual(self.cells.appended, {})
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the donor's or the stock row's, the Heroic
        tier reads more than the Normal one, none is zero, the six alters' stock DPS is pinned (before the write run)
        and the built DPS is pinned."""
        self.assertEqual(WEAPONS, set(BUILT_DPS))
        self.assertEqual(len(WEAPONS), 10)
        for key in WEAPONS:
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
        if not self.written:
            for entry, (delay, low, high) in STOCK_WEAPONS.items():
                row = self.rows[entry]
                self.assertEqual(int(row["delay"]), delay, entry)
                self.assertAlmostEqual(float(row["dmg_min1"]), low, places=2, msg=entry)
                self.assertAlmostEqual(float(row["dmg_max1"]), high, places=2, msg=entry)
                dps = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (delay / 1000)
                key = next(k for k, (_, s, _) in LIST.items() if s == entry)
                self.assertAlmostEqual(dps, STOCK_DPS[key], delta=0.01, msg=key)
        # armor, trinkets, relics and the cloak carry no weapon fields
        for key in set(self.decls) - WEAPONS:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_normal_dps_floor(self):
        """G10 (Q10 A): a Normal weapon tier more than 10% under its stock DPS is lifted toward stock with
        `tier_extra_dps={"normal": f}`, never above the item's own Heroic tier; a weapon within 10% is untouched. No
        weapon here is under the line (Azuresong Mageblade, 8.6% under, is the closest), so none is lifted."""
        declared = {k: dict(d.tier_extra_dps) for k, d in self.decls.items() if d.tier_extra_dps}
        self.assertEqual(declared, {k: {"normal": f} for k, f in TIER_LIFTS.items()})
        for key in STOCK_DPS:
            normal, heroic = self.built[key]["normal"].dps, self.built[key]["heroic"].dps
            stock = STOCK_DPS[key]
            self.assertLessEqual(normal, heroic + 0.01, key)  # never above the item's own Heroic tier
            if key in TIER_LIFTS:
                self.assertAlmostEqual(normal, min(stock, heroic), delta=0.1, msg=key)
            else:
                self.assertGreaterEqual(normal, stock * 0.9 - 0.1, key)  # within 10% of stock or above

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Strength and Expertise on an Agility piece, Spirit on an Intellect piece, Spell
        Power everywhere, Crit on a Strength piece...) are not on any built row: each built row carries exactly the new
        shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, tiers in self.built.items():
            wanted = set(LIST[key][2].split())
            for tier, built in tiers.items():
                self.assertEqual(set(built.stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Str", self.built["mc_aged_core_leather_gloves"][tier].stats, tier)  # Strength goes
            self.assertNotIn("Str", self.built["mc_wristguards_of_stability"][tier].stats, tier)
            self.assertNotIn("Spi", self.built["mc_helm_of_the_lifegiver"][tier].stats, tier)

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (the declaration named the stat, the thin budget dropped it); every item carries Stamina."""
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
        """Hit, Defense, Expertise, MP5, Attack Power and Spell Power are not stats of any materialized armor piece or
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

    # --- look donors ----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay): a
        stock item of the doc's type, never another declaration's donor or stock entry (lists A and C and the hard mode
        file included), one of this stage's 58 bases, nor a crafted set look donor (`lib/crafting_sets_data.py`) or a
        quest-reward alter (`quest_rewards.lock`); and, when the docs are present, nobody the unbuilt Molten Core or
        T1 raid designs name (the two BWL ids on the T2 donor checklist, 19339 and 19342, included). Not a named boss
        drop of Molten Core (map 409): checked live by the author, in the report. The visuals are unverified offline.
        Stats only: the donor's Equip spell is not copied (a new item copies the look columns, not spells)."""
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
        self.assertFalse(set(DONORS.values()) & ALL_BASES)
        self.assertFalse(set(DONORS.values()) & {19339, 19342})
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        quest_lock = (TOOL_ROOT / "source" / "items" / "quest_rewards.lock").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
            self.assertNotRegex(quest_lock, rf"(?m)^{donor} ", donor)
        # (b) the unbuilt designs keep or use these entries: none of the donors' names or ids appears in them
        unbuilt = [DUNGEONS_DIR / name for name in (
            "molten-core-rework.md", "molten-core-lucifron-rework.md", "molten-core-magmadar-rework.md",
            "molten-core-gehennas-rework.md", "molten-core-garr-rework.md", "molten-core-shazzrah-rework.md",
            "molten-core-baron-geddon-rework.md", "molten-core-sulfuron-harbinger-rework.md",
            "molten-core-golemagg-rework.md", "molten-core-majordomo-rework.md", "molten-core-ragnaros-rework.md",
            "molten-core-stock-inventory.md", "raid-loot-t1.md", "raid-sets-t1.md")]
        if all(path.is_file() for path in unbuilt):
            text = "\n".join(path.read_text(encoding="utf-8") for path in unbuilt).lower()
            for key, donor in DONORS.items():
                self.assertNotIn(self.rows[donor]["name"].lower(), text, f"{key}: donor {donor}")
                self.assertNotRegex(text, rf"\b{donor}\b", f"{key}: donor {donor}")


if __name__ == "__main__":
    unittest.main()
