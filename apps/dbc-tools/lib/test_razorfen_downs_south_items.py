"""
The Razorfen Downs south arm list items (gear stage RFDG-LIST-S: The Idol (Plaguemaw the Rotting), Tuten'kash and
Mordresh Fire Eye): source/items/razorfen_downs_south.py.

Checks:
  - the list: 16 items on the dungeon ladder, keys `rfd_` (the hard mode items are `rfd_hm_`, the quest rewards `rfdq_`,
    other files; this test selects its own keys, never a prefix, because the west arm list shares it), one declaration
    per stock entry (8 `base=` items, 8 new), the bosses' counts (The Idol 6, Tuten'kash 5, Mordresh Fire Eye 5),
    declared boss by boss in the HANDOFF table's order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/razorfen-downs-rework.md
    ## Loot names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    RAZORFEN_DOWNS_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's table and the loot copy
    docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Downs" are parsed: the two agree row for row (31 rows, 18
    alters and 13 adds) and this file's 16 rows equal this file's tables (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5 (The Idol 40 / 35, Tuten'kash 42 / 37, Mordresh Fire Eye 41 / 36); a stock item keeps its stock
    level and required level (pinned from a live read, 2026-12-12, before the write run); Normal is Rare, Heroic 66 Epic
    up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists, except the one the integration work package adds (shape 111, Dodge/Mastery/
    Versatility, Carapace of Tuten'kash): that item is checked at the declaration until the shape lands and everywhere
    once it has;
  - jewelry carries secondaries only, the socket picks, new items Bind on Pickup with a look, the alter columns
    (`RandomProperty=0` and `nature_res=0` on the Arachnid Gloves, `AllowableClass=-1` on the Plaguerot Sprig; B28:
    FlagsExtra 0 and AllowableRace -1 on every tier), the declared multipliers, the weapons' speed and DPS;
  - the effect: Cinder of the Quenched Idol names its spell of razorfen_downs_effects.py on every tier, pays the 0.7
    discount and has a shared unique-equipped limit category; no alter has a spell slot today and none is declared;
  - the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration (the west arm, the hard mode list
    and the whole tree), not one of the dungeon's 18 stock entries, not a crafted-set look, not one of the two BWL ids
    on the T2 donor checklist and (when the docs are present) not named in the Razorfen Downs, Maraudon or T1 raid
    designs.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding, class mask, random property, resistances) are pinned only while no lock line holds one of this
list's keys; names exclude this list's own minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_south_items.py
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

DOCS_DIR = Path(os.environ.get("RAZORFEN_DOWNS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC_DUNGEONS = DOCS_DIR / "dungeons"
R = Socket.RED

IDOL, TUTENKASH, MORDRESH = "The Idol", "Tuten'kash", "Mordresh Fire Eye"
BOSS_COUNT = {IDOL: 6, TUTENKASH: 5, MORDRESH: 5}
BOSS_ORDER = [IDOL, TUTENKASH, MORDRESH]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-12), required level the item level - 5. Every boss of this arm has a stock item (no G1 question). A change is
# one line in source/items/razorfen_downs_south.py and one here.
BOSS_LEVEL = {IDOL: 40, TUTENKASH: 42, MORDRESH: 41}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "rfd_swine_fists": (IDOL, 10760, "Agi Dodge Vers"),
    "rfd_plaguerot_sprig": (IDOL, 10766, "Spi Vers"),
    "rfd_the_chefs_tenderizer": (IDOL, None, "Agi Crit CDH"),
    "rfd_ovenkeepers_legplates": (IDOL, None, "Int Vers CDH"),
    "rfd_captains_command_grips": (IDOL, None, "Agi Haste Vers"),
    "rfd_cinder_of_the_quenched_idol": (IDOL, None, "Agi Vers"),
    "rfd_carapace_of_tutenkash": (TUTENKASH, 10775, "Str Dodge Mastery Vers"),
    "rfd_silky_spider_cape": (TUTENKASH, 10776, "Spi Haste CDH"),
    "rfd_arachnid_gloves": (TUTENKASH, 10777, "Agi Mastery CDH"),
    "rfd_strandwalker_slippers": (TUTENKASH, None, "Spi Crit Vers"),
    "rfd_strandwound_band": (TUTENKASH, None, "Vers Mastery"),
    "rfd_glowing_eye_of_mordresh": (MORDRESH, 10769, "Vers CDH"),
    "rfd_mordreshs_lifeless_skull": (MORDRESH, 10770, "Int Crit CDH"),
    "rfd_deathmage_sash": (MORDRESH, 10771, "Int Haste Vers"),
    "rfd_flockburner_pauldrons": (MORDRESH, None, "Int Crit Mastery"),
    "rfd_skullpile_shoulderguards": (MORDRESH, None, "Str Haste Vers"),
}
NAMES = {
    "rfd_swine_fists": "Swine Fists",
    "rfd_plaguerot_sprig": "Plaguerot Sprig",
    "rfd_the_chefs_tenderizer": "The Chef's Tenderizer",
    "rfd_ovenkeepers_legplates": "Ovenkeeper's Legplates",
    "rfd_captains_command_grips": "Captain's Command Grips",
    "rfd_cinder_of_the_quenched_idol": "Cinder of the Quenched Idol",
    "rfd_carapace_of_tutenkash": "Carapace of Tuten'kash",
    "rfd_silky_spider_cape": "Silky Spider Cape",
    "rfd_arachnid_gloves": "Arachnid Gloves",
    "rfd_strandwalker_slippers": "Strandwalker Slippers",
    "rfd_strandwound_band": "Strand-wound Band",
    "rfd_glowing_eye_of_mordresh": "Glowing Eye of Mordresh",
    "rfd_mordreshs_lifeless_skull": "Mordresh's Lifeless Skull",
    "rfd_deathmage_sash": "Deathmage Sash",
    "rfd_flockburner_pauldrons": "Flockburner Pauldrons",
    "rfd_skullpile_shoulderguards": "Skullpile Shoulderguards",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "rfd_swine_fists": ("Leather", "Hands"),
    "rfd_plaguerot_sprig": ("Wand", "Ranged"),
    "rfd_the_chefs_tenderizer": ("Mace", "Two-hand"),
    "rfd_ovenkeepers_legplates": ("Plate", "Legs"),
    "rfd_captains_command_grips": ("Mail", "Hands"),
    "rfd_cinder_of_the_quenched_idol": ("Trinket", "Trinket"),
    "rfd_carapace_of_tutenkash": ("Plate", "Chest"),
    "rfd_silky_spider_cape": ("Cloak", "Back"),
    "rfd_arachnid_gloves": ("Leather", "Hands"),
    "rfd_strandwalker_slippers": ("Cloth", "Feet"),
    "rfd_strandwound_band": ("Ring", "Finger"),
    "rfd_glowing_eye_of_mordresh": ("Neck", "Neck"),
    "rfd_mordreshs_lifeless_skull": ("Held in off-hand", "Off-hand"),
    "rfd_deathmage_sash": ("Cloth", "Waist"),
    "rfd_flockburner_pauldrons": ("Mail", "Shoulder"),
    "rfd_skullpile_shoulderguards": ("Plate", "Shoulder"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Leather", "Hands"): {(4, 2, 10)}, ("Mail", "Hands"): {(4, 3, 10)}, ("Plate", "Legs"): {(4, 4, 7)},
    ("Plate", "Chest"): {(4, 4, 5)}, ("Cloak", "Back"): {(4, 1, 16)}, ("Cloth", "Feet"): {(4, 1, 8)},
    ("Cloth", "Waist"): {(4, 1, 6)}, ("Mail", "Shoulder"): {(4, 3, 3)}, ("Plate", "Shoulder"): {(4, 4, 3)},
    ("Ring", "Finger"): {(4, 0, 11)}, ("Neck", "Neck"): {(4, 0, 2)}, ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Held in off-hand", "Off-hand"): {(4, 0, 23)},
    ("Wand", "Ranged"): {(2, 19, 26)}, ("Mace", "Two-hand"): {(2, 5, 17)},
}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"The Idol (Plaguemaw)": IDOL, "Tuten'kash": TUTENKASH, "Mordresh Fire Eye": MORDRESH}
# The west arm's bosses (the other 15 rows of the 31-row table).
WEST_BOSSES = {"Glutton", "Ragglesnout (rare)", "Amnennar the Coldbringer"}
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

# The one declaration whose shape does not exist yet: the integration work package adds shape 111 (Dodge/Mastery/
# Versatility, kind 1, Even, stats 13, 22, 23, no rule) in rev_razorfen_downs_gear_shapes.sql. Until then it is not
# materialized.
PENDING_SHAPES = {"rfd_carapace_of_tutenkash": "Dodge/Mastery/Versatility"}
PENDING_SHAPE_ID = 111
PENDING_SHAPE_STATS = [13, 22, 23]

# The 8 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# This dungeon's 18 stock entries (the 8 here and LIST-W's 10): never a look donor (HANDOFF 3.3 rule d).
ALL_STOCK_18 = STOCK_ENTRIES | {10772, 10774, 10758, 10767, 10768, 10761, 10762, 10763, 10764, 10765}
# The two BWL ids on the T2 donor checklist (HANDOFF 3.3 rule b): never a donor.
BWL_DONORS = {19339, 19342}
# The live stock rows, read 2026-12-12 (HANDOFF 1.3): (item level, required level, quality). All Rare.
STOCK_ROWS = {10760: (39, 34, 3), 10766: (40, 35, 3), 10775: (42, 40, 3), 10776: (42, 35, 3), 10777: (42, 37, 3),
              10769: (41, 36, 3), 10770: (41, 36, 3), 10771: (41, 36, 3)}
# The stock Flags column: all 0 (no unique flag), nothing to keep. FlagsExtra 0 and AllowableRace -1 on all (B28).
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS}
# The stock AllowableClass: -1 on all but the Plaguerot Sprig (128, mage only: G7 A opens it).
STOCK_ALLOWABLE_CLASS = {entry: -1 for entry in STOCK_ROWS} | {10766: 128}
# The stock random property (Arachnid Gloves 739) and resistances (Arachnid Gloves Nature 10): the alters clear them.
STOCK_RANDOM_PROPERTY = {entry: 0 for entry in STOCK_ROWS} | {10777: 739}
STOCK_RESISTANCES = {entry: {} for entry in STOCK_ROWS} | {10777: {"nature_res": 10}}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    10760: ((4, 7), (3, 7), (7, 9)),         # Strength 7, Agility 7, Stamina 9
    10766: ((7, 7),),                        # Stamina 7 (its spell power line is value 0)
    10775: ((4, 11), (3, 9), (7, 13)),       # Strength 11, Agility 9, Stamina 13
    10776: ((6, 11), (7, 7)),                # Spirit 11, Stamina 7
    10777: (),                               # no stat line (a random property and Nature resistance only)
    10769: ((32, 8), (45, 4), (7, 7)),       # Crit rating 8, Spell Power 4, Stamina 7
    10770: ((45, 15), (7, 7)),               # Spell Power 15, Stamina 7
    10771: ((5, 7), (45, 9), (7, 9)),        # Intellect 7, Spell Power 9, Stamina 9
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident)
STOCK_ARMOR = {10760: 74, 10766: 0, 10775: 446, 10776: 30, 10777: 79, 10769: 0, 10770: 0, 10771: 33}
# the stock wand's speed (ms) and damage range (Nature, damage type 3): the speed stays on every tier; the stock DPS is
# the report's baseline
STOCK_DELAY = {10766: 1600}
STOCK_DAMAGE = {10766: (40.2416, 74.7344)}

# One socketed standalone piece per boss (the doc names none: designer questions, G14 A). The first socket is red, blue
# on tank gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge) by the item's first secondary.
SOCKETS = {
    "rfd_captains_command_grips": (R,),   # The Idol, Mail Agility hands (Haste first)
    "rfd_strandwalker_slippers": (R,),    # Tuten'kash, Cloth Spirit feet (Crit first)
    "rfd_flockburner_pauldrons": (R,),    # Mordresh Fire Eye, Mail Intellect shoulder (Crit first)
}
BONUS = {"rfd_captains_command_grips": 3267, "rfd_strandwalker_slippers": 2874, "rfd_flockburner_pauldrons": 2874}
# The stock +4 enchant by the first secondary (Mastery, Haste, CDH take Haste; Versatility and Proc take Crit).
BONUS_BY_FIRST = {"Crit": 2874, "Haste": 3267, "Mastery": 3267, "CDH": 3267, "Vers": 2874, "Proc": 2874,
                  "Dodge": 2871, "Parry": 2871}
# Two-handers, trinkets, jewelry, the wand and the alters never carry a socket.
NEVER_SOCKETS = {key for key in LIST if key not in SOCKETS}
# Jewelry (ring, neck) carries secondaries only.
JEWELRY = {"rfd_strandwound_band", "rfd_glowing_eye_of_mordresh"}
NO_PRIMARY = JEWELRY
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "rfd_the_chefs_tenderizer": 15260, "rfd_ovenkeepers_legplates": 10133, "rfd_captains_command_grips": 7489,
    "rfd_cinder_of_the_quenched_idol": 21769, "rfd_strandwalker_slippers": 14418, "rfd_strandwound_band": 5007,
    "rfd_flockburner_pauldrons": 18320, "rfd_skullpile_shoulderguards": 8319,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: the Sprig opens to every
# class (G7 A), the Gloves lose their random property and Nature resistance.
EXTRA_COLUMNS = {
    "rfd_plaguerot_sprig": {"AllowableClass": -1},
    "rfd_arachnid_gloves": {"RandomProperty": 0, "nature_res": 0},
}
# The multipliers a declaration sets: none (the bucket-step check passes every weapon-tier slot of this arm).
DECLARED_MULTS: dict[str, float] = {}
# The unbuilt designs' docs (HANDOFF 3.3 rule b): no donor is named in them.
UNBUILT_DESIGN_DOCS = ("razorfen-downs-rework.md", "maraudon-rework.md", "raid-loot-t1.md", "raid-sets-t1.md")

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system). The Plaguerot Sprig's Normal tier
# is lifted to its stock DPS 35.93 (LS-Q1, user 2026-12-12; the cell alone gave 26.96); its Heroic keeps the wand cell.
# A literal, never the live row: after the write run 10766 carries the lifted damage (RB-109). The new two-hand mace
# has no stock row. Measured 2026-12-12 with the cells lock as it stood.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "rfd_plaguerot_sprig": (35.93, 45.71),
    "rfd_the_chefs_tenderizer": (35.55, 61.11),
}
WEAPONS = set(BUILT_DPS)

# Effect items. key -> the item spell's trigger (razorfen_downs_effects.py: the item spell, never a helper it casts).
# The list effects' slice of the `razorfen_downs_items` reservation is 218860-218889.
EFFECT_KEYS = {
    "rfd_cinder_of_the_quenched_idol": SpellTrigger.ON_EQUIP,
}
EFFECT_SPELL_SLICE = range(218860, 218890)
# Cinder of the Quenched Idol 218860 (-> the Gout of Flame payout 218861): Equip proc aura, `scale="budget"`
# (razorfen_downs_effects.py)
EFFECT_SPELLS = {"rfd_cinder_of_the_quenched_idol": 218860}
EFFECT_SCALE = {"rfd_cinder_of_the_quenched_idol": "budget"}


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


class RazorfenDownsSouthItemsTest(unittest.TestCase):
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
        # or `base=` would slip past a grep of the source text): the west arm and the hard mode list included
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
        self.assertEqual(len(bases), 8)
        self.assertEqual(len(self.decls) - len(bases), 8)  # eight new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("rfd_") and not key.startswith(("rfd_hm_", "rfdq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared boss by boss in the HANDOFF table's order (The Idol, Tuten'kash, Mordresh Fire Eye)
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree on all 31 rows (18 alters, 13 adds), and
        this file's 16 rows equal this file's tables (names, boss, call, type, slot, stats). The docs/ checkout is a
        nested private repo and may be absent (CI): a skip."""
        main = DOC_DUNGEONS / "razorfen-downs-rework.md"
        copy = DOC_DUNGEONS / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/razorfen-downs-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        parsed, copied = {}, {}
        for table, start in ((parsed, (main, r"^## Loot\s*$", r"^\*\*Hard mode")),
                             (copied, (copy, r"^### Razorfen Downs\s*$", r"^\*\*Hard mode"))):
            for cells in _table(*start, 6):
                boss, item, call, kind, slot, stats = cells[:6]
                table[item.strip("*")] = (boss, call, kind, slot, _short(stats))
        self.assertEqual(parsed, copied)  # the two docs agree on every row
        self.assertEqual(len(parsed), 31)
        calls = [call for _, call, *_ in parsed.values()]
        self.assertEqual((calls.count("Alter"), calls.count("Add")), (18, 13))
        mine = {name: row for name, row in parsed.items() if row[0] in DOC_BOSS}
        self.assertEqual(set(mine), set(by_name))
        self.assertEqual(len(parsed) - len(mine), 15)  # the west arm's rows
        self.assertTrue({row[0] for name, row in parsed.items() if name not in mine} <= WEST_BOSSES)
        for name, (boss, call, kind, slot, stats) in mine.items():
            key = by_name[name]
            self.assertEqual(DOC_BOSS[boss], LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. No alter changes its slot: the wand stays a wand (26), the Skull held in off-hand
        (23)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        for key, inv in (("rfd_plaguerot_sprig", 26), ("rfd_the_chefs_tenderizer", 17),
                         ("rfd_mordreshs_lifeless_skull", 23), ("rfd_glowing_eye_of_mordresh", 2),
                         ("rfd_cinder_of_the_quenched_idol", 12)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        if not self.written:
            for entry, inv in ((10766, 26), (10770, 23), (10769, 2), (10775, 5), (10776, 16), (10771, 6)):
                self.assertEqual(int(self.rows[entry]["InventoryType"]), inv, entry)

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
        self.assertEqual(len(set(NAMES.values())), 16)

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
        Rare, Bind on Pickup, with no suffix, no set, no limit category and no faction bit (B28); the Arachnid Gloves'
        random property and Nature resistance and the Plaguerot Sprig's class mask are the stock values the alters
        change (all pre-write only: the write run rewrites the live rows)."""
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
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["RandomProperty"]), STOCK_RANDOM_PROPERTY[decl.base], key)
            self.assertEqual(int(row["itemset"]), 0, key)
            self.assertEqual(int(row["AllowableClass"]), STOCK_ALLOWABLE_CLASS[decl.base], key)
            self.assertEqual(int(row["AllowableRace"]), -1, key)  # B28: no faction bit
            self.assertEqual(int(row["FlagsExtra"]), 0, key)  # B28: no faction flag
            self.assertEqual(int(row["Flags"]), STOCK_FLAGS[decl.base], key)
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)
            self.assertEqual(int(row["armor"]), STOCK_ARMOR[decl.base], key)
            self.assertEqual(int(row["block"]), 0, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), STOCK_RESISTANCES[decl.base].get(column, 0), f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list (The Idol 40, Tuten'kash 42, Mordresh Fire
        Eye 41); required level the item level - 5. Every boss of this arm has a stock item."""
        for boss in BOSS_ORDER:
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertTrue(own, boss)
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertEqual(_boss_levels(IDOL), (40, 35))
        self.assertEqual(_boss_levels(TUTENKASH), (42, 37))
        self.assertEqual(_boss_levels(MORDRESH), (41, 36))
        # the stock rows' required levels: item level - 5 on all but the Swine Fists' own 39 / 34 follow it too; the
        # Carapace (42 / 40) and the Cape (42 / 35) keep their stock required level (the adds still take 42 / 37)
        self.assertEqual({e: STOCK_ROWS[e][1] for e in (10775, 10776, 10777)}, {10775: 40, 10776: 35, 10777: 37})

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

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog, except Dodge/Mastery/Versatility (shape 111, Carapace of
        Tuten'kash), which the integration work package adds in rev_razorfen_downs_gear_shapes.sql: until it lands only
        that declaration is unresolvable, and once it is there it is shape 111 with stats Dodge, Mastery,
        Versatility."""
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
        want = {"Dodge/Versatility": 87, "Versatility (Solo)": 28, "Crit/CDH": 37, "CDH/Versatility": 74,
                "Haste/Versatility": 35, "Haste/CDH": 38, "Mastery/CDH": 84, "Crit/Versatility": 32,
                "Mastery/Versatility": 36, "Crit/Mastery": 30}
        for name, shape_id in want.items():
            self.assertEqual(self.shapes[name]["shape_id"], shape_id, name)
        self.assertEqual(self.decls["rfd_swine_fists"].secondary, "Dodge/Versatility")  # Leather Tank, 87
        self.assertEqual(self.decls["rfd_ovenkeepers_legplates"].secondary, "CDH/Versatility")  # 74
        self.assertEqual(self.decls["rfd_plaguerot_sprig"].secondary, "Versatility (Solo)")  # 28
        # the doc says Versatility, Mastery; the catalog's pair is Mastery/Versatility (the same two stats)
        self.assertEqual(self.decls["rfd_strandwound_band"].secondary, "Mastery/Versatility")

    def test_secondary_counts(self):
        """The list's secondary split: two items with one secondary (the Sprig and the Cinder), thirteen with two (the
        ring and the neck included) and one with three (Carapace of Tuten'kash)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[1]), sorted(("rfd_plaguerot_sprig", "rfd_cinder_of_the_quenched_idol")))
        self.assertEqual(by_count[3], ["rfd_carapace_of_tutenkash"])
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 2, 2: 13, 3: 1})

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
        """Dodge goes on tank gear only (Swine Fists, a Leather Tank piece with an Agility primary, and Carapace of
        Tuten'kash, a Plate Tank piece with a Strength primary); no Parry or Block is on this list; no Strength on
        leather or mail, no Agility on plate."""
        dodge = set()
        for key, decl in self.decls.items():
            self.assertNotRegex(decl.secondary, r"Parry|Block", key)
            if re.search(r"Dodge", decl.secondary):
                dodge.add(key)
        self.assertEqual(dodge, {"rfd_swine_fists", "rfd_carapace_of_tutenkash"})
        self.assertEqual(self.decls["rfd_swine_fists"].primary, "Agility (Solo)")
        self.assertEqual(self.decls["rfd_carapace_of_tutenkash"].primary, "Strength (Solo)")
        for key, primary in (("rfd_captains_command_grips", "Agility (Solo)"),
                             ("rfd_arachnid_gloves", "Agility (Solo)"),
                             ("rfd_skullpile_shoulderguards", "Strength (Solo)"),
                             ("rfd_ovenkeepers_legplates", "Intellect (Solo)")):
            self.assertEqual(self.decls[key].primary, primary, key)

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, trinkets, jewelry, the wand, the alters
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1],
                                 ("Two-hand", "Off-hand", "Ranged", "Trinket", "Finger", "Neck"), key)
        # exactly one socketed piece per boss, all new items (an alter keeps its stock shape)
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
        are Bind on Pickup on every new item, the Plaguerot Sprig's class mask (G7 A) and the Arachnid Gloves' random
        property and Nature resistance. No declaration sets a FlagsExtra or an AllowableRace (B28)."""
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
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})
        self.assertEqual({k: d.keep_spells for k, d in self.decls.items() if d.keep_spells}, {})  # nothing is kept

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix, no class restriction (the
        Plaguerot Sprig's mage-only mask included: G7 A), no item set (the tracker: no sets), no stock flag, and B28:
        FlagsExtra 0 and AllowableRace -1."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")  # no class restriction
                self.assertEqual(int(built.row["AllowableRace"]), -1, f"{key} {tier}")  # B28
                self.assertEqual(int(built.row["FlagsExtra"]), 0, f"{key} {tier}")  # B28
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertFalse(int(built.row["Flags"]) & 0x80000, f"{key} {tier}")  # the stock rows carried no flag
                self.assertAlmostEqual(float(built.breakdown["set_discount"]), 1.0, msg=f"{key} {tier}")

    def test_the_wand(self):
        """Plaguerot Sprig stays a wand (a ranged slot with no ammo) and keeps its Nature damage type on every tier."""
        for tier, built in self.built["rfd_plaguerot_sprig"].items():
            self.assertEqual(int(built.row["dmg_type1"]), 3, tier)  # Nature
            self.assertEqual(int(built.row["ammo_type"] or 0), 0, tier)
            self.assertEqual(int(built.row["delay"]), 1600, tier)
        self.assertNotIn("ammo_type", dict(self.decls["rfd_plaguerot_sprig"].columns))
        # no other item sets an ammo type
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row.get("ammo_type") or 0), 0, f"{key} {tier}")

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        self.assertEqual({k: d.extra_dps for k, d in self.decls.items() if d.extra_dps is not None}, {})
        self.assertEqual({k: d.free_dps for k, d in self.decls.items() if d.free_dps}, {})
        # the bucket-step check accepted every weapon-tier slot of the arm (the wand, the two-hand mace and the held
        # off-hand piece) on its live role cell
        for key in ("rfd_plaguerot_sprig", "rfd_the_chefs_tenderizer", "rfd_mordreshs_lifeless_skull"):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)
        # LS-Q1 (user 2026-12-12): the Sprig's Normal tier alone takes the stock DPS (+6.63% of the 33.70 baseline is
        # 35.93); every other tier and item keeps its cell's DPS
        tier_dps = {k: d.tier_extra_dps for k, d in self.decls.items() if d.tier_extra_dps}
        self.assertEqual(tier_dps, {"rfd_plaguerot_sprig": (("normal", 0.0663),)})
        normal = self.built["rfd_plaguerot_sprig"]["normal"]
        self.assertAlmostEqual(float(normal.breakdown["baseline_dps"]) * 1.0663, 35.93, delta=0.01)
        for tier in self.resolved["rfd_plaguerot_sprig"].tiers:
            self.assertEqual("tier DPS" in tier.budget_source, tier.tier == "normal", tier.tier)

    def test_role_cells_are_frozen(self):
        """Every weapon-tier role cell this list reads is in the cells lock already (no new line for INT to append) and
        no weapon fell back to the live physical cell."""
        self.assertEqual(self.cells.physical.fallbacks, {})
        self.assertEqual(self.cells.appended, {})

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock row's or the donor's, the Heroic
        tier reads more than the Normal one, none is zero, and the built DPS is pinned (against the stock Sprig's 35.9
        today: a wand more than 10% off its cell on any tier is a finding in the report)."""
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
                self.assertEqual(int(normal.row["delay"]), STOCK_DELAY[decl.base], key)
            else:
                self.assertEqual(int(normal.row["delay"]), int(self.rows[decl.like]["delay"]), key)
            self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
            self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        # against the stock wand (pre-write, the live row is the stock row)
        if not self.written:
            for entry, (low, high) in STOCK_DAMAGE.items():
                row = self.rows[entry]
                self.assertEqual(int(row["delay"]), STOCK_DELAY[entry], entry)
                self.assertAlmostEqual(float(row["dmg_min1"]), low, places=2, msg=entry)
                self.assertAlmostEqual(float(row["dmg_max1"]), high, places=2, msg=entry)
                self.assertEqual(int(row["dmg_type1"]), 3, entry)
        # armor, jewelry, trinkets and the held off-hand piece carry no weapon fields
        for key in set(self.built) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Spell Power, flat Strength on an Agility leather piece, the Agility line on a
        Strength plate piece, the crit rating on a neck) are not on any built row: each built row carries exactly the
        new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("rfd_swine_fists", {"Agi", "Dodge", "Vers"}),  # Strength goes
                            ("rfd_plaguerot_sprig", {"Spi", "Vers"}),  # the spell power line goes
                            ("rfd_silky_spider_cape", {"Spi", "Haste", "CDH"}),
                            ("rfd_arachnid_gloves", {"Agi", "Mastery", "CDH"}),  # no stat line today
                            ("rfd_glowing_eye_of_mordresh", {"Vers", "CDH"}),  # spell power and crit rating go
                            ("rfd_mordreshs_lifeless_skull", {"Int", "Crit", "CDH"}),  # spell power goes
                            ("rfd_deathmage_sash", {"Int", "Haste", "Vers"})):  # spell power goes
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        if "rfd_carapace_of_tutenkash" in self.built:  # once shape 111 exists: the Agility line goes
            for tier in TIERS:
                self.assertEqual(set(self.built["rfd_carapace_of_tutenkash"][tier].stats),
                                 {"Str", "Dodge", "Mastery", "Vers"}, tier)
        for tier in TIERS:
            self.assertNotIn("Str", self.built["rfd_swine_fists"][tier].stats, tier)
            self.assertNotIn("SP", self.built["rfd_plaguerot_sprig"][tier].stats, tier)
            self.assertNotIn("Crit", self.built["rfd_glowing_eye_of_mordresh"][tier].stats, tier)
            self.assertNotIn("SP", self.built["rfd_glowing_eye_of_mordresh"][tier].stats, tier)
            self.assertNotIn("SP", self.built["rfd_mordreshs_lifeless_skull"][tier].stats, tier)
            self.assertNotIn("SP", self.built["rfd_deathmage_sash"][tier].stats, tier)

    # --- the stock spell slots, the effect ------------------------------------------------------------------------

    def test_the_stock_spell_slots(self):
        """None of the eight stock rows has a spell slot (live item_template 2026-12-12, pre-write), so no declaration
        keeps, absorbs or replaces one: no tier of any alter carries a spell."""
        if not self.written:
            for entry in STOCK_ENTRIES:
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            self.assertIsNone(decl.spells, key)
            for tier, built in self.built.get(key, {}).items():
                self.assertEqual({int(built.row[f"spellid_{n}"]) for n in range(1, 6)}, {0}, f"{key} {tier}")
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 0, f"{key} {tier}")

    def test_the_new_effect(self):
        """Cinder of the Quenched Idol declares `spells=` naming a `scale="budget"` Equip spell of
        razorfen_downs_effects.py in the list slice 218860-218889, the item spell of its family (never a helper), every
        tier's row carrying exactly that one spell on slot 1 (the per-tier copies are made at the write run); nobody
        else of this list declares one."""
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
            self.assertEqual(spell.cooldown, -1, key)  # an Equip aura has none
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in razorfen_downs_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        for key, tiers in self.built.items():  # no other tier row of the list has a spell slot
            if key in EFFECT_KEYS:
                continue
            for tier, built in tiers.items():
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        # the spell is no other declaration's (the west arm's and the hard mode list's included)
        taken = {s.spell_id for d in self.others if d.spells for s in d.spells}
        self.assertFalse(taken & set(EFFECT_SPELLS.values()))

    def test_the_effect_discount_and_limit_category(self):
        """The effect item pays 0.7 of its budget on every tier and wants a shared unique-equipped limit category (the
        write run mints it, G18 A): nobody else of this list does."""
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

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it); every item carries
        Stamina. Carapace of Tuten'kash joins once shape 111 exists."""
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
        stock item of the doc's type, never another declaration's donor or stock entry (the west arm's and the hard
        mode list's included: the registry holds every file), one of this dungeon's 18 stock entries (rule d), one of
        the two BWL ids on the T2 donor checklist, a crafted set look donor (`lib/crafting_sets_data.py`) nor a donor an
        unbuilt design names (rule b; the docs, when present); the visuals are unverified offline. Stats only: the
        donor's Equip spell is not copied (a new item copies the look columns, not spells). Rule c (a stock boss drop of
        Maraudon or Sunken Temple) is a live read, in the report."""
        self.assertEqual(len(DONORS), 8)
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
        self.assertEqual(len(set(DONORS.values())), 8)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & ALL_STOCK_18)  # rule d: none of the dungeon's 18 stock entries
        self.assertFalse(set(DONORS.values()) & BWL_DONORS)  # rule b: the T2 donor checklist's two ids
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
        # rule b: no donor is an entry an unbuilt design keeps or uses (pinned by name when the docs are checked out)
        docs = [DOC_DUNGEONS / name for name in UNBUILT_DESIGN_DOCS]
        if all(path.is_file() for path in docs):
            text = " ".join(path.read_text(encoding="utf-8") for path in docs).lower()
            for key, donor in DONORS.items():
                self.assertNotIn(self.rows[donor]["name"].lower(), text, f"{key}: donor {donor}")


if __name__ == "__main__":
    unittest.main()
