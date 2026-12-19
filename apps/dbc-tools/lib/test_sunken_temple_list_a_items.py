"""
The Sunken Temple list A items (gear stage STG-LIST-A: Dreamscythe, the Weaver, Morphaz and Hazzas, Atal'alarion):
source/items/sunken_temple_list_a.py.

Checks:
  - the list: 16 items on the dungeon ladder, keys `sunk_` (the hard mode items are `sunk_hm_`, the quest rewards
    `sunkq_`; this test selects its own keys, never a prefix, because lists B and C share it), one declaration per stock
    entry (11 `base=` items, 5 new), the bosses' counts (Dreamscythe 4, Weaver 5, Morphaz and Hazzas 4, Atal'alarion
    3), declared boss by boss in route order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/sunken-temple-rework.md
    ## Loot names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    SUNKEN_TEMPLE_GEAR_DOCS_DIR to the docs root, the test appends `dungeons/` itself) the hub's table and the loot copy
    docs/dungeons/dungeon-loot-vanilla.md "### Sunken Temple" are parsed: the two docs agree row for row (51 rows) and
    this file's table equals the rows of its four bosses (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5; a stock item keeps its stock level and required level (pinned from a live read, 2026-12-18, before
    the write run); Normal is Rare, Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists (no new shape is needed in this list: Firebreather's Parry/Proc is 77);
  - the jewelry carries secondaries only, no socket is declared (the Knuckles' socket was dropped: see the module
    docstring), new items Bind on Pickup with a look, the weapons' speed, the declared multipliers (none) and the G5
    Normal DPS lifts;
  - the alter columns on every tier: no random property (RandomProperty=0 on the three rows that carry one), no
    resistance, AllowableClass -1, FlagsExtra 0 and AllowableRace -1 (B28: no faction or class bit), Flags as stock (0);
  - the effects: the three weapon procs name a `scale="budget"` spell of sunken_temple_effects.py, no other item has a
    spell; each rebuilt proc replaces the stock slot (15662, 16413, 14118, which stay untouched);
  - the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration and in the quest reward lock, not
    one of this stage's 39 stock entries, not a crafted-set look, and (when the docs are present) not named in the
    Sunken Temple, Molten Core or T1 raid designs.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding, random properties) are pinned only while no lock line holds one of this list's keys; names exclude
this list's own minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunken_temple_list_a_items.py
"""

from __future__ import annotations

import glob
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

