"""
The Dire Maul boss loot (WP L of the Dire Maul build, after the Stockade, Uldaman and Zul'Gurub loot modules): each
encounter's approved list (docs/dungeons/dire-maul-rework.md ## Loot "Calls", hub rulings 115, 116, 120 and 122, copied
in docs/dungeons/dungeon-loot-vanilla.md "### Dire Maul") as one loot group of equal-chance entries, on the boss's
normal lootid at the Normal tier and on the heroic body's own lootid at the Heroic tier (lib/dsl/loot.py,
lib/loot_tables.py). The 116 list items are declared in dire_maul_east.py, dire_maul_west.py, dire_maul_north_1.py and
dire_maul_north_2.py, the nine hard mode items in dire_maul_hard_mode.py (the gear stage, committed). Handoff section 7
#34 A (user, "all as recommended") and the gear hand-off 4 rule where each list sits.

- **Lists** (one item per kill, 15 encounters, 116 items): Zevrim 6, Hydrospawn 6, Lethtendris 4, Alzzin 10, Tendris 5,
  Illyanna 4, Kalendris 5, the Prince 11, Immol'thar 10, Mol'dar 9, Kreeg 6, Fengus 9, Slip'kik 8, Kromcrush 8 and King
  Gordok 15 (Cho'Rush's four and the two stock tribute items Treant's Bane and the Rod of the Ogre Magi among them).
  **Pimgib's Collar** (the 117th gear list item) is Pimgib's own 14% row, not a list item (user R4 A: his loot stays
  stock, rolled when he dies before her): Lethtendris's list is four items. Heroic Pimgib drops the Heroic tier (user
  R9 A, 2026-12-07): his heroic body has its own lootid (`_HEROIC_LOOTID`), the stock group 0 row of the Collar (18354,
  14%) is cut from the normal lootid (and with it from the heroic copy of group 0) and comes back as a `loot_chance()`
  row of group 1 on 14349 (the Normal tier). The Heroic tier is a hand SQL row on the heroic lootid, 14% into a
  one-item pool (1700974: no minted id named, as the chests). His other rows (Dried King Bolete, Runecloth, the world
  reference group 2) are copied to the heroic lootid unchanged.
- **Where each list sits** (live SELECT of creature_loot_template and reference_loot_template 2026-12-07). A stock group
  whose rows are all `item(base=)` declarations is replaced in place (Zevrim, Hydrospawn, Lethtendris, Tendris,
  Illyanna and Kalendris group 1, Fengus's and Kromcrush's group 1, Alzzin's group 1 is new). Where the live group 1
  holds the generic Librams (the Prince, Immol'thar, Mol'dar, Kreeg, Slip'kik, the King) the list takes group 2: a
  generic pool rolls in a group of its own, never instead (Fengus's and Kromcrush's group 2 are the Librams). The stock
  lists that were reference rows in group 0 go: Alzzin's 35017 (rolled twice), the Prince's 35021, Immol'thar's 35020,
  the King's 35019 (rolled twice each) and the Guards' 35018 on Mol'dar and Slip'kik (rolled once each); the five pools
  had no other user (live SELECT of every loot table) and are removed. The Guards' shared pool is split by guard
  (hub: Mol'dar the tank pieces, Fengus the physical damage pieces, Slip'kik the caster pieces) and the 20 stock
  tribute chest items are on the lists (ruling 120): Mol'dar 5, Fengus 5, Kromcrush 4, Slip'kik 3, Kreeg 1, the King 2.
  Kreeg's Mug leaves his group 0 (40%, now on his list) and Cho'Rush's group 1 goes (his four items are the King's:
  his body keeps its cloth and world rows). **The Crescent Key 18249** leaves Pusillin's loot (ruling 13); his other
  rows (Runn Tum Tuber, its recipe, the Book of Incantations quest drop) stay.
- **Heroic bodies** (source/world/heroic_ids.lock; the heroic ids of the first write run, `_HEROIC_ID` of
  source/world/dungeons/dire_maul.py) drop from their own lootid (`_HEROIC_BOSS_OWN_LOOT = True` and `_HEROIC_LOOTID`,
  flipped by this WP at the request of H's report, the fifteen bosses above). Besides the list they keep everything the
  normal boss drops, copied unchanged in the same groups (lib/loot_tables.py derive_heroic_copies): group 0's quest
  drops (Lethtendris's Web 100% quest required, Ogre Warbeads 80% quest required), the keys (Mol'dar's Inner Door Key
  100%, the Shackle Key 13% on the four Guards), cloth, food and the world reference groups. Cho'Rush's and Ferra's
  heroic bodies read their normal lootids (Pimgib's has its own, R9 A, above). The heroic lootids are PREDICTIONS
  until the write run (lib/test_dire_maul_loot.py `test_the_heroic_lootids_are_the_dungeon_files_table`).
- **No tokens** (Dire Maul has no family set), no flex copies; the four jewelry sets (ItemSet 1014-1017) drop as list
  items. A quest drop stays on its row (rule 54); no hard mode group on a corpse (below).
- **Chests** (hand SQL, data/sql/updates/pending_db_world/rev_loot_dire_maul.sql: the DSL writes creature lists only).
  The chest rows name no minted item id (a build whose gear and loot ship in one write run has none to name): each list
  a chest carries is a `loot_pool()` here, a `reference_loot_template` pool of equal-chance items in the
  `loot_reference` block 1700960-1700999, and the SQL's `gameobject_loot_template` rows are grouped reference rows into
  it (in this core a grouped reference row is an equal-chance member of its group; the pool rolls once).
    * the five **yield chests** (a henchman beaten his own way leaves his list at his feet, hub rulings 60 and 108):
      Mol'dar 301490, Kreeg 301491, Fengus 301492, Slip'kik 301493, Kromcrush 301494 hold one of his list at the Normal
      tier (pools 1700960, 62, 64, 66, 68) and the keys the corpse holds (Mol'dar's Inner Door Key 100%, the Shackle Key
      13% for the Guards and Kromcrush); the five **heroic yield chests** 301520-301524 hold one of the Heroic tier
      (pools 1700961, 63, 65, 67, 69) and the same keys. A chest entry is one table, so a difficulty needs its own
      entries (the Uldaman Keepers' 301400 / 301401); the instance places the entry of the map's difficulty (shared-file
      request of the report). Mol'dar's Inner Door Key is on his corpse too (a kill) and the yielded henchman's Shackle
      Key is the Free Knot quest's (rule: "a guard who yields drops his Shackle Key chance in his chest").
    * the three **hard mode chests** (heroic only, handoff 7 #34 A: one hard mode item in a chest at each hard mode
      kill):
      Cache of the Nightmare Grove 301495 (Alzzin: Fel-ripe Seed, Wildshaper's Hide, Felvine Scythe, pool 1700971),
      Cache of the Chained 301496 (Immol'thar: Link of the Binding Chain, Eye of Immol'thar, Summoner's Severed Cuffs,
      pool 1700972) and Cache of Da Court 301497 (the King: Cho'Rush's Gavel, Chain of Da Court, Kingslayer's
      Pauldrons, pool 1700973), one of three at the Heroic Hard Mode tier. The King's hard mode item is the Cache's
      only (user R8 A, 2026-12-07): the Gordok Tribute holds none. The instance's loot bit on the corpse
      (`ApplyHardModeLoot`) therefore has no rows to roll: no corpse carries a hard mode group (a second item would be
      a double).
    * the **tribute chest** (the stock Gordok Tribute 179564, loot 16577; hub rulings 116 and 122: placed only at the
      Da Court kill): two list items, one of King Gordok's list at the Heroic tier (pool 1700970) and one at random from
      the five henchmen's lists (a group of the five Heroic yield pools, one of the five lists, then one of its
      items), no hard mode item (R8 A); the stock Morning Glory Dew and Roasted Quail (100%) and
      the Major Mana / Healing Potions and the Schematic: Major Recombobulator (the group of three explicit chances of
      the stock rows) stay as the generic pool; the 11 stock gear rows and the per-bit reference 12007 go. The instance
      sets the chest's loot mode to every bit (0x3F), which every row (LootMode 1) passes.
  The stock Felvine Shard chest 179559 (loot 16594) stays as it is: the Corrupted Crystal Vine 179502 summons it on
  the Felvine quest once Alzzin has died (east word 4, written at his DONE); Fengus's Chest 179516 (the Courtyard
  Key) and the Prince's Chest 179545 (the Gauntlet of Gordok Might) stay stock.
- **Kept** (a test lists them): every quest drop (Lethtendris's Web 18426, Ogre Warbeads 21982), the keys (Mol'dar's
  Inner Door Key 18268, the Shackle Key 18250 on the four Guards), cloth, Dried King Bolete, Runecloth, Heart of the
  Wild, Savage Frond, Book of Cower IV, the Libram groups (2% each), the world reference groups (35016, 35029, 24016
  ...)
  and the trash. The six moved items no longer drop from a Gordok Mastiff (13036; user R10 A, 2026-12-07).
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import (
    boss_loot, copy_normal_loot, loot_chance, loot_pool, remove_loot_group, remove_loot_rows, remove_reference_pool,
)

_DUNGEON_FILE = Path(__file__).resolve().parents[1] / "world" / "dungeons" / "dire_maul.py"


def _dungeon_text() -> str:
    return _DUNGEON_FILE.read_text(encoding="utf-8") if _DUNGEON_FILE.is_file() else ""


def _heroic_id_table(text: str) -> dict[int, int]:
    """The dungeon file's `_HEROIC_ID` (normal entry -> the heroic id the write run mints), {} when it has none."""
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


