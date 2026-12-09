"""
The Wailing Caverns Pit of Fangs and Mutanus boss list items (gear stage WCG-LIST-P):
source/items/wailing_caverns_pit.py.

Checks:
  - the list: 25 items on the dungeon ladder, keys `wc_` (the hard mode items are `wc_hm_`, another file, and the quest
    rewards `wcq_`; this test selects its own keys, never a prefix, because the Winding Chasm list shares it), one
    declaration per stock entry (11 `base=` items, 14 new), the bosses' counts (Lady Anacondra 5, Kresh 6, Lord
    Cobrahn 6, Mutanus the Devourer 8), declared boss by boss in kill order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/wailing-caverns-rework.md
    ## Loot "Loot list" names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present
    (set WAILING_CAVERNS_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's table and the loot copy
    docs/dungeons/dungeon-loot-vanilla.md "### Wailing Caverns" are parsed and compared with this file's tables (names,
    boss, call, type, slot, stats): the two docs agree;
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5 (Mutanus's five at 28 / 23: QUESTIONS G1 A, ruled by the user 2026-12-08); a stock item keeps its
    stock level and required level (pinned from a live read, 2026-12-08); Normal is Rare, Heroic 66 Epic up (66 / 76 /
    86 / 96), Bind on Pickup on every tier (the Gloves of the Fang included: Bind on Equip today);
  - every shape the list names exists (no new shape is needed);
  - jewelry carries secondaries only, the socket picks, new items Bind on Pickup with a look, the cleared and kept
    stock columns, the declared multiplier, the weapons' speed;
  - the Embrace of the Viper pieces: the three Fang pieces keep ItemSet 162 on every tier;
  - the effect: Naralex's Dreamcatcher names a spell of wailing_caverns_effects.py in the right trigger on every tier,
    pays the 0.7 discount and has a shared unique-equipped limit category;
  - the stock spell slots (every one absorbed or replaced), the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_pit_items.py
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

ANACONDRA, KRESH, COBRAHN, MUTANUS = "Anacondra", "Kresh", "Cobrahn", "Mutanus"
BOSS_COUNT = {ANACONDRA: 5, KRESH: 6, COBRAHN: 6, MUTANUS: 8}
BOSS_ORDER = [ANACONDRA, KRESH, COBRAHN, MUTANUS]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-08), required level the item level - 5, Mutanus's included (QUESTIONS G1 A, ruled by the user 2026-12-08: his
# stock rows all need only 20, but his five new items follow the rule, 28 / 23). A G1 B change is one line in
# source/items/wailing_caverns_pit.py (MUTANUS_REQUIRED) and one here (REQUIRED_GAP of Mutanus).
BOSS_LEVEL = {ANACONDRA: 23, KRESH: 20, COBRAHN: 24, MUTANUS: 28}
REQUIRED_GAP = {ANACONDRA: 5, KRESH: 5, COBRAHN: 5, MUTANUS: 5}

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "wc_serpents_shoulders": (ANACONDRA, 5404, "Agi Vers Mastery"),
    "wc_belt_of_the_fang": (ANACONDRA, 10412, "Agi Mastery Vers"),
    "wc_bramblethorn_legplates": (ANACONDRA, None, "Str Vers Mastery"),
    "wc_sowers_handwraps": (ANACONDRA, None, "Spi Haste CDH"),
    "wc_dreamseed_pendant": (ANACONDRA, None, "Haste Mastery"),
    "wc_worn_turtle_shell_shield": (KRESH, 6447, "Str Block Vers"),
    "wc_kreshs_back": (KRESH, 13245, "Int Crit Mastery"),
    "wc_ancient_shell_pauldrons": (KRESH, None, "Str Dodge Mastery"),
    "wc_ricochet_greaves": (KRESH, None, "Agi Haste Vers"),
    "wc_snapjaw_cleaver": (KRESH, None, "Str Crit"),
    "wc_tidewashed_wristwraps": (KRESH, None, "Int Haste Vers"),
    "wc_robe_of_the_moccasin": (COBRAHN, 6465, "Spi Crit Mastery"),
    "wc_cobrahns_grasp": (COBRAHN, 6460, "Agi Crit Vers"),
    "wc_leggings_of_the_fang": (COBRAHN, 10410, "Agi Crit Proc"),
    "wc_gloves_of_the_fang": (COBRAHN, 10413, "Agi Haste Vers"),
    "wc_dreamfang": (COBRAHN, None, "Int Haste"),
    "wc_twin_soul_band": (COBRAHN, None, "Crit CDH"),
    "wc_slime_encrusted_pads": (MUTANUS, 6461, "Int Haste Proc"),
    "wc_deep_fathom_ring": (MUTANUS, 6463, "Haste Vers"),
    "wc_mutant_scale_breastplate": (MUTANUS, 6627, "Agi Crit Mastery Haste"),
    "wc_devourers_jawplate": (MUTANUS, None, "Str Parry Vers"),
    "wc_leggings_of_the_long_sleep": (MUTANUS, None, "Int Crit Vers"),
    "wc_nightmare_thorn": (MUTANUS, None, "Agi Crit Haste Proc"),
    "wc_libram_of_the_awakening": (MUTANUS, None, "Str Haste Mastery"),
    "wc_naralexs_dreamcatcher": (MUTANUS, None, "Spi Crit"),
}
NAMES = {
    "wc_serpents_shoulders": "Serpent's Shoulders",
    "wc_belt_of_the_fang": "Belt of the Fang",
    "wc_bramblethorn_legplates": "Bramblethorn Legplates",
    "wc_sowers_handwraps": "Sower's Handwraps",
    "wc_dreamseed_pendant": "Dreamseed Pendant",
    "wc_worn_turtle_shell_shield": "Worn Turtle Shell Shield",
    "wc_kreshs_back": "Kresh's Back",
    "wc_ancient_shell_pauldrons": "Ancient Shell Pauldrons",
    "wc_ricochet_greaves": "Ricochet Greaves",
    "wc_snapjaw_cleaver": "Snapjaw Cleaver",
    "wc_tidewashed_wristwraps": "Tidewashed Wristwraps",
    "wc_robe_of_the_moccasin": "Robe of the Moccasin",
    "wc_cobrahns_grasp": "Cobrahn's Grasp",
    "wc_leggings_of_the_fang": "Leggings of the Fang",
    "wc_gloves_of_the_fang": "Gloves of the Fang",
    "wc_dreamfang": "Dreamfang",
    "wc_twin_soul_band": "Twin Soul Band",
    "wc_slime_encrusted_pads": "Slime-encrusted Pads",
    "wc_deep_fathom_ring": "Deep Fathom Ring",
    "wc_mutant_scale_breastplate": "Mutant Scale Breastplate",
    "wc_devourers_jawplate": "Devourer's Jawplate",
    "wc_leggings_of_the_long_sleep": "Leggings of the Long Sleep",
    "wc_nightmare_thorn": "Nightmare Thorn",
    "wc_libram_of_the_awakening": "Libram of the Awakening",
    "wc_naralexs_dreamcatcher": "Naralex's Dreamcatcher",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "wc_serpents_shoulders": ("Leather", "Shoulder"),
    "wc_belt_of_the_fang": ("Leather", "Waist"),
    "wc_bramblethorn_legplates": ("Plate", "Legs"),
    "wc_sowers_handwraps": ("Cloth", "Hands"),
    "wc_dreamseed_pendant": ("Neck", "Neck"),
    "wc_worn_turtle_shell_shield": ("Shield", "Off-hand"),
    "wc_kreshs_back": ("Shield", "Off-hand"),
    "wc_ancient_shell_pauldrons": ("Plate", "Shoulder"),
    "wc_ricochet_greaves": ("Mail", "Feet"),
    "wc_snapjaw_cleaver": ("Axe", "One-hand"),
    "wc_tidewashed_wristwraps": ("Leather", "Wrist"),
    "wc_robe_of_the_moccasin": ("Cloth", "Chest"),
    "wc_cobrahns_grasp": ("Mail", "Waist"),
    "wc_leggings_of_the_fang": ("Leather", "Legs"),
    "wc_gloves_of_the_fang": ("Leather", "Hands"),
    "wc_dreamfang": ("Dagger", "One-hand"),
    "wc_twin_soul_band": ("Ring", "Finger"),
    "wc_slime_encrusted_pads": ("Cloth", "Shoulder"),
    "wc_deep_fathom_ring": ("Ring", "Finger"),
    "wc_mutant_scale_breastplate": ("Mail", "Chest"),
    "wc_devourers_jawplate": ("Plate", "Head"),
    "wc_leggings_of_the_long_sleep": ("Leather", "Legs"),
    "wc_nightmare_thorn": ("Polearm", "Two-hand"),
    "wc_libram_of_the_awakening": ("Relic", "Relic"),
    "wc_naralexs_dreamcatcher": ("Trinket", "Trinket"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Leather", "Shoulder"): {(4, 2, 3)}, ("Leather", "Waist"): {(4, 2, 6)}, ("Leather", "Wrist"): {(4, 2, 9)},
    ("Leather", "Legs"): {(4, 2, 7)}, ("Leather", "Hands"): {(4, 2, 10)},
    ("Plate", "Legs"): {(4, 4, 7)}, ("Plate", "Shoulder"): {(4, 4, 3)}, ("Plate", "Head"): {(4, 4, 1)},
    ("Cloth", "Hands"): {(4, 1, 10)}, ("Cloth", "Chest"): {(4, 1, 5), (4, 1, 20)}, ("Cloth", "Shoulder"): {(4, 1, 3)},
    ("Mail", "Feet"): {(4, 3, 8)}, ("Mail", "Waist"): {(4, 3, 6)}, ("Mail", "Chest"): {(4, 3, 5), (4, 3, 20)},
    ("Neck", "Neck"): {(4, 0, 2)}, ("Ring", "Finger"): {(4, 0, 11)}, ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Shield", "Off-hand"): {(4, 6, 14)}, ("Relic", "Relic"): {(4, 7, 28), (4, 8, 28), (4, 9, 28)},
    ("Axe", "One-hand"): {(2, 0, 13)}, ("Dagger", "One-hand"): {(2, 15, 13)}, ("Polearm", "Two-hand"): {(2, 6, 17)},
}
# The relic subclass the doc's "Retribution libram" calls for (libram 7).
RELIC_SUBCLASS = {"wc_libram_of_the_awakening": 7}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Lady Anacondra": ANACONDRA, "Kresh": KRESH, "Lord Cobrahn": COBRAHN, "Mutanus the Devourer": MUTANUS}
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

# The 11 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# The live stock rows, read 2026-12-08 (HANDOFF 1.3): (item level, required level, quality). All Rare; every boss's
# required level is the item level - 5 but Mutanus's three, which are all 20.
STOCK_ROWS = {
    5404: (23, 18, 3), 10412: (21, 16, 3), 6447: (20, 15, 3), 13245: (20, 15, 3), 6465: (22, 17, 3),
    6460: (24, 19, 3), 10410: (23, 18, 3), 10413: (19, 14, 3), 6461: (27, 20, 3), 6463: (26, 20, 3),
    6627: (28, 20, 3),
}
# bonding (live 2026-12-08): Bind on Pickup (1) everywhere but the Gloves of the Fang, Bind on Equip (2).
STOCK_BONDING = {entry: 1 for entry in STOCK_ROWS} | {10413: 2}
# the stock ItemSet column: the five Fang pieces carry 162, the three of this file keep it on every tier
STOCK_ITEMSET = {entry: 0 for entry in STOCK_ROWS} | {10412: 162, 10410: 162, 10413: 162}
FANG_PIECES = {"wc_belt_of_the_fang": 162, "wc_leggings_of_the_fang": 162, "wc_gloves_of_the_fang": 162}
# the stock Flags column: Deep Fathom Ring carries 0x80000 (unique-equipped), kept (QUESTIONS G15 A)
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS} | {6463: 0x80000}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    5404: ((3, 7), (7, 7)), 10412: ((3, 5), (7, 7)), 6447: (), 13245: ((12, 3), (7, 6)),
    6465: ((6, 5), (45, 5), (7, 10)), 6460: ((4, 6), (3, 2), (7, 8)), 10410: ((4, 3), (3, 6), (7, 10)),
    10413: ((3, 2), (4, 2), (7, 7)), 6461: (), 6463: ((6, 4), (5, 2), (7, 6)), 6627: ((4, 12), (7, 11)),
}
# armor and block of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries
# over by accident)
STOCK_ARMOR = {5404: 60, 10412: 42, 6447: 513, 13245: 471, 6465: 32, 6460: 93, 10410: 70, 10413: 44, 6461: 34,
               6463: 0, 6627: 185}
STOCK_BLOCK = {6447: 9, 13245: 9}
# Stock spell slots: (slot, spell id, trigger) per entry from the live rows. Slime-encrusted Pads' 21619 (+5 mana per
# 5 sec, shared with 40 other items) is dropped: the item simply loses its slot.
STOCK_SPELLS = {6461: ((1, 21619, 1),)}

# One socketed standalone piece per boss (the doc names none: designer question). The first socket is red, blue on tank
# gear; the bonuses are stock +4 ratings (2874 Crit, 2871 Dodge).
SOCKETS = {
    "wc_bramblethorn_legplates": (R,),     # Anacondra, Plate Strength legs
    "wc_ancient_shell_pauldrons": (B,),    # Kresh, Plate Tank shoulder
    "wc_cobrahns_grasp": (R,),             # Cobrahn, Mail Agility waist
    "wc_devourers_jawplate": (B,),         # Mutanus, Plate Tank head
}
BONUS = {
    "wc_bramblethorn_legplates": 2874, "wc_ancient_shell_pauldrons": 2871, "wc_cobrahns_grasp": 2874,
    "wc_devourers_jawplate": 2871,
}
TANK_SOCKETS = {"wc_ancient_shell_pauldrons", "wc_devourers_jawplate"}
# Two-handers, trinkets, jewelry, relics, shields and the three Fang set pieces never carry a socket.
NEVER_SOCKETS = {"wc_dreamseed_pendant", "wc_worn_turtle_shell_shield", "wc_kreshs_back", "wc_twin_soul_band",
                 "wc_deep_fathom_ring", "wc_nightmare_thorn", "wc_libram_of_the_awakening",
                 "wc_naralexs_dreamcatcher", "wc_belt_of_the_fang", "wc_leggings_of_the_fang",
                 "wc_gloves_of_the_fang"}
# Jewelry (ring, neck) carries secondaries only.
JEWELRY = {"wc_dreamseed_pendant", "wc_twin_soul_band", "wc_deep_fathom_ring"}
NO_PRIMARY = JEWELRY
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "wc_bramblethorn_legplates": 8143, "wc_sowers_handwraps": 6565, "wc_dreamseed_pendant": 5002,
    "wc_ancient_shell_pauldrons": 14841, "wc_ricochet_greaves": 9784, "wc_snapjaw_cleaver": 4949,
    "wc_tidewashed_wristwraps": 14569, "wc_dreamfang": 899, "wc_twin_soul_band": 11967,
    "wc_devourers_jawplate": 14843, "wc_leggings_of_the_long_sleep": 5422, "wc_nightmare_thorn": 12989,
    "wc_libram_of_the_awakening": 27983, "wc_naralexs_dreamcatcher": 2922,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: the Gloves of the Fang
# turn Bind on Pickup (stock: Bind on Equip).
CLEARED = {"wc_gloves_of_the_fang": {"bonding": 1}}
# The caster dagger below level 60 that takes the 60-100 cell on every tier.
DECLARED_MULTS = {"wc_dreamfang": 0.445}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system; no stock DPS exists: all three
# weapons are new).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "wc_snapjaw_cleaver": (13.46, 47.95),
    "wc_dreamfang": (15.60, 48.00),
    "wc_nightmare_thorn": (24.16, 61.11),
}

# Effect items. key -> the item spell's trigger (wailing_caverns_effects.py: the item spell of the family, never a
# helper). The list effects' slice of the `wailing_caverns_items` reservation is
# 218560-218589.
EFFECT_KEYS = {"wc_naralexs_dreamcatcher": SpellTrigger.ON_EQUIP}
EFFECT_SPELL_SLICE = range(218560, 218590)
# the spell the declaration names: Naralex's Dreamcatcher 218569 (the family's Pleasant Dream is 218570, a helper)
EFFECT_SPELLS = {"wc_naralexs_dreamcatcher": 218569}


def _boss_levels(boss: str) -> tuple[int, int]:
    """(item level, required level) of a new item on `boss`."""
    return BOSS_LEVEL[boss], BOSS_LEVEL[boss] - REQUIRED_GAP[boss]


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


class WailingCavernsPitItemsTest(unittest.TestCase):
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
        self.assertEqual(len(self.decls), 25)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 11)
        self.assertEqual(len(self.decls) - len(bases), 14)  # fourteen new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("wc_") and not key.startswith("wc_hm_"), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared boss by boss in kill order (Anacondra, Kresh, Cobrahn, Mutanus), in this file's table order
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
        """The hub doc's list and the dungeon-loot copy, parsed: names, boss, call, type, slot and stats equal this
        file's tables, and the two docs agree. The docs/ checkout is a nested private repo and may be absent (CI): a
        skip."""
        main = DOCS_DIR / "dungeons" / "wailing-caverns-rework.md"
        copy = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/wailing-caverns-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        parsed = {}
        for cells in _table(main, r"^### Loot list", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            if boss not in DOC_BOSS:
                continue
            parsed[item.strip("*")] = (DOC_BOSS[boss], call, kind, slot, _short(stats))
        self.assertEqual(set(parsed), set(by_name))
        # the tracker copy: the same columns
        copied = {}
        for cells in _table(copy, r"^### Wailing Caverns\s*$", r"^\*\*Hard mode", 6):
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
        no declaration overrides one. Robe of the Moccasin stays InventoryType 20 (a robe)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
            if key in RELIC_SUBCLASS:
                self.assertEqual(got, (4, RELIC_SUBCLASS[key], 28), key)
        self.assertEqual(int(self.rows[6465]["InventoryType"]), 20)
        for tier, built in self.built["wc_robe_of_the_moccasin"].items():
            self.assertEqual(int(built.row["InventoryType"]), 20, tier)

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
            self.assertEqual(decl.quality, Quality.RARE, key)  # Rare on Normal, never Uncommon or Epic

    def test_stock_levels(self):
        """A stock item keeps its stock level and required level, so no declaration sets a level; the stock rows are
        Rare, Bind on Pickup (the Gloves of the Fang apart: Bind on Equip, declared Bind on Pickup), with no suffix, no
        random property, no resistance, no class restriction and no limit category."""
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
                continue  # the write run rewrote the live rows (bonding, cleared columns)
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
            self.assertEqual(int(row["block"]), STOCK_BLOCK.get(decl.base, 0), key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list: Anacondra 23, Kresh 20, Cobrahn 24 and
        Mutanus 28; required level the item level - 5 for all four, Mutanus's included (G1 A), though his three stock
        rows need only 20."""
        for boss in BOSS_ORDER:
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        # every boss but Mutanus: the stock rows already follow "required = level - 5"
        for key, (boss, stock, _) in LIST.items():
            if stock is not None and boss != MUTANUS:
                self.assertEqual(STOCK_ROWS[stock][1], STOCK_ROWS[stock][0] - 5, key)
        self.assertEqual({STOCK_ROWS[s][1] for _, (b, s, _) in LIST.items() if b == MUTANUS and s is not None}, {20})
        self.assertEqual(REQUIRED_GAP[MUTANUS], 5)  # G1 A (G1 B would be 8: 28 / 20)
        for key, decl in self.decls.items():
            if decl.base is None:
                boss = LIST[key][0]
                want = BOSS_LEVEL[boss] - REQUIRED_GAP[boss]
                if boss == MUTANUS:
                    self.assertEqual(decl.required_level, want, key)
                else:
                    self.assertIsNone(decl.required_level, key)  # the DSL default, item level - 5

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
                self.assertEqual(int(built.row["bonding"]), 1, f"{key} {tier}")  # BoP on every tier, Gloves too
            self.assertTrue(int(self.built[key]["heroic"].row["Flags"]) & 0x8, key)  # the stock Heroic flag
            self.assertFalse(int(normal.row["Flags"]) & 0x8, key)
        # Mutanus's five new items (G1 A) and the stock rows that stay 26-28 / 20
        for key in ("wc_devourers_jawplate", "wc_leggings_of_the_long_sleep", "wc_nightmare_thorn",
                    "wc_libram_of_the_awakening", "wc_naralexs_dreamcatcher"):
            row = self.built[key]["normal"].row
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"])), (28, 23), key)
        for key, level in (("wc_slime_encrusted_pads", (27, 20)), ("wc_deep_fathom_ring", (26, 20)),
                           ("wc_mutant_scale_breastplate", (28, 20))):
            row = self.built[key]["normal"].row
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"])), level, key)

    def test_the_gloves_of_the_fang(self):
        """The Gloves are Bind on Equip today and Bind on Pickup on every tier (loot ruling 31 A, like the other four
        Fang pieces): the one column the declaration sets, the Normal tier included; stock level 19 / 14 (G3 A)."""
        decl = self.decls["wc_gloves_of_the_fang"]
        self.assertEqual(dict(decl.columns), {"bonding": 1})
        self.assertIsNone(decl.ilvl)
        if not self.written:
            self.assertEqual(int(self.rows[10413]["bonding"]), 2)
        for tier, built in self.built["wc_gloves_of_the_fang"].items():
            self.assertEqual(int(built.row["bonding"]), 1, tier)
        normal = self.built["wc_gloves_of_the_fang"]["normal"].row
        self.assertEqual((int(normal["ItemLevel"]), int(normal["RequiredLevel"])), (19, 14))

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog (shapes end at 108 since Dire Maul): no new shape."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        self.assertEqual(max(shape["shape_id"] for shape in catalog.values()) >= 108, True)
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
                    self.assertLessEqual(by_name[name]["shape_id"], 108, f"{key}: {name}")
        # the three-secondary shapes: the stock Crit/Haste/Mastery (42) and Crit/Haste/Proc (106)
        self.assertEqual({k: d.secondary for k, d in self.decls.items() if d.secondary.count("/") == 2},
                         {"wc_mutant_scale_breastplate": "Crit/Haste/Mastery", "wc_nightmare_thorn": "Crit/Haste/Proc"})
        self.assertEqual(by_name["Crit/Haste/Mastery"]["shape_id"], 42)
        self.assertEqual(by_name["Crit/Haste/Proc"]["shape_id"], 106)
        self.assertEqual(by_name["Parry/Versatility (Any)"]["shape_id"], 83)
        self.assertEqual(self.decls["wc_devourers_jawplate"].secondary, "Parry/Versatility (Any)")

    def test_secondary_counts(self):
        """The list's secondary split: three items with one secondary (the cleaver, the dagger and the trinket), twenty
        with two and two with three (the breastplate and the polearm)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 3, 2: 20, 3: 2})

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
        """Dodge, Parry and Block go on Strength tank gear only (the shape rules check the rest)."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                self.assertEqual(decl.primary, "Strength (Solo)", key)
        self.assertEqual(tank, {"wc_worn_turtle_shell_shield", "wc_ancient_shell_pauldrons",
                                "wc_devourers_jawplate"})
        self.assertEqual(self.decls["wc_kreshs_back"].primary, "Intellect (Solo)")  # the caster shield

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # shields, two-handers, relics, jewelry, trinkets, Fang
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
        for key, sockets in SOCKETS.items():  # the tank pieces are blue, the damage and healing pieces red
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
        """The list changes no stock entry's class, subclass or slot; the only column a declaration sets is Bind on
        Pickup (every new item, and the Gloves of the Fang). The Fang pieces keep the stock row's ItemSet 162 (it is
        not declared), the Deep Fathom Ring keeps its stock unique-equipped flag (not declared)."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(CLEARED.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
            self.assertNotIn("itemset", columns, key)
            self.assertNotIn("Flags", columns, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})

    def test_the_deep_fathom_ring_keeps_its_unique_flag(self):
        """G15 A: the stock unique-equipped flag (0x80000) stays on the Normal row and every minted tier; no limit
        category comes with it (a Normal and a Heroic copy can still be worn together)."""
        decl = self.decls["wc_deep_fathom_ring"]
        self.assertIsNone(decl.unique_equip)
        self.assertIsNone(decl.spells)
        for tier, built in self.built["wc_deep_fathom_ring"].items():
            self.assertTrue(int(built.row["Flags"]) & 0x80000, tier)
        for key, tiers in self.built.items():
            if key != "wc_deep_fathom_ring":
                for tier, built in tiers.items():
                    self.assertFalse(int(built.row["Flags"]) & 0x80000, f"{key} {tier}")

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix and no class restriction."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")  # no class restriction

    def test_no_ranged_weapon(self):
        """No weapon here is a ranged one: the list's weapons are an axe, a dagger and a polearm (all new, no ammo)."""
        self.assertEqual({k for k, t in TYPES.items() if t[1] == "Ranged"}, set())
        for key, decl in self.decls.items():
            self.assertNotIn("ammo_type", dict(decl.columns), key)

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the caster dagger (InventoryType 13, an Intellect primary) takes the 60-100 physical cell on every tier
        dagger = self.decls["wc_dreamfang"]
        self.assertEqual(int(self.rows[dagger.like]["InventoryType"]), 13)
        self.assertEqual(dagger.primary, "Intellect (Solo)")
        for tier, built in self.built["wc_dreamfang"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.445, tier)
        # no other weapon or shield declares one (Kresh's Back, the cleaver, the polearm and the Turtle Shell Shield
        # read their own cells)
        for key in ("wc_snapjaw_cleaver", "wc_nightmare_thorn", "wc_worn_turtle_shell_shield", "wc_kreshs_back"):
            self.assertIsNone(self.decls[key].budget_mult, key)

    # --- the Embrace of the Viper pieces --------------------------------------------------------------------------

    def test_the_fang_set_pieces(self):
        """The three Fang pieces keep the stock ItemSet 162 on every tier (the server counts worn pieces by
        `itemset`; wailing_caverns_sets.py restates the set), pay the 0.9 set discount on every tier, and carry no
        unique flag (five different slots: no piece counts twice) and no socket; no other item of the list is a set
        piece."""
        for key, decl in self.decls.items():
            if key in FANG_PIECES:
                self.assertIsNotNone(decl.base, key)  # a stock piece: the stock row's itemset is kept, not declared
                self.assertEqual(int(self.rows[decl.base]["itemset"]) if not self.written else 162, 162, key)
                self.assertIsNone(decl.unique_equip, key)
                for tier, built in self.built[key].items():
                    self.assertEqual(int(built.row["itemset"]), FANG_PIECES[key], f"{key} {tier}")
                    self.assertAlmostEqual(float(built.breakdown["set_discount"]), 0.9, msg=f"{key} {tier}")
            else:
                for tier, built in self.built[key].items():
                    self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                    self.assertAlmostEqual(float(built.breakdown["set_discount"]), 1.0, msg=f"{key} {tier}")
        # the other two Fang pieces are the Chasm list's (Armor of the Fang 6473, Footpads of the Fang 10411)
        self.assertEqual({d.base for d in self.others if d.key in ("wc_armor_of_the_fang", "wc_footpads_of_the_fang")},
                         {6473, 10411})
        self.assertEqual(sorted(STOCK_ITEMSET[e] for e in STOCK_ENTRIES if STOCK_ITEMSET[e]), [162, 162, 162])

    def test_the_stock_spell_slots_are_absorbed(self):
        """Every stock spell slot of the 11 stock rows is folded into the budget (`absorbed_spell_slots`): Slime-
        encrusted Pads' +5 mana per 5 sec (21619, shared with 40 other items) is the only one, and the item simply
        drops its slot; no declaration keeps a stock spell. The stock entry keeps the slot in the database (the server
        clears it at boot, lib/item_emit.py), every minted tier has it cleared."""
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
            if decl.base is None:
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
        for tier, built in self.built["wc_slime_encrusted_pads"].items():  # 21619 is on no minted tier
            self.assertNotIn(21619, {int(built.row[f"spellid_{n}"]) for n in range(1, 6)} - (
                {21619} if tier == "normal" and not self.written else set()), tier)

    # --- the effect -----------------------------------------------------------------------------------------------

    def test_the_new_effect(self):
        """Naralex's Dreamcatcher declares `spells=` naming a `scale="budget"` Equip spell of
        wailing_caverns_effects.py, in the list slice 218560-218589, the item spell of its family (never a helper),
        every tier's row carrying exactly that one spell on slot 1 (the per-tier copies are made at the write run)."""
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
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in wailing_caverns_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            self.assertNotEqual(spell.spell_id, 21619, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        # no other declaration of this list writes its own spells
        for key, decl in self.decls.items():
            if key not in EFFECT_KEYS:
                self.assertIsNone(decl.spells, key)

    def test_the_effect_discount_and_limit_category(self):
        """The one effect item pays 0.7 of its budget on every tier and wants a shared unique-equipped limit category
        (the write run mints it): nobody else does (the Fang pieces need none, the Deep Fathom Ring keeps its stock
        flag instead)."""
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
        """The 60-100 cell the declared multiplier stands for exists in the lock (the earlier lists froze it); no
        physical fallback was needed."""
        frozen_now = self.cells.frozen
        self.assertIn(("physical", 13, 3, 1), frozen_now)
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the donor's, the Heroic tier reads more than
        the Normal one, none is zero, and the built DPS is pinned (no stock DPS exists: all three weapons are new)."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(weapons, {"wc_snapjaw_cleaver", "wc_dreamfang", "wc_nightmare_thorn"})
        for key in weapons:
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            self.assertEqual(int(normal.row["delay"]), int(self.rows[decl.like]["delay"]), key)
            self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
            self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        self.assertEqual(set(BUILT_DPS), weapons)
        # armor, shields and jewelry carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Defense, Spell Power, flat Strength on Agility gear and the like) are not on any
        built row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("wc_kreshs_back", {"Int", "Crit", "Mastery"}),  # Defense goes
                            ("wc_robe_of_the_moccasin", {"Spi", "Crit", "Mastery"}),  # Spell Power goes
                            ("wc_cobrahns_grasp", {"Agi", "Crit", "Vers"}),  # Strength goes
                            ("wc_leggings_of_the_fang", {"Agi", "Crit", "Proc"}),
                            ("wc_gloves_of_the_fang", {"Agi", "Haste", "Vers"}),
                            ("wc_mutant_scale_breastplate", {"Agi", "Crit", "Haste", "Mastery"}),
                            ("wc_deep_fathom_ring", {"Haste", "Vers"})):  # Spirit and Intellect go
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:  # the two shields had no stats or Defense only
            self.assertNotIn("Str", self.built["wc_kreshs_back"][tier].stats, tier)
            self.assertIn("Str", self.built["wc_worn_turtle_shell_shield"][tier].stats, tier)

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
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay): a
        stock item of the doc's type, never another declaration's donor or stock entry nor a crafted set look donor
        (`lib/crafting_sets_data.py`); the visuals are unverified offline. Stats only: the donor's Equip spell is not
        copied (a new item copies the look columns, not spells)."""
        self.assertEqual(len(DONORS), 14)
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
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
        self.assertFalse(set(DONORS.values()) & STOCK_ENTRIES)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)


if __name__ == "__main__":
    unittest.main()
