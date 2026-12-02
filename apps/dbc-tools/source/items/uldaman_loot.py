"""
The Uldaman boss loot (item variants plan v2 section 7.3, WP L-1 of the Uldaman build): each boss's approved list
(docs/dungeons/uldaman-rework.md ## Loot "Proposal", ruling 35, copied in docs/dungeons/dungeon-loot-vanilla.md
"### Uldaman") as one loot group of equal-chance entries, on the boss's normal lootid at the Normal tier and on the
heroic body's own lootid at the Heroic tier (lib/dsl/loot.py, lib/loot_tables.py). The items are declared in uldaman.py,
the three hard mode items in uldaman_hard_mode.py (the gear stage, merged as #165). Handoff section 7 #29 A rules where
each list sits.

- **Lists** (one item per kill): Revelosh 5, the Lost Dwarves 6 (one list, on Baelog), Ironaya 5, the Obsidian Sentinel
  5, the Ancient Stone Keeper 5, Galgann Firehammer 6, Grimlok 6 and Archaedas 6 on eight creature lootids (44 items);
  the Stone Keepers' 5 drop from a chest (gameobject 301400 normal, 301401 heroic: the four share one entry, so a body
  list would drop four times; hand SQL, data/sql/updates/pending_db_world/rev_loot_uldaman.sql): the doc's 49 and
  the 3 hard mode items.
- **The stock groups** held the boss's own stock items, all `item(base=)` declarations, so the Normal tier is the stock
  entry and group 1 is replaced in place (Revelosh, Baelog, Ironaya, the Ancient Stone Keeper, Galgann, Grimlok,
  Archaedas); the Sentinel has no stock group 1, so the list is added. Eric's and Olaf's stock group 1 (their two
  items each, now on Baelog's list) is removed outright; they keep only their stock consumables (Eric's Swiftness
  Potion, Olaf's Oil of Olaf and his armor kits: group 0 and group 2), so neither carrier is emptied and both keep
  their lootid and gold (RB-28 has nothing to zero).
- **Heroic bodies** (source/world/heroic_ids.lock; the heroic ids of the first write run) drop from their own lootid,
  set in source/world/dungeons/uldaman.py (`_HEROIC_BOSS_OWN_LOOT = True`, flipped by this WP at the request of H's
  report). Besides the list they keep everything the normal boss drops, copied unchanged in the same groups
  (lib/loot_tables.py derive_heroic_copies): group 0's quest drops (Shaft of Tsol, the Obsidian Power Source, the
  Sapphire, the Power Source), cloth, stones and food, the world references. Eric, Olaf, the four Keepers and the
  basilisk are not in `_HEROIC_LOOTID`: their heroic copies read the normal entry's lootid and drop what it holds.
- **Hard mode** (Archaedas, The Makers' Lights, heroic only): group 2 of his heroic lootid holds the three hard mode
  items (Waking Stone, Lightbound Choker, Fragment of the Disks) at Heroic Hard Mode with `LootMode` 2
  (`LOOT_MODE_HARD_MODE_1`). The bit is set by the instance (`ApplyHardModeLoot` in instance_uldaman_rework.cpp: lit
  while the pull is armed and he is not dead), never in `JustDied`: `Unit::Kill` fills the loot first. The normal
  lootid gets no hard mode group. His heroic list (group 1) stays: a lit kill adds one of the three on top of it.
- **Kept** (a test lists them): the quest drops at 100% quest required (the Shaft of Tsol 7741 on Revelosh, not quest
  required; the Obsidian Power Source 8053 on the Sentinel for the mage quest 1956; the Shattered Necklace Sapphire
  7670 on Grimlok; the Power Source 7672 on Archaedas), Baelog's Precision Arrow, Eric's and Olaf's consumables, every
  stone, cloth and food row, the shared references (1070000, 1000240) and the Keepers' trash rares at 0.02%. The
  Keepers' bodies keep their stone and trash rows, lootid and gold. Grimlok's basilisk (301244) carries nothing (D7's
  row: lootid 0, no gold), as the conduit and every other kit unit.
- **No cuts**: the 25 stock items drop from exactly these 25 rows and no other creature, gameobject, item, reference or
  pool table (live SELECT 2026-11-27), so no second source needs cutting and no reference pool is emptied. **No
  tokens**, no flex copies.
"""

from lib.dsl.loot import (
    LOOT_MODE_HARD_MODE_1,
    boss_loot,
    remove_loot_group,
)