def _heroic_own_loot(text: str) -> bool:
    """True once the dungeon file gives the bosses' heroic bodies their own lootid (`_HEROIC_BOSS_OWN_LOOT = True`)."""
    return re.findall(r"^_HEROIC_BOSS_OWN_LOOT\s*=\s*(True|False)\s*$", text, re.MULTILINE) == ["True"]


_TEXT = _dungeon_text()
HEROIC_ID = _heroic_id_table(_TEXT)
HEROIC_OWN_LOOT = _heroic_own_loot(_TEXT)

# --- the encounters' lists (item() keys of dire_maul_east / west / north_1 / north_2, the gear stage's order) ---------

ZEVRIM = (
    "dmaul_helm_of_awareness", "dmaul_fervent_helm", "dmaul_satyrs_bow", "dmaul_gloves_of_shadowy_mist",
    "dmaul_clever_hat", "dmaul_idol_of_the_stolen_bark",
)
HYDROSPAWN = (
    "dmaul_tempest_talisman", "dmaul_waterspout_boots", "dmaul_waveslicer", "dmaul_breakwater_legguards",
    "dmaul_riptide_shoes", "dmaul_totem_of_the_undertow",
)
LETHTENDRIS = (  # Pimgib's Collar stays on Pimgib's stock row (user R4 A)
    "dmaul_queldorei_channeling_rod", "dmaul_lethtendriss_wand", "dmaul_band_of_vigor", "dmaul_felhide_cap",
)
ALZZIN = (
    "dmaul_gloves_of_restoration", "dmaul_fiendish_machete", "dmaul_energized_chestplate",
    "dmaul_ring_of_demonic_guile", "dmaul_ring_of_demonic_potency", "dmaul_merciful_greaves", "dmaul_energetic_rod",
    "dmaul_razor_gauntlets", "dmaul_whipvine_cord", "dmaul_shadewood_cloak",
)
TENDRIS = (
    "dmaul_petrified_bark_shield", "dmaul_stoneflower_staff", "dmaul_tanglemoss_leggings", "dmaul_warpwood_binding",
    "dmaul_idol_of_the_ironbark",
)
ILLYANNA = (
    "dmaul_well_balanced_axe", "dmaul_gauntlets_of_accuracy", "dmaul_force_imbued_gauntlets", "dmaul_padres_trousers",
)
KALENDRIS = (
    "dmaul_mindtap_talisman", "dmaul_flamescarred_shoulders", "dmaul_elder_magus_pendant", "dmaul_amplifying_cloak",
    "dmaul_magically_sealed_bracers",
)
PRINCE = (
    "dmaul_chestplate_of_tranquility", "dmaul_bracers_of_the_eclipse", "dmaul_timeworn_mace",
    "dmaul_silvermoon_leggings", "dmaul_eldritch_reinforced_legplates", "dmaul_fluctuating_cloak",
    "dmaul_stoneshatter", "dmaul_distracting_dagger", "dmaul_emerald_flame_ring", "dmaul_mind_carver",
    "dmaul_libram_of_the_shendralar",
)
IMMOLTHAR = (
    "dmaul_vigilance_charm", "dmaul_blade_of_the_new_moon", "dmaul_quickdraw_gloves", "dmaul_odious_greaves",
    "dmaul_evil_eye_pendant", "dmaul_bile_etched_spaulders", "dmaul_robe_of_everlasting_night",
    "dmaul_cloak_of_the_cosmos", "dmaul_eyestalk_cord", "dmaul_demon_howl_wristguards",
)
MOLDAR = (  # the tank pieces; the last five came from the tribute chest
    "dmaul_bulky_iron_spaulders", "dmaul_gallants_wristguards", "dmaul_hedgecutter", "dmaul_gordok_nose_ring",
    "dmaul_redoubt_cloak", "dmaul_barrier_shield", "dmaul_elemental_plate_girdle", "dmaul_unyielding_maul",
    "dmaul_counterattack_lodestone",
)
KREEG = (
    "dmaul_kreegs_mug", "dmaul_stout_drinkers_girdle", "dmaul_tavern_brawlers_knuckles", "dmaul_last_call_bell",
    "dmaul_totem_of_the_tapped_keg", "dmaul_cyclone_spaulders",
)
FENGUS = (  # the physical damage pieces; the last five came from the tribute chest
    "dmaul_jagged_bone_fist", "dmaul_ogre_pocket_knife", "dmaul_hyena_hide_belt", "dmaul_unsophisticated_hand_cannon",
    "dmaul_mud_stained_boots", "dmaul_shaggy_leggings", "dmaul_hyena_hide_jerkin", "dmaul_ogre_toothpick_shooter",
    "dmaul_tarnished_elven_ring",
)
SLIPKIK = (  # the caster pieces; the last three came from the tribute chest
    "dmaul_robe_of_combustion", "dmaul_heliotrope_cloak", "dmaul_sublime_wristguards", "dmaul_denwatchers_shoulders",
    "dmaul_modest_armguards", "dmaul_oddly_magical_belt", "dmaul_carrion_scorpid_helm", "dmaul_mindsurge_robe",
)
KROMCRUSH = (  # the last four came from the tribute chest
    "dmaul_monstrous_glaive", "dmaul_kromcrushs_chestplate", "dmaul_muggers_belt", "dmaul_boots_of_the_full_moon",
    "dmaul_scarab_plate_helm", "dmaul_skullcracking_mace", "dmaul_ogre_forged_hauberk", "dmaul_gordok_bracers_of_power",
)
KING = (  # Cho'Rush's four first, then the King's own, the Libram, and the tribute chest's Treant's Bane and Rod
    "dmaul_mana_channeling_wand", "dmaul_chorushs_blade", "dmaul_observers_shield", "dmaul_insightful_hood",
    "dmaul_barbarous_blade", "dmaul_grimy_metal_boots", "dmaul_band_of_the_ogre_king", "dmaul_brightly_glowing_stone",
    "dmaul_leggings_of_destruction", "dmaul_bracers_of_prosperity", "dmaul_crown_of_the_ogre_king",
    "dmaul_harmonious_gauntlets", "dmaul_libram_of_the_challenge", "dmaul_treants_bane", "dmaul_rod_of_the_ogre_magi",
)