DOCS_DIR = Path(os.environ.get("SUNKEN_TEMPLE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DUNGEONS_DIR = DOCS_DIR / "dungeons"

DREAMSCYTHE, WEAVER, MORPHAZ_HAZZAS, ATALALARION = "Dreamscythe", "Weaver", "Morphaz and Hazzas", "Atalalarion"
BOSS_COUNT = {DREAMSCYTHE: 4, WEAVER: 5, MORPHAZ_HAZZAS: 4, ATALALARION: 3}
BOSS_ORDER = [DREAMSCYTHE, WEAVER, MORPHAZ_HAZZAS, ATALALARION]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-18), required level the item level - 5. Atal'alarion has no new item. A change is one line in
# source/items/sunken_temple_list_a.py and one here.
BOSS_LEVEL = {DREAMSCYTHE: 54, WEAVER: 54, MORPHAZ_HAZZAS: 53}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "sunk_smoldering_claw": (DREAMSCYTHE, 12243, "Agi Vers"),
    "sunk_firebreather": (DREAMSCYTHE, 10797, "Str Parry Proc"),
    "sunk_nightfall_drape": (DREAMSCYTHE, 12465, "Str Dodge Vers"),
    "sunk_scalespitter": (DREAMSCYTHE, None, "Agi Crit CDH"),
    "sunk_drakestone": (WEAVER, 10796, "Int Haste CDH"),
    "sunk_dawnspire_cord": (WEAVER, 12466, "Spi Haste Vers"),
    "sunk_drakeclaw_band": (WEAVER, 10795, "Vers Mastery"),
    "sunk_fatebinders_knuckles": (WEAVER, None, "Str Crit Vers"),
    "sunk_fatebinders_needle": (WEAVER, None, "Agi Vers"),
    "sunk_drakefang_butcher": (MORPHAZ_HAZZAS, 12463, "Str Crit Mastery"),
    "sunk_bloodfire_talons": (MORPHAZ_HAZZAS, 12464, "Int Haste CDH"),
    "sunk_wingbolt_repeater": (MORPHAZ_HAZZAS, None, "Agi Vers Mastery"),
    "sunk_idol_of_the_lucid_dream": (MORPHAZ_HAZZAS, None, "Int Vers CDH"),
    "sunk_atalalarions_tusk_ring": (ATALALARION, 10798, "Str Crit Mastery"),
    "sunk_headspike": (ATALALARION, 10799, "Str Haste Vers"),
    "sunk_darkwater_bracers": (ATALALARION, 10800, "Agi Haste Mastery"),
}
NAMES = {
    "sunk_smoldering_claw": "Smoldering Claw",
    "sunk_firebreather": "Firebreather",
    "sunk_nightfall_drape": "Nightfall Drape",
    "sunk_scalespitter": "Scalespitter",
    "sunk_drakestone": "Drakestone",
    "sunk_dawnspire_cord": "Dawnspire Cord",
    "sunk_drakeclaw_band": "Drakeclaw Band",
    "sunk_fatebinders_knuckles": "Fatebinder's Knuckles",
    "sunk_fatebinders_needle": "Fatebinder's Needle",
    "sunk_drakefang_butcher": "Drakefang Butcher",
    "sunk_bloodfire_talons": "Bloodfire Talons",
    "sunk_wingbolt_repeater": "Wingbolt Repeater",
    "sunk_idol_of_the_lucid_dream": "Idol of the Lucid Dream",
    "sunk_atalalarions_tusk_ring": "Atal'alarion's Tusk Ring",
    "sunk_headspike": "Headspike",
    "sunk_darkwater_bracers": "Darkwater Bracers",
}
# The doc's (Type, Slot) cells per item (the doc's spelling).
TYPES = {
    "sunk_smoldering_claw": ("Polearm", "Two-hand"),
    "sunk_firebreather": ("Sword", "One-hand"),
    "sunk_nightfall_drape": ("Cloak", "Back"),
    "sunk_scalespitter": ("Gun", "Ranged"),
    "sunk_drakestone": ("Held in off-hand", "Off-hand"),
    "sunk_dawnspire_cord": ("Cloth", "Waist"),
    "sunk_drakeclaw_band": ("Ring", "Finger"),
    "sunk_fatebinders_knuckles": ("Fist weapon", "One-hand"),
    "sunk_fatebinders_needle": ("Thrown", "Ranged"),
    "sunk_drakefang_butcher": ("Sword", "Two-hand"),
    "sunk_bloodfire_talons": ("Leather", "Hands"),
    "sunk_wingbolt_repeater": ("Crossbow", "Ranged"),
    "sunk_idol_of_the_lucid_dream": ("Relic", "Relic"),
    "sunk_atalalarions_tusk_ring": ("Plate", "Waist"),
    "sunk_headspike": ("Polearm", "Two-hand"),
    "sunk_darkwater_bracers": ("Leather", "Wrist"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Polearm", "Two-hand"): {(2, 6, 17)},
    ("Sword", "One-hand"): {(2, 7, 13)},
    ("Sword", "Two-hand"): {(2, 8, 17)},
    ("Cloak", "Back"): {(4, 1, 16)},
    ("Gun", "Ranged"): {(2, 3, 26)},
    ("Crossbow", "Ranged"): {(2, 18, 26)},
    ("Thrown", "Ranged"): {(2, 16, 25)},
    ("Held in off-hand", "Off-hand"): {(4, 0, 23)},
    ("Cloth", "Waist"): {(4, 1, 6)},
    ("Plate", "Waist"): {(4, 4, 6)},
    ("Ring", "Finger"): {(4, 0, 11)},
    ("Fist weapon", "One-hand"): {(2, 13, 13)},
    ("Leather", "Hands"): {(4, 2, 10)},
    ("Leather", "Wrist"): {(4, 2, 9)},
    ("Relic", "Relic"): {(4, 8, 28)},
}
# The doc's Boss column spelling -> this file's boss keys (the hub and the tracker agree).
DOC_BOSS = {"Dreamscythe": DREAMSCYTHE, "Weaver": WEAVER, "Morphaz and Hazzas": MORPHAZ_HAZZAS,
            "Atal'alarion": ATALALARION}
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
# This stage's 39 stock entries (the three lists' alters): never a look donor (HANDOFF 3.4 (d)). Lists B and C own the
# other 28 alters.
STAGE_STOCK = STOCK_ENTRIES | {
    10806, 10807, 10808, 10803, 10804, 10805, 10838, 10842, 10843, 10844, 10845, 10846, 12462,      # list B
    10828, 10829, 10833, 10835, 10836, 10837, 10847, 10783, 10784, 10785, 10786, 10787, 10788,      # list C
    10801, 10802,
}
# The live stock rows, read 2026-12-18 (HANDOFF 1.3): (item level, required level, quality). All Rare.
STOCK_ROWS = {12243: (54, 49, 3), 10797: (53, 48, 3), 12465: (53, 48, 3), 10796: (54, 49, 3), 12466: (53, 48, 3),
              10795: (54, 49, 3), 12463: (53, 48, 3), 12464: (53, 48, 3), 10798: (51, 46, 3), 10799: (51, 46, 3),
              10800: (52, 47, 3)}
# bonding (live 2026-12-18): Bind on Pickup (1) on all eleven.
STOCK_BONDING = {entry: 1 for entry in STOCK_ROWS}
# no stock row is in a set, none has a Flags or FlagsExtra bit or a race or class restriction (B28)
STOCK_ITEMSET = {entry: 0 for entry in STOCK_ROWS}
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS}
# The random property three rows carry (live 2026-12-18): the alter sets 0 (the shape replaces the suffix).
STOCK_RANDOM_PROPERTY = {entry: 0 for entry in STOCK_ROWS} | {10796: 2080, 10795: 3486, 10800: 1079}
RANDOM_PROPERTY_KEYS = {"sunk_drakestone", "sunk_drakeclaw_band", "sunk_darkwater_bracers"}
# The live stock rows' stat lines (stat type, value) before the alters, the dead lines the shapes replace.
STOCK_STATS = {
    12243: ((4, 23), (7, 14)),                              # Strength 23, Stamina 14
    10797: (),                                              # no stats
    12465: ((13, 16), (7, 8)),                              # Dodge 16, Stamina 8
    10796: ((45, 22), (7, 8)),                              # Spell Power 22, Stamina 8
    12466: ((5, 9), (6, 5), (31, 8), (7, 11)),              # Intellect 9, Spirit 5, Hit 8, Stamina 11
    10795: ((12, 16), (7, 8)),                              # Defense 16, Stamina 8
    12463: ((4, 22), (7, 14)),                              # Strength 22, Stamina 14
    12464: ((6, 7), (5, 4), (45, 13), (7, 11)),             # Spirit 7, Intellect 4, Spell Power 13, Stamina 11
    10798: ((4, 21), (7, 10)),                              # Strength 21, Stamina 10
    10799: ((4, 21), (7, 14)),                              # Strength 21, Stamina 14
    10800: ((3, 16), (7, 8)),                               # Agility 16, Stamina 8
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident)
STOCK_ARMOR = {12243: 0, 10797: 0, 12465: 38, 10796: 0, 12466: 43, 10795: 0, 12463: 0, 12464: 95, 10798: 302,
               10799: 0, 10800: 66}
