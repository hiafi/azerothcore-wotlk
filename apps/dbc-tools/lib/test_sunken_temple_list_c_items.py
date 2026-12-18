"""
The Sunken Temple list C items (gear stage STG-LIST-C: the Shade of Eranikus, the six Defenders, the Spawn of Hakkar):
source/items/sunken_temple_list_c.py.

Checks:
  - the list: 18 items on the dungeon ladder, keys `sunk_` (the hard mode items are `sunk_hm_`, the quest rewards
    `sunkq_`, other files; this test selects its own keys, never a prefix, because lists A and B share it), one
    declaration per stock entry (15 `base=` items, 3 new), the bosses' counts (the Shade 8, the Defenders 8, the Spawn
    of Hakkar 2), declared boss by boss in the HANDOFF table's order;
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/sunken-temple-rework.md
    ## Loot names for it (Stamina is everywhere, so it is left out); when the nested docs repo is present (set
    SUNKEN_TEMPLE_GEAR_DOCS_DIR to the docs root, the test appends `dungeons/` itself) the hub's list and the loot copy
    docs/dungeons/dungeon-loot-vanilla.md "### Sunken Temple" are parsed: the two agree row for row (51 rows, 39 alters
    and 12 adds, per boss 4/5/4/7/10/8/3/8/2) and this file's 18 rows equal this file's tables (names, boss, call,
    type, slot, stats);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one; no alter changes its slot;
  - the Normal level of every item: a new item takes its boss's highest stock item level and the required level the
    item level - 5 (the Shade 56 / 51, G30 A; the Defenders 52 / 47); a stock item keeps its stock level and required
    level (pinned from a live read, 2026-12-18, before the write run); Normal is Rare (Dragon's Call, a stock Epic, is
    lowered to Rare, G7 A), Heroic 66 Epic up (66 / 76 / 86 / 96), Bind on Pickup on every tier;
  - every shape the list names exists, except the one INT adds (shape 113 Haste/Versatility/Proc, G29 A: Dragon's
    Call), which is built with a stand-in shape until then;
  - jewelry and the generic trinket carry secondaries only, the socket pick, new items Bind on Pickup with a look, the
    alter columns (B28: FlagsExtra 0, AllowableRace -1 and AllowableClass -1 on every tier; RandomProperty 0 on every
    tier of the seven rows that carry one; the stock Flags kept, G26 A), the weapons' speed and DPS against stock (the
    G5 lift on the Rod of Corrosion, capped at its Heroic tier);
  - the effects: Dragon's Call and Shed Scale of the Dreamer name their spell of sunken_temple_effects.py on every
    tier, pay the 0.7 discount and have a shared unique-equipped limit category; Dragon's Call's stock whelp slot is
    replaced and the stock spell untouched; the four stock Equips (Horns, Crest, Breastplate, Slitherscale Boots) fold
    into the budget;
  - the stock stat lines the alters remove;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more;
  - the look donors: right class, subclass and slot, free in every other declaration (lists A and B, the hard mode
    list and the whole tree), not one of this stage's own 39 stock entries, not a crafted-set look, not one of the two
    BWL ids on the T2 donor checklist, not a stock Molten Core drop (a live read) and (when the docs are present) not
    named in the Molten Core or T1 raid designs.

Every check passes before and after the write run (RB-109, HANDOFF section 4): stock values (levels, stats, flags,
spell slots, bonding, class mask, random property, resistances) are pinned only while no lock line holds one of this
list's keys; names exclude this list's own minted entries; no probe id and no lock tail is read.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunken_temple_list_c_items.py
"""

from __future__ import annotations

import dataclasses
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