# The hard mode items (dire_maul_hard_mode.py), three per hard mode.
ALZZIN_HARD_MODE = ("dmaul_hm_fel_ripe_seed", "dmaul_hm_wildshapers_hide", "dmaul_hm_felvine_scythe")
IMMOLTHAR_HARD_MODE = (
    "dmaul_hm_link_of_the_binding_chain", "dmaul_hm_eye_of_immolthar", "dmaul_hm_summoners_severed_cuffs",
)
KING_HARD_MODE = ("dmaul_hm_chorushs_gavel", "dmaul_hm_chain_of_da_court", "dmaul_hm_kingslayers_pauldrons")

# normal lootid, the list's group, the list. The group is the first one the live normal rows leave free above the
# generic Libram group (the module docstring), except where the live group 1 holds only declared items (replaced in
# place) or nothing (Alzzin's).
BOSS_LISTS = (
    (11490, 1, ZEVRIM),      # Zevrim Thornhoof
    (13280, 1, HYDROSPAWN),  # Hydrospawn
    (14327, 1, LETHTENDRIS),  # Lethtendris
    (11492, 1, ALZZIN),      # Alzzin the Wildshaper
    (11489, 1, TENDRIS),     # Tendris Warpwood
    (11488, 1, ILLYANNA),    # Illyanna Ravenoak
    (11487, 1, KALENDRIS),   # Magister Kalendris
    (11486, 2, PRINCE),      # Prince Tortheldrin
    (11496, 2, IMMOLTHAR),   # Immol'thar
    (14326, 2, MOLDAR),      # Guard Mol'dar
    (14322, 2, KREEG),       # Stomper Kreeg
    (14321, 1, FENGUS),      # Guard Fengus
    (14323, 2, SLIPKIK),     # Guard Slip'kik
    (14325, 1, KROMCRUSH),   # Captain Kromcrush
    (11501, 2, KING),        # King Gordok (with Cho'Rush's four)
)