# The stock weapons (delay ms, min, max) and their DPS: the report's comparison (Smoldering Claw 46.55, Firebreather
# 35.23, Drakefang Butcher 45.93, Headspike 44.17).
STOCK_WEAPONS = {12243: (2900, 94.4965, 175.4935), 10797: (2200, 54.0, 101.0), 12463: (2700, 86.8077, 161.2143),
                 10799: (3000, 92.757, 172.263)}
STOCK_DPS = {"sunk_smoldering_claw": 46.55, "sunk_firebreather": 35.23, "sunk_drakefang_butcher": 45.93,
             "sunk_headspike": 44.17}
# The stock spell slots (live 2026-12-18): entry -> (slot, spell id, trigger, procs a minute). Each of the three weapons
# carries one Chance on hit slot, which the alter drops (the rebuilt spell takes the slot); no other row has a spell.
STOCK_PROC_SLOTS = {12243: (1, 15662, 2, 1.0), 10797: (1, 16413, 2, 1.0), 12463: (1, 14118, 2, 1.0)}

# No socket is declared (see the module docstring of source/items/sunken_temple_list_a.py: the one eligible pick, the
# Knuckles' red socket, leaves the Heroic tier below the Normal one).
SOCKETS: dict[str, tuple] = {}
# Two-handers, trinkets, jewelry, ranged weapons, thrown weapons, relics and held off-hands never carry a socket.
NEVER_SOCKETS = {"sunk_smoldering_claw", "sunk_scalespitter", "sunk_drakestone", "sunk_drakeclaw_band",
                 "sunk_fatebinders_needle", "sunk_drakefang_butcher", "sunk_wingbolt_repeater",
                 "sunk_idol_of_the_lucid_dream", "sunk_headspike"}