LIST_GROUP = 1  # the boss's list: one equal-chance entry per item
HARD_MODE_GROUP = 2  # Archaedas's live groups are 0 and 1

# Normal lootid, heroic lootid (the heroic body's own entry: the mint order of heroic_ids.lock, uldaman.py's
# `_HEROIC_ID` / `_HEROIC_LOOTID`), the list (item() keys, source/items/uldaman.py).
BOSS_LISTS = (
    (6910, 310603, (  # Revelosh
        "uldaman_reveloshs_boots", "uldaman_reveloshs_armguards", "uldaman_reveloshs_spaulders",
        "uldaman_reveloshs_gloves", "uldaman_wand_of_the_wild_surge",
    )),
    (6906, 310600, (  # The Lost Dwarves' one list, on Baelog (Eric and Olaf carry none)
        "uldaman_baelogs_shortbow", "uldaman_nordic_longshank", "uldaman_horned_viking_helmet",
        "uldaman_worn_running_boots", "uldaman_olafs_all_purpose_shield", "uldaman_battered_viking_shield",
    )),
    (7228, 310613, (  # Ironaya
        "uldaman_stoneweaver_leggings", "uldaman_ironshod_bludgeon", "uldaman_ironayas_bracers",
        "uldaman_girdle_of_the_makers_hammer", "uldaman_pendant_of_two_lights",
    )),
    (7023, 310607, (  # The Obsidian Sentinel (no stock group 1: the list is new)
        "uldaman_glass_black_greaves", "uldaman_mirrorglass_mantle", "uldaman_obsidian_shardblade",
        "uldaman_reforged_splinter", "uldaman_directive_core",
    )),
    (7206, 310611, (  # The Ancient Stone Keeper
        "uldaman_cragfists", "uldaman_rockshard_pauldrons", "uldaman_duststorm_cloak", "uldaman_sandscoured_wraps",
        "uldaman_totem_of_the_turning_wind",
    )),
    (7291, 310615, (  # Galgann Firehammer
        "uldaman_galganns_fireblaster", "uldaman_galganns_firehammer", "uldaman_flameseer_mantle",
        "uldaman_emberscale_cape", "uldaman_shadowforge_blast_vest", "uldaman_fuse_cutters_girdle",
    )),
    (4854, 310594, (  # Grimlok (his basilisk carries nothing)
        "uldaman_oilskin_leggings", "uldaman_grimloks_tribal_vestments", "uldaman_grimloks_charge",
        "uldaman_totemcarvers_gloves", "uldaman_jadespine_collar", "uldaman_totem_of_the_trogg_king",
    )),
    (2748, 310585, (  # Archaedas
        "uldaman_the_rockpounder", "uldaman_stoneslayer", "uldaman_archaedic_stone", "uldaman_disk_keepers_helm",
        "uldaman_hallshapers_chisel", "uldaman_libram_of_the_awakened_hall",
    )),
)
for _normal, _heroic, _items in BOSS_LISTS:
    boss_loot(_normal, _items, tier="normal", group=LIST_GROUP)
    boss_loot(_heroic, _items, tier="heroic", group=LIST_GROUP)

# The Stone Keepers' list (5 items) is the chest's: gameobject_loot_template 301400 / 301401 in rev_loot_uldaman.sql
# (the keys: uldaman_breastplate_of_the_restless_ring, uldaman_granite_shell_bracers, uldaman_fault_line_sash,
# uldaman_keeper_trod_sabatons, uldaman_idol_of_the_inheritance).

# Eric's and Olaf's stock group 1 (Worn Running Boots and the Horned Viking Helmet; the two shields) moved onto Baelog's
# list: removed outright, so each dwarf keeps only his consumables (group 0, and Olaf's armor kits in group 2).
remove_loot_group(6907, group=LIST_GROUP, why="Eric's two items are on the Lost Dwarves' one list, on Baelog")
remove_loot_group(6908, group=LIST_GROUP, why="Olaf's two shields are on the Lost Dwarves' one list, on Baelog")

# Archaedas's hard mode list (heroic only): one item on a lit kill, on top of his heroic item.
ARCHAEDAS_HEROIC = 310585
ARCHAEDAS_HARD_MODE = ("uldaman_waking_stone", "uldaman_lightbound_choker", "uldaman_fragment_of_the_disks")
boss_loot(ARCHAEDAS_HEROIC, ARCHAEDAS_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP,
          loot_mode=LOOT_MODE_HARD_MODE_1)
