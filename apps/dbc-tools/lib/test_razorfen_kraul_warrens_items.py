"""
The Razorfen Kraul warrens boss list items (gear stage RKG-LIST-W): source/items/razorfen_kraul_warrens.py.

Checks:
  - the list: 23 items on the dungeon ladder, keys `rfk_` (the hard mode items are `rfk_hm_` and the quest rewards
    `rfkq_`, other files; this test selects its own keys, never a prefix, because the trunk list shares it), one
    declaration per stock entry (10 `base=` items, 13 new), the bosses' counts (Earthcaller Halmgar 2, Agathelos the
    Raging 6, the Blind Hunter 3, Charlga Razorflank 8, The Tainted Blood 4), declared in the HANDOFF table's order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/razorfen-kraul-rework.md
    ## Loot "Loot list" names for it (Stamina is everywhere, so it is left out; the Draught of the Boar God is
    Intellect, Haste under QUESTIONS G3 A, ruled by the user 2026-12-10, where the doc still says Spirit); when the
    nested docs repo is present (set RAZORFEN_KRAUL_GEAR_DOCS_DIR to a docs/ checkout to run it from a worktree) the
    hub's table and the loot copy docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Kraul" are parsed: the two agree
    row for row (44 rows, 16 alters and 28 adds: G8 A, the prose counts are off by one) and this file's 23 rows equal
    this file's tables (names, boss, call, type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one (Death Speaker's G6 does not apply here);
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5 (The Tainted Blood's four at 34 / 29: QUESTIONS G1 A, ruled by the user 2026-12-10); a stock item
    keeps its stock level and required level (pinned from a live read, 2026-12-10, before the write run); Normal is
    Rare, Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists, except the one the integration work package adds (shape 109, Crit/Mastery/CDH,
    Crone's Bloodsoaked Leggings): that item is checked at the declaration until the shape lands and everywhere once
    it has;
  - jewelry carries secondaries only, the socket picks, new items Bind on Pickup with a look, the cleared and kept
    stock columns (the stock flags of G7 A), the declared multipliers, the weapons' speed and DPS, the bow's and the
    thrown weapon's ammo;
  - the effect: Draught of the Boar God names its Use spell of razorfen_kraul_effects.py on every tier, pays the 0.7
    discount and has a shared unique-equipped limit category;
  - the stock spell slots (none), the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Every check passes before and after the write run (RB-109): stock values are pinned only while the live rows are
unwritten, names exclude the entries the lock holds for this file's keys, and nothing reads a minted id.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_warrens_items.py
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

DOCS_DIR = Path(os.environ.get("RAZORFEN_KRAUL_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
R, B = Socket.RED, Socket.BLUE

HALMGAR, AGATHELOS, HUNTER, CHARLGA, TAINTED = "Halmgar", "Agathelos", "Blind Hunter", "Charlga", "Tainted Blood"
BOSS_COUNT = {HALMGAR: 2, AGATHELOS: 6, HUNTER: 3, CHARLGA: 8, TAINTED: 4}
BOSS_ORDER = [HALMGAR, AGATHELOS, HUNTER, CHARLGA, TAINTED]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-10), required level the item level - 5. The Tainted Blood has no stock item: G1 A (user 2026-12-10), the
# nearest stocked boss on the route, Overlord Ramtusk's 34 / 29. A G1 B / C change is one line in
# source/items/razorfen_kraul_warrens.py and one here. The two rares have no new item.
BOSS_LEVEL = {AGATHELOS: 35, CHARLGA: 36, TAINTED: 34}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "rfk_whisperwind_headdress": (HALMGAR, 6688, "Spi Crit Haste"),
    "rfk_wind_spirit_staff": (HALMGAR, 6689, "Spi Mastery Crit"),
    "rfk_ferine_leggings": (AGATHELOS, 6690, "Agi Haste Mastery Proc"),
    "rfk_swinetusk_shank": (AGATHELOS, 6691, "Spi Haste"),
    "rfk_goreproof_girdle": (AGATHELOS, None, "Str Dodge Mastery"),
    "rfk_boarhide_stompers": (AGATHELOS, None, "Agi Dodge Vers"),
    "rfk_agathelos_tusk": (AGATHELOS, None, "Agi Crit"),
    "rfk_idol_of_the_raging_boar": (AGATHELOS, None, "Agi Crit Mastery"),
    "rfk_nightstalker_bow": (HUNTER, 6696, "Agi Crit Haste"),
    "rfk_batwing_mantle": (HUNTER, 6697, "Spi Haste Mastery"),
    "rfk_stygian_bone_amulet": (HUNTER, 6695, "Vers Proc"),
    "rfk_agamaggans_clutch": (CHARLGA, 6693, "Crit Mastery"),
    "rfk_heart_of_agamaggan": (CHARLGA, 6694, "Int Haste CDH"),
    "rfk_pronged_reaver": (CHARLGA, 6692, "Str Mastery Vers"),
    "rfk_crones_bloodsoaked_leggings": (CHARLGA, None, "Spi Mastery CDH Crit"),
    "rfk_razorflanks_thornmail": (CHARLGA, None, "Int Crit Mastery Haste"),
    "rfk_kraulthorn_greatsword": (CHARLGA, None, "Str Haste Vers"),
    "rfk_charlgas_fetish": (CHARLGA, None, "Spi Crit Vers"),
    "rfk_draught_of_the_boar_god": (CHARLGA, None, "Int Haste"),  # G3 A: the doc's list says Spirit
    "rfk_clotted_band": (TAINTED, None, "Mastery CDH"),
    "rfk_bloodwarded_vambraces": (TAINTED, None, "Int Haste Mastery"),
    "rfk_oozeslick_cloak": (TAINTED, None, "Agi Crit Vers"),
    "rfk_bloodletters_throwing_knives": (TAINTED, None, "Agi Mastery"),
}
NAMES = {
    "rfk_whisperwind_headdress": "Whisperwind Headdress",
    "rfk_wind_spirit_staff": "Wind Spirit Staff",
    "rfk_ferine_leggings": "Ferine Leggings",
    "rfk_swinetusk_shank": "Swinetusk Shank",
    "rfk_goreproof_girdle": "Goreproof Girdle",
    "rfk_boarhide_stompers": "Boarhide Stompers",
    "rfk_agathelos_tusk": "Agathelos's Tusk",
    "rfk_idol_of_the_raging_boar": "Idol of the Raging Boar",
    "rfk_nightstalker_bow": "Nightstalker Bow",
    "rfk_batwing_mantle": "Batwing Mantle",
    "rfk_stygian_bone_amulet": "Stygian Bone Amulet",
    "rfk_agamaggans_clutch": "Agamaggan's Clutch",
    "rfk_heart_of_agamaggan": "Heart of Agamaggan",
    "rfk_pronged_reaver": "Pronged Reaver",
    "rfk_crones_bloodsoaked_leggings": "Crone's Bloodsoaked Leggings",
    "rfk_razorflanks_thornmail": "Razorflank's Thornmail",
    "rfk_kraulthorn_greatsword": "Kraulthorn Greatsword",
    "rfk_charlgas_fetish": "Charlga's Fetish",
    "rfk_draught_of_the_boar_god": "Draught of the Boar God",
    "rfk_clotted_band": "Clotted Band",
    "rfk_bloodwarded_vambraces": "Bloodwarded Vambraces",
    "rfk_oozeslick_cloak": "Oozeslick Cloak",
    "rfk_bloodletters_throwing_knives": "Bloodletter's Throwing Knives",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "rfk_whisperwind_headdress": ("Leather", "Head"),
    "rfk_wind_spirit_staff": ("Staff", "Two-hand"),
    "rfk_ferine_leggings": ("Leather", "Legs"),
    "rfk_swinetusk_shank": ("Dagger", "One-hand"),
    "rfk_goreproof_girdle": ("Plate", "Waist"),
    "rfk_boarhide_stompers": ("Leather", "Feet"),
    "rfk_agathelos_tusk": ("Fist weapon", "One-hand"),
    "rfk_idol_of_the_raging_boar": ("Relic", "Relic"),
    "rfk_nightstalker_bow": ("Bow", "Ranged"),
    "rfk_batwing_mantle": ("Cloth", "Shoulder"),
    "rfk_stygian_bone_amulet": ("Neck", "Neck"),
    "rfk_agamaggans_clutch": ("Ring", "Finger"),
    "rfk_heart_of_agamaggan": ("Shield", "Off-hand"),
    "rfk_pronged_reaver": ("Axe", "One-hand"),
    "rfk_crones_bloodsoaked_leggings": ("Cloth", "Legs"),
    "rfk_razorflanks_thornmail": ("Mail", "Chest"),
    "rfk_kraulthorn_greatsword": ("Sword", "Two-hand"),
    "rfk_charlgas_fetish": ("Held in off-hand", "Off-hand"),
    "rfk_draught_of_the_boar_god": ("Trinket", "Trinket"),
    "rfk_clotted_band": ("Ring", "Finger"),
    "rfk_bloodwarded_vambraces": ("Plate", "Wrist"),
    "rfk_oozeslick_cloak": ("Cloak", "Back"),
    "rfk_bloodletters_throwing_knives": ("Thrown", "Ranged"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Leather", "Head"): {(4, 2, 1)}, ("Leather", "Legs"): {(4, 2, 7)}, ("Leather", "Feet"): {(4, 2, 8)},
    ("Plate", "Waist"): {(4, 4, 6)}, ("Plate", "Wrist"): {(4, 4, 9)},
    ("Cloth", "Shoulder"): {(4, 1, 3)}, ("Cloth", "Legs"): {(4, 1, 7)},
    ("Mail", "Chest"): {(4, 3, 5), (4, 3, 20)},
    ("Neck", "Neck"): {(4, 0, 2)}, ("Ring", "Finger"): {(4, 0, 11)}, ("Trinket", "Trinket"): {(4, 0, 12)},
    ("Shield", "Off-hand"): {(4, 6, 14)}, ("Held in off-hand", "Off-hand"): {(4, 0, 23)},
    ("Cloak", "Back"): {(4, 1, 16)}, ("Relic", "Relic"): {(4, 7, 28), (4, 8, 28), (4, 9, 28)},
    ("Staff", "Two-hand"): {(2, 10, 17)}, ("Sword", "Two-hand"): {(2, 8, 17)},
    ("Dagger", "One-hand"): {(2, 15, 13)}, ("Fist weapon", "One-hand"): {(2, 13, 13)},
    ("Axe", "One-hand"): {(2, 0, 13)}, ("Bow", "Ranged"): {(2, 2, 15)}, ("Thrown", "Ranged"): {(2, 16, 25)},
}
# The relic subclass the doc's "Agility ... Crit, Mastery" feral relic calls for (idol 8).
RELIC_SUBCLASS = {"rfk_idol_of_the_raging_boar": 8}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Earthcaller Halmgar (rare)": HALMGAR, "Agathelos the Raging": AGATHELOS, "Blind Hunter (rare)": HUNTER,
            "Charlga Razorflank": CHARLGA, "The Tainted Blood": TAINTED}
# The other four bosses' rows are razorfen_kraul_trunk.py's (counted, never compared here).
TRUNK_BOSSES = ("Roogug", "Death Speaker Jargba", "Aggem Thorncurse", "Overlord Ramtusk")
STAT_NAMES = {"Str": "Strength", "Agi": "Agility", "Int": "Intellect", "Spi": "Spirit", "Crit": "Crit",
              "Haste": "Haste", "Mastery": "Mastery", "Vers": "Versatility", "CDH": "CDH", "Proc": "Proc",
              "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
DOC_STATS = {"Strength": "Str", "Agility": "Agi", "Intellect": "Int", "Spirit": "Spi", "Crit": "Crit", "Haste": "Haste",
             "Mastery": "Mastery", "Versatility": "Vers", "Cooldown Haste": "CDH", "Proc Chance": "Proc",
             "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
PRIMARIES = {"Strength", "Agility", "Intellect", "Spirit"}
# QUESTIONS G3 A (user 2026-12-10): the Draught is Intellect, Haste; the doc's list still says Spirit, Haste until a
# designer session corrects it (HANDOFF section 10). Either spelling passes.
DOC_STATS_ALLOWED = {"rfk_draught_of_the_boar_god": ({"Spi", "Haste"}, {"Int", "Haste"})}
# item_template stat_type -> short name (the materialized rows).
STAT_TYPES = {3: "Agi", 4: "Str", 5: "Int", 6: "Spi", 7: "Sta", 13: "Dodge", 14: "Parry", 15: "Block", 22: "Mastery",
              23: "Vers", 24: "CDH", 32: "Crit", 33: "Proc", 36: "Haste", 45: "SP"}

# The one declaration whose shape does not exist yet: the integration work package adds shape 109 (Crit/Mastery/CDH,
# kind 1, Even, stats 32, 22, 24, no rule) in rev_razorfen_kraul_gear_shapes.sql. Until then it is not materialized.
PENDING_SHAPES = {"rfk_crones_bloodsoaked_leggings": "Crit/Mastery/CDH"}
PENDING_SHAPE_ID = 109
PENDING_SHAPE_STATS = [32, 22, 24]

# The 10 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# The live stock rows, read 2026-12-10 (HANDOFF 1.3): (item level, required level, quality). All Rare.
STOCK_ROWS = {
    6688: (32, 27, 3), 6689: (32, 27, 3), 6690: (34, 29, 3), 6691: (35, 30, 3), 6696: (32, 27, 3),
    6697: (32, 27, 3), 6695: (32, 27, 3), 6693: (36, 27, 3), 6694: (36, 27, 3), 6692: (36, 30, 3),
}
# the stock Flags column: unique-equipped 0x80000 on Swinetusk Shank, Pronged Reaver and Agamaggan's Clutch, 0x40
# (player cast, harmless) on Stygian Bone Amulet: all kept (QUESTIONS G7 A)
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS} | {6691: 0x80000, 6692: 0x80000, 6693: 0x80000, 6695: 0x40}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    6688: ((5, 4), (6, 4), (45, 8), (7, 12)), 6689: ((5, 3), (6, 10), (7, 12)), 6690: ((4, 8), (3, 8), (7, 12)),
    6691: ((6, 7), (7, 7)), 6696: ((3, 4), (7, 7)), 6697: ((6, 3), (5, 6), (45, 2), (7, 9)), 6695: ((6, 9), (7, 7)),
    6693: ((6, 10), (7, 7)), 6694: ((6, 6), (7, 7)), 6692: ((6, 3), (4, 4), (7, 7)),
}
# armor and block of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries
# over by accident)
STOCK_ARMOR = {6688: 83, 6689: 0, 6690: 93, 6691: 0, 6696: 0, 6697: 35, 6695: 0, 6693: 0, 6694: 776, 6692: 0}
STOCK_BLOCK = {6694: 17}
# the stock weapons' speed (ms) and damage range: the speeds stay on every tier; the stock DPS is the report's baseline
STOCK_DELAY = {6689: 3300, 6691: 1500, 6696: 1700, 6692: 2400}
STOCK_DAMAGE = {6689: (61.6077, 114.4143), 6691: (24.15, 44.85), 6696: (24.1451, 44.8409), 6692: (40.2528, 74.7552)}

# One socketed standalone piece per boss that has a new item (the doc names none: designer questions). The first
# socket is red, blue on tank gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge) by the item's
# first secondary.
SOCKETS = {
    "rfk_goreproof_girdle": (B,),        # Agathelos, Plate Tank waist (Dodge first)
    "rfk_razorflanks_thornmail": (R,),   # Charlga, Mail Intellect chest (Crit first)
    "rfk_bloodwarded_vambraces": (R,),   # The Tainted Blood, Plate Intellect wrist (Haste first)
}
BONUS = {"rfk_goreproof_girdle": 2871, "rfk_razorflanks_thornmail": 2874, "rfk_bloodwarded_vambraces": 3267}
TANK_SOCKETS = {"rfk_goreproof_girdle"}
# Two-handers, trinkets, jewelry, relics, shields, held off-hands, ranged weapons, the thrown weapon and the rares'
# lists never carry a socket.
NEVER_SOCKETS = {"rfk_whisperwind_headdress", "rfk_wind_spirit_staff", "rfk_nightstalker_bow", "rfk_batwing_mantle",
                 "rfk_stygian_bone_amulet", "rfk_agamaggans_clutch", "rfk_heart_of_agamaggan",
                 "rfk_kraulthorn_greatsword", "rfk_charlgas_fetish", "rfk_draught_of_the_boar_god",
                 "rfk_clotted_band", "rfk_bloodletters_throwing_knives", "rfk_idol_of_the_raging_boar"}
# Jewelry (ring, neck) carries secondaries only.
JEWELRY = {"rfk_stygian_bone_amulet", "rfk_agamaggans_clutch", "rfk_clotted_band"}
NO_PRIMARY = JEWELRY
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "rfk_goreproof_girdle": 14827, "rfk_boarhide_stompers": 9828, "rfk_agathelos_tusk": 13198,
    "rfk_idol_of_the_raging_boar": 27990, "rfk_crones_bloodsoaked_leggings": 14379,
    "rfk_razorflanks_thornmail": 15518, "rfk_kraulthorn_greatsword": 3197, "rfk_charlgas_fetish": 1992,
    "rfk_draught_of_the_boar_god": 1404, "rfk_clotted_band": 11970, "rfk_bloodwarded_vambraces": 9972,
    "rfk_oozeslick_cloak": 9831, "rfk_bloodletters_throwing_knives": 29009,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: the bow has no ammo.
EXTRA_COLUMNS = {"rfk_nightstalker_bow": {"ammo_type": 0}}
# The multipliers a declaration sets: the caster dagger and the bow below level 60 take the 60-100 cells on every tier
# (the bucket-step check refuses the 1-59 cell's step to Heroic: 1.51x for the bow).
DECLARED_MULTS = {"rfk_swinetusk_shank": 0.445, "rfk_nightstalker_bow": 0.405}
# The thrown weapon keeps the baseline DPS on every tier (the Blackrock Spire fix pass).
DECLARED_EXTRA_DPS = {"rfk_bloodletters_throwing_knives": 0.0}

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system), against the stock DPS of the
# four alters (Wind Spirit Staff 26.7, Swinetusk Shank 23.0, Nightstalker Bow 20.3, Pronged Reaver 24.0). The three new
# weapons have no stock row. Measured 2026-12-10 with the cells lock as it stood.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "rfk_wind_spirit_staff": (22.89, 57.14),
    "rfk_swinetusk_shank": (22.95, 48.00),
    "rfk_nightstalker_bow": (22.89, 57.14),
    "rfk_pronged_reaver": (24.00, 47.95),
    "rfk_agathelos_tusk": (22.95, 47.95),
    "rfk_kraulthorn_greatsword": (33.11, 61.11),
    "rfk_bloodletters_throwing_knives": (28.97, 57.14),
}
WEAPONS = set(BUILT_DPS)

# Effect item. key -> the item spell's trigger (razorfen_kraul_effects.py: the item spell, never the burn it casts). The
# list effects' slice of the `razorfen_kraul_items` reservation is 218660-218689.
EFFECT_KEYS = {"rfk_draught_of_the_boar_god": SpellTrigger.USE}
EFFECT_SPELL_SLICE = range(218660, 218690)
# Blood of the Boar God 218664 (the Use); its burn 218665 is cast by the script, never named by an item
EFFECT_SPELLS = {"rfk_draught_of_the_boar_god": 218664}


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


class RazorfenKraulWarrensItemsTest(unittest.TestCase):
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
        self.assertEqual(len(self.decls), 23)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 10)
        self.assertEqual(len(self.decls) - len(bases), 13)  # thirteen new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("rfk_") and not key.startswith(("rfk_hm_", "rfkq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared in the HANDOFF table's order: Halmgar, Agathelos, the Blind Hunter, Charlga, The Tainted Blood
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)
        # the two rares have no new item (their lists are stock alters only)
        self.assertEqual({k for k, (b, s, _) in LIST.items() if b in (HALMGAR, HUNTER) and s is None}, set())

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 23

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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree on all 44 rows (16 alters, 28 adds: G8
        A), and this file's 23 rows equal this file's tables (names, boss, call, type, slot, stats; the Draught's
        primary is G3 A's Intellect). The docs/ checkout is a nested private repo and may be absent (CI): a skip."""
        main = DOCS_DIR / "dungeons" / "razorfen-kraul-rework.md"
        copy = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/razorfen-kraul-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the hub doc: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        parsed, copied = {}, {}
        for table, start in ((parsed, (main, r"^### Loot list", r"^\*\*Hard mode")),
                             (copied, (copy, r"^### Razorfen Kraul\s*$", r"^\*\*Hard mode"))):
            for cells in _table(*start, 6):
                boss, item, call, kind, slot, stats = cells[:6]
                table[item.strip("*")] = (boss, call, kind, slot, _short(stats))
        self.assertEqual(parsed, copied)  # the two docs agree on every row
        self.assertEqual(len(parsed), 44)
        self.assertEqual(sorted(call for _, call, *_ in parsed.values()).count("Alter"), 16)  # G8 A: 16 and 28
        self.assertEqual(sorted(call for _, call, *_ in parsed.values()).count("Add"), 28)
        mine = {name: row for name, row in parsed.items() if row[0] in DOC_BOSS}
        self.assertEqual(set(mine), set(by_name))
        self.assertEqual(len(parsed) - len(mine), 21)  # the trunk's rows
        self.assertTrue({row[0] for name, row in parsed.items() if name not in mine} <= set(TRUNK_BOSSES))
        for name, (boss, call, kind, slot, stats) in mine.items():
            key = by_name[name]
            self.assertEqual(DOC_BOSS[boss], LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            allowed = DOC_STATS_ALLOWED.get(key, (set(LIST[key][2].split()),))
            self.assertIn(stats, allowed, key)
            self.assertIn(set(LIST[key][2].split()), allowed, key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. Heart of Agamaggan stays a shield and Pronged Reaver a one-hand axe."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
            if key in RELIC_SUBCLASS:
                self.assertEqual(got, (4, RELIC_SUBCLASS[key], 28), key)
        self.assertEqual(int(self.rows[6694]["InventoryType"]), 14)  # stays a shield (an Intellect caster shield)
        self.assertEqual(int(self.rows[6692]["InventoryType"]), 13)  # a one-hand axe
        self.assertEqual(int(self.rows[6691]["InventoryType"]), 13)  # a one-hand dagger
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
        self.assertEqual(len(set(NAMES.values())), 23)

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
            self.assertEqual(int(row["block"]), STOCK_BLOCK.get(decl.base, 0), key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """A new item takes the highest stock item level of its boss's list (Agathelos 35, Charlga 36); required level
        the item level - 5, Charlga's included (her stock rows need only 27 and 30, as Mutanus's did). The Tainted
        Blood has no stock item: G1 A, 34 / 29 (Overlord Ramtusk's, the nearest stocked boss on the route)."""
        for boss in (AGATHELOS, CHARLGA):
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == boss and s is not None]
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertEqual({s for _, (b, s, _) in LIST.items() if b == TAINTED}, {None})  # no stock item
        self.assertEqual(_boss_levels(TAINTED), (34, 29))
        self.assertEqual(_boss_levels(AGATHELOS), (35, 30))
        self.assertEqual(_boss_levels(CHARLGA), (36, 31))
        # Agathelos's stock rows follow "required = level - 5"; Charlga's do not (27 / 27 / 30 at level 36)
        for key, (boss, stock, _) in LIST.items():
            if stock is not None and boss in (AGATHELOS, HALMGAR, HUNTER):
                self.assertEqual(STOCK_ROWS[stock][1], STOCK_ROWS[stock][0] - 5, key)
        self.assertEqual({STOCK_ROWS[s][1] for _, (b, s, _) in LIST.items() if b == CHARLGA and s is not None},
                         {27, 30})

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
        # The Tainted Blood's four (G1 A) and Charlga's five adds
        for key, (boss, stock, _) in LIST.items():
            if boss == TAINTED and key in self.built:
                row = self.built[key]["normal"].row
                self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"])), (34, 29), key)

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        """Every shape the list names exists in the catalog, except Crit/Mastery/CDH (shape 109, Crone's Bloodsoaked
        Leggings), which the integration work package adds in rev_razorfen_kraul_gear_shapes.sql: until it lands only
        that declaration is unresolvable, and once it is there it is shape 109 with stats Crit, Mastery, CDH."""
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
        want = {"Haste/Mastery/Proc": 95, "Crit/Haste/Mastery": 42, "Dodge/Mastery": 59, "Dodge/Versatility": 87,
                "Mastery/CDH": 84, "Haste/CDH": 38, "Versatility/Proc": 85}
        for name, shape_id in want.items():
            self.assertEqual(self.shapes[name]["shape_id"], shape_id, name)
        self.assertEqual(self.decls["rfk_ferine_leggings"].secondary, "Haste/Mastery/Proc")  # trio 95
        self.assertEqual(self.decls["rfk_razorflanks_thornmail"].secondary, "Crit/Haste/Mastery")  # trio 42
        self.assertEqual(self.decls["rfk_goreproof_girdle"].secondary, "Dodge/Mastery")  # tank, shape 59
        self.assertEqual(self.decls["rfk_boarhide_stompers"].secondary, "Dodge/Versatility")  # Leather Tank, shape 87
        self.assertEqual(self.decls["rfk_clotted_band"].secondary, "Mastery/CDH")  # shape 84

    def test_secondary_counts(self):
        """The list's secondary split: four items with one secondary (the dagger, the fist weapon, the trinket and the
        thrown weapon), sixteen with two and three with three (Ferine Leggings, the leggings, the Thornmail)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 4, 2: 16, 3: 3})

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
        # the Draught is a healer trinket with a primary: Intellect (G3 A), not the list's Spirit
        self.assertEqual(self.decls["rfk_draught_of_the_boar_god"].primary, "Intellect (Solo)")

    def test_tank_pieces(self):
        """Dodge goes on tank gear only (Goreproof Girdle on Strength plate, Boarhide Stompers the Leather Tank on
        Agility); no Parry or Block is on this list; the Intellect shield and the Intellect mail are caster pieces."""
        tank = set()
        for key, decl in self.decls.items():
            self.assertNotRegex(decl.secondary, r"Parry|Block", key)
            if re.search(r"Dodge", decl.secondary):
                tank.add(key)
        self.assertEqual(tank, {"rfk_goreproof_girdle", "rfk_boarhide_stompers"})
        self.assertEqual(self.decls["rfk_goreproof_girdle"].primary, "Strength (Solo)")
        self.assertEqual(self.decls["rfk_boarhide_stompers"].primary, "Agility (Solo)")
        self.assertEqual(self.decls["rfk_heart_of_agamaggan"].primary, "Intellect (Solo)")  # the caster shield
        self.assertEqual(self.decls["rfk_razorflanks_thornmail"].primary, "Intellect (Solo)")  # Intellect on mail
        self.assertEqual(self.decls["rfk_bloodwarded_vambraces"].primary, "Intellect (Solo)")  # Intellect on plate

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, relics, jewelry, trinkets, shields, ranged
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1],
                                 ("Two-hand", "Off-hand", "Relic", "Ranged", "Trinket", "Finger", "Neck"), key)
        # exactly one socketed piece per boss that has a new item; the two rares carry none
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
        self.assertEqual(per_boss, {AGATHELOS: 1, CHARLGA: 1, TAINTED: 1})
        for key, sockets in SOCKETS.items():  # the tank piece is blue, the damage and healing pieces red
            self.assertEqual(sockets, (B,) if key in TANK_SOCKETS else (R,), key)
        # the bonus is the item's first secondary's enchant (Dodge 2871, Crit 2874, Haste 3267)
        self.assertEqual(self.decls["rfk_goreproof_girdle"].secondary.split("/")[0], "Dodge")
        self.assertEqual(self.decls["rfk_razorflanks_thornmail"].secondary.split("/")[0], "Crit")
        self.assertEqual(self.decls["rfk_bloodwarded_vambraces"].secondary.split("/")[0], "Haste")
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
        declaration sets are Bind on Pickup (every new item) and the Nightstalker Bow's no ammo. The stock flags of G7 A
        and the zero item set are not declared (the stock row's stay)."""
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

    def test_the_stock_flags_are_kept(self):
        """G7 A: the stock unique-equipped flag (0x80000) of Swinetusk Shank, Pronged Reaver and Agamaggan's Clutch and
        the amulet's Flags 64 stay on the Normal row and every minted tier; no limit category comes with them (a
        Normal and a Heroic copy can still be worn together), and no other item of the list carries the unique flag."""
        for key in ("rfk_swinetusk_shank", "rfk_pronged_reaver", "rfk_agamaggans_clutch"):
            decl = self.decls[key]
            self.assertIsNone(decl.unique_equip, key)
            self.assertIsNone(decl.spells, key)
            for tier, built in self.built[key].items():
                self.assertTrue(int(built.row["Flags"]) & 0x80000, f"{key} {tier}")
                self.assertEqual(int(built.row["ItemLimitCategory"]), 0, f"{key} {tier}")
        for tier, built in self.built["rfk_stygian_bone_amulet"].items():
            self.assertTrue(int(built.row["Flags"]) & 0x40, tier)
            self.assertFalse(int(built.row["Flags"]) & 0x80000, tier)
        for key, tiers in self.built.items():
            if key not in ("rfk_swinetusk_shank", "rfk_pronged_reaver", "rfk_agamaggans_clutch"):
                for tier, built in tiers.items():
                    self.assertFalse(int(built.row["Flags"]) & 0x80000, f"{key} {tier}")
        for key in ("rfk_swinetusk_shank", "rfk_pronged_reaver", "rfk_agamaggans_clutch"):
            self.assertFalse(self.decls[key].unique_equip)

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix, no class restriction and no
        item set (the tracker: no sets)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                for column in RESISTANCES:
                    self.assertEqual(int(built.row.get(column) or 0), 0, f"{key} {tier} {column}")
                self.assertEqual(int(built.row.get("RandomProperty") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row.get("RandomSuffix") or 0), 0, f"{key} {tier}")
                self.assertEqual(int(built.row["AllowableClass"]), -1, f"{key} {tier}")  # no class restriction
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertAlmostEqual(float(built.breakdown["set_discount"]), 1.0, msg=f"{key} {tier}")

    def test_ranged_weapons_have_no_ammo(self):
        """The Nightstalker Bow declares ammo_type NO_AMMO and every tier keeps it; the thrown weapon has no ammo (its
        donor's ammo column is 0 and nothing sets one); no other item carries an ammo type."""
        self.assertEqual({k for k, t in TYPES.items() if t[1] == "Ranged"},
                         {"rfk_nightstalker_bow", "rfk_bloodletters_throwing_knives"})
        self.assertEqual(dict(self.decls["rfk_nightstalker_bow"].columns).get("ammo_type"), 0)
        self.assertNotIn("ammo_type", dict(self.decls["rfk_bloodletters_throwing_knives"].columns))
        self.assertEqual(int(self.rows[self.decls["rfk_bloodletters_throwing_knives"].like].get("ammo_type") or 0), 0)
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row.get("ammo_type") or 0), 0, f"{key} {tier}")

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        self.assertEqual({k: d.extra_dps for k, d in self.decls.items() if d.extra_dps is not None},
                         DECLARED_EXTRA_DPS)
        # the caster dagger (InventoryType 13, a Spirit primary) takes the 60-100 physical cell on every tier
        dagger = self.decls["rfk_swinetusk_shank"]
        self.assertEqual(int(self.rows[dagger.base]["InventoryType"]), 13)
        self.assertEqual(dagger.primary, "Spirit (Solo)")
        for tier, built in self.built["rfk_swinetusk_shank"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.445, tier)
        # the bow (InventoryType 15) takes the 60-100 bow cell on every tier
        for tier, built in self.built["rfk_nightstalker_bow"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.405, tier)
        # the thrown weapon keeps the baseline DPS: without it Heroic would read 2 Agility and 2 Mastery
        knives = self.built["rfk_bloodletters_throwing_knives"]
        for tier in ("heroic", "empowered_1", "empowered_2", "empowered_3"):
            self.assertGreaterEqual(knives[tier].stats["Agi"], 7, tier)
            self.assertGreaterEqual(knives[tier].stats["Mastery"], 7, tier)
        # no other weapon, shield or off-hand declares one: the staff, the one-hand axe, the fist weapon, the sword,
        # the shield and the held off-hand keep the cells the bucket-step check accepts
        for key in ("rfk_wind_spirit_staff", "rfk_pronged_reaver", "rfk_agathelos_tusk", "rfk_kraulthorn_greatsword",
                    "rfk_heart_of_agamaggan", "rfk_charlgas_fetish"):
            self.assertIsNone(self.decls[key].budget_mult, key)
            self.assertIsNone(self.decls[key].extra_dps, key)

    def test_role_cells_are_frozen(self):
        """Every weapon-tier role cell this list reads is in the cells lock already (no new line for INT to append) and
        no caster weapon fell back to the live physical cell."""
        self.assertEqual(self.cells.physical.fallbacks, {})
        self.assertEqual(self.cells.appended, {})

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock row's or the donor's, the Heroic
        tier reads more than the Normal one, none is zero, and the built DPS is pinned (against the stock DPS the four
        alters have today: 26.7, 23.0, 20.3, 24.0)."""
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
        # within the report's tolerance (the staff reads lower: the caster two-hand cell)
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
        """The alters' dead stat lines (Spell Power, Spirit on a ring, flat Strength on leather and the like) are not on
        any built row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key, wanted in (("rfk_whisperwind_headdress", {"Spi", "Crit", "Haste"}),  # Intellect, Spell Power go
                            ("rfk_wind_spirit_staff", {"Spi", "Mastery", "Crit"}),  # Intellect goes
                            ("rfk_ferine_leggings", {"Agi", "Haste", "Mastery", "Proc"}),  # Strength goes
                            ("rfk_batwing_mantle", {"Spi", "Haste", "Mastery"}),  # Intellect, Spell Power go
                            ("rfk_stygian_bone_amulet", {"Vers", "Proc"}),  # Spirit goes
                            ("rfk_agamaggans_clutch", {"Crit", "Mastery"}),  # Spirit goes
                            ("rfk_heart_of_agamaggan", {"Int", "Haste", "CDH"}),  # Spirit goes: a caster shield
                            ("rfk_pronged_reaver", {"Str", "Mastery", "Vers"})):  # Spirit goes
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), wanted, f"{key} {tier}")
        for tier in TIERS:
            self.assertNotIn("Str", self.built["rfk_ferine_leggings"][tier].stats, tier)
            self.assertNotIn("Spi", self.built["rfk_heart_of_agamaggan"][tier].stats, tier)
            self.assertNotIn("Int", self.built["rfk_whisperwind_headdress"][tier].stats, tier)
            self.assertNotIn("Int", self.built["rfk_wind_spirit_staff"][tier].stats, tier)
            self.assertNotIn("Int", self.built["rfk_batwing_mantle"][tier].stats, tier)

    # --- the stock spell slots, the effect ------------------------------------------------------------------------

    def test_no_stock_spell_slot(self):
        """None of the ten stock rows has a spell slot, so nothing is absorbed or kept: no minted tier of an alter has
        one either (no `absorbed_spell_slots` on any tier)."""
        if not self.written:
            for entry in STOCK_ENTRIES:
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)
        for key, decl in self.decls.items():
            if decl.base is None or key not in self.built:
                continue
            self.assertIsNone(decl.spells, key)
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 0, f"{key} {tier}")
                self.assertFalse(any(int(built.row[f"spellid_{n}"]) for n in range(1, 6)), f"{key} {tier}")

    def test_the_new_effect(self):
        """Draught of the Boar God declares `spells=` naming the Use spell of razorfen_kraul_effects.py (Blood of the
        Boar God 218664) in the list slice 218660-218689, a percent buff so one spell for every tier (no `scale`, no
        copies), the item spell of its family (never the burn 218665 the script casts), every tier's row carrying
        exactly that one spell on slot 1 (spelltrigger 0, the spell's own cooldown)."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, EFFECT_SPELLS[key], key)
            self.assertEqual(spell.cooldown, -1, key)  # the spell's own 2 min
            self.assertIsNone(spell.scale, key)  # a percent: one spell for every tier (G9 A)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in razorfen_kraul_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertNotEqual(spell.spell_id, 218665, key)  # never the burn
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        # no other declaration of this list writes its own spells
        for key, decl in self.decls.items():
            if key not in EFFECT_KEYS:
                self.assertIsNone(decl.spells, key)
        # the Draught is not one of the trunk's two effect items' spells
        taken = {s.spell_id for d in self.others if d.spells for s in d.spells}
        self.assertNotIn(218664, taken)

    def test_the_effect_discount_and_limit_category(self):
        """The one effect item pays 0.7 of its budget on every tier and wants a shared unique-equipped limit category
        (the write run mints it): nobody else does (the three stock-flag items keep their stock flag instead)."""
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

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it); every item carries
        Stamina. Crone's Bloodsoaked Leggings joins once shape 109 exists."""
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
        stock item of the doc's type, never another declaration's donor or stock entry (the trunk's included: the
        registry holds every file) nor a crafted set look donor (`lib/crafting_sets_data.py`); the visuals are
        unverified offline. Stats only: the donor's Equip spell is not copied (a new item copies the look columns, not
        spells)."""
        self.assertEqual(len(DONORS), 13)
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
        self.assertEqual(len(set(DONORS.values())), 13)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & STOCK_ENTRIES)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)


if __name__ == "__main__":
    unittest.main()
