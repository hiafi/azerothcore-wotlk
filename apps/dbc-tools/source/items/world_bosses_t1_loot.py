"""
The T1 world boss loot (the L work package of the world bosses build, after the Uldaman and Zul'Farrak loot modules):
the two approved lists of docs/dungeons/world-bosses-t1-rework.md ## Loot "Final list" (rulings 45 to 47; the items
are declared in world_bosses_t1.py, the gear stage): Azuregos (creature 6109) 10 items, Lord Kazzak (12397) 12.

**How a world boss drops its list.** Not as a loot group. The boss code (mod-dungeon-bosses WorldBosses/, the kit's
`AddDistinctLoot(me, listRef, count)`, called from `JustDied`) adds `max(1, floor(players / 5))` DISTINCT items drawn
with equal chance from a `reference_loot_template` Entry, one SELECT per kill (`Entry = list AND Reference = 0`, every
row an equal-chance entry, whatever its Chance, GroupId and LootMode). The count follows the fight's raid count, which
a loot table cannot see, so the list is a pool the code reads, not a group the engine rolls.

**The link.** The engine logs a boot error for a `reference_loot_template` Entry no loot table references ("isn't
reference and not referenced from loot"). So each pool is also referenced from its boss's lootid by one row that never
rolls: `boss_loot(picks=2, reference=<pool>, loot_mode=0x8000, hard_mode_only=True)` writes one grouped reference row
(MaxCount 2, Chance 0) at `LootMode` 0x8000. A world boss runs the default loot mode (1) and nothing sets bit 0x8000
(2, 4, 8 are the kit's hard mode and flex bits, 16 and 32 are other lists' and the Zul'Farrak quest drop), so the
engine skips the row and the list drops only through the kit. `picks=2` is the smallest value the DSL takes for a pool
(it needs `picks > 1` to write one); the number is never rolled.

- **Pool ids** (the `loot_reference` block of source/ids.yaml): Azuregos 1700900, Lord Kazzak 1700901. They sit at the
  top of the block on purpose: the other builds name "from 1700022" as the next free id, and a shipped id never moves.
  The boss code's `spec.lootListRef` must carry them (WorldBosses/boss_azuregos_rework.cpp and
  boss_lord_kazzak_rework.cpp: a shared-file request of this WP's report).
- **Pool rows** are the 10 and 12 items at the Normal tier (`base=` items: the stock entry; the two new ones 75264 and
  75265), group 1, Chance 0, `LootMode` 0x8000. A pool holds only equippable items (checked by lib/loot_tables.py).
- The stock **Azuregos list reference 34004** (the same 10 items; he rolled it twice, the same item could drop twice)
  is used by no other creature, so its pool is removed; the lists replace it.

**What goes (live SELECT 2026-12-02, creature_loot_template 6109 and 12397):**

  - Azuregos: the three ungrouped reference rows 34002 (3 rolls, the generic blue pool), 34003 (1 roll, the generic
    green pool) and 34004 (2 rolls, the epic list). The pools 34002 and 34003 stay: other creatures use them (the
    four Dragons of Nightmare, Gahz'ranka and others); only Azuregos's rows go.
  - Lord Kazzak: his ten epic rows on their own chances (Blazefury Medallion 2.41%, Empyrean Demolisher 21.28%,
    Amberseal Keeper 19.8%, Eskhandar's Pelt 17.72%, Ring of Entropy 7.23%, Doomhide Gauntlets 6.02%, Infernal
    Headcage 22.89%, Fel Infused Leggings 12.05%, Flayed Doomguard Belt 3.61%, Blacklight Bracer 3.61%), and the
    whole stock group 1: the 14 generic world references 24016 to 24053 (9.0% in all, the "9.5% generic world drop" of
    the doc). Those 14 pools stay: 15 to 265 other creatures each use them.

**What stays** (every row a test lists): Azuregos's Fiery Core (17010, 50%), Mature Blue Dragon Sinew (18704, 60%),
the two Sacks of Gems roll (reference 34010 x 2), the Molten recipe roll (reference 1701001, 20%), his gold and
his skinning (Blue Dragonscale); Lord Kazzak's Fiery Core, the Molten recipe roll, Demonic Rune (62.65%), Felcloth
(34.94%), The Eye of Shadow (18665, 40.96%, not a quest item), the five Sacks of Gems, and his 30 raw gem, recipe,
pattern and book rows on their own chances (group 0, 0.02% to 5.92%, 44.7% in all: direct rows, not generic pools, and
not named by the design as cut; a designer question of the report).

**Corpse size.** A corpse holds 18 loot rows (`MAX_NR_LOOT_ITEMS`). At 40 players a kill adds 8 list items; Azuregos's
side rolls fill at most 5 more rows (Fiery Core, Sinew, two sacks, the recipe) and Kazzak's at most 5 fixed ones (Fiery
Core, Rune, Felcloth, Eye, the recipe) plus the sacks and recipes that roll, each at a low chance: 18 is not reached
in practice, and the kit stops adding at the cap.
"""