for _normal, _group, _items in BOSS_LISTS:
    boss_loot(_normal, _items, tier="normal", group=_group)
    boss_loot(HEROIC_ID[_normal], _items, tier="heroic", group=_group)

# --- the stock rows the lists replace --------------------------------------------------------------------------------

# The stock lists that sat in the bosses' ungrouped rows as reference pools (group 0, Chance 100): each is the boss's
# own list now (the items are the Normal tier of the new lists), and no other loot table used any of them.
STOCK_LISTS = {
    11492: 35017,  # Alzzin's list of 10, rolled twice
    11486: 35021,  # the Prince's list of 10, rolled twice
    11496: 35020,  # Immol'thar's list of 10, rolled twice
    11501: 35019,  # the King's list of 8, rolled twice
    14326: 35018,  # the Guards' shared pool of 13, rolled once by each of Mol'dar and Slip'kik
    14323: 35018,
}
for _lootid, _pool in STOCK_LISTS.items():
    remove_loot_rows(_lootid, references=(_pool,), group=0,
                     why="the boss's stock list is his own list now (ruling 115; the Guards' pool is split by guard)")
for _pool in sorted(set(STOCK_LISTS.values())):
    remove_reference_pool(_pool, why="its bosses' lists are their own groups now; no other loot table used it")

