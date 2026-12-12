"""
The Razorfen Downs west arm list items (gear stage RFDG-LIST-W: Glutton, Ragglesnout the rare and Amnennar the
Coldbringer): source/items/razorfen_downs_west.py.

Checks:
  - the list: 15 items on the dungeon ladder, keys `rfd_` (the hard mode items are `rfd_hm_`, the quest rewards `rfdq_`;
    this test selects its own keys, never a prefix, because the south list shares it), one declaration per stock entry
    (10 `base=` items, 5 new), the bosses' counts (Glutton 5, Ragglesnout 3, Amnennar 7), declared boss by boss in kill
    order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/razorfen-downs-rework.md
    ## Loot names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    RAZORFEN_DOWNS_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's table and the loot copy
    docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Downs" are parsed: the two docs agree row for row (31 rows) and
    this file's tables equal the rows of its three bosses (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5; a stock item keeps its stock level and required level (pinned from a live read, 2026-12-12, before
    the write run); Normal is Rare, Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists (no new shape is needed here: shape 111 is the south list's);
  - jewelry-style secondaries only on the primary-less trinket, the socket picks, new items Bind on Pickup with a look,
    the weapons' speed, the declared multiplier;
  - the alter columns on every tier: no random property, no resistance (Icemetal Barbute's Frost resistance 10 goes),
    AllowableClass -1, FlagsExtra 0 and AllowableRace -1 (B28: no faction bit);
  - the effects: Glutton's Cleaver, Second Helping, Coldrage Dagger and Hand of the Coldbringer name a `scale="budget"`
    spell of razorfen_downs_effects.py inside the list effects' slice, pay the 0.7 discount and want a limit category;
    no other item has a spell; the two rebuilt weapon procs replace the stock slots (18075 and 13439, which stay
    untouched) and the two mana regen Equips (18378, 21618) fold into the budget;
  - the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration, not one of this dungeon's 18 stock
    entries, not a crafted-set look, and (when the docs are present) not named in the Razorfen Downs, Maraudon, T1 raid
    loot or T1 raid set designs.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding) are pinned only while no lock line holds one of this list's keys; names exclude this list's own
minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_west_items.py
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

DOCS_DIR = Path(os.environ.get("RAZORFEN_DOWNS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DUNGEONS_DIR = DOCS_DIR / "dungeons"
R = Socket.RED
B = Socket.BLUE

GLUTTON, RAGGLESNOUT, AMNENNAR = "Glutton", "Ragglesnout", "Amnennar"
BOSS_COUNT = {GLUTTON: 5, RAGGLESNOUT: 3, AMNENNAR: 7}
BOSS_ORDER = [GLUTTON, RAGGLESNOUT, AMNENNAR]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-12), required level the item level - 5. Ragglesnout (the rare) has no new item. A change is one line in
# source/items/razorfen_downs_west.py and one here.
BOSS_LEVEL = {GLUTTON: 42, AMNENNAR: 44}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "rfd_gluttons_cleaver": (GLUTTON, 10772, "Agi Vers"),
    "rfd_fleshhide_shoulders": (GLUTTON, 10774, "Agi Crit Haste Vers"),
    "rfd_gluttons_bib": (GLUTTON, None, "Str Parry Vers"),
    "rfd_second_helping": (GLUTTON, None, "Str Dodge"),
    "rfd_marrow_sucked_femur": (GLUTTON, None, "Int Mastery CDH"),
    "rfd_xcaliboar": (RAGGLESNOUT, 10758, "Str Mastery"),
    "rfd_savage_boars_guard": (RAGGLESNOUT, 10767, "Str Parry CDH"),
    "rfd_boar_champions_belt": (RAGGLESNOUT, 10768, "Agi Mastery CDH"),
    "rfd_coldrage_dagger": (AMNENNAR, 10761, "Agi Haste"),
    "rfd_robes_of_the_lich": (AMNENNAR, 10762, "Int Crit Vers CDH"),
    "rfd_icemetal_barbute": (AMNENNAR, 10763, "Str Crit Vers"),
    "rfd_deathchill_armor": (AMNENNAR, 10764, "Int Vers CDH"),
    "rfd_bonefingers": (AMNENNAR, 10765, "Spi Haste Mastery"),
    "rfd_coldbringers_scepter": (AMNENNAR, None, "Int Crit"),
    "rfd_hand_of_the_coldbringer": (AMNENNAR, None, "Vers CDH"),
}
NAMES = {
    "rfd_gluttons_cleaver": "Glutton's Cleaver",
    "rfd_fleshhide_shoulders": "Fleshhide Shoulders",
    "rfd_gluttons_bib": "Glutton's Bib",
    "rfd_second_helping": "Second Helping",
    "rfd_marrow_sucked_femur": "Marrow-sucked Femur",
    "rfd_xcaliboar": "X'caliboar",
    "rfd_savage_boars_guard": "Savage Boar's Guard",
    "rfd_boar_champions_belt": "Boar Champion's Belt",
    "rfd_coldrage_dagger": "Coldrage Dagger",
    "rfd_robes_of_the_lich": "Robes of the Lich",
    "rfd_icemetal_barbute": "Icemetal Barbute",
    "rfd_deathchill_armor": "Deathchill Armor",
    "rfd_bonefingers": "Bonefingers",
    "rfd_coldbringers_scepter": "Coldbringer's Scepter",
    "rfd_hand_of_the_coldbringer": "Hand of the Coldbringer",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "rfd_gluttons_cleaver": ("Axe", "One-hand"),
    "rfd_fleshhide_shoulders": ("Leather", "Shoulder"),
    "rfd_gluttons_bib": ("Cloak", "Back"),
    "rfd_second_helping": ("Trinket", "Trinket"),
    "rfd_marrow_sucked_femur": ("Staff", "Two-hand"),
    "rfd_xcaliboar": ("Sword", "Two-hand"),
    "rfd_savage_boars_guard": ("Shield", "Off-hand"),
    "rfd_boar_champions_belt": ("Mail", "Waist"),
    "rfd_coldrage_dagger": ("Dagger", "One-hand"),
    "rfd_robes_of_the_lich": ("Cloth", "Chest"),
    "rfd_icemetal_barbute": ("Plate", "Head"),
    "rfd_deathchill_armor": ("Mail", "Chest"),
    "rfd_bonefingers": ("Leather", "Hands"),
    "rfd_coldbringers_scepter": ("Mace", "One-hand"),
    "rfd_hand_of_the_coldbringer": ("Trinket", "Trinket"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Axe", "One-hand"): {(2, 0, 13)}, ("Dagger", "One-hand"): {(2, 15, 13)},
    ("Mace", "One-hand"): {(2, 4, 13), (2, 4, 21)},
    ("Staff", "Two-hand"): {(2, 10, 17)}, ("Sword", "Two-hand"): {(2, 8, 17)},
    ("Shield", "Off-hand"): {(4, 6, 14)},
    ("Leather", "Shoulder"): {(4, 2, 3)}, ("Leather", "Hands"): {(4, 2, 10)},
    ("Mail", "Waist"): {(4, 3, 6)}, ("Mail", "Chest"): {(4, 3, 5)},
    ("Cloth", "Chest"): {(4, 1, 5), (4, 1, 20)},
    ("Plate", "Head"): {(4, 4, 1)},
    ("Cloak", "Back"): {(4, 1, 16)},
    ("Trinket", "Trinket"): {(4, 0, 12)},
}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Glutton": GLUTTON, "Ragglesnout (rare)": RAGGLESNOUT, "Amnennar the Coldbringer": AMNENNAR}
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
# This dungeon's 18 stock entries (the south list's eight and this list's ten): never a look donor (HANDOFF 3.3 (d)).
ALL_STOCK_18 = {10760, 10766, 10775, 10776, 10777, 10769, 10770, 10771} | STOCK_ENTRIES
# The live stock rows, read 2026-12-12 (HANDOFF 1.3): (item level, required level, quality). All Rare; Carapace and
# Icemetal Barbute need 40, X'caliboar 35, the Cleaver 36 (item level 41), Bonefingers 37 (item level 43).
STOCK_ROWS = {10772: (41, 36, 3), 10774: (42, 37, 3), 10758: (42, 35, 3), 10767: (42, 37, 3), 10768: (42, 37, 3),
              10761: (44, 37, 3), 10762: (44, 37, 3), 10763: (44, 40, 3), 10764: (44, 37, 3), 10765: (43, 37, 3)}
# bonding (live 2026-12-12): Bind on Pickup (1) on all ten.
STOCK_BONDING = {entry: 1 for entry in STOCK_ROWS}
# no stock row is in a set, none has a Flags bit, a FlagsExtra bit or a race restriction (B28)
STOCK_ITEMSET = {entry: 0 for entry in STOCK_ROWS}
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    10772: (),                                          # no stats
    10774: ((4, 7), (3, 8), (7, 9)),                    # Strength 7, Agility 8, Stamina 9
    10758: ((4, 13), (7, 13)),                          # Strength 13, Stamina 13
    10767: ((4, 10), (7, 7)),                           # Strength 10, Stamina 7
    10768: ((4, 15), (7, 9)),                           # Strength 15, Stamina 9
    10761: (),                                          # no stats
    10762: ((5, 10), (32, 14), (7, 13)),                # Intellect 10, Crit rating 14, Stamina 13
    10763: ((4, 16), (3, 8), (7, 13)),                  # Strength 16, Agility 8, Stamina 13
    10764: ((5, 24), (7, 13)),                          # Intellect 24, Stamina 13
    10765: ((5, 15), (7, 9)),                           # Intellect 15, Stamina 9
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident) and the shield's block value
STOCK_ARMOR = {10772: 0, 10774: 95, 10758: 0, 10767: 1287, 10768: 146, 10761: 0, 10762: 63, 10763: 379, 10764: 270,
               10765: 80}
STOCK_BLOCK = {10767: 22}
# Stock resistances: Icemetal Barbute's Frost resistance 10 is the only one (the alter clears it).
STOCK_RESISTANCES = {10763: {"frost_res": 10}}
# The stock weapons (delay ms, min, max) and their DPS: the report's comparison (X'caliboar 37.3, Glutton's Cleaver
# 28.0, Coldrage Dagger 29.7).
STOCK_WEAPONS = {10758: (3300, 86.0937, 159.888), 10772: (2000, 39.0, 73.0), 10761: (1500, 31.0, 58.0)}
# The two rebuilt weapon procs' stock spell slots and the two mana regen Equips (live 2026-12-12): entry -> (spell id,
# trigger, procs a minute). The proc slots are dropped by the alters (the rebuilt spell takes the slot) and the two
# Equips fold into the budget; the stock spells stay untouched.
STOCK_PROC_SLOTS = {10772: (18075, 2, 1.7), 10761: (13439, 2, 3.3)}
STOCK_EQUIP_SLOTS = {10764: (18378, 1, 0.0), 10765: (21618, 1, 0.0)}

# One socketed standalone armor piece or one-hand weapon per boss with an add (the doc names none: designer question).
# The first socket is red, blue on tank gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge), by
# the first secondary. Ragglesnout (the rare, three alters and no add) has none.
SOCKETS = {
    "rfd_gluttons_bib": (B,),             # Glutton, Strength tank cloak, Parry first (takes Dodge)
    "rfd_coldbringers_scepter": (R,),     # Amnennar, Intellect one-hand mace, Crit first
}
BONUS = {"rfd_gluttons_bib": 2871, "rfd_coldbringers_scepter": 2874}
# The stock +4 enchant by the first secondary (Mastery, Haste, CDH take Haste; Versatility and Proc take Crit).
BONUS_BY_FIRST = {"Crit": 2874, "Haste": 3267, "Mastery": 3267, "CDH": 3267, "Vers": 2874, "Proc": 2874,
                  "Dodge": 2871, "Parry": 2871}
# Two-handers, trinkets, shields never carry a socket; the alters carry none.
NEVER_SOCKETS = {"rfd_second_helping", "rfd_hand_of_the_coldbringer", "rfd_marrow_sucked_femur", "rfd_xcaliboar",
                 "rfd_savage_boars_guard"}
# The primary-less trinket carries secondaries only.
NO_PRIMARY = {"rfd_hand_of_the_coldbringer"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "rfd_gluttons_bib": 15594, "rfd_second_helping": 21567, "rfd_marrow_sucked_femur": 12251,
    "rfd_coldbringers_scepter": 936, "rfd_hand_of_the_coldbringer": 18634,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: Icemetal Barbute's
# Frost resistance goes.
CLEARED: dict[str, dict] = {"rfd_icemetal_barbute": {"frost_res": 0}}
# The caster one-hander below level 60 that takes the 60-100 cell on every tier.
DECLARED_MULTS = {"rfd_coldbringers_scepter": 0.445}
WEAPONS = {"rfd_gluttons_cleaver", "rfd_marrow_sucked_femur", "rfd_xcaliboar", "rfd_coldrage_dagger",
           "rfd_coldbringers_scepter"}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system); the stock DPS is in
# STOCK_WEAPONS for the three alters.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "rfd_gluttons_cleaver": (28.00, 47.95),
    "rfd_marrow_sucked_femur": (33.70, 57.14),
    "rfd_xcaliboar": (35.55, 61.11),
    "rfd_coldrage_dagger": (29.74, 47.95),
    "rfd_coldbringers_scepter": (29.74, 48.00),
}

# Effect items. key -> the item spell's trigger (razorfen_downs_effects.py: the item spell of the family, never a
# payout or a helper spell). The list effects' slice of the `razorfen_downs_items` reservation is 218860-218889.
EFFECT_KEYS = {
    "rfd_gluttons_cleaver": SpellTrigger.ON_EQUIP,
    "rfd_second_helping": SpellTrigger.ON_EQUIP,
    "rfd_coldrage_dagger": SpellTrigger.ON_EQUIP,
    "rfd_hand_of_the_coldbringer": SpellTrigger.USE,
}
# The item spell of each effect: the Cleaver's and the Dagger's melee proc auras, Second Helping's Equip dummy (the
# TAKEN proc) and the Hand's Use (the 3-charge buff). The payouts (Rend 218868, Frostbolt 218870, the meal 218863, the
# lockout 218864, Shatter 218866) are triggered spells, never the item's own.
EFFECT_SPELLS = {
    "rfd_gluttons_cleaver": 218867, "rfd_second_helping": 218862, "rfd_coldrage_dagger": 218869,
    "rfd_hand_of_the_coldbringer": 218865,
}
EFFECT_SPELL_SLICE = range(218860, 218890)
STOCK_EQUIP_SLOTS_BY_KEY = {"rfd_deathchill_armor", "rfd_bonefingers"}
# The two weapons' budget multiplier per tier: the role cell times the 0.7 effect discount.
EFFECT_WEAPON_MULTS: dict[str, dict[str, float]] = {
    # the one-hander's role cell (0.718 on Normal, 0.445 from Heroic up) times 0.7
    "rfd_gluttons_cleaver": {"normal": 0.5026, "heroic": 0.3115, "empowered_1": 0.3115, "empowered_2": 0.3115,
                             "empowered_3": 0.3115},
    "rfd_coldrage_dagger": {"normal": 0.5026, "heroic": 0.3115, "empowered_1": 0.3115, "empowered_2": 0.3115,
                            "empowered_3": 0.3115},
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


class RazorfenDownsWestItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text): the south list included
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 15)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 10)
        self.assertEqual(len(self.decls) - len(bases), 5)  # five new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("rfd_") and not key.startswith(("rfd_hm_", "rfdq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # Ragglesnout (the rare) has no add: three alters only
        self.assertEqual([k for k, (b, s, _) in LIST.items() if b == RAGGLESNOUT and s is None], [])
        # declared boss by boss in kill order (Glutton, Ragglesnout, Amnennar), in this file's table order
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 15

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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree row for row (all 31 rows), and this
        file's names, boss, call, type, slot and stats equal the rows of its three bosses. The docs/ checkout is a
        nested private repo and may be absent (CI): a skip."""
        main = DUNGEONS_DIR / "razorfen-downs-rework.md"
        copy = DUNGEONS_DIR / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/razorfen-downs-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        hub_rows = _table(main, r"^## Loot\s*$", r"^\*\*Hard mode|^## (?!Loot)", 6)
        copy_rows = _table(copy, r"^### Razorfen Downs\s*$", r"^\*\*Hard mode", 6)
        self.assertEqual(len(hub_rows), 31)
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
        no declaration overrides one. No alter changes its slot (X'caliboar stays a two-hander 17, the Cleaver and the
        Dagger one-hand 13, the shield 14)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        for key, inv in (("rfd_gluttons_cleaver", 13), ("rfd_coldrage_dagger", 13), ("rfd_coldbringers_scepter", 13),
                         ("rfd_xcaliboar", 17), ("rfd_marrow_sucked_femur", 17), ("rfd_savage_boars_guard", 14),
                         ("rfd_robes_of_the_lich", 20)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        if not self.written:
            for entry, inv in ((10772, 13), (10761, 13), (10758, 17), (10767, 14), (10762, 20)):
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
        set and no limit category, and only Icemetal Barbute carries a resistance (pinned before the write run only)."""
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
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)
            self.assertEqual(int(row["FlagsExtra"]), 0, key)  # B28: no faction bit
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR[decl.base], key)
            self.assertEqual(int(row["block"]), STOCK_BLOCK.get(decl.base, 0), key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), STOCK_RESISTANCES.get(decl.base, {}).get(column, 0),
                                 f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list: Glutton 42 (Fleshhide Shoulders; the
        Cleaver is 41) and Amnennar 44; required level the item level - 5 for both. Ragglesnout (the rare) has no
        add."""
        for boss in (GLUTTON, AMNENNAR):
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertNotIn(RAGGLESNOUT, BOSS_LEVEL)
        levels = {GLUTTON: (42, 37), AMNENNAR: (44, 39)}
        for boss, (level, required) in levels.items():
            self.assertEqual(_boss_levels(boss), (level, required), boss)
        # Amnennar's stock rows need only 37 (Icemetal Barbute 40): his adds still take 44 / 39, as Mutanus's, Charlga's
        # and Aku'mai's did
        self.assertEqual({e: STOCK_ROWS[e][1] for e in (10761, 10762, 10763, 10764, 10765)},
                         {10761: 37, 10762: 37, 10763: 40, 10764: 37, 10765: 37})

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
        """Every shape the list names exists in the catalog; none of them is the new shape 111 (the south list's
        Carapace of Tuten'kash)."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
                    self.assertLessEqual(by_name[name]["shape_id"], 110, f"{key}: {name}")
        # the three-secondary shapes: Fleshhide Shoulders 44, Robes of the Lich 101
        self.assertEqual({k: d.secondary for k, d in self.decls.items() if d.secondary.count("/") == 2},
                         {"rfd_fleshhide_shoulders": "Crit/Haste/Versatility",
                          "rfd_robes_of_the_lich": "Crit/CDH/Versatility"})
        for name, shape_id in (("Crit/Haste/Versatility", 44), ("Crit/CDH/Versatility", 101), ("Parry/CDH", 99),
                               ("Parry/Versatility (Any)", 83), ("Mastery/CDH", 84), ("CDH/Versatility", 74),
                               ("Crit/Versatility", 32), ("Haste/Mastery", 33), ("Versatility (Solo)", 28),
                               ("Dodge (Solo)", 54), ("Mastery (Solo)", 27), ("Haste (Solo)", 26),
                               ("Crit (Solo)", 25)):
            self.assertEqual(by_name[name]["shape_id"], shape_id, name)
        self.assertEqual(self.decls["rfd_gluttons_bib"].secondary, "Parry/Versatility (Any)")
        self.assertEqual(self.decls["rfd_savage_boars_guard"].secondary, "Parry/CDH")

    def test_secondary_counts(self):
        """The list's secondary split: five items with one secondary (Glutton's Cleaver, Second Helping, X'caliboar,
        Coldrage Dagger, Coldbringer's Scepter), eight with two and two with three (Fleshhide Shoulders, Robes of the
        Lich)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[1]), sorted(("rfd_gluttons_cleaver", "rfd_second_helping", "rfd_xcaliboar",
                                                      "rfd_coldrage_dagger", "rfd_coldbringers_scepter")))
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 5, 2: 8, 3: 2})

    def test_primary_less_trinket(self):
        """Only the Hand of the Coldbringer has no primary (the doc names none): secondaries only, share 0, and no
        tank stat on it."""
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on Strength or Agility tank gear only (the shape rules check the rest): Glutton's
        Bib, Second Helping and Savage Boar's Guard, all Strength."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                self.assertEqual(decl.primary, "Strength (Solo)", key)
        self.assertEqual(tank, {"rfd_gluttons_bib", "rfd_second_helping", "rfd_savage_boars_guard"})

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, trinkets, shields
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.base is not None:
                self.assertIsNone(decl.sockets, key)  # the alters keep their stock shape (the BFD lists)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1], ("Two-hand", "Off-hand", "Trinket"), key)
        # tank gear takes a blue socket, damage and healing gear a red one
        self.assertEqual(SOCKETS["rfd_gluttons_bib"], (B,))
        self.assertEqual(SOCKETS["rfd_coldbringers_scepter"], (R,))
        # exactly one socketed piece for each boss with an add; Ragglesnout (the rare) has none
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
        self.assertEqual(per_boss, {GLUTTON: 1, AMNENNAR: 1})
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
        is Bind on Pickup on every new item and Icemetal Barbute's `frost_res=0`. The shape replaces the dead lines
        (no `extra_stamina`)."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(CLEARED.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
            self.assertNotIn("itemset", columns, key)
            self.assertNotIn("Flags", columns, key)
            self.assertNotIn("AllowableClass", columns, key)  # Plaguerot Sprig's class fix is the south's
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})
        # no unique flag and no set on any built row (the effect items get a limit category, minted at the write run)
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertFalse(int(built.row["Flags"]) & 0x80000, f"{key} {tier}")

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance (Icemetal Barbute's Frost resistance 10 goes), no random
        property or suffix, no class restriction, and no race restriction or FlagsExtra bit (B28: a faction bit would
        lock the item to one side)."""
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
        """This list has no bow, gun, crossbow or wand (the Sprig is the south's): no item sets an ammo type."""
        for key, decl in self.decls.items():
            self.assertNotIn("ammo_type", dict(decl.columns), key)
            self.assertNotEqual(TYPES[key][1], "Ranged", key)

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the caster one-hander (an Intellect primary) takes the 60-100 physical cell on every tier
        mace = self.decls["rfd_coldbringers_scepter"]
        self.assertEqual(mace.primary, "Intellect (Solo)")
        for tier, built in self.built["rfd_coldbringers_scepter"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.445, tier)
        # the bucket-step check accepted every other weapon on its live role cell
        for key in WEAPONS - set(DECLARED_MULTS):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_new_effects(self):
        """The four effect items declare `spells=` naming a `scale="budget"` spell of razorfen_downs_effects.py, in
        the list effects' slice 218860-218889, the item spell of its family (never a helper), every tier's row carrying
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
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in razorfen_downs_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"])), (spell.spell_id, int(trigger)),
                                 f"{key} {tier}")
                self.assertEqual(float(row["spellppmRate_1"]), 0.0, f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({EFFECT_SPELLS[k] for k in EFFECT_KEYS}), 4)  # four different spells
        # the Hand is the one Use (a positive self aura, so the bots press it); the three others are Equip auras
        self.assertEqual({k for k, t in EFFECT_KEYS.items() if t == SpellTrigger.USE}, {"rfd_hand_of_the_coldbringer"})
        # no other tier row of the list has a spell slot (nothing is kept; the two mana regen Equips are absorbed)
        for key, tiers in self.built.items():
            if key in EFFECT_KEYS:
                continue
            for tier, built in tiers.items():
                if key in STOCK_EQUIP_SLOTS_BY_KEY and tier == "normal":
                    continue  # the stock entry keeps its mana regen Equip in the database (the server clears it)
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")

    def test_the_rebuilt_weapon_procs_replace_the_stock_slots(self):
        """Glutton's Cleaver (Rend 18075, 1.7 procs a minute) and Coldrage Dagger (Frostbolt 13439, 3.3 procs a
        minute) lose their stock Chance on hit slot and take the rebuilt spell in its place on every tier; the stock
        spells are never edited (the live rows are pinned before the write run, and neither stock id is a spell this
        repo declares: 13439 is also on Hammer of the Northern Wind, Frost Tiger Blade and Winter's Bite)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key, entry in (("rfd_gluttons_cleaver", 10772), ("rfd_coldrage_dagger", 10761)):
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

    def test_the_mana_regen_equips_fold_into_the_budget(self):
        """Deathchill Armor (Equip 18378, +9 mana per 5 sec) and Bonefingers (Equip 21618, +4 mana per 5 sec) carry a
        stock Equip stat spell: it folds into the budget (`absorbed_spell_slots`, the default; "stock mana regen goes"),
        so every minted tier has the slot cleared (the stock entry, the Normal tier, keeps it in the database and the
        server clears it at boot), no declaration keeps or owns it, and the stock spells (shared with 55 and 81 other
        items) stay untouched. No other stock row of the ten has a spell slot."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key, entry in (("rfd_deathchill_armor", 10764), ("rfd_bonefingers", 10765)):
            stock = STOCK_EQUIP_SLOTS[entry][0]
            self.assertNotIn(stock, spell_ids, key)
            self.assertIsNone(self.decls[key].spells, key)
            self.assertFalse(self.decls[key].keep_spells, key)
            for tier, built in self.built[key].items():
                if tier == "normal":
                    # the stock entry is the Normal tier: it keeps its Equip in the database (the server clears the
                    # absorbed slot at boot, `item_emit`), so the row reads the stock slot
                    self.assertTrue(int(built.row["spellid_1"]) in (0, stock), f"{key} {tier}")
                else:
                    for n in range(1, 6):  # a minted tier has the absorbed slot cleared
                        self.assertEqual(int(built.row[f"spellid_{n}"]), 0, f"{key} {tier}")
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 1, f"{key} {tier}")
        if not self.written:
            for entry, (spell, trigger, ppm) in STOCK_EQUIP_SLOTS.items():
                row = self.rows[entry]
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"])),
                                 (spell, trigger, ppm), entry)
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), entry)
            for entry in STOCK_ENTRIES - set(STOCK_PROC_SLOTS) - set(STOCK_EQUIP_SLOTS):
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)

    def test_the_effect_discount_and_limit_category(self):
        """The four effect items pay 0.7 of their budget on every tier (the weapons their role cell times 0.7) and want
        a shared unique-equipped limit category (the write run mints it): nobody else does (G18 A: no wearer
        dual-wields two Glutton's Cleavers or two Coldrage Daggers, of any tiers)."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECT_KEYS))
        for key in EFFECT_KEYS:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if key in EFFECT_WEAPON_MULTS:  # the weapon's role cell times 0.7
                    self.assertAlmostEqual(mult, EFFECT_WEAPON_MULTS[key][tier], places=4, msg=f"{key} {tier}")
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
        # armor, trinkets and the cloak carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Strength on an Agility piece, Agility on a Strength plate head, Intellect on a
        Spirit piece, Strength on mail Agility) are not on any built row: each built row carries exactly the new
        shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("rfd_gluttons_cleaver", {"Agi", "Vers"}),
                            ("rfd_fleshhide_shoulders", {"Agi", "Crit", "Haste", "Vers"}),  # Strength goes
                            ("rfd_xcaliboar", {"Str", "Mastery"}),
                            ("rfd_savage_boars_guard", {"Str", "Parry", "CDH"}),
                            ("rfd_boar_champions_belt", {"Agi", "Mastery", "CDH"}),  # Strength goes
                            ("rfd_coldrage_dagger", {"Agi", "Haste"}),
                            ("rfd_robes_of_the_lich", {"Int", "Crit", "Vers", "CDH"}),
                            ("rfd_icemetal_barbute", {"Str", "Crit", "Vers"}),  # Agility goes
                            ("rfd_deathchill_armor", {"Int", "Vers", "CDH"}),
                            ("rfd_bonefingers", {"Spi", "Haste", "Mastery"})):  # Intellect goes
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Str", self.built["rfd_fleshhide_shoulders"][tier].stats, tier)
            self.assertNotIn("Str", self.built["rfd_boar_champions_belt"][tier].stats, tier)
            self.assertNotIn("Agi", self.built["rfd_icemetal_barbute"][tier].stats, tier)
            self.assertNotIn("Int", self.built["rfd_bonefingers"][tier].stats, tier)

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
                # Coldbringer's Scepter (the 0.445 caster cell): a handful of stat points is rounded per line and the
                # weapon's Spell Power line carries most of the budget, so Intellect reads 4 on Normal and 3 on Heroic.
                # The total (lines plus Spell Power) must still grow tier by tier: a finding in the report.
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
        stock item of the doc's type, never another declaration's donor or stock entry (the south list's included), one
        of this dungeon's 18 stock entries, nor a crafted set look donor (`lib/crafting_sets_data.py`); and, when the
        docs are present, nobody the unbuilt Razorfen Downs, Maraudon, T1 raid loot or T1 raid set designs name (the two
        BWL ids on the T2 donor checklist, 19339 and 19342, included). Not a named boss drop of Maraudon (map 349) or
        Sunken Temple (map 109): checked live by the author, in the report. The visuals are unverified offline. Stats
        only: the donor's Equip spell is not copied (a new item copies the look columns, not spells)."""
        self.assertEqual(len(DONORS), 5)
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
        self.assertEqual(len(set(DONORS.values())), 5)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & ALL_STOCK_18)
        self.assertFalse(set(DONORS.values()) & {19339, 19342})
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
