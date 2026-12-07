"""
The Stormwind Stockade boss loot (item variants plan v2 section 7.3, WP L-1 of the Stormwind Stockade build): each
boss's approved list (docs/dungeons/stormwind-stockade-rework.md ## Loot "Loot list", rulings 40 and 41, copied in
docs/dungeons/dungeon-loot-vanilla.md "### Stormwind Stockade") as one loot group of equal-chance entries, on the
boss's normal lootid at the Normal tier and on the heroic body's own lootid at the Heroic tier (lib/dsl/loot.py,
lib/loot_tables.py). The items are declared in stormwind_stockade.py, the three hard mode items in
stormwind_stockade_hard_mode.py (the gear stage, committed e7b192e8a). Handoff section 7 #31 A rules where each list
sits.

- **Lists** (one item per kill, as every list): Targorr 6, Bruegal 3 (the rare), Dextren 6, Kam 6, Hamhock 6 and Bazil
  7 on six creature lootids: 34 items, and the 3 hard mode items. Nothing drops two list items on a normal or heroic
  kill, so no reference pool (`picks=`, the `loot_reference` block 1700960-1700999) is used here: Bazil's lit kill
  adds one hard mode item in a group of its own, on top of his one list item (two items, two groups).
- **Where the list sits** (live SELECT of creature_loot_template 2026-12-06; the spec's "group" talk is not used).
  Bruegal's stock group 1 is exactly his three items (Jimmied Handcuffs 60%, Prison Shank 20%, Iron Knuckles 20%,
  all `item(base=)` declarations), so the Normal tier is the stock entry and group 1 is replaced in place: the list
  is one guaranteed drop from his three at equal thirds (handoff 7 #31 A; the stock 60/20/20 favored the unusable
  mail Strength cuffs). Every other boss's group 1 holds the world reference pools at explicit chances (Targorr
  24059, 24106 and 24722; Dextren, Kam 24059 and 24722; Hamhock and Bazil their nine and eleven stock lists), which
  stay: a generic pool rolls in a group of its own, never instead of a list. So each of those lists takes the
  first free group: Targorr group 4 (his live groups are 0 to 3), Dextren 3 (0 to 2), Kam 5 (0 to 4), Hamhock 2 (0 and
  1) and Bazil 2 (0 and 1).
- **The stock row the gear stage replaces**: Kam's Walking Stick 2280 (1%) sits in his group 1 beside the two
  reference pools. It is on his list now (`item(base=2280)`: the Normal tier is the stock entry), so the row is cut
  (`remove_loot_rows(1666, (2280,), group=1)`) and the two references keep their group. No other item of the six
  lists drops from any other creature, gameobject, item or reference table (live SELECT 2026-12-06), so no second
  source needs cutting and no reference pool is emptied.
- **Heroic bodies** (source/world/heroic_ids.lock; the heroic ids of the first write run) drop from their own lootid,
  set in source/world/dungeons/stormwind_stockade.py (`_HEROIC_BOSS_OWN_LOOT = True`, `_HEROIC_LOOTID`, flipped by
  this WP at the request of H's report). Besides the list they keep everything the normal boss drops, copied unchanged
  in the same groups (lib/loot_tables.py derive_heroic_copies): group 0's quest drops (the heads of Targorr, Kam and
  Bazil, the Hand of Dextren Ward, the Red Wool Bandana, all 100% or 80% / 40% quest required, handoff 3.5 rule 54),
  cloth, food and potions, and the world reference groups. Bazil's two companions (Defias Insurgent 1715 and Defias
  Convict 1711) are trash bodies: their heroic copies read the normal entry's lootid and keep the stock loot, and the
  hostages, guards and the kit's adds carry no loot (their templates name lootid 0). The heroic lootids are
  PREDICTIONS until the write run (lib/test_stormwind_stockade_loot.py `test_the_predicted_heroic_lootids_still_hold`
  fails loudly if the mint shifts).
- **Hard mode** (Bazil Thredd, Storm the Room, heroic only): group 3 of 310648 holds the three hard mode items
  (Stockade Guard's Lantern, Riot Leader's Whistle, Blade Left in the Dark) at Heroic Hard Mode with `LootMode` 2
  (`LOOT_MODE_HARD_MODE_1`). Bazil is the unit that dies last in the hard mode (Marzon escapes at his death and carries
  no loot, the guards yield or are gone); the loot bit is set by the instance at the hard mode pull (S0's loot bit,
  `DATA_HARD_MODE_VERDICT` armed), never in `JustDied`: `Unit::Kill` fills the loot first. The normal lootid gets no
  hard mode group. His heroic list (group 2) stays: a lit kill adds one of the three on top of it.
- **Kept** (a test lists them): the quest drops at 100% quest required (Head of Targorr 3630, Hand of Dextren Ward
  3628, Head of Deepfury 3640, Head of Bazil Thredd 2926) and the Red Wool Bandana 2909 (80% on Bruegal and Bazil, 40%
  on Dextren), every cloth, food and potion row in group 0, every world reference group (Targorr's 24059 / 24106 /
  24722, Dextren's and Kam's 24059 / 24722, Hamhock's and Bazil's lists, Bruegal's World Loot Level 25 in group 5), and
  the trash (Defias Prisoner, Captive, Inmate, Convict, Insurgent): all stock. **No tokens** (no set here), no flex
  copies, no chest (the stock chests share loot 4074 and are not touched).
- **The rare's roll**: Bruegal stands 30% of the time (S0's saved roll); when he is there he drops his list, so the
  rare keeps its own list on its own lootid.
"""

