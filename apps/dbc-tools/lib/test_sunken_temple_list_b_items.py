"""
The Sunken Temple list items, part B (gear stage STG-LIST-B: Jammal'an and Ogom, and the Avatar of Hakkar):
source/items/sunken_temple_list_b.py.

Checks:
  - the list: 17 items on the dungeon ladder, keys `sunk_` (the hard mode items are `sunk_hm_`, the quest rewards
    `sunkq_`; this test selects its own keys, never a prefix, because lists A and C and the hard mode file share it),
    one declaration per stock entry (13 `base=` items, 4 new), the fights' counts (Jammal'an and Ogom 7, the Avatar 10),
    declared fight by fight in route order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/sunken-temple-rework.md
    ## Loot names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    SUNKEN_TEMPLE_GEAR_DOCS_DIR to a docs/ checkout, the docs root, to run it from a worktree) the hub's table and the
    loot copy docs/dungeons/dungeon-loot-vanilla.md "### Sunken Temple" are parsed: the two docs agree row for row (51
    rows) and this file's tables equal the rows of its two fights (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - the Normal level of every item: a new item takes its fight's highest stock item level (the Avatar's Rare rows, G30
    A) and the required level the item level - 5; a stock item keeps its stock level and required level (pinned from a
    live read, 2026-12-18, before the write run); Normal is Rare (the stock epic 12462 included, G7 A), Heroic 66 Epic
    up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists (shape 112, Dodge/Parry/Versatility, is INT's rev: until it lands this test
    injects the same row into the catalog it reads, so it passes before and after the rev);
  - the primary-less trinket, no socket anywhere (G24 A), new items Bind on Pickup with a look, the weapons' speed, the
    declared multiplier, the G5 Normal DPS floor;
  - the alter columns on every tier: no random property, no resistance, AllowableClass -1, FlagsExtra 0 and
    AllowableRace -1 (B28: no faction or class bit), Flags as stock (G26);
  - the effects: Blade of the Wretched, Fist of the Damned and Vial of Corrupted Blood name a `scale="budget"` spell of
    sunken_temple_effects.py inside the list effects' slice, pay the 0.7 discount and want a limit category; no other
    item has a spell; the two rebuilt weapon procs replace the stock slots (18088 and 18084, which stay untouched) and
    the Attack Power Equips (9329, 9140) and Undead Slayer (18074) fold into the budget;
  - the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration, not one of this stage's 39 stock
    entries, not a crafted-set look, and (when the docs are present) not named in the Sunken Temple, Molten Core or T1
    raid designs.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding) are pinned only while no lock line holds one of this list's keys; names exclude this list's own
minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunken_temple_list_b_items.py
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
from lib.dsl.items import NULL_PRIMARY_SHAPE, Quality, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

# SUNKEN_TEMPLE_GEAR_DOCS_DIR is the docs root (the tests append `dungeons/` themselves).
DOCS_DIR = Path(os.environ.get("SUNKEN_TEMPLE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DUNGEONS_DIR = DOCS_DIR / "dungeons"

JAMMALAN_OGOM, AVATAR = "Jammal'an and Ogom", "Avatar of Hakkar"
BOSS_COUNT = {JAMMALAN_OGOM: 7, AVATAR: 10}
BOSS_ORDER = [JAMMALAN_OGOM, AVATAR]
# The Normal item level of a new item per fight: the highest stock item level of the fight's list (live item_template
# 2026-12-18; the Avatar's is the six Rare rows', G30 A: the 1% epic is 55), required level the item level - 5. A change
# is one line in source/items/sunken_temple_list_b.py and one here.
BOSS_LEVEL = {JAMMALAN_OGOM: 55, AVATAR: 54}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "sunk_vestments_of_the_atalai_prophet": (JAMMALAN_OGOM, 10806, "Int Crit Vers"),
    "sunk_kilt_of_the_atalai_prophet": (JAMMALAN_OGOM, 10807, "Spi Haste Mastery"),
    "sunk_gloves_of_the_atalai_prophet": (JAMMALAN_OGOM, 10808, "Int CDH"),
    "sunk_blade_of_the_wretched": (JAMMALAN_OGOM, 10803, "Agi Haste Proc"),
    "sunk_fist_of_the_damned": (JAMMALAN_OGOM, 10804, "Str Haste Mastery"),
    "sunk_eater_of_the_dead": (JAMMALAN_OGOM, 10805, "Agi Crit Vers"),
    "sunk_libram_of_the_prophets_sermon": (JAMMALAN_OGOM, None, "Str Crit CDH"),
    "sunk_might_of_hakkar": (AVATAR, 10838, "Int Crit CDH"),
    "sunk_windscale_sarong": (AVATAR, 10842, "Spi Haste Vers"),
    "sunk_featherskin_cape": (AVATAR, 10843, "Int Crit Vers"),
    "sunk_spire_of_hakkar": (AVATAR, 10844, "Spi Vers CDH"),
    "sunk_warriors_embrace": (AVATAR, 10845, "Str Dodge Parry Vers"),
    "sunk_bloodshot_greaves": (AVATAR, 10846, "Agi Crit Vers"),
    "sunk_embrace_of_the_wind_serpent": (AVATAR, 12462, "Int Haste Crit Mastery"),
    "sunk_bloodkeepers_maul": (AVATAR, None, "Str Haste Vers"),
    "sunk_vial_of_corrupted_blood": (AVATAR, None, "Crit Proc"),
    "sunk_totem_of_the_soulflayer": (AVATAR, None, "Int Mastery CDH"),
}
NAMES = {
    "sunk_vestments_of_the_atalai_prophet": "Vestments of the Atal'ai Prophet",
    "sunk_kilt_of_the_atalai_prophet": "Kilt of the Atal'ai Prophet",
    "sunk_gloves_of_the_atalai_prophet": "Gloves of the Atal'ai Prophet",
    "sunk_blade_of_the_wretched": "Blade of the Wretched",
    "sunk_fist_of_the_damned": "Fist of the Damned",
    "sunk_eater_of_the_dead": "Eater of the Dead",
    "sunk_libram_of_the_prophets_sermon": "Libram of the Prophet's Sermon",
    "sunk_might_of_hakkar": "Might of Hakkar",
    "sunk_windscale_sarong": "Windscale Sarong",
    "sunk_featherskin_cape": "Featherskin Cape",
    "sunk_spire_of_hakkar": "Spire of Hakkar",
    "sunk_warriors_embrace": "Warrior's Embrace",
    "sunk_bloodshot_greaves": "Bloodshot Greaves",
    "sunk_embrace_of_the_wind_serpent": "Embrace of the Wind Serpent",
    "sunk_bloodkeepers_maul": "Bloodkeeper's Maul",
    "sunk_vial_of_corrupted_blood": "Vial of Corrupted Blood",
    "sunk_totem_of_the_soulflayer": "Totem of the Soulflayer",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "sunk_vestments_of_the_atalai_prophet": ("Cloth", "Chest"),
    "sunk_kilt_of_the_atalai_prophet": ("Cloth", "Legs"),
    "sunk_gloves_of_the_atalai_prophet": ("Cloth", "Hands"),
    "sunk_blade_of_the_wretched": ("Sword", "One-hand"),
    "sunk_fist_of_the_damned": ("Mace", "One-hand"),
    "sunk_eater_of_the_dead": ("Axe", "One-hand"),
    "sunk_libram_of_the_prophets_sermon": ("Relic", "Relic"),
    "sunk_might_of_hakkar": ("Mace", "One-hand"),
    "sunk_windscale_sarong": ("Leather", "Legs"),
    "sunk_featherskin_cape": ("Cloak", "Back"),
    "sunk_spire_of_hakkar": ("Staff", "Two-hand"),
    "sunk_warriors_embrace": ("Plate", "Chest"),
    "sunk_bloodshot_greaves": ("Mail", "Feet"),
    "sunk_embrace_of_the_wind_serpent": ("Cloth", "Chest"),
    "sunk_bloodkeepers_maul": ("Mace", "Two-hand"),
    "sunk_vial_of_corrupted_blood": ("Trinket", "Trinket"),
    "sunk_totem_of_the_soulflayer": ("Relic", "Relic"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Cloth", "Chest"): {(4, 1, 5), (4, 1, 20)},
    ("Cloth", "Legs"): {(4, 1, 7)},
    ("Cloth", "Hands"): {(4, 1, 10)},
    ("Sword", "One-hand"): {(2, 7, 13)},
    ("Mace", "One-hand"): {(2, 4, 13), (2, 4, 21)},
    ("Axe", "One-hand"): {(2, 0, 13), (2, 0, 21)},
    ("Relic", "Relic"): {(4, 7, 28), (4, 8, 28), (4, 9, 28)},
    ("Leather", "Legs"): {(4, 2, 7)},
    ("Cloak", "Back"): {(4, 1, 16)},
    ("Staff", "Two-hand"): {(2, 10, 17)},
    ("Plate", "Chest"): {(4, 4, 5)},
    ("Mail", "Feet"): {(4, 3, 8)},
    ("Mace", "Two-hand"): {(2, 5, 17)},
    ("Trinket", "Trinket"): {(4, 0, 12)},
}
# The relic subclass of each relic (libram 7 for the paladin, totem 9 for the shaman).
RELIC_SUBCLASS = {"sunk_libram_of_the_prophets_sermon": 7, "sunk_totem_of_the_soulflayer": 9}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Jammal'an and Ogom": JAMMALAN_OGOM, "Avatar of Hakkar": AVATAR}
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

# The 13 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# This stage's 39 stock entries (the three lists' alters): never a look donor (HANDOFF 3.4 (d)). Lists A and C own the
# other 26.
ALL_STOCK_39 = STOCK_ENTRIES | {
    12243, 10797, 12465, 10796, 12466, 10795, 12463, 12464, 10798, 10799, 10800,
    10828, 10829, 10833, 10835, 10836, 10837, 10847, 10783, 10784, 10785, 10786, 10787, 10788, 10801, 10802,
}
# The live stock rows, read 2026-12-18 (HANDOFF 1.3): (item level, required level, quality). All Rare but the 1% epic.
STOCK_ROWS = {10806: (55, 50, 3), 10807: (55, 50, 3), 10808: (55, 50, 3), 10803: (54, 49, 3), 10804: (54, 49, 3),
              10805: (54, 49, 3), 10838: (54, 49, 3), 10842: (54, 49, 3), 10843: (54, 49, 3), 10844: (54, 49, 3),
              10845: (54, 49, 3), 10846: (54, 49, 3), 12462: (55, 50, 4)}
# bonding (live 2026-12-18): Bind on Pickup (1) on all 13.
STOCK_BONDING = {entry: 1 for entry in STOCK_ROWS}
# no stock row is in a set, none has a Flags bit, a FlagsExtra bit, a race or class restriction (B28)
STOCK_ITEMSET = {entry: 0 for entry in STOCK_ROWS}
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    10806: ((5, 7), (6, 12), (32, 12), (7, 14)),   # Intellect 7, Spirit 12, Crit rating 12, Stamina 14
    10807: ((6, 14), (5, 3), (45, 16), (7, 14)),   # Spirit 14, Intellect 3, Spell Power 16, Stamina 14
    10808: ((6, 5), (45, 21), (7, 11)),            # Spirit 5, Spell Power 21, Stamina 11
    10803: (),                                     # no stats, no Stamina
    10804: ((4, 17), (7, 8)),                      # Strength 17, Stamina 8
    10805: ((7, 8),),                              # Stamina 8
    10838: ((4, 17), (7, 8)),                      # Strength 17, Stamina 8
    10842: ((6, 6), (5, 8), (45, 18), (7, 14)),    # Spirit 6, Intellect 8, Spell Power 18, Stamina 14
    10843: ((5, 3), (45, 15), (7, 8)),             # Intellect 3, Spell Power 15, Stamina 8
    10844: ((6, 14), (45, 16), (7, 14)),           # Spirit 14, Spell Power 16, Stamina 14
    10845: ((3, 4), (12, 25), (7, 14)),            # Agility 4, Defense 25, Stamina 14
    10846: ((3, 22), (7, 11)),                     # Agility 22, Stamina 11
    12462: ((6, 7), (5, 10), (45, 20), (7, 16)),   # Spirit 7, Intellect 10, Spell Power 20, Stamina 16
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident); no stock row of the 13 carries block
STOCK_ARMOR = {10806: 79, 10807: 69, 10808: 49, 10803: 0, 10804: 0, 10805: 0, 10838: 0, 10842: 136, 10843: 39,
               10844: 0, 10845: 567, 10846: 222, 12462: 98}
# The stock weapons (delay ms, min, max): Blade 35.71, Fist 35.79, Eater 35.91, Might 35.83, Spire 46.47 DPS.
STOCK_WEAPONS = {10803: (2100, 52.0, 98.0), 10804: (1900, 47.6007, 88.4013), 10805: (2200, 55.0, 103.0),
                 10838: (2400, 60.1944, 111.79), 10844: (3400, 110.599, 205.397)}
# The stock DPS of the five weapons (the G5 floor's reference).
STOCK_DPS = {"sunk_blade_of_the_wretched": 35.71, "sunk_fist_of_the_damned": 35.79, "sunk_eater_of_the_dead": 35.91,
             "sunk_might_of_hakkar": 35.83, "sunk_spire_of_hakkar": 46.47}
# The stock spell slots (live 2026-12-18): entry -> {slot: (spell id, trigger, procs a minute)}. The two rebuilt proc
# slots (slot 1 of the Blade and the Fist) are dropped by the alters (the rebuilt spell takes the slot), the Blade's
# slot 2 Attack Power Equip, the Eater's Undead Slayer and the Greaves' Attack Power Equip fold into the budget; the
# stock spells stay untouched. Vestments and Warrior's Embrace carry an empty slot (spell 0, trigger 1).
STOCK_PROC_SLOTS = {10803: (18088, 2, 1.7), 10804: (18084, 2, 1.1)}
STOCK_EQUIP_SLOTS = {10805: (18074, 1, 0.0), 10846: (9140, 1, 0.0)}
STOCK_BLADE_EQUIP_SLOT_2 = (9329, 1, 0.0)
# The items whose stock Equip folds into the budget with no replacement (`absorbed_spell_slots`).
ABSORBED = {"sunk_eater_of_the_dead": 18074, "sunk_bloodshot_greaves": 9140}

# No socket anywhere in this list (G24 A): the only adds are a relic, a two-hand mace, a trinket and a relic.
SOCKETS: dict[str, tuple] = {}
# Two-handers, trinkets, relics, shields never carry a socket; the alters carry none.
NEVER_SOCKETS = {"sunk_libram_of_the_prophets_sermon", "sunk_bloodkeepers_maul", "sunk_vial_of_corrupted_blood",
                 "sunk_totem_of_the_soulflayer", "sunk_spire_of_hakkar"}
# The primary-less trinket carries secondaries only.
NO_PRIMARY = {"sunk_vial_of_corrupted_blood"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "sunk_libram_of_the_prophets_sermon": 28065, "sunk_bloodkeepers_maul": 1722,
    "sunk_vial_of_corrupted_blood": 37560, "sunk_totem_of_the_soulflayer": 25645,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: none.
CLEARED: dict[str, dict] = {}
# The caster one-hander below level 60 that takes the 60-100 cell on every tier (a non-effect item: no discount).
DECLARED_MULTS = {"sunk_might_of_hakkar": 0.445}
WEAPONS = {"sunk_blade_of_the_wretched", "sunk_fist_of_the_damned", "sunk_eater_of_the_dead", "sunk_might_of_hakkar",
           "sunk_spire_of_hakkar", "sunk_bloodkeepers_maul"}
# The relics read the single slot row and carry no weapon fields.
RELICS = {"sunk_libram_of_the_prophets_sermon", "sunk_totem_of_the_soulflayer"}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system, plus the G5 lift); the stock DPS
# is in STOCK_DPS.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "sunk_blade_of_the_wretched": (35.81, 47.95),   # stock 35.71: +0.3%, no lift; Heroic one-hand cell 47.95
    "sunk_fist_of_the_damned": (35.81, 47.95),      # stock 35.79: within 10%, no lift
    "sunk_eater_of_the_dead": (35.81, 47.95),       # stock 35.91: within 10%, no lift
    "sunk_might_of_hakkar": (35.81, 48.00),         # stock 35.83: within 10%, no lift; Heroic caster mace cell 48.0
    "sunk_spire_of_hakkar": (43.05, 57.14),         # stock 46.47: 7.4% under, inside the 10% band, no lift
    "sunk_bloodkeepers_maul": (45.42, 61.11),       # a new two-hander (no stock row); Heroic two-hand cell 61.11
}
# G5 A: a Normal weapon tier more than 10% under its stock DPS is lifted to stock (tier_extra_dps), never above the
# item's own Heroic tier; the declared lifts (key -> fraction), none when empty.
TIER_LIFTS: dict[str, float] = {}

# Effect items. key -> the item spell's trigger (sunken_temple_effects.py: the item spell of the family, never a payout
# or a helper spell). The list effects' slice of the `sunken_temple_items` reservation is 223100-223139.
EFFECT_KEYS: dict[str, SpellTrigger] = {
    "sunk_blade_of_the_wretched": SpellTrigger.ON_EQUIP,
    "sunk_fist_of_the_damned": SpellTrigger.ON_EQUIP,
    "sunk_vial_of_corrupted_blood": SpellTrigger.ON_EQUIP,
}
# The item spell of each effect (STG-FX-EFFECTS-READY.txt).
EFFECT_SPELLS: dict[str, int] = {
    "sunk_blade_of_the_wretched": 223106, "sunk_fist_of_the_damned": 223108, "sunk_vial_of_corrupted_blood": 223110,
}
EFFECT_SPELL_SLICE = range(223100, 223140)
# The weapons' budget multiplier per tier: the role cell times the 0.7 effect discount (filled from the built plan).
EFFECT_WEAPON_MULTS: dict[str, dict[str, float]] = {
    # the Agility sword and the Strength mace (one-hand physical cells): 0.718 on Normal, the 60-100 cell 0.445 from
    # Heroic up, each times 0.7
    "sunk_blade_of_the_wretched": {"normal": 0.5026, "heroic": 0.3115, "empowered_1": 0.3115, "empowered_2": 0.3115,
                                   "empowered_3": 0.3115},
    "sunk_fist_of_the_damned": {"normal": 0.5026, "heroic": 0.3115, "empowered_1": 0.3115, "empowered_2": 0.3115,
                                "empowered_3": 0.3115},
}

# Shape 112 (G29 A): INT's rev adds it; until then this test injects the same row into the catalog it reads.
GEAR_SHAPES = {112: ("Dodge/Parry/Versatility", (13, 14, 23))}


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
    """{short stat names} of a doc stats cell ("Agility, Crit; keeps its proc" -> {Agi, Crit})."""
    parts = [s.strip() for s in stats_cell.split(";")[0].split(",")]
    return {DOC_STATS[s] for s in parts if s != "extra Stamina"}  # another list's row may say "extra Stamina"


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


def _with_gear_shapes():
    """Wraps `item_variants.load_itemization_tables` so the catalog it returns holds the shapes of GEAR_SHAPES (a copy
    of the three-stat "Even" shape 111's row, dist 4, no rule) when INT's rev is not in the tree yet; returns the
    original to restore. With the rev in the tree the wrapper changes nothing."""
    from lib import item_variants  # noqa: PLC0415

    original = item_variants.load_itemization_tables

    def patched():
        tables, catalog = original()
        for shape_id, (name, stats) in GEAR_SHAPES.items():
            if shape_id not in catalog:
                row = dict(catalog[111])
                row.update(shape_id=shape_id, name=name, stats=list(stats))
                catalog[shape_id] = row
        return tables, catalog

    item_variants.load_itemization_tables = patched
    return original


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
    (`ResolvedTier.spells` stays None: the declaration's 66 spell). Every cell the list reads is in the lock already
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


class SunkenTempleListBItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from lib import item_variants  # noqa: PLC0415

        cls._original_tables = _with_gear_shapes()
        cls.addClassCleanup(setattr, item_variants, "load_itemization_tables", cls._original_tables)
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
        self.assertEqual(len(self.decls), 17)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 13)
        self.assertEqual(len(self.decls) - len(bases), 4)  # four new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("sunk_") and not key.startswith(("sunk_hm_", "sunkq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared fight by fight in route order (Jammal'an and Ogom, the Avatar), in this file's table order
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 17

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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree row for row (all 51 rows), and this
        file's names, boss, call, type, slot and stats equal the rows of its two fights. The docs/ checkout is a nested
        private repo and may be absent (CI): a skip."""
        main = DUNGEONS_DIR / "sunken-temple-rework.md"
        copy = DUNGEONS_DIR / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/sunken-temple-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        hub = {}
        for cells in _table(main, r"^### Loot list", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            hub[item.strip("*")] = (boss, call, kind, slot, stats)
        # the loot copy: the same columns
        tracker = {}
        for cells in _table(copy, r"^### Sunken Temple\s*$", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            tracker[item.strip("*")] = (boss, call, kind, slot, stats)
        self.assertEqual(len(hub), 51)
        self.assertEqual(len(tracker), 51)
        self.assertEqual(set(hub), set(tracker))
        for name in hub:  # the hub and the tracker agree on every row
            self.assertEqual(hub[name][:4], tracker[name][:4], name)
            self.assertEqual(_short(hub[name][4]), _short(tracker[name][4]), name)
        parsed = {name: row for name, row in hub.items() if row[0] in DOC_BOSS}
        self.assertEqual(set(parsed), set(by_name))
        for name, (boss, call, kind, slot, stats) in parsed.items():
            key = by_name[name]
            self.assertEqual(DOC_BOSS[boss], LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(_short(stats), set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. No alter changes its slot (the Spire stays a two-hander 17, Might of Hakkar,
        the Fist and the Blade one-handers 13, Embrace of the Wind Serpent a robe 20); a relic is of its subclass."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
            if key in RELIC_SUBCLASS:
                self.assertEqual(got, (4, RELIC_SUBCLASS[key], 28), key)
        for key, inv in (("sunk_blade_of_the_wretched", 13), ("sunk_fist_of_the_damned", 13),
                         ("sunk_eater_of_the_dead", 13), ("sunk_might_of_hakkar", 13), ("sunk_spire_of_hakkar", 17),
                         ("sunk_bloodkeepers_maul", 17), ("sunk_embrace_of_the_wind_serpent", 20),
                         ("sunk_libram_of_the_prophets_sermon", 28), ("sunk_totem_of_the_soulflayer", 28)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        if not self.written:
            for entry, inv in ((10803, 13), (10804, 13), (10805, 13), (10838, 13), (10844, 17), (12462, 20)):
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
            self.assertEqual(decl.ilvl, BOSS_LEVEL[LIST[key][0]], key)  # the fight's highest stock level
            self.assertIsNone(decl.required_level, key)  # the DSL default, item level - 5
            self.assertEqual(decl.quality, Quality.RARE, key)  # Rare on Normal, never Uncommon or Epic

    def test_stock_levels(self):
        """A stock item keeps its stock level and required level, so no declaration sets a level; 12 of the 13 stock
        rows are Rare (the 1% epic 12462 takes `quality=RARE`, G7 A), all Bind on Pickup, with no suffix, no random
        property, no class or race restriction, no FlagsExtra bit, no set, no limit category and no resistance (pinned
        before the write run only)."""
        self.assertEqual(set(STOCK_ROWS), STOCK_ENTRIES)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            level, required, quality = STOCK_ROWS[decl.base]
            self.assertIsNone(decl.ilvl, key)
            self.assertIsNone(decl.required_level, key)
            # the epic is lowered to Rare on Normal (G7 A); the twelve Rare rows declare no quality
            self.assertEqual(decl.quality, Quality.RARE if decl.base == 12462 else None, key)
            self.assertEqual(decl.overrides, (), key)
            if self.written:
                continue  # the write run rewrote the live rows (cleared columns)
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(int(row["bonding"]), STOCK_BONDING[decl.base], key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["RandomProperty"]), 0, key)  # none of this list's 13 carries a suffix (G31)
            self.assertEqual(int(row["itemset"]), STOCK_ITEMSET[decl.base], key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)
            self.assertEqual(int(row["AllowableRace"]), -1, key)  # B28: no faction bit
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)  # G26: stock flags (none on these 13)
            self.assertEqual(int(row["FlagsExtra"]), 0, key)  # B28: no faction bit
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR[decl.base], key)
            self.assertEqual(int(row["block"]), 0, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its fight's list: Jammal'an and Ogom 55 (the Vestments, Kilt
        and Gloves; the Blade, Fist and Eater are 54) and the Avatar 54 (the six Rare rows; its 1% epic is 55, G30 A);
        required level the item level - 5."""
        own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == JAMMALAN_OGOM and s is not None]
        self.assertEqual(BOSS_LEVEL[JAMMALAN_OGOM], max(own))
        rare = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == AVATAR and s is not None
                and STOCK_ROWS[s][2] == 3]
        self.assertEqual(BOSS_LEVEL[AVATAR], max(rare))
        self.assertEqual(STOCK_ROWS[12462][0], 55)  # the epic the default (G30 A) does not read
        for boss, (level, required) in {JAMMALAN_OGOM: (55, 50), AVATAR: (54, 49)}.items():
            self.assertEqual(_boss_levels(boss), (level, required), boss)

    def test_resolved_levels(self):
        """Each tier row: Normal at the rule's level (item level and required level) and Rare (Epic never on Normal,
        the stock epic included); Heroic 66 and the three empowered steps Epic at required level 60; Bind on Pickup on
        every tier."""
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

    # --- shapes ---------------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog (shape 112 through INT's rev or this test's injection),
        with the id the HANDOFF names."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
        for name, shape_id in (("Crit/Versatility", 32), ("Haste/Mastery", 33), ("Haste/Versatility", 35),
                               ("Crit/CDH", 37), ("Crit/Proc", 39), ("Haste/Proc", 40), ("Crit/Haste/Mastery", 42),
                               ("CDH (Solo)", 72), ("CDH/Versatility", 74), ("Mastery/CDH", 84),
                               ("Dodge/Parry/Versatility", 112)):
            self.assertEqual(by_name[name]["shape_id"], shape_id, name)
        self.assertEqual(by_name["Dodge/Parry/Versatility"]["stats"], [13, 14, 23])  # Dodge, Parry, Versatility
        self.assertEqual(self.decls["sunk_warriors_embrace"].secondary, "Dodge/Parry/Versatility")
        self.assertEqual(self.decls["sunk_vial_of_corrupted_blood"].secondary, "Crit/Proc")

    def test_secondary_counts(self):
        """The list's secondary split, counted from the doc's stats: one secondary on the Gloves of the Atal'ai Prophet,
        three on Warrior's Embrace and Embrace of the Wind Serpent, two on every other item."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[1]), ["sunk_gloves_of_the_atalai_prophet"])
        self.assertEqual(sorted(by_count[3]), ["sunk_embrace_of_the_wind_serpent", "sunk_warriors_embrace"])
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 1, 2: 14, 3: 2})

    def test_primary_less_trinket(self):
        """Only Vial of Corrupted Blood has no primary (the doc names none; a generic trinket): secondaries only,
        share 0."""
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertEqual(decl.secondary, "Crit/Proc", key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)  # jewelry and trinkets: no tank stat
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on Strength or Agility tank gear only (the shape rules check the rest): Warrior's
        Embrace, the Strength plate chest, is this list's one tank piece."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                self.assertEqual(decl.primary, "Strength (Solo)", key)
        self.assertEqual(tank, {"sunk_warriors_embrace"})

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        """No socket anywhere in this list (G24 A: every add is a two-hander, a trinket or a relic, and the alters keep
        their stock shape): no declaration sets sockets or a bonus, and no built tier carries one."""
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, trinkets and relics
        for key, decl in self.decls.items():
            self.assertIsNone(decl.sockets, key)
            self.assertIsNone(decl.socket_bonus, key)
            for tier, built in self.built[key].items():
                colors = tuple(int(built.row[f"socketColor_{n}"]) for n in (1, 2, 3))
                self.assertEqual(colors, (0, 0, 0), f"{key} {tier}")
                self.assertEqual(int(built.row["socketBonus"]), 0, f"{key} {tier}")

    def test_column_edits(self):
        """The list changes no stock entry's class, subclass or slot, flag or set: the only column a declaration sets
        is Bind on Pickup on every new item. The shape replaces the dead lines (no `extra_stamina`)."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(CLEARED.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
            self.assertNotIn("itemset", columns, key)
            self.assertNotIn("Flags", columns, key)
            self.assertNotIn("AllowableClass", columns, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})
        # no unique flag and no set on any built row (the effect items get a limit category, minted at the write run)
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertFalse(int(built.row["Flags"]) & 0x80000, f"{key} {tier}")

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix, no class restriction, and no
        race restriction or FlagsExtra bit (B28: a faction bit would lock the item to one side)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableRace"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row.get("FlagsExtra") or 0), 0, f"{key} {tier}")

    def test_no_ranged_weapon(self):
        """This list has no bow, gun, crossbow, wand or thrown weapon (those are lists A and C's): no item sets an ammo
        type."""
        for key, decl in self.decls.items():
            self.assertNotIn("ammo_type", dict(decl.columns), key)
            self.assertNotEqual(TYPES[key][1], "Ranged", key)

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the caster one-hander (an Intellect primary) takes the 60-100 physical cell on every tier
        mace = self.decls["sunk_might_of_hakkar"]
        self.assertEqual(mace.primary, "Intellect (Solo)")
        for tier, built in self.built["sunk_might_of_hakkar"].items():
            self.assertAlmostEqual(float(built.plan["itemization"]["budget_mult"]), 0.445, places=4, msg=tier)
        # the bucket-step check accepted every other weapon on its live role cell
        for key in WEAPONS - set(DECLARED_MULTS):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_new_effects(self):
        """The three effect items declare `spells=` naming a `scale="budget"` spell of sunken_temple_effects.py, in the
        list effects' slice 223100-223139, the item spell of its family (never a helper), every tier's row carrying
        exactly that one spell on slot 1 (the per-tier copies are made at the write run); nobody else declares a spell,
        keeps one or has one in a spell slot."""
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
            self.assertEqual(spell.scale, "budget", key)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in sunken_temple_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"])), (spell.spell_id, int(trigger)),
                                 f"{key} {tier}")
                self.assertEqual(float(row["spellppmRate_1"]), 0.0, f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({EFFECT_SPELLS[k] for k in EFFECT_KEYS}), 3)  # three different spells
        # all three are Equip auras (no Use in this list)
        self.assertEqual({k for k, t in EFFECT_KEYS.items() if t == SpellTrigger.ON_EQUIP}, set(EFFECT_KEYS))
        # no other tier row of the list has a spell slot (nothing is kept; the Equips are absorbed)
        for key, tiers in self.built.items():
            if key in EFFECT_KEYS:
                continue
            for tier, built in tiers.items():
                if key in ABSORBED and tier == "normal":
                    continue  # the stock entry keeps its Equip in the database (the server clears it)
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")

    def test_the_rebuilt_weapon_procs_replace_the_stock_slots(self):
        """Blade of the Wretched (Corruption 18088, 1.7 procs a minute; its slot 2 Attack Power Equip 9329) and Fist of
        the Damned (Drain Life 18084, 1.1 procs a minute) lose their stock slots and take the rebuilt spell in slot 1
        on every tier, nothing in the others; the stock spells are never edited (the live rows are pinned before the
        write run, and no stock id is a spell this repo declares)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key, entry in (("sunk_blade_of_the_wretched", 10803), ("sunk_fist_of_the_damned", 10804)):
            stock = STOCK_PROC_SLOTS[entry][0]
            self.assertNotIn(stock, spell_ids, key)  # the stock spell is untouched: no declaration here owns it
            self.assertNotEqual(self.decls[key].spells[0].spell_id, stock, key)
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["spellid_1"]), EFFECT_SPELLS[key], f"{key} {tier}")
                for n in range(1, 6):
                    self.assertNotIn(int(built.row[f"spellid_{n}"]), (stock, STOCK_BLADE_EQUIP_SLOT_2[0]),
                                     f"{key} {tier}")
                # the stock slot's procs a minute are gone with it: the rebuilt proc is an Equip aura, a flat chance
                self.assertEqual(float(built.row["spellppmRate_1"]), 0.0, f"{key} {tier}")
                self.assertEqual(int(built.row["spelltrigger_1"]), int(SpellTrigger.ON_EQUIP), f"{key} {tier}")
        self.assertNotIn(STOCK_BLADE_EQUIP_SLOT_2[0], spell_ids)  # the shared Attack Power Equip stays untouched
        if not self.written:
            for entry, (spell, trigger, ppm) in STOCK_PROC_SLOTS.items():
                row = self.rows[entry]
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"])),
                                 (spell, trigger, ppm), entry)
            row = self.rows[10803]
            self.assertEqual((int(row["spellid_2"]), int(row["spelltrigger_2"]), float(row["spellppmRate_2"])),
                             STOCK_BLADE_EQUIP_SLOT_2)
            self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(3, 6)))
            self.assertFalse(any(int(self.rows[10804][f"spellid_{n}"]) for n in range(2, 6)))

    def test_the_stock_equips_fold_into_the_budget(self):
        """Eater of the Dead (Undead Slayer 18074) and Bloodshot Greaves (Attack Power Equip 9140) carry a stock Equip
        spell that folds into the budget (`absorbed_spell_slots`, the default), so every minted tier has the slot
        cleared (the stock entry, the Normal tier, keeps it in the database and the server clears it at boot), no
        declaration keeps or owns it, and the stock spell (shared with other items) stays untouched. No other stock
        row of the 13 has a spell slot but the Vestments' and Warrior's Embrace's empty ones."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key, stock in ABSORBED.items():
            self.assertNotIn(stock, spell_ids, key)
            self.assertIsNone(self.decls[key].spells, key)
            self.assertFalse(self.decls[key].keep_spells, key)
            for tier, built in self.built[key].items():
                if tier == "normal":
                    self.assertTrue(int(built.row["spellid_1"]) in (0, stock), f"{key} {tier}")
                else:
                    for n in range(1, 6):  # a minted tier has the absorbed slot cleared
                        self.assertEqual(int(built.row[f"spellid_{n}"]), 0, f"{key} {tier}")
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 1, f"{key} {tier}")
        if not self.written:
            for entry, slot in STOCK_EQUIP_SLOTS.items():
                row = self.rows[entry]
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"])),
                                 slot, entry)
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), entry)
            for entry in STOCK_ENTRIES - set(STOCK_PROC_SLOTS) - set(STOCK_EQUIP_SLOTS):
                row = self.rows[entry]  # the Vestments' and Warrior's Embrace's slot 1 is empty (spell 0)
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)

    def test_the_effect_discount_and_limit_category(self):
        """The three effect items pay 0.7 of their budget on every tier (the weapons their role cell times 0.7) and want
        a shared unique-equipped limit category (the write run mints it): nobody else does (G26 A: no wearer
        dual-wields two Blades of the Wretched or two Fists of the Damned, of any tiers)."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECT_KEYS))
        for key in EFFECT_KEYS:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if key in EFFECT_WEAPON_MULTS:  # the weapon's role cell times 0.7
                    self.assertAlmostEqual(mult, EFFECT_WEAPON_MULTS[key][tier], places=4, msg=f"{key} {tier}")
                elif key in WEAPONS:
                    self.assertGreater(mult, 0, f"{key} {tier}")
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
        """The libram and the totem are stats only: no spell slot, no damage, no delay, no armor (G-rule: relics carry
        no spell), on every tier."""
        for key in RELICS:
            self.assertIsNone(self.decls[key].spells, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
                self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, f"{key} {tier}")
                self.assertEqual(int(row["delay"]), 0, f"{key} {tier}")
                self.assertEqual(int(row["armor"]), 0, f"{key} {tier}")

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells_are_frozen(self):
        """Every cell the list reads is in the lock already (no line is appended by a write run, so the numbers are the
        same before and after it); no physical fallback was needed."""
        self.assertEqual(self.cells.appended, {})
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the donor's or the stock row's, the Heroic
        tier reads more than the Normal one, none is zero, the five alters' stock DPS is pinned (before the write run)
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
                dps = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (delay / 1000)
                key = next(k for k, (_, s, _) in LIST.items() if s == entry)
                self.assertAlmostEqual(dps, STOCK_DPS[key], delta=0.01, msg=key)
        # armor, trinkets, relics and the cloak carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_normal_dps_floor(self):
        """G5 A (user 2026-12-18): a Normal weapon tier more than 10% under its stock DPS is lifted to stock with
        `tier_extra_dps={"normal": f}`, never above the item's own Heroic tier; a weapon within 10% is untouched."""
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
        """The alters' dead stat lines (Spirit on an Intellect piece, Intellect and spell power on a Spirit piece,
        Strength on Might of Hakkar, Agility and Defense on Warrior's Embrace) are not on any built row: each built row
        carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("sunk_vestments_of_the_atalai_prophet", {"Int", "Crit", "Vers"}),  # Spirit goes
                            ("sunk_kilt_of_the_atalai_prophet", {"Spi", "Haste", "Mastery"}),  # Int and SP go
                            ("sunk_gloves_of_the_atalai_prophet", {"Int", "CDH"}),  # Spirit and SP go
                            ("sunk_blade_of_the_wretched", {"Agi", "Haste", "Proc"}),
                            ("sunk_fist_of_the_damned", {"Str", "Haste", "Mastery"}),
                            ("sunk_eater_of_the_dead", {"Agi", "Crit", "Vers"}),
                            ("sunk_might_of_hakkar", {"Int", "Crit", "CDH"}),  # Strength goes
                            ("sunk_windscale_sarong", {"Spi", "Haste", "Vers"}),  # Int and SP go
                            ("sunk_featherskin_cape", {"Int", "Crit", "Vers"}),  # SP goes
                            ("sunk_spire_of_hakkar", {"Spi", "Vers", "CDH"}),  # SP goes
                            ("sunk_warriors_embrace", {"Str", "Dodge", "Parry", "Vers"}),  # Agility, Defense go
                            ("sunk_bloodshot_greaves", {"Agi", "Crit", "Vers"}),
                            ("sunk_embrace_of_the_wind_serpent", {"Int", "Haste", "Crit", "Mastery"})):  # Spi, SP go
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Spi", self.built["sunk_vestments_of_the_atalai_prophet"][tier].stats, tier)
            self.assertNotIn("Int", self.built["sunk_kilt_of_the_atalai_prophet"][tier].stats, tier)
            self.assertNotIn("Str", self.built["sunk_might_of_hakkar"][tier].stats, tier)
            self.assertNotIn("Agi", self.built["sunk_warriors_embrace"][tier].stats, tier)
            self.assertNotIn("Spi", self.built["sunk_embrace_of_the_wind_serpent"][tier].stats, tier)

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
        """Hit, Defense, MP5, Attack Power and Spell Power are not stats of any materialized armor piece or trinket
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
            if key in DECLARED_MULTS:
                # Might of Hakkar (the 0.445 caster cell): a handful of stat points is rounded per line and the weapon's
                # Spell Power line carries most of the budget; the total (lines plus Spell Power) must still grow tier
                # by tier.
                totals = [sum(tiers[t].stats.values()) + tiers[t].breakdown["weapon_spell_power"] for t in TIERS]
                self.assertEqual(totals, sorted(totals), key)
                continue
            for stat, value in tiers["normal"].stats.items():
                self.assertGreaterEqual(tiers["heroic"].stats[stat], value, f"{key} {stat}")
            for lower, upper in zip(TIERS[1:], TIERS[2:]):
                for stat, value in tiers[lower].stats.items():
                    self.assertGreaterEqual(tiers[upper].stats[stat], value, f"{key} {upper} {stat}")

    # --- look donors ----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay): a
        stock item of the doc's type, never another declaration's donor or stock entry (lists A and C and the hard mode
        file included), one of this stage's 39 stock entries, nor a crafted set look donor
        (`lib/crafting_sets_data.py`) or a quest-reward alter (`quest_rewards.lock`); and, when the docs are present,
        nobody the unbuilt Sunken Temple, Molten Core or T1 raid designs name (the two BWL ids on the T2 donor
        checklist, 19339 and 19342, included). Not a named boss drop of Sunken Temple (map 109) or Molten Core (map
        409): checked live by the author, in the report. The visuals are unverified offline. Stats only: the donor's
        Equip spell is not copied (a new item copies the look columns, not spells)."""
        self.assertEqual(len(DONORS), 4)
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
        self.assertEqual(len(set(DONORS.values())), 4)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & ALL_STOCK_39)
        self.assertFalse(set(DONORS.values()) & {19339, 19342})
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        quest_lock = (TOOL_ROOT / "source" / "items" / "quest_rewards.lock").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
            self.assertNotRegex(quest_lock, rf"(?m)^{donor} ", donor)
        # (b) the unbuilt designs keep or use these entries: none of the donors' names appears in them
        unbuilt = [DUNGEONS_DIR / name for name in (
            "sunken-temple-rework.md", "molten-core-rework.md", "molten-core-lucifron-rework.md",
            "molten-core-magmadar-rework.md", "raid-loot-t1.md", "raid-sets-t1.md")]
        if all(path.is_file() for path in unbuilt):
            text = "\n".join(path.read_text(encoding="utf-8") for path in unbuilt).lower()
            for key, donor in DONORS.items():
                self.assertNotIn(self.rows[donor]["name"].lower(), text, f"{key}: donor {donor}")


if __name__ == "__main__":
    unittest.main()
