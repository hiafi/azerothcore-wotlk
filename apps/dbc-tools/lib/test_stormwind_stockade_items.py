"""
The Stormwind Stockade boss list items (wave 5 dungeon items): source/items/stormwind_stockade.py.

Checks:
  - the list: 34 items on the dungeon ladder, keys `stockade_` (the hard mode items are `stockade_hm_`, another file),
    one declaration per stock entry (4 `base=` items, 30 new), the bosses' counts (Targorr the Dread 6, Bruegal
    Ironknuckle 3, Dextren Ward 6, Kam Deepfury 6, Hamhock 6, Bazil Thredd 7);
  - the doc's stats: each item's primary and secondaries are exactly the stats docs/dungeons/stormwind-stockade-
    rework.md ## Loot "Loot list" names for it (Stamina is everywhere, so it is left out), and the counts the doc's
    script check prints (Crit 16, Haste 11, Mastery 10, Versatility 8, Proc Chance 13, Parry 3, Dodge 1, Block 1;
    Strength 8, Agility 11, Intellect 7, Spirit 5); when the nested docs repo is present (set STOCKADE_GEAR_DOCS_DIR
    to a docs/ checkout to run it from a worktree), the dungeon doc's table and the loot copy docs/dungeons/dungeon-
    loot-vanilla.md "### Stormwind Stockade" are parsed and compared with this file's tables (names, boss, call, type,
    slot, stats): the two docs agree;
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names, and no declaration overrides one;
  - the Normal level of every item: a new item takes its boss's level (QUESTIONS G1 A: 27 on all five bosses with
    new items; Kam's own stock level is 27) and required level the item level - 5; a stock item keeps its stock
    level, quality and binding (pinned from a live read, 2026-12-05); Normal is Rare, Heroic 66 Epic up (66 / 76 / 86
    / 96), Bind on Pickup on every tier;
  - every shape the list names exists, apart from the one pending shape the integration adds;
  - jewelry carries secondaries only, the socket picks (trinkets, jewelry, two-handers, the shield and the thrown
    weapon never; Normal tiers never), new items Bind on Pickup with a look, the cleared and kept stock columns, the
    declared multipliers, the no-ammo ranged weapons;
  - the effects: the five new ones (Token of the Reprieve, Morbent's Last Draught, Thandol Span Charge, Thredd's Last
    Smoke Bomb, Prison Shank) name a `scale="budget"` spell of stormwind_stockade_effects.py in the right trigger and
    cooldown on every tier, Iron Knuckles keep their stock Pummel 13491, every effect item pays the 0.7 discount and
    these six (and only these) want a shared unique-equipped limit category;
  - the weapons: the DPS of each weapon on both tiers against the stock rows (the four alters) and the frozen role
    cells;
  - the materialized rows: every doc stat has a point on every tier, no dead stat, the Heroic tier reads more.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_items.py
"""

from __future__ import annotations

import os
import re
import sys
import unittest
from dataclasses import dataclass
from pathlib import Path
from unittest import mock

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl.items import NULL_PRIMARY_SHAPE, Quality, Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

