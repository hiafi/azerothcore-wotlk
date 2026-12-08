"""
The Dire Maul North list items, second half (LIST-N2): source/items/dire_maul_north_2.py.

Checks:
  - the list: 31 items on the dungeon ladder, keys `dmaul_` (the hard mode items are `dmaul_hm_`, another file), one
    declaration per stock entry (30 `base=` items, 1 new), the bosses' counts (Guard Slip'kik 8, Captain Kromcrush 8,
    King Gordok 15), declared boss by boss;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/dire-maul-rework.md ##
    Loot "The list, by type and slot" names for it (Stamina is everywhere, so it is left out); when the nested docs
    repo is present (set DIRE_MAUL_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) that table and the
    loot copy docs/dungeons/dungeon-loot-vanilla.md "### Dire Maul" are parsed and compared with this file's tables
    (names, boss, call, type, slot, stats): the two docs agree on every row of the three bosses;
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one;
  - the levels: a stock item keeps its stock level, required level and binding (pinned from a live read, 2026-12-07);
    the six Uncommon stock rows are Rare on Normal, Treant's Bane stays Epic, the new item takes the King's highest
    stock level (QUESTIONS G1 A: 63 / 58); Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists (the two new Even trios, shapes 106 and 107, are in the pending itemization file);
  - jewelry carries secondaries only; the set ring (ItemSet 1017 on every tier, unique across tiers, the 0.9 set
    discount); the socket picks (two-handers, jewelry, relics and the wand never; Normal tiers never);
  - no effect: no declaration names a spell, every stock spell slot is absorbed and no built row carries a spell;
  - the weapons: the speed of each weapon is the stock's and its DPS reads more on Heroic;
  - the materialized rows: every doc stat has a point on every tier, the stock dead lines are gone, the Heroic tier
    reads more.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_north_2_items.py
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
from lib.dsl.items import NULL_PRIMARY_SHAPE, Quality, Socket  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

DOCS_DIR = Path(os.environ.get("DIRE_MAUL_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
R = Socket.RED

SLIPKIK, KROMCRUSH, GORDOK = "Slipkik", "Kromcrush", "Gordok"
BOSS_COUNT = {SLIPKIK: 8, KROMCRUSH: 8, GORDOK: 15}
# The Normal item level of a new item per boss (QUESTIONS G1 A, ruled by the user 2026-12-07): the
# boss's highest stock item level (live item_template 2026-12-07), required level the item level - 5. Only King Gordok
# gets a new item. G1 B would make it 61 / 56 (Cho'Rush's items), G1 C 60 / 55: change GORDOK in
# source/items/dire_maul_north_2.py and here.
BOSS_LEVEL = {GORDOK: 63}
REQUIRED_GAP = 5
SET_VIGOR = 1017  # Vigor of the Ogre King (dire_maul_sets.py)

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "dmaul_robe_of_combustion": (SLIPKIK, 18450, "Int Haste Proc"),
    "dmaul_heliotrope_cloak": (SLIPKIK, 18496, "Int Crit Mastery"),
    "dmaul_sublime_wristguards": (SLIPKIK, 18497, "Spi Crit Haste"),
    "dmaul_denwatchers_shoulders": (SLIPKIK, 18494, "Int Mastery CDH"),
    "dmaul_modest_armguards": (SLIPKIK, 18458, "Int Crit Proc"),
    "dmaul_oddly_magical_belt": (SLIPKIK, 18475, "Int Haste CDH"),
    "dmaul_carrion_scorpid_helm": (SLIPKIK, 18479, "Int Crit CDH"),
    "dmaul_mindsurge_robe": (SLIPKIK, 18532, "Spi Haste CDH"),
    "dmaul_monstrous_glaive": (KROMCRUSH, 18502, "Agi Dodge Mastery"),
    "dmaul_kromcrushs_chestplate": (KROMCRUSH, 18503, "Str Dodge Parry Mastery"),
    "dmaul_muggers_belt": (KROMCRUSH, 18505, "Agi Mastery Proc"),
    "dmaul_boots_of_the_full_moon": (KROMCRUSH, 18507, "Spi Crit Vers"),
    "dmaul_scarab_plate_helm": (KROMCRUSH, 18480, "Str Haste Mastery"),
    "dmaul_skullcracking_mace": (KROMCRUSH, 18481, "Str Mastery"),
    "dmaul_ogre_forged_hauberk": (KROMCRUSH, 18530, "Agi Mastery Proc"),
    "dmaul_gordok_bracers_of_power": (KROMCRUSH, 18533, "Str Crit Mastery"),
    "dmaul_mana_channeling_wand": (GORDOK, 18483, "Spi CDH"),
    "dmaul_chorushs_blade": (GORDOK, 18484, "Str Vers"),
    "dmaul_observers_shield": (GORDOK, 18485, "Int Haste Vers"),
    "dmaul_insightful_hood": (GORDOK, 18490, "Spi Crit Haste Mastery"),
    "dmaul_barbarous_blade": (GORDOK, 18520, "Str Crit Haste Proc"),
    "dmaul_grimy_metal_boots": (GORDOK, 18521, "Str Dodge Vers"),
    "dmaul_band_of_the_ogre_king": (GORDOK, 18522, "Crit Proc"),
    "dmaul_brightly_glowing_stone": (GORDOK, 18523, "Int Crit CDH"),
    "dmaul_leggings_of_destruction": (GORDOK, 18524, "Agi Crit Haste Proc"),
    "dmaul_bracers_of_prosperity": (GORDOK, 18525, "Int Mastery Vers"),
    "dmaul_crown_of_the_ogre_king": (GORDOK, 18526, "Int Crit Haste Mastery"),
    "dmaul_harmonious_gauntlets": (GORDOK, 18527, "Int Haste Vers"),
    "dmaul_libram_of_the_challenge": (GORDOK, None, "Str Parry Vers"),
    "dmaul_treants_bane": (GORDOK, 18538, "Str Crit Proc Mastery"),
    "dmaul_rod_of_the_ogre_magi": (GORDOK, 18534, "Int Crit Haste Mastery"),
}
NAMES = {
    "dmaul_robe_of_combustion": "Robe of Combustion",
    "dmaul_heliotrope_cloak": "Heliotrope Cloak",
    "dmaul_sublime_wristguards": "Sublime Wristguards",
    "dmaul_denwatchers_shoulders": "Denwatcher's Shoulders",
    "dmaul_modest_armguards": "Modest Armguards",
    "dmaul_oddly_magical_belt": "Oddly Magical Belt",
    "dmaul_carrion_scorpid_helm": "Carrion Scorpid Helm",
    "dmaul_mindsurge_robe": "Mindsurge Robe",
    "dmaul_monstrous_glaive": "Monstrous Glaive",
    "dmaul_kromcrushs_chestplate": "Kromcrush's Chestplate",
    "dmaul_muggers_belt": "Mugger's Belt",
    "dmaul_boots_of_the_full_moon": "Boots of the Full Moon",
    "dmaul_scarab_plate_helm": "Scarab Plate Helm",
    "dmaul_skullcracking_mace": "Skullcracking Mace",
    "dmaul_ogre_forged_hauberk": "Ogre Forged Hauberk",
    "dmaul_gordok_bracers_of_power": "Gordok Bracers of Power",
    "dmaul_mana_channeling_wand": "Mana Channeling Wand",
    "dmaul_chorushs_blade": "Cho'Rush's Blade",
    "dmaul_observers_shield": "Observer's Shield",
    "dmaul_insightful_hood": "Insightful Hood",
    "dmaul_barbarous_blade": "Barbarous Blade",
    "dmaul_grimy_metal_boots": "Grimy Metal Boots",
    "dmaul_band_of_the_ogre_king": "Band of the Ogre King",
    "dmaul_brightly_glowing_stone": "Brightly Glowing Stone",
    "dmaul_leggings_of_destruction": "Leggings of Destruction",
    "dmaul_bracers_of_prosperity": "Bracers of Prosperity",
    "dmaul_crown_of_the_ogre_king": "Crown of the Ogre King",
    "dmaul_harmonious_gauntlets": "Harmonious Gauntlets",
    "dmaul_libram_of_the_challenge": "Libram of the Challenge",
    "dmaul_treants_bane": "Treant's Bane",
    "dmaul_rod_of_the_ogre_magi": "Rod of the Ogre Magi",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "dmaul_robe_of_combustion": ("Cloth", "Chest"),
    "dmaul_heliotrope_cloak": ("Cloak", "Back"),
    "dmaul_sublime_wristguards": ("Cloth", "Wrist"),
    "dmaul_denwatchers_shoulders": ("Mail", "Shoulder"),
    "dmaul_modest_armguards": ("Mail", "Wrist"),
    "dmaul_oddly_magical_belt": ("Cloth", "Waist"),
    "dmaul_carrion_scorpid_helm": ("Mail", "Head"),
    "dmaul_mindsurge_robe": ("Cloth", "Chest"),
    "dmaul_monstrous_glaive": ("Polearm", "Two-hand"),
    "dmaul_kromcrushs_chestplate": ("Plate", "Chest"),
    "dmaul_muggers_belt": ("Leather", "Waist"),
    "dmaul_boots_of_the_full_moon": ("Cloth", "Feet"),
    "dmaul_scarab_plate_helm": ("Plate", "Head"),
    "dmaul_skullcracking_mace": ("Mace", "Two-hand"),
    "dmaul_ogre_forged_hauberk": ("Mail", "Chest"),
    "dmaul_gordok_bracers_of_power": ("Plate", "Wrist"),
    "dmaul_mana_channeling_wand": ("Wand", "Ranged"),
    "dmaul_chorushs_blade": ("Sword", "One-hand"),
    "dmaul_observers_shield": ("Shield", "Off-hand"),
    "dmaul_insightful_hood": ("Leather", "Head"),
    "dmaul_barbarous_blade": ("Sword", "Two-hand"),
    "dmaul_grimy_metal_boots": ("Plate", "Feet"),
    "dmaul_band_of_the_ogre_king": ("Ring", "Finger"),
    "dmaul_brightly_glowing_stone": ("Held in off-hand", "Off-hand"),
    "dmaul_leggings_of_destruction": ("Mail", "Legs"),
    "dmaul_bracers_of_prosperity": ("Leather", "Wrist"),
    "dmaul_crown_of_the_ogre_king": ("Cloth", "Head"),
    "dmaul_harmonious_gauntlets": ("Mail", "Hands"),
    "dmaul_libram_of_the_challenge": ("Relic", "Relic"),
    "dmaul_treants_bane": ("Axe", "Two-hand"),
    "dmaul_rod_of_the_ogre_magi": ("Staff", "Two-hand"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Cloth", "Chest"): {(4, 1, 5), (4, 1, 20)}, ("Cloth", "Wrist"): {(4, 1, 9)}, ("Cloth", "Waist"): {(4, 1, 6)},
    ("Cloth", "Feet"): {(4, 1, 8)}, ("Cloth", "Head"): {(4, 1, 1)}, ("Cloak", "Back"): {(4, 1, 16)},
    ("Mail", "Shoulder"): {(4, 3, 3)}, ("Mail", "Wrist"): {(4, 3, 9)}, ("Mail", "Head"): {(4, 3, 1)},
    ("Mail", "Chest"): {(4, 3, 5), (4, 3, 20)}, ("Mail", "Legs"): {(4, 3, 7)}, ("Mail", "Hands"): {(4, 3, 10)},
    ("Leather", "Waist"): {(4, 2, 6)}, ("Leather", "Head"): {(4, 2, 1)}, ("Leather", "Wrist"): {(4, 2, 9)},
    ("Plate", "Chest"): {(4, 4, 5), (4, 4, 20)}, ("Plate", "Head"): {(4, 4, 1)}, ("Plate", "Wrist"): {(4, 4, 9)},
    ("Plate", "Feet"): {(4, 4, 8)}, ("Ring", "Finger"): {(4, 0, 11)}, ("Shield", "Off-hand"): {(4, 6, 14)},
    ("Held in off-hand", "Off-hand"): {(4, 0, 23)}, ("Relic", "Relic"): {(4, 7, 28)},
    ("Polearm", "Two-hand"): {(2, 6, 17)}, ("Mace", "Two-hand"): {(2, 5, 17)}, ("Sword", "Two-hand"): {(2, 8, 17)},
    ("Axe", "Two-hand"): {(2, 1, 17)}, ("Staff", "Two-hand"): {(2, 10, 17)}, ("Sword", "One-hand"): {(2, 7, 13)},
    ("Wand", "Ranged"): {(2, 19, 26)},
}
# The docs' Boss column spelling -> this file's boss keys (the hub's carries " (North)").
DOC_BOSS = {"Guard Slip'kik": SLIPKIK, "Captain Kromcrush": KROMCRUSH, "King Gordok": GORDOK}
STAT_NAMES = {"Str": "Strength", "Agi": "Agility", "Int": "Intellect", "Spi": "Spirit", "Crit": "Crit",
              "Haste": "Haste", "Mastery": "Mastery", "Vers": "Versatility", "CDH": "CDH", "Proc": "Proc",
              "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
DOC_STATS = {"Strength": "Str", "Agility": "Agi", "Intellect": "Int", "Spirit": "Spi", "Crit": "Crit", "Haste": "Haste",
             "Mastery": "Mastery", "Versatility": "Vers", "Cooldown Haste": "CDH", "Proc Chance": "Proc",
             "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
PRIMARIES = {"Strength", "Agility", "Intellect", "Spirit"}
# item_template stat_type -> short name (the materialized rows).
STAT_TYPES = {3: "Agi", 4: "Str", 5: "Int", 6: "Spi", 7: "Sta", 12: "Def", 13: "Dodge", 14: "Parry", 15: "Block",
              22: "Mastery", 23: "Vers", 24: "CDH", 32: "Crit", 33: "Proc", 36: "Haste", 37: "Exp", 45: "SP"}

# The two Even trio shapes this list added, in the pending itemization file `rev_dire_maul_gear_shapes.sql` (ids from
# 105): the Crit/Haste/Mastery trio (42) with another third stat. Name: (shape id, item_template stat types: Crit 32,
# Haste 36, Mastery 22, Proc Chance 33).
SHAPE_CHP, SHAPE_CMP = "Crit/Haste/Proc", "Crit/Mastery/Proc"
NEW_SHAPES = {SHAPE_CHP: (106, [32, 36, 33]), SHAPE_CMP: (107, [32, 22, 33])}
NEW_SHAPE_USERS = {SHAPE_CHP: {"dmaul_barbarous_blade", "dmaul_leggings_of_destruction"},
                   SHAPE_CMP: {"dmaul_treants_bane"}}

# The 30 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# The Normal level (item level, required level, quality) of every stock entry, from the live rows 2026-12-07.
STOCK_LEVELS = {
    18450: (60, 55, 2), 18496: (60, 55, 3), 18497: (60, 55, 3), 18494: (60, 55, 3), 18458: (60, 55, 2),
    18475: (60, 55, 2), 18479: (60, 55, 2), 18532: (62, 57, 3), 18502: (62, 57, 3), 18503: (62, 57, 3),
    18505: (62, 57, 3), 18507: (62, 57, 3), 18480: (60, 55, 2), 18481: (60, 55, 2), 18530: (62, 57, 3),
    18533: (63, 58, 3), 18483: (61, 56, 3), 18484: (61, 56, 3), 18485: (61, 56, 3), 18490: (61, 56, 3),
    18520: (63, 58, 3), 18521: (63, 58, 3), 18522: (63, 58, 3), 18523: (63, 58, 3), 18524: (63, 58, 3),
    18525: (63, 58, 3), 18526: (63, 58, 3), 18527: (63, 58, 3), 18538: (63, 58, 4), 18534: (63, 58, 3),
}
# The six Uncommon stock rows ("U" in the handoff): Rare on Normal. Treant's Bane is Epic on Normal.
UNCOMMON = {18450, 18458, 18475, 18479, 18480, 18481}
EPIC_ON_NORMAL = {"dmaul_treants_bane"}
# The live stock rows' stat lines (stat type, value): the dead stats the alters remove (Spell Power, Mana per 5 sec,
# Intellect on the plate helm). The write run rewrites the live rows, so these are checked only before it.
STOCK_STATS = {
    18450: ((5, 17),), 18458: ((5, 10),), 18475: ((7, 13),), 18479: ((7, 10),), 18480: ((5, 20), (7, 13)),
    18481: ((4, 22), (3, 10)), 18483: (), 18484: (), 18485: ((5, 14), (6, 5), (7, 9)),
    18490: ((5, 12), (6, 7), (32, 12), (45, 15), (7, 15)), 18494: ((5, 9), (6, 9), (45, 16), (7, 11)),
    18496: ((5, 10), (32, 14), (7, 8)), 18497: ((5, 9), (6, 6), (45, 11), (7, 8)),
    18502: ((14, 27), (12, 13), (7, 15)), 18503: ((4, 23), (12, 22), (7, 15)),
    18505: ((37, 16), (32, 18), (7, 11)), 18507: ((5, 12), (6, 9), (45, 15), (7, 11)),
    18520: ((32, 30), (7, 16)), 18521: ((4, 20), (13, 14), (7, 12)), 18522: ((4, 26), (7, 9)),
    18523: ((45, 29), (7, 9)), 18524: ((3, 16), (5, 14), (32, 16), (7, 16)),
    18525: ((5, 10), (6, 5), (45, 13), (7, 9)), 18526: ((5, 19), (6, 12), (32, 15), (7, 16)),
    18527: ((5, 5), (6, 5), (45, 28), (7, 12)), 18530: ((3, 18), (5, 7), (4, 7), (32, 13), (7, 15)),
    18532: ((5, 45), (7, 15)), 18533: ((4, 26), (7, 9)), 18534: ((5, 12), (6, 6), (32, 12), (45, 20), (7, 16)),
    18538: ((4, 13), (32, 15), (7, 18)),
}
# Stock spell slots (slot, spell id, trigger) from the live rows: eight flat Equip lines, every one absorbed.
STOCK_SPELLS = {
    18450: ((1, 14248, 1),), 18458: ((1, 9417, 1),), 18475: ((1, 9345, 1),), 18479: ((1, 18049, 1),),
    18483: ((1, 21619, 1),), 18484: ((1, 9335, 1),), 18520: ((2, 14052, 1),), 18532: ((1, 20959, 1),),
}
# The stock weapons' damage per second and delay from the live rows (min, max, delay).
STOCK_DPS = {18481: (46.56, 3200), 18483: (60.94, 1600), 18484: (40.0, 2400), 18502: (45.71, 2900),
             18520: (53.91, 3200), 18534: (47.81, 2700), 18538: (59.41, 3400)}

# The socket picks (the doc names none: designer questions): one per boss, the lowest-level standalone piece (a socket
# costs about the budget the step from a 62-63 Normal item to Heroic 66 gives, so those would read less primary on
# Heroic). All red; the bonus a stock +4 rating by the first secondary (2874 Crit, 3267 Haste).
SOCKETS = {
    "dmaul_denwatchers_shoulders": (R,),      # Slip'kik, Mail Intellect shoulder (60 / 55)
    "dmaul_scarab_plate_helm": (R,),          # Kromcrush, Plate Strength head (60 / 55)
    "dmaul_insightful_hood": (R,),            # the King, Leather Spirit head (61 / 56)
}
BONUS = {"dmaul_denwatchers_shoulders": 3267, "dmaul_scarab_plate_helm": 3267, "dmaul_insightful_hood": 2874}
SOCKETS_PER_BOSS = {SLIPKIK: 1, KROMCRUSH: 1, GORDOK: 1}
# Jewelry (the ring) carries secondaries only.
JEWELRY = {"dmaul_band_of_the_ogre_king"}
# Items that are tank gear: Dodge, Parry or Block (a Strength primary; the Agility glaive is the dungeon's polearm).
TANK_KEYS = {"dmaul_monstrous_glaive", "dmaul_kromcrushs_chestplate", "dmaul_grimy_metal_boots",
             "dmaul_libram_of_the_challenge"}
# The new item's look donor (verified live by test_look_donors): key -> entry.
DONORS = {"dmaul_libram_of_the_challenge": 24386}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 37, 38, 43, 45}  # Defense, Hit, Expertise, Attack Power, MP5, Spell Power (item_template types)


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
    """{short stat names} of a doc stats cell ("Intellect, Haste; Equip: ..." -> {Int, Haste})."""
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
    run mints the real ones)."""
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