KREEGS_MUG = 18425
remove_loot_rows(14322, (KREEGS_MUG,), group=0, why="Kreeg's Mug (40%) is on his list now (one item per kill)")

CHORUSH = 14324
remove_loot_group(CHORUSH, group=1, why="Cho'Rush's four items are King Gordok's list now (one encounter, ruling 63)")

PUSILLIN = 14354
CRESCENT_KEY = 18249
remove_loot_rows(PUSILLIN, (CRESCENT_KEY,), group=0, why="the Crescent Key leaves the loot (hub ruling 13)")

# The Gordok Mastiffs (13036, heroic 310695 reads the same lootid): six of the moved items sat in their stock rows at
# 0.02% each (user R10 A: cut them). They are boss list items now, and no other creature drops them.
GORDOK_MASTIFF = 13036
MASTIFF_MOVED_ITEMS = (18475, 18477, 18479, 18528, 18530, 18533)  # Oddly Magical Belt, Shaggy Leggings, Carrion Scorpid
# Helm, Cyclone Spaulders, Ogre Forged Hauberk, Gordok Bracers of Power
remove_loot_rows(GORDOK_MASTIFF, MASTIFF_MOVED_ITEMS, group=0,
                 why="the six moved items are boss list items now (user R10 A); the Mastiffs keep their other rows")

