"""
The Blackfathom Deeps boss loot (WP L of the Blackfathom Deeps build, after the Razorfen Kraul, Wailing Caverns, Dire
Maul, Stockade and Uldaman loot modules): each encounter's approved list (docs/dungeons/blackfathom-deeps-rework.md
## Loot "Loot list", ruling 58, copied in docs/dungeons/dungeon-loot-vanilla.md "### Blackfathom Deeps") as one loot
group of equal-chance entries, on the boss's normal lootid at the Normal tier and on the heroic body's own lootid at
the Heroic tier (lib/dsl/loot.py, lib/loot_tables.py). The 46 list items are declared in blackfathom_deeps_shallows.py
(Baron Aquanis, Ghamoo-ra, Lady Sarevess, Gelihast: 21) and blackfathom_deeps_depths.py (Lorgus Jett, Kelris, Old
Serra'kis, Aku'mai: 25), the three hard mode items in blackfathom_deeps_hard_mode.py (the gear stage, merged, #206).
The lists and groups below are checked against the live tables (SELECT 2026-12-11).

- **Lists** (one item per kill, eight encounters, 46 items): Baron Aquanis 4, Ghamoo-ra 5, Lady Sarevess 6, Gelihast 6,
  Lorgus Jett 5, Twilight Lord Kelris 6, Old Serra'kis 6 and Aku'mai 8. Six bosses have their list in live **group 1**:
  the stock group 1 held only declared stock items (the 15 alters), so each list replaces it in place, nothing is cut
  and no `replaces_items` is needed. **Lorgus Jett** has no stock item and his live groups are 0 (27 rows: the eight
  world rares and 19 unnamed extras, see below) and 5 (the generic reference 1000324 at chance 0), so his list takes the
  free group 1. **Baron Aquanis** has no stock item either, but his live group 1 is three generic world references
  (24064, 24066 and 24068: chances 1, 0.5 and 1) that keep rolling on top of the list ("Keep, on top"), so his list is
  **group 2** (Roogug's shape at Razorfen Kraul). Every group 0 quest row (Sarevess's Corrupted Brain Stem 80%,
  Kelris's Head 100%), every world rare, the other bosses' cloth rows and Serra'kis's reference 24070 stay (Baron's and
  Lorgus's unnamed extras go, below).
- **Baron Aquanis's live extras** (HANDOFF 2.6, FS flag 11, section 7 of FACTS-STOCK): beside the globe, the six world
  rares and the three generic references the spec ("only world rares and generic green pools") never names, his live
  group 0 holds nine more rows: Bubbling Water 9451 (22.3%), Elemental Water 7070 (3.4%), Moss Agate 1206, Lesser
  Moonstone 1705, Jade 1529, the Large Red Sack 857, the Large Green Sack 5575, a Heavy Bronze Lockbox 4633 and a
  Formula: Enchant Cloak - Lesser Shadow Resistance 11098. They go (`remove_loot_rows`): a boss whose designed reward is
  one gear piece does not also hand out bubbling water, and the heroic copy of group 0 is made without them
  (lib/loot_tables.py derive_heroic_copies skips a removed row). The globe (16782, 100%) and the six world rares (1454,
  1481, 1491, 2271, 3414, 3416) stay.
- **Lorgus Jett's live extras** (user ruling 2026-12-11, R-1-LOOT M2 option A: remove, as Baron's): beside the eight
  world rares the spec names (1454, 1486, 2271, 3413 to 3417), his live group 0 holds 19 rows it never names: Silk
  Cloth 4306 (24.1%), Wool Cloth 2592 (10.4%), Dwarven Mild 422, Melon Juice 1205, Linen Cloth 2589, six herbs (2449,
  2450, 2452, 2453, 3355, 3356), four stones and gems (2835, 2836, 5498, 5500) and four foods (3770, 4538, 4542, 4606).
  They go (`remove_loot_rows`), for the same reason as Baron's; the eight world rares stay and the heroic copy of group
  0 is made without the removed rows. (The review and the ruling said 18; the live SELECT of 2026-12-11 has 19.)
- **The globe** (Strange Water Globe 16782) stays on Baron's normal lootid, group 0, 100%, as the quest drop it is (rule
  54, HANDOFF 2.6): the heroic body copies it (derive_heroic_copies). Its Horde-only loot condition is Q's to remove
  (the dungeon quests WP); this file touches no condition. The other quest drops stay on the normal lootids as well:
  the Lorgalis Manuscript 5359 (the Pitted Iron Chest, gameobject loot 2774), the Twilight Pendants 5879 and Corrupted
  Brain Stems 5952 (trash and Sarevess), the Head of Kelris 5881 and the Fathom Core 16762 (the Fathom Stone, the pool
  floor): none is declared here.
- **Heroic bodies** (source/world/heroic_ids.lock; `_HEROIC_ID` of source/world/dungeons/blackfathom_deeps.py) drop
  from their own lootid (`_HEROIC_BOSS_OWN_LOOT = True` and `_HEROIC_LOOTID`, flipped by this WP at the request of H's
  report, item 9: the eight bosses). Besides the list they keep everything the normal boss drops, copied unchanged in
  the same groups (lib/loot_tables.py derive_heroic_copies). The heroic lootids are PREDICTIONS until the write run
  (all eight are stock entries, so the stock half of the mint, which the replay recomputes: STAGE-H; lib/
  test_blackfathom_deeps_loot.py `test_the_heroic_lootids_are_the_dungeon_files_predicted_mint`). Every other heroic
  copy (trash, the adds) reads its normal row's lootid and drops what that holds. The kit helpers and adds carry no loot
  (the two Fires wave copies 301920 and 301921 keep their stock lootids 4825 and 4823 by design: S0; no declaration
  names them).
- **Hard mode** (Aku'mai, The Void, heroic only; HANDOFF 3.7, rulings 50-57): group 2 of her heroic lootid (310823)
  holds the three hard mode items (Void-touched Fang, Cloak of Dark Protection, Vial of Clean Water) at the Heroic Hard
  Mode tier with `LootMode` 2 (`LOOT_MODE_HARD_MODE_1`), one of the three on top of her heroic list item. She is the
  one carrier: the Void's Voidspawn and globules carry no loot, and the instance sets the bit on her body at the hard
  mode pull, never in `JustDied` (`Unit::Kill` fills the loot first; `DungeonKit::SetHardModeLoot(akumai, ...)` in
  instance_blackfathom_deeps_rework.cpp `ApplyVoidLoot`). The normal lootid gets no hard mode group (heroic only).
- **No pools, no chests, no tokens**: the list is the only gear a corpse drops, so no `reference_loot_template` pool is
  declared. The Lorgalis Manuscript's chest is the quest's, not a gear source.
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import LOOT_MODE_HARD_MODE_1, boss_loot, remove_loot_rows

_DUNGEON_FILE = Path(__file__).resolve().parents[1] / "world" / "dungeons" / "blackfathom_deeps.py"


def _dungeon_text() -> str:
    return _DUNGEON_FILE.read_text(encoding="utf-8") if _DUNGEON_FILE.is_file() else ""


def _heroic_id_table(text: str) -> dict[int, int]:
    """The dungeon file's `_HEROIC_ID` (normal entry -> the heroic id the write run mints), {} when it has none."""
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


