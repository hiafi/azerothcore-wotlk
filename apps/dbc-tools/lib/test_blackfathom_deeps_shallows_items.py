"""
The Blackfathom Deeps shallows boss list items (gear stage BFDG-LIST-S): source/items/blackfathom_deeps_shallows.py.

Checks:
  - the list: 21 items on the dungeon ladder, keys `bfd_` (the hard mode items are `bfd_hm_` and the quest rewards
    `bfdq_`, other files; this test selects its own keys, never a prefix, because the depths list shares it), one
    declaration per stock entry (7 `base=` items, 14 new), the bosses' counts (Baron Aquanis 4, Ghamoo-ra 5, Lady
    Sarevess 6, Gelihast 6), declared in the HANDOFF table's order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/blackfathom-deeps-rework.md
    ## Loot "Loot list" names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present
    (set BLACKFATHOM_DEEPS_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's table and the loot
    copy docs/dungeons/dungeon-loot-vanilla.md "### Blackfathom Deeps" are parsed: the two agree row for row (46 rows,
    15 alters and 31 adds) and this file's 21 rows equal this file's tables (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5 (Baron Aquanis's four at 25 / 20: QUESTIONS G1 A, ruled by the user 2026-12-11); a stock item keeps
    its stock level and required level (pinned from a live read, 2026-12-11, before the write run); Normal is Rare,
    Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists, except the one the integration work package adds (shape 110, Haste/CDH/
    Versatility, Oracle's Tidewrap): that item is checked at the declaration until the shape lands and everywhere once
    it has;
  - jewelry carries secondaries only, the socket picks, new items Bind on Pickup with a look, the cleared and kept
    stock columns, the declared multipliers, the weapons' speed and DPS, the bow's ammo;
  - the effects: Geyser Stone, Puffer Bladder and the Darkwater Talwar name their spell of blackfathom_deeps_effects.py
    on every tier, pay the 0.7 discount and have a shared unique-equipped limit category; the Talwar's stock Chance on
    hit 16408 and the Reef Axe's Equip 9331 are not on any tier;
  - the stock spell slots, the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Every check passes before and after the write run (RB-109): stock values are pinned only while the live rows are
unwritten, names exclude the entries the lock holds for this file's keys, and nothing reads a minted id.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_shallows_items.py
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

DOCS_DIR = Path(os.environ.get("BLACKFATHOM_DEEPS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC_DUNGEONS = DOCS_DIR / "dungeons"
R, B = Socket.RED, Socket.BLUE

BARON, GHAMOORA, SAREVESS, GELIHAST = "Baron Aquanis", "Ghamoo-ra", "Lady Sarevess", "Gelihast"
BOSS_COUNT = {BARON: 4, GHAMOORA: 5, SAREVESS: 6, GELIHAST: 6}
BOSS_ORDER = [BARON, GHAMOORA, SAREVESS, GELIHAST]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-11), required level the item level - 5. Baron Aquanis has no stock item: G1 A (user 2026-12-11), the nearest
# stocked boss on the route, Ghamoo-ra's 25 / 20. A G1 B / C change is one line in
# source/items/blackfathom_deeps_shallows.py and one here.
BOSS_LEVEL = {BARON: 25, GHAMOORA: 25, SAREVESS: 27, GELIHAST: 28}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "bfd_swellwater_mantle": (BARON, None, "Int Haste Mastery"),
    "bfd_stepping_stone_treads": (BARON, None, "Agi Haste Vers"),
    "bfd_floodtide_legguards": (BARON, None, "Str Crit Mastery"),
    "bfd_barons_frozen_signet": (BARON, None, "Crit Haste"),
    "bfd_tortoise_armor": (GHAMOORA, 6907, "Agi Vers Mastery"),
    "bfd_ghamooras_bind": (GHAMOORA, 6908, "Int Crit Vers"),
    "bfd_snappers_shellguard": (GHAMOORA, None, "Str Block Mastery"),
    "bfd_spinshell_pauldrons": (GHAMOORA, None, "Str Dodge Vers"),
    "bfd_geyser_stone": (GHAMOORA, None, "Int Haste"),
    "bfd_naga_battle_gloves": (SAREVESS, 888, "Agi Crit Haste"),
    "bfd_naga_heartpiercer": (SAREVESS, 3078, "Agi Crit"),
    "bfd_darkwater_talwar": (SAREVESS, 11121, "Str Haste Vers"),
    "bfd_sea_witchs_diadem": (SAREVESS, None, "Int Crit Proc"),
    "bfd_chilled_scale_leggings": (SAREVESS, None, "Int Haste CDH"),
    "bfd_stormfork_wand": (SAREVESS, None, "Int Proc"),
    "bfd_reef_axe": (GELIHAST, 6905, "Str Crit Mastery"),
    "bfd_algae_fists": (GELIHAST, 6906, "Agi Haste Mastery"),
    "bfd_netcord_belt": (GELIHAST, None, "Str Crit Vers"),
    "bfd_oracles_tidewrap": (GELIHAST, None, "Spi Haste CDH Vers"),
    "bfd_murloc_chieftains_spear": (GELIHAST, None, "Agi Haste Proc"),
    "bfd_puffer_bladder": (GELIHAST, None, "Agi Crit"),
}
NAMES = {
    "bfd_swellwater_mantle": "Swellwater Mantle",
    "bfd_stepping_stone_treads": "Stepping Stone Treads",
    "bfd_floodtide_legguards": "Floodtide Legguards",
    "bfd_barons_frozen_signet": "Baron's Frozen Signet",
    "bfd_tortoise_armor": "Tortoise Armor",
    "bfd_ghamooras_bind": "Ghamoo-ra's Bind",
    "bfd_snappers_shellguard": "Snapper's Shellguard",
    "bfd_spinshell_pauldrons": "Spinshell Pauldrons",
    "bfd_geyser_stone": "Geyser Stone",
    "bfd_naga_battle_gloves": "Naga Battle Gloves",
    "bfd_naga_heartpiercer": "Naga Heartpiercer",
    "bfd_darkwater_talwar": "Darkwater Talwar",
    "bfd_sea_witchs_diadem": "Sea Witch's Diadem",
    "bfd_chilled_scale_leggings": "Chilled Scale Leggings",
    "bfd_stormfork_wand": "Stormfork Wand",
    "bfd_reef_axe": "Reef Axe",
    "bfd_algae_fists": "Algae Fists",
    "bfd_netcord_belt": "Netcord Belt",
    "bfd_oracles_tidewrap": "Oracle's Tidewrap",
    "bfd_murloc_chieftains_spear": "Murloc Chieftain's Spear",
    "bfd_puffer_bladder": "Puffer Bladder",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "bfd_swellwater_mantle": ("Cloth", "Shoulder"),
    "bfd_stepping_stone_treads": ("Leather", "Feet"),
    "bfd_floodtide_legguards": ("Plate", "Legs"),
    "bfd_barons_frozen_signet": ("Ring", "Finger"),
    "bfd_tortoise_armor": ("Mail", "Chest"),
    "bfd_ghamooras_bind": ("Cloth", "Waist"),
    "bfd_snappers_shellguard": ("Shield", "Off-hand"),
    "bfd_spinshell_pauldrons": ("Plate", "Shoulder"),
    "bfd_geyser_stone": ("Trinket", "Trinket"),
    "bfd_naga_battle_gloves": ("Leather", "Hands"),
    "bfd_naga_heartpiercer": ("Bow", "Ranged"),
    "bfd_darkwater_talwar": ("Sword", "One-hand"),
    "bfd_sea_witchs_diadem": ("Cloth", "Head"),
    "bfd_chilled_scale_leggings": ("Mail", "Legs"),
    "bfd_stormfork_wand": ("Wand", "Ranged"),
    "bfd_reef_axe": ("Axe", "Two-hand"),
    "bfd_algae_fists": ("Mail", "Hands"),
    "bfd_netcord_belt": ("Plate", "Waist"),
    "bfd_oracles_tidewrap": ("Leather", "Chest"),
    "bfd_murloc_chieftains_spear": ("Polearm", "Two-hand"),
    "bfd_puffer_bladder": ("Trinket", "Trinket"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Cloth", "Shoulder"): {(4, 1, 3)}, ("Cloth", "Waist"): {(4, 1, 6)}, ("Cloth", "Head"): {(4, 1, 1)},
    ("Leather", "Feet"): {(4, 2, 8)}, ("Leather", "Hands"): {(4, 2, 10)}, ("Leather", "Chest"): {(4, 2, 5), (4, 2, 20)},
    ("Mail", "Chest"): {(4, 3, 5), (4, 3, 20)}, ("Mail", "Legs"): {(4, 3, 7)}, ("Mail", "Hands"): {(4, 3, 10)},
    ("Plate", "Legs"): {(4, 4, 7)}, ("Plate", "Shoulder"): {(4, 4, 3)}, ("Plate", "Waist"): {(4, 4, 6)},
    ("Ring", "Finger"): {(4, 0, 11)}, ("Trinket", "Trinket"): {(4, 0, 12)}, ("Shield", "Off-hand"): {(4, 6, 14)},
    ("Bow", "Ranged"): {(2, 2, 15)}, ("Wand", "Ranged"): {(2, 19, 26)}, ("Sword", "One-hand"): {(2, 7, 13)},
    ("Axe", "Two-hand"): {(2, 1, 17)}, ("Polearm", "Two-hand"): {(2, 6, 17)},
}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Baron Aquanis": BARON, "Ghamoo-ra": GHAMOORA, "Lady Sarevess": SAREVESS, "Gelihast": GELIHAST}
# The other four bosses' rows are blackfathom_deeps_depths.py's (counted, never compared here).
DEPTHS_BOSSES = ("Lorgus Jett", "Twilight Lord Kelris", "Old Serra'kis", "Aku'mai")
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

# The one declaration whose shape does not exist yet: the integration work package adds shape 110 (Haste/CDH/
# Versatility, kind 1, Even, stats 36, 24, 23, no rule) in rev_blackfathom_deeps_gear_shapes.sql. Until then it is not
# materialized.
PENDING_SHAPES = {"bfd_oracles_tidewrap": "Haste/CDH/Versatility"}
PENDING_SHAPE_ID = 110
PENDING_SHAPE_STATS = [36, 24, 23]

# The 7 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# This list's own 15 stock entries (7 here, 8 in the depths list): never a look donor (HANDOFF 3.3 rule d).
ALL_STOCK_15 = STOCK_ENTRIES | {1155, 6903, 6901, 6902, 6904, 6909, 6910, 6911}
# The live stock rows, read 2026-12-11 (HANDOFF 1.3): (item level, required level, quality). All Rare.
STOCK_ROWS = {6907: (25, 20, 3), 6908: (25, 20, 3), 888: (27, 22, 3), 3078: (26, 21, 3), 11121: (26, 21, 3),
              6905: (27, 22, 3), 6906: (28, 23, 3)}
# The stock Flags column: all 0 (no unique flag), nothing to keep.
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    6907: ((7, 6),), 6908: ((5, 3), (45, 6), (7, 8)), 888: ((3, 6), (4, 3), (7, 8)), 3078: ((3, 2), (7, 6)),
    11121: ((4, 4), (7, 6)), 6905: ((7, 10),), 6906: ((4, 9), (7, 8)),
}
# armor and block of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries
# over by accident)
STOCK_ARMOR = {6907: 311, 6908: 21, 888: 56, 3078: 0, 11121: 0, 6905: 0, 6906: 116}
# the stock weapons' speed (ms) and damage range: the speeds stay on every tier; the stock DPS is the report's baseline
STOCK_DELAY = {3078: 1800, 11121: 2200, 6905: 3300}
STOCK_DAMAGE = {3078: (21.0042, 39.0078), 11121: (25.5486, 47.4474), 6905: (59.0, 89.0)}
# Stock spell slots: (slot, spell id, trigger, procs per minute) per entry from the live rows. The Talwar's Chance on
# hit 16408 (Shadow Bolt, 1 per minute) is replaced by the rebuilt spell (G5 A); the Reef Axe's Equip 9331 (Attack Power
# 20, shared by about 60 stock items) is absorbed (the item drops its slot).
STOCK_SPELLS = {11121: ((1, 16408, 2, 1.0),), 6905: ((1, 9331, 1, 0.0),)}

# One socketed standalone piece per boss, Baron Aquanis included (the doc names none: designer questions). The first
# socket is red, blue on tank gear; the bonuses are stock +4 ratings (2874 Crit, 2871 Dodge) by the item's first
# secondary.
SOCKETS = {
    "bfd_floodtide_legguards": (R,),    # Baron Aquanis, Plate Strength legs (Crit first)
    "bfd_spinshell_pauldrons": (B,),    # Ghamoo-ra, Plate Tank shoulder (Dodge first)
    "bfd_sea_witchs_diadem": (R,),      # Lady Sarevess, Cloth Intellect head (Crit first)
    "bfd_netcord_belt": (R,),           # Gelihast, Plate Strength waist (Crit first)
}
BONUS = {"bfd_floodtide_legguards": 2874, "bfd_spinshell_pauldrons": 2871, "bfd_sea_witchs_diadem": 2874,
         "bfd_netcord_belt": 2874}
TANK_SOCKETS = {"bfd_spinshell_pauldrons"}
# Two-handers, trinkets, jewelry, shields, ranged weapons, the wand and the rest never carry a socket.
NEVER_SOCKETS = {key for key in LIST if key not in SOCKETS}
# Jewelry (ring, neck) carries secondaries only.
JEWELRY = {"bfd_barons_frozen_signet"}
NO_PRIMARY = JEWELRY
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "bfd_swellwater_mantle": 14186, "bfd_stepping_stone_treads": 15330, "bfd_floodtide_legguards": 14850,
    "bfd_barons_frozen_signet": 7426, "bfd_snappers_shellguard": 2021, "bfd_spinshell_pauldrons": 10245,
    "bfd_geyser_stone": 3789, "bfd_sea_witchs_diadem": 10288, "bfd_chilled_scale_leggings": 3048,
    "bfd_stormfork_wand": 13062, "bfd_netcord_belt": 14856, "bfd_oracles_tidewrap": 6197,
    "bfd_murloc_chieftains_spear": 1406, "bfd_puffer_bladder": 21566,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: the bow has no ammo.
EXTRA_COLUMNS = {"bfd_naga_heartpiercer": {"ammo_type": 0}}
# The multipliers a declaration sets: the bow below level 60 takes the 60-100 cell on every tier (the bucket-step check
# refuses the 1-59 cell's step to Heroic).
DECLARED_MULTS = {"bfd_naga_heartpiercer": 0.405}
# The unbuilt designs' docs (HANDOFF 3.3 rule b): no donor is named in them.
UNBUILT_DESIGN_DOCS = ("razorfen-downs-rework.md", "maraudon-rework.md", "raid-loot-t1.md", "raid-sets-t1.md")

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system), against the stock DPS of the
# alters (Naga Heartpiercer 16.7, Darkwater Talwar 16.6, Reef Axe 22.4). The new polearm and wand have no stock row.
# Measured 2026-12-11 with the cells lock as it stood.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "bfd_naga_heartpiercer": (19.17, 57.14),
    "bfd_darkwater_talwar": (16.67, 47.95),
    "bfd_stormfork_wand": (17.76, 45.71),
    "bfd_reef_axe": (23.43, 61.11),
    "bfd_murloc_chieftains_spear": (24.16, 61.11),
}
WEAPONS = set(BUILT_DPS)

# Effect items. key -> the item spell's trigger (blackfathom_deeps_effects.py: the item spell, never a helper it casts).
# The list effects' slice of the `blackfathom_deeps_items` reservation is 218760-218799.
EFFECT_KEYS = {
    "bfd_geyser_stone": SpellTrigger.ON_EQUIP,
    "bfd_puffer_bladder": SpellTrigger.USE,
    "bfd_darkwater_talwar": SpellTrigger.ON_EQUIP,
}
EFFECT_SPELL_SLICE = range(218760, 218800)
# Geyser Stone 218760 (-> the Geyser heal 218761), Throw Pufferfish 218764 (the Use; the burst 218765 is cast by the
# script), Darkwater Talwar 218762 (-> the Shadow Bolt 218763): all `scale="budget"` (blackfathom_deeps_effects.py)
EFFECT_SPELLS = {"bfd_geyser_stone": 218760, "bfd_puffer_bladder": 218764, "bfd_darkwater_talwar": 218762}
EFFECT_SCALE = {"bfd_geyser_stone": "budget", "bfd_puffer_bladder": "budget", "bfd_darkwater_talwar": "budget"}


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
    (`ResolvedTier.spells` stays None: the declaration's spell). Ids are synthetic, so nothing here depends on the lock
    or on the write state."""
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


class BlackfathomDeepsShallowsItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.shapes = _shape_catalog()
        # An item whose shape the integration work package has not added yet is not materialized (module docstring).
        cls.resolvable = {k: d for k, d in cls.decls.items()
                          if all(name is None or name in cls.shapes for name in (d.primary, d.secondary))}
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.resolvable)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text)
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 21)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 7)
        self.assertEqual(len(self.decls) - len(bases), 14)  # fourteen new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("bfd_") and not key.startswith(("bfd_hm_", "bfdq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared in the HANDOFF table's order: Baron Aquanis, Ghamoo-ra, Lady Sarevess, Gelihast
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)
        # Baron Aquanis has no stock item (G1 A): four new items and nothing else
        self.assertEqual({k for k, (b, s, _) in LIST.items() if b == BARON and s is not None}, set())

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 21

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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree on all 46 rows (15 alters, 31 adds), and
        this file's 21 rows equal this file's tables (names, boss, call, type, slot, stats). The docs/ checkout is a
        nested private repo and may be absent (CI): a skip."""
        main = DOC_DUNGEONS / "blackfathom-deeps-rework.md"
        copy = DOC_DUNGEONS / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/blackfathom-deeps-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        parsed, copied = {}, {}
        for table, start in ((parsed, (main, r"^### Loot list", r"^\*\*Hard mode")),
                             (copied, (copy, r"^### Blackfathom Deeps\s*$", r"^\*\*Hard mode"))):
            for cells in _table(*start, 6):
                boss, item, call, kind, slot, stats = cells[:6]
                table[item.strip("*")] = (boss, call, kind, slot, _short(stats))
        self.assertEqual(parsed, copied)  # the two docs agree on every row
        self.assertEqual(len(parsed), 46)
        calls = [call for _, call, *_ in parsed.values()]
        self.assertEqual((calls.count("Alter"), calls.count("Add")), (15, 31))
        mine = {name: row for name, row in parsed.items() if row[0] in DOC_BOSS}
        self.assertEqual(set(mine), set(by_name))
        self.assertEqual(len(parsed) - len(mine), 25)  # the depths' rows
        self.assertTrue({row[0] for name, row in parsed.items() if name not in mine} <= set(DEPTHS_BOSSES))
        for name, (boss, call, kind, slot, stats) in mine.items():
            key = by_name[name]
            self.assertEqual(DOC_BOSS[boss], LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. The Darkwater Talwar stays a one-hand sword, the Naga Heartpiercer a bow."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        self.assertEqual(int(self.rows[11121]["InventoryType"]), 13)  # a one-hand sword
        self.assertEqual(int(self.rows[3078]["InventoryType"]), 15)  # a bow
        self.assertEqual(int(self.rows[6905]["InventoryType"]), 17)  # a two-hand axe
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                want = int(self.rows[self.decls[key].base or self.decls[key].like]["InventoryType"])
                self.assertEqual(int(built.row["InventoryType"]), want, f"{key} {tier}")

    def test_stock_names(self):
        """A stock entry's live name is the doc's; a new item's name is free in the live item_template (the entries the
        write run mints for this file's own keys excluded: after it they are live under their own names)."""
        entries = _lock_entries()
        names = {row["name"] for entry, row in self.rows.items() if entry not in entries}
        for key, decl in self.decls.items():
            if decl.base is not None:
                self.assertEqual(self.rows[decl.base]["name"], NAMES[key], key)
            else:
                self.assertNotIn(NAMES[key], names, key)
        self.assertEqual(len(set(NAMES.values())), 21)

    # --- levels ---------------------------------------------------------------------------------------------------

    def test_new_items(self):
        for key, decl in self.decls.items():
            if decl.base is not None:
                continue
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # a new boss item binds on pickup
            self.assertIsNotNone(decl.like, key)
            self.assertEqual(decl.name, NAMES[key], key)
            self.assertEqual(decl.ilvl, BOSS_LEVEL[LIST[key][0]], key)  # the boss's highest stock level
            self.assertEqual(decl.quality, Quality.RARE, key)  # Rare on Normal, never Uncommon or Epic
            self.assertIsNone(decl.required_level, key)  # the DSL default, item level - 5

    def test_stock_levels(self):
        """A stock item keeps its stock level and required level, so no declaration sets a level; the stock rows are
        Rare, Bind on Pickup, with no suffix, no random property, no resistance, no class restriction, no limit category
        and no set (pre-write only: the write run rewrites the live rows)."""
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
                continue
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["RandomProperty"]), 0, key)
            self.assertEqual(int(row["itemset"]), 0, key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR[decl.base], key)
            self.assertEqual(int(row["block"]), 0, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list (Ghamoo-ra 25, Lady Sarevess 27, Gelihast
        28); required level the item level - 5. Baron Aquanis has no stock item: G1 A, 25 / 20 (Ghamoo-ra's, the nearest
        stocked boss on the route)."""
        for boss in (GHAMOORA, SAREVESS, GELIHAST):
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertEqual({s for _, (b, s, _) in LIST.items() if b == BARON}, {None})  # no stock item
        self.assertEqual(_boss_levels(BARON), (25, 20))
        self.assertEqual(_boss_levels(GHAMOORA), (25, 20))
        self.assertEqual(_boss_levels(SAREVESS), (27, 22))
        self.assertEqual(_boss_levels(GELIHAST), (28, 23))
        # every stock row of this list follows "required = item level - 5"
        for entry, (level, required, _) in STOCK_ROWS.items():
            self.assertEqual(required, level - REQUIRED_GAP, entry)

    def test_resolved_levels(self):
        """Each tier row: Normal at the rule's level (item level and required level) and Rare (Epic never on Normal);
        Heroic 66 and the three empowered steps Epic at required level 60; Bind on Pickup on every tier."""
        for key, decl in self.resolvable.items():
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
        # Baron Aquanis's four (G1 A)
        for key, (boss, _, _) in LIST.items():
            if boss == BARON and key in self.built:
                row = self.built[key]["normal"].row
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"])), (25, 20), key)

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog, except Haste/CDH/Versatility (shape 110, Oracle's
        Tidewrap), which the integration work package adds in rev_blackfathom_deeps_gear_shapes.sql: until it lands only
        that declaration is unresolvable, and once it is there it is shape 110 with stats Haste, CDH, Versatility."""
        missing = {}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None and name not in self.shapes:
                    missing[key] = name
        self.assertTrue(set(missing) <= set(PENDING_SHAPES), missing)
        self.assertTrue(all(PENDING_SHAPES[k] == name for k, name in missing.items()), missing)
        for key, name in PENDING_SHAPES.items():
            self.assertEqual(self.decls[key].secondary, name)
            if name in self.shapes:
                self.assertEqual(self.shapes[name]["shape_id"], PENDING_SHAPE_ID)
                self.assertEqual(list(self.shapes[name]["stats"]), PENDING_SHAPE_STATS)
                self.assertIn(key, self.built)  # materialized once the shape exists
            else:
                self.assertNotIn(key, self.built)
        # the shapes the list names that must stay exactly as they are
        want = {"Haste/Mastery": 33, "Haste/Versatility": 35, "Crit/Mastery": 30, "Crit/Haste": 29,
                "Mastery/Versatility": 36, "Crit/Versatility": 32, "Crit/Proc": 39, "Haste/CDH": 38, "Haste/Proc": 40,
                "Block/Mastery": 93, "Dodge/Versatility": 87}
        for name, shape_id in want.items():
            self.assertEqual(self.shapes[name]["shape_id"], shape_id, name)
        self.assertEqual(self.decls["bfd_snappers_shellguard"].secondary, "Block/Mastery")  # the tank shield, 93
        self.assertEqual(self.decls["bfd_spinshell_pauldrons"].secondary, "Dodge/Versatility")  # Plate Tank, 87
        # the doc says Versatility, Mastery; the catalog's pair is Mastery/Versatility (the same two stats)
        self.assertEqual(self.decls["bfd_tortoise_armor"].secondary, "Mastery/Versatility")

    def test_secondary_counts(self):
        """The list's secondary split: four items with one secondary (the trinkets, the bow and the wand), sixteen with
        two and one with three (Oracle's Tidewrap)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 4, 2: 16, 3: 1})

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
        # the healer trinket leads with Intellect (the healer trinket rule), the other trinket with Agility
        self.assertEqual(self.decls["bfd_geyser_stone"].primary, "Intellect (Solo)")
        self.assertEqual(self.decls["bfd_puffer_bladder"].primary, "Agility (Solo)")

    def test_tank_pieces(self):
        """Dodge goes on tank gear only (Spinshell Pauldrons, Strength plate) and Block on the Strength shield; no Parry
        is on this list; Strength sits on plate and the shield, Agility on mail and leather, no Strength on mail."""
        dodge, block = set(), set()
        for key, decl in self.decls.items():
            self.assertNotRegex(decl.secondary, r"Parry", key)
            if re.search(r"Dodge", decl.secondary):
                dodge.add(key)
            if re.search(r"Block", decl.secondary):
                block.add(key)
        self.assertEqual(dodge, {"bfd_spinshell_pauldrons"})
        self.assertEqual(block, {"bfd_snappers_shellguard"})
        self.assertEqual(self.decls["bfd_spinshell_pauldrons"].primary, "Strength (Solo)")
        self.assertEqual(self.decls["bfd_snappers_shellguard"].primary, "Strength (Solo)")
        for key in ("bfd_floodtide_legguards", "bfd_netcord_belt"):  # Strength on plate, never Intellect or Spirit
            self.assertEqual(self.decls[key].primary, "Strength (Solo)", key)
        self.assertEqual(self.decls["bfd_algae_fists"].primary, "Agility (Solo)")  # Agility on mail, no Strength
        self.assertEqual(self.decls["bfd_tortoise_armor"].primary, "Agility (Solo)")

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, trinkets, jewelry, shield, ranged, alters
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1],
                                 ("Two-hand", "Off-hand", "Ranged", "Trinket", "Finger", "Neck"), key)
        # exactly one socketed piece per boss, Baron Aquanis included
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
        self.assertEqual(per_boss, {BARON: 1, GHAMOORA: 1, SAREVESS: 1, GELIHAST: 1})
        for key, sockets in SOCKETS.items():  # the tank piece is blue, the damage and healing pieces red
            self.assertEqual(sockets, (B,) if key in TANK_SOCKETS else (R,), key)
        # the bonus is the item's first secondary's enchant (Dodge 2871, Crit 2874)
        self.assertEqual(self.decls["bfd_spinshell_pauldrons"].secondary.split("/")[0], "Dodge")
        for key in ("bfd_floodtide_legguards", "bfd_sea_witchs_diadem", "bfd_netcord_belt"):
            self.assertEqual(self.decls[key].secondary.split("/")[0], "Crit", key)
        # the built rows: no socket on the Normal tier, the pick's color and bonus from Heroic up
        for key in self.built:
            for tier, built in self.built[key].items():
                colors = tuple(int(built.row[f"socketColor_{n}"]) for n in (1, 2, 3))
                if key in SOCKETS and tier != "normal":
                    self.assertEqual(colors, (int(SOCKETS[key][0]), 0, 0), f"{key} {tier}")
                    self.assertEqual(int(built.row["socketBonus"]), BONUS[key], f"{key} {tier}")
                else:
                    self.assertEqual(colors, (0, 0, 0), f"{key} {tier}")

    def test_column_edits(self):
        """The list changes no stock entry's class, subclass or slot, and clears no stock column: the only columns a
        declaration sets are Bind on Pickup (every new item) and the Naga Heartpiercer's no ammo. The zero item set and
        zero Flags of the stock rows are not declared."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(EXTRA_COLUMNS.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
            self.assertNotIn("itemset", columns, key)
            self.assertNotIn("Flags", columns, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})
        self.assertEqual({k: d.keep_spells for k, d in self.decls.items() if d.keep_spells}, {})  # nothing is kept

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix, no class restriction and no
        item set (the tracker: no sets), and no stock flag (the stock rows had none)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")  # no class restriction
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertFalse(int(built.row["Flags"]) & 0x80000, f"{key} {tier}")  # the stock rows carried no flag
                self.assertAlmostEqual(float(built.breakdown["set_discount"]), 1.0, msg=f"{key} {tier}")

    def test_ranged_weapons_have_no_ammo(self):
        """The Naga Heartpiercer declares ammo_type NO_AMMO and every tier keeps it; the wand's donor has none and
        nothing sets one; no other item carries an ammo type."""
        self.assertEqual({k for k, t in TYPES.items() if t[1] == "Ranged"},
                         {"bfd_naga_heartpiercer", "bfd_stormfork_wand"})
        self.assertEqual(dict(self.decls["bfd_naga_heartpiercer"].columns).get("ammo_type"), 0)
        self.assertNotIn("ammo_type", dict(self.decls["bfd_stormfork_wand"].columns))
        self.assertEqual(int(self.rows[self.decls["bfd_stormfork_wand"].like].get("ammo_type") or 0), 0)
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row.get("ammo_type") or 0), 0, f"{key} {tier}")

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        self.assertEqual({k: d.extra_dps for k, d in self.decls.items() if d.extra_dps is not None}, {})
        # the bow (InventoryType 15) takes the 60-100 bow cell on every tier
        for tier, built in self.built["bfd_naga_heartpiercer"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.405, tier)
        # no other weapon or shield declares one: the two-hand axe, the polearm, the one-hand sword, the wand and the
        # shield keep the cells the bucket-step check accepts
        for key in ("bfd_reef_axe", "bfd_murloc_chieftains_spear", "bfd_darkwater_talwar", "bfd_stormfork_wand",
                    "bfd_snappers_shellguard"):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)

    def test_role_cells_are_frozen(self):
        """Every weapon-tier role cell this list reads is in the cells lock already (no new line for INT to append) and
        no weapon fell back to the live physical cell."""
        self.assertEqual(self.cells.physical.fallbacks, {})
        self.assertEqual(self.cells.appended, {})

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock row's or the donor's, the Heroic
        tier reads more than the Normal one, none is zero, and the built DPS is pinned (against the stock DPS the three
        alters have today: 16.7, 16.6, 22.4)."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(weapons, WEAPONS)
        for key in weapons:
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            if decl.base is not None:
                self.assertEqual(int(normal.row["delay"]), int(self.rows[decl.base]["delay"]), key)
                if decl.base in STOCK_DELAY:
                    self.assertEqual(int(normal.row["delay"]), STOCK_DELAY[decl.base], key)
            else:
                self.assertEqual(int(normal.row["delay"]), int(self.rows[decl.like]["delay"]), key)
            self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
            self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        # against the stock weapons (pre-write, the live rows are the stock rows): the Normal tier keeps the stock DPS
        # within the report's tolerance
        if not self.written:
            for entry, (low, high) in STOCK_DAMAGE.items():
                stock_dps = (low + high) / 2 / (STOCK_DELAY[entry] / 1000)
                key = next(k for k, d in self.decls.items() if d.base == entry)
                self.assertAlmostEqual(self.built[key]["normal"].dps, stock_dps, delta=4.0, msg=key)
        # armor, shields and jewelry carry no weapon fields
        for key in set(self.built) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Spell Power, flat Strength on leather or mail and the like) are not on any built
        row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("bfd_tortoise_armor", {"Agi", "Vers", "Mastery"}),  # Stamina only today
                            ("bfd_ghamooras_bind", {"Int", "Crit", "Vers"}),  # Spell Power goes
                            ("bfd_naga_battle_gloves", {"Agi", "Crit", "Haste"}),  # Strength goes
                            ("bfd_algae_fists", {"Agi", "Haste", "Mastery"}),  # Strength goes
                            ("bfd_reef_axe", {"Str", "Crit", "Mastery"})):  # the Attack Power slot goes
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Str", self.built["bfd_naga_battle_gloves"][tier].stats, tier)
            self.assertNotIn("Str", self.built["bfd_algae_fists"][tier].stats, tier)
            self.assertNotIn("SP", self.built["bfd_ghamooras_bind"][tier].stats, tier)

    # --- the stock spell slots, the effects -----------------------------------------------------------------------

    def test_the_stock_spell_slots(self):
        """Five of the seven stock rows have no spell slot; the Darkwater Talwar's Chance on hit 16408 is replaced by
        the rebuilt spell (`spells=`, never `keep_spells`) and the Reef Axe's Equip 9331 is absorbed (the item drops its
        slot): neither stock spell is on any tier. The stock spells themselves are never edited here."""
        if not self.written:
            for entry in STOCK_ENTRIES:
                row = self.rows[entry]
                got = tuple((n, int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"]),
                             round(float(row[f"spellppmRate_{n}"]), 1)) for n in range(1, 6)
                            if int(row[f"spellid_{n}"]))
                self.assertEqual(got, STOCK_SPELLS.get(entry, ()), entry)
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())  # nothing is kept
        stock_ids = {16408, 9331}
        for key, decl in self.decls.items():
            if key not in self.built:
                continue
            for tier, built in self.built[key].items():
                ids = {int(built.row[f"spellid_{n}"]) for n in range(1, 6)}
                if key == "bfd_reef_axe" and tier == "normal":
                    # the stock entry keeps the Equip in the database (the server clears an absorbed slot at boot,
                    # lib/item_emit.py "Spells"): only the minted tiers carry the cleared row
                    continue
                self.assertFalse(ids & stock_ids, f"{key} {tier}")  # no stock spell on any tier
                if key not in EFFECT_KEYS:
                    self.assertEqual(ids, {0}, f"{key} {tier}")  # no spell at all on the other eighteen
        # the Reef Axe's absorbed slot, the Talwar's replaced slot
        self.assertIsNone(self.decls["bfd_reef_axe"].spells)
        for tier, built in self.built["bfd_reef_axe"].items():
            self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 1, tier)
        # the Talwar's declaration replaces the stock spell with its own
        self.assertIsNotNone(self.decls["bfd_darkwater_talwar"].spells)
        self.assertNotEqual(self.decls["bfd_darkwater_talwar"].spells[0].spell_id, 16408)

    def test_the_new_effects(self):
        """The three effect items declare `spells=` naming a spell of blackfathom_deeps_effects.py in the list slice
        218760-218799, the item spell of its family (never a helper), every tier's row carrying exactly that one spell
        on slot 1 (the per-tier copies are made at the write run)."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, EFFECT_SPELLS[key], key)
            self.assertEqual(spell.scale, EFFECT_SCALE[key], key)
            self.assertEqual(spell.cooldown, -1, key)  # an Equip aura has none; a Use keeps the spell's own cooldown
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in blackfathom_deeps_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({EFFECT_SPELLS[k] for k in EFFECT_KEYS}), 3)  # three different spells
        for key, decl in self.decls.items():  # no other declaration of this list writes its own spells
            if key not in EFFECT_KEYS:
                self.assertIsNone(decl.spells, key)
        # Geyser Stone and the Talwar are Equip auras, the Puffer Bladder a Use
        self.assertEqual({k for k, t in EFFECT_KEYS.items() if t == SpellTrigger.USE}, {"bfd_puffer_bladder"})
        # none of the three spells is another declaration's (the depths list's four, the hard mode's three)
        taken = {s.spell_id for d in self.others if d.spells for s in d.spells}
        self.assertFalse(taken & set(EFFECT_SPELLS.values()))

    def test_the_effect_discount_and_limit_categories(self):
        """Each effect item pays 0.7 of its budget on every tier, and exactly these three effect items want a shared
        unique-equipped limit category (the write run mints them, G18 A): nobody else does."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECT_KEYS))
        for key in EFFECT_KEYS:
            weapon = key == "bfd_darkwater_talwar"
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if weapon:  # the Talwar: its role cell x 0.7 (0.718 x 0.7 on Normal, 0.445 x 0.7 from Heroic)
                    self.assertAlmostEqual(mult, {"normal": 0.5026}.get(tier, 0.3115), places=4, msg=f"{key} {tier}")
                else:
                    self.assertEqual(mult, 0.7, f"{key} {tier}")
        for key, decl in self.decls.items():
            self.assertIsNone(decl.unique_equip, key)
            self.assertNotIn("ItemLimitCategory", dict(decl.columns), key)
        lock = TOOL_ROOT / "source" / "items" / "item_limit_ids.lock"
        if lock.is_file() and not self.written:
            text = lock.read_text(encoding="utf-8")
            for key in LIST:
                self.assertNotIn(f" {key}", text, key)  # the write run mints the limit categories

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it); every item carries
        Stamina. Oracle's Tidewrap joins once shape 110 exists."""
        for key, decl in self.resolvable.items():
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

    def test_the_all_tier_set_is_complete(self):
        """Every resolvable declaration builds all five tiers; the only unbuilt one is the pending-shape item."""
        self.assertEqual(set(self.built), set(self.resolvable))
        self.assertTrue(set(self.decls) - set(self.resolvable) <= set(PENDING_SHAPES))

    # --- look donors ----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay): a
        stock item of the doc's type, never another declaration's donor or stock entry (the depths list's and the hard
        mode list's included: the registry holds every file), one of this list's own 15 stock entries (rule d), a
        crafted set look donor (`lib/crafting_sets_data.py`) nor a donor an unbuilt design names (rule b; the docs, when
        present); the visuals are unverified offline. Stats only: the donor's Equip spell is not copied (a new item
        copies the look columns, not spells). Rule c (a stock boss drop of Maraudon or Sunken Temple) is a live read,
        in the report."""
        self.assertEqual(len(DONORS), 14)
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            if key not in self.built:
                continue
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
            for tier, tier_built in self.built[key].items():
                if key not in EFFECT_KEYS:
                    self.assertFalse(any(int(tier_built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        self.assertEqual(len(set(DONORS.values())), 14)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & ALL_STOCK_15)  # rule d: none of the list's own 15 stock entries
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
        # rule b: no donor is an entry an unbuilt design keeps or uses (pinned by name when the docs are checked out)
        docs = [DOC_DUNGEONS / name for name in UNBUILT_DESIGN_DOCS]
        if all(path.is_file() for path in docs):
            text = " ".join(path.read_text(encoding="utf-8") for path in docs)
            for key, donor in DONORS.items():
                self.assertNotIn(self.rows[donor]["name"], text, key)


if __name__ == "__main__":
    unittest.main()