DOCS_DIR = Path(os.environ.get("SUNKEN_TEMPLE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC_DUNGEONS = DOCS_DIR / "dungeons"
R = Socket.RED

SHADE, DEFENDERS, SPAWN = "Shade of Eranikus", "The six Defenders", "Spawn of Hakkar (rare)"
BOSS_COUNT = {SHADE: 8, DEFENDERS: 8, SPAWN: 2}
BOSS_ORDER = [SHADE, DEFENDERS, SPAWN]
# The Normal item level of a new item per boss: the highest stock item level of the boss's list (live item_template
# 2026-12-18; G30 A: the Shade's 1% epic Dragon's Call 57 / 52 is not read), required level the item level - 5. The
# Spawn of Hakkar has no new item. A change is one line in source/items/sunken_temple_list_c.py and one here.
BOSS_LEVEL = {SHADE: 56, DEFENDERS: 52}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "sunk_dire_nail": (SHADE, 10828, "Agi Haste Proc"),
    "sunk_the_dragons_eye": (SHADE, 10829, "Haste Vers"),
    "sunk_horns_of_eranikus": (SHADE, 10833, "Int Crit CDH"),
    "sunk_crest_of_supremacy": (SHADE, 10835, "Int Vers Mastery"),
    "sunk_rod_of_corrosion": (SHADE, 10836, "Int Haste"),
    "sunk_tooth_of_eranikus": (SHADE, 10837, "Str Crit Haste"),
    "sunk_dragons_call": (SHADE, 10847, "Str Haste Vers Proc"),
    "sunk_shed_scale_of_the_dreamer": (SHADE, None, "Dodge Vers"),
    "sunk_atalai_spaulders": (DEFENDERS, 10783, "Agi Crit Vers"),
    "sunk_atalai_breastplate": (DEFENDERS, 10784, "Agi Haste Mastery"),
    "sunk_atalai_leggings": (DEFENDERS, 10785, "Agi Mastery"),
    "sunk_atalai_boots": (DEFENDERS, 10786, "Int Haste Vers"),
    "sunk_atalai_gloves": (DEFENDERS, 10787, "Spi Crit CDH"),
    "sunk_atalai_wardens_gauntlets": (DEFENDERS, None, "Int Haste CDH"),
    "sunk_atalai_wardens_hide_belt": (DEFENDERS, None, "Agi Dodge Vers Mastery"),
    "sunk_atalai_girdle": (DEFENDERS, 10788, "Str Dodge Parry Mastery"),
    "sunk_slitherscale_boots": (SPAWN, 10801, "Int Vers"),
    "sunk_wingveil_cloak": (SPAWN, 10802, "Spi Haste"),
}
NAMES = {
    "sunk_dire_nail": "Dire Nail",
    "sunk_the_dragons_eye": "The Dragon's Eye",
    "sunk_horns_of_eranikus": "Horns of Eranikus",
    "sunk_crest_of_supremacy": "Crest of Supremacy",
    "sunk_rod_of_corrosion": "Rod of Corrosion",
    "sunk_tooth_of_eranikus": "Tooth of Eranikus",
    "sunk_dragons_call": "Dragon's Call",
    "sunk_shed_scale_of_the_dreamer": "Shed Scale of the Dreamer",
    "sunk_atalai_spaulders": "Atal'ai Spaulders",
    "sunk_atalai_breastplate": "Atal'ai Breastplate",
    "sunk_atalai_leggings": "Atal'ai Leggings",
    "sunk_atalai_boots": "Atal'ai Boots",
    "sunk_atalai_gloves": "Atal'ai Gloves",
    "sunk_atalai_wardens_gauntlets": "Atal'ai Warden's Gauntlets",
    "sunk_atalai_wardens_hide_belt": "Atal'ai Warden's Hide Belt",
    "sunk_atalai_girdle": "Atal'ai Girdle",
    "sunk_slitherscale_boots": "Slitherscale Boots",
    "sunk_wingveil_cloak": "Wingveil Cloak",
}
# The doc's (Type, Slot) cells per item (the hub doc's spelling).
TYPES = {
    "sunk_dire_nail": ("Dagger", "One-hand"),
    "sunk_the_dragons_eye": ("Neck", "Neck"),
    "sunk_horns_of_eranikus": ("Mail", "Head"),
    "sunk_crest_of_supremacy": ("Shield", "Off-hand"),
    "sunk_rod_of_corrosion": ("Wand", "Ranged"),
    "sunk_tooth_of_eranikus": ("Axe", "One-hand"),
    "sunk_dragons_call": ("Sword", "One-hand"),
    "sunk_shed_scale_of_the_dreamer": ("Trinket", "Trinket"),
    "sunk_atalai_spaulders": ("Leather", "Shoulder"),
    "sunk_atalai_breastplate": ("Mail", "Chest"),
    "sunk_atalai_leggings": ("Leather", "Legs"),
    "sunk_atalai_boots": ("Mail", "Feet"),
    "sunk_atalai_gloves": ("Cloth", "Hands"),
    "sunk_atalai_wardens_gauntlets": ("Plate", "Hands"),
    "sunk_atalai_wardens_hide_belt": ("Leather", "Waist"),
    "sunk_atalai_girdle": ("Plate", "Waist"),
    "sunk_slitherscale_boots": ("Leather", "Feet"),
    "sunk_wingveil_cloak": ("Cloak", "Back"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Dagger", "One-hand"): {(2, 15, 13)}, ("Neck", "Neck"): {(4, 0, 2)}, ("Mail", "Head"): {(4, 3, 1)},
    ("Shield", "Off-hand"): {(4, 6, 14)}, ("Wand", "Ranged"): {(2, 19, 26)}, ("Axe", "One-hand"): {(2, 0, 13)},
    ("Sword", "One-hand"): {(2, 7, 13)}, ("Trinket", "Trinket"): {(4, 0, 12)}, ("Leather", "Shoulder"): {(4, 2, 3)},
    ("Mail", "Chest"): {(4, 3, 5)}, ("Leather", "Legs"): {(4, 2, 7)}, ("Mail", "Feet"): {(4, 3, 8)},
    ("Cloth", "Hands"): {(4, 1, 10)}, ("Plate", "Hands"): {(4, 4, 10)}, ("Leather", "Waist"): {(4, 2, 6)},
    ("Plate", "Waist"): {(4, 4, 6)}, ("Leather", "Feet"): {(4, 2, 8)}, ("Cloak", "Back"): {(4, 1, 16)},
}
# The hub doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Shade of Eranikus": SHADE, "The six Defenders": DEFENDERS, "Spawn of Hakkar (rare)": SPAWN}
# Every boss of the 51-row list, with its row count (HANDOFF section 1 item 8).
DOC_BOSS_COUNTS = {"Dreamscythe": 4, "Weaver": 5, "Morphaz and Hazzas": 4, "Jammal'an and Ogom": 7,
                   "Avatar of Hakkar": 10, "Shade of Eranikus": 8, "Atal'alarion": 3, "The six Defenders": 8,
                   "Spawn of Hakkar (rare)": 2}
# Lists A and B's bosses (the other 33 rows of the 51-row table).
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

# The one declaration whose shape does not exist yet (G29 A): INT adds shape 113 (Haste/Versatility/Proc, kind 1, Even,
# stats Haste 36, Versatility 23, Proc 33, no rule) in rev_sunken_temple_gear_shapes.sql. Until then Dragon's Call is
# built with the stand-in shape Haste/Versatility (the same stats minus Proc Chance): weapon DPS, levels, columns, the
# effect and the limit category are all checked, the Proc Chance line is expected only once the real shape exists.
PENDING_SHAPES = {"sunk_dragons_call": "Haste/Versatility/Proc"}
PENDING_STAND_IN = {"sunk_dragons_call": "Haste/Versatility"}
PENDING_SHAPE_ID = 113
PENDING_SHAPE_STATS = [36, 23, 33]

# The 15 stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# This stage's own 39 stock entries (list A's 11, list B's 13 and this list's 15): never a look donor (HANDOFF 3.4 rule
# d).
ALL_STOCK_39 = STOCK_ENTRIES | {12243, 10797, 12465, 10796, 12466, 10795, 12463, 12464, 10798, 10799, 10800,
                                10806, 10807, 10808, 10803, 10804, 10805, 10838, 10842, 10843, 10844, 10845, 10846,
                                12462}
# The two BWL ids on the T2 donor checklist (HANDOFF 3.4 rule b): never a donor.
BWL_DONORS = {19339, 19342}
# The live stock rows, read 2026-12-18 (HANDOFF 1.3): (item level, required level, quality). 14 are Rare, Dragon's Call
# is a stock Epic.
STOCK_ROWS = {10828: (56, 50, 3), 10829: (56, 50, 3), 10833: (56, 50, 3), 10835: (56, 50, 3), 10836: (56, 50, 3),
              10837: (56, 50, 3), 10847: (57, 52, 4), 10783: (52, 47, 3), 10784: (52, 47, 3), 10785: (52, 47, 3),
              10786: (52, 47, 3), 10787: (52, 47, 3), 10788: (52, 47, 3), 10801: (52, 47, 3), 10802: (52, 47, 3)}
# The stock Flags column (G26 A: kept): Dire Nail 524288 (unique-equipped), all others 0. FlagsExtra 0, AllowableRace
# -1 and AllowableClass -1 on all 15 (B28).
STOCK_FLAGS = {entry: 0 for entry in STOCK_ROWS} | {10828: 524288}
# RandomProperty on seven of the rows (G31 A): every declaration takes RandomProperty=0.
STOCK_RANDOM_PROPERTY = {10828: 5315, 10783: 1163, 10784: 512, 10785: 573, 10786: 846, 10787: 722, 10788: 951}
RANDOM_PROPERTY_KEYS = {"sunk_dire_nail", "sunk_atalai_spaulders", "sunk_atalai_breastplate", "sunk_atalai_leggings",
                        "sunk_atalai_boots", "sunk_atalai_gloves", "sunk_atalai_girdle"}
# The live stock rows' stat lines (stat type, value) before the alters: the dead stats the shapes replace.
STOCK_STATS = {
    10828: ((7, 5),),                        # Stamina 5 (no primary)
    10829: ((6, 8), (45, 10), (7, 8)),       # Spirit 8, Spell Power 10, Stamina 8
    10833: ((5, 31), (7, 14)),               # Intellect 31, Stamina 14
    10835: ((5, 11), (7, 8)),                # Intellect 11, Stamina 8
    10836: ((7, 8),),                        # Stamina 8 (and a crit line of value 0)
    10837: ((4, 7), (31, 11), (7, 8)),       # Strength 7, Hit rating 11, Stamina 8
    10847: (),                               # no stat line, no Stamina
    10783: (),                               # no stat line, no Stamina
    10784: (),                               # no stat line, no Stamina
    10785: ((7, 17),),                       # Stamina 17
    10786: ((7, 11),),                       # Stamina 11
    10787: ((45, 26), (7, 11)),              # Spell Power 26, Stamina 11
    10788: ((7, 11),),                       # Stamina 11
    10801: ((45, 18), (5, 7), (7, 11)),      # Spell Power 18, Intellect 7, Stamina 11
    10802: ((6, 9), (45, 8), (7, 8)),        # Spirit 9, Spell Power 8, Stamina 8
}
# armor of the stock rows (the budget replaces them on every tier; pinned to show nothing stock carries over by
# accident) and the shield's block value
STOCK_ARMOR = {10828: 0, 10829: 0, 10833: 271, 10835: 1930, 10836: 0, 10837: 0, 10847: 0, 10783: 193, 10784: 311,
               10785: 132, 10786: 214, 10787: 47, 10788: 308, 10801: 103, 10802: 37}
STOCK_BLOCK = {10835: 35}
# The stock weapons (delay ms, min, max, damage type) and their DPS, the report's baseline: Dire Nail 36.67, Rod of
# Corrosion 52.77 (Nature), Tooth of Eranikus 37.08, Dragon's Call 41.40.
STOCK_WEAPONS = {10828: (1500, 38.0, 72.0, 0), 10836: (1300, 48.0207, 89.1813, 3), 10837: (2400, 62.2944, 115.69, 0),
                 10847: (2500, 72.0, 135.0, 0)}
STOCK_DPS = {entry: (low + high) / 2 / (delay / 1000) for entry, (delay, low, high, _) in STOCK_WEAPONS.items()}
# The stock spell slots (live 2026-12-18): entry -> (spell id, trigger, procs a minute). Dragon's Call's whelp is
# dropped by the alter (the rebuilt spell takes its slot); the four Equip stat spells fold into the budget; the stock
# spells stay untouched (each is shared with other stock items).
STOCK_PROC_SLOTS = {10847: (13049, 2, 0.8)}
STOCK_EQUIP_SLOTS = {10833: (21628, 1, 0.0), 10835: (21362, 1, 0.0), 10784: (9332, 1, 0.0), 10801: (18379, 1, 0.0)}
STOCK_EQUIP_SLOTS_BY_KEY = {"sunk_horns_of_eranikus", "sunk_crest_of_supremacy", "sunk_atalai_breastplate",
                            "sunk_slitherscale_boots"}

# One socketed standalone piece per boss on an add (the doc names none: designer questions, G24 A); the Shade's one add
# is a trinket and the Spawn has no add. The first socket is red on damage and healing gear; the bonuses are stock +4
# ratings (2874 Crit, 3267 Haste, 2871 Dodge) by the item's first secondary.
SOCKETS = {
    "sunk_atalai_wardens_gauntlets": (R,),   # the Defenders, Plate Intellect hands (Haste first)
}
BONUS = {"sunk_atalai_wardens_gauntlets": 3267}
# The stock +4 enchant by the first secondary (Mastery, Haste, CDH take Haste; Versatility and Proc take Crit).
BONUS_BY_FIRST = {"Crit": 2874, "Haste": 3267, "Mastery": 3267, "CDH": 3267, "Vers": 2874, "Proc": 2874,
                  "Dodge": 2871, "Parry": 2871}
# Jewelry (the neck) and the generic trinket carry secondaries only.
JEWELRY = {"sunk_the_dragons_eye"}
NO_PRIMARY = JEWELRY | {"sunk_shed_scale_of_the_dreamer"}
# Two-handers, trinkets, jewelry, shields, ranged weapons and the alters never carry a socket.
NEVER_SOCKETS = {key for key in LIST if key not in SOCKETS}
# The new look donors (verified live by test_look_donors): key -> entry.
DONORS = {
    "sunk_shed_scale_of_the_dreamer": 37562, "sunk_atalai_wardens_gauntlets": 13071,
    "sunk_atalai_wardens_hide_belt": 13118,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item: the seven rows with a
# random property take RandomProperty=0.
EXTRA_COLUMNS: dict[str, dict] = {key: {"RandomProperty": 0} for key in RANDOM_PROPERTY_KEYS}
# The doc's extra Stamina on the Leather Tank waist (a quarter more than the tier's baseline).
EXTRA_STAMINA = {"sunk_atalai_wardens_hide_belt": 0.25}
# The unbuilt designs' docs (HANDOFF 3.4 rule b): no donor is named in them. The Sunken Temple design itself names no
# donor: its own list is this stage's.
UNBUILT_DESIGN_DOCS = ("molten-core-rework.md", "molten-core-lucifron-rework.md", "molten-core-magmadar-rework.md",
                       "molten-core-garr-rework.md", "molten-core-gehennas-rework.md",
                       "molten-core-baron-geddon-rework.md", "molten-core-shazzrah-rework.md",
                       "molten-core-stock-inventory.md", "raid-loot-t1.md", "raid-sets-t1.md")

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# The Rod of Corrosion's Normal DPS fraction (G5 A): the wand cell cuts the item level 56 Rare baseline (46.19) by 20%
# to 36.96, 30% under the stock 10836 (48.02-89.18 at 1.3 s = 52.77), and the stock DPS already tops the Heroic tier's
# wand cell (45.71), so the lift is capped there: -1.5% of the baseline is 45.50, a hair under the Heroic tier.
ROD_NORMAL_DPS = -0.015
TIER_EXTRA_DPS = {"sunk_rod_of_corrosion": (("normal", ROD_NORMAL_DPS),)}

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system), measured 2026-12-18 with the
# cells lock as it stood. A literal, never the live row: after the write run the live rows carry the built damage
# (RB-109). Against stock (36.67, 52.77, 37.08, 41.40) only the Rod of Corrosion is more than 10% under (G5 A: lifted
# to the cap, 45.50 against a Heroic 45.71); the other three Normal tiers are within 10%, so no lift is declared.
BUILT_DPS: dict[str, tuple[float, float]] = {
    "sunk_dire_nail": (36.92, 47.95),
    "sunk_rod_of_corrosion": (45.50, 45.71),
    "sunk_tooth_of_eranikus": (36.92, 47.95),
    "sunk_dragons_call": (37.59, 47.95),
}
WEAPONS = set(BUILT_DPS)

# Effect items. key -> the item spell's trigger (sunken_temple_effects.py: the item spell of the family, never a payout
# or a helper spell). The list effects' slice of the `sunken_temple_items` reservation is 223100-223139.
EFFECT_KEYS: dict[str, SpellTrigger] = {
    "sunk_dragons_call": SpellTrigger.ON_EQUIP,
    "sunk_shed_scale_of_the_dreamer": SpellTrigger.USE,
}
# The item spell of each effect (see STG-FX-EFFECTS-READY.txt).
EFFECT_SPELLS = {"sunk_dragons_call": 223112, "sunk_shed_scale_of_the_dreamer": 223116}
EFFECT_SPELL_SLICE = range(223100, 223140)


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


class SunkenTempleListCItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in LIST}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.shapes = _shape_catalog()
        # The declaration whose shape does not exist yet is built with its stand-in shape (see PENDING_SHAPES).
        cls.resolvable = {}
        for key, decl in cls.decls.items():
            if key in PENDING_SHAPES and PENDING_SHAPES[key] not in cls.shapes:
                decl = dataclasses.replace(decl, secondary=PENDING_STAND_IN[key])
            cls.resolvable[key] = decl
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.resolvable)
        # every other declaration of source/items (all files), for the one-owner and donor checks (a variable `like=`
        # or `base=` would slip past a grep of the source text): lists A and B and the hard mode list included
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    def _stand_in(self, key: str) -> bool:
        """True when `key` is built with a stand-in shape (its real shape is not in the catalog yet)."""
        return key in PENDING_SHAPES and PENDING_SHAPES[key] not in self.shapes

    def _wanted_stats(self, key: str) -> set[str]:
        """The short stat names the built rows of `key` carry (a stand-in shape lacks Proc Chance)."""
        wanted = set(LIST[key][2].split())
        if self._stand_in(key):
            wanted.discard("Proc")
        return wanted

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 18)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 15)
        self.assertEqual(len(self.decls) - len(bases), 3)  # three new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertTrue(key.startswith("sunk_") and not key.startswith(("sunk_hm_", "sunkq_")), key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # declared boss by boss in the HANDOFF table's order (the Shade, the Defenders, the Spawn)
        self.assertEqual(list(self.decls), list(LIST))
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b], BOSS_ORDER)

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertFalse({d.key for d in self.others} & set(LIST))
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 18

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
        """The hub doc's list and the dungeon-loot copy, parsed: the two agree on all 51 rows (39 alters, 12 adds; per
        boss 4/5/4/7/10/8/3/8/2), and this file's 18 rows equal this file's tables (names, boss, call, type, slot,
        stats). The docs/ checkout is a nested private repo and may be absent (CI): a skip."""
        main = DOC_DUNGEONS / "sunken-temple-rework.md"
        copy = DOC_DUNGEONS / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/sunken-temple-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        parsed, copied = {}, {}
        # the hub: Boss | Item | Call | Type | Slot | Stats (the new items are bold)
        for cells in _table(main, r"^### Loot list", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            parsed[item.strip("*")] = (boss, call, kind, slot, _short(stats))
        # the loot copy: the same columns
        for cells in _table(copy, r"^### Sunken Temple\s*$", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
            copied[item.strip("*")] = (boss, call, kind, slot, _short(stats))
        self.assertEqual(parsed, copied)  # the two docs agree on every row
        self.assertEqual(len(parsed), 51)
        calls = [call for _, call, *_ in parsed.values()]
        self.assertEqual((calls.count("Alter"), calls.count("Add")), (39, 12))
        per_boss = {}
        for boss, *_ in parsed.values():
            per_boss[boss] = per_boss.get(boss, 0) + 1
        self.assertEqual(per_boss, DOC_BOSS_COUNTS)
        mine = {name: row for name, row in parsed.items() if row[0] in DOC_BOSS}
        self.assertEqual(set(mine), set(by_name))
        self.assertEqual(len(parsed) - len(mine), 33)  # lists A and B's rows
        self.assertTrue({row[0] for name, row in parsed.items() if name not in mine} <= OTHER_BOSSES)
        for name, (boss, call, kind, slot, stats) in mine.items():
            key = by_name[name]
            self.assertEqual(DOC_BOSS[boss], LIST[key][0], key)
            self.assertEqual(call == "Alter", LIST[key][1] is not None, key)
            self.assertEqual((kind, slot), TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type, and
        no declaration overrides one. No alter changes its slot: the wand stays ranged (26), the Crest a shield (14),
        the one-handers 13, the neck 2, the Girdle a Plate waist (6)."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)
        for key, inv in (("sunk_dire_nail", 13), ("sunk_the_dragons_eye", 2), ("sunk_horns_of_eranikus", 1),
                         ("sunk_crest_of_supremacy", 14), ("sunk_rod_of_corrosion", 26),
                         ("sunk_tooth_of_eranikus", 13), ("sunk_dragons_call", 13),
                         ("sunk_shed_scale_of_the_dreamer", 12), ("sunk_atalai_spaulders", 3),
                         ("sunk_atalai_breastplate", 5), ("sunk_atalai_leggings", 7), ("sunk_atalai_boots", 8),
                         ("sunk_atalai_gloves", 10), ("sunk_atalai_wardens_gauntlets", 10),
                         ("sunk_atalai_wardens_hide_belt", 6), ("sunk_atalai_girdle", 6),
                         ("sunk_slitherscale_boots", 8), ("sunk_wingveil_cloak", 16)):
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["InventoryType"]), inv, f"{key} {tier}")
        if not self.written:
            for entry, (cls, sub, inv) in ((10828, (2, 15, 13)), (10829, (4, 0, 2)), (10833, (4, 3, 1)),
                                           (10835, (4, 6, 14)), (10836, (2, 19, 26)), (10837, (2, 0, 13)),
                                           (10847, (2, 7, 13)), (10783, (4, 2, 3)), (10784, (4, 3, 5)),
                                           (10785, (4, 2, 7)), (10786, (4, 3, 8)), (10787, (4, 1, 10)),
                                           (10788, (4, 4, 6)), (10801, (4, 2, 8)), (10802, (4, 1, 16))):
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
        self.assertEqual(len(set(NAMES.values())), 18)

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
        """A stock item keeps its stock level and required level, so no declaration sets a level; the 14 Rare stock
        rows are Rare already, Dragon's Call (a stock Epic) is lowered to Rare on Normal (G7 A, `quality=RARE`); all
        15 are Bind on Pickup with no set, no limit category and no faction or class bit (B28), and the stock Flags are
        kept (G26 A). Pinned from the live rows before the write run only (the write run rewrites them)."""
        self.assertEqual(set(STOCK_ROWS), STOCK_ENTRIES)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            level, required, quality = STOCK_ROWS[decl.base]
            self.assertIsNone(decl.ilvl, key)
            self.assertIsNone(decl.required_level, key)
            self.assertEqual(decl.quality, Quality.RARE if quality == 4 else None, key)  # only the stock Epic is set
            self.assertEqual(decl.overrides, (), key)
            if self.written:
                continue  # the write run rewrote the live rows
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"]), int(row["Quality"])),
                             (level, required, quality), key)
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["RandomProperty"]), STOCK_RANDOM_PROPERTY.get(decl.base, 0), key)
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
        """A new item takes the highest stock item level of its boss's Rare list (the Shade 56, G30 A; the Defenders
        52); required level the item level - 5. The Shade's list leaves out its 1% epic (57 / 52). Every boss of this
        list that has an add has stock items."""
        for boss in BOSS_LEVEL:
            own = [STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items()
                   if b == boss and s is not None and STOCK_ROWS[s][2] == 3]
            self.assertTrue(own, boss)
            self.assertEqual(BOSS_LEVEL[boss], max(own), boss)
        self.assertEqual(max(STOCK_ROWS[s][0] for _, (b, s, _) in LIST.items() if b == SHADE and s is not None), 57)
        self.assertEqual(_boss_levels(SHADE), (56, 51))
        self.assertEqual(_boss_levels(DEFENDERS), (52, 47))
        # the Defenders' stock rows are 52 / 47: the adds take them as they are
        self.assertEqual({STOCK_ROWS[s][1] for b, s, _ in LIST.values() if b == DEFENDERS and s is not None}, {47})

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
        """Every shape the list names exists in the catalog, except Haste/Versatility/Proc (shape 113, Dragon's Call),
        which INT adds in rev_sunken_temple_gear_shapes.sql (G29 A): until it lands only that declaration is
        unresolvable (built with its stand-in here), and once it is there it is shape 113 with stats Haste,
        Versatility, Proc."""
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
            else:
                self.assertIn(PENDING_STAND_IN[key], self.shapes)  # the stand-in is a live shape
        # the shapes the list names that must stay exactly as they are
        want = {"Haste/Proc": 40, "Haste/Versatility": 35, "Crit/CDH": 37, "Mastery/Versatility": 36,
                "Haste (Solo)": 26, "Crit/Haste": 29, "Crit/Versatility": 32, "Haste/Mastery": 33,
                "Mastery (Solo)": None, "Haste/CDH": 38, "Dodge/Mastery/Versatility": 111,
                "Dodge/Parry/Mastery": 100, "Dodge/Versatility (Any)": 98, "Versatility (Solo)": 28}
        for name, shape_id in want.items():
            self.assertIn(name, self.shapes, name)
            if shape_id is not None:
                self.assertEqual(self.shapes[name]["shape_id"], shape_id, name)

    def test_secondary_counts(self):
        """The list's secondary split: five items with one secondary (Leggings, Slitherscale Boots, Wingveil Cloak, the
        Rod and ... see below), the rest with two or three."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        self.assertEqual(sorted(by_count[1]), sorted(("sunk_rod_of_corrosion", "sunk_atalai_leggings",
                                                      "sunk_slitherscale_boots", "sunk_wingveil_cloak")))
        self.assertEqual(sorted(by_count[3]), sorted(("sunk_dragons_call", "sunk_atalai_wardens_hide_belt",
                                                      "sunk_atalai_girdle")))
        self.assertEqual({n: len(v) for n, v in by_count.items()}, {1: 4, 2: 11, 3: 3})

    def test_jewelry_and_the_primary_less_trinket(self):
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            if key in JEWELRY:
                self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
            self.assertEqual(TYPES[key][1] in ("Finger", "Neck"), key in JEWELRY, key)
        # the tank trinket takes the rule-free "Any" pair (a Dodge shape with no primary to match)
        self.assertEqual(self.decls["sunk_shed_scale_of_the_dreamer"].secondary, "Dodge/Versatility (Any)")

    def test_tank_pieces(self):
        """Dodge, Parry go on tank gear only: the Girdle (Plate Tank: Strength, Dodge, Parry, Mastery), the Hide Belt
        (Leather Tank: Agility, Dodge, Versatility, Mastery, extra Stamina) and the tank trinket (Dodge, Versatility).
        No Block on this list; no Strength on leather or mail, no Agility on plate, no Spirit on mail or plate."""
        tank = set()
        for key, decl in self.decls.items():
            self.assertNotRegex(decl.secondary, r"Block", key)
            if re.search(r"Dodge|Parry", decl.secondary):
                tank.add(key)
        self.assertEqual(tank, {"sunk_atalai_girdle", "sunk_atalai_wardens_hide_belt",
                                "sunk_shed_scale_of_the_dreamer"})
        self.assertEqual(self.decls["sunk_atalai_girdle"].primary, "Strength (Solo)")
        self.assertEqual(self.decls["sunk_atalai_wardens_hide_belt"].primary, "Agility (Solo)")
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, EXTRA_STAMINA)
        for key, primary in (("sunk_dire_nail", "Agility (Solo)"), ("sunk_horns_of_eranikus", "Intellect (Solo)"),
                             ("sunk_crest_of_supremacy", "Intellect (Solo)"),
                             ("sunk_rod_of_corrosion", "Intellect (Solo)"),
                             ("sunk_tooth_of_eranikus", "Strength (Solo)"), ("sunk_dragons_call", "Strength (Solo)"),
                             ("sunk_atalai_spaulders", "Agility (Solo)"), ("sunk_atalai_breastplate", "Agility (Solo)"),
                             ("sunk_atalai_leggings", "Agility (Solo)"), ("sunk_atalai_boots", "Intellect (Solo)"),
                             ("sunk_atalai_gloves", "Spirit (Solo)"), ("sunk_atalai_wardens_gauntlets",
                                                                       "Intellect (Solo)"),
                             ("sunk_slitherscale_boots", "Intellect (Solo)"), ("sunk_wingveil_cloak", "Spirit (Solo)")):
            self.assertEqual(self.decls[key].primary, primary, key)

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in NEVER_SOCKETS:
            self.assertIsNone(self.decls[key].sockets, key)  # two-handers, trinkets, jewelry, shields, wands, alters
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
        self.assertEqual(per_boss, {DEFENDERS: 1})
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
        are Bind on Pickup on every new item and RandomProperty=0 on the seven rows that carry a random property
        (G31 A). No declaration sets a Flags, FlagsExtra or AllowableRace (B28; G26 A: the stock Flags stay)."""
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
        self.assertEqual({k for k, d in self.decls.items() if "RandomProperty" in dict(d.columns)},
                         RANDOM_PROPERTY_KEYS)
        self.assertEqual({k for k in RANDOM_PROPERTY_KEYS}, {k for k, (_, s, _) in LIST.items()
                                                             if s in STOCK_RANDOM_PROPERTY})
        self.assertEqual({k: d.keep_spells for k, d in self.decls.items() if d.keep_spells}, {})  # nothing is kept

    def test_cleared_columns_are_built(self):
        """Every tier of every item carries no resistance, no random property or suffix (RandomProperty 0 on every
        tier of the seven rows that had one), no class restriction, no item set (the tracker: no sets), the stock Flags
        (G26 A: Dire Nail 524288 on every tier, the Heroic flag 0x8 on the Heroic tier only) and B28: FlagsExtra 0 and
        AllowableRace -1."""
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

    def test_the_wand_keeps_its_nature_damage(self):
        """The Rod of Corrosion stays a wand (a ranged slot, subclass 19) and keeps its Nature damage type and speed on
        every tier; no declaration sets an ammo type, and none of the list's rows has one."""
        for tier, built in self.built["sunk_rod_of_corrosion"].items():
            self.assertEqual(int(built.row["dmg_type1"]), 3, tier)  # Nature
            self.assertEqual(int(built.row["delay"]), 1300, tier)
            self.assertEqual(int(built.row["subclass"]), 19, tier)
        for key, decl in self.decls.items():
            self.assertNotIn("ammo_type", dict(decl.columns), key)
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                self.assertEqual(int(built.row.get("ammo_type") or 0), 0, f"{key} {tier}")

    def test_declared_multipliers(self):
        """No Intellect one-hander is on this list, so no weapon multiplier is declared; the bucket-step check accepted
        every weapon, the shield and the wand on the live role cells. G5 A: only the Rod of Corrosion's Normal tier is
        more than 10% under its stock DPS, so it alone declares `tier_extra_dps` (capped at its Heroic tier)."""
        self.assertEqual({k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}, {})
        self.assertEqual({k: d.extra_dps for k, d in self.decls.items() if d.extra_dps is not None}, {})
        self.assertEqual({k: d.free_dps for k, d in self.decls.items() if d.free_dps}, {})
        self.assertEqual({k: d.tier_extra_dps for k, d in self.decls.items() if d.tier_extra_dps}, TIER_EXTRA_DPS)

    def test_role_cells_are_frozen(self):
        """Every weapon-tier role cell this list reads is in the cells lock already (no new line for INT to append) and
        no weapon fell back to the live physical cell."""
        self.assertEqual(self.cells.physical.fallbacks, {})
        self.assertEqual(self.cells.appended, {})

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_weapon_dps(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock row's, the Heroic tier reads more
        than the Normal one (the Rod's lifted Normal tier at most equal to it, G5 A: never above the item's own Heroic
        tier), none is zero, the built DPS is pinned, and no Normal tier is more than 10% under its stock DPS except
        the Rod's (30% under, lifted to the cap: a finding in the report). The stock rows are pinned before the write
        run only."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(weapons, WEAPONS)
        for key in weapons:
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                self.assertAlmostEqual(built.dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(built.dps, 0, key)
            if key == "sunk_rod_of_corrosion":
                self.assertLessEqual(normal.dps, heroic.dps, key)  # the lift is capped at the Heroic tier
                self.assertLess(normal.dps, 0.9 * STOCK_DPS[decl.base], key)  # still a finding: the stock tops the cell
            else:
                self.assertGreater(heroic.dps, normal.dps, key)
                self.assertGreaterEqual(normal.dps, 0.9 * STOCK_DPS[decl.base], f"{key}: G5 would lift the Normal tier")
            self.assertEqual(int(normal.row["delay"]), STOCK_WEAPONS[decl.base][0], key)
            self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
            self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["dmg_type1"]), STOCK_WEAPONS[decl.base][3], f"{key} {tier}")
        if not self.written:
            for entry, (delay, low, high, damage_type) in STOCK_WEAPONS.items():
                row = self.rows[entry]
                self.assertEqual(int(row["delay"]), delay, entry)
                self.assertAlmostEqual(float(row["dmg_min1"]), low, places=2, msg=entry)
                self.assertAlmostEqual(float(row["dmg_max1"]), high, places=2, msg=entry)
                self.assertEqual(int(row["dmg_type1"]), damage_type, entry)
        # armor, jewelry, trinkets and the shield carry no weapon fields
        for key in set(self.built) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_shield(self):
        """The Crest stays a shield: armor and block on every tier (the stock block 35 and armor 1930 on the Normal
        tier)."""
        for tier, built in self.built["sunk_crest_of_supremacy"].items():
            self.assertGreater(int(built.row["armor"]), 0, tier)
            self.assertGreater(int(built.row["block"]), 0, tier)
        self.assertEqual(int(self.built["sunk_crest_of_supremacy"]["normal"].row["block"]), 35)
        self.assertEqual(int(self.built["sunk_crest_of_supremacy"]["normal"].row["armor"]), 1930)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Hit, spell power, the wrong primaries, Spirit on a neck) are not on any built
        row: each built row carries exactly the new shapes' stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(sorted(got), sorted(lines), entry)
        for key in LIST:
            for tier in TIERS:
                self.assertEqual(set(self.built[key][tier].stats), self._wanted_stats(key), f"{key} {tier}")
        for tier in TIERS:
            for key in ("sunk_the_dragons_eye",):
                self.assertNotIn("Spi", self.built[key][tier].stats, tier)  # Spirit and spell power go
            self.assertNotIn("Hit", self.built["sunk_tooth_of_eranikus"][tier].stats, tier)
            self.assertNotIn("Int", self.built["sunk_the_dragons_eye"][tier].stats, tier)
        # the stock rows with no Stamina line (Dragon's Call, Spaulders, Breastplate) carry it on every built tier
        for key in ("sunk_dragons_call", "sunk_atalai_spaulders", "sunk_atalai_breastplate", "sunk_dire_nail"):
            for tier, built in self.built[key].items():
                stamina = [int(built.row[f"stat_value{n}"]) for n in range(1, 11)
                           if int(built.row[f"stat_type{n}"]) == 7]
                self.assertTrue(stamina and stamina[0] > 0, f"{key} {tier}")

    # --- the stock spell slots, the effects -----------------------------------------------------------------------

    def test_the_new_effects(self):
        """The two effect items declare `spells=` naming a `scale="budget"` spell of sunken_temple_effects.py, in the
        list effects' slice 223100-223139, the item spell of its family (never a payout or a helper), every tier's row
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
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in sunken_temple_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"])), (spell.spell_id, int(trigger)),
                                 f"{key} {tier}")
                self.assertEqual(float(row["spellppmRate_1"]), 0.0, f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({EFFECT_SPELLS[k] for k in EFFECT_KEYS}), len(EFFECT_KEYS))  # different spells
        # no other tier row of the list has a spell slot (nothing is kept; the four stock Equips are absorbed)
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

    def test_the_rebuilt_whelp_replaces_the_stock_slot(self):
        """Dragon's Call (whelp 13049, 0.8 procs a minute) loses its stock Chance on hit slot and takes the rebuilt
        spell in its place on every tier; the stock spell is never edited (the live row is pinned before the write run,
        and 13049 is no spell this repo declares)."""
        spell_ids = {int(e["id"]) for e in self.reg.spells}
        key, entry = "sunk_dragons_call", 10847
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
        """The four stock Equip stat spells (21628 mana per 5 sec on Horns of Eranikus, 21362 mana per 5 sec on the
        Crest, 9332 attack power on the Breastplate, 18379 mana per 5 sec on Slitherscale Boots) fold into the budget
        (`absorbed_spell_slots`, the default; the doc lists stats only), so every minted tier has the slot cleared (the
        stock entry, the Normal tier, keeps it in the database and the server clears it at boot), no declaration keeps
        or owns them, and the stock spells (each shared with other stock items) stay untouched."""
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
                    self.assertLessEqual(int(built.row["spellcooldown_1"]), 0, f"{key} {tier}")  # the Crest's 90 s goes
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 1, f"{key} {tier}")
        if not self.written:
            for entry, (spell, trigger, ppm) in STOCK_EQUIP_SLOTS.items():
                row = self.rows[entry]
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"])),
                                 (spell, trigger, ppm), entry)
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), entry)
            # the other alters have no spell slot (an empty trigger-1 slot on Tooth of Eranikus is harmless)
            for entry in STOCK_ENTRIES - set(STOCK_PROC_SLOTS) - set(STOCK_EQUIP_SLOTS):
                row = self.rows[entry]
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(1, 6)), entry)
        # the other alters have nothing to absorb or replace
        for key in set(self.decls) - STOCK_EQUIP_SLOTS_BY_KEY - set(EFFECT_KEYS):
            for tier, built in self.built.get(key, {}).items():
                self.assertEqual(int(built.plan["itemization"].get("absorbed_spell_slots", 0)), 0, f"{key} {tier}")

    def test_the_effect_discount_and_limit_category(self):
        """The two effect items pay 0.7 of their budget on every tier (Dragon's Call its role cell times 0.7) and want
        a shared unique-equipped limit category (the write run mints it): nobody else does (G26 A: no wearer carries
        two Dragon's Calls, of any tiers)."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECT_KEYS))
        for key in EFFECT_KEYS:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if key == "sunk_dragons_call":  # the weapon's role cell (1.0 on the physical one-hand) times 0.7
                    self.assertAlmostEqual(mult, 0.7 * self.role_cell_mult(key, tier), places=4, msg=f"{key} {tier}")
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

    def role_cell_mult(self, key: str, tier: str) -> float:
        """The budget multiplier the same weapon takes without the effect discount (a probe of the same declaration
        without its spell): the role cell's own, read from the materialized plan of an effect-free sibling, the Dire
        Nail (the same one-hand physical cell)."""
        sibling = float(self.built["sunk_dire_nail"][tier].plan["itemization"]["budget_mult"])
        return sibling

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it); every item carries
        Stamina. Dragon's Call is checked with its stand-in shape until shape 113 exists."""
        assert_shape_stats_on_every_tier(self, self.resolvable)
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
            for stat, value in tiers["normal"].stats.items():
                self.assertGreaterEqual(tiers["heroic"].stats[stat], value, f"{key} {stat}")
            for lower, upper in zip(TIERS[1:], TIERS[2:]):
                for stat, value in tiers[lower].stats.items():
                    self.assertGreaterEqual(tiers[upper].stats[stat], value, f"{key} {upper} {stat}")

    # --- look donors ----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay): a
        stock item of the doc's type, never another declaration's donor or stock entry (lists A and B and the hard mode
        list included: the registry holds every file), one of this stage's own 39 stock entries (rule d), one of the
        two BWL ids on the T2 donor checklist, a crafted set look donor (`lib/crafting_sets_data.py`) nor a donor an
        unbuilt design names (rule b; the docs, when present). Stats only: the donor's Equip spell is not copied (a new
        item copies the look columns, not spells). Rule c (a stock boss drop of Molten Core) is a live read, in the
        report."""
        self.assertEqual(len(DONORS), 3)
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
        self.assertEqual(len(set(DONORS.values())), 3)  # no donor shared inside the list
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & ALL_STOCK_39)  # rule d: none of this stage's own stock entries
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
        # the three look donors are not in any quest reward lock line either (those alters own their entry)
        lock = (TOOL_ROOT / "source" / "items" / "quest_rewards.lock").read_text(encoding="utf-8")
        locked = {int(m.group(1)) for m in re.finditer(r"^(\d+)\s", lock, flags=re.M)}
        self.assertFalse(set(DONORS.values()) & locked)


if __name__ == "__main__":
    unittest.main()
