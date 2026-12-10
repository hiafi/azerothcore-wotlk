"""
The Razorfen Kraul trunk list items (gear stage RKG-LIST-T: Roogug, Death Speaker Jargba, Aggem Thorncurse and
Overlord Ramtusk): source/items/razorfen_kraul_trunk.py.

Checks:
  - the list: 21 items on the dungeon ladder, keys `rfk_` (the hard mode items are `rfk_hm_`, the quest rewards `rfkq_`;
    this test selects its own keys, never a prefix, because the warrens list shares it), one declaration per stock
    entry (6 `base=` items, 15 new), the bosses' counts (Roogug 5, Jargba 5, Aggem 5, Ramtusk 6), declared boss by boss
    in kill order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/razorfen-kraul-rework.md
    ## Loot "Loot list" names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present
    (set RAZORFEN_KRAUL_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's table and the loot copy
    docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Kraul" are parsed: the two docs agree row for row (44 rows)
    and this file's tables equal the rows of its four bosses (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; the Death Speaker Scepter stays InventoryType 21
    (QUESTIONS G6 A) and the Death Speaker Robes 20;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5 (Roogug's five at 33 / 28: QUESTIONS G1 A, ruled by the user 2026-12-10); a stock item keeps its
    stock level and required level (pinned from a live read, 2026-12-10, before the write run); Normal is Rare, Heroic
    66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists (no new shape is needed);
  - jewelry carries secondaries only, the socket picks, new items Bind on Pickup with a look, the weapons' speed and
    ammo, the declared multiplier, the relics' subclass;
  - the effects: Volatile Flask and Ramtusk's Broken Tusk name a `scale="budget"` Equip spell of
    razorfen_kraul_effects.py inside the list effects' slice, pay the 0.7 discount and want a limit category; no
    other item has a spell;
  - the stock stat lines the alters remove, and that no stock row has a spell slot;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding) are pinned only while no lock line holds one of this list's keys; names exclude this list's own
minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_trunk_items.py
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

DOCS_DIR = Path(os.environ.get("RAZORFEN_KRAUL_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
R = Socket.RED

ROOGUG, JARGBA, AGGEM, RAMTUSK = "Roogug", "Jargba", "Aggem", "Ramtusk"
BOSS_COUNT = {ROOGUG: 5, JARGBA: 5, AGGEM: 5, RAMTUSK: 6}
BOSS_ORDER = [ROOGUG, JARGBA, AGGEM, RAMTUSK]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-10), required level the item level - 5. Roogug has no stock item: QUESTIONS G1 A (user 2026-12-10) gives him
# Jargba's 33 / 28. A G1 change is one line in source/items/razorfen_kraul_trunk.py and one here.
BOSS_LEVEL = {ROOGUG: 33, JARGBA: 33, AGGEM: 32, RAMTUSK: 34}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "rfk_phlogiston_stained_apron": (ROOGUG, None, "Int Haste CDH"),
    "rfk_firehardened_gauntlets": (ROOGUG, None, "Str Crit Haste"),
    "rfk_sparkcatcher_gloves": (ROOGUG, None, "Int Haste Vers"),
    "rfk_phlogiston_sprayer": (ROOGUG, None, "Agi Proc"),
    "rfk_volatile_flask": (ROOGUG, None, "Int Proc"),
    "rfk_death_speaker_mantle": (JARGBA, 6685, "Int Crit Vers"),
    "rfk_death_speaker_robes": (JARGBA, 6682, "Int Haste Mastery"),
    "rfk_death_speaker_scepter": (JARGBA, 2816, "Int Mastery"),
    "rfk_stolen_visage": (JARGBA, None, "Agi Crit Proc"),
    "rfk_spirit_tether_loop": (JARGBA, None, "Crit Proc"),
    "rfk_thornspike": (AGGEM, 6681, "Agi Proc"),
    "rfk_thorncurse_wraps": (AGGEM, None, "Spi Haste Vers"),
    "rfk_bramblehide_spaulders": (AGGEM, None, "Agi Mastery Proc"),
    "rfk_briarwood_crossbow": (AGGEM, None, "Agi Haste Mastery"),
    "rfk_totem_of_the_boar_spirit": (AGGEM, None, "Agi Haste Proc"),
    "rfk_tusken_helm": (RAMTUSK, 6686, "Agi Crit Haste Vers"),
    "rfk_corpsemaker": (RAMTUSK, 6687, "Str Crit"),
    "rfk_bannerbearers_legguards": (RAMTUSK, None, "Str Crit Vers"),
    "rfk_overlords_warblade": (RAMTUSK, None, "Str Parry Haste"),
    "rfk_ramtusks_broken_tusk": (RAMTUSK, None, "Str Mastery"),
    "rfk_libram_of_the_overlords_guard": (RAMTUSK, None, "Str Parry Mastery"),
}
NAMES = {
    "rfk_phlogiston_stained_apron": "Phlogiston-stained Apron",
    "rfk_firehardened_gauntlets": "Firehardened Gauntlets",
    "rfk_sparkcatcher_gloves": "Sparkcatcher Gloves",
    "rfk_phlogiston_sprayer": "Phlogiston Sprayer",
    "rfk_volatile_flask": "Volatile Flask",
    "rfk_death_speaker_mantle": "Death Speaker Mantle",
    "rfk_death_speaker_robes": "Death Speaker Robes",
    "rfk_death_speaker_scepter": "Death Speaker Scepter",
    "rfk_stolen_visage": "Stolen Visage",
    "rfk_spirit_tether_loop": "Spirit-tether Loop",
    "rfk_thornspike": "Thornspike",
    "rfk_thorncurse_wraps": "Thorncurse Wraps",
    "rfk_bramblehide_spaulders": "Bramblehide Spaulders",
    "rfk_briarwood_crossbow": "Briarwood Crossbow",
    "rfk_totem_of_the_boar_spirit": "Totem of the Boar Spirit",
    "rfk_tusken_helm": "Tusken Helm",
    "rfk_corpsemaker": "Corpsemaker",
    "rfk_bannerbearers_legguards": "Bannerbearer's Legguards",
    "rfk_overlords_warblade": "Overlord's Warblade",
    "rfk_ramtusks_broken_tusk": "Ramtusk's Broken Tusk",
    "rfk_libram_of_the_overlords_guard": "Libram of the Overlord's Guard",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "rfk_phlogiston_stained_apron": ("Leather", "Chest"),
    "rfk_firehardened_gauntlets": ("Plate", "Hands"),
    "rfk_sparkcatcher_gloves": ("Mail", "Hands"),
    "rfk_phlogiston_sprayer": ("Gun", "Ranged"),
    "rfk_volatile_flask": ("Trinket", "Trinket"),
    "rfk_death_speaker_mantle": ("Cloth", "Shoulder"),
    "rfk_death_speaker_robes": ("Cloth", "Chest"),
    "rfk_death_speaker_scepter": ("Mace", "One-hand"),
    "rfk_stolen_visage": ("Leather", "Head"),
    "rfk_spirit_tether_loop": ("Ring", "Finger"),
    "rfk_thornspike": ("Dagger", "One-hand"),
    "rfk_thorncurse_wraps": ("Cloth", "Wrist"),
    "rfk_bramblehide_spaulders": ("Mail", "Shoulder"),
    "rfk_briarwood_crossbow": ("Crossbow", "Ranged"),
    "rfk_totem_of_the_boar_spirit": ("Relic", "Relic"),
    "rfk_tusken_helm": ("Mail", "Head"),
    "rfk_corpsemaker": ("Axe", "Two-hand"),
    "rfk_bannerbearers_legguards": ("Plate", "Legs"),
    "rfk_overlords_warblade": ("Sword", "One-hand"),
    "rfk_ramtusks_broken_tusk": ("Trinket", "Trinket"),
    "rfk_libram_of_the_overlords_guard": ("Relic", "Relic"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows. The mace's doc slot
# "One-hand" is a main hand (21) on the stock row: QUESTIONS G6 A keeps it (an alter changes no slot).
DOC_TYPES = {
    ("Leather", "Chest"): {(4, 2, 5)}, ("Leather", "Head"): {(4, 2, 1)},
    ("Plate", "Hands"): {(4, 4, 10)}, ("Plate", "Legs"): {(4, 4, 7)},
    ("Mail", "Hands"): {(4, 3, 10)}, ("Mail", "Shoulder"): {(4, 3, 3)}, ("Mail", "Head"): {(4, 3, 1)},
    ("Cloth", "Shoulder"): {(4, 1, 3)}, ("Cloth", "Chest"): {(4, 1, 5), (4, 1, 20)}, ("Cloth", "Wrist"): {(4, 1, 9)},
    ("Ring", "Finger"): {(4, 0, 11)}, ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Relic", "Relic"): {(4, 7, 28), (4, 8, 28), (4, 9, 28)},
    ("Gun", "Ranged"): {(2, 3, 26)}, ("Crossbow", "Ranged"): {(2, 18, 26)},
    ("Mace", "One-hand"): {(2, 4, 13), (2, 4, 21)}, ("Dagger", "One-hand"): {(2, 15, 13)},
    ("Sword", "One-hand"): {(2, 7, 13)}, ("Axe", "Two-hand"): {(2, 1, 17)},
}
# The relic subclass the doc's names call for: a totem (9, the enhancement relic) and a libram (7, protection).
RELIC_SUBCLASS = {"rfk_totem_of_the_boar_spirit": 9, "rfk_libram_of_the_overlords_guard": 7}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Roogug": ROOGUG, "Death Speaker Jargba": JARGBA, "Aggem Thorncurse": AGGEM, "Overlord Ramtusk": RAMTUSK}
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

# The 6 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# The live stock rows, read 2026-12-10 (HANDOFF 1.3): (item level, required level, quality). All Rare, every
# required level the item level - 5 but the Death Speaker Scepter's and Thornspike's and Corpsemaker's (all 27).
STOCK_ROWS = {6685: (30, 25, 3), 6682: (31, 26, 3), 2816: (33, 27, 3), 6681: (32, 27, 3), 6686: (33, 27, 3),
              6687: (34, 27, 3)}
# bonding (live 2026-12-10): Bind on Pickup (1) on all six.
STOCK_BONDING = {entry: 1 for entry in STOCK_ROWS}
# no stock row is in a set, none has a Flags bit
STOCK_ITEMSET = {entry: 0 for entry in STOCK_ROWS}
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    6685: ((5, 4), (6, 2), (45, 5), (7, 8)),            # Intellect 4, Spirit 2, Spell Power 5, Stamina 8
    6682: ((5, 4), (6, 3), (32, 7), (7, 12)),           # Intellect 4, Spirit 3, Crit 7, Stamina 12
    2816: ((6, 1), (45, 8), (7, 7)),                    # Spirit 1, Spell Power 8, Stamina 7
    6681: ((3, 7), (7, 7)),                             # Agility 7, Stamina 7
    6686: ((4, 8), (3, 7), (7, 12)),                    # Strength 8, Agility 7, Stamina 12
    6687: ((4, 10), (7, 12)),                           # Strength 10, Stamina 12
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident)
STOCK_ARMOR = {6685: 33, 6682: 45, 2816: 0, 6681: 0, 6686: 172, 6687: 0}
# The stock weapons (delay ms, min, max) and their DPS: the report's comparison (Death Speaker Scepter 21.4,
# Thornspike 20.6, Corpsemaker 29.0).
STOCK_WEAPONS = {2816: (2800, 42.0028, 78.0052), 6681: (1700, 24.5021, 45.5039), 6687: (3800, 77.007, 143.013)}

# One socketed standalone armor piece per boss (the doc names none: designer question). The first socket is red, blue on
# tank gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste), by the first secondary.
SOCKETS = {
    "rfk_firehardened_gauntlets": (R,),       # Roogug, Plate Strength hands, Crit first
    "rfk_stolen_visage": (R,),                # Jargba, Leather Agility head, Crit first
    "rfk_bramblehide_spaulders": (R,),        # Aggem, Mail Agility shoulder, Mastery first (takes Haste)
    "rfk_bannerbearers_legguards": (R,),      # Ramtusk, Plate Strength legs, Crit first
}
BONUS = {
    "rfk_firehardened_gauntlets": 2874, "rfk_stolen_visage": 2874, "rfk_bramblehide_spaulders": 3267,
    "rfk_bannerbearers_legguards": 2874,
}
# Two-handers, trinkets, jewelry, relics, ranged weapons never carry a socket; the alters and the warblade carry none.
NEVER_SOCKETS = {"rfk_corpsemaker", "rfk_spirit_tether_loop", "rfk_volatile_flask", "rfk_ramtusks_broken_tusk",
                 "rfk_totem_of_the_boar_spirit", "rfk_libram_of_the_overlords_guard", "rfk_phlogiston_sprayer",
                 "rfk_briarwood_crossbow"}
# Jewelry (ring, neck) carries secondaries only.
JEWELRY = {"rfk_spirit_tether_loop"}
NO_PRIMARY = JEWELRY
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "rfk_phlogiston_stained_apron": 9809, "rfk_firehardened_gauntlets": 9967, "rfk_sparkcatcher_gloves": 3047,
    "rfk_phlogiston_sprayer": 3041, "rfk_volatile_flask": 9149, "rfk_stolen_visage": 15353,
    "rfk_spirit_tether_loop": 1993, "rfk_thorncurse_wraps": 14197, "rfk_bramblehide_spaulders": 15523,
    "rfk_briarwood_crossbow": 13038, "rfk_totem_of_the_boar_spirit": 27947, "rfk_bannerbearers_legguards": 14908,
    "rfk_overlords_warblade": 8226, "rfk_ramtusks_broken_tusk": 21763, "rfk_libram_of_the_overlords_guard": 28296,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item and `ammo_type` on the
# gun and the crossbow (no ammo).
CLEARED = {"rfk_phlogiston_sprayer": {"ammo_type": 0}, "rfk_briarwood_crossbow": {"ammo_type": 0}}
# The caster main hand below level 60 that takes the 60-100 cell on every tier.
DECLARED_MULTS = {"rfk_death_speaker_scepter": 0.445}
RANGED = {"rfk_phlogiston_sprayer", "rfk_briarwood_crossbow"}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system); the stock DPS is in
# STOCK_WEAPONS for the three alters.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "rfk_phlogiston_sprayer": (25.93, 57.14),
    "rfk_death_speaker_scepter": (21.24, 48.00),
    "rfk_thornspike": (20.59, 47.95),
    "rfk_briarwood_crossbow": (22.89, 57.14),
    "rfk_corpsemaker": (30.57, 61.11),
    "rfk_overlords_warblade": (22.95, 48.00),
}

# Effect items. key -> the item spell's trigger (razorfen_kraul_effects.py: the item spell of the family, never a
# helper). The list effects' slice of the `razorfen_kraul_items` reservation is 218660-218689.
EFFECT_KEYS = {"rfk_volatile_flask": SpellTrigger.ON_EQUIP, "rfk_ramtusks_broken_tusk": SpellTrigger.ON_EQUIP}
EFFECT_SPELL_SLICE = range(218660, 218690)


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


class RazorfenKraulTrunkItemsTest(unittest.TestCase):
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
        self.assertEqual(len(self.decls), 21)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 6)
        self.assertEqual(len(self.decls) - len(bases), 15)  # fifteen new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("rfk_") and not key.startswith(("rfk_hm_", "rfkq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared boss by boss in kill order (Roogug, Jargba, Aggem, Ramtusk), in this file's table order
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree row for row (all 44 rows), and this
        file's names, boss, call, type, slot and stats equal the rows of its four bosses. The docs/ checkout is a
        nested private repo and may be absent (CI): a skip."""
        main = DOCS_DIR / "dungeons" / "razorfen-kraul-rework.md"
        copy = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/razorfen-kraul-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        hub_rows = _table(main, r"^### Loot list", r"^\*\*Hard mode|^## |^### (?!Loot list)", 6)
        copy_rows = _table(copy, r"^### Razorfen Kraul\s*$", r"^\*\*Hard mode", 6)
        self.assertEqual(len(hub_rows), 44)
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
        no declaration overrides one. Robes stay InventoryType 20 (a robe), the Scepter 21 (a main hand, G6 A)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
            if key in RELIC_SUBCLASS:
                self.assertEqual(got, (4, RELIC_SUBCLASS[key], 28), key)
        for tier, built in self.built["rfk_death_speaker_robes"].items():
            self.assertEqual(int(built.row["InventoryType"]), 20, tier)
        for tier, built in self.built["rfk_death_speaker_scepter"].items():
            self.assertEqual(int(built.row["InventoryType"]), 21, tier)  # G6 A: no slot change on an alter
            self.assertEqual(int(built.row["subclass"]), 4, tier)
        if not self.written:
            self.assertEqual(int(self.rows[6682]["InventoryType"]), 20)
            self.assertEqual(int(self.rows[2816]["InventoryType"]), 21)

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
        """A new item takes the highest stock item level of its boss's list: Jargba 33, Aggem 32 and Ramtusk 34;
        Roogug has no stock item and takes Jargba's (QUESTIONS G1 A, ruled by the user 2026-12-10); required level the
        item level - 5 for all four."""
        for boss in (JARGBA, AGGEM, RAMTUSK):
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertEqual([s for _, (b, s, _) in LIST.items() if b == ROOGUG and s is not None], [])  # no stock item
        self.assertEqual(BOSS_LEVEL[ROOGUG], BOSS_LEVEL[JARGBA])  # G1 A: the next boss on the route
        for boss, (level, required) in {ROOGUG: (33, 28), JARGBA: (33, 28), AGGEM: (32, 27), RAMTUSK: (34, 29)}.items():
            self.assertEqual(_boss_levels(boss), (level, required), boss)
        # the stock rows of Aggem and Ramtusk need 27 (the item level - 5 for Aggem only), Jargba's three 25-27
        self.assertEqual({e: STOCK_ROWS[e][1] for e in (6685, 6682, 2816, 6681, 6686, 6687)},
                         {6685: 25, 6682: 26, 2816: 27, 6681: 27, 6686: 27, 6687: 27})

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
        # Roogug's five new items (G1 A): 33 / 28
        for key, (boss, _, _) in LIST.items():
            if boss == ROOGUG:
                row = self.built[key]["normal"].row
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"])), (33, 28), key)

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog, none of them is the new shape 109 (LIST-W's)."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
                    self.assertLessEqual(by_name[name]["shape_id"], 108, f"{key}: {name}")
        # the three-secondary shape: Tusken Helm's Crit/Haste/Versatility (44)
        self.assertEqual({k: d.secondary for k, d in self.decls.items() if d.secondary.count("/") == 2},
                         {"rfk_tusken_helm": "Crit/Haste/Versatility"})
        self.assertEqual(by_name["Crit/Haste/Versatility"]["shape_id"], 44)
        self.assertEqual(by_name["Parry/Haste"]["shape_id"], 90)
        self.assertEqual(by_name["Parry/Mastery"]["shape_id"], 76)
        self.assertEqual(self.decls["rfk_overlords_warblade"].secondary, "Parry/Haste")
        self.assertEqual(self.decls["rfk_libram_of_the_overlords_guard"].secondary, "Parry/Mastery")

    def test_secondary_counts(self):
        """The list's secondary split: six items with one secondary, fourteen with two and one with three (the
        Tusken Helm)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 6, 2: 14, 3: 1})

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
        """Dodge, Parry and Block go on Strength tank gear only (the shape rules check the rest): the sword and the
        libram."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                self.assertEqual(decl.primary, "Strength (Solo)", key)
        self.assertEqual(tank, {"rfk_overlords_warblade", "rfk_libram_of_the_overlords_guard"})

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, relics, jewelry, trinkets, ranged weapons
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
        # the bonus follows the first secondary: Crit leads Gauntlets, Visage and Legguards; Mastery leads the
        # Spaulders (it takes the Haste enchant, no Mastery enchant exists)
        for key, bonus in BONUS.items():
            first = LIST[key][2].split()[1]
            self.assertEqual(bonus, 2874 if first == "Crit" else 3267, key)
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
        is Bind on Pickup on every new item and no ammo on the gun and the crossbow. A stock entry declares none."""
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

    def test_ranged_weapons_need_no_ammo(self):
        """The gun and the crossbow declare `ammo_type=0` (no ammo: the donors' arrows and bullets would otherwise be
        copied) on every tier; no other item sets an ammo type."""
        for key in RANGED:
            self.assertEqual(dict(self.decls[key].columns).get("ammo_type"), 0, key)
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["InventoryType"]), 26, f"{key} {tier}")
        for key, decl in self.decls.items():
            if key not in RANGED:
                self.assertNotIn("ammo_type", dict(decl.columns), key)
        self.assertEqual({k for k, t in TYPES.items() if t[1] == "Ranged"}, RANGED)

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the caster main hand (InventoryType 21, an Intellect primary) takes the 60-100 physical cell on every tier
        scepter = self.decls["rfk_death_speaker_scepter"]
        self.assertEqual(scepter.primary, "Intellect (Solo)")
        for tier, built in self.built["rfk_death_speaker_scepter"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.445, tier)
        # the bucket-step check accepted every other weapon on its live role cell
        for key in ("rfk_thornspike", "rfk_corpsemaker", "rfk_phlogiston_sprayer", "rfk_briarwood_crossbow",
                    "rfk_overlords_warblade"):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_new_effects(self):
        """Volatile Flask and Ramtusk's Broken Tusk declare `spells=` naming a `scale="budget"` Equip spell of
        razorfen_kraul_effects.py, in the list effects' slice 218660-218689, every tier's row carrying exactly that
        one spell on slot 1 (the per-tier copies are made at the write run); nobody else declares a spell; no stock row
        has a spell slot, so nothing is absorbed or kept."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.cooldown, -1, key)  # an Equip aura has no cooldown
            self.assertEqual(spell.scale, "budget", key)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in razorfen_kraul_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        # the two effect items have two different spells
        self.assertEqual(len({self.decls[k].spells[0].spell_id for k in EFFECT_KEYS}), 2)
        # no other tier row of the list has a spell slot (no stock slot is kept, none is absorbed)
        for key, tiers in self.built.items():
            if key in EFFECT_KEYS:
                continue
            for tier, built in tiers.items():
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 0, f"{key} {tier}")

    def test_no_stock_spell_slot(self):
        """No stock row of the six alters has a spell slot (live item_template 2026-12-10), so no declaration keeps or
        absorbs one."""
        if not self.written:
            for entry in STOCK_ENTRIES:
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)

    def test_the_effect_discount_and_limit_category(self):
        """The two effect items pay 0.7 of their budget on every tier and want a shared unique-equipped limit
        category (the write run mints it): nobody else does."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECT_KEYS))
        for key in EFFECT_KEYS:
            for tier, built in self.built[key].items():
                self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.7, f"{key} {tier}")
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
        self.assertEqual(weapons, {"rfk_death_speaker_scepter", "rfk_thornspike", "rfk_corpsemaker",
                                   "rfk_phlogiston_sprayer", "rfk_briarwood_crossbow", "rfk_overlords_warblade"})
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
        """The alters' dead stat lines (Spirit, Spell Power, flat Strength on an Agility mail piece) are not on any
        built row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("rfk_death_speaker_mantle", {"Int", "Crit", "Vers"}),  # Spirit, Spell Power go
                            ("rfk_death_speaker_robes", {"Int", "Haste", "Mastery"}),  # Spirit, Crit go
                            ("rfk_death_speaker_scepter", {"Int", "Mastery"}),  # Spirit, Spell Power go
                            ("rfk_tusken_helm", {"Agi", "Crit", "Haste", "Vers"}),  # Strength goes
                            ("rfk_thornspike", {"Agi", "Proc"}),
                            ("rfk_corpsemaker", {"Str", "Crit"})):
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:  # Strength is gone from the mail helm, Spirit from the three Jargba pieces
            self.assertNotIn("Str", self.built["rfk_tusken_helm"][tier].stats, tier)
            for key in ("rfk_death_speaker_mantle", "rfk_death_speaker_robes", "rfk_death_speaker_scepter"):
                self.assertNotIn("Spi", self.built[key][tier].stats, f"{key} {tier}")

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
        stock item of the doc's type, never another declaration's donor or stock entry nor a crafted set look donor
        (`lib/crafting_sets_data.py`); the visuals are unverified offline. Stats only: the donor's Equip spell is not
        copied (a new item copies the look columns, not spells)."""
        self.assertEqual(len(DONORS), 15)
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
        self.assertEqual(len(set(DONORS.values())), 15)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & STOCK_ENTRIES)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)


if __name__ == "__main__":
    unittest.main()
