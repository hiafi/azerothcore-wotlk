"""
The Maraudon list C items (gear stage MARG-LIST-C: Tinkerer Gizlock and Princess Theradras):
source/items/maraudon_list_c.py.

Checks:
  - the list: 14 items on the dungeon ladder, keys `mara_` (the hard mode items are `mara_hm_`, the quest rewards
    `maraq_`, other files; this test selects its own keys, never a prefix, because lists A and B share it), one
    declaration per stock entry (10 `base=` items, 4 new), the bosses' counts (Gizlock 5, Theradras 9), declared boss by
    boss in the HANDOFF table's order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/maraudon-rework.md ## Loot
    names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    MARAUDON_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's list and the loot copy
    docs/dungeons/dungeon-loot-vanilla.md "### Maraudon" are parsed: the two agree row for row (44 rows, 33 alters and
    11 adds, per boss 4/5/4/3/5/4/5/5/9) and this file's 14 rows equal this file's tables (names, boss, call, type,
    slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5 (Gizlock 53 / 48, Theradras 54 / 49); a stock item keeps its stock level and required level (pinned
    from a live read, 2026-12-16, before the write run); Normal is Rare, Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on
    Pickup on every tier;
  - every shape the list names exists (no new shape); jewelry and the generic trinket carry secondaries only; the
    socket picks; new items Bind on Pickup with a look; the alter columns (B28: FlagsExtra 0, AllowableRace -1 and
    AllowableClass -1 on every tier; the stock Flags kept, G19); the declared multipliers; the weapons' speed and DPS
    against stock (G4: no Normal tier is more than 10% under its stock DPS, so no lift is declared);
  - the effects: Dud Detonator and Princess Theradras' Scepter name their spell of maraudon_effects.py on every tier,
    pay the 0.7 discount and have a shared unique-equipped limit category; the Scepter's stock Wound slot is replaced
    and the stock spell untouched; the five stock Equips (Megashot Rifle, Buckler, Dirk, Ring, Bracers) fold into the
    budget;
  - the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration (lists A and B, the hard mode
    list and the whole tree), not one of this stage's own 34 stock entries or the stock twin 17733, not a crafted-set
    look, not one of the two BWL ids on the T2 donor checklist and (when the docs are present) not named in the
    Sunken Temple, Molten Core or T1 raid designs.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding, class mask, random property, resistances) are pinned only while no lock line holds one of this
list's keys; names exclude this list's own minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_maraudon_list_c_items.py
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

DOCS_DIR = Path(os.environ.get("MARAUDON_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC_DUNGEONS = DOCS_DIR / "dungeons"
R = Socket.RED

GIZLOCK, THERADRAS = "Tinkerer Gizlock", "Princess Theradras"
BOSS_COUNT = {GIZLOCK: 5, THERADRAS: 9}
BOSS_ORDER = [GIZLOCK, THERADRAS]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-16), required level the item level - 5. A change is one line in source/items/maraudon_list_c.py and one here.
BOSS_LEVEL = {GIZLOCK: 53, THERADRAS: 54}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "mara_megashot_rifle": (GIZLOCK, 17717, "Agi Crit Proc"),
    "mara_gizlocks_hypertech_buckler": (GIZLOCK, 17718, "Int Crit CDH"),
    "mara_inventors_focal_sword": (GIZLOCK, 17719, "Int Crit"),
    "mara_minefield_stompers": (GIZLOCK, None, "Agi Haste Mastery"),
    "mara_dud_detonator": (GIZLOCK, None, "Crit Proc"),
    "mara_gemshard_heart": (THERADRAS, 17707, "Haste Vers"),
    "mara_charstone_dirk": (THERADRAS, 17710, "Int Haste Mastery"),
    "mara_elemental_rockridge_leggings": (THERADRAS, 17711, "Str Crit Haste"),
    "mara_blackstone_ring": (THERADRAS, 17713, "Vers Proc"),
    "mara_bracers_of_the_stone_princess": (THERADRAS, 17714, "Agi Crit Vers"),
    "mara_eye_of_theradras": (THERADRAS, 17715, "Int Crit Mastery"),
    "mara_princess_theradras_scepter": (THERADRAS, 17766, "Str Haste"),
    "mara_mourners_stone_mantle": (THERADRAS, None, "Int Haste Vers"),
    "mara_stonemothers_bindings": (THERADRAS, None, "Agi Dodge"),
}
NAMES = {
    "mara_megashot_rifle": "Megashot Rifle",
    "mara_gizlocks_hypertech_buckler": "Gizlock's Hypertech Buckler",
    "mara_inventors_focal_sword": "Inventor's Focal Sword",
    "mara_minefield_stompers": "Minefield Stompers",
    "mara_dud_detonator": "Dud Detonator",
    "mara_gemshard_heart": "Gemshard Heart",
    "mara_charstone_dirk": "Charstone Dirk",
    "mara_elemental_rockridge_leggings": "Elemental Rockridge Leggings",
    "mara_blackstone_ring": "Blackstone Ring",
    "mara_bracers_of_the_stone_princess": "Bracers of the Stone Princess",
    "mara_eye_of_theradras": "Eye of Theradras",
    "mara_princess_theradras_scepter": "Princess Theradras' Scepter",
    "mara_mourners_stone_mantle": "Mourner's Stone Mantle",
    "mara_stonemothers_bindings": "Stonemother's Bindings",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "mara_megashot_rifle": ("Gun", "Ranged"),
    "mara_gizlocks_hypertech_buckler": ("Shield", "Off-hand"),
    "mara_inventors_focal_sword": ("Sword", "One-hand"),
    "mara_minefield_stompers": ("Mail", "Feet"),
    "mara_dud_detonator": ("Trinket", "Trinket"),
    "mara_gemshard_heart": ("Neck", "Neck"),
    "mara_charstone_dirk": ("Dagger", "One-hand"),
    "mara_elemental_rockridge_leggings": ("Plate", "Legs"),
    "mara_blackstone_ring": ("Ring", "Finger"),
    "mara_bracers_of_the_stone_princess": ("Mail", "Wrist"),
    "mara_eye_of_theradras": ("Cloth", "Head"),
    "mara_princess_theradras_scepter": ("Mace", "Two-hand"),
    "mara_mourners_stone_mantle": ("Plate", "Shoulder"),
    "mara_stonemothers_bindings": ("Leather", "Wrist"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Mail", "Feet"): {(4, 3, 8)}, ("Plate", "Legs"): {(4, 4, 7)}, ("Mail", "Wrist"): {(4, 3, 9)},
    ("Cloth", "Head"): {(4, 1, 1)}, ("Plate", "Shoulder"): {(4, 4, 3)}, ("Leather", "Wrist"): {(4, 2, 9)},
    ("Ring", "Finger"): {(4, 0, 11)}, ("Neck", "Neck"): {(4, 0, 2)}, ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Shield", "Off-hand"): {(4, 6, 14)},
    ("Gun", "Ranged"): {(2, 3, 26)}, ("Sword", "One-hand"): {(2, 7, 13)}, ("Dagger", "One-hand"): {(2, 15, 13)},
    ("Mace", "Two-hand"): {(2, 5, 17)},
}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Tinkerer Gizlock": GIZLOCK, "Princess Theradras": THERADRAS}
# Every boss of the 44-row list, with its row count (HANDOFF section 1 item 8).
DOC_BOSS_COUNTS = {"Noxxion": 4, "Razorlash": 5, "Lord Vyletongue": 4, "Meshlok the Harvester (rare)": 3,
                   "Celebras the Cursed": 5, "Rotgrip": 4, "Landslide": 5, "Tinkerer Gizlock": 5,
                   "Princess Theradras": 9}
# Lists A and B's bosses (the other 30 rows of the 44-row table).
OTHER_BOSSES = set(DOC_BOSS_COUNTS) - set(DOC_BOSS)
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
# This stage's own 34 stock entries (33 list alters and the Blade of Eternal Darkness 17780) and the stock twin of Fist
# of Stone (17733): never a look donor (HANDOFF 3.4 rule d).
ALL_STOCK_34 = {17744, 17745, 17746, 17748, 17749, 17750, 17751, 17752, 17754, 17755, 17741, 17742, 17767, 17738,
                17739, 17740, 17728, 17730, 17732, 17734, 17736, 17737, 17943, 17717, 17718, 17719, 17707, 17710,
                17711, 17713, 17714, 17715, 17766, 17780}
STOCK_TWIN = 17733
# The two BWL ids on the T2 donor checklist (HANDOFF 3.4 rule b): never a donor.
BWL_DONORS = {19339, 19342}
# The live stock rows, read 2026-12-16 (HANDOFF 1.3): (item level, required level, quality). All Rare.
STOCK_ROWS = {17717: (53, 48, 3), 17718: (53, 48, 3), 17719: (53, 48, 3), 17707: (54, 48, 3), 17710: (54, 48, 3),
              17711: (54, 48, 3), 17713: (54, 48, 3), 17714: (54, 48, 3), 17715: (54, 48, 3), 17766: (54, 48, 3)}
# The stock Flags column (G19: kept): Gemshard Heart 64 (PLAYERCAST), Blackstone Ring 524288 (unique-equipped), all
# others 0. FlagsExtra 0, AllowableRace -1 and AllowableClass -1 and RandomProperty 0 on all ten (B28).
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS} | {17707: 64, 17713: 524288}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    17717: ((31, 14), (7, 8)),               # Hit rating 14, Stamina 8
    17718: ((5, 10), (7, 8)),                # Intellect 10, Stamina 8
    17719: ((32, 16), (7, 8)),               # Crit rating 16, Stamina 8 (no primary)
    17707: ((5, 10), (6, 6), (7, 8)),        # Intellect 10, Spirit 6, Stamina 8
    17710: ((5, 15), (7, 8)),                # Intellect 15, Stamina 8
    17711: ((4, 19), (32, 10), (7, 14)),     # Strength 19, Crit rating 10, Stamina 14
    17713: ((31, 16), (7, 8)),               # Hit rating 16, Stamina 8
    17714: ((5, 16), (7, 8)),                # Intellect 16, Stamina 8
    17715: ((5, 19), (6, 10), (7, 14)),      # Intellect 19, Spirit 10, Stamina 14
    17766: (),                               # no stat line, no Stamina
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident) and the shield's block value
STOCK_ARMOR = {17717: 0, 17718: 1835, 17719: 0, 17707: 0, 17710: 0, 17711: 496, 17713: 0, 17714: 141, 17715: 63,
               17766: 0}
STOCK_BLOCK = {17718: 32}
# The stock weapons (delay ms, min, max; Physical) and their DPS, the report's baseline: Megashot Rifle 34.71,
# Inventor's Focal Sword 35.23, Charstone Dirk 35.94, the Scepter 46.47.
STOCK_WEAPONS = {17717: (1700, 41.3049, 76.7091), 17719: (2200, 54.2542, 100.758),
                 17710: (1600, 40.2528, 74.7552), 17766: (3400, 126.0, 190.0)}
STOCK_DPS = {entry: (low + high) / 2 / (delay / 1000) for entry, (delay, low, high) in STOCK_WEAPONS.items()}
# The stock spell slots (live 2026-12-16): entry -> (spell id, trigger, procs a minute). The Scepter's Wound is dropped
# by the alter (the rebuilt spell takes its slot); the five Equip stat spells fold into the budget; the stock spells
# stay untouched (each is shared with other stock items).
STOCK_PROC_SLOTS = {17766: (21961, 2, 1.0)}
STOCK_EQUIP_SLOTS = {17717: (21433, 1, 0.0), 17718: (21618, 1, 0.0), 17710: (21623, 1, 0.0),
                     17713: (9331, 1, 0.0), 17714: (9336, 1, 0.0)}
STOCK_EQUIP_SLOTS_BY_KEY = {"mara_megashot_rifle", "mara_gizlocks_hypertech_buckler", "mara_charstone_dirk",
                            "mara_blackstone_ring", "mara_bracers_of_the_stone_princess"}

# One socketed standalone piece per boss on an add (the doc names none: designer questions, G14 A). The first socket is
# red on damage and healing gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge) by the item's
# first secondary.
SOCKETS = {
    "mara_minefield_stompers": (R,),       # Gizlock, Mail Agility feet (Haste first)
    "mara_mourners_stone_mantle": (R,),    # Theradras, Plate Intellect shoulder (Haste first)
}
BONUS = {"mara_minefield_stompers": 3267, "mara_mourners_stone_mantle": 3267}
# The stock +4 enchant by the first secondary (Mastery, Haste, CDH take Haste; Versatility and Proc take Crit).
BONUS_BY_FIRST = {"Crit": 2874, "Haste": 3267, "Mastery": 3267, "CDH": 3267, "Vers": 2874, "Proc": 2874,
                  "Dodge": 2871, "Parry": 2871}
# Jewelry (ring, neck) and the generic trinket carry secondaries only.
JEWELRY = {"mara_blackstone_ring", "mara_gemshard_heart"}
NO_PRIMARY = JEWELRY | {"mara_dud_detonator"}
# Two-handers, trinkets, jewelry, shields, ranged weapons and the alters never carry a socket.
NEVER_SOCKETS = {key for key in LIST if key not in SOCKETS}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "mara_minefield_stompers": 15642, "mara_dud_detonator": 10716, "mara_mourners_stone_mantle": 14963,
    "mara_stonemothers_bindings": 14672,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: none (nothing is
# cleared on these ten: no stock resistance, random property or class mask).
EXTRA_COLUMNS: dict[str, dict] = {}
# The caster one-handers below level 60 that take the 60-100 physical cell on every tier.
CASTER_MAIN_HAND_MULT = 0.445
DECLARED_MULTS = {"mara_inventors_focal_sword": CASTER_MAIN_HAND_MULT, "mara_charstone_dirk": CASTER_MAIN_HAND_MULT}
# The doc's extra Stamina on the Leather Tank wrist (a quarter more than the tier's baseline).
EXTRA_STAMINA = {"mara_stonemothers_bindings": 0.25}
# The unbuilt designs' docs (HANDOFF 3.4 rule b): no donor is named in them.
UNBUILT_DESIGN_DOCS = ("sunken-temple-rework.md", "molten-core-rework.md", "molten-core-lucifron-rework.md",
                       "molten-core-magmadar-rework.md", "raid-loot-t1.md", "raid-sets-t1.md")

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system), measured 2026-12-16 with the
# cells lock as it stood. A literal, never the live row: after the write run the live rows carry the built damage
# (RB-109).
# Against stock (34.71, 35.23, 35.94, 46.47) no Normal tier is more than 10% under (G4: no lift).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "mara_megashot_rifle": (40.07, 57.14),
    "mara_inventors_focal_sword": (35.19, 48.00),
    "mara_charstone_dirk": (35.81, 48.00),
    "mara_princess_theradras_scepter": (45.42, 61.11),
}
WEAPONS = set(BUILT_DPS)

# Effect items. key -> the item spell's trigger (maraudon_effects.py: the item spell of the family, never a payout or a
# helper spell). The list effects' slice of the `maraudon_items` reservation is 218940-218969.
EFFECT_KEYS: dict[str, SpellTrigger] = {
    "mara_dud_detonator": SpellTrigger.ON_EQUIP,
    "mara_princess_theradras_scepter": SpellTrigger.ON_EQUIP,
}
# The item spell of each effect: the Dud Detonator's Equip proc aura (218940; its drop 218941, the blast 218942 and the
# explosion look 218943 are the triggered spells and the helper's) and the Scepter's Equip melee proc aura (218955; its
# payout is Wound 218956).
EFFECT_SPELLS = {"mara_dud_detonator": 218940, "mara_princess_theradras_scepter": 218955}
EFFECT_SPELL_SLICE = range(218940, 218970)
# The Scepter's weapon multiplier per tier: the two-hand mace's role cell (1.0 on Normal, 0.791 from Heroic up) times
# the 0.7 effect discount (the other effect item, the Dud Detonator, takes the flat 0.7).
EFFECT_WEAPON_MULTS: dict[str, dict[str, float]] = {
    "mara_princess_theradras_scepter": {"normal": 0.7, "heroic": 0.5537, "empowered_1": 0.5537,
                                        "empowered_2": 0.5537, "empowered_3": 0.5537},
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
    """{short stat names} of a doc stats cell ("Agility, Crit; Defense goes" -> {Agi, Crit}); the doc's "extra
    Stamina" is Stamina's own quarter more, not a stat of the shape."""
    return {DOC_STATS[s.strip()] for s in stats_cell.split(";")[0].split(",") if s.strip() != "extra Stamina"}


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


class MaraudonListCItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.shapes = _shape_catalog()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text): lists A and B and the hard mode list included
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
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS) | set())
        # declared boss by boss in the HANDOFF table's order (Gizlock, Theradras)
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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree on all 44 rows (33 alters, 11 adds; per
        boss 4/5/4/3/5/4/5/5/9), and this file's 14 rows equal this file's tables (names, boss, call, type, slot,
        stats). The docs/ checkout is a nested private repo and may be absent (CI): a skip."""
        main = DOC_DUNGEONS / "maraudon-rework.md"
        copy = DOC_DUNGEONS / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/maraudon-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        parsed, copied = {}, {}
        # the hub: Type | Slot | Stats | Item | Call | Boss (the new items are bold)
        for cells in _table(main, r"^### Loot list", r"^- \*\*Per boss", 6):
            kind, slot, stats, item, call, boss = cells[:6]
            parsed[item.strip("*")] = (boss, call, kind, slot, _short(stats))
        # the loot copy: Boss | Item | Call | Type | Slot | Stats
        for cells in _table(copy, r"^### Maraudon\s*$", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            copied[item.strip("*")] = (boss, call, kind, slot, _short(stats))
        self.assertEqual(parsed, copied)  # the two docs agree on every row
        self.assertEqual(len(parsed), 44)
        calls = [call for _, call, *_ in parsed.values()]
        self.assertEqual((calls.count("Alter"), calls.count("Add")), (33, 11))
        per_boss = {}
        for boss, *_ in parsed.values():
            per_boss[boss] = per_boss.get(boss, 0) + 1
        self.assertEqual(per_boss, DOC_BOSS_COUNTS)
        mine = {name: row for name, row in parsed.items() if row[0] in DOC_BOSS}
        self.assertEqual(set(mine), set(by_name))
        self.assertEqual(len(parsed) - len(mine), 30)  # lists A and B's rows
        self.assertTrue({row[0] for name, row in parsed.items() if name not in mine} <= OTHER_BOSSES)
        for name, (boss, call, kind, slot, stats) in mine.items():
            key = by_name[name]
            self.assertEqual(DOC_BOSS[boss], LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. No alter changes its slot: the gun stays ranged (26), the Buckler a shield (14),
        the Scepter a two-hand mace (17), the Dirk and the sword one-hand (13)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        for key, inv in (("mara_megashot_rifle", 26), ("mara_gizlocks_hypertech_buckler", 14),
                         ("mara_inventors_focal_sword", 13), ("mara_charstone_dirk", 13),
                         ("mara_princess_theradras_scepter", 17), ("mara_gemshard_heart", 2),
                         ("mara_blackstone_ring", 11), ("mara_dud_detonator", 12)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        if not self.written:
            for entry, (cls, sub, inv) in ((17717, (2, 3, 26)), (17718, (4, 6, 14)), (17719, (2, 7, 13)),
                                           (17710, (2, 15, 13)), (17766, (2, 5, 17)), (17707, (4, 0, 2)),
                                           (17713, (4, 0, 11)), (17711, (4, 4, 7)), (17714, (4, 3, 9)),
                                           (17715, (4, 1, 1))):
                row = self.rows[entry]
                self.assertEqual((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])),
                                 (cls, sub, inv), entry)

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
        self.assertEqual(len(set(NAMES.values())), 14)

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
        Rare, Bind on Pickup, with no suffix, no set, no limit category and no faction or class bit (B28), and the
        stock Flags are kept (G19). Pinned from the live rows before the write run only (the write run rewrites
        them)."""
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
                continue  # the write run rewrote the live rows
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["RandomProperty"]), 0, key)
            self.assertEqual(int(row["itemset"]), 0, key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)  # B28: no class bit
            self.assertEqual(int(row["AllowableRace"]), -1, key)  # B28: no faction bit
            self.assertEqual(int(row["FlagsExtra"]), 0, key)  # B28: no faction flag
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR[decl.base], key)
            self.assertEqual(int(row["block"]), STOCK_BLOCK.get(decl.base, 0), key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list (Gizlock 53, Theradras 54); required level
        the item level - 5. Every boss of this list has stock items."""
        for boss in BOSS_ORDER:
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertTrue(own, boss)
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertEqual(_boss_levels(GIZLOCK), (53, 48))
        self.assertEqual(_boss_levels(THERADRAS), (54, 49))
        # the stock rows' required level is 48 on all ten: Theradras's adds take 49 (one more, as Amnennar's did)
        self.assertEqual({STOCK_ROWS[e][1] for e in STOCK_ROWS}, {48})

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

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog (no shape is added here), and the pairs the doc names are
        the live ones."""
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, self.shapes, f"{key}: {name}")
        want = {"Crit/Proc": 39, "Crit/CDH": 37, "Crit (Solo)": 25, "Haste/Mastery": 33, "Haste/Versatility": 35,
                "Versatility/Proc": 85, "Crit/Haste": 29, "Crit/Versatility": 32, "Crit/Mastery": 30,
                "Haste (Solo)": 26, "Dodge (Solo)": 54}
        for name, shape_id in want.items():
            self.assertEqual(self.shapes[name]["shape_id"], shape_id, name)

    def test_secondary_counts(self):
        """The list's secondary split: three items with one secondary (the sword, the Scepter, the Bindings) and eleven
        with two (the neck, the ring and the trinket included)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[1]), sorted(("mara_inventors_focal_sword", "mara_princess_theradras_scepter",
                                                      "mara_stonemothers_bindings")))
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 3, 2: 11})

    def test_jewelry_and_the_primary_less_trinket(self):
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
        """Dodge goes on tank gear only: Stonemother's Bindings, the Leather Tank wrist (Agility, Dodge, extra
        Stamina). No Parry or Block is on this list; no Strength on leather or mail, no Agility on plate, no Spirit."""
        dodge = set()
        for key, decl in self.decls.items():
            self.assertNotRegex(decl.secondary, r"Parry|Block", key)
            if re.search(r"Dodge", decl.secondary):
                dodge.add(key)
        self.assertEqual(dodge, {"mara_stonemothers_bindings"})
        self.assertEqual(self.decls["mara_stonemothers_bindings"].primary, "Agility (Solo)")
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, EXTRA_STAMINA)
        for key, primary in (("mara_minefield_stompers", "Agility (Solo)"),
                             ("mara_bracers_of_the_stone_princess", "Agility (Solo)"),
                             ("mara_elemental_rockridge_leggings", "Strength (Solo)"),
                             ("mara_mourners_stone_mantle", "Intellect (Solo)"),
                             ("mara_eye_of_theradras", "Intellect (Solo)"),
                             ("mara_princess_theradras_scepter", "Strength (Solo)"),
                             ("mara_megashot_rifle", "Agility (Solo)")):
            self.assertEqual(self.decls[key].primary, primary, key)

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, trinkets, jewelry, shields, guns, alters
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1], ("Two-hand", "Off-hand", "Ranged", "Trinket", "Finger", "Neck"), key)
        # at most one socketed piece per boss, all new items (an alter keeps its stock shape)
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
            self.assertIsNone(LIST[key][1], key)
        self.assertEqual(per_boss, {boss: 1 for boss in BOSS_COUNT})
        for key, sockets in SOCKETS.items():  # damage and healing pieces: red
            self.assertEqual(sockets, (R,), key)
        # the bonus follows the first secondary in the doc's order
        for key, bonus in BONUS.items():
            first = LIST[key][2].split()[1]
            self.assertEqual(bonus, BONUS_BY_FIRST[first], key)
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
        """The list changes no stock entry's class, subclass or slot, flag or set: the only columns a declaration sets
        are Bind on Pickup on every new item (none of the ten stock rows has a resistance, a random property or a class
        mask to clear). No declaration sets a Flags, FlagsExtra or AllowableRace (B28; G19: the stock Flags stay)."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            want = dict(EXTRA_COLUMNS.get(key, {}))
            if decl.base is None:
                want["bonding"] = 1
            self.assertEqual(columns, want, key)
            self.assertNotIn("itemset", columns, key)
            self.assertNotIn("Flags", columns, key)
            self.assertNotIn("FlagsExtra", columns, key)
            self.assertNotIn("AllowableRace", columns, key)
            self.assertNotIn("AllowableClass", columns, key)
            self.assertNotIn("RandomProperty", columns, key)
        self.assertEqual({k: d.keep_spells for k, d in self.decls.items() if d.keep_spells}, {})  # nothing is kept

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix, no class restriction, no item
        set (the tracker: no sets), the stock Flags (G19: Gemshard Heart 64 and Blackstone Ring 524288 on every tier,
        the Heroic flag 0x8 on the Heroic tier only) and B28: FlagsExtra 0 and AllowableRace -1."""
        for key, tiers in self.built.items():
            stock = LIST[key][1]
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableRace"]), -1, f"{key} {tier}")  # B28
                self.assertEqual(int(built.row["FlagsExtra"]), 0, f"{key} {tier}")  # B28
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertAlmostEqual(float(built.breakdown["set_discount"]), 1.0, msg=f"{key} {tier}")
                want = (STOCK_FLAGS[stock] if stock is not None else 0) | (0x8 if tier == "heroic" else 0)
                self.assertEqual(int(built.row["Flags"]), want, f"{key} {tier}")

    def test_the_gun_keeps_its_stock_shape(self):
        """Megashot Rifle stays a gun (a ranged slot, subclass 3) and keeps its Physical damage type and speed on every
        tier; no declaration sets an ammo type, and none of the list's rows has one."""
        for tier, built in self.built["mara_megashot_rifle"].items():
            self.assertEqual(int(built.row["dmg_type1"]), 0, tier)  # Physical
            self.assertEqual(int(built.row["delay"]), 1700, tier)
            self.assertEqual(int(built.row["subclass"]), 3, tier)
        for key, decl in self.decls.items():
            self.assertNotIn("ammo_type", dict(decl.columns), key)
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row.get("ammo_type") or 0), 0, f"{key} {tier}")

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the caster one-handers (an Intellect primary) take the 60-100 physical cell on every tier
        for key in DECLARED_MULTS:
            self.assertEqual(self.decls[key].primary, "Intellect (Solo)", key)
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                self.assertEqual(mult, CASTER_MAIN_HAND_MULT, f"{key} {tier}")
        # the bucket-step check accepted the gun, the shield and the two-hand mace on their live role cells
        for key in ("mara_megashot_rifle", "mara_gizlocks_hypertech_buckler", "mara_princess_theradras_scepter"):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)
        # G4 (ruled A): a Normal weapon tier more than 10% under its stock DPS is lifted to stock with tier_extra_dps;
        # every Normal tier of this list is within 10% (test_weapon_dps), so none is declared
        self.assertEqual({k: d.tier_extra_dps for k, d in self.decls.items() if d.tier_extra_dps}, {})
        self.assertEqual({k: d.extra_dps for k, d in self.decls.items() if d.extra_dps is not None}, {})
        self.assertEqual({k: d.free_dps for k, d in self.decls.items() if d.free_dps}, {})

    def test_role_cells_are_frozen(self):
        """Every weapon-tier role cell this list reads is in the cells lock already (no new line for INT to append) and
        no weapon fell back to the live physical cell."""
        self.assertEqual(self.cells.physical.fallbacks, {})
        self.assertEqual(self.cells.appended, {})

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock row's, the Heroic tier reads more
        than the Normal one, none is zero, the built DPS is pinned, and (G4) no Normal tier is more than 10% under its
        stock DPS (a weapon more than 10% off its cell on any tier would be a finding in the report). The stock rows
        are pinned before the write run only."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(weapons, WEAPONS)
        for key in weapons:
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            self.assertEqual(int(normal.row["delay"]), STOCK_WEAPONS[decl.base][0], key)
            self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
            self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
            self.assertGreaterEqual(normal.dps, 0.9 * STOCK_DPS[decl.base], f"{key}: G4 would lift the Normal tier")
        if not self.written:
            for entry, (delay, low, high) in STOCK_WEAPONS.items():
                row = self.rows[entry]
                self.assertEqual(int(row["delay"]), delay, entry)
                self.assertAlmostEqual(float(row["dmg_min1"]), low, places=2, msg=entry)
                self.assertAlmostEqual(float(row["dmg_max1"]), high, places=2, msg=entry)
                self.assertEqual(int(row["dmg_type1"]), 0, entry)  # Physical
        # armor, jewelry, trinkets and the shield carry no weapon fields
        for key in set(self.built) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_shield(self):
        """The Buckler stays a shield: armor and block on every tier (the stock block 32 on the Normal tier)."""
        for tier, built in self.built["mara_gizlocks_hypertech_buckler"].items():
            self.assertGreater(int(built.row["armor"]), 0, tier)
            self.assertGreater(int(built.row["block"]), 0, tier)
        self.assertEqual(int(self.built["mara_gizlocks_hypertech_buckler"]["normal"].row["block"]), 32)
        self.assertEqual(int(self.built["mara_gizlocks_hypertech_buckler"]["normal"].row["armor"]), 1835)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Hit, the wrong primaries, Spirit on a cloth head, Intellect and Spirit on a
        neck) are not on any built row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("mara_megashot_rifle", {"Agi", "Crit", "Proc"}),  # Hit goes
                            ("mara_gizlocks_hypertech_buckler", {"Int", "Crit", "CDH"}),
                            ("mara_inventors_focal_sword", {"Int", "Crit"}),  # gains Intellect
                            ("mara_gemshard_heart", {"Haste", "Vers"}),  # Intellect and Spirit go
                            ("mara_charstone_dirk", {"Int", "Haste", "Mastery"}),
                            ("mara_elemental_rockridge_leggings", {"Str", "Crit", "Haste"}),
                            ("mara_blackstone_ring", {"Vers", "Proc"}),  # Hit goes
                            ("mara_bracers_of_the_stone_princess", {"Agi", "Crit", "Vers"}),  # Intellect goes
                            ("mara_eye_of_theradras", {"Int", "Crit", "Mastery"}),  # Spirit goes
                            ("mara_princess_theradras_scepter", {"Str", "Haste"})):  # no stat line today
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Int", self.built["mara_gemshard_heart"][tier].stats, tier)
            self.assertNotIn("Spi", self.built["mara_gemshard_heart"][tier].stats, tier)
            self.assertNotIn("Int", self.built["mara_bracers_of_the_stone_princess"][tier].stats, tier)
            self.assertNotIn("Spi", self.built["mara_eye_of_theradras"][tier].stats, tier)
            for key in ("mara_megashot_rifle", "mara_blackstone_ring"):
                self.assertNotIn("Hit", self.built[key][tier].stats, tier)
        # the stock Scepter has no Stamina line; the built one carries it on every tier (every item does)
        for tier, built in self.built["mara_princess_theradras_scepter"].items():
            stamina = [int(built.row[f"stat_value{n}"]) for n in range(1, 11) if int(built.row[f"stat_type{n}"]) == 7]
            self.assertTrue(stamina and stamina[0] > 0, tier)

    # --- the stock spell slots, the effects -----------------------------------------------------------------------

    def test_the_new_effects(self):
        """The two effect items declare `spells=` naming a `scale="budget"` spell of maraudon_effects.py, in the list
        effects' slice 218940-218969, the item spell of its family (never a payout or a helper), every tier's row
        carrying exactly that one spell on slot 1 (the per-tier copies are made at the write run); nobody else of this
        list declares one and no other declaration declares these two spells."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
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
        self.assertEqual(len({EFFECT_SPELLS[k] for k in EFFECT_KEYS}), len(EFFECT_KEYS))  # different spells
        # no other tier row of the list has a spell slot (nothing is kept; the five stock Equips are absorbed)
        for key, tiers in self.built.items():
            if key in EFFECT_KEYS:
                continue
            for tier, built in tiers.items():
                if key in STOCK_EQUIP_SLOTS_BY_KEY and tier == "normal":
                    continue  # the stock entry keeps its Equip in the database (the server clears it)
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        # the spells are no other declaration's (lists A and B and the hard mode list included)
        taken = {s.spell_id for d in self.others if d.spells for s in d.spells}
        self.assertFalse(taken & set(EFFECT_SPELLS.values()))

    def test_the_rebuilt_wound_replaces_the_stock_slot(self):
        """Princess Theradras' Scepter (Wound 21961, 1 proc a minute) loses its stock Chance on hit slot and takes the
        rebuilt spell in its place on every tier; the stock spell is never edited (the live row is pinned before the
        write run, and 21961 is no spell this repo declares)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        key, entry = "mara_princess_theradras_scepter", 17766
        stock = STOCK_PROC_SLOTS[entry][0]
        self.assertNotIn(stock, spell_ids, key)  # the stock spell is untouched: no declaration here owns it
        self.assertNotEqual(self.decls[key].spells[0].spell_id, stock, key)
        for tier, built in self.built[key].items():
            self.assertEqual(int(built.row["spellid_1"]), EFFECT_SPELLS[key], f"{key} {tier}")
            for n in range(1, 6):
                self.assertNotEqual(int(built.row[f"spellid_{n}"]), stock, f"{key} {tier}")
            # the stock slot's procs a minute are gone with it: the rebuilt proc is a flat chance with its own cooldown
            self.assertEqual(float(built.row["spellppmRate_1"]), 0.0, f"{key} {tier}")
        if not self.written:
            row = self.rows[entry]
            spell, trigger, ppm = STOCK_PROC_SLOTS[entry]
            self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"])),
                             (spell, trigger, ppm), entry)
            self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), entry)

    def test_the_stat_equips_fold_into_the_budget(self):
        """The five stock Equip stat spells (21433 ranged Attack Power on the Megashot Rifle, 21618 mana per 5 sec on
        the Buckler, 21623 mana per 5 sec on the Dirk, 9331 Attack Power on the Ring, 9336 Attack Power on the Bracers)
        fold into the budget (`absorbed_spell_slots`, the default; the doc lists stats only), so every minted tier has
        the slot cleared (the stock entry, the Normal tier, keeps it in the database and the server clears it at boot),
        no declaration keeps or owns them, and the stock spells (each shared with other stock items) stay untouched."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        by_key = {key: entry for key, (_, entry, _) in LIST.items()}
        for key in STOCK_EQUIP_SLOTS_BY_KEY:
            entry = by_key[key]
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
        # the other four alters have nothing to absorb or replace
        for key in set(self.decls) - STOCK_EQUIP_SLOTS_BY_KEY - set(EFFECT_KEYS):
            for tier, built in self.built.get(key, {}).items():
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 0, f"{key} {tier}")

    def test_the_effect_discount_and_limit_category(self):
        """The two effect items pay 0.7 of their budget on every tier (the Scepter its role cell times 0.7) and want a
        shared unique-equipped limit category (the write run mints it): nobody else does (G18 A: no wearer carries two
        Scepters, of any tiers)."""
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

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it); every item carries
        Stamina."""
        assert_shape_stats_on_every_tier(self, self.decls)
        for key, decl in self.decls.items():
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
        """Hit, Defense, MP5, Attack Power and Spell Power are not stats of any materialized armor piece, jewelry or
        trinket (a caster weapon's off-budget Spell Power line aside)."""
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
                # The caster one-handers (the 0.445 cell): a handful of stat points is rounded per line and the
                # weapon's Spell Power line carries most of the budget. The total (lines plus Spell Power) must still
                # grow tier by tier.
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
        stock item of the doc's type, never another declaration's donor or stock entry (lists A and B and the hard mode
        list included: the registry holds every file), one of this stage's own 34 stock entries (rule d), the stock twin
        17733, one of the two BWL ids on the T2 donor checklist, a crafted set look donor (`lib/crafting_sets_data.py`)
        nor a donor an unbuilt design names (rule b; the docs, when present). Stats only: the donor's Equip spell is
        not copied (a new item copies the look columns, not spells). Rule c (a stock boss drop of Sunken Temple or
        Molten Core) is a live read, in the report."""
        self.assertEqual(len(DONORS), 4)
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
        self.assertEqual(len(set(DONORS.values())), 4)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & ALL_STOCK_34)  # rule d: none of this stage's own stock entries
        self.assertFalse(set(DONORS.values()) & {STOCK_TWIN})
        self.assertFalse(set(DONORS.values()) & BWL_DONORS)  # rule b: the T2 donor checklist's two ids
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
        # rule b: no donor is an entry an unbuilt design keeps or uses (pinned by name when the docs are checked out)
        docs = [DOC_DUNGEONS / name for name in UNBUILT_DESIGN_DOCS]
        present = [path for path in docs if path.is_file()]
        if present:
            text = " ".join(path.read_text(encoding="utf-8") for path in present).lower()
            for key, donor in DONORS.items():
                self.assertNotIn(self.rows[donor]["name"].lower(), text, f"{key}: donor {donor}")


if __name__ == "__main__":
    unittest.main()