from lib.dsl.loot import (
    LOOT_MODE_HARD_MODE_1,
    boss_loot,
    remove_loot_rows,
)

# Each boss's list takes the first group the live normal rows leave free (the module docstring); Bruegal's stock group 1
# is exactly his three items and is replaced in place.
BRUEGAL_GROUP = 1
TARGORR_GROUP = 4
DEXTREN_GROUP = 3
KAM_GROUP = 5
HAMHOCK_GROUP = 2
BAZIL_GROUP = 2
HARD_MODE_GROUP = 3  # Bazil's heroic lootid: groups 0 and 1 are the copied stock rows, 2 his list

# Normal lootid, heroic lootid (the heroic body's own entry: the mint order of heroic_ids.lock, stormwind_stockade.py's
# `_HEROIC_ID` / `_HEROIC_LOOTID`), the list's group, the list (item() keys, source/items/stormwind_stockade.py).
BOSS_LISTS = (
    (1696, 310642, TARGORR_GROUP, (  # Targorr the Dread
        "stockade_the_last_word", "stockade_executioners_hood", "stockade_chopping_block_legplates",
        "stockade_death_row_shackles", "stockade_condemned_mans_cord", "stockade_token_of_the_reprieve",
    )),
    (1720, 310650, BRUEGAL_GROUP, (  # Bruegal Ironknuckle, the 30% rare: one of his three on every kill
        "stockade_jimmied_handcuffs", "stockade_prison_shank", "stockade_iron_knuckles",
    )),
    (1663, 310640, DEXTREN_GROUP, (  # Dextren Ward
        "stockade_gravedust_vestments", "stockade_corpse_handlers_gloves", "stockade_gnawed_greaves",
        "stockade_wards_powder_pipe", "stockade_risen_inmates_manacle", "stockade_morbents_last_draught",
    )),
    (1666, 310641, KAM_GROUP, (  # Kam Deepfury
        "stockade_kams_walking_stick", "stockade_dark_iron_riot_shield", "stockade_powder_burned_spaulders",
        "stockade_fuse_cord_belt", "stockade_sappers_blast_goggles", "stockade_thandol_span_charge",
    )),
    (1717, 310649, HAMHOCK_GROUP, (  # Hamhock
        "stockade_the_ham_hock", "stockade_stormcallers_knucklebone", "stockade_static_charged_hauberk",
        "stockade_catchers_gauntlets", "stockade_tossed_guardsmans_cloak", "stockade_hamhocks_bone_necklace",
    )),
    (1716, 310648, BAZIL_GROUP, (  # Bazil Thredd (his companions 1715 and 1711 keep their stock loot)
        "stockade_thredds_riot_blade", "stockade_wardens_riot_longbow", "stockade_smoke_filter_cowl",
        "stockade_insurgents_mantle", "stockade_stonemasons_leggings", "stockade_thredds_last_smoke_bomb",
        "stockade_cutthroats_throwing_knives",
    )),
)
for _normal, _heroic, _group, _items in BOSS_LISTS:
    boss_loot(_normal, _items, tier="normal", group=_group)
    boss_loot(_heroic, _items, tier="heroic", group=_group)

# Kam's Walking Stick (the stock 1% row, group 1 beside the two world reference pools) is on his list now.
remove_loot_rows(1666, (2280,), group=1,
                 why="Kam's Walking Stick 2280 is on his list now (the gear stage's item(base=2280))")

# Bazil's hard mode list (heroic only): one item on a lit kill, on top of his heroic item.
BAZIL_HEROIC = 310648
BAZIL_HARD_MODE = (
    "stockade_hm_stockade_guards_lantern", "stockade_hm_riot_leaders_whistle", "stockade_hm_blade_left_in_the_dark",
)
boss_loot(BAZIL_HEROIC, BAZIL_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP, loot_mode=LOOT_MODE_HARD_MODE_1)
