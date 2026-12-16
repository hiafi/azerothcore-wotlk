"""
The Maraudon list A items (gear stage MARG-LIST-A: Noxxion, Razorlash, Lord Vyletongue and Meshlok the Harvester, the
rare): source/items/maraudon_list_a.py.

Checks:
  - the list: 16 items on the dungeon ladder, keys `mara_` (the hard mode items are `mara_hm_`, the quest rewards
    `maraq_`; this test selects its own keys, never a prefix, because lists B and C share it), one declaration per stock
    entry (13 `base=` items, 3 new), the bosses' counts (Noxxion 4, Razorlash 5, Vyletongue 4, Meshlok 3), declared boss
    by boss in route order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/maraudon-rework.md ## Loot
    names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    MARAUDON_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the hub's table and the loot copy
    docs/dungeons/dungeon-loot-vanilla.md "### Maraudon" are parsed: the two docs agree row for row (44 rows) and this
    file's table equals the rows of its four bosses (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5; a stock item keeps its stock level and required level (pinned from a live read, 2026-12-16, before
    the write run); Normal is Rare, Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists (no new shape is needed);
  - jewelry and the generic trinket carry secondaries only, the socket picks (G14 A), new items Bind on Pickup with a
    look, the weapons' speed, the declared multipliers (none) and the G4 Normal DPS lifts;
  - the alter columns on every tier: no random property, no resistance (Heart of Noxxion's and Brusslehide Leggings'
    Nature resistance goes), AllowableClass -1, FlagsExtra 0 and AllowableRace -1 (B28: no faction or class bit),
    Flags as stock (G19: Satyr's Lash keeps its unique-equipped bit 524288);
  - the effects: Satyr's Lash names a `scale="budget"` spell of maraudon_effects.py, Heart of Noxxion keeps its stock
    Use (G13 A, `keep_spells`); both pay the 0.7 discount and want a limit category; no other item has a spell; the
    rebuilt Shadow Bolt replaces the stock slot (18205, which stays untouched) and the two Equips (14089, 18378) fold
    into the budget;
  - the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration and in the quest reward lock, not
    one of this stage's 34 stock entries (nor the stock twin 17733), not a crafted-set look, and (when the docs are
    present) not named in the Sunken Temple, Molten Core or T1 raid designs.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding) are pinned only while no lock line holds one of this list's keys; names exclude this list's own
minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_maraudon_list_a_items.py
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
DUNGEONS_DIR = DOCS_DIR / "dungeons"
R = Socket.RED

NOXXION, RAZORLASH, VYLETONGUE, MESHLOK = "Noxxion", "Razorlash", "Vyletongue", "Meshlok"
BOSS_COUNT = {NOXXION: 4, RAZORLASH: 5, VYLETONGUE: 4, MESHLOK: 3}
BOSS_ORDER = [NOXXION, RAZORLASH, VYLETONGUE, MESHLOK]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-16), required level the item level - 5. Meshlok (the rare) has no new item. A change is one line in
# source/items/maraudon_list_a.py and one here.
BOSS_LEVEL = {NOXXION: 51, RAZORLASH: 51, VYLETONGUE: 50}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "mara_noxious_shooter": (NOXXION, 17745, "Int Haste Vers"),
    "mara_heart_of_noxxion": (NOXXION, 17744, "Haste Vers"),
    "mara_noxxions_shackles": (NOXXION, 17746, "Str Crit Vers"),
    "mara_reabsorbed_grips": (NOXXION, None, "Spi Haste CDH"),
    "mara_vinerot_sandals": (RAZORLASH, 17748, "Spi Haste Mastery"),
    "mara_phytoskin_spaulders": (RAZORLASH, 17749, "Agi Crit Mastery"),
    "mara_chloromesh_girdle": (RAZORLASH, 17750, "Int Crit CDH"),
    "mara_brusslehide_leggings": (RAZORLASH, 17751, "Int Haste Vers"),
    "mara_reaping_hook": (RAZORLASH, None, "Agi Crit"),
    "mara_satyrs_lash": (VYLETONGUE, 17752, "Agi Mastery"),
    "mara_infernal_trickster_leggings": (VYLETONGUE, 17754, "Agi Haste Vers"),
    "mara_satyrmane_sash": (VYLETONGUE, 17755, "Spi Vers CDH"),
    "mara_smokeglass_band": (VYLETONGUE, None, "Haste CDH"),
    "mara_bloomsprout_headpiece": (MESHLOK, 17767, "Agi Crit Mastery"),
    "mara_fungus_shroud_armor": (MESHLOK, 17742, "Agi Haste Vers"),
    "mara_natures_embrace": (MESHLOK, 17741, "Spi Crit Vers"),
}
NAMES = {
    "mara_noxious_shooter": "Noxious Shooter",
    "mara_heart_of_noxxion": "Heart of Noxxion",
    "mara_noxxions_shackles": "Noxxion's Shackles",
    "mara_reabsorbed_grips": "Reabsorbed Grips",
    "mara_vinerot_sandals": "Vinerot Sandals",
    "mara_phytoskin_spaulders": "Phytoskin Spaulders",
    "mara_chloromesh_girdle": "Chloromesh Girdle",
    "mara_brusslehide_leggings": "Brusslehide Leggings",
    "mara_reaping_hook": "Reaping Hook",
    "mara_satyrs_lash": "Satyr's Lash",
    "mara_infernal_trickster_leggings": "Infernal Trickster Leggings",
    "mara_satyrmane_sash": "Satyrmane Sash",
    "mara_smokeglass_band": "Smokeglass Band",
    "mara_bloomsprout_headpiece": "Bloomsprout Headpiece",
    "mara_fungus_shroud_armor": "Fungus Shroud Armor",
    "mara_natures_embrace": "Nature's Embrace",
}
# The doc's (Type, Slot) cells per item (the doc's spelling).
TYPES = {
    "mara_noxious_shooter": ("Wand", "Ranged"),
    "mara_heart_of_noxxion": ("Trinket", "Trinket"),
    "mara_noxxions_shackles": ("Plate", "Wrist"),
    "mara_reabsorbed_grips": ("Leather", "Hands"),
    "mara_vinerot_sandals": ("Cloth", "Feet"),
    "mara_phytoskin_spaulders": ("Leather", "Shoulder"),
    "mara_chloromesh_girdle": ("Cloth", "Waist"),
    "mara_brusslehide_leggings": ("Leather", "Legs"),
    "mara_reaping_hook": ("Polearm", "Two-hand"),
    "mara_satyrs_lash": ("Dagger", "One-hand"),
    "mara_infernal_trickster_leggings": ("Mail", "Legs"),
    "mara_satyrmane_sash": ("Cloth", "Waist"),
    "mara_smokeglass_band": ("Ring", "Finger"),
    "mara_bloomsprout_headpiece": ("Mail", "Head"),
    "mara_fungus_shroud_armor": ("Leather", "Chest"),
    "mara_natures_embrace": ("Cloth", "Chest"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Wand", "Ranged"): {(2, 19, 26)},
    ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Plate", "Wrist"): {(4, 4, 9)},
    ("Leather", "Hands"): {(4, 2, 10)},
    ("Cloth", "Feet"): {(4, 1, 8)},
    ("Leather", "Shoulder"): {(4, 2, 3)},
    ("Cloth", "Waist"): {(4, 1, 6)},
    ("Leather", "Legs"): {(4, 2, 7)},
    ("Polearm", "Two-hand"): {(2, 6, 17)},
    ("Dagger", "One-hand"): {(2, 15, 13)},
    ("Mail", "Legs"): {(4, 3, 7)},
    ("Ring", "Finger"): {(4, 0, 11)},
    ("Mail", "Head"): {(4, 3, 1)},
    ("Leather", "Chest"): {(4, 2, 5), (4, 2, 20)},
    ("Cloth", "Chest"): {(4, 1, 5), (4, 1, 20)},
}
# The doc's Boss column spelling -> this file's boss keys (the hub and the tracker agree).
DOC_BOSS = {"Noxxion": NOXXION, "Razorlash": RAZORLASH, "Lord Vyletongue": VYLETONGUE,
            "Meshlok the Harvester (rare)": MESHLOK}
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

# The 13 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# This stage's 34 stock entries (the three lists' 33 alters and the hard mode Blade 17780) and the stock twin of Fist of
# Stone 17733: never a look donor (HANDOFF 3.4 (d)). Lists B and C own the other 21 alters.
STAGE_STOCK = STOCK_ENTRIES | {
    17738, 17739, 17740, 17730, 17728, 17732, 17734, 17736, 17737, 17943,     # list B
    17717, 17718, 17719, 17707, 17710, 17711, 17713, 17714, 17715, 17766,     # list C
    17780, 17733,                                                              # the hard mode Blade, the stock twin
}
# The live stock rows, read 2026-12-16 (HANDOFF 1.3): (item level, required level, quality). All Rare.
STOCK_ROWS = {17745: (51, 46, 3), 17744: (51, 46, 3), 17746: (51, 46, 3), 17748: (51, 46, 3), 17749: (51, 46, 3),
              17750: (51, 46, 3), 17751: (51, 46, 3), 17752: (50, 44, 3), 17754: (50, 44, 3), 17755: (50, 44, 3),
              17767: (51, 46, 3), 17742: (51, 46, 3), 17741: (51, 46, 3)}
# bonding (live 2026-12-16): Bind on Pickup (1) on all thirteen.
STOCK_BONDING = {entry: 1 for entry in STOCK_ROWS}
# no stock row is in a set, none has a FlagsExtra bit or a race or class restriction (B28); only Satyr's Lash carries a
# Flags bit (524288, unique-equipped, G19 A keeps it)
STOCK_ITEMSET = {entry: 0 for entry in STOCK_ROWS}
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS} | {17752: 524288}
# The live stock rows' stat lines (stat type, value) before the alters, the dead lines the shapes replace; a line of
# value 0 (Noxious Shooter's crit line) is not listed (the pin skips zero lines).
STOCK_STATS = {
    17745: ((7, 8),),                                       # Stamina 8 (and a crit rating line of value 0)
    17744: (),                                              # no stats
    17746: ((4, 16), (7, 8)),                               # Strength 16, Stamina 8
    17748: ((5, 7), (6, 7), (45, 8), (7, 10)),              # Intellect 7, Spirit 7, Spell Power 8, Stamina 10
    17749: ((3, 13), (4, 8), (7, 10)),                      # Agility 13, Strength 8, Stamina 10
    17750: ((45, 25), (7, 10)),                             # Spell Power 25, Stamina 10
    17751: ((5, 28), (7, 14)),                              # Intellect 28, Stamina 14
    17752: (),                                              # no stats
    17754: ((3, 14), (5, 6), (31, 6), (7, 14)),             # Agility 14, Intellect 6, Hit 6, Stamina 14
    17755: ((5, 12), (45, 9), (7, 10)),                     # Intellect 12, Spell Power 9, Stamina 10
    17767: ((3, 28), (7, 14)),                              # Agility 28, Stamina 14
    17742: ((3, 28), (7, 14)),                              # Agility 28, Stamina 14
    17741: ((45, 33), (7, 14)),                             # Spell Power 33, Stamina 14
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident)
STOCK_ARMOR = {17745: 0, 17744: 0, 17746: 235, 17748: 50, 17749: 111, 17750: 41, 17751: 129, 17752: 0, 17754: 263,
               17755: 40, 17767: 249, 17742: 148, 17741: 73}
# Stock resistances: Heart of Noxxion's and Brusslehide Leggings' Nature resistance (the alters clear them).
STOCK_RESISTANCES = {17744: {"nature_res": 10}, 17751: {"nature_res": 15}}
# The stock weapons (delay ms, min, max) and their DPS: the report's comparison (Noxious Shooter 46.31, Satyr's Lash
# 33.24).
STOCK_WEAPONS = {17745: (1600, 51.8672, 96.3248), 17752: (1700, 39.0, 74.0)}
STOCK_DPS = {"mara_noxious_shooter": 46.31, "mara_satyrs_lash": 33.24}
# The stock spell slots (live 2026-12-16): entry -> (slot, spell id, trigger, procs a minute). Satyr's Lash's Shadow
# Bolt is dropped by the alter (the rebuilt spell takes the slot), Heart of Noxxion's Use is kept, the two Equips
# (Bloomsprout Headpiece 14089, Nature's Embrace 18378 in slot 2) fold into the budget; Brusslehide Leggings and
# Infernal Trickster Leggings carry an empty slot (trigger 1, no spell) and nothing else.
STOCK_PROC_SLOTS = {17752: (1, 18205, 2, 2.0)}
STOCK_KEPT_SLOTS = {17744: (1, 21954, 0, 0.0)}
STOCK_EQUIP_SLOTS = {17767: (1, 14089, 1, 0.0), 17741: (2, 18378, 1, 0.0)}
STOCK_EMPTY_SLOTS = {17751, 17754}
ABSORBED_KEYS = {"mara_bloomsprout_headpiece", "mara_natures_embrace"}
# Heart of Noxxion's stock Use cooldown (5 min item cooldown, no category), kept on every tier.
HEART_COOLDOWN = 300000

# One socketed standalone armor piece or one-hand weapon per boss with an armor add (the doc names none: designer
# question). The first socket is red, blue on tank gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871
# Dodge), by the first secondary. Razorlash (a polearm add), Vyletongue (a ring add) and Meshlok (no add) have none.
SOCKETS = {"mara_reabsorbed_grips": (R,)}  # Noxxion, Leather Spirit hands, Haste first (takes Haste)
BONUS = {"mara_reabsorbed_grips": 3267}
# The stock +4 enchant by the first secondary (Mastery, Haste, CDH take Haste; Versatility and Proc take Crit).
BONUS_BY_FIRST = {"Crit": 2874, "Haste": 3267, "Mastery": 3267, "CDH": 3267, "Vers": 2874, "Proc": 2874,
                  "Dodge": 2871, "Parry": 2871}
# Two-handers, trinkets, jewelry, wands and the alters never carry a socket.
NEVER_SOCKETS = {"mara_heart_of_noxxion", "mara_noxious_shooter", "mara_reaping_hook", "mara_smokeglass_band"}
# The primary-less items carry secondaries only: the generic trinket and the ring.
NO_PRIMARY = {"mara_heart_of_noxxion", "mara_smokeglass_band"}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {"mara_reabsorbed_grips": 12547, "mara_reaping_hook": 13059, "mara_smokeglass_band": 4988}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: the Nature resistance
# of Heart of Noxxion and Brusslehide Leggings goes.
CLEARED: dict[str, dict] = {"mara_heart_of_noxxion": {"nature_res": 0}, "mara_brusslehide_leggings": {"nature_res": 0}}
# No declared multiplier: the bucket-step check passed all three weapons on their live role cells.
DECLARED_MULTS: dict[str, float] = {}
WEAPONS = {"mara_noxious_shooter", "mara_satyrs_lash", "mara_reaping_hook"}
# G4 A: a Normal weapon tier more than 10% under its stock DPS is lifted to stock with `tier_extra_dps`, never above
# the item's own Heroic DPS. key -> the declared fractions (filled from the materialized numbers; see BUILT_DPS).
TIER_EXTRA_DPS: dict[str, dict] = {"mara_noxious_shooter": {"normal": 0.14}}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system, plus the G4 lifts).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "mara_noxious_shooter": (45.68, 45.71),   # the Normal lift capped at the Heroic tier (stock 46.31)
    "mara_satyrs_lash": (33.40, 47.95),       # stock 33.24; the one-hand cell times 0.7 effect, equal to RFD's 47.95
    "mara_reaping_hook": (42.28, 61.11),      # the two-hand cell, equal to RFD's 61.11
}

# Effect items. key -> the item spell's trigger (maraudon_effects.py: the item spell of the family, never a payout or a
# helper spell). The list effects' slice of the `maraudon_items` reservation is 218940-218969.
EFFECT_KEYS: dict[str, SpellTrigger] = {"mara_satyrs_lash": SpellTrigger.ON_EQUIP}
EFFECT_SPELLS: dict[str, int] = {"mara_satyrs_lash": 218947}
EFFECT_SPELL_SLICE = range(218940, 218970)
# The two effect items: Satyr's Lash (the rebuilt Shadow Bolt) and Heart of Noxxion (the kept stock Use).
EFFECT_ITEMS = {"mara_satyrs_lash", "mara_heart_of_noxxion"}
# The weapon's budget multiplier per tier: the role cell times the 0.7 effect discount.
EFFECT_WEAPON_MULTS: dict[str, dict[str, float]] = {
    # the one-hander's role cell (0.718 on Normal, 0.445 from Heroic up) times 0.7
    "mara_satyrs_lash": {"normal": 0.5026, "heroic": 0.3115, "empowered_1": 0.3115, "empowered_2": 0.3115,
                         "empowered_3": 0.3115},
}

# The crafted-set look donors and the two BWL ids on the T2 donor checklist (never donors).
BWL_DONORS = {19339, 19342}
# The unbuilt designs whose entries a look donor must not take (HANDOFF 3.4 (b)).
UNBUILT_DESIGN_DOCS = ("sunken-temple-rework.md", "molten-core-rework.md", "molten-core-lucifron-rework.md",
                       "molten-core-magmadar-rework.md", "raid-loot-t1.md", "raid-sets-t1.md")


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


class MaraudonListAItemsTest(unittest.TestCase):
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
        self.assertEqual(len(bases), 13)
        self.assertEqual(len(self.decls) - len(bases), 3)  # three new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("mara_") and not key.startswith(("mara_hm_", "maraq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # Meshlok (the rare) has no add: three alters only
        self.assertEqual([k for k, (b, s, _) in LIST.items() if b == MESHLOK and s is None], [])
        # declared boss by boss in route order (Noxxion, Razorlash, Vyletongue, Meshlok), in this file's table order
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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree row for row (all 44 rows), and this
        file's names, boss, call, type, slot and stats equal the rows of its four bosses. The docs/ checkout is a nested
        private repo and may be absent (CI): a skip. MARAUDON_GEAR_DOCS_DIR names the docs root."""
        main = DUNGEONS_DIR / "maraudon-rework.md"
        copy = DUNGEONS_DIR / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/maraudon-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Type | Slot | Stats | Item | Call | Boss (the new items are bold)
        hub = [(c[5], c[3].strip("*"), c[4], c[0], c[1], _short(c[2]))
               for c in _table(main, r"^### Loot list", r"^- \*\*Per boss", 6)]
        # the tracker: Boss | Item | Call | Type | Slot | Stats
        tracker = [(c[0], c[1].strip("*"), c[2], c[3], c[4], _short(c[5]))
                   for c in _table(copy, r"^### Maraudon\s*$", r"^\*\*Hard mode", 6)]
        self.assertEqual(len(hub), 44)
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
        no declaration overrides one. No alter changes its slot (the wand stays ranged 26, the dagger one-hand 13, the
        robes 20)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        for key, inv in (("mara_noxious_shooter", 26), ("mara_satyrs_lash", 13), ("mara_reaping_hook", 17),
                         ("mara_natures_embrace", 20)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        if not self.written:
            for entry, inv in ((17745, 26), (17752, 13), (17741, 20)):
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
        set and no limit category, and only Heart of Noxxion and Brusslehide Leggings carry a resistance (pinned before
        the write run only)."""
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
            self.assertEqual(int(row["block"]), 0, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), STOCK_RESISTANCES.get(decl.base, {}).get(column, 0),
                                 f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list: Noxxion 51, Razorlash 51 and Vyletongue 50;
        required level the item level - 5 (46, 46, 45). Meshlok (the rare) has no add."""
        for boss in (NOXXION, RAZORLASH, VYLETONGUE):
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertNotIn(MESHLOK, BOSS_LEVEL)
        levels = {NOXXION: (51, 46), RAZORLASH: (51, 46), VYLETONGUE: (50, 45)}
        for boss, (level, required) in levels.items():
            self.assertEqual(_boss_levels(boss), (level, required), boss)
        # Vyletongue's stock rows need only 44: his add still takes 50 / 45, as Amnennar's did at Razorfen Downs
        self.assertEqual({e: STOCK_ROWS[e][1] for e in (17752, 17754, 17755)}, {17752: 44, 17754: 44, 17755: 44})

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
        """Every shape the list names exists in the catalog under the id the live catalog gives it."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, by_name, f"{key}: {name}")
        for name, shape_id in (("Haste/Versatility", 35), ("Crit/Versatility", 32), ("Haste/CDH", 38),
                               ("Haste/Mastery", 33), ("Crit/Mastery", 30), ("Crit/CDH", 37),
                               ("CDH/Versatility", 74), ("Crit (Solo)", 25), ("Mastery (Solo)", 27)):
            self.assertEqual(by_name[name]["shape_id"], shape_id, name)
        # no three-secondary shape on this list (the doc names at most two)
        self.assertEqual({k for k, d in self.decls.items() if d.secondary.count("/") == 2}, set())

    def test_secondary_counts(self):
        """The list's secondary split: three items with one secondary (Reaping Hook, Satyr's Lash and none else: the
        doc's Crit and Mastery lines) and thirteen with two."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[1]), ["mara_reaping_hook", "mara_satyrs_lash"])
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 2, 2: 14})

    def test_primary_less_items(self):
        """Only Heart of Noxxion (a generic trinket) and Smokeglass Band (a ring) have no primary: secondaries only,
        share 0, and no tank stat on either (jewelry and generic trinkets never carry Dodge, Parry, Block or MP5)."""
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)

    def test_no_tank_stat(self):
        """Dodge, Parry and Block go on tank gear: this list has none (Landslide, Rotgrip and Theradras carry the
        tank pieces)."""
        for key, decl in self.decls.items():
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block", key)

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, trinkets, jewelry, the wand
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.base is not None:
                self.assertIsNone(decl.sockets, key)  # the alters keep their stock shape
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1], ("Two-hand", "Off-hand", "Trinket", "Finger", "Ranged"), key)
        # damage and healing gear takes a red socket
        self.assertEqual(SOCKETS["mara_reabsorbed_grips"], (R,))
        # exactly one socketed piece for Noxxion; Razorlash (a polearm add), Vyletongue (a ring add) and Meshlok (no
        # add) have none
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
        self.assertEqual(per_boss, {NOXXION: 1})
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
        is Bind on Pickup on every new item and the Nature resistance clears (Heart of Noxxion, Brusslehide Leggings).
        The shape replaces the dead lines (no `extra_stamina`)."""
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
            self.assertNotIn("RandomProperty", columns, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})
        # Flags as stock on every built tier (G19 A): only Satyr's Lash carries the unique-equipped bit 524288; no set
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertEqual(bool(int(built.row["Flags"]) & 0x80000), key == "mara_satyrs_lash", f"{key} {tier}")

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance (Heart of Noxxion's and Brusslehide Leggings' Nature
        resistance goes), no random property or suffix, no class restriction, and no race restriction or FlagsExtra bit
        (B28: a faction or class bit would lock the item to one side)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableRace"]), -1, f"{key} {tier}")
                self.assertEqual(int(built.row.get("FlagsExtra") or 0), 0, f"{key} {tier}")

    def test_the_wand_keeps_its_nature_damage(self):
        """Noxious Shooter keeps its Nature damage type and its speed on every tier (the alter changes the numbers
        only)."""
        stock = self.rows[17745]
        for tier, built in self.built["mara_noxious_shooter"].items():
            self.assertEqual(int(built.row["dmg_type1"]), 3, tier)
            self.assertEqual(int(built.row["delay"]), 1600, tier)
            self.assertEqual(int(built.row["class"]), 2, tier)
            self.assertEqual(int(built.row["subclass"]), 19, tier)
        if not self.written:
            self.assertEqual(int(stock["dmg_type1"]), 3)

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the bucket-step check accepted every weapon on its live role cell
        for key in WEAPONS - set(DECLARED_MULTS):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)
        # G4 A: the Normal DPS lifts are the only DPS declarations, on the Normal tier alone
        lifts = {k: dict(d.tier_extra_dps) for k, d in self.decls.items() if d.tier_extra_dps}
        self.assertEqual(lifts, TIER_EXTRA_DPS)
        for key, fractions in lifts.items():
            self.assertEqual(set(fractions), {"normal"}, key)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_effect_items(self):
        """Two items carry an effect: Satyr's Lash (the rebuilt Shadow Bolt, `spells=`) and Heart of Noxxion (its stock
        Use kept, `keep_spells`); nobody else declares a spell or keeps one. Satyr's Lash names a `scale="budget"` spell
        of maraudon_effects.py, in the list effects' slice 218940-218969, the item spell of its family (never a payout
        or a helper), every tier's row carrying exactly that one spell on slot 1 (the per-tier copies are made at the
        write run)."""
        self.assertEqual({k for k, d in self.decls.items() if d.spells is not None}, set(EFFECT_KEYS))
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, {"mara_heart_of_noxxion"})
        self.assertIsNone(self.decls["mara_heart_of_noxxion"].spells)
        self.assertEqual(set(EFFECT_KEYS) | {"mara_heart_of_noxxion"}, EFFECT_ITEMS)
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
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

    def test_the_rebuilt_proc_replaces_the_stock_slot(self):
        """Satyr's Lash (Shadow Bolt 18205, 2 procs a minute) loses its stock Chance on hit slot and takes the rebuilt
        spell in its place on every tier; the stock spell is never edited (the live row is pinned before the write run,
        and 18205 is no spell this repo declares: it is also on item 3194)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        key = "mara_satyrs_lash"
        slot, stock, trigger, ppm = STOCK_PROC_SLOTS[17752]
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
            row = self.rows[17752]
            self.assertEqual((int(row[f"spellid_{slot}"]), int(row[f"spelltrigger_{slot}"]),
                              float(row[f"spellppmRate_{slot}"])), (stock, trigger, ppm))
            self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)))

    def test_heart_of_noxxion_keeps_its_use(self):
        """G13 A: the stock Use 21954 (Dispel Poison, 5 min item cooldown) stays on every tier as the one stock spell,
        slot 1, trigger Use, no per-tier copy and no scaling; the stock spell is never edited (this repo declares no
        spell 21954); the kept effect pays the 0.7 discount and takes a limit category."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        self.assertNotIn(21954, spell_ids)
        for tier, built in self.built["mara_heart_of_noxxion"].items():
            row = built.row
            self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"])), (21954, int(SpellTrigger.USE)), tier)
            self.assertEqual(int(row["spellcooldown_1"]), HEART_COOLDOWN, tier)
            self.assertEqual(int(row["spellcategory_1"]), 0, tier)
            self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), tier)
            self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 0, tier)
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.7, tier)
        if not self.written:
            slot, spell, trigger, ppm = STOCK_KEPT_SLOTS[17744]
            row = self.rows[17744]
            self.assertEqual((int(row[f"spellid_{slot}"]), int(row[f"spelltrigger_{slot}"]),
                              float(row[f"spellppmRate_{slot}"])), (spell, trigger, ppm))
            self.assertEqual(int(row["spellcooldown_1"]), HEART_COOLDOWN)

    def test_the_equips_fold_into_the_budget(self):
        """Bloomsprout Headpiece (Equip 14089, +36 attack power) and Nature's Embrace (Equip 18378 in slot 2, mana per 5
        sec) carry a stock Equip stat spell: it folds into the budget (`absorbed_spell_slots`, the default; the doc's
        "AP Equip absorbed", "MP5 absorbed"), so every minted tier has the slot cleared (the stock entry, the Normal
        tier, keeps it in the database and the server clears it at boot), no declaration keeps or owns it, and the stock
        spells (shared with many other items) stay untouched. Brusslehide Leggings and Infernal Trickster Leggings carry
        an empty slot (trigger 1, no spell) only."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        for key, entry in (("mara_bloomsprout_headpiece", 17767), ("mara_natures_embrace", 17741)):
            slot, stock, _, _ = STOCK_EQUIP_SLOTS[entry]
            self.assertNotIn(stock, spell_ids, key)
            self.assertIsNone(self.decls[key].spells, key)
            self.assertFalse(self.decls[key].keep_spells, key)
            for tier, built in self.built[key].items():
                if tier == "normal":
                    # the stock entry is the Normal tier: it keeps its Equip in the database (the server clears the
                    # absorbed slot at boot, `item_emit`), so the row reads the stock slot
                    self.assertTrue(all(int(built.row[f"spellid_{n}"]) in (0, stock) for n in range(1, 6)),
                                    f"{key} {tier}")
                else:
                    for n in range(1, 6):  # a minted tier has the absorbed slot cleared
                        self.assertEqual(int(built.row[f"spellid_{n}"]), 0, f"{key} {tier}")
                # `absorbed_spell_slots` is the bit mask of the stock slots absorbed (slot 1 = 1, slot 2 = 2)
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 1 << (slot - 1),
                                 f"{key} {tier}")
        if not self.written:
            for entry, (slot, spell, trigger, ppm) in STOCK_EQUIP_SLOTS.items():
                row = self.rows[entry]
                self.assertEqual((int(row[f"spellid_{slot}"]), int(row[f"spelltrigger_{slot}"]),
                                  float(row[f"spellppmRate_{slot}"])), (spell, trigger, ppm), entry)
                self.assertEqual(sum(1 for n in range(1, 6) if int(row[f"spellid_{n}"])), 1, entry)
            for entry in STOCK_EMPTY_SLOTS:  # an empty slot: trigger 1, no spell
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)
            for entry in STOCK_ENTRIES - set(STOCK_PROC_SLOTS) - set(STOCK_KEPT_SLOTS) - set(STOCK_EQUIP_SLOTS):
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)
        # no other tier row of the list has a spell slot (nothing else is kept or declared)
        for key, tiers in self.built.items():
            if key in EFFECT_ITEMS or key in ABSORBED_KEYS:
                continue
            for tier, built in tiers.items():
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")

    def test_the_effect_discount_and_limit_category(self):
        """The two effect items pay 0.7 of their budget on every tier (Satyr's Lash its role cell times 0.7) and want a
        shared unique-equipped limit category (the write run mints it): nobody else does (G18 A: no wearer dual-wields
        two Satyr's Lashes of any tiers). Heart of Noxxion's kept Use takes a category too (14 categories for the
        three lists and the hard mode list, not 13)."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, EFFECT_ITEMS)
        for key in EFFECT_ITEMS:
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
        tier reads more than the Normal one, none is zero, the two alters' stock DPS is pinned (before the write run)
        and the built DPS is pinned. G4 A: a Normal tier never reads more than 10% under its stock DPS unless the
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
            if key in STOCK_DPS:  # G4 A: the Normal tier is at most 10% under stock, or capped by the Heroic tier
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
        """The alters' dead stat lines (Strength on an Agility piece, Intellect or spell power on a Spirit piece, Hit,
        spell power on a no-primary waist) are not on any built row: each built row carries exactly the new shapes'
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
            self.assertNotIn("Str", self.built["mara_phytoskin_spaulders"][tier].stats, tier)  # Strength goes
            for key in ("mara_vinerot_sandals", "mara_satyrmane_sash", "mara_infernal_trickster_leggings"):
                self.assertNotIn("Int", self.built[key][tier].stats, f"{key} {tier}")  # Intellect goes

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
            for stat, value in tiers["normal"].stats.items():
                self.assertGreaterEqual(tiers["heroic"].stats[stat], value, f"{key} {stat}")
            for lower, upper in zip(TIERS[1:], TIERS[2:]):
                for stat, value in tiers[lower].stats.items():
                    self.assertGreaterEqual(tiers[upper].stats[stat], value, f"{key} {upper} {stat}")

    # --- look donors ----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay): a
        stock item of the doc's type, never another declaration's donor or stock entry (lists B and C and the hard mode
        list included: the registry holds every file), a quest reward lock entry, one of this stage's 34 stock entries
        or the stock twin 17733 (rule d), one of the two BWL ids on the T2 donor checklist, a crafted set look donor
        (`lib/crafting_sets_data.py`) nor a donor an unbuilt design names (rule b; the docs, when present). Rule c (a
        stock boss drop of Sunken Temple or Molten Core) is a live read, in the report. The visuals are unverified
        offline. Stats only: the donor's Equip spell is not copied (a new item copies the look columns, not spells)."""
        self.assertEqual(len(DONORS), 3)
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)
            for tier, tier_built in self.built[key].items():
                self.assertFalse(any(int(tier_built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        self.assertEqual(len(set(DONORS.values())), 3)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & _quest_reward_entries(), "a donor a quest reward alter owns")
        self.assertFalse(set(DONORS.values()) & STAGE_STOCK)  # rule d
        self.assertFalse(set(DONORS.values()) & BWL_DONORS)  # rule b: the T2 donor checklist's two ids
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
        # rule b: no donor is an entry an unbuilt design keeps or uses (pinned by name when the docs are checked out)
        docs = [DUNGEONS_DIR / name for name in UNBUILT_DESIGN_DOCS]
        if all(path.is_file() for path in docs):
            text = "\n".join(path.read_text(encoding="utf-8") for path in docs).lower()
            for key, donor in DONORS.items():
                self.assertNotIn(self.rows[donor]["name"].lower(), text, f"{key}: donor {donor}")


if __name__ == "__main__":
    unittest.main()