# The primary-less items carry secondaries only: the ring.
NO_PRIMARY = {"sunk_drakeclaw_band"}
# Tank stats (Dodge, Parry) sit on the two tank pieces the doc names, never on jewelry.
TANK_STAT_KEYS = {"sunk_firebreather", "sunk_nightfall_drape"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {"sunk_scalespitter": 13248, "sunk_fatebinders_knuckles": 25538, "sunk_fatebinders_needle": 25878,
          "sunk_wingbolt_repeater": 13040, "sunk_idol_of_the_lucid_dream": 28064}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: the random property
# clears on the three rows that carry one, and the gun and the crossbow need no ammo.
CLEARED: dict[str, dict] = {"sunk_drakestone": {"RandomProperty": 0}, "sunk_drakeclaw_band": {"RandomProperty": 0},
                            "sunk_darkwater_bracers": {"RandomProperty": 0},
                            "sunk_scalespitter": {"ammo_type": 0}, "sunk_wingbolt_repeater": {"ammo_type": 0}}
# No declared multiplier: the bucket-step check passes every weapon on its live role cell.
DECLARED_MULTS: dict[str, float] = {}
# The thrown weapon declares the vanilla thrown cell's baseline DPS (the Razorfen Kraul way: no +11% DPS on a cell fit
# on TBC thrown items).
DECLARED_EXTRA_DPS = {"sunk_fatebinders_needle": 0.0}
WEAPONS = {"sunk_smoldering_claw", "sunk_firebreather", "sunk_scalespitter", "sunk_fatebinders_knuckles",
           "sunk_fatebinders_needle", "sunk_drakefang_butcher", "sunk_wingbolt_repeater", "sunk_headspike"}
# G5 A: a Normal weapon tier more than 10% under its stock DPS is lifted to stock with `tier_extra_dps`, never above
# the item's own Heroic DPS. key -> the declared fractions. None is needed in this list: every stock weapon's Normal
# tier is within 10% of its stock DPS (Butcher, the furthest, is 7.9% under).
TIER_EXTRA_DPS: dict[str, dict] = {}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system, plus the G5 lifts, none here).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "sunk_smoldering_claw": (45.42, 61.11),     # stock 46.55; the two-hand cell, equal to Maraudon's 61.11
    "sunk_firebreather": (35.19, 48.0),         # stock 35.23; the one-hand cell
    "sunk_scalespitter": (43.05, 57.14),        # the gun cell
    "sunk_fatebinders_knuckles": (35.81, 47.95),  # the one-hand cell (no stock)
    "sunk_fatebinders_needle": (43.05, 57.14),  # the thrown cell at baseline DPS
    "sunk_drakefang_butcher": (42.28, 61.11),   # stock 45.93 (7.9% under: no lift)
    "sunk_wingbolt_repeater": (40.07, 57.14),   # the crossbow cell
    "sunk_headspike": (42.28, 61.11),           # stock 44.17 (4.3% under: no lift)
}

# Effect items. key -> the item spell's trigger (sunken_temple_effects.py: the item spell of the family, never a payout
# or a helper spell): the three weapon procs are Equip proc auras.
EFFECT_KEYS: dict[str, SpellTrigger] = {"sunk_smoldering_claw": SpellTrigger.ON_EQUIP,
                                        "sunk_firebreather": SpellTrigger.ON_EQUIP,
                                        "sunk_drakefang_butcher": SpellTrigger.ON_EQUIP}
EFFECT_SPELLS: dict[str, int] = {"sunk_smoldering_claw": 223100, "sunk_firebreather": 223102,
                                 "sunk_drakefang_butcher": 223104}
EFFECT_SPELL_SLICE = range(223100, 223140)  # the gear's list effects slice of the `sunken_temple_items` reservation
EFFECT_ITEMS = set(EFFECT_KEYS)
# The weapon's budget multiplier per tier: the role cell times the 0.7 effect discount (two-hand cell 1.0 on Normal and
# 0.791 from Heroic up; the one-hand cell 0.656 and 0.627).
EFFECT_WEAPON_MULTS: dict[str, dict[str, float]] = {
    "sunk_smoldering_claw": {"normal": 0.7, "heroic": 0.5537, "empowered_1": 0.5537, "empowered_2": 0.5537,
                             "empowered_3": 0.5537},
    "sunk_firebreather": {"normal": 0.4592, "heroic": 0.4389, "empowered_1": 0.4389, "empowered_2": 0.4389,
                          "empowered_3": 0.4389},
    "sunk_drakefang_butcher": {"normal": 0.7, "heroic": 0.5537, "empowered_1": 0.5537, "empowered_2": 0.5537,
                               "empowered_3": 0.5537},
}