DOCS_DIR = Path(os.environ.get("STOCKADE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
R, B = Socket.RED, Socket.BLUE

TARGORR, BRUEGAL, DEXTREN, KAM, HAMHOCK, BAZIL = "Targorr", "Bruegal", "Dextren", "Kam", "Hamhock", "Bazil"
BOSS_COUNT = {TARGORR: 6, BRUEGAL: 3, DEXTREN: 6, KAM: 6, HAMHOCK: 6, BAZIL: 7}
# The Normal item level of a new item per boss (QUESTIONS G1 A, the default built, not yet ruled by the user): the
# dungeon's top stock level on the four bosses with no stock item (the Ragefire Chasm "one dungeon level" precedent),
# which is Kam's own stock level, the highest stock item level among the stock items that stay on his boss (the
# Gnomeregan G1 B rule). Bruegal's three stock items keep 26 / 21 and he gets no new item. Required level is the item
# level - 5. G1 B / C would change TARGORR, DEXTREN, HAMHOCK and BAZIL in source/items/stormwind_stockade.py and here.
BOSS_LEVEL = {TARGORR: 27, DEXTREN: 27, KAM: 27, HAMHOCK: 27, BAZIL: 27}
REQUIRED_GAP = 5

# key -> (boss, stock entry or None for a new item, the doc's stats in the doc's order).
LIST = {
    "stockade_the_last_word": (TARGORR, None, "Str Crit Proc Mastery"),
    "stockade_executioners_hood": (TARGORR, None, "Agi Crit Haste"),
    "stockade_chopping_block_legplates": (TARGORR, None, "Str Parry Mastery"),
    "stockade_death_row_shackles": (TARGORR, None, "Int Crit Proc"),
    "stockade_condemned_mans_cord": (TARGORR, None, "Int Crit Vers"),
    "stockade_token_of_the_reprieve": (TARGORR, None, "Int Crit"),
    "stockade_jimmied_handcuffs": (BRUEGAL, 3228, "Agi Haste Proc"),
    "stockade_prison_shank": (BRUEGAL, 2941, "Agi Crit"),
    "stockade_iron_knuckles": (BRUEGAL, 2942, "Agi Proc"),
    "stockade_gravedust_vestments": (DEXTREN, None, "Spi Haste Mastery"),
    "stockade_corpse_handlers_gloves": (DEXTREN, None, "Spi Crit Mastery"),
    "stockade_gnawed_greaves": (DEXTREN, None, "Str Crit Haste"),
    "stockade_wards_powder_pipe": (DEXTREN, None, "Int Mastery"),
    "stockade_risen_inmates_manacle": (DEXTREN, None, "Haste Proc"),
    "stockade_morbents_last_draught": (DEXTREN, None, "Int Haste"),
    "stockade_kams_walking_stick": (KAM, 2280, "Spi Haste Vers"),
    "stockade_dark_iron_riot_shield": (KAM, None, "Str Block Crit"),
    "stockade_powder_burned_spaulders": (KAM, None, "Str Crit Vers"),
    "stockade_fuse_cord_belt": (KAM, None, "Agi Crit Proc"),
    "stockade_sappers_blast_goggles": (KAM, None, "Agi Mastery Proc"),
    "stockade_thandol_span_charge": (KAM, None, "Agi Proc"),
    "stockade_the_ham_hock": (HAMHOCK, None, "Str Haste Vers"),
    "stockade_stormcallers_knucklebone": (HAMHOCK, None, "Int Crit Proc"),
    "stockade_static_charged_hauberk": (HAMHOCK, None, "Int Crit Proc"),
    "stockade_catchers_gauntlets": (HAMHOCK, None, "Str Dodge Vers"),
    "stockade_tossed_guardsmans_cloak": (HAMHOCK, None, "Str Parry Vers"),
    "stockade_hamhocks_bone_necklace": (HAMHOCK, None, "Haste Proc"),
    "stockade_thredds_riot_blade": (BAZIL, None, "Agi Haste"),
    "stockade_wardens_riot_longbow": (BAZIL, None, "Agi Crit Mastery Haste"),
    "stockade_smoke_filter_cowl": (BAZIL, None, "Spi Crit Vers"),
    "stockade_insurgents_mantle": (BAZIL, None, "Int Mastery Proc"),
    "stockade_stonemasons_leggings": (BAZIL, None, "Agi Mastery Proc Crit"),
    "stockade_thredds_last_smoke_bomb": (BAZIL, None, "Parry Mastery"),
    "stockade_cutthroats_throwing_knives": (BAZIL, None, "Agi Vers"),
}
NAMES = {
    "stockade_the_last_word": "The Last Word",
    "stockade_executioners_hood": "Executioner's Hood",
    "stockade_chopping_block_legplates": "Chopping Block Legplates",
    "stockade_death_row_shackles": "Death Row Shackles",
    "stockade_condemned_mans_cord": "Condemned Man's Cord",
    "stockade_token_of_the_reprieve": "Token of the Reprieve",
    "stockade_jimmied_handcuffs": "Jimmied Handcuffs",
    "stockade_prison_shank": "Prison Shank",
    "stockade_iron_knuckles": "Iron Knuckles",
    "stockade_gravedust_vestments": "Gravedust Vestments",
    "stockade_corpse_handlers_gloves": "Corpse-handler's Gloves",
    "stockade_gnawed_greaves": "Gnawed Greaves",
    "stockade_wards_powder_pipe": "Ward's Powder Pipe",
    "stockade_risen_inmates_manacle": "Risen Inmate's Manacle",
    "stockade_morbents_last_draught": "Morbent's Last Draught",
    "stockade_kams_walking_stick": "Kam's Walking Stick",
    "stockade_dark_iron_riot_shield": "Dark Iron Riot Shield",
    "stockade_powder_burned_spaulders": "Powder-burned Spaulders",
    "stockade_fuse_cord_belt": "Fuse-cord Belt",
    "stockade_sappers_blast_goggles": "Sapper's Blast Goggles",
    "stockade_thandol_span_charge": "Thandol Span Charge",
    "stockade_the_ham_hock": "The Ham Hock",
    "stockade_stormcallers_knucklebone": "Stormcaller's Knucklebone",
    "stockade_static_charged_hauberk": "Static-charged Hauberk",
    "stockade_catchers_gauntlets": "Catcher's Gauntlets",
    "stockade_tossed_guardsmans_cloak": "Tossed Guardsman's Cloak",
    "stockade_hamhocks_bone_necklace": "Hamhock's Bone Necklace",
    "stockade_thredds_riot_blade": "Thredd's Riot Blade",
    "stockade_wardens_riot_longbow": "Warden's Riot Longbow",
    "stockade_smoke_filter_cowl": "Smoke-filter Cowl",
    "stockade_insurgents_mantle": "Insurgent's Mantle",
    "stockade_stonemasons_leggings": "Stonemason's Leggings",
    "stockade_thredds_last_smoke_bomb": "Thredd's Last Smoke Bomb",
    "stockade_cutthroats_throwing_knives": "Cutthroat's Throwing Knives",
}
# The doc's (Type, Slot) cells per item (the dungeon doc's spelling).
TYPES = {
    "stockade_the_last_word": ("Axe", "Two-hand"),
    "stockade_executioners_hood": ("Leather", "Head"),
    "stockade_chopping_block_legplates": ("Plate", "Legs"),
    "stockade_death_row_shackles": ("Mail", "Wrist"),
    "stockade_condemned_mans_cord": ("Cloth", "Waist"),
    "stockade_token_of_the_reprieve": ("Trinket", "Trinket"),
    "stockade_jimmied_handcuffs": ("Mail", "Wrist"),
    "stockade_prison_shank": ("Dagger", "One-hand"),
    "stockade_iron_knuckles": ("Fist weapon", "One-hand"),
    "stockade_gravedust_vestments": ("Cloth", "Chest"),
    "stockade_corpse_handlers_gloves": ("Leather", "Hands"),
    "stockade_gnawed_greaves": ("Plate", "Feet"),
    "stockade_wards_powder_pipe": ("Wand", "Ranged"),
    "stockade_risen_inmates_manacle": ("Ring", "Finger"),
    "stockade_morbents_last_draught": ("Trinket", "Trinket"),
    "stockade_kams_walking_stick": ("Staff", "Two-hand"),
    "stockade_dark_iron_riot_shield": ("Shield", "Off-hand"),
    "stockade_powder_burned_spaulders": ("Plate", "Shoulder"),
    "stockade_fuse_cord_belt": ("Leather", "Waist"),
    "stockade_sappers_blast_goggles": ("Mail", "Head"),
    "stockade_thandol_span_charge": ("Trinket", "Trinket"),
    "stockade_the_ham_hock": ("Mace", "Two-hand"),
    "stockade_stormcallers_knucklebone": ("Mace", "One-hand"),
    "stockade_static_charged_hauberk": ("Mail", "Chest"),
    "stockade_catchers_gauntlets": ("Plate", "Hands"),
    "stockade_tossed_guardsmans_cloak": ("Cloak", "Back"),
    "stockade_hamhocks_bone_necklace": ("Neck", "Neck"),
    "stockade_thredds_riot_blade": ("Sword", "One-hand"),
    "stockade_wardens_riot_longbow": ("Bow", "Ranged"),
    "stockade_smoke_filter_cowl": ("Cloth", "Head"),
    "stockade_insurgents_mantle": ("Cloth", "Shoulder"),
    "stockade_stonemasons_leggings": ("Leather", "Legs"),
    "stockade_thredds_last_smoke_bomb": ("Trinket", "Trinket"),
    "stockade_cutthroats_throwing_knives": ("Thrown", "Ranged"),
}
# The doc's (Type, Slot) -> the item_template (class, subclass, InventoryType) triples it allows.
DOC_TYPES = {
    ("Plate", "Legs"): {(4, 4, 7)}, ("Plate", "Feet"): {(4, 4, 8)}, ("Plate", "Shoulder"): {(4, 4, 3)},
    ("Plate", "Hands"): {(4, 4, 10)},
    ("Mail", "Wrist"): {(4, 3, 9)}, ("Mail", "Head"): {(4, 3, 1)}, ("Mail", "Chest"): {(4, 3, 5), (4, 3, 20)},
    ("Leather", "Head"): {(4, 2, 1)}, ("Leather", "Hands"): {(4, 2, 10)}, ("Leather", "Waist"): {(4, 2, 6)},
    ("Leather", "Legs"): {(4, 2, 7)},
    ("Cloth", "Waist"): {(4, 1, 6)}, ("Cloth", "Chest"): {(4, 1, 5), (4, 1, 20)}, ("Cloth", "Head"): {(4, 1, 1)},
    ("Cloth", "Shoulder"): {(4, 1, 3)},
    ("Cloak", "Back"): {(4, 1, 16)}, ("Neck", "Neck"): {(4, 0, 2)}, ("Ring", "Finger"): {(4, 0, 11)},
    ("Trinket", "Trinket"): {(4, 0, 12)}, ("Shield", "Off-hand"): {(4, 6, 14)},
    ("Axe", "Two-hand"): {(2, 1, 17)}, ("Mace", "Two-hand"): {(2, 5, 17)}, ("Staff", "Two-hand"): {(2, 10, 17)},
    ("Mace", "One-hand"): {(2, 4, 13)}, ("Sword", "One-hand"): {(2, 7, 13)}, ("Dagger", "One-hand"): {(2, 15, 13)},
    ("Fist weapon", "One-hand"): {(2, 13, 13)},
    ("Bow", "Ranged"): {(2, 2, 15)}, ("Thrown", "Ranged"): {(2, 16, 25)}, ("Wand", "Ranged"): {(2, 19, 26)},
}
# The dungeon doc's and the loot copy's Boss column spelling -> this file's boss keys (the two docs agree).
DOC_BOSS = {"Targorr the Dread": TARGORR, "Bruegal Ironknuckle (rare)": BRUEGAL, "Dextren Ward": DEXTREN,
            "Kam Deepfury": KAM, "Hamhock": HAMHOCK, "Bazil Thredd": BAZIL}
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
# The doc's script check on the 34 list items (the Loot "Script counts"), and the primary split.
DOC_COVERAGE = {"Crit": 16, "Haste": 11, "Mastery": 10, "Vers": 8, "Proc": 13, "CDH": 0, "Parry": 3, "Dodge": 1,
                "Block": 1, "Str": 8, "Agi": 11, "Int": 8, "Spi": 4}

# The one shape the list needs that does not exist yet: the integration adds it in the pending itemization file. It is
# the rule-free copy of 76 Parry/Mastery (a Strength rule), like 83 Parry/Versatility (Any) and 89 Dodge/Mastery (Any).
PENDING_SHAPES = {"Parry/Mastery (Any)": ("Parry/Versatility (Any)", [14, 22])}
PENDING_USERS = {"Parry/Mastery (Any)": {"stockade_thredds_last_smoke_bomb"}}

# The four stock entries keep their stock row as the Normal tier.
STOCK_ENTRIES = {stock for _, stock, _ in LIST.values() if stock is not None}
# The Normal level (item level, required level) of every stock entry, from the live rows 2026-12-05 (HANDOFF 1.3).
STOCK_LEVELS = {3228: (26, 21), 2941: (26, 21), 2942: (26, 21), 2280: (27, 22)}
# The live stock rows' stat lines (stat type, value): the dead stats the alters remove (Strength on mail, Intellect and
# Spell Power on the staff). The write run rewrites the live rows, so these are checked only before it.
STOCK_STATS = {
    3228: ((4, 6), (7, 6)), 2941: ((3, 4), (7, 6)), 2942: (), 2280: ((5, 5), (45, 7), (7, 11)),
}
# The stock weapons' damage per second from the live rows (min, max, delay): the alters' DPS is the new budget's.
STOCK_DPS = {2941: 16.67, 2942: 16.47, 2280: 22.33}
# Stock spell slots: (slot, spell id, trigger) per entry from the live rows; Iron Knuckles' Pummel is the only one.
STOCK_SPELLS = {3228: (), 2941: (), 2942: ((1, 13491, 2),), 2280: ()}

# One socketed standalone piece per boss with new items (the doc names none: designer question). The first socket is
# red, blue on tank gear; the bonuses are stock +4 ratings (2874 Crit, 3267 Haste, 2871 Dodge). Bruegal holds none.
SOCKETS = {
    "stockade_executioners_hood": (R,),         # Targorr, Leather Agility head
    "stockade_gnawed_greaves": (R,),            # Dextren, Plate Strength feet
    "stockade_powder_burned_spaulders": (R,),   # Kam, Plate Strength shoulder
    "stockade_catchers_gauntlets": (B,),        # Hamhock, Plate Tank hands
    "stockade_smoke_filter_cowl": (R,),         # Bazil, Cloth Spirit head
}
BONUS = {
    "stockade_executioners_hood": 2874, "stockade_gnawed_greaves": 3267, "stockade_powder_burned_spaulders": 2874,
    "stockade_catchers_gauntlets": 2871, "stockade_smoke_filter_cowl": 2874,
}
TANK_SOCKETS = {"stockade_catchers_gauntlets"}
TRINKETS = {"stockade_token_of_the_reprieve", "stockade_morbents_last_draught", "stockade_thandol_span_charge",
            "stockade_thredds_last_smoke_bomb"}
# Jewelry (ring, neck) and the primary-less tank trinket carry secondaries only.
JEWELRY = {"stockade_risen_inmates_manacle", "stockade_hamhocks_bone_necklace"}
NO_PRIMARY = JEWELRY | {"stockade_thredds_last_smoke_bomb"}
# The new look donors (verified live by test_type_and_slot): key -> entry.
DONORS = {
    "stockade_the_last_word": 1680, "stockade_executioners_hood": 1280, "stockade_chopping_block_legplates": 8093,
    "stockade_death_row_shackles": 2421, "stockade_condemned_mans_cord": 3593,
    "stockade_token_of_the_reprieve": 4031, "stockade_gravedust_vestments": 10762,
    "stockade_corpse_handlers_gloves": 10765, "stockade_gnawed_greaves": 14828, "stockade_wards_powder_pipe": 5238,
    "stockade_risen_inmates_manacle": 1980, "stockade_morbents_last_draught": 4030,
    "stockade_dark_iron_riot_shield": 9918, "stockade_powder_burned_spaulders": 14946, "stockade_fuse_cord_belt": 7485,
    "stockade_sappers_blast_goggles": 3891, "stockade_thandol_span_charge": 10577, "stockade_the_ham_hock": 1679,
    "stockade_stormcallers_knucklebone": 10571, "stockade_static_charged_hauberk": 2417,
    "stockade_catchers_gauntlets": 14905, "stockade_tossed_guardsmans_cloak": 8120,
    "stockade_hamhocks_bone_necklace": 6695, "stockade_thredds_riot_blade": 886,
    "stockade_wardens_riot_longbow": 3028, "stockade_smoke_filter_cowl": 5608, "stockade_insurgents_mantle": 6685,
    "stockade_stonemasons_leggings": 1934, "stockade_thredds_last_smoke_bomb": 10720,
    "stockade_cutthroats_throwing_knives": 29010,
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item.
CLEARED = {"stockade_wardens_riot_longbow": {"ammo_type": 0}}
# The two weapons below level 60 that take the 60-100 cell on every tier (a caster main-hand, a bow).
DECLARED_MULTS = {"stockade_stormcallers_knucklebone": 0.445, "stockade_wardens_riot_longbow": 0.405}

# Effect items. key -> the item spell's trigger (0 Use, 1 Equip, 2 Chance on hit) and the spell id the declaration names
# (stormwind_stockade_effects.py: the item spell of each family, never a helper).
EFFECT_KEYS = {
    "stockade_token_of_the_reprieve": SpellTrigger.ON_EQUIP,
    "stockade_prison_shank": SpellTrigger.ON_EQUIP,
    "stockade_morbents_last_draught": SpellTrigger.USE,
    "stockade_thandol_span_charge": SpellTrigger.ON_EQUIP,
    "stockade_thredds_last_smoke_bomb": SpellTrigger.USE,
}
EFFECT_SPELLS = {
    "stockade_token_of_the_reprieve": 216500, "stockade_morbents_last_draught": 216502,
    "stockade_thandol_span_charge": 216503, "stockade_thredds_last_smoke_bomb": 216506,
    "stockade_prison_shank": 216508,
}
# The two Uses carry the doc's 2 min on the spell itself (the item columns keep -1, the spell's own cooldown).
USE_COOLDOWN_MS = 120000
USE_KEYS = {"stockade_morbents_last_draught", "stockade_thredds_last_smoke_bomb"}
KEPT = {"stockade_iron_knuckles": (13491, int(SpellTrigger.CHANCE_ON_HIT), 2.0)}
EFFECT_SPELL_SLICE = range(216500, 216520)
PUMMEL = 13491

TIERS = ("normal", "heroic", "empowered_1", "empowered_2", "empowered_3")
TIER_LEVELS = {"heroic": 66, "empowered_1": 76, "empowered_2": 86, "empowered_3": 96}
DEAD_STATS = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")

# The thrown weapon's Agility reads 2 / 2 / 2 / 1 / 1 over the five tiers: its weapon DPS takes a growing share of the
# budget at the higher steps (the slot-25 cell), so the primary dips by a point from the third empowered step. Reported
# as a designer question (SG-LIST report); the tier check skips this one stat.
WEAPON_PRIMARY_DIPS = {("stockade_cutthroats_throwing_knives", "Agi")}

# A shape stat that rounds to 0 on one tier's thin budget: the longbow's three secondaries at the Normal tier (item
# level 27, the 60-100 bow cell) give Crit and Mastery a point and Haste none (a primary share of 4000 does not fix it).
# Reported as a designer question; every other item and tier has every stat.
THIN_NORMAL = {("stockade_wardens_riot_longbow", "normal"): {"Haste"}}

# Built Normal and Heroic DPS per weapon (the frozen role cells are the ruled system; the weapons read small).
BUILT_DPS: dict[str, tuple[float, float]] = {
    "stockade_the_last_word": (23.43, 61.11),
    "stockade_prison_shank": (16.67, 47.95),
    "stockade_iron_knuckles": (16.67, 47.95),
    "stockade_wards_powder_pipe": (17.76, 45.71),
    "stockade_kams_walking_stick": (22.21, 57.14),
    "stockade_stormcallers_knucklebone": (17.1, 48.0),
    "stockade_the_ham_hock": (23.43, 61.11),
    "stockade_thredds_riot_blade": (17.1, 47.95),
    "stockade_wardens_riot_longbow": (22.21, 57.14),
    "stockade_cutthroats_throwing_knives": (22.21, 64.61),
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
    """{short stat names} of a doc stats cell ("Agility, Crit; gains a bleed proc" -> {Agi, Crit})."""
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


def _with_pending_shapes():
    """`item_variants.load_itemization_tables` as it is, plus the pending shape (PENDING_SHAPES) the catalog does not
    have yet, modeled on an existing rule-free shape with its own stats. After the integration adds it this changes
    nothing."""
    from lib import item_variants  # noqa: PLC0415

    real = item_variants.load_itemization_tables

    def patched():
        tables, catalog = real()
        names = {shape["name"] for shape in catalog.values()}
        for name, (model_name, stats) in PENDING_SHAPES.items():
            if name in names:
                continue
            model = next(shape for shape in catalog.values() if shape["name"] == model_name)
            shape_id = max(catalog) + 1
            catalog[shape_id] = {**model, "shape_id": shape_id, "name": name, "stats": list(stats)}
        return tables, catalog

    return mock.patch.object(item_variants, "load_itemization_tables", patched)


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


class StormwindStockadeItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations
                     if e["id"].startswith("stockade_") and not e["id"].startswith("stockade_hm_")}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        with _with_pending_shapes():
            cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every declaration of source/items (all files), for the one-owner and donor checks (a variable `like=` or
        # `base=` would slip past a grep of the source text)
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if e["id"] not in cls.decls]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 34)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), STOCK_ENTRIES)
        self.assertEqual(len(bases), 4)
        self.assertEqual(len(self.decls) - len(bases), 30)  # 30 new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.ladder.name, "vanilla_dungeon", key)
            self.assertEqual(decl.base, LIST[key][1], key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # the list is declared boss by boss in kill order
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b],
                         [TARGORR, BRUEGAL, DEXTREN, KAM, HAMHOCK, BAZIL])

    def test_nobody_else_owns_these_entries(self):
        """No other declaration owns a stock entry of this list or declares one of its keys."""
        self.assertGreater(len(self.others), 500)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ENTRIES}, "an entry another declaration owns")
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 34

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

    def test_the_doc_coverage_counts(self):
        """The doc's script check on the 34 list items (Loot "Script counts"): Crit 16, Haste 11, Mastery 10,
        Versatility 8, Proc Chance 13, Cooldown Haste 0, Parry 3, Dodge 1, Block 1; Strength 8, Agility 11, Intellect
        8, Spirit 4 (the Token of the Reprieve moved from Spirit to Intellect)."""
        counts = dict.fromkeys(DOC_COVERAGE, 0)
        for _, _, stats in LIST.values():
            for stat in stats.split():
                counts[stat] += 1
        self.assertEqual(counts, DOC_COVERAGE)

    def test_the_doc_tables_when_present(self):
        """The dungeon doc's Loot list and the dungeon-loot copy, parsed: names, boss, call, type, slot and stats equal
        this file's tables, and the two docs agree. The docs/ checkout is a nested private repo and may be absent
        (CI): a skip."""
        main = DOCS_DIR / "dungeons" / "stormwind-stockade-rework.md"
        copy = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/stormwind-stockade-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        # the dungeon doc: Type | Slot | Stats | Item | Boss (the new items are bold)
        parsed = {}
        for cells in _table(main, r"^### Loot list \(approved", r"^\*\*Hard mode", 5):
            kind, slot, stats, item, boss = cells[:5]
            parsed[item.strip("*")] = (DOC_BOSS[boss], "Add" if item.startswith("**") else "Alter", kind, slot,
                                       _short(stats))
        self.assertEqual(set(parsed), set(by_name))
        # the tracker: Boss | Item | Call | Type | Slot | Stats
        copied = {}
        for cells in _table(copy, r"^### Stormwind Stockade\s*$", r"^\*\*Hard mode", 6):
            boss, item, call, kind, slot, stats = cells[:6]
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
        no declaration overrides one."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "subclass", "InventoryType"} & set(dict(decl.columns)), key)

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
            self.assertEqual(decl.ilvl, BOSS_LEVEL[LIST[key][0]], key)  # the boss's level (G1 A)
            self.assertIsNone(decl.required_level, key)  # defaults to the item level - 5
            self.assertIn(decl.quality, (None, Quality.RARE), key)

    def test_stock_levels(self):
        """A stock item keeps its stock level, required level and quality: none is moved, so no declaration sets a level
        or a quality; every stock row is Rare and Bind on Pickup already, with no random property, suffix, resistance,
        set or limit category."""
        self.assertEqual(set(STOCK_LEVELS), STOCK_ENTRIES)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            self.assertEqual((int(row["ItemLevel"]), int(row["RequiredLevel"])), STOCK_LEVELS[decl.base], key)
            self.assertIsNone(decl.ilvl, key)
            self.assertIsNone(decl.required_level, key)
            self.assertIsNone(decl.quality, key)
            self.assertEqual(int(row["Quality"]), 3, key)
            self.assertEqual(int(row["bonding"]), 1, key)
            self.assertEqual(decl.overrides, (), key)  # nothing to turn into Bind on Pickup on the higher tiers
            self.assertEqual(int(row["RandomProperty"]), 0, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["itemset"]), 0, key)
            self.assertEqual(int(row["AllowableClass"]), -1, key)
            for column in RESISTANCES:
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_boss_levels(self):
        """Kam's level is the highest stock level of his own stock items (the Gnomeregan G1 B rule); the other four
        bosses with new items have none (QUESTIONS G1 A: the dungeon's top stock level, Kam's); Bruegal gets no new
        item and keeps his stock 26 / 21."""
        own = [STOCK_LEVELS[s][0] for _, (b, s, _) in LIST.items() if b == KAM and s is not None]
        self.assertEqual(BOSS_LEVEL[KAM], max(own))
        for boss in (TARGORR, DEXTREN, HAMHOCK, BAZIL):
            self.assertFalse([k for k, (b, s, _) in LIST.items() if b == boss and s is not None], boss)
            self.assertEqual(BOSS_LEVEL[boss], BOSS_LEVEL[KAM], boss)  # G1 A
        self.assertEqual({b for b, s, _ in LIST.values() if s is None}, set(BOSS_LEVEL))
        self.assertNotIn(BRUEGAL, BOSS_LEVEL)
        self.assertEqual({STOCK_LEVELS[s] for _, (b, s, _) in LIST.items() if b == BRUEGAL}, {(26, 21)})

    def test_resolved_levels(self):
        """Each tier row: Normal at the rule's level (item level and required level), Rare; Heroic 66 and the three
        empowered steps Epic at required level 60; Bind on Pickup on every tier."""
        for key, decl in self.decls.items():
            want = _boss_levels(LIST[key][0]) if decl.base is None else STOCK_LEVELS[decl.base]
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

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()} | set(PENDING_SHAPES)
        used = set()
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
                    used.add(name)
        # every pending shape is used by the list (a dead entry would hide a typo) and nothing else is missing
        self.assertTrue(set(PENDING_SHAPES) <= used)
        for name, users in PENDING_USERS.items():
            self.assertEqual({k for k, d in self.decls.items() if d.secondary == name}, users, name)
        # the two three-secondary items without an Even shape take 68, the existing Proc lead split
        self.assertEqual({k for k, d in self.decls.items() if d.secondary == "Proc/Crit/Mastery, Proc lead"},
                         {"stockade_the_last_word", "stockade_stonemasons_leggings"})

    def test_secondary_counts(self):
        """The doc's script check (Loot "Script counts": one secondary 9, two 25, three 3 of 37 with the hard mode
        list), as this list's own counts: the 34 split by number of secondaries (Stamina is not one)."""
        by_count = {}
        for key, (_, _, stats) in LIST.items():
            secondaries = [s for s in stats.split() if s not in ("Str", "Agi", "Int", "Spi")]
            by_count.setdefault(len(secondaries), []).append(key)
        one, two, three = (len(by_count.get(n, [])) for n in (1, 2, 3))
        self.assertEqual(one + two + three, 34)
        # with the three hard mode items (Lantern two secondaries, Whistle one, Blade two) the doc's 9 / 25 / 3 of 37
        self.assertEqual((one + 1, two + 2, three), (9, 25, 3))

    def test_jewelry(self):
        for key in NO_PRIMARY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
        for key in JEWELRY:
            self.assertNotRegex(self.decls[key].secondary, r"Dodge|Parry|Block|MP5", key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, NO_PRIMARY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
            self.assertEqual(TYPES[key][1] in ("Finger", "Neck"), key in JEWELRY, key)
        # the tank trinket has no primary and its Parry and Mastery shape has no primary rule
        self.assertEqual(self.decls["stockade_thredds_last_smoke_bomb"].secondary, "Parry/Mastery (Any)")

    def test_tank_pieces(self):
        """Dodge, Parry and Block go on tank gear only (a Strength primary here; the shape rules check the rest), the
        primary-less tank trinket aside."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                tank.add(key)
                if key not in NO_PRIMARY:
                    self.assertEqual(decl.primary, "Strength (Solo)", key)
        self.assertEqual(tank, {
            "stockade_chopping_block_legplates", "stockade_dark_iron_riot_shield", "stockade_catchers_gauntlets",
            "stockade_tossed_guardsmans_cloak", "stockade_thredds_last_smoke_bomb"})
        # the alters the doc names: Strength mail becomes Agility; the staff's Spell Power and Intellect go
        self.assertEqual(self.decls["stockade_jimmied_handcuffs"].primary, "Agility (Solo)")
        self.assertEqual(self.decls["stockade_kams_walking_stick"].primary, "Spirit (Solo)")

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key in TRINKETS | JEWELRY | {"stockade_cutthroats_throwing_knives"}:
            self.assertIsNone(self.decls[key].sockets, key)  # trinkets, jewelry and the thrown weapon never
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            if decl.sockets:
                self.assertIn(decl.socket_bonus, (2874, 3267, 2871), key)  # a stock +4 Crit / Haste / Dodge
                self.assertEqual(len(decl.sockets), 1, key)
                self.assertNotIn(TYPES[key][1], ("Two-hand", "Off-hand"), key)
        # exactly one socketed piece per boss with a boss list (Bruegal's rare list holds none)
        per_boss = {}
        for key in SOCKETS:
            per_boss[LIST[key][0]] = per_boss.get(LIST[key][0], 0) + 1
        self.assertEqual(per_boss, {boss: 1 for boss in BOSS_COUNT if boss != BRUEGAL})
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
        """The list changes no stock entry's class, subclass or slot; the only columns a declaration sets are the
        cleared ones (a ranged weapon's ammo) and, on a new item, Bind on Pickup."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            if decl.base is not None:
                self.assertEqual(columns, CLEARED.get(key, {}), key)
            else:
                self.assertEqual(columns, {"bonding": 1, **CLEARED.get(key, {})}, key)
        self.assertEqual({k: d.extra_stamina for k, d in self.decls.items() if d.extra_stamina}, {})

    def test_ranged_weapons(self):
        """The longbow needs no ammo (hunter rework Q3); the thrown weapon and the wand carry no ammo column; the
        ranged slot holds exactly the bow, the wand and the thrown weapon."""
        bow = self.decls["stockade_wardens_riot_longbow"]
        self.assertEqual(dict(bow.columns)["ammo_type"], 0)
        ranged = {k for k, t in TYPES.items() if t[1] == "Ranged"}
        self.assertEqual(ranged, {"stockade_wardens_riot_longbow", "stockade_wards_powder_pipe",
                                  "stockade_cutthroats_throwing_knives"})
        for key in ranged:
            for tier, built in self.built[key].items():
                if key != "stockade_wardens_riot_longbow":
                    self.assertEqual(int(built.row["ammo_type"]), 0, f"{key} {tier}")

    def test_declared_multipliers(self):
        declared = {k: d.budget_mult for k, d in self.decls.items() if d.budget_mult is not None}
        self.assertEqual(declared, DECLARED_MULTS)
        # the caster one-hand main-hand (InventoryType 13, an Intellect primary) takes the 60-100 physical cell; the
        # bow (InventoryType 15) takes the 60-100 bow cell; no other one-hand main-hand is a caster weapon
        knucklebone = self.decls["stockade_stormcallers_knucklebone"]
        self.assertEqual(int(self.rows[knucklebone.like]["InventoryType"]), 13)
        self.assertEqual(knucklebone.primary, "Intellect (Solo)")
        self.assertEqual(int(self.rows[self.decls["stockade_wardens_riot_longbow"].like]["InventoryType"]), 15)
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            if int(row["InventoryType"]) == 13 and key != "stockade_stormcallers_knucklebone":
                self.assertEqual(decl.primary, "Agility (Solo)", key)
        for tier, built in self.built["stockade_stormcallers_knucklebone"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.445, tier)
        for tier, built in self.built["stockade_wardens_riot_longbow"].items():
            self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 0.405, tier)

    # --- the effects ----------------------------------------------------------------------------------------------

    def test_the_new_effects(self):
        """Five effect items declare `spells=` naming a `scale="budget"` spell of stormwind_stockade_effects.py in the
        right trigger, in the list slice 216500-216519, the Uses at 2 min on the spell, every tier's row carrying
        exactly that one spell on slot 1."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        declared = {k for k, d in self.decls.items() if d.spells is not None}
        self.assertEqual(declared, set(EFFECT_KEYS))
        ids = set()
        for key, trigger in EFFECT_KEYS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual(int(spell.trigger), int(trigger), key)
            self.assertEqual(spell.spell_id, EFFECT_SPELLS[key], key)
            self.assertEqual(spell.cooldown, -1, key)  # the spell's own cooldown
            self.assertEqual(spell.spell.cooldown_ms, USE_COOLDOWN_MS if key in USE_KEYS else 0, key)
            self.assertEqual(spell.scale, "budget", key)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell.spell_id, spell_by_id, key)  # declared in stormwind_stockade_effects.py
            self.assertIn(spell.spell_id, EFFECT_SPELL_SLICE, key)  # the list effects' slice of the reservation
            self.assertEqual(spell.spell.id, spell.spell_id, key)
            ids.add(spell.spell_id)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), int(row["spellcooldown_1"])),
                                 (spell.spell_id, int(trigger), -1), f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len(ids), 5)  # five different spells
        # no other declaration of this list writes its own spells
        for key, decl in self.decls.items():
            if key not in EFFECT_KEYS:
                self.assertIsNone(decl.spells, key)

    def test_the_kept_stock_effect(self):
        """Iron Knuckles keep their stock Chance on hit, Pummel 13491 (`keep_spells`, 2 procs a minute), the same on
        every tier, and nobody else keeps a stock spell; every other stock spell slot is empty (no stock row of the
        list carries a stat spell to absorb)."""
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set(KEPT))
        for key, (spell_id, trigger, ppm) in KEPT.items():
            row = self.rows[self.decls[key].base]
            self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"])),
                             (spell_id, trigger, ppm), key)
            for tier, built in self.built[key].items():
                got = built.row
                self.assertEqual((int(got["spellid_1"]), int(got["spelltrigger_1"]), float(got["spellppmRate_1"])),
                                 (spell_id, trigger, ppm), f"{key} {tier}")
                self.assertEqual(int(built.plan["itemization"]["absorbed_spell_slots"]), 0, f"{key} {tier}")
        for entry, slots in STOCK_SPELLS.items():
            row = self.rows[entry]
            if not self.written:
                got = tuple((n, int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"])) for n in range(1, 6)
                            if int(row[f"spellid_{n}"]))
                self.assertEqual(got, slots, entry)
        # the stock spell is a school-damage interrupt that only this item uses: nothing is absorbed or replaced
        self.assertEqual(PUMMEL, KEPT["stockade_iron_knuckles"][0])

    def test_the_effect_discount_and_limit_categories(self):
        """Each effect item pays 0.7 of its budget on every tier (the role cell times 0.7 on a weapon, 0.7 on a
        trinket), and exactly these six (the five new effects and the kept Pummel) want a shared unique-equipped limit
        category (the write run mints them): nobody passes `unique_equip`."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        effects = set(EFFECT_KEYS) | set(KEPT)
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, effects)
        for key in effects:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if key in TRINKETS:
                    self.assertEqual(mult, 0.7, f"{key} {tier}")
                else:
                    self.assertLess(mult, 1.0, f"{key} {tier}")
        for key, decl in self.decls.items():
            self.assertIsNone(decl.unique_equip, key)
            self.assertNotIn("ItemLimitCategory", dict(decl.columns), key)
        lock = TOOL_ROOT / "source" / "items" / "item_limit_ids.lock"
        if lock.is_file() and not self.written:
            self.assertNotRegex(lock.read_text(encoding="utf-8"), r"\bstockade_")

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells_are_frozen(self):
        """Every weapon cell the list needs and no more: a cell not frozen yet is appended by the write run (listed by
        the report); the cells the bow, the caster mace and the shield take are declared or frozen."""
        frozen_now = self.cells.frozen
        # the 60-100 cells the two declared multipliers stand for exist in the lock (the earlier lists froze them)
        self.assertIn(("physical", 13, 3, 1), frozen_now)
        self.assertIn(("physical", 15, 3, 1), frozen_now)
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_weapon_dps_against_stock(self):
        """The materialized DPS of each weapon on both tiers: the speed is the stock's on the three stock weapons, the
        Heroic tier reads more than the Normal one, none is zero, and the built DPS is pinned."""
        weapons = {k for k, t in TYPES.items() if next(iter(DOC_TYPES[t]))[0] == 2}
        self.assertEqual(len(weapons), 10)  # axe, dagger, fist, wand, staff, mace x2, sword, bow, thrown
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
            if key in BUILT_DPS:
                self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
                self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        if BUILT_DPS:
            self.assertEqual(set(BUILT_DPS), weapons)
        # armor and jewelry carry no weapon fields
        for key in set(self.decls) - weapons:
            row = self.built[key]["normal"].row
            self.assertEqual(float(row["dmg_min1"]) + float(row["dmg_max1"]), 0.0, key)

    def test_the_stock_dead_stats_are_replaced(self):
        """The alters' dead stat lines (Strength on the mail wrist, Intellect and Spell Power on the staff) are not on
        any built row: each built row carries exactly the new shape's stats plus Stamina."""
        if not self.written:
            for entry, lines in STOCK_STATS.items():
                row = self.rows[entry]
                got = tuple((int(row[f"stat_type{n}"]), int(row[f"stat_value{n}"])) for n in range(1, 11)
                            if int(row[f"stat_value{n}"]))
                self.assertEqual(got, lines, entry)
        handcuffs = self.built["stockade_jimmied_handcuffs"]
        stick = self.built["stockade_kams_walking_stick"]
        for tier in TIERS:
            self.assertNotIn("Str", handcuffs[tier].stats, tier)
            self.assertNotIn("Int", stick[tier].stats, tier)
            self.assertNotIn("SP", stick[tier].stats, tier)

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on every
        tier (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it); every item carries
        Stamina."""
        from lib import item_variants  # noqa: PLC0415

        with _with_pending_shapes():
            _, catalog = item_variants.load_itemization_tables()
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            wanted = set()
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    wanted |= {STAT_TYPES[s] for s in by_name[name]["stats"]}
            wanted.discard("SP")
            for tier, built in self.built[key].items():
                missing = THIN_NORMAL.get((key, tier), set())
                self.assertEqual(sorted(wanted - set(built.stats)), sorted(missing),
                                 f"{key} {tier}: a shape stat rounds to 0 ({built.stats})")
                self.assertEqual(set(built.stats), wanted - missing, f"{key} {tier}")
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
                    if (key, stat) in WEAPON_PRIMARY_DIPS:
                        continue
                    self.assertGreaterEqual(tiers[upper].stats[stat], value, f"{key} {upper} {stat}")

    # --- look donors ----------------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay,
        bonding): the right type and slot, never another declaration's donor or stock entry nor a crafted set look
        donor (`lib/crafting_sets_data.py`); the visuals are unverified offline."""
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual(self.decls[key].like, donor, key)
            self.assertIn((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])),
                          DOC_TYPES[TYPES[key]], key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)  # a Bind on Equip donor still binds on pickup
        self.assertEqual(len(set(DONORS.values())), 30)
        # The Razorfen Kraul gear alters stock rows in place (`base=`; stats only, the look columns stay), so a donor it
        # owns keeps the look this list copies: the `base` of its three alters that share a look with a dungeon list
        # (Whisperwind Headdress 6688, Death Speaker Mantle 6685, Stygian Bone Amulet 6695) is not counted (RKG-INT,
        # 2026-12-10); any other `rfk_` alter's base still is (RKG-R nit 11).
        # The Razorfen Downs gear does the same for Robes of the Lich 10762 and Bonefingers 10765 (the Stockade's
        # Gravedust Vestments and Corpse-handler's Gloves wear their looks; G19 A, RFDG-INT, 2026-12-12); any other
        # `rfd_` alter's base still counts.
        shared = {6688, 6685, 6695}
        rfd_shared = {10762, 10765}
        taken = {d.like for d in self.others if d.like is not None}
        taken |= {d.base for d in self.others
                  if d.base is not None and not (d.key.startswith("rfk_") and d.base in shared)
                  and not (d.key.startswith("rfd_") and d.base in rfd_shared)}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & STOCK_ENTRIES)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)


if __name__ == "__main__":
    unittest.main()
