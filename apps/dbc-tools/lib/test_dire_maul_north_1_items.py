"""
The Dire Maul North list items, first half (Guard Mol'dar, Stomper Kreeg, Guard Fengus): source/items/
dire_maul_north_1.py. Guard Slip'kik, Captain Kromcrush and King Gordok are dire_maul_north_2.py (another test).

Checks:
  - the list: 24 items on the dungeon ladder, keys `dmaul_`, one declaration per stock entry (20 `base=` items, 4 new),
    the bosses' counts (Guard Mol'dar 9, Stomper Kreeg 6, Guard Fengus 9) and their kill order;
  - the doc's stats: each item's primary and secondaries are exactly the stats the hub list names for it (Stamina is
    everywhere, so it is left out); when the nested docs repo is present (set DIRE_MAUL_GEAR_DOCS_DIR to a docs/
    checkout to run it from a worktree), the hub doc's "The list, by type and slot" and the loot copy docs/dungeons/
    dungeon-loot-vanilla.md "### Dire Maul" are parsed and compared with this file's tables (names, boss, call, type,
    slot, stats): the two docs agree;
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one;
  - the stock rows pinned from a live read (2026-12-07): level, required level, quality, type, stat lines, spell slots,
    weapon damage; every stock spell slot absorbed or replaced; every dead stat gone from every built tier;
  - the levels: a stock item keeps its stock level, a new item takes Stomper Kreeg's highest stock level (QUESTIONS G1
    A: 61 / 56); Normal is Rare (the eleven stock Uncommon rows raised), Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on
    Pickup on every tier, none a set piece;
  - every shape the list names exists (none new: all ids are 104 or below), jewelry carries secondaries only, tank
    secondaries sit on Strength or Agility pieces, the three socket picks (Normal tiers never), the cleared columns,
    the no-ammo ranged weapons;
  - the effects: the three effect items name a spell of dire_maul_effects.py in the right trigger on every tier, pay
    the 0.7 discount and want a shared unique-equipped limit category (and only they do);
  - the weapons: the DPS of each weapon on both tiers against the stock rows;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_north_1_items.py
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

MOLDAR, KREEG, FENGUS = "Moldar", "Kreeg", "Fengus"
BOSS_COUNT = {MOLDAR: 9, KREEG: 6, FENGUS: 9}
# The Normal item level of a new item per boss (QUESTIONS G1 A, ruled by the user 2026-12-07): the
# boss's highest stock item level. Kreeg's list holds Kreeg's Mug 60 / 55 and the moved Cyclone Spaulders 61 / 56.
# Mol'dar and Fengus get no new item. Required level is the item level - 5. G1 B / C would change KREEG here and in
# source/items/dire_maul_north_1.py (one line each).
BOSS_LEVEL = {KREEG: 61}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order), in declaration order.
LIST = {
    "dmaul_bulky_iron_spaulders": (MOLDAR, 18493, "Str Dodge Mastery"),
    "dmaul_gallants_wristguards": (MOLDAR, 18459, "Int Haste Mastery"),
    "dmaul_hedgecutter": (MOLDAR, 18498, "Str Parry"),
    "dmaul_gordok_nose_ring": (MOLDAR, 18464, "Vers Haste"),
    "dmaul_redoubt_cloak": (MOLDAR, 18495, "Str Parry Mastery"),
    "dmaul_barrier_shield": (MOLDAR, 18499, "Str Block Dodge"),
    "dmaul_elemental_plate_girdle": (MOLDAR, 18529, "Str Parry Vers"),
    "dmaul_unyielding_maul": (MOLDAR, 18531, "Agi Dodge Vers"),
    "dmaul_counterattack_lodestone": (MOLDAR, 18537, "Str Parry"),
    "dmaul_kreegs_mug": (KREEG, 18425, "Spi Vers"),
    "dmaul_stout_drinkers_girdle": (KREEG, None, "Str Crit Vers"),
    "dmaul_tavern_brawlers_knuckles": (KREEG, None, "Agi Crit Haste"),
    "dmaul_last_call_bell": (KREEG, None, "Spi Haste"),
    "dmaul_totem_of_the_tapped_keg": (KREEG, None, "Agi Haste Proc"),
    "dmaul_cyclone_spaulders": (KREEG, 18528, "Spi Haste CDH"),
    "dmaul_jagged_bone_fist": (FENGUS, 18462, "Agi Haste Proc"),
    "dmaul_ogre_pocket_knife": (FENGUS, 18463, "Agi Haste"),
    "dmaul_hyena_hide_belt": (FENGUS, 18451, "Agi Crit Haste"),
    "dmaul_unsophisticated_hand_cannon": (FENGUS, 18460, "Str Crit"),
    "dmaul_mud_stained_boots": (FENGUS, 18476, "Agi Vers CDH"),
    "dmaul_shaggy_leggings": (FENGUS, 18477, "Agi Crit Proc"),
    "dmaul_hyena_hide_jerkin": (FENGUS, 18478, "Agi Haste Vers"),
    "dmaul_ogre_toothpick_shooter": (FENGUS, 18482, "Agi Proc"),
    "dmaul_tarnished_elven_ring": (FENGUS, 18500, "Crit Haste"),
}
NAMES = {
    "dmaul_bulky_iron_spaulders": "Bulky Iron Spaulders",
    "dmaul_gallants_wristguards": "Gallant's Wristguards",
    "dmaul_hedgecutter": "Hedgecutter",
    "dmaul_gordok_nose_ring": "Gordok Nose Ring",
    "dmaul_redoubt_cloak": "Redoubt Cloak",
    "dmaul_barrier_shield": "Barrier Shield",
    "dmaul_elemental_plate_girdle": "Elemental Plate Girdle",
    "dmaul_unyielding_maul": "Unyielding Maul",
    "dmaul_counterattack_lodestone": "Counterattack Lodestone",
    "dmaul_kreegs_mug": "Kreeg's Mug",
    "dmaul_stout_drinkers_girdle": "Stout Drinker's Girdle",
    "dmaul_tavern_brawlers_knuckles": "Tavern Brawler's Knuckles",
    "dmaul_last_call_bell": "Last Call Bell",
    "dmaul_totem_of_the_tapped_keg": "Totem of the Tapped Keg",
    "dmaul_cyclone_spaulders": "Cyclone Spaulders",
    "dmaul_jagged_bone_fist": "Jagged Bone Fist",
    "dmaul_ogre_pocket_knife": "Ogre Pocket Knife",
    "dmaul_hyena_hide_belt": "Hyena Hide Belt",
    "dmaul_unsophisticated_hand_cannon": "Unsophisticated Hand Cannon",
    "dmaul_mud_stained_boots": "Mud Stained Boots",
    "dmaul_shaggy_leggings": "Shaggy Leggings",
    "dmaul_hyena_hide_jerkin": "Hyena Hide Jerkin",
    "dmaul_ogre_toothpick_shooter": "Ogre Toothpick Shooter",
    "dmaul_tarnished_elven_ring": "Tarnished Elven Ring",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "dmaul_bulky_iron_spaulders": ("Plate", "Shoulder"),
    "dmaul_gallants_wristguards": ("Plate", "Wrist"),
    "dmaul_hedgecutter": ("Axe", "One-hand"),
    "dmaul_gordok_nose_ring": ("Ring", "Finger"),
    "dmaul_redoubt_cloak": ("Cloak", "Back"),
    "dmaul_barrier_shield": ("Shield", "Off-hand"),
    "dmaul_elemental_plate_girdle": ("Plate", "Waist"),
    "dmaul_unyielding_maul": ("Mace", "Two-hand"),
    "dmaul_counterattack_lodestone": ("Trinket", "Trinket"),
    "dmaul_kreegs_mug": ("Held in off-hand", "Off-hand"),
    "dmaul_stout_drinkers_girdle": ("Plate", "Waist"),
    "dmaul_tavern_brawlers_knuckles": ("Fist weapon", "One-hand"),
    "dmaul_last_call_bell": ("Trinket", "Trinket"),
    "dmaul_totem_of_the_tapped_keg": ("Relic", "Relic"),
    "dmaul_cyclone_spaulders": ("Leather", "Shoulder"),
    "dmaul_jagged_bone_fist": ("Fist weapon", "One-hand"),
    "dmaul_ogre_pocket_knife": ("Sword", "One-hand"),
    "dmaul_hyena_hide_belt": ("Leather", "Waist"),
    "dmaul_unsophisticated_hand_cannon": ("Gun", "Ranged"),
    "dmaul_mud_stained_boots": ("Leather", "Feet"),
    "dmaul_shaggy_leggings": ("Leather", "Legs"),
    "dmaul_hyena_hide_jerkin": ("Leather", "Chest"),
    "dmaul_ogre_toothpick_shooter": ("Bow", "Ranged"),
    "dmaul_tarnished_elven_ring": ("Ring", "Finger"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Plate", "Shoulder"): {(4, 4, 3)}, ("Plate", "Wrist"): {(4, 4, 9)}, ("Plate", "Waist"): {(4, 4, 6)},
    ("Leather", "Shoulder"): {(4, 2, 3)}, ("Leather", "Waist"): {(4, 2, 6)}, ("Leather", "Feet"): {(4, 2, 8)},
    ("Leather", "Legs"): {(4, 2, 7)}, ("Leather", "Chest"): {(4, 2, 5), (4, 2, 20)},
    ("Ring", "Finger"): {(4, 0, 11)}, ("Cloak", "Back"): {(4, 1, 16)}, ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Shield", "Off-hand"): {(4, 6, 14)}, ("Held in off-hand", "Off-hand"): {(4, 0, 23)},
    ("Relic", "Relic"): {(4, 9, 28)},
    ("Axe", "One-hand"): {(2, 0, 13)}, ("Sword", "One-hand"): {(2, 7, 13)}, ("Fist weapon", "One-hand"): {(2, 13, 13)},
    ("Mace", "Two-hand"): {(2, 5, 17)}, ("Gun", "Ranged"): {(2, 3, 26)}, ("Bow", "Ranged"): {(2, 2, 15)},
}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the hub adds "(North)").
DOC_BOSS = {"Guard Mol'dar": MOLDAR, "Stomper Kreeg": KREEG, "Guard Fengus": FENGUS}
STAT_NAMES = {"Str": "Strength", "Agi": "Agility", "Int": "Intellect", "Spi": "Spirit", "Crit": "Crit",
              "Haste": "Haste", "Mastery": "Mastery", "Vers": "Versatility", "CDH": "CDH", "Proc": "Proc",
              "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
DOC_STATS = {"Strength": "Str", "Agility": "Agi", "Intellect": "Int", "Spirit": "Spi", "Crit": "Crit", "Haste": "Haste",
             "Mastery": "Mastery", "Versatility": "Vers", "Cooldown Haste": "CDH", "Proc Chance": "Proc",
             "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
PRIMARIES = {"Strength", "Agility", "Intellect", "Spirit"}
# item_template stat_type -> short name (the materialized rows).
STAT_TYPES = {3: "Agi", 4: "Str", 5: "Int", 6: "Spi", 7: "Sta", 12: "Def", 13: "Dodge", 14: "Parry", 15: "Block",
              22: "Mastery", 23: "Vers", 24: "CDH", 31: "Hit", 32: "Crit", 33: "Proc", 36: "Haste", 38: "AP",
              43: "MP5", 45: "SP"}

# The 24 stock entries of this list (20 alters) and the 11 that are Uncommon today (Rare on Normal, hub ruling 115).
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
UNCOMMON = {
    "dmaul_gallants_wristguards", "dmaul_gordok_nose_ring", "dmaul_kreegs_mug", "dmaul_jagged_bone_fist",
    "dmaul_ogre_pocket_knife", "dmaul_hyena_hide_belt", "dmaul_unsophisticated_hand_cannon", "dmaul_mud_stained_boots",
    "dmaul_shaggy_leggings", "dmaul_hyena_hide_jerkin", "dmaul_ogre_toothpick_shooter",
}

# The live stock rows, read 2026-12-07 (SELECT): entry -> (ItemLevel, RequiredLevel, Quality, bonding, RandomProperty,
# stat lines (type, value), stock spell slots (spell id, trigger)). The write run rewrites the live rows, so these are
# checked only before it.
STOCK_ROWS = {
    18493: (60, 55, 3, 1, 0, ((4, 17), (6, 5), (12, 10), (7, 11)), ()),
    18459: (60, 55, 2, 1, 0, ((5, 14),), ((9316, 1),)),
    18498: (60, 55, 3, 1, 0, ((4, 15), (7, 8)), ()),
    18464: (60, 55, 2, 1, 0, ((7, 9), (4, 5)), ()),
    18495: (63, 58, 3, 1, 0, ((12, 26), (7, 9)), ()),
    18499: (62, 57, 3, 1, 0, ((15, 11), (7, 9)), ((22912, 1),)),
    18529: (61, 56, 3, 1, 3499, ((4, 33), (7, 11)), ()),
    18531: (62, 57, 3, 1, 0, ((12, 40), (7, 15)), ()),
    18537: (63, 58, 3, 1, 0, (), ((13665, 1), (9332, 1))),
    18425: (60, 55, 2, 1, 0, ((7, 12), (6, 15), (5, -10)), ()),
    18528: (61, 56, 3, 1, 0, ((5, 11), (6, 9), (45, 15), (7, 11)), ()),
    18462: (60, 55, 2, 1, 0, ((4, 8), (7, 7)), ()),
    18463: (60, 55, 2, 1, 0, ((7, 7),), ((9329, 1),)),
    18451: (60, 55, 2, 1, 0, ((7, 13),), ((9335, 1),)),
    18460: (60, 55, 2, 1, 0, ((4, 8),), ()),
    18476: (60, 55, 2, 1, 0, ((4, 10), (7, 15)), ()),
    18477: (60, 55, 2, 1, 0, ((5, 19),), ((21629, 1),)),
    18478: (60, 55, 2, 1, 0, ((3, 20), (7, 13)), ()),
    18482: (60, 55, 2, 1, 0, ((3, 6), (7, 5)), ()),
    18500: (61, 56, 3, 1, 0, ((3, 15), (31, 10), (7, 9)), ()),
}
# The stock spell slots as the `absorbed_spell_slots` bit mask (bit n - 1 for slot n), from the live rows: the stock
# entry keeps the slots in the database (the server clears them in memory at boot); a minted tier clears them.
STOCK_SLOT_MASK = {18451: 1, 18459: 1, 18463: 1, 18477: 1, 18499: 2, 18537: 3}
# The stock weapons' damage per second from the live rows ((min + max) / 2 over the speed): the alters' DPS is the new
# budget's, the speed stays the stock one.
STOCK_DPS = {18498: 39.47, 18531: 45.71, 18462: 35.83, 18463: 35.83, 18460: 36.2, 18482: 36.36}
# Stat types an alter drops from its stock row (per entry): none of them is on any built tier.
DROPPED = {
    18493: {6, 12}, 18495: {12}, 18531: {12}, 18464: {4}, 18425: {5}, 18528: {5, 45}, 18462: {4}, 18476: {4},
    18477: {5}, 18500: {31}, 18459: set(),
}

# One socketed piece per boss (the doc names none: designer question): red on damage and healing gear, blue on tank
# gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge) by the first secondary.
SOCKETS = {
    "dmaul_bulky_iron_spaulders": (B,),    # Mol'dar, plate tank shoulder
    "dmaul_cyclone_spaulders": (R,),       # Kreeg, leather Spirit shoulder
    "dmaul_hyena_hide_belt": (R,),         # Fengus, leather Agility belt
}
BONUS = {"dmaul_bulky_iron_spaulders": 2871, "dmaul_cyclone_spaulders": 3267, "dmaul_hyena_hide_belt": 2874}
TANK_SOCKETS = {"dmaul_bulky_iron_spaulders"}
TRINKETS = {"dmaul_counterattack_lodestone", "dmaul_last_call_bell"}
JEWELRY = {"dmaul_gordok_nose_ring", "dmaul_tarnished_elven_ring"}
NO_PRIMARY = JEWELRY
# Dodge, Parry or Block on a piece: only Strength or Agility pieces (the shape rules check it; the shield, cloak, belt
# and two-hand mace are the tank pieces of Guard Mol'dar's list).
TANK_KEYS = {
    "dmaul_bulky_iron_spaulders", "dmaul_hedgecutter", "dmaul_redoubt_cloak", "dmaul_barrier_shield",
    "dmaul_elemental_plate_girdle", "dmaul_unyielding_maul", "dmaul_counterattack_lodestone",
}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "dmaul_stout_drinkers_girdle": 11703,         # Stonewall Girdle, plate waist
    "dmaul_tavern_brawlers_knuckles": 22317,      # Lefty's Brass Knuckle, fist weapon
    "dmaul_last_call_bell": 37835,                # Je'Tze's Bell, trinket
    "dmaul_totem_of_the_tapped_keg": 31031,       # Stormfury Totem, totem
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item.
CLEARED = {
    "dmaul_elemental_plate_girdle": {"RandomProperty": 0},
    "dmaul_unsophisticated_hand_cannon": {"ammo_type": 0},
    "dmaul_ogre_toothpick_shooter": {"ammo_type": 0},
}

# Effect items. key -> the item spell's trigger (0 Use, 1 Equip) and the spell id the declaration names
# (dire_maul_effects.py: the item spell of each family, never a helper).
EFFECT_KEYS = {
    "dmaul_counterattack_lodestone": SpellTrigger.ON_EQUIP,
    "dmaul_kreegs_mug": SpellTrigger.USE,
    "dmaul_last_call_bell": SpellTrigger.USE,
}
EFFECT_SPELLS = {
    "dmaul_counterattack_lodestone": 217048, "dmaul_kreegs_mug": 217046, "dmaul_last_call_bell": 217047,
}
# The Lodestone and the Mug are `scale="budget"` (a potency strike, a potency heal and a mana amount grow with item
# level); the Bell is percents and charges only (G9 A), one spell on every tier.
EFFECT_SCALE: dict[str, str | None] = {
    "dmaul_counterattack_lodestone": "budget", "dmaul_kreegs_mug": "budget", "dmaul_last_call_bell": None,
}
# The Uses carry their cooldown on the spell itself (the item columns keep -1): the Mug 2 min, the Bell 90 sec.
USE_COOLDOWN_MS = {"dmaul_kreegs_mug": 120000, "dmaul_last_call_bell": 90000}
EFFECT_SPELL_SLICE = range(217040, 217070)  # FX-1's slice of the dire_maul_items reservation

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# A socketed item pays the socket out of the Heroic budget: Cyclone Spaulders' Spirit reads 20 on Normal (61) and 19 on
# Heroic (66, one socket), every other stat of every item rising. Reported as a designer question (LIST-N1 report);
# the tier check skips this one stat on the Normal-to-Heroic step only.
SOCKET_PRIMARY_DIPS = {("dmaul_cyclone_spaulders", "Spi")}

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "dmaul_hedgecutter": (39.46, 48.0),
    "dmaul_unyielding_maul": (53.03, 60.89),
    "dmaul_tavern_brawlers_knuckles": (40.0, 47.95),
    "dmaul_jagged_bone_fist": (39.46, 47.95),
    "dmaul_ogre_pocket_knife": (39.46, 47.95),
    "dmaul_unsophisticated_hand_cannon": (46.19, 57.14),
    "dmaul_ogre_toothpick_shooter": (46.19, 57.14),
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
        shape = shape.split(",")[0]  # "Proc/Crit/Mastery, Proc lead" names the stats before the comma
        for part in shape.replace(" (Solo)", "").replace(" (Any)", "").split("/"):
            names.add(part.strip())
    return names


def _short(stats_cell: str) -> set[str]:
    """{short stat names} of a doc stats cell ("Agility, Crit; gains a bleed proc" -> {Agi, Crit})."""
    return {DOC_STATS[s.strip()] for s in stats_cell.split(";")[0].split(",")}


def _table(path: Path, start_re: str, width: int) -> list[list[str]]:
    """The rows (cell lists) of the markdown table that follows the line matching `start_re`, up to the first line that
    is not a table row once the table has started."""
    lines = path.read_text(encoding="utf-8").splitlines()
    start = next(i for i, line in enumerate(lines) if re.match(start_re, line))
    rows, started = [], False
    for line in lines[start + 1:]:
        if not line.startswith("|"):
            if started:
                break
            continue
        started = True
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


class DireMaulNorth1ItemsTest(unittest.TestCase):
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
        self.assertEqual(len(self.decls), 24)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 20)
        self.assertEqual(len(self.decls) - len(bases), 4)  # 4 new items, all Stomper Kreeg's
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("dmaul_") and not key.startswith("dmaul_hm_"), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        self.assertEqual({LIST[k][0] for k in DONORS}, {KREEG})
        # the list is declared boss by boss in kill order
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], [MOLDAR, KREEG, FENGUS])

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 24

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
        """The hub doc's list by type and slot and the dungeon-loot copy, parsed: names, boss, call, type, slot and
        stats equal this file's tables, and the two docs agree on every row of these three bosses. The docs/ checkout
        is a nested private repo and may be absent (CI): a skip."""
        main = DOCS_DIR / "dungeons" / "dire-maul-rework.md"
        copy = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/dire-maul-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Type | Slot | Stats | Item | Call | Boss (the new items are bold; the boss ends in "(North)")
        parsed = {}
        for cells in _table(main, r"^### The list, by type and slot", 6):
            kind, slot, stats, item, call, boss = cells[:6]
            boss = re.sub(r"\s*\(\w+\)$", "", boss)
            if boss in DOC_BOSS:
                parsed[item.strip("*")] = (DOC_BOSS[boss], call, kind, slot, _short(stats), item.startswith("**"))
        # the tracker: Boss | Item | Call | Type | Slot | Stats
        copied = {}
        for cells in _table(copy, r"^### Dire Maul\s*$", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            if boss in DOC_BOSS:
                copied[item.strip("*")] = (DOC_BOSS[boss], call, kind, slot, _short(stats), item.startswith("**"))
        self.assertEqual(set(parsed), set(by_name))
        self.assertEqual(parsed, copied)  # the two docs agree on every row
        for name, (boss, call, kind, slot, stats, bold) in parsed.items():
            key = by_name[name]
            self.assertEqual(boss, LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual(bold, LIST[key][1] is None, key)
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

    def test_stock_rows_pinned(self):
        """The live stock rows (read 2026-12-07): level, required level, quality, Bind on Pickup, random property, stat
        lines and stock spell slots; no set, limit category, class restriction or resistance. The write run rewrites
        them, so the pins hold before it only."""
        self.assertEqual(set(STOCK_ROWS), STOCK_ENTRIES)
        self.assertEqual({e for e, row in STOCK_ROWS.items() if row[2] == 2}, {LIST[k][1] for k in UNCOMMON})
        if self.written:
            self.skipTest("the write run already rewrote the stock rows")
        for entry, (ilvl, required, quality, bonding, random_property, stats, spells) in STOCK_ROWS.items():
            row = self.rows[entry]
            head = (int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"]), int(row["bonding"]),
                    int(row["RandomProperty"]))
            self.assertEqual(head, (ilvl, required, quality, bonding, random_property), entry)
            got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                        if int(row[f"stat_value{n}"]))
            self.assertEqual(got, stats, entry)
            slots = tuple((int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"])) for n in range(1, 6)
                          if int(row[f"spellid_{n}"]))
            self.assertEqual(slots, spells, entry)
            self.assertEqual(int(row["RandomSuffix"]), 0, entry)
            self.assertEqual(int(row["itemset"]), 0, entry)
            self.assertEqual(int(row["ItemLimitCategory"]), 0, entry)
            self.assertEqual(int(row["AllowableClass"]), -1, entry)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{entry} {column}")

    def test_quality(self):
        """The eleven stock Uncommon rows declare Rare (the Normal tier of an item that was green); the others declare
        no quality; nothing declares a level on a stock item; Heroic and up are Epic regardless."""
        for key, decl in self.decls.items():
            if key in UNCOMMON:
                self.assertEqual(decl.quality, Quality.RARE, key)
            else:
                self.assertIsNone(decl.quality, key)
            if decl.base is not None:
                self.assertIsNone(decl.ilvl, key)
                self.assertIsNone(decl.required_level, key)
        self.assertEqual(len(UNCOMMON), 11)

    def test_new_items(self):
        for key, decl in self.decls.items():
            if decl.base is not None:
                continue
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # a new boss item binds on pickup
            self.assertIsNotNone(decl.like, key)
            self.assertEqual(decl.name, NAMES[key], key)
            self.assertEqual(decl.ilvl, BOSS_LEVEL[LIST[key][0]], key)  # the boss's highest stock level (G1 A)
            self.assertIsNone(decl.required_level, key)  # defaults to the item level - 5
            self.assertIsNone(decl.quality, key)

    def test_boss_levels(self):
        """Kreeg's level is the highest stock item level of his own list (G1 A): the moved Cyclone Spaulders 61, over
        Kreeg's Mug 60; Mol'dar and Fengus get no new item."""
        own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == KREEG and s is not None]
        self.assertEqual(sorted(own), [60, 61])
        self.assertEqual(BOSS_LEVEL[KREEG], max(own))
        self.assertEqual({b for b, s, _ in LIST.values() if s is None}, set(BOSS_LEVEL))
        for boss in (MOLDAR, FENGUS):
            self.assertFalse([k for k, (b, s, _) in LIST.items() if b == boss and s is None], boss)

    def test_resolved_levels(self):
        """Each tier row: Normal at the rule's level (item level and required level), Rare (Epic for none here); Heroic
        66 and the three empowered steps Epic at required level 60; Bind on Pickup on every tier; no set piece."""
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
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")  # none of the 24 is a set piece
                self.assertEqual(int(built.row["RandomProperty"]), 0, f"{key} {tier}")
            self.assertTrue(int(self.built[key]["heroic"].row["Flags"]) & 0x8, key)  # the stock Heroic flag
            self.assertFalse(int(normal.row["Flags"]) & 0x8, key)

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists today and is one of the 104 live shapes: this list needs no new shape."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"]: shape_id for shape_id, shape in catalog.items()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
                    self.assertLessEqual(known[name], 104, f"{key}: {name} is a shape above the Stockade's 104")
        # no item takes a three-secondary shape (every doc line here has one or two secondaries)
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            self.assertLessEqual(len(secondaries), 2, key)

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
        # the stock Strength of the Nose Ring and the stock Agility and Hit of the Elven Ring are on no built tier
        for key in JEWELRY:
            for tier, built in self.built[key].items():
                self.assertEqual(set(built.stats) & {"Str", "Agi", "Int", "Spi", "Hit"}, set(), f"{key} {tier}")

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on Mol'dar's tank pieces only (a Strength primary, or Agility for the two-hand
        mace and its Dodge); the alters the doc names: the Maul's Defense becomes Agility, the Jagged Bone Fist's
        Strength becomes Agility, the Mud Stained Boots' Strength becomes Agility."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                self.assertIn(decl.primary, ("Strength (Solo)", "Agility (Solo)"), key)
        self.assertEqual(tank, TANK_KEYS)
        self.assertEqual(self.decls["dmaul_unyielding_maul"].primary, "Agility (Solo)")
        self.assertEqual(self.decls["dmaul_jagged_bone_fist"].primary, "Agility (Solo)")
        self.assertEqual(self.decls["dmaul_mud_stained_boots"].primary, "Agility (Solo)")
        self.assertEqual(self.decls["dmaul_unsophisticated_hand_cannon"].primary, "Strength (Solo)")  # "stays Strength"
        self.assertEqual(self.decls["dmaul_gallants_wristguards"].primary, "Intellect (Solo)")  # Plate Intellect
        self.assertEqual(self.decls["dmaul_kreegs_mug"].primary, "Spirit (Solo)")

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in TRINKETS | JEWELRY | {"dmaul_totem_of_the_tapped_keg", "dmaul_kreegs_mug", "dmaul_barrier_shield",
                                          "dmaul_unyielding_maul", "dmaul_stout_drinkers_girdle"}:
            self.assertIsNone(self.decls[key].sockets, key)  # trinkets, jewelry, relic, held, shield, two-hander never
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
        """The list changes no stock entry's class, subclass or slot; the only columns a declaration sets are the
        cleared ones (the Elemental Plate Girdle's random property, a ranged weapon's ammo) and, on a new item, Bind on
        Pickup. No multiplier, extra Stamina or armor is declared."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            if decl.base is not None:
                self.assertEqual(columns, CLEARED.get(key, {}), key)
            else:
                self.assertEqual(columns, {"bonding": 1, **CLEARED.get(key, {})}, key)
            self.assertIsNone(decl.budget_mult, key)
            self.assertIsNone(decl.extra_dps, key)
            self.assertEqual((decl.extra_stamina, decl.extra_armor, decl.extra_block), (0.0, 0.0, 0.0), key)
            self.assertIsNone(decl.unique_equip, key)  # no set ring in this half

    def test_ranged_weapons(self):
        """The bow and the gun need no ammo (hunter rework Q3) on every tier; the ranged slot holds exactly them."""
        ranged = {k for k, t in TYPES.items() if t[1] == "Ranged"}
        self.assertEqual(ranged, {"dmaul_unsophisticated_hand_cannon", "dmaul_ogre_toothpick_shooter"})
        for key in ranged:
            self.assertEqual(dict(self.decls[key].columns)["ammo_type"], 0, key)
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_new_effects(self):
        """Three effect items declare `spells=` naming a spell of dire_maul_effects.py in the right trigger, in FX-1's
        slice 217040-217069, the Uses carrying their cooldown on the spell, every tier's row carrying exactly that one
        spell on slot 1."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
        self.assertEqual(set(EFFECT_SPELLS), set(EFFECT_KEYS))
        ids = set()
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, EFFECT_SPELLS[key], key)
            self.assertEqual(spell.cooldown, -1, key)  # the spell's own cooldown
            self.assertEqual(int(spell_by_id[spell.spell_id]["cooldown_ms"]), USE_COOLDOWN_MS.get(key, 0), key)
            self.assertEqual(spell.scale, EFFECT_SCALE[key], key)
            # only a scaled spell carries the declared Spell its copies are built from
            self.assertEqual(spell.spell is not None, EFFECT_SCALE[key] is not None, key)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in dire_maul_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            if spell.spell is not None:
                self.assertEqual(spell.spell.id, spell.spell_id, key)
            ids.add(spell.spell_id)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
                # the stock Mug's 10 min cooldown (and 1 sec category cooldown) on its empty slot is overwritten
                self.assertEqual((int(row["spellcategory_1"]), int(row["spellcategorycooldown_1"])), (0, -1),
                                 f"{key} {tier}")
        self.assertEqual(len(ids), 3)  # three different spells
        for key, decl in self.decls.items():  # no other declaration of this list writes its own spells
            if key not in EFFECT_KEYS:
                self.assertIsNone(decl.spells, key)
                self.assertFalse(decl.keep_spells, key)  # no kept stock effect on this half

    def test_every_stock_spell_slot_is_absorbed_or_replaced(self):
        """A stock row's flat Equip slots (Ogre Pocket Knife, Hyena Hide Belt, Gallant's Wristguards, Shaggy Leggings,
        Barrier Shield) fold into the budget (`absorbed_spell_slots` carries their bits; the stock entry keeps the
        slots in the database and the server clears them at boot, every minted tier has none); the Lodestone's two
        stock slots are replaced by its one new effect on every tier. Nothing here keeps a stock spell."""
        self.assertEqual({e for e, (*_, spells) in STOCK_ROWS.items() if spells}, set(STOCK_SLOT_MASK))
        for key, decl in self.decls.items():
            for tier, built in self.built[key].items():
                filled = [n for n in range(1, 6) if int(built.row[f"spellid_{n}"])]
                absorbed = int(built.plan["itemization"]["absorbed_spell_slots"])
                if key in EFFECT_KEYS:
                    self.assertEqual(filled, [1], f"{key} {tier}")
                    self.assertEqual(absorbed, 0, f"{key} {tier}")
                else:
                    self.assertEqual(absorbed, STOCK_SLOT_MASK.get(decl.base, 0), f"{key} {tier}")
                    if tier != "normal" or decl.base is None:
                        self.assertEqual(filled, [], f"{key} {tier}")

    def test_the_effect_discount_and_limit_categories(self):
        """Each effect item pays 0.7 of its budget on every tier (the trinkets 0.7 flat, the held Mug the role cell
        times 0.7), and exactly these three want a shared unique-equipped limit category (the write run mints them):
        nobody passes `unique_equip`."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        effects = set(EFFECT_KEYS)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, effects)
        for key in effects:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if key in TRINKETS:
                    self.assertEqual(mult, 0.7, f"{key} {tier}")
                else:
                    self.assertLess(mult, 1.0, f"{key} {tier}")
        for key, decl in self.decls.items():
            self.assertNotIn("ItemLimitCategory", dict(decl.columns), key)
        lock = TOOL_ROOT / "source" / "items" / "item_limit_ids.lock"
        if lock.is_file() and not self.written:
            self.assertNotRegex(lock.read_text(encoding="utf-8"), r"\bdmaul_")

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells_are_frozen(self):
        """The weapon cells the list reads: every one is a 60-100 cell. A cell not frozen yet is appended by the write
        run (the report lists them); no fallback to a plain default is taken."""
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps_against_stock(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock's on the stock weapons, the
        Heroic tier reads more than the Normal one, none is zero, and the built DPS is pinned."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(weapons, {"dmaul_hedgecutter", "dmaul_unyielding_maul", "dmaul_tavern_brawlers_knuckles",
                                   "dmaul_jagged_bone_fist", "dmaul_ogre_pocket_knife",
                                   "dmaul_unsophisticated_hand_cannon", "dmaul_ogre_toothpick_shooter"})
        for key in weapons:
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            if decl.base is not None:
                self.assertEqual(int(normal.row["delay"]), int(self.rows[decl.base]["delay"]), key)
                if not self.written:
                    row = self.rows[decl.base]
                    stock = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (int(row["delay"]) / 1000)
                    self.assertAlmostEqual(stock, STOCK_DPS[decl.base], delta=0.1, msg=key)
            if key in BUILT_DPS:
                self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
                self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        if BUILT_DPS:
            self.assertEqual(set(BUILT_DPS), weapons)
        # armor, jewelry and the held Mug carry no weapon damage
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Spirit and Defense on the spaulders, Defense on the cloak and the maul, the Nose
        Ring's Strength, the Mug's Intellect, Cyclone's Intellect and spell power, Hit on the ring, Strength on the
        boots and the fist, Intellect on the leggings) are on no built row: each built row carries exactly the new
        shape's stats plus Stamina, and no tier has a negative line."""
        for entry, dropped in DROPPED.items():
            key = next(k for k, (_, s, _) in LIST.items() if s == entry)
            for tier, built in self.built[key].items():
                names = {STAT_TYPES[t] for t in dropped}
                self.assertFalse(names & set(built.stats), f"{key} {tier}")
                for n in range(1, 11):
                    self.assertGreaterEqual(int(built.row[f"stat_value{n}"]), 0, f"{key} {tier} negative stat")
        # the stock lines these entries held are in the pinned rows (the drops are real)
        for entry, dropped in DROPPED.items():
            held = {t for t, _ in STOCK_ROWS[entry][5]}
            self.assertTrue(dropped <= held, entry)

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it), and nothing else
        but Stamina is there; every item carries Stamina."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            wanted = set()
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    wanted |= {STAT_TYPES[s] for s in by_name[name]["stats"]}
            for tier, built in self.built[key].items():
                self.assertEqual(sorted(wanted - set(built.stats)), [],
                                 f"{key} {tier}: a shape stat rounds to 0 ({built.stats})")
                self.assertEqual(set(built.stats), wanted, f"{key} {tier}")
                stamina = [int(built.row[f"stat_value{n}"]) for n in range(1, 11)
                           if int(built.row[f"stat_type{n}"]) == 7]
                self.assertTrue(stamina and stamina[0] > 0, f"{key} {tier}: no Stamina line")

    def test_no_dead_stats(self):
        """Hit, Defense, MP5, Attack Power and Spell Power are not stats of any materialized armor piece, jewelry or
        weapon (a caster weapon's off-budget Spell Power line aside)."""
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
                if (key, stat) in SOCKET_PRIMARY_DIPS:
                    self.assertGreaterEqual(tiers["heroic"].stats[stat], value - 1, f"{key} {stat}")
                    continue
                self.assertGreaterEqual(tiers["heroic"].stats[stat], value, f"{key} {stat}")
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
        self.assertEqual(len(set(DONORS.values())), 4)
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & STOCK_ENTRIES)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)


if __name__ == "__main__":
    unittest.main()