# Pimgib (14349; user R4 A, R9 A, R13 A): his loot stays stock, with the Heroic tier of the Collar on his heroic body.
# The Collar rolls once per fight, from the corpse standing when Lethtendris dies (the script, not this file, clears
# his loot at each death in the fight and fills it once at hers). The stock row (group 0, 14%) comes out of group 0 so
# that the heroic copy of his group 0 does not carry the Normal tier, and goes back as a `loot_chance()` row of group 1
# at the same 14% (the Normal tier on his normal lootid). His heroic lootid (310711, `_HEROIC_LOOTID`) takes the copies
# of his other rows (`copy_normal_loot()`), and its Collar row is hand SQL (rev_loot_dire_maul.sql): a grouped reference
# row at 14% into the one-item pool below, the Collar at the Heroic tier. A `loot_chance()` row would name the Heroic
# entry, which the first write run mints (a loot_chance() row naming an entry with no item_template row is an ERROR of
# `check_live`), so like the chests the row names a pool, never a minted id. The copy step knows such a group (every
# row a reference into a pool this run declares) and does not warn about it (`loot_tables._is_pool_hand_group`).
PIMGIB = 14349
PIMGIBS_COLLAR = 18354
PIMGIBS_COLLAR_GROUP = 1
PIMGIBS_COLLAR_CHANCE = 14
PIMGIBS_COLLAR_HEROIC_POOL = 1700974
remove_loot_rows(PIMGIB, (PIMGIBS_COLLAR,), group=0,
                 why="the Collar's 14% is a group 1 row now (user R9 A): the heroic copy of group 0 must not carry "
                     "the Normal tier")
loot_chance(PIMGIB, PIMGIBS_COLLAR, PIMGIBS_COLLAR_CHANCE, PIMGIBS_COLLAR_GROUP, name="Pimgib's Collar")
copy_normal_loot(HEROIC_ID[PIMGIB], why="Pimgib's other rows are copied unchanged; his Heroic Collar is the hand SQL "
                                        "row of rev_loot_dire_maul.sql (a pool, no minted id)")
loot_pool(PIMGIBS_COLLAR_HEROIC_POOL, ("dmaul_pimgibs_collar",), tier="heroic", why="Pimgib's Collar (Heroic)")

# --- the pools the chests reference (rev_loot_dire_maul.sql) ----------------------------------------------------------

# henchman -> (his normal list, the Normal pool, the Heroic pool). The yield chests 301490-301494 (Normal) and
# 301520-301524 (Heroic) and the tribute chest's henchman group reference them.
YIELD_POOLS = {
    "moldar": (MOLDAR, 1700960, 1700961, "Guard Mol'dar"),
    "kreeg": (KREEG, 1700962, 1700963, "Stomper Kreeg"),
    "fengus": (FENGUS, 1700964, 1700965, "Guard Fengus"),
    "slipkik": (SLIPKIK, 1700966, 1700967, "Guard Slip'kik"),
    "kromcrush": (KROMCRUSH, 1700968, 1700969, "Captain Kromcrush"),
}
KING_HEROIC_POOL = 1700970  # the tribute chest's King item
HARD_MODE_POOLS = {
    "alzzin": (ALZZIN_HARD_MODE, 1700971, "The Nightmare Grove"),
    "immolthar": (IMMOLTHAR_HARD_MODE, 1700972, "Chain Him Yourselves"),
    "king": (KING_HARD_MODE, 1700973, "Da Court"),
}

for _items, _normal_pool, _heroic_pool, _name in YIELD_POOLS.values():
    loot_pool(_normal_pool, _items, tier="normal", why=f"{_name}'s strongbox (Normal)")
    loot_pool(_heroic_pool, _items, tier="heroic", why=f"{_name}'s strongbox (Heroic)")
loot_pool(KING_HEROIC_POOL, KING, tier="heroic", why="Gordok Tribute: King Gordok's list")
for _items, _pool, _name in HARD_MODE_POOLS.values():
    loot_pool(_pool, _items, tier="heroic_hm", why=f"{_name} hard mode")