# The crafted-set look donors and the two BWL ids on the T2 donor checklist (never donors).
BWL_DONORS = {19339, 19342}
# The unbuilt designs whose entries a look donor must not take (HANDOFF 3.4 (b)): the Sunken Temple design, every
# Molten Core design and the T1 raid loot and sets.
UNBUILT_DESIGN_GLOBS = ("sunken-temple-rework.md", "molten-core-*.md", "raid-loot-t1.md", "raid-sets-t1.md")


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
    """{short stat names} of a doc stats cell ("Agility, Crit; keeps its proc" -> {Agi, Crit}); "extra Stamina" is no
    shape stat and is left out."""
    return {DOC_STATS[s.strip()] for s in stats_cell.split(";")[0].split(",") if s.strip() in DOC_STATS}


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


def _quest_reward_entries() -> set[int]:
    """The stock entries source/items/quest_rewards.lock hands to the quest reward declarations (a look donor never
    takes one: the alter owns the entry)."""
    lock = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
    return {int(line.split()[0]) for line in lock.read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.startswith("#") and line.split()[0].isdigit()}


class SunkenTempleListAItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text): lists B and C and the hard mode list included
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 16)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 11)
        self.assertEqual(len(self.decls) - len(bases), 5)  # five new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("sunk_") and not key.startswith(("sunk_hm_", "sunkq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # Atal'alarion has no add: three alters only
        self.assertEqual([k for k, (b, s, _) in LIST.items() if b == ATALALARION and s is None], [])
        # declared boss by boss in route order (Dreamscythe, Weaver, Morphaz and Hazzas, Atal'alarion), in this file's
        # table order
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertFalse(STOCK_ENTRIES & _quest_reward_entries(), "a quest reward lock line owns a list entry")
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 16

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
        file's names, boss, call, type, slot and stats equal the rows of its four bosses. The docs/ checkout is a nested
        private repo and may be absent (CI): a skip. SUNKEN_TEMPLE_GEAR_DOCS_DIR names the docs root."""
        main = DUNGEONS_DIR / "sunken-temple-rework.md"
        copy = DUNGEONS_DIR / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/sunken-temple-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc and the tracker share one layout: Boss | Item | Call | Type | Slot | Stats (new items are bold)
        hub = [(c[0], c[1].strip("*"), c[2], c[3], c[4], _short(c[5]))
               for c in _table(main, r"^### Loot list", r"^\*\*Hard mode", 6)]
        tracker = [(c[0], c[1].strip("*"), c[2], c[3], c[4], _short(c[5]))
                   for c in _table(copy, r"^### Sunken Temple\s*$", r"^\*\*Hard mode", 6)]
        self.assertEqual(len(hub), 51)
        self.assertEqual(sorted(hub, key=lambda r: r[1]), sorted(tracker, key=lambda r: r[1]))  # the two agree
        parsed = {item: (DOC_BOSS[boss], call, kind, slot, stats)
                  for boss, item, call, kind, slot, stats in hub if boss in DOC_BOSS}
        self.assertEqual(set(parsed), set(by_name))
        for name, (boss, call, kind, slot, stats) in parsed.items():
            key = by_name[name]
            self.assertEqual(boss, LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. No alter changes its slot (the polearms and the two-hand sword stay 17, the
        sword 13, the gun and the crossbow 26, the held off-hand 23, the waists 6)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        for key, inv in (("sunk_smoldering_claw", 17), ("sunk_firebreather", 13), ("sunk_drakestone", 23),
                         ("sunk_drakefang_butcher", 17), ("sunk_headspike", 17), ("sunk_scalespitter", 26),
                         ("sunk_wingbolt_repeater", 26), ("sunk_fatebinders_needle", 25),
                         ("sunk_fatebinders_knuckles", 13), ("sunk_idol_of_the_lucid_dream", 28),
                         ("sunk_atalalarions_tusk_ring", 6), ("sunk_dawnspire_cord", 6)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        if not self.written:
            for entry, inv in ((12243, 17), (10797, 13), (10796, 23), (10798, 6), (12463, 17)):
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
        Rare, Bind on Pickup, with no suffix, no set, no class or race restriction, no Flags or FlagsExtra bit, no limit
        category and no resistance, and three of them carry a random property (pinned before the write run only)."""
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
            self.assertEqual(int(row["RandomProperty"]), STOCK_RANDOM_PROPERTY[decl.base], key)
            self.assertEqual(int(row["itemset"]), STOCK_ITEMSET[decl.base], key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)
            self.assertEqual(int(row["AllowableRace"]), -1, key)  # B28: no faction bit
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)
            self.assertEqual(int(row["FlagsExtra"]), 0, key)  # B28: no faction bit
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR[decl.base], key)
            self.assertEqual(int(row["block"]), 0, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list: Dreamscythe 54, the Weaver 54 and Morphaz
        and Hazzas 53; required level the item level - 5 (49, 49, 48). Atal'alarion has no add."""
        for boss in (DREAMSCYTHE, WEAVER, MORPHAZ_HAZZAS):
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertNotIn(ATALALARION, BOSS_LEVEL)
        levels = {DREAMSCYTHE: (54, 49), WEAVER: (54, 49), MORPHAZ_HAZZAS: (53, 48)}
        for boss, (level, required) in levels.items():
            self.assertEqual(_boss_levels(boss), (level, required), boss)
        # the stock required levels sit at the item level - 5 on the boss's top rows
        self.assertEqual({e: STOCK_ROWS[e][1] for e in (12243, 10796, 10795, 12463, 12464)},
                         {12243: 49, 10796: 49, 10795: 49, 12463: 48, 12464: 48})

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
        """Every shape the list names exists in the catalog under the id the live catalog gives it (no new shape is
        needed in this list)."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, by_name, f"{key}: {name}")
        for name, shape_id in (("Parry/Proc", 77), ("Dodge/Versatility", 87), ("Crit/CDH", 37), ("Haste/CDH", 38),
                               ("Haste/Versatility", 35), ("Mastery/Versatility", 36), ("Crit/Versatility", 32),
                               ("Crit/Mastery", 30), ("Haste/Mastery", 33), ("CDH/Versatility", 74),
                               ("Versatility (Solo)", 28)):
            self.assertEqual(by_name[name]["shape_id"], shape_id, name)
        # no three-secondary shape on this list (the doc names at most two)
        self.assertEqual({k for k, d in self.decls.items() if d.secondary.count("/") == 2}, set())

    def test_secondary_counts(self):
        """The list's secondary split: two items with one secondary (Smoldering Claw and Fatebinder's Needle: the
        doc's Versatility lines) and fourteen with two."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[1]), ["sunk_fatebinders_needle", "sunk_smoldering_claw"])
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 2, 2: 14})

    def test_primary_less_items(self):
        """Only Drakeclaw Band (a ring) has no primary: secondaries only, share 0, and no tank stat on it (jewelry never
        carries Dodge, Parry, Block or MP5)."""
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)

    def test_tank_stats(self):
        """Dodge and Parry go on the two tank pieces the doc names (Firebreather's Parry, Nightfall Drape's Dodge) and
        nowhere else in this list."""
        tank = {k for k, d in self.decls.items() if re.search(r"Dodge|Parry|Block", d.secondary)}
        self.assertEqual(tank, TANK_STAT_KEYS)
        for key in TANK_STAT_KEYS:
            self.assertEqual(self.decls[key].primary, "Strength (Solo)", key)  # the Strength tank pair

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        """No socket is declared: the one eligible pick (the Weaver's Fatebinder's Knuckles, red, +4 Crit) leaves the
        Heroic tier reading below the Normal one (Strength 3, Crit 1, Versatility 2 against 7, 3, 4: the fixed socket
        cost and the +4 bonus eat a one-hander's budget at the physical cell), so the pick is dropped and put to the
        designer (the report). Dreamscythe, Morphaz and Hazzas and Atal'alarion have no eligible add (a gun, a
        crossbow and a relic; Atal'alarion has none)."""
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, jewelry, ranged, thrown, relics, off-hand
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            self.assertIsNone(decl.sockets, key)  # the alters keep their stock shape; no add takes one
        for key in self.decls:
            for tier, built in self.built[key].items():
                colors = tuple(int(built.row[f"socketColor_{n}"]) for n in (1, 2, 3))
                self.assertEqual(colors, (0, 0, 0), f"{key} {tier}")

    def test_column_edits(self):
        """The list changes no stock entry's class, subclass, slot, flag or set: the only columns a declaration sets are
        Bind on Pickup on every new item, RandomProperty 0 on the three rows that carry a random property and
        `ammo_type` 0 on the gun and the crossbow. The shape replaces the dead lines (no `extra_stamina`)."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(CLEARED.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
            self.assertNotIn("itemset", columns, key)
            self.assertNotIn("Flags", columns, key)
            self.assertNotIn("AllowableClass", columns, key)
            self.assertNotIn("AllowableRace", columns, key)
            self.assertNotIn("FlagsExtra", columns, key)
        self.assertEqual({k for k, d in self.decls.items() if "RandomProperty" in dict(d.columns)},
                         RANDOM_PROPERTY_KEYS)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})
        # Flags as stock on every built tier: none carries the unique-equipped bit (the effect items take a limit
        # category at the write run instead); no set
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertFalse(int(built.row["Flags"]) & 0x80000, f"{key} {tier}")

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix (the three rows that carried a
        random property read 0 on every tier), no class restriction, and no race restriction or FlagsExtra bit (B28: a
        faction or class bit would lock the item to one side); the gun and the crossbow need no ammo."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableRace"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row.get("FlagsExtra") or 0), 0, f"{key} {tier}")
                if key in ("sunk_scalespitter", "sunk_wingbolt_repeater"):
                    self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")
        if not self.written:
            for key in RANDOM_PROPERTY_KEYS:
                entry = self.decls[key].base
                self.assertNotEqual(int(self.rows[entry]["RandomProperty"]), 0, key)  # the stock row carried one

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the bucket-step check accepted every weapon on its live role cell
        for key in WEAPONS - set(DECLARED_MULTS):
            self.assertIsNone(self.decls[key].budget_mult, key)
        # the thrown weapon declares the baseline DPS (the vanilla thrown cell), nobody else declares DPS
        extra = {k: d.extra_dps for k, d in self.decls.items() if d.extra_dps is not None}
        self.assertEqual(extra, DECLARED_EXTRA_DPS)
        # G5 A: the Normal DPS lifts are the only per-tier DPS declarations, on the Normal tier alone
        lifts = {k: dict(d.tier_extra_dps) for k, d in self.decls.items() if d.tier_extra_dps}
        self.assertEqual(lifts, TIER_EXTRA_DPS)
        for key, fractions in lifts.items():
            self.assertEqual(set(fractions), {"normal"}, key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_effect_items(self):
        """Three items carry an effect: Smoldering Claw, Firebreather and Drakefang Butcher (each a stock Chance on hit
        rebuilt on potency, `spells=`); nobody else declares a spell or keeps one. Each names a `scale="budget"` spell
        of sunken_temple_effects.py, in the list effects' slice 223100-223139, the item spell of its family (never a
        payout or a helper), every tier's row carrying exactly that one spell on slot 1 (the per-tier copies are made at
        the write run)."""
        self.assertEqual({k for k, d in self.decls.items() if d.spells is not None}, set(EFFECT_KEYS))
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())
        self.assertEqual(set(EFFECT_KEYS), EFFECT_ITEMS)
        self.assertEqual(len(EFFECT_KEYS), 3)
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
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

    def test_the_rebuilt_procs_replace_the_stock_slots(self):
        """Smoldering Claw (Fireball 15662), Firebreather (Fireball 16413) and Drakefang Butcher (Rend 14118), each at 1
        proc a minute, lose their stock Chance on hit slot and take the rebuilt spell in its place on every tier; the
        stock spells are never edited (the live rows are pinned before the write run, and none of the three is a spell
        this repo declares)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key in EFFECT_KEYS:
            entry = LIST[key][1]
            slot, stock, trigger, ppm = STOCK_PROC_SLOTS[entry]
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
                row = self.rows[entry]
                self.assertEqual((int(row[f"spellid_{slot}"]), int(row[f"spelltrigger_{slot}"]),
                                  float(row[f"spellppmRate_{slot}"])), (stock, trigger, ppm), key)
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), key)
        if not self.written:
            for entry in STOCK_ENTRIES - set(STOCK_PROC_SLOTS):  # no other stock row has a spell slot
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)
        # no other tier row of the list has a spell slot (nothing else is kept or declared)
        for key, tiers in self.built.items():
            if key in EFFECT_ITEMS:
                continue
            for tier, built in tiers.items():
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")

    def test_the_effect_discount_and_limit_category(self):
        """The three effect items pay 0.7 of their budget on every tier (each weapon its role cell times 0.7) and want
        a shared unique-equipped limit category (the write run mints it): nobody else does (G26 A: no wearer
        dual-wields two Firebreathers of any tiers)."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, EFFECT_ITEMS)
        for key in EFFECT_ITEMS:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                self.assertAlmostEqual(mult, EFFECT_WEAPON_MULTS[key][tier], places=4, msg=f"{key} {tier}")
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
        """No physical fallback was needed: every cell the weapons read exists in the lock or resolves from the live
        cells (the write run freezes the new ones)."""
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the donor's or the stock row's, the Heroic
        tier reads more than the Normal one, none is zero, the four alters' stock DPS is pinned (before the write run)
        and the built DPS is pinned. G5 A: a Normal tier never reads more than 10% under its stock DPS unless the
        Heroic tier caps it, and never above the Heroic tier."""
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
            if key in STOCK_DPS:  # G5 A: the Normal tier is at most 10% under stock, or capped by the Heroic tier
                self.assertGreaterEqual(normal.dps, 0.9 * STOCK_DPS[key], key)
                self.assertLessEqual(normal.dps, heroic.dps, key)  # a lift never tops the Heroic tier
        self.assertEqual(set(BUILT_DPS), weapons)
        if not self.written:
            for entry, (delay, low, high) in STOCK_WEAPONS.items():
                row = self.rows[entry]
                self.assertEqual(int(row["delay"]), delay, entry)
                self.assertAlmostEqual(float(row["dmg_min1"]), low, places=2, msg=entry)
                self.assertAlmostEqual(float(row["dmg_max1"]), high, places=2, msg=entry)
                dps = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (delay / 1000)
                key = next(k for k, (_, s, _) in LIST.items() if s == entry)
                self.assertAlmostEqual(dps, STOCK_DPS[key], delta=0.01, msg=entry)
        # armor, trinkets, jewelry carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Strength on an Agility piece, Intellect or Spirit and spell power on a caster
        piece, Hit, Defense, spell power) are not on any built row: each built row carries exactly the new shapes'
        stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, (_, stock, stats) in LIST.items():
            wanted = {s for s in stats.split()}
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Str", self.built["sunk_smoldering_claw"][tier].stats, tier)  # Strength goes (Agility now)
            self.assertNotIn("Int", self.built["sunk_dawnspire_cord"][tier].stats, tier)  # Intellect goes (Spirit now)
            for key in ("sunk_bloodfire_talons", "sunk_drakestone"):
                self.assertNotIn("Spi", self.built[key][tier].stats, f"{key} {tier}")  # Spirit goes (Intellect now)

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
        """Hit, Defense, MP5, Attack Power and Spell Power are not stats of any materialized armor piece, jewelry or
        relic (a caster weapon's off-budget Spell Power line aside)."""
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
        stock item of the doc's type, never another declaration's donor or stock entry (lists B and C and the hard mode
        list included: the registry holds every file), a quest reward lock entry, one of this stage's 39 stock entries
        (rule d), one of the two BWL ids on the T2 donor checklist, a crafted set look donor
        (`lib/crafting_sets_data.py`) nor a donor an unbuilt design names (rule b; the docs, when present). Rule c (a
        stock boss drop of Molten Core) is a live read, in the report. The visuals are unverified offline. Stats only:
        the donor's Equip spell is not copied (a new item copies the look columns, not spells)."""
        self.assertEqual(len(DONORS), 5)
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
            for tier, tier_built in self.built[key].items():
                self.assertFalse(any(int(tier_built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        self.assertEqual(len(set(DONORS.values())), 5)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & _quest_reward_entries(), "a donor a quest reward alter owns")
        self.assertFalse(set(DONORS.values()) & STAGE_STOCK)  # rule d
        self.assertFalse(set(DONORS.values()) & BWL_DONORS)  # rule b: the T2 donor checklist's two ids
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
        # rule b: no donor is an entry an unbuilt design keeps or uses (pinned by name when the docs are checked out)
        docs = [Path(p) for pattern in UNBUILT_DESIGN_GLOBS for p in glob.glob(str(DUNGEONS_DIR / pattern))]
        if len(docs) >= len(UNBUILT_DESIGN_GLOBS):
            text = "\n".join(path.read_text(encoding="utf-8") for path in docs).lower()
            for key, donor in DONORS.items():
                self.assertNotIn(self.rows[donor]["name"].lower(), text, f"{key}: donor {donor}")

    def test_relic_and_ranged_weapons(self):
        """The relic is stats only (no spell on any tier, class 4 subclass 8 InventoryType 28 from its donor); the gun,
        the crossbow and the thrown weapon need no ammo and carry no socket; the thrown weapon's DPS is the baseline
        of its level (extra_dps 0: no +11% on a cell fit on TBC thrown items)."""
        for tier, built in self.built["sunk_idol_of_the_lucid_dream"].items():
            self.assertEqual((int(built.row["class"]), int(built.row["subclass"]), int(built.row["InventoryType"])),
                             (4, 8, 28), tier)
            self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), tier)
        for key, subclass in (("sunk_scalespitter", 3), ("sunk_wingbolt_repeater", 18),
                              ("sunk_fatebinders_needle", 16)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["subclass"]), subclass, f"{key} {tier}")
                self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")


if __name__ == "__main__":
    unittest.main()