class DireMaulNorth2ItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every other declaration of source/items (all files), for the one-owner check (a variable `base=` would slip
        # past a grep of the source text)
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 31)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 30)
        self.assertEqual(len(self.decls) - len(bases), 1)  # one new item: Libram of the Challenge
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("dmaul_") and not key.startswith("dmaul_hm_"), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # the list is declared boss by boss: Slip'kik, Kromcrush, the King
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b],
                         [SLIPKIK, KROMCRUSH, GORDOK])

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 400)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 31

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
        """The hub doc's list by type and slot and the dungeon-loot copy, parsed: names, boss, call, type, slot and
        stats of the three bosses' rows equal this file's tables, and the two docs agree. The docs/ checkout is a
        nested private repo and may be absent (CI): a skip."""
        main = DOCS_DIR / "dungeons" / "dire-maul-rework.md"
        copy = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/dire-maul-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub: Type | Slot | Stats | Item | Call | Boss ("Guard Slip'kik (North)", the new items are bold)
        parsed = {}
        for cells in _table(main, r"^### The list, by type and slot", r"^### Hard mode lists", 6):
            kind, slot, stats, item, call, boss = cells[:6]
            boss = re.sub(r"\s*\(North\)$", "", boss)
            if boss in DOC_BOSS:
                parsed[item.strip("*")] = (DOC_BOSS[boss], call, kind, slot, _short(stats))
        # the tracker: Boss | Item | Call | Type | Slot | Stats
        copied = {}
        for cells in _table(copy, r"^### Dire Maul\s*$", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            if boss in DOC_BOSS:
                copied[item.strip("*")] = (DOC_BOSS[boss], call, kind, slot, _short(stats))
        self.assertEqual(set(parsed), set(by_name))
        self.assertEqual(parsed, copied)  # the two docs agree on every row of the three bosses
        for name, (boss, call, kind, slot, stats) in parsed.items():
            key = by_name[name]
            self.assertEqual(boss, LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one (the list changes no stock entry's type or slot)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)

    def test_stock_names(self):
        """A stock entry's live name is the doc's; the new item's name is free in the live item_template."""
        entries = _lock_entries()  # after the write run the new item is live under its own name
        names = {row["name"] for entry, row in self.rows.items() if entry not in entries}
        for key, decl in self.decls.items():
            if decl.base is not None:
                self.assertEqual(self.rows[decl.base]["name"], NAMES[key], key)
            else:
                self.assertNotIn(NAMES[key], names, key)

    # --- levels ---------------------------------------------------------------------------------------------------

    def test_new_item(self):
        decl = self.decls["dmaul_libram_of_the_challenge"]
        self.assertEqual(dict(decl.columns), {"bonding": 1})  # a new boss item binds on pickup
        self.assertEqual(decl.name, NAMES[decl.key])
        self.assertEqual(decl.ilvl, BOSS_LEVEL[GORDOK])  # the King's highest stock level (G1 A)
        self.assertIsNone(decl.required_level)  # defaults to the item level - 5
        self.assertIsNone(decl.quality)

    def test_stock_levels(self):
        """A stock item keeps its stock level and required level: none is moved, so no declaration sets a level; the six
        Uncommon rows declare Rare, Treant's Bane declares nothing (stays Epic); every stock row binds on pickup and
        carries no random property, suffix, resistance or set (the ring's set is a declared column)."""
        self.assertEqual(set(STOCK_LEVELS), STOCK_ENTRIES)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            ilvl, required, quality = STOCK_LEVELS[decl.base]
            self.assertIsNone(decl.ilvl, key)
            self.assertIsNone(decl.required_level, key)
            if not self.written:
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                                 (ilvl, required, quality), key)
                self.assertEqual(int(row["bonding"]), 1, key)
                self.assertEqual(int(row["itemset"]), 0, key)
                self.assertEqual(int(row["RandomProperty"]), 0, key)
                self.assertEqual(int(row["RandomSuffix"]), 0, key)
                self.assertEqual(int(row["AllowableClass"]), -1, key)
                for column in ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res"):
                    self.assertEqual(int(row[column]), 0, f"{key} {column}")
            self.assertEqual(decl.overrides, (), key)  # nothing to turn into Bind on Pickup on the higher tiers
            if decl.base in UNCOMMON:
                self.assertEqual(quality, 2, key)
                self.assertEqual(decl.quality, Quality.RARE, key)
            else:
                self.assertIsNone(decl.quality, key)
        self.assertEqual(len(UNCOMMON), 6)
        self.assertEqual({k for k, d in self.decls.items() if d.quality is not None},
                         {k for k, (_, s, _) in LIST.items() if s in UNCOMMON})

    def test_boss_levels(self):
        """King Gordok's level is the highest stock level of his list (QUESTIONS G1 A); the other two bosses get no
        new item, so their level is a record only."""
        own = [STOCK_LEVELS[s][0] for _, (b, s, _) in LIST.items() if b == GORDOK and s is not None]
        self.assertEqual(BOSS_LEVEL[GORDOK], max(own))
        self.assertEqual({b for b, s, _ in LIST.values() if s is None}, set(BOSS_LEVEL))

    def test_resolved_levels(self):
        """Each tier row: Normal at the rule's level (item level and required level) and Rare (Epic on Treant's Bane);
        Heroic 66 and the three empowered steps Epic at required level 60; Bind on Pickup on every tier."""
        for key, decl in self.decls.items():
            ilvl, required = (_boss_levels(LIST[key][0]) if decl.base is None
                              else STOCK_LEVELS[decl.base][:2])
            normal = self.built[key]["normal"]
            self.assertEqual((normal.plan["ilvl"], normal.plan["required"]), (ilvl, required), key)
            self.assertEqual(int(normal.row["ItemLevel"]), ilvl, key)
            self.assertEqual(int(normal.row["RequiredLevel"]), required, key)
            want = Quality.EPIC if key in EPIC_ON_NORMAL else Quality.RARE
            self.assertEqual(int(normal.row["Quality"]), int(want), key)
            self.assertEqual(set(self.built[key]), set(TIERS), key)
            for tier, level in TIER_LEVELS.items():
                row = self.built[key][tier].row
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                                 (level, 60, int(Quality.EPIC)), f"{key} {tier}")
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["bonding"]), 1, f"{key} {tier}")
            self.assertTrue(int(self.built[key]["heroic"].row["Flags"]) & 0x8, key)  # the stock Heroic flag
            self.assertFalse(int(normal.row["Flags"]) & 0x8, key)

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        used = set()
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
                    used.add(name)
        # the shapes this list added (rev_dire_maul_gear_shapes.sql, ids 105 on) exist with the stats they were made for
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for name, (shape_id, stats) in NEW_SHAPES.items():
            self.assertEqual(by_name[name]["shape_id"], shape_id, name)
            self.assertEqual(list(by_name[name]["stats"]), stats, name)
        # every new shape is used by the list (a dead entry would hide a typo), by exactly the items named
        self.assertTrue(set(NEW_SHAPES) <= used)
        for name, users in NEW_SHAPE_USERS.items():
            self.assertEqual({k for k, d in self.decls.items() if d.secondary == name}, users, name)
        self.assertIn("Crit/Haste/Mastery", known)
        self.assertEqual({k for k, d in self.decls.items() if d.secondary == "Crit/Haste/Mastery"},
                         {"dmaul_insightful_hood", "dmaul_crown_of_the_ogre_king", "dmaul_rod_of_the_ogre_magi"})
        self.assertEqual(self.decls["dmaul_kromcrushs_chestplate"].secondary, "Dodge/Parry/Mastery")  # shape 100

    def test_jewelry(self):
        for key in JEWELRY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, JEWELRY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
            self.assertEqual(TYPES[key][1] == "Finger", key in JEWELRY, key)

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on tank gear only (a Strength primary; the Agility polearm is the exception the
        doc names)."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                want = "Agility (Solo)" if key == "dmaul_monstrous_glaive" else "Strength (Solo)"
                self.assertEqual(decl.primary, want, key)
        self.assertEqual(tank, TANK_KEYS)
        # the alters the doc names: Intellect on the plate helm becomes Strength
        self.assertEqual(self.decls["dmaul_scarab_plate_helm"].primary, "Strength (Solo)")

    def test_the_set_ring(self):
        """Band of the Ogre King is Vigor of the Ogre King's piece: itemset 1017 on every tier, unique-equipped across
        its tiers, the 0.9 set discount on every built tier; no other declaration carries a set."""
        from lib import item_limits  # noqa: PLC0415

        key = "dmaul_band_of_the_ogre_king"
        decl = self.decls[key]
        self.assertEqual(dict(decl.columns), {"itemset": SET_VIGOR})
        self.assertIs(decl.unique_equip, True)
        for tier, built in self.built[key].items():
            self.assertEqual(int(built.row["itemset"]), SET_VIGOR, f"{key} {tier}")
            self.assertAlmostEqual(float(built.breakdown["set_discount"]), 0.9, msg=f"{key} {tier}")
        for other, tiers in self.built.items():
            if other != key:
                for tier, built in tiers.items():
                    self.assertEqual(int(built.row["itemset"]), 0, f"{other} {tier}")
                    self.assertAlmostEqual(float(built.breakdown["set_discount"]), 1.0, msg=f"{other} {tier}")
        self.assertEqual({k for k, d in self.decls.items() if d.unique_equip is not None}, {key})
        # exactly this ring wants a limit category (no effect item in the list)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, {key})
        for decl in self.decls.values():
            self.assertNotIn("ItemLimitCategory", dict(decl.columns), decl.key)
        lock = TOOL_ROOT / "source" / "items" / "item_limit_ids.lock"
        if lock.is_file() and not self.written:
            self.assertNotRegex(lock.read_text(encoding="utf-8"), r"\bdmaul_band_of_the_ogre_king\b")

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1], ("Two-hand", "Off-hand", "Ranged", "Finger", "Relic"), key)
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
        self.assertEqual(per_boss, SOCKETS_PER_BOSS)
        for key, sockets in SOCKETS.items():  # the damage and healing pieces are red
            self.assertEqual(sockets, (R,), key)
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
        """The list changes no stock entry's class, subclass or slot, and clears no column: the only columns a
        declaration sets are the ring's set and, on the new item, Bind on Pickup."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            if key == "dmaul_band_of_the_ogre_king":
                self.assertEqual(columns, {"itemset": SET_VIGOR}, key)
            elif decl.base is not None:
                self.assertEqual(columns, {}, key)
            else:
                self.assertEqual(columns, {"bonding": 1}, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})
        self.assertEqual({k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}, {})
        self.assertEqual({k: d.extra_dps for k, d in self.decls.items() if d.extra_dps is not None}, {})

    # --- no effects -----------------------------------------------------------------------------------------------

    def test_no_effects_and_stock_spells_absorbed(self):
        """No item of the list carries an effect: nobody names a spell or keeps one, every stock spell slot (eight flat
        Equip lines) is folded into the budget (`absorbed_spell_slots`) and no built row has a spell."""
        for key, decl in self.decls.items():
            self.assertIsNone(decl.spells, key)
            self.assertFalse(decl.keep_spells, key)
        for key, tiers in self.built.items():
            entry = LIST[key][1]
            # the budget absorbs slots 1..n up to the highest stock slot in use (Barbarous Blade's only spell sits in 2)
            slots = max((slot for slot, _, _ in STOCK_SPELLS.get(entry, ())), default=0)
            for tier, built in tiers.items():
                self.assertEqual(int(built.plan["itemization"]["absorbed_spell_slots"]), slots, f"{key} {tier}")
                if tier != "normal":  # a minted tier clears the absorbed slots; the stock row keeps them in the table
                    self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")
        if not self.written:
            for entry in STOCK_ENTRIES:
                row = self.rows[entry]
                got = tuple((n, int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"])) for n in range(1, 6)
                            if int(row[f"spellid_{n}"]))
                self.assertEqual(got, STOCK_SPELLS.get(entry, ()), entry)

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells(self):
        """Every stock level is 60 or more, so each weapon-tier slot reads the 60-100 cell on every tier (no bucket
        step, no declared multiplier), and the caster weapons find their physical cell."""
        self.assertEqual(self.cells.physical.fallbacks, {})
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertGreaterEqual(int(built.row["ItemLevel"]), 60, f"{key} {tier}")

    def test_weapon_dps_against_stock(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock's, the Heroic tier reads more than
        the Normal one, none is zero; armor, jewelry and the held off-hand carry no weapon fields."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(weapons, {"dmaul_monstrous_glaive", "dmaul_skullcracking_mace", "dmaul_mana_channeling_wand",
                                   "dmaul_chorushs_blade", "dmaul_barbarous_blade", "dmaul_treants_bane",
                                   "dmaul_rod_of_the_ogre_magi"})
        for key in weapons:
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            entry = LIST[key][1]
            self.assertEqual(int(normal.row["delay"]), STOCK_DPS[entry][1], key)  # the stock speed
            if not self.written:
                row = self.rows[entry]
                stock = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (int(row["delay"]) / 1000)
                self.assertAlmostEqual(stock, STOCK_DPS[entry][0], delta=0.1, msg=key)
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Spell Power and Mana per 5 sec, Intellect on the plate helm, Intellect on the
        Strength gear) are not on any built row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(got, lines, entry)
        helm = self.built["dmaul_scarab_plate_helm"]
        for tier in TIERS:
            self.assertNotIn("Int", helm[tier].stats, tier)
            self.assertIn("Str", helm[tier].stats, tier)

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
        """Hit, Defense, MP5, Expertise, Attack Power and Spell Power are not stats of any materialized armor piece or
        jewelry (a caster weapon's or held off-hand's off-budget Spell Power line aside)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                types = {int(built.row[f"stat_type{n}"]) for n in range(1, 11) if int(built.row[f"stat_value{n}"])}
                if built.breakdown["weapon_spell_power"] > 0:
                    types.discard(45)
                self.assertFalse(types & DEAD_STATS, f"{key} {tier}: {sorted(types & DEAD_STATS)}")

    def test_the_heroic_tier_reads_more(self):
        """Every Heroic stat line reads at least as much as its Normal one, and each empowered tier at least as much as
        the one below it."""
        for key, tiers in self.built.items():
            for stat, value in tiers["normal"].stats.items():
                self.assertGreaterEqual(tiers["heroic"].stats[stat], value, f"{key} {stat}")
            for lower, upper in zip(TIERS[1:], TIERS[2:]):
                for stat, value in tiers[lower].stats.items():
                    self.assertGreaterEqual(tiers[upper].stats[stat], value, f"{key} {upper} {stat}")

    # --- look donor -----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """The new item copies one stock libram's look (class, subclass, display, material, sheath, inventory type,
        delay, bonding): the right type and slot, not a stock entry of this list nor a crafted set look donor
        (`lib/crafting_sets_data.py`); the visual is unverified offline."""
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            self.assertIn((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])),
                          DOC_TYPES[TYPES[key]], key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)  # a Bind on Equip donor would still bind on pickup
        self.assertFalse(set(DONORS.values()) & STOCK_ENTRIES)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)


if __name__ == "__main__":
    unittest.main()
