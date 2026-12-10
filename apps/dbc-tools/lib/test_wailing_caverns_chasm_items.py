"""
The Wailing Caverns Winding Chasm boss list items (gear stage WCG-LIST-C): source/items/wailing_caverns_chasm.py.

Checks:
  - the list: 27 items on the dungeon ladder, keys `wc_` (the hard mode items are `wc_hm_`, another file, and this test
    selects its own keys, never a prefix: the Pit file shares it), one declaration per stock entry (12 `base=` items,
    15 new), the bosses' counts (Lord Pythas 6, Skum 6, the Deviate Faerie Dragon 3, Lord Serpentis 6, Verdan the
    Everliving 6);
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/wailing-caverns-rework.md
    ## Loot "Loot list" names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present
    (set WAILING_CAVERNS_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's table and the loot
    copy docs/dungeons/dungeon-loot-vanilla.md "### Wailing Caverns" are parsed and compared with this file's tables
    (names, boss, call, type, slot, stats): the two docs agree;
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one;
  - the Normal level of every item: a new item takes its boss's highest stock item level (24 / 22 / 20 / 24 / 25) and
    required level the item level - 5; a stock item keeps its stock level and required level (pinned from a live read,
    2026-12-08); Normal is Rare, Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists and no new shape is needed;
  - no jewelry here, the socket picks (trinkets, relics, wands, two-handers, set pieces and the rare's list never;
    Normal tiers never), new items Bind on Pickup with a look, the cleared and kept stock columns, the declared
    multiplier, the no-ammo bow;
  - the Embrace of the Viper pieces (Armor of the Fang, Footpads of the Fang) carry stock ItemSet 162 on every tier;
  - the effects: Stinging Viper, Venomstrike, Pythas's Lightning Rod, Thunder Lizard's Horn and Ripclaw's Collar name a
    spell of wailing_caverns_effects.py in the right trigger on every tier, every effect item pays the 0.7 discount
    and has a shared unique-equipped limit category;
  - the stock spell slots (every one absorbed or replaced: 18197 and 29636 are gone), the stock stat lines the alters
    remove;
  - the weapons: the DPS of each weapon on both tiers against the stock rows;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_chasm_items.py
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

DOCS_DIR = Path(os.environ.get("WAILING_CAVERNS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
R, B = Socket.RED, Socket.BLUE

PYTHAS, SKUM, RARE_DRAGON, SERPENTIS, VERDAN = "Pythas", "Skum", "Rare", "Serpentis", "Verdan"
BOSS_COUNT = {PYTHAS: 6, SKUM: 6, RARE_DRAGON: 3, SERPENTIS: 6, VERDAN: 6}
# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level of the boss's
# list (live item_template 2026-12-08). Required level is the item level - 5. The constants are one line each in
# source/items/wailing_caverns_chasm.py and here.
BOSS_LEVEL = {PYTHAS: 24, SKUM: 22, RARE_DRAGON: 20, SERPENTIS: 24, VERDAN: 25}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "wc_armor_of_the_fang": (PYTHAS, 6473, "Agi Haste Mastery"),
    "wc_stinging_viper": (PYTHAS, 6472, "Agi Proc"),
    "wc_stormcallers_chain_hauberk": (PYTHAS, None, "Int Haste Proc"),
    "wc_thunderclap_gauntlets": (PYTHAS, None, "Str Haste CDH"),
    "wc_totem_of_the_gathering_storm": (PYTHAS, None, "Int Crit Proc"),
    "wc_pythass_lightning_rod": (PYTHAS, None, "Int Haste"),
    "wc_tail_spike": (SKUM, 6448, "Agi Crit"),
    "wc_glowing_lizardscale_cloak": (SKUM, 6449, "Agi Haste Vers"),
    "wc_charged_scale_leggings": (SKUM, None, "Agi Mastery Proc"),
    "wc_stampede_sabatons": (SKUM, None, "Str Haste Vers"),
    "wc_sparking_pool_slippers": (SKUM, None, "Int Crit Vers"),
    "wc_thunder_lizards_horn": (SKUM, None, "Str Crit"),
    "wc_firebelcher": (RARE_DRAGON, 5243, "Int Crit"),
    "wc_feyscale_cloak": (RARE_DRAGON, 6632, "Int CDH Mastery"),
    "wc_phase_shifted_bracers": (RARE_DRAGON, None, "Spi Crit Mastery"),
    "wc_serpent_gloves": (SERPENTIS, 5970, "Int Crit Mastery"),
    "wc_savage_trodders": (SERPENTIS, 6459, "Int Haste Vers"),
    "wc_venomstrike": (SERPENTIS, 6469, "Agi Proc"),
    "wc_footpads_of_the_fang": (SERPENTIS, 10411, "Agi Crit Vers"),
    "wc_serpent_kings_crown": (SERPENTIS, None, "Spi Haste Mastery Crit"),
    "wc_ripclaws_collar": (SERPENTIS, None, "Agi Mastery"),
    "wc_living_root": (VERDAN, 6631, "Spi Haste Crit Vers"),
    "wc_sporid_cape": (VERDAN, 6629, "Spi Vers Mastery"),
    "wc_overgrown_chestguard": (VERDAN, None, "Int Vers Haste"),
    "wc_grasping_vine_girdle": (VERDAN, None, "Agi Dodge Vers"),
    "wc_verdans_fist": (VERDAN, None, "Str Crit Mastery"),
    "wc_idol_of_the_everliving": (VERDAN, None, "Spi Haste Mastery"),
}
NAMES = {
    "wc_armor_of_the_fang": "Armor of the Fang",
    "wc_stinging_viper": "Stinging Viper",
    "wc_stormcallers_chain_hauberk": "Stormcaller's Chain Hauberk",
    "wc_thunderclap_gauntlets": "Thunderclap Gauntlets",
    "wc_totem_of_the_gathering_storm": "Totem of the Gathering Storm",
    "wc_pythass_lightning_rod": "Pythas's Lightning Rod",
    "wc_tail_spike": "Tail Spike",
    "wc_glowing_lizardscale_cloak": "Glowing Lizardscale Cloak",
    "wc_charged_scale_leggings": "Charged Scale Leggings",
    "wc_stampede_sabatons": "Stampede Sabatons",
    "wc_sparking_pool_slippers": "Sparking Pool Slippers",
    "wc_thunder_lizards_horn": "Thunder Lizard's Horn",
    "wc_firebelcher": "Firebelcher",
    "wc_feyscale_cloak": "Feyscale Cloak",
    "wc_phase_shifted_bracers": "Phase-shifted Bracers",
    "wc_serpent_gloves": "Serpent Gloves",
    "wc_savage_trodders": "Savage Trodders",
    "wc_venomstrike": "Venomstrike",
    "wc_footpads_of_the_fang": "Footpads of the Fang",
    "wc_serpent_kings_crown": "Serpent King's Crown",
    "wc_ripclaws_collar": "Ripclaw's Collar",
    "wc_living_root": "Living Root",
    "wc_sporid_cape": "Sporid Cape",
    "wc_overgrown_chestguard": "Overgrown Chestguard",
    "wc_grasping_vine_girdle": "Grasping Vine Girdle",
    "wc_verdans_fist": "Verdan's Fist",
    "wc_idol_of_the_everliving": "Idol of the Everliving",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "wc_armor_of_the_fang": ("Leather", "Chest"),
    "wc_stinging_viper": ("Mace", "One-hand"),
    "wc_stormcallers_chain_hauberk": ("Mail", "Chest"),
    "wc_thunderclap_gauntlets": ("Plate", "Hands"),
    "wc_totem_of_the_gathering_storm": ("Relic", "Relic"),
    "wc_pythass_lightning_rod": ("Trinket", "Trinket"),
    "wc_tail_spike": ("Dagger", "One-hand"),
    "wc_glowing_lizardscale_cloak": ("Cloak", "Back"),
    "wc_charged_scale_leggings": ("Mail", "Legs"),
    "wc_stampede_sabatons": ("Plate", "Feet"),
    "wc_sparking_pool_slippers": ("Cloth", "Feet"),
    "wc_thunder_lizards_horn": ("Trinket", "Trinket"),
    "wc_firebelcher": ("Wand", "Ranged"),
    "wc_feyscale_cloak": ("Cloak", "Back"),
    "wc_phase_shifted_bracers": ("Cloth", "Wrist"),
    "wc_serpent_gloves": ("Cloth", "Hands"),
    "wc_savage_trodders": ("Mail", "Feet"),
    "wc_venomstrike": ("Bow", "Ranged"),
    "wc_footpads_of_the_fang": ("Leather", "Feet"),
    "wc_serpent_kings_crown": ("Leather", "Head"),
    "wc_ripclaws_collar": ("Trinket", "Trinket"),
    "wc_living_root": ("Staff", "Two-hand"),
    "wc_sporid_cape": ("Cloak", "Back"),
    "wc_overgrown_chestguard": ("Plate", "Chest"),
    "wc_grasping_vine_girdle": ("Leather", "Waist"),
    "wc_verdans_fist": ("Mace", "Two-hand"),
    "wc_idol_of_the_everliving": ("Relic", "Relic"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Leather", "Chest"): {(4, 2, 5), (4, 2, 20)}, ("Leather", "Feet"): {(4, 2, 8)}, ("Leather", "Head"): {(4, 2, 1)},
    ("Leather", "Waist"): {(4, 2, 6)},
    ("Mail", "Chest"): {(4, 3, 5), (4, 3, 20)}, ("Mail", "Legs"): {(4, 3, 7)}, ("Mail", "Feet"): {(4, 3, 8)},
    ("Plate", "Hands"): {(4, 4, 10)}, ("Plate", "Feet"): {(4, 4, 8)}, ("Plate", "Chest"): {(4, 4, 5), (4, 4, 20)},
    ("Cloth", "Feet"): {(4, 1, 8)}, ("Cloth", "Wrist"): {(4, 1, 9)}, ("Cloth", "Hands"): {(4, 1, 10)},
    ("Cloak", "Back"): {(4, 1, 16)}, ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Relic", "Relic"): {(4, 7, 28), (4, 8, 28), (4, 9, 28)},
    ("Mace", "One-hand"): {(2, 4, 13)}, ("Mace", "Two-hand"): {(2, 5, 17)}, ("Dagger", "One-hand"): {(2, 15, 13)},
    ("Staff", "Two-hand"): {(2, 10, 17)}, ("Bow", "Ranged"): {(2, 2, 15)}, ("Wand", "Ranged"): {(2, 19, 26)},
}
# The relic subclass the doc's relic calls for (idol 8, totem 9).
RELIC_SUBCLASS = {"wc_totem_of_the_gathering_storm": 9, "wc_idol_of_the_everliving": 8}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Lord Pythas": PYTHAS, "Skum": SKUM, "Deviate Faerie Dragon (rare)": RARE_DRAGON,
            "Lord Serpentis": SERPENTIS, "Verdan the Everliving": VERDAN}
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

# The 12 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# The live stock rows, read 2026-12-08 (HANDOFF 1.3): (item level, required level, quality). All Rare, all Bind on
# Pickup, no random property, suffix or resistance, no class restriction.
STOCK_ROWS = {
    6473: (23, 18, 3), 6472: (24, 19, 3), 6448: (22, 17, 3), 6449: (22, 17, 3), 5243: (20, 15, 3), 6632: (20, 15, 3),
    5970: (23, 18, 3), 6459: (23, 18, 3), 6469: (24, 19, 3), 10411: (23, 18, 3), 6631: (25, 20, 3),
    6629: (23, 18, 3),
}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats (flat Strength on Agility gear,
# Spirit on an Agility cloak, Spell Power) the shapes replace. Pinned only before the write run.
STOCK_STATS = {
    6473: ((4, 9), (7, 10)), 6472: (), 6448: ((3, 2), (4, 3), (7, 6)), 6449: ((3, 5), (7, 6)), 5243: (),
    6632: ((45, 5), (7, 6)), 5970: ((5, 4), (45, 4), (7, 7)), 6459: ((7, 9),), 6469: (), 10411: ((3, 7), (7, 7)),
    6631: ((6, 5), (45, 3), (7, 11)), 6629: ((6, 6), (7, 6)),
}
# Stock itemset: the two Fang pieces keep 162, the other ten have none.
STOCK_ITEMSET = {6473: 162, 10411: 162}
# The stock weapons' damage per second from the live rows (dps = average damage / delay).
STOCK_DPS = {6448: 14.44, 6472: 15.54, 6469: 15.83, 5243: 20.29, 6631: 21.21}
# Stock spell slots: (slot, spell id, trigger) per entry from the live rows. Stinging Viper's 18197 (Chance on hit) and
# Venomstrike's 29636 (Equip) are replaced by the rebuilt effect spells (G4 A); no other stock row here has a spell.
STOCK_SPELLS = {6472: ((1, 18197, 2),), 6469: ((1, 29636, 1),)}

# One socketed standalone piece per boss, the rare's list none (the doc names none: designer question). The first
# socket is red, blue on tank gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge).
SOCKETS = {
    "wc_thunderclap_gauntlets": (R,),   # Pythas, Plate Strength hands
    "wc_charged_scale_leggings": (R,),  # Skum, Mail Agility legs
    "wc_serpent_gloves": (R,),          # Serpentis, Cloth Intellect hands
    "wc_grasping_vine_girdle": (B,),    # Verdan, Leather Tank waist
}
BONUS = {
    "wc_thunderclap_gauntlets": 3267, "wc_charged_scale_leggings": 3267, "wc_serpent_gloves": 2874,
    "wc_grasping_vine_girdle": 2871,
}
TANK_SOCKETS = {"wc_grasping_vine_girdle"}
NEVER_SOCKETS = {"wc_totem_of_the_gathering_storm", "wc_idol_of_the_everliving", "wc_pythass_lightning_rod",
                 "wc_thunder_lizards_horn", "wc_ripclaws_collar", "wc_firebelcher", "wc_venomstrike",
                 "wc_living_root", "wc_verdans_fist", "wc_armor_of_the_fang", "wc_footpads_of_the_fang"}
# The Embrace of the Viper pieces of this file (stock ItemSet 162; the other three Fang pieces are the Pit file's).
SET_ID = 162
SET_PIECES = {"wc_armor_of_the_fang", "wc_footpads_of_the_fang"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "wc_stormcallers_chain_hauberk": 15500, "wc_thunderclap_gauntlets": 14942, "wc_totem_of_the_gathering_storm": 27815,
    "wc_pythass_lightning_rod": 3006, "wc_charged_scale_leggings": 286, "wc_stampede_sabatons": 14940,
    "wc_sparking_pool_slippers": 14159, "wc_thunder_lizards_horn": 3002, "wc_phase_shifted_bracers": 3647,
    "wc_serpent_kings_crown": 6688, "wc_ripclaws_collar": 18355, "wc_overgrown_chestguard": 9966,
    "wc_grasping_vine_girdle": 14567, "wc_verdans_fist": 911, "wc_idol_of_the_everliving": 25643,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item.
CLEARED = {"wc_venomstrike": {"ammo_type": 0}}
# The one weapon below level 60 that takes a declared cell on every tier: the bow (60-100 bow cell 0.405 x the 0.7
# effect discount, which a declared multiplier replaces).
DECLARED_MULTS = {"wc_venomstrike": 0.2835}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system; the weapons read small).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "wc_stinging_viper": (15.60, 47.95),
    "wc_tail_spike": (14.44, 47.95),
    "wc_firebelcher": (14.04, 45.71),
    "wc_venomstrike": (18.95, 57.14),
    "wc_living_root": (18.95, 57.14),
    "wc_verdans_fist": (20.00, 61.11),
}

# Effect items. key -> the item spell's trigger and the spell id the declaration names (wailing_caverns_effects.py: the
# item spell of each family, never a helper). The list effects' slice of the `wailing_caverns_items` reservation is
# 218560-218589.
EFFECT_KEYS = {
    "wc_pythass_lightning_rod": SpellTrigger.ON_EQUIP,   # Equip: lightning strike on a damaging spell
    "wc_stinging_viper": SpellTrigger.ON_EQUIP,          # Equip: melee hits may poison (G4 A)
    "wc_thunder_lizards_horn": SpellTrigger.USE,         # Use: Haste rating, 15 sec, 2 min
    "wc_ripclaws_collar": SpellTrigger.USE,              # Use: Ripclaw pounces the target, 2 min
    "wc_venomstrike": SpellTrigger.ON_EQUIP,             # Equip: ranged attacks may strike with a Venom Shot (G4 A)
}
EFFECT_SPELLS = {
    "wc_pythass_lightning_rod": 218560, "wc_stinging_viper": 218562, "wc_thunder_lizards_horn": 218564,
    "wc_ripclaws_collar": 218565, "wc_venomstrike": 218567,
}
EFFECT_SPELL_SLICE = range(218560, 218590)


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


class WailingCavernsChasmItemsTest(unittest.TestCase):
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
        self.assertEqual(len(bases), 12)
        self.assertEqual(len(self.decls) - len(bases), 15)  # fifteen new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("wc_") and not key.startswith(("wc_hm_", "wcq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # the list is declared boss by boss in kill order (Pythas, Skum, the rare, Serpentis, Verdan)
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b],
                         [PYTHAS, SKUM, RARE_DRAGON, SERPENTIS, VERDAN])

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys; Seedcloud Buckler 6630
        (cut) is declared by nobody."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertNotIn(6630, taken)
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 27

    def test_the_doc_stats(self):
        for key, (_, _, stats) in LIST.items():
            wanted = {STAT_NAMES[s] for s in stats.split()}
            decl = self.decls[key]
            self.assertEqual(stat_names(decl), wanted, key)
            # a primary shape names exactly one primary; a secondary shape only secondaries
            self.assertIsNotNone(decl.primary, key)  # no jewelry in this file
            self.assertEqual(len(stat_names(decl) & PRIMARIES), 1, key)
            self.assertFalse(
                set(decl.secondary.split(",")[0].replace(" (Solo)", "").replace(" (Any)", "").split("/")) & PRIMARIES,
                key)

    def test_the_doc_tables_when_present(self):
        """The hub doc's list and the dungeon-loot copy, parsed: names, boss, call, type, slot and stats equal this
        file's tables, and the two docs agree. The docs/ checkout is a nested private repo and may be absent (CI): a
        skip."""
        main = DOCS_DIR / "dungeons" / "wailing-caverns-rework.md"
        copy = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/wailing-caverns-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc and the tracker copy: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        parsed, copied = {}, {}
        for table, start in ((parsed, r"^### Loot list"), (copied, r"^### Wailing Caverns\s*$")):
            path = main if table is parsed else copy
            for cells in _table(path, start, r"^\*\*Hard mode", 6):
                boss, item, call, kind, slot, stats = cells[:6]
                if boss not in DOC_BOSS:
                    continue
                table[item.strip("*")] = (DOC_BOSS[boss], call, kind, slot, _short(stats))
        self.assertEqual(set(parsed), set(by_name))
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
            self.assertEqual(decl.ilvl, BOSS_LEVEL[LIST[key][0]], key)  # the boss's highest stock level
            self.assertIsNone(decl.required_level, key)  # defaults to the item level - 5
            self.assertEqual(decl.quality, Quality.RARE, key)

    def test_stock_levels(self):
        """A stock item keeps its stock level and required level, so no declaration sets a level, a quality or a
        binding; the stock rows are Rare and Bind on Pickup with no random property or suffix; the set id is the stock
        row's (162 on the two Fang pieces, none elsewhere)."""
        self.assertEqual(set(STOCK_ROWS), STOCK_ENTRIES)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            level, required, quality = STOCK_ROWS[decl.base]
            self.assertIsNone(decl.ilvl, key)
            self.assertIsNone(decl.required_level, key)
            self.assertIsNone(decl.quality, key)  # Rare already: nothing to raise
            self.assertEqual(decl.overrides, (), key)  # nothing to turn into Bind on Pickup on the higher tiers
            if self.written:
                continue  # the write run rewrote the live rows
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(int(row["RandomProperty"]), 0, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["itemset"]), STOCK_ITEMSET.get(decl.base, 0), key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list: Pythas 24 (Stinging Viper), Skum 22, the
        rare 20, Serpentis 24 (Venomstrike), Verdan 25 (Living Root)."""
        for boss in BOSS_LEVEL:
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
            # every stock row of the boss follows "required = item level - 5" (the rule the new items take)
            for _, (b, s, _) in LIST.items():
                if b == boss and s is not None:
                    self.assertEqual(STOCK_ROWS[s][1], STOCK_ROWS[s][0] - REQUIRED_GAP, s)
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

    # --- shapes ---------------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists (the catalog ended at 108 here; later gear revs add more): no new shape
        is needed."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                self.assertIn(name, known, f"{key}: {name}")
        # a floor, not a pin: the next gear's shape rev must not break this list's test (RKG-R nit 6)
        self.assertGreaterEqual(max(shape["shape_id"] for shape in catalog.values()), 108)
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        # Solo secondaries: Stinging Viper, Tail Spike, Thunder Lizard's Horn, Firebelcher, Venomstrike, Ripclaw's
        # Collar, Pythas's Lightning Rod (Haste); two secondaries on 17; three on Serpent King's Crown and Living Root.
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 7, 2: 18, 3: 2})
        self.assertEqual({k for k, d in self.decls.items() if d.secondary == "Crit/Haste/Mastery"},
                         {"wc_serpent_kings_crown"})
        self.assertEqual({k for k, d in self.decls.items() if d.secondary == "Crit/Haste/Versatility"},
                         {"wc_living_root"})

    def test_no_jewelry_here(self):
        """The list's two jewelry rows are the Pit file's (Twin Soul Band, Dreamseed Pendant, Deep Fathom Ring): every
        item here has a primary, and none sits in a ring or neck slot."""
        for key, decl in self.decls.items():
            self.assertIsNotNone(decl.primary, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
            self.assertNotIn(TYPES[key][1], ("Finger", "Neck"), key)

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on tank gear only (an Agility or Strength primary: the shape rules check the
        rest): the only one here is the Grasping Vine Girdle's Dodge."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                self.assertIn(decl.primary, ("Strength (Solo)", "Agility (Solo)"), key)
        self.assertEqual(tank, {"wc_grasping_vine_girdle"})
        self.assertEqual(self.decls["wc_grasping_vine_girdle"].primary, "Agility (Solo)")  # Leather Tank

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # trinkets, relics, wand, bow, two-handers, set pieces
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1],
                                 ("Two-hand", "Off-hand", "Relic", "Ranged", "Trinket", "Finger", "Neck"), key)
        # exactly one socketed piece per boss, none on the rare's list
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
        self.assertEqual(per_boss, {PYTHAS: 1, SKUM: 1, SERPENTIS: 1, VERDAN: 1})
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
        """The list changes no stock entry's class, subclass or slot, no stock `itemset`; the only column a stock
        declaration sets is the bow's ammo type and, on a new item, Bind on Pickup."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(CLEARED.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
            self.assertNotIn("itemset", columns, key)  # a base= piece keeps the stock row's set id
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property and no class restriction."""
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
        bow = self.decls["wc_venomstrike"]
        self.assertEqual(dict(bow.columns)["ammo_type"], 0)
        ranged = {k for k, t in TYPES.items() if t[1] == "Ranged"}
        self.assertEqual(ranged, {"wc_venomstrike", "wc_firebelcher"})
        for key in ranged:
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the bow (InventoryType 15) takes the 60-100 bow cell 0.405 times the effect discount 0.7 on every tier
        self.assertEqual(int(self.rows[self.decls["wc_venomstrike"].base]["InventoryType"]), 15)
        for tier, built in self.built["wc_venomstrike"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.2835, tier)

    # --- the Embrace of the Viper pieces --------------------------------------------------------------------------

    def test_the_set_pieces(self):
        """Armor of the Fang and Footpads of the Fang keep stock ItemSet 162 on every tier (the server counts worn
        pieces by `itemset`) and pay the 0.9 set discount; no declaration passes `itemset` (a `base=` piece keeps the
        stock row's), nobody else of this file is a set piece, and a set piece needs no unique flag (five different
        slots)."""
        for key, decl in self.decls.items():
            if key in SET_PIECES:
                for tier, built in self.built[key].items():
                    self.assertEqual(int(built.row["itemset"]), SET_ID, f"{key} {tier}")
                    self.assertAlmostEqual(float(built.breakdown["set_discount"]), 0.9, msg=f"{key} {tier}")
                self.assertIsNone(decl.unique_equip, key)
            else:
                for tier, built in self.built[key].items():
                    self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                    self.assertAlmostEqual(float(built.breakdown["set_discount"]), 1.0, msg=f"{key} {tier}")
        self.assertEqual({k for k, d in self.decls.items() if d.base in STOCK_ITEMSET}, SET_PIECES)
        self.assertEqual({TYPES[k] for k in SET_PIECES}, {("Leather", "Chest"), ("Leather", "Feet")})

    def test_the_stock_spell_slots_are_absorbed(self):
        """Every stock spell slot of the 12 stock rows is folded into the budget (`absorbed_spell_slots`) or replaced by
        an effect: no declaration keeps a stock spell (so 18197 and 29636 are gone). The stock entry keeps the slot in
        the database (the server clears it at boot, lib/item_emit.py), every minted tier has it cleared, and the
        effect items carry their own spell instead; the stock spells themselves are not touched."""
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
            for tier, built in self.built[key].items():
                absorbed = int(built.plan["itemization"].get("absorbed_spell_slots", 0))
                self.assertEqual(absorbed, 0, f"{key} {tier}")  # no stock spell slot on the other ten
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        for key in ("wc_stinging_viper", "wc_venomstrike"):  # the stock slot (18197, 29636) is replaced, not kept
            stock = STOCK_SPELLS[self.decls[key].base][0][1]
            self.assertIn(stock, (18197, 29636), key)
            self.assertNotEqual(self.decls[key].spells[0].spell_id, stock, key)
            for tier, built in self.built[key].items():
                for n in range(1, 6):
                    self.assertNotEqual(int(built.row[f"spellid_{n}"]), stock, f"{key} {tier}")

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_new_effects(self):
        """The five effect items declare `spells=` naming a `scale="budget"` spell of wailing_caverns_effects.py, in the
        list slice 218560-218589, the item spell of its family (never a helper), every tier's row carrying exactly that
        one spell on slot 1 (the per-tier copies are made at the write run)."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
        self.assertEqual(len(EFFECT_KEYS), 5)
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, EFFECT_SPELLS[key], key)
            self.assertEqual(spell.cooldown, -1, key)  # an Equip aura has none; a Use keeps the spell's own 2 min
            self.assertEqual(spell.scale, "budget", key)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in wailing_caverns_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({EFFECT_SPELLS[k] for k in EFFECT_KEYS}), 5)  # five different spells
        for key, decl in self.decls.items():  # no other declaration of this list writes its own spells
            if key not in EFFECT_KEYS:
                self.assertIsNone(decl.spells, key)
        # Uses are trinkets, 2 min cooldown on the spell; the two weapons and the Rod are Equip auras
        self.assertEqual({k for k, t in EFFECT_KEYS.items() if t == SpellTrigger.USE},
                         {"wc_thunder_lizards_horn", "wc_ripclaws_collar"})

    def test_the_effect_discount_and_limit_categories(self):
        """Each effect item pays 0.7 of its budget on every tier, and exactly these five effect items want a shared
        unique-equipped limit category (the write run mints them): nobody else passes `unique_equip` (the two set
        pieces need none: five different slots)."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECT_KEYS))
        for key in EFFECT_KEYS:
            weapon = TYPES[key][1] in ("One-hand", "Ranged")
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if key == "wc_venomstrike":  # the declared 60-100 bow cell x 0.7 (a declared multiplier replaces it)
                    self.assertEqual(mult, 0.2835, f"{key} {tier}")
                elif weapon:  # Stinging Viper: its role cell x 0.7 (0.718 x 0.7 on Normal, 0.445 x 0.7 from Heroic)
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

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells_are_frozen(self):
        """The cells the weapons read: the bow's 60-100 cell the declared multiplier stands for exists in the lock. A
        weapon cell this list reads that is not frozen yet is queued for appending at the write run (reported to the
        integration, `cells.appended`), never a failure here."""
        self.assertIn(("physical", 15, 3, 1), self.cells.frozen)
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps_against_stock(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock's, the Heroic tier reads more
        than the Normal one, none is zero, and the built DPS is pinned."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(len(weapons), 6)  # the dagger, mace, wand, bow, staff and two-hand mace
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
            else:  # Verdan's Fist: the donor's speed
                self.assertEqual(int(normal.row["delay"]), int(self.rows[decl.like]["delay"]), key)
            if key in BUILT_DPS:
                self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
                self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        self.assertEqual(set(BUILT_DPS), weapons)
        # armor and trinkets carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (flat Strength on Agility gear, Spirit on an Agility cloak, Spell Power) are not
        on any built row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for tier in TIERS:
            for key in ("wc_armor_of_the_fang", "wc_tail_spike", "wc_footpads_of_the_fang"):
                self.assertNotIn("Str", self.built[key][tier].stats, f"{key} {tier}")  # Strength goes (Agility gear)
            self.assertNotIn("Spi", self.built["wc_glowing_lizardscale_cloak"][tier].stats, tier)
            for key in ("wc_feyscale_cloak", "wc_serpent_gloves", "wc_living_root"):
                self.assertNotIn("SP", self.built[key][tier].stats, f"{key} {tier}")  # Spell Power goes
            self.assertIn("Int", self.built["wc_savage_trodders"][tier].stats, tier)  # stock has no primary
            self.assertIn("Agi", self.built["wc_venomstrike"][tier].stats, tier)
            self.assertIn("Int", self.built["wc_firebelcher"][tier].stats, tier)  # stock has no stats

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
        """Hit, Defense, MP5, Attack Power and Spell Power are not stats of any materialized armor piece or trinket (a
        caster weapon's off-budget Spell Power line aside)."""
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
        stock item of the right type, never another declaration's donor or stock entry nor a crafted set look donor
        (`lib/crafting_sets_data.py`); the visuals are unverified offline. Stats only: the donor's own spell is not
        copied (a new item copies the look columns, not spells), so a donor with an Equip or Use keeps nothing."""
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            self.assertIn((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])), DOC_TYPES[TYPES[key]],
                          key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
            for tier, built in self.built[key].items():
                spells = [int(built.row[f"spellid_{n}"]) for n in range(1, 6) if int(built.row[f"spellid_{n}"])]
                want = [self.decls[key].spells[0].spell_id] if key in EFFECT_KEYS else []
                self.assertEqual(spells, want, f"{key} {tier}")
        self.assertEqual(len(set(DONORS.values())), len(DONORS))  # fifteen different donors
        # The Razorfen Kraul gear alters stock rows in place (`base=`; stats only, the look columns stay), so a donor it
        # owns keeps the look this list copies: the `base` of its three alters that share a look with a dungeon list
        # (Whisperwind Headdress 6688, Death Speaker Mantle 6685, Stygian Bone Amulet 6695) is not counted (RKG-INT,
        # 2026-12-10); any other `rfk_` alter's base still is (RKG-R nit 11).
        shared = {6688, 6685, 6695}
        taken = {d.like for d in self.others if d.like is not None}
        taken |= {d.base for d in self.others
                  if d.base is not None and not (d.key.startswith("rfk_") and d.base in shared)}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & STOCK_ENTRIES)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)


if __name__ == "__main__":
    unittest.main()