from lib.dsl.loot import boss_loot, remove_loot_group, remove_loot_rows, remove_reference_pool

AZUREGOS = 6109
KAZZAK = 12397

# The pool Entries the boss code reads (WorldBossKit BossSpec.lootListRef): the top of the `loot_reference` block.
AZUREGOS_LIST_REF = 1700900
KAZZAK_LIST_REF = 1700901

# A LootMode bit no world boss ever sets: the pool's link rows never roll (see the docstring).
NEVER_SET = 0x8000
# The one group each lootid uses for the link. Lord Kazzak's group 1 is the generic world references, removed below.
LINK_GROUP = 2

AZUREGOS_LIST = (
    "wbt1_crystal_adorned_crown", "wbt1_drape_of_benediction", "wbt1_puissant_cape", "wbt1_unmelting_ice_girdle",
    "wbt1_leggings_of_arcane_supremacy", "wbt1_snowblind_shoes", "wbt1_fang_of_the_mystics",
    "wbt1_eskhandars_left_claw", "wbt1_typhoon", "wbt1_cold_snap",
)
KAZZAK_LIST = (
    "wbt1_infernal_headcage", "wbt1_soulbinder_chain_spaulders", "wbt1_eskhandars_pelt", "wbt1_blacklight_bracer",
    "wbt1_doomhide_gauntlets", "wbt1_flayed_doomguard_belt", "wbt1_fel_infused_leggings",
    "wbt1_legplates_of_the_tainted_scar", "wbt1_blazefury_medallion", "wbt1_ring_of_entropy",
    "wbt1_empyrean_demolisher", "wbt1_amberseal_keeper",
)

boss_loot(AZUREGOS, AZUREGOS_LIST, tier="normal", group=LINK_GROUP, picks=2, reference=AZUREGOS_LIST_REF,
          loot_mode=NEVER_SET, hard_mode_only=True)
boss_loot(KAZZAK, KAZZAK_LIST, tier="normal", group=LINK_GROUP, picks=2, reference=KAZZAK_LIST_REF,
          loot_mode=NEVER_SET, hard_mode_only=True)

# Azuregos: the generic blue (3 rolls) and green (1 roll) pools and the stock epic list (2 rolls of the same 10 items).
# The pools 34002 and 34003 stay for the creatures that use them; 34004 is his alone, replaced by the new pool.
STOCK_BLUE_POOL, STOCK_GREEN_POOL, STOCK_EPIC_POOL = 34002, 34003, 34004
remove_loot_rows(
    AZUREGOS, references=(STOCK_BLUE_POOL, STOCK_GREEN_POOL, STOCK_EPIC_POOL), group=0,
    why="the generic blue and green pools and the stock epic list go (spec ruling 45 to 47, handoff 3.2.7); the new "
        "list is dropped by the kit",
)
remove_reference_pool(STOCK_EPIC_POOL, why="Azuregos's epic list alone used it; the new list pool replaces it")

# Lord Kazzak: his ten epics on their own chances (the list drops them now). The Eye of Shadow 18665 is not one of the
# 22 items and stays at 40.96%.
KAZZAK_STOCK_EPICS = (
    17111,  # Blazefury Medallion
    17112,  # Empyrean Demolisher
    17113,  # Amberseal Keeper
    18204,  # Eskhandar's Pelt
    18543,  # Ring of Entropy
    18544,  # Doomhide Gauntlets
    18546,  # Infernal Headcage
    19133,  # Fel Infused Leggings
    19134,  # Flayed Doomguard Belt
    19135,  # Blacklight Bracer
)
remove_loot_rows(KAZZAK, KAZZAK_STOCK_EPICS, group=0,
                 why="the ten stock epics on their own chances are the list's now (spec ruling 45 to 47)")

# ... and the 14 generic world references (9.0%, group 1): the doc removes Kazzak's generic world drop.
KAZZAK_GENERIC_REFS = (24016, 24017, 24018, 24019, 24020, 24026, 24028, 24029, 24030, 24032, 24034, 24040, 24042, 24053)
remove_loot_group(KAZZAK, group=1, why="the generic world drop is removed (spec Loot, Generic pools)",
                  replaces_references=KAZZAK_GENERIC_REFS)