HEROIC_ID = _heroic_id_table(_dungeon_text())

LIST_GROUP = 1  # every list but Baron's: the live group 1 (the stock one is replaced in place) or a free group 1
BARON_GROUP = 2  # Baron's live group 1 is three generic world references that keep rolling
HARD_MODE_GROUP = 2  # Aku'mai's live groups are 0 and 1

# --- the encounters' lists (item() keys of blackfathom_deeps_shallows.py / blackfathom_deeps_depths.py, the gear) ---

BARON = (  # no stock item
    "bfd_swellwater_mantle", "bfd_stepping_stone_treads", "bfd_floodtide_legguards", "bfd_barons_frozen_signet",
)
GHAMOORA = (
    "bfd_tortoise_armor", "bfd_ghamooras_bind", "bfd_snappers_shellguard", "bfd_spinshell_pauldrons",
    "bfd_geyser_stone",
)
SAREVESS = (
    "bfd_naga_battle_gloves", "bfd_naga_heartpiercer", "bfd_darkwater_talwar", "bfd_sea_witchs_diadem",
    "bfd_chilled_scale_leggings", "bfd_stormfork_wand",
)
GELIHAST = (
    "bfd_reef_axe", "bfd_algae_fists", "bfd_netcord_belt", "bfd_oracles_tidewrap", "bfd_murloc_chieftains_spear",
    "bfd_puffer_bladder",
)
LORGUS = (  # no stock item
    "bfd_stormcall_shoulderguards", "bfd_earthed_sabatons", "bfd_jetts_overloaded_mace", "bfd_static_loop",
    "bfd_totem_of_the_full_charge",
)
KELRIS = (
    "bfd_rod_of_the_sleepwalker", "bfd_gaze_dreamer_pants", "bfd_dreamers_cowl", "bfd_nightmares_edge",
    "bfd_lucid_pendant", "bfd_twilight_dreamstone",
)
SERAKIS = (
    "bfd_glowing_thresher_cape", "bfd_bands_of_serrakis", "bfd_bite_of_serrakis", "bfd_threshfin_hide_legguards",
    "bfd_murkwater_coif", "bfd_idol_of_the_thresher",
)
AKUMAI = (
    "bfd_strike_of_the_hydra", "bfd_leech_pants", "bfd_moss_cinch", "bfd_corroded_scale_breastplate",
    "bfd_slippers_of_clean_water", "bfd_hydrascale_cloak", "bfd_libram_of_the_sunken_moon", "bfd_fang_of_akumai",
)

