"""
The Maraudon list items, part B (gear stage MARG-LIST-B: Celebras the Cursed, Rotgrip and Landslide):
source/items/maraudon_list_b.py.

Checks:
  - the list: 14 items on the dungeon ladder, keys `mara_` (the hard mode items are `mara_hm_`, the quest rewards
    `maraq_`; this test selects its own keys, never a prefix, because lists A and C share it), one declaration per stock
    entry (10 `base=` items, 4 new), the bosses' counts (Celebras 5, Rotgrip 4, Landslide 5), declared boss by boss in
    route order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/maraudon-rework.md ## Loot
    names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    MARAUDON_GEAR_DOCS_DIR to a docs/ checkout, the docs root, to run it from a worktree) the hub's table and the loot
    copy docs/dungeons/dungeon-loot-vanilla.md "### Maraudon" are parsed: the two docs agree row for row (44 rows) and
    this file's tables equal the rows of its three bosses (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5; a stock item keeps its stock level and required level (pinned from a live read, 2026-12-16, before
    the write run); Normal is Rare, Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists (no new shape is needed here);
  - the primary-less trinket, the socket picks, new items Bind on Pickup with a look, the weapons' speed, the declared
    multiplier, the G4 Normal DPS floor;
  - the alter columns on every tier: no random property, no resistance, AllowableClass -1, FlagsExtra 0 and
    AllowableRace -1 (B28: no faction or class bit), Flags as stock (G19);
  - the effects: Claw of Celebras, Keeper's Lucid Charm, Gatorbite Axe, Fist of Stone and Shardling Core name a
    `scale="budget"` spell of maraudon_effects.py inside the list effects' slice, pay the 0.7 discount and want a limit
    category; no other item has a spell; the three rebuilt weapon procs replace the stock slots (21952, 21949 and
    21951, which stay untouched) and the Attack Power Equip (9335) folds into the budget;
  - the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration, not one of this stage's 34 stock
    entries nor the stock twin 17733, not a crafted-set look, and (when the docs are present) not named in the Sunken
    Temple, Molten Core or T1 raid designs.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding) are pinned only while no lock line holds one of this list's keys; names exclude this list's own
minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_maraudon_list_b_items.py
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

# MARAUDON_GEAR_DOCS_DIR is the docs root (the tests append `dungeons/` themselves).
DOCS_DIR = Path(os.environ.get("MARAUDON_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DUNGEONS_DIR = DOCS_DIR / "dungeons"
R = Socket.RED
B = Socket.BLUE

CELEBRAS, ROTGRIP, LANDSLIDE = "Celebras", "Rotgrip", "Landslide"
BOSS_COUNT = {CELEBRAS: 5, ROTGRIP: 4, LANDSLIDE: 5}
BOSS_ORDER = [CELEBRAS, ROTGRIP, LANDSLIDE]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-16), required level the item level - 5. A change is one line in source/items/maraudon_list_b.py and one
# here.
BOSS_LEVEL = {CELEBRAS: 52, ROTGRIP: 53, LANDSLIDE: 53}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "mara_claw_of_celebras": (CELEBRAS, 17738, "Agi Haste"),
    "mara_grovekeepers_drape": (CELEBRAS, 17739, "Agi Vers CDH"),
    "mara_soothsayers_headdress": (CELEBRAS, 17740, "Spi Crit Vers"),
    "mara_cursebreaker_pauldrons": (CELEBRAS, None, "Int Crit Haste"),
    "mara_keepers_lucid_charm": (CELEBRAS, None, "Int CDH"),
    "mara_gatorbite_axe": (ROTGRIP, 17730, "Str Mastery"),
    "mara_albino_crocscale_boots": (ROTGRIP, 17728, "Agi Crit CDH"),
    "mara_rotgrip_mantle": (ROTGRIP, 17732, "Int Mastery Vers"),
    "mara_bloodwater_gauntlets": (ROTGRIP, None, "Str Dodge Mastery"),
    "mara_helm_of_the_mountain": (LANDSLIDE, 17734, "Str Dodge Parry"),
    "mara_rockgrip_gauntlets": (LANDSLIDE, 17736, "Int Haste Mastery"),
    "mara_cloud_stone": (LANDSLIDE, 17737, "Int Crit Vers"),
    "mara_fist_of_stone": (LANDSLIDE, 17943, "Int CDH"),
    "mara_shardling_core": (LANDSLIDE, None, "Dodge Vers"),
}
NAMES = {
    "mara_claw_of_celebras": "Claw of Celebras",
    "mara_grovekeepers_drape": "Grovekeeper's Drape",
    "mara_soothsayers_headdress": "Soothsayer's Headdress",
    "mara_cursebreaker_pauldrons": "Cursebreaker Pauldrons",
    "mara_keepers_lucid_charm": "Keeper's Lucid Charm",
    "mara_gatorbite_axe": "Gatorbite Axe",
    "mara_albino_crocscale_boots": "Albino Crocscale Boots",
    "mara_rotgrip_mantle": "Rotgrip Mantle",
    "mara_bloodwater_gauntlets": "Bloodwater Gauntlets",
    "mara_helm_of_the_mountain": "Helm of the Mountain",
    "mara_rockgrip_gauntlets": "Rockgrip Gauntlets",
    "mara_cloud_stone": "Cloud Stone",
    "mara_fist_of_stone": "Fist of Stone",
    "mara_shardling_core": "Shardling Core",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "mara_claw_of_celebras": ("Fist weapon", "Off-hand"),
    "mara_grovekeepers_drape": ("Cloak", "Back"),
    "mara_soothsayers_headdress": ("Leather", "Head"),
    "mara_cursebreaker_pauldrons": ("Mail", "Shoulder"),
    "mara_keepers_lucid_charm": ("Trinket", "Trinket"),
    "mara_gatorbite_axe": ("Axe", "Two-hand"),
    "mara_albino_crocscale_boots": ("Leather", "Feet"),
    "mara_rotgrip_mantle": ("Cloth", "Shoulder"),
    "mara_bloodwater_gauntlets": ("Plate", "Hands"),
    "mara_helm_of_the_mountain": ("Plate", "Head"),
    "mara_rockgrip_gauntlets": ("Mail", "Hands"),
    "mara_cloud_stone": ("Held in off-hand", "Off-hand"),
    "mara_fist_of_stone": ("Mace", "One-hand"),
    "mara_shardling_core": ("Trinket", "Trinket"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Fist weapon", "Off-hand"): {(2, 13, 22)},
    ("Axe", "Two-hand"): {(2, 1, 17)},
    ("Mace", "One-hand"): {(2, 4, 13), (2, 4, 21)},
    ("Cloak", "Back"): {(4, 1, 16)},
    ("Leather", "Head"): {(4, 2, 1)},
    ("Leather", "Feet"): {(4, 2, 8)},
    ("Mail", "Shoulder"): {(4, 3, 3)},
    ("Mail", "Hands"): {(4, 3, 10)},
    ("Cloth", "Shoulder"): {(4, 1, 3)},
    ("Plate", "Hands"): {(4, 4, 10)},
    ("Plate", "Head"): {(4, 4, 1)},
    ("Held in off-hand", "Off-hand"): {(4, 0, 23)},
    ("Trinket", "Trinket"): {(4, 0, 12)},
}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Celebras the Cursed": CELEBRAS, "Rotgrip": ROTGRIP, "Landslide": LANDSLIDE}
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

# The 10 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# This stage's 34 stock entries (the three lists' 33 alters and the Blade 17780) and the stock twin of Fist of Stone
# (17733): never a look donor (HANDOFF 3.4 (d)). Lists A and C own the other 24 and the Blade.
ALL_STOCK_34 = STOCK_ENTRIES | {
    17744, 17745, 17746, 17748, 17749, 17750, 17751, 17752, 17754, 17755, 17741, 17742, 17767,
    17717, 17718, 17719, 17707, 17710, 17711, 17713, 17714, 17715, 17766, 17780,
}
STOCK_TWIN = 17733
# The live stock rows, read 2026-12-16 (HANDOFF 1.3): (item level, required level, quality). All Rare.
STOCK_ROWS = {17738: (52, 46, 3), 17739: (52, 46, 3), 17740: (52, 46, 3), 17730: (53, 48, 3), 17728: (53, 48, 3),
              17732: (53, 48, 3), 17734: (53, 48, 3), 17736: (53, 48, 3), 17737: (53, 48, 3), 17943: (53, 48, 3)}
# bonding (live 2026-12-16): Bind on Pickup (1) on all ten.
STOCK_BONDING = {entry: 1 for entry in STOCK_ROWS}
# no stock row is in a set, none has a Flags bit, a FlagsExtra bit, a race or class restriction (B28)
STOCK_ITEMSET = {entry: 0 for entry in STOCK_ROWS}
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    17738: (),                                               # no stats
    17739: ((3, 16), (7, 8)),                                # Agility 16, Stamina 8
    17740: ((5, 7), (45, 26), (7, 14)),                      # Intellect 7, Spell Power 26, Stamina 14
    17730: (),                                               # no stats
    17728: ((3, 18), (31, 4), (7, 11)),                      # Agility 18, Hit 4, Stamina 11
    17732: ((5, 13), (6, 9), (7, 11)),                       # Intellect 13, Spirit 9, Stamina 11
    17734: ((12, 29), (7, 14)),                              # Defense 29, Stamina 14
    17736: ((5, 22), (7, 11)),                               # Intellect 22, Stamina 11
    17737: ((5, 6), (6, 6), (45, 8), (7, 8)),                # Intellect 6, Spirit 6, Spell Power 8, Stamina 8
    17943: (),                                               # no stats
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident); no stock row of the ten carries block
STOCK_ARMOR = {17738: 0, 17739: 37, 17740: 122, 17730: 0, 17728: 105, 17732: 57, 17734: 453, 17736: 198, 17737: 0,
               17943: 0}
# The stock weapons (delay ms, min, max): Claw 34.44, Gatorbite Axe 45.78, Fist of Stone 35.28 DPS.
STOCK_WEAPONS = {17738: (1800, 43.0, 81.0), 17730: (3200, 117.0, 176.0), 17943: (1800, 44.0, 83.0)}
# The stock DPS of the three weapons (the G4 floor's reference).
STOCK_DPS = {"mara_claw_of_celebras": 34.44, "mara_gatorbite_axe": 45.78, "mara_fist_of_stone": 35.28}
# The three rebuilt weapon procs' stock spell slots and the Attack Power Equip (live 2026-12-16): entry -> (spell id,
# trigger, procs a minute). The proc slots are dropped by the alters (the rebuilt spell takes the slot) and the Equip
# folds into the budget; the stock spells stay untouched (21951 is also on the stock twin 17733).
STOCK_PROC_SLOTS = {17738: (21952, 2, 2.0), 17730: (21949, 2, 1.0), 17943: (21951, 2, 2.0)}
STOCK_EQUIP_SLOTS = {17736: (9335, 1, 0.0)}

# One socketed standalone armor piece per boss with such an add (the doc names none: designer question, G14 A). The
# first socket is red, blue on tank gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge), by the
# first secondary. Landslide's add is a trinket: none.
SOCKETS = {
    "mara_cursebreaker_pauldrons": (R,),   # Celebras, Mail Intellect shoulder, Crit first
    "mara_bloodwater_gauntlets": (B,),     # Rotgrip, Plate Strength tank hands, Dodge first
}
BONUS = {"mara_cursebreaker_pauldrons": 2874, "mara_bloodwater_gauntlets": 2871}
# The stock +4 enchant by the first secondary (Mastery, Haste, CDH take Haste; Versatility and Proc take Crit).
BONUS_BY_FIRST = {"Crit": 2874, "Haste": 3267, "Mastery": 3267, "CDH": 3267, "Vers": 2874, "Proc": 2874,
                  "Dodge": 2871, "Parry": 2871}
# Two-handers, trinkets, shields never carry a socket; the alters carry none.
NEVER_SOCKETS = {"mara_keepers_lucid_charm", "mara_shardling_core", "mara_gatorbite_axe"}
# The primary-less trinket carries secondaries only.
NO_PRIMARY = {"mara_shardling_core"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "mara_cursebreaker_pauldrons": 8272, "mara_keepers_lucid_charm": 21777, "mara_bloodwater_gauntlets": 14926,
    "mara_shardling_core": 21565,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: none.
CLEARED: dict[str, dict] = {}
# The caster one-hander below level 60 that takes the 60-100 cell on every tier.
DECLARED_MULTS = {"mara_fist_of_stone": 0.3115}  # the 60-100 cell 0.445 x the 0.7 effect discount (declared)
WEAPONS = {"mara_claw_of_celebras", "mara_gatorbite_axe", "mara_fist_of_stone"}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system, plus the G4 lift); the stock DPS
# is in STOCK_DPS.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "mara_claw_of_celebras": (34.57, 47.92),   # stock 34.44: within 10%, no lift
    "mara_gatorbite_axe": (42.28, 61.11),      # stock 45.78: 7.6% under, within 10%, no lift
    "mara_fist_of_stone": (35.19, 48.00),      # stock 35.28: within 10%, no lift
}
# G4 A: a Normal weapon tier more than 10% under its stock DPS is lifted to stock (tier_extra_dps), never above the
# item's own Heroic tier; the declared lifts (key -> fraction), none when empty.
TIER_LIFTS: dict[str, float] = {}

# Effect items. key -> the item spell's trigger (maraudon_effects.py: the item spell of the family, never a payout or
# a helper spell). The list effects' slice of the `maraudon_items` reservation is 218940-218969.
EFFECT_KEYS = {
    "mara_claw_of_celebras": SpellTrigger.ON_EQUIP,
    "mara_keepers_lucid_charm": SpellTrigger.USE,
    "mara_gatorbite_axe": SpellTrigger.ON_EQUIP,
    "mara_fist_of_stone": SpellTrigger.ON_EQUIP,
    "mara_shardling_core": SpellTrigger.ON_EQUIP,
}
# The item spell of each effect (MARG-FX-EFFECTS-READY.txt).
EFFECT_SPELLS = {
    "mara_claw_of_celebras": 218949, "mara_keepers_lucid_charm": 218944, "mara_gatorbite_axe": 218951,
    "mara_fist_of_stone": 218953, "mara_shardling_core": 218945,
}
EFFECT_SPELL_SLICE = range(218940, 218970)
STOCK_EQUIP_SLOTS_BY_KEY = {"mara_rockgrip_gauntlets"}
# The weapons' budget multiplier per tier: the role cell times the 0.7 effect discount (filled from the built plan).
EFFECT_WEAPON_MULTS: dict[str, dict[str, float]] = {
    # the Agility fist weapon: the cell the write run freezes for 22 / Rare / 1-59 (0.547) on Normal, the 60-100 cell
    # 0.437 from Heroic up, times 0.7
    "mara_claw_of_celebras": {"normal": 0.3829, "heroic": 0.3059, "empowered_1": 0.3059, "empowered_2": 0.3059,
                              "empowered_3": 0.3059},
    # the Strength two-hand axe: 1.0 on Normal, 0.791 from Heroic up, times 0.7
    "mara_gatorbite_axe": {"normal": 0.7, "heroic": 0.5537, "empowered_1": 0.5537, "empowered_2": 0.5537,
                           "empowered_3": 0.5537},
    # the caster one-hander: the declared 60-100 cell 0.445 x 0.7 on every tier
    "mara_fist_of_stone": {"normal": 0.3115, "heroic": 0.3115, "empowered_1": 0.3115, "empowered_2": 0.3115,
                           "empowered_3": 0.3115},
}


# The one weapon cell the write run freezes for this list (`--check` prints "would append to item_role_cells.lock");
# the Claw (off-hand fist, InventoryType 22, Quality 3, ilvl 1-59) is its only reader.
CLAW_CELL_KEY = "physical 22 3 1-59 "
CLAW_CELL_LINE = "physical 22 3 1-59 0.5470 0.0000  # physical InventoryType 22 Quality 3 (16 live items) 2026-12-16"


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
    lock_text = item_variants.CELLS_LOCK_PATH.read_text()
    if CLAW_CELL_KEY not in lock_text:
        # The write run freezes this cell the first time (the Claw is its only reader); before it the lock lacks it, so
        # the test adds the line the run will append: the numbers are then the same before and after the write run
        # (RB-109).
        lock_text += "\n" + CLAW_CELL_LINE + "\n"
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


class MaraudonListBItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text): lists A and C included
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 14)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 10)
        self.assertEqual(len(self.decls) - len(bases), 4)  # four new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("mara_") and not key.startswith(("mara_hm_", "maraq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared boss by boss in route order (Celebras, Rotgrip, Landslide), in this file's table order
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 14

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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree row for row (all 44 rows), and this
        file's names, boss, call, type, slot and stats equal the rows of its three bosses. The docs/ checkout is a
        nested private repo and may be absent (CI): a skip."""
        main = DUNGEONS_DIR / "maraudon-rework.md"
        copy = DUNGEONS_DIR / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/maraudon-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Type | Slot | Stats | Item | Call | Boss (the new items are bold)
        hub = {}
        for cells in _table(main, r"^### Loot list", r"^- \*\*Per boss", 6):
            kind, slot, stats, item, call, boss = cells[:6]
            hub[item.strip("*")] = (boss, call, kind, slot, stats)
        # the loot copy: Boss | Item | Call | Type | Slot | Stats
        tracker = {}
        for cells in _table(copy, r"^### Maraudon\s*$", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            tracker[item.strip("*")] = (boss, call, kind, slot, stats)
        self.assertEqual(len(hub), 44)
        self.assertEqual(len(tracker), 44)
        self.assertEqual(set(hub), set(tracker))
        for name in hub:  # the hub and the tracker agree on every row (the tracker shortens a trinket's effect)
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
        no declaration overrides one. No alter changes its slot (Gatorbite Axe stays a two-hander 17, the Claw an
        off-hand 22, Fist of Stone a one-hander 13)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        for key, inv in (("mara_claw_of_celebras", 22), ("mara_fist_of_stone", 13), ("mara_gatorbite_axe", 17),
                         ("mara_cloud_stone", 23)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        if not self.written:
            for entry, inv in ((17738, 22), (17943, 13), (17730, 17), (17737, 23)):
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
        Rare, Bind on Pickup, with no suffix, no random property, no class or race restriction, no FlagsExtra bit, no
        set, no limit category and no resistance (pinned before the write run only)."""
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
            self.assertEqual(int(row["AllowableRace"]), -1, key)  # B28: no faction bit
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)  # G19: stock flags (none on these ten)
            self.assertEqual(int(row["FlagsExtra"]), 0, key)  # B28: no faction bit
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR[decl.base], key)
            self.assertEqual(int(row["block"]), 0, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list: Celebras 52, Rotgrip 53 and Landslide 53;
        required level the item level - 5."""
        for boss in (CELEBRAS, ROTGRIP, LANDSLIDE):
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        levels = {CELEBRAS: (52, 47), ROTGRIP: (53, 48), LANDSLIDE: (53, 48)}
        for boss, (level, required) in levels.items():
            self.assertEqual(_boss_levels(boss), (level, required), boss)
        # Celebras's adds need one level more than his stock rows (46): the rule, as Vyletongue's and Theradras's
        self.assertEqual({e: STOCK_ROWS[e][1] for e in (17738, 17739, 17740)}, {17738: 46, 17739: 46, 17740: 46})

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

    # --- shapes ---------------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog, with the id the doc of the stage expects."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
                    self.assertLessEqual(by_name[name]["shape_id"], 110, f"{key}: {name}")
        for name, shape_id in (("Crit/Haste", 29), ("Crit/CDH", 37), ("Crit/Versatility", 32), ("Haste/Mastery", 33),
                               ("Mastery/Versatility", 36), ("Dodge/Parry", 62), ("Dodge/Mastery", 59),
                               ("CDH/Versatility", 74), ("CDH (Solo)", 72), ("Haste (Solo)", 26),
                               ("Mastery (Solo)", 27), ("Dodge/Versatility (Any)", 98)):
            self.assertEqual(by_name[name]["shape_id"], shape_id, name)
        self.assertEqual(self.decls["mara_shardling_core"].secondary, "Dodge/Versatility (Any)")
        self.assertEqual(self.decls["mara_helm_of_the_mountain"].secondary, "Dodge/Parry")
        self.assertEqual(self.decls["mara_bloodwater_gauntlets"].secondary, "Dodge/Mastery")

    def test_secondary_counts(self):
        """The list's secondary split: five items with one secondary (Claw of Celebras, Keeper's Lucid Charm, Gatorbite
        Axe, Fist of Stone) plus nothing else, and nine with two (none with three)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[1]), sorted(("mara_claw_of_celebras", "mara_keepers_lucid_charm",
                                                      "mara_gatorbite_axe", "mara_fist_of_stone")))
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 4, 2: 10})

    def test_primary_less_trinket(self):
        """Only Shardling Core has no primary (the doc names none): secondaries only, share 0; its Dodge takes the
        rule-free (Any) shape, never the Strength-or-Agility shape 87."""
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertEqual(decl.secondary, "Dodge/Versatility (Any)", key)
            self.assertNotRegex(decl.secondary, r"Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on Strength or Agility tank gear only (the shape rules check the rest), except
        the primary-less tank trinket: Bloodwater Gauntlets and Helm of the Mountain, both Strength."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                if key not in NO_PRIMARY:
                    self.assertEqual(decl.primary, "Strength (Solo)", key)
        self.assertEqual(tank, {"mara_bloodwater_gauntlets", "mara_helm_of_the_mountain", "mara_shardling_core"})

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers and trinkets
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.base is not None:
                self.assertIsNone(decl.sockets, key)  # the alters keep their stock shape
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1], ("Two-hand", "Off-hand", "Trinket"), key)
        # tank gear takes a blue socket, damage and healing gear a red one
        self.assertEqual(SOCKETS["mara_bloodwater_gauntlets"], (B,))
        self.assertEqual(SOCKETS["mara_cursebreaker_pauldrons"], (R,))
        # exactly one socketed piece for Celebras and Rotgrip; Landslide's add is a trinket
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
        self.assertEqual(per_boss, {CELEBRAS: 1, ROTGRIP: 1})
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
        """This list has no bow, gun, crossbow or wand (the gun and the wand are lists A and C's): no item sets an ammo
        type."""
        for key, decl in self.decls.items():
            self.assertNotIn("ammo_type", dict(decl.columns), key)
            self.assertNotEqual(TYPES[key][1], "Ranged", key)

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the caster one-hander (an Intellect primary) takes the 60-100 physical cell on every tier
        mace = self.decls["mara_fist_of_stone"]
        self.assertEqual(mace.primary, "Intellect (Solo)")
        for tier, built in self.built["mara_fist_of_stone"].items():
            self.assertAlmostEqual(float(built.plan["itemization"]["budget_mult"]), 0.3115, places=4, msg=tier)
        # the bucket-step check accepted every other weapon on its live role cell
        for key in WEAPONS - set(DECLARED_MULTS):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_new_effects(self):
        """The five effect items declare `spells=` naming a `scale="budget"` spell of maraudon_effects.py, in the list
        effects' slice 218940-218969, the item spell of its family (never a helper), every tier's row carrying exactly
        that one spell on slot 1 (the per-tier copies are made at the write run); nobody else declares a spell, keeps
        one or has one in a spell slot."""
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
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in maraudon_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"])), (spell.spell_id, int(trigger)),
                                 f"{key} {tier}")
                self.assertEqual(float(row["spellppmRate_1"]), 0.0, f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({EFFECT_SPELLS[k] for k in EFFECT_KEYS}), 5)  # five different spells
        # the Charm is the one Use (a positive aura, so the bots press it); the four others are Equip auras
        self.assertEqual({k for k, t in EFFECT_KEYS.items() if t == SpellTrigger.USE}, {"mara_keepers_lucid_charm"})
        # no other tier row of the list has a spell slot (nothing is kept; the Attack Power Equip is absorbed)
        for key, tiers in self.built.items():
            if key in EFFECT_KEYS:
                continue
            for tier, built in tiers.items():
                if key in STOCK_EQUIP_SLOTS_BY_KEY and tier == "normal":
                    continue  # the stock entry keeps its Equip in the database (the server clears it)
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")

    def test_the_rebuilt_weapon_procs_replace_the_stock_slots(self):
        """Claw of Celebras (Poison 21952, 2 procs a minute), Gatorbite Axe (Rend 21949, 1 proc a minute) and Fist of
        Stone (21951, 2 procs a minute) lose their stock Chance on hit slot and take the rebuilt spell in its place on
        every tier; the stock spells are never edited (the live rows are pinned before the write run, and no stock id
        is a spell this repo declares: 21951 is also on the stock twin 17733)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key, entry in (("mara_claw_of_celebras", 17738), ("mara_gatorbite_axe", 17730),
                           ("mara_fist_of_stone", 17943)):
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
        self.assertNotIn(STOCK_TWIN, {d.base for d in self.others if d.base is not None})  # the twin stays stock
        if not self.written:
            for entry, (spell, trigger, ppm) in STOCK_PROC_SLOTS.items():
                row = self.rows[entry]
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"])),
                                 (spell, trigger, ppm), entry)
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), entry)
            self.assertEqual(int(self.rows[STOCK_TWIN]["spellid_1"]), 21951)  # the twin keeps the stock proc

    def test_the_attack_power_equip_folds_into_the_budget(self):
        """Rockgrip Gauntlets carries a stock Equip stat spell (9335, Attack Power): it folds into the budget
        (`absorbed_spell_slots`, the default), so every minted tier has the slot cleared (the stock entry, the Normal
        tier, keeps it in the database and the server clears it at boot), no declaration keeps or owns it, and the
        stock spell (shared with 28 other items) stays untouched. No other stock row of the ten has an Equip slot."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        stock = STOCK_EQUIP_SLOTS[17736][0]
        key = "mara_rockgrip_gauntlets"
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
            row = self.rows[17736]
            self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"])),
                             STOCK_EQUIP_SLOTS[17736], 17736)
            self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), 17736)
            for entry in STOCK_ENTRIES - set(STOCK_PROC_SLOTS) - set(STOCK_EQUIP_SLOTS):
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)

    def test_the_effect_discount_and_limit_category(self):
        """The five effect items pay 0.7 of their budget on every tier (the weapons their role cell times 0.7) and want
        a shared unique-equipped limit category (the write run mints it): nobody else does (G18 A: no wearer
        dual-wields two Claws of Celebras or two Fists of Stone, of any tiers)."""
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
                dps = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (delay / 1000)
                key = next(k for k, (_, s, _) in LIST.items() if s == entry)
                self.assertAlmostEqual(dps, STOCK_DPS[key], delta=0.01, msg=key)
        # armor, trinkets and the cloak carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_normal_dps_floor(self):
        """G4 A (user 2026-12-16): a Normal weapon tier more than 10% under its stock DPS is lifted to stock with
        `tier_extra_dps={"normal": f}`, never above the item's own Heroic tier; a weapon within 10% is untouched."""
        declared = {k: dict(d.tier_extra_dps) for k, d in self.decls.items() if d.tier_extra_dps}
        self.assertEqual(declared, {k: {"normal": f} for k, f in TIER_LIFTS.items()})
        for key in WEAPONS:
            normal, heroic = self.built[key]["normal"].dps, self.built[key]["heroic"].dps
            stock = STOCK_DPS[key]
            self.assertLessEqual(normal, heroic + 0.01, key)  # never above the item's own Heroic tier
            if key in TIER_LIFTS:
                self.assertAlmostEqual(normal, min(stock, heroic), delta=0.1, msg=key)
            else:
                self.assertGreaterEqual(normal, stock * 0.9 - 0.1, key)  # within 10% of stock or above

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Intellect and spell power on a Spirit piece, Hit on boots, Spirit on an
        Intellect piece, Defense on a Strength helm, spell power on Cloud Stone) are not on any built row: each built
        row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("mara_claw_of_celebras", {"Agi", "Haste"}),
                            ("mara_grovekeepers_drape", {"Agi", "Vers", "CDH"}),
                            ("mara_soothsayers_headdress", {"Spi", "Crit", "Vers"}),  # Int and spell power go
                            ("mara_gatorbite_axe", {"Str", "Mastery"}),
                            ("mara_albino_crocscale_boots", {"Agi", "Crit", "CDH"}),  # Hit goes
                            ("mara_rotgrip_mantle", {"Int", "Mastery", "Vers"}),  # Spirit goes
                            ("mara_helm_of_the_mountain", {"Str", "Dodge", "Parry"}),  # Defense goes
                            ("mara_rockgrip_gauntlets", {"Int", "Haste", "Mastery"}),
                            ("mara_cloud_stone", {"Int", "Crit", "Vers"}),  # Spirit and spell power go
                            ("mara_fist_of_stone", {"Int", "CDH"})):
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Int", self.built["mara_soothsayers_headdress"][tier].stats, tier)
            self.assertNotIn("Spi", self.built["mara_rotgrip_mantle"][tier].stats, tier)
            self.assertNotIn("Spi", self.built["mara_cloud_stone"][tier].stats, tier)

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
                # Fist of Stone (the 0.445 caster cell): a handful of stat points is rounded per line and the weapon's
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
        stock item of the doc's type, never another declaration's donor or stock entry (lists A and C included), one
        of this stage's 34 stock entries, the stock twin 17733, nor a crafted set look donor
        (`lib/crafting_sets_data.py`); and, when the docs are present, nobody the unbuilt Sunken Temple, Molten Core
        or T1 raid designs name (the two BWL ids on the T2 donor checklist, 19339 and 19342, included). Not a named
        boss drop of Sunken Temple (map 109) or Molten Core (map 409): checked live by the author, in the report. The
        visuals are unverified offline. Stats only: the donor's Equip spell is not copied (a new item copies the look
        columns, not spells)."""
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
        self.assertFalse(set(DONORS.values()) & ALL_STOCK_34)
        self.assertNotIn(STOCK_TWIN, DONORS.values())
        self.assertFalse(set(DONORS.values()) & {19339, 19342})
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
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