# The three hard mode items (blackfathom_deeps_hard_mode.py), one drops on a lit kill.
AKUMAI_HARD_MODE = ("bfd_hm_void_touched_fang", "bfd_hm_cloak_of_dark_protection", "bfd_hm_vial_of_clean_water")

# normal lootid (the boss's entry), the list, its group. No boss drops a live stock item the list does not declare, so
# no `replaces_items` anywhere (see the module docstring).
BOSS_LISTS = (
    (12876, BARON, BARON_GROUP),       # Baron Aquanis
    (4887, GHAMOORA, LIST_GROUP),      # Ghamoo-ra
    (4831, SAREVESS, LIST_GROUP),      # Lady Sarevess
    (6243, GELIHAST, LIST_GROUP),      # Gelihast
    (12902, LORGUS, LIST_GROUP),       # Lorgus Jett
    (4832, KELRIS, LIST_GROUP),        # Twilight Lord Kelris
    (4830, SERAKIS, LIST_GROUP),       # Old Serra'kis
    (4829, AKUMAI, LIST_GROUP),        # Aku'mai
)

for _normal, _items, _group in BOSS_LISTS:
    boss_loot(_normal, _items, tier="normal", group=_group)
    boss_loot(HEROIC_ID[_normal], _items, tier="heroic", group=_group)

# Aku'mai's hard mode list (heroic only): one of the three on a lit kill, on top of her heroic list item.
AKUMAI_ENTRY = 4829
boss_loot(HEROIC_ID[AKUMAI_ENTRY], AKUMAI_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP,
          loot_mode=LOOT_MODE_HARD_MODE_1)

# Baron's nine live extras (group 0) leave: the module docstring. The globe, the six world rares and the generic
# references stay. The heroic copy of group 0 is made without them.
BARON_ENTRY = 12876
BARON_EXTRAS = (857, 1206, 1529, 1705, 4633, 5575, 7070, 9451, 11098)
remove_loot_rows(BARON_ENTRY, BARON_EXTRAS, group=0,
                 why="the live extras (Bubbling Water, Elemental Water, gems, sacks, a lockbox, a formula) are not in "
                     "the designed loot: four list items, the globe, the world rares and the generic pools")

# Lorgus Jett's 19 live extras (group 0) leave, user ruling 2026-12-11 (R-1-LOOT M2 option A): the module docstring. The
# eight world rares (1454, 1486, 2271, 3413 to 3417) stay.
LORGUS_ENTRY = 12902
LORGUS_EXTRAS = (
    4306, 2592, 422, 1205, 2589,                # Silk Cloth, Wool Cloth, Dwarven Mild, Melon Juice, Linen Cloth
    2449, 2450, 2452, 2453, 3355, 3356,         # six herbs
    2835, 2836, 5498, 5500,                     # stones and gems
    3770, 4538, 4542, 4606,                     # food
)
remove_loot_rows(LORGUS_ENTRY, LORGUS_EXTRAS, group=0,
                 why="the live extras (cloth, herbs, stones, gems, food) are not in the designed loot: five list "
                     "items, the world rares and the generic pool")
