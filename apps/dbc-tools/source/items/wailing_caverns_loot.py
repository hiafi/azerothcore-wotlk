"""
The Wailing Caverns boss loot (WP L of the Wailing Caverns build, after the Dire Maul, Stockade and Uldaman loot
modules): each encounter's approved list (docs/dungeons/wailing-caverns-rework.md ## Loot "Loot list", ruling 64, copied
in docs/dungeons/dungeon-loot-vanilla.md "### Wailing Caverns") as one loot group of equal-chance entries, on the
boss's normal lootid at the Normal tier and on the heroic body's own lootid at the Heroic tier (lib/dsl/loot.py,
lib/loot_tables.py). The 52 list items are declared in wailing_caverns_pit.py and wailing_caverns_chasm.py, the three
hard mode items in wailing_caverns_hard_mode.py (the gear stage, committed). HANDOFF section 7 #31 A (user, "all as
recommended") rules the carriers; the lists and groups below are checked against the live tables (SELECT 2026-12-09).

- **Lists** (one item per kill, nine encounters, 52 items): Lady Anacondra 5, Kresh 6, Lord Cobrahn 6 (the Gloves of
  the Fang among them), Lord Pythas 6, Skum 6, the Deviate Faerie Dragon (the rare) 3, Lord Serpentis 6, Verdan the
  Everliving 6 and Mutanus the Devourer 8. Every list is the boss's live **group 1**: the stock group 1 held only
  declared stock items (plus the two rows below), so each list replaces it in place, and no boss has a generic pool in
  group 1 to protect. The rare's world reference (1000219, group 5), Verdan's herb group (group 2) and every group 0
  row (cloth, food, the quest drops, Mutanus's Glowing Shard) are never touched.
- **Stock rows that leave group 1**: the **Seedcloud Buckler** 6630 on Verdan (cut, ruling 64: `replaces_items`) and the
  **Snakeskin Bag** 6446 on Lady Anacondra (HANDOFF #31 A: kept outside her group). The bag was a 10% member of her
  80 / 10 / 10 group; it is now an extra 10% drop in a group of its own (group 2, one `loot_chance()` row, on her normal
  lootid and her heroic one), so the list always yields an item and the bag rolls on top.
- **The Gloves of the Fang** (10413) leave the Druid of the Fang trash (3840, a 2.34% group 0 row, the only other
  source of any list item: live SELECT of every loot table) and are Lord Cobrahn's (a list item; the gear made them Bind
  on Pickup). The heroic Druid reads the normal lootid, so the one removal covers both difficulties.
- **Heroic bodies** (source/world/heroic_ids.lock; the heroic ids of the first write run, `_HEROIC_ID` of
  source/world/dungeons/wailing_caverns.py) drop from their own lootid (`_HEROIC_BOSS_OWN_LOOT = True` and
  `_HEROIC_LOOTID`, flipped by this WP at the request of H's report, the nine bosses above). Besides the list they keep
  everything the normal boss drops, copied unchanged in the same groups (lib/loot_tables.py derive_heroic_copies): group
  0's quest drops (the four Gems 100% quest required, the Deviate Hide 80% quest required, Mutanus's Glowing Shard),
  cloth, food, Verdan's herbs and the rare's world reference. The heroic lootids are PREDICTIONS until the write run
  (lib/test_wailing_caverns_loot.py `test_the_heroic_lootids_are_the_dungeon_files_predicted_mint`). The Nightmare
  Ectoplasm (5763) keeps its stock list on both difficulties (its quest drop, H's designer question 1) and every kit
  unit (the Dream Serpent, the pets, the Thorn, the Fragment) carries no loot.
- **Hard mode** (Mutanus, Wake Him All at Once, heroic only): group 2 of his heroic lootid (310732) holds the three
  hard mode items (Fragment of Nightmare, The Devourer's Maw, Waking Light) at the Heroic Hard Mode tier with
  `LootMode` 2 (`LOOT_MODE_HARD_MODE_1`), one of the three on top of his heroic list item. The bit is set by the
  instance at the pull (`ApplyHardModeLoot` / `HardModeLootLit` in instance_wailing_caverns_rework.cpp: lit while the
  pull is armed and he is not dead, so a stand-down after a wipe clears it, user U8), never in `JustDied`:
  `Unit::Kill` fills the loot first. The normal lootid gets no hard mode group (the hard mode is heroic only).
- **No pools, no chests, no tokens**: the list is the only gear a corpse drops, so no `reference_loot_template` pool is
  declared (the second `loot_reference` range 1702000-1702999 is open for the next build, source/ids.yaml `more:`).
  Dungeon quests keep their quest drops (the gems, the Deviate Hide, the Glowing Shard, the Wailing Essence on 5763).
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import LOOT_MODE_HARD_MODE_1, boss_loot, loot_chance, remove_loot_rows

_DUNGEON_FILE = Path(__file__).resolve().parents[1] / "world" / "dungeons" / "wailing_caverns.py"


def _dungeon_text() -> str:
    return _DUNGEON_FILE.read_text(encoding="utf-8") if _DUNGEON_FILE.is_file() else ""


def _heroic_id_table(text: str) -> dict[int, int]:
    """The dungeon file's `_HEROIC_ID` (normal entry -> the heroic id the write run mints), {} when it has none."""
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


HEROIC_ID = _heroic_id_table(_dungeon_text())

LIST_GROUP = 1  # every boss's list: the live group 1 (the stock one is replaced in place)
SNAKESKIN_BAG_GROUP = 2  # Lady Anacondra's live groups are 0 and 1
HARD_MODE_GROUP = 2  # Mutanus's live groups are 0 and 1

# --- the encounters' lists (item() keys of wailing_caverns_pit.py / wailing_caverns_chasm.py, the gear stage's) -------

ANACONDRA = (  # Snakeskin Bag stays outside the list
    "wc_serpents_shoulders", "wc_belt_of_the_fang", "wc_bramblethorn_legplates", "wc_sowers_handwraps",
    "wc_dreamseed_pendant",
)
KRESH = (
    "wc_worn_turtle_shell_shield", "wc_kreshs_back", "wc_ancient_shell_pauldrons", "wc_ricochet_greaves",
    "wc_snapjaw_cleaver", "wc_tidewashed_wristwraps",
)
COBRAHN = (  # the Gloves of the Fang moved here from the Druid of the Fang trash
    "wc_robe_of_the_moccasin", "wc_cobrahns_grasp", "wc_leggings_of_the_fang", "wc_gloves_of_the_fang",
    "wc_twin_soul_band", "wc_dreamfang",
)
PYTHAS = (
    "wc_armor_of_the_fang", "wc_stinging_viper", "wc_stormcallers_chain_hauberk", "wc_thunderclap_gauntlets",
    "wc_totem_of_the_gathering_storm", "wc_pythass_lightning_rod",
)
SKUM = (
    "wc_tail_spike", "wc_glowing_lizardscale_cloak", "wc_charged_scale_leggings", "wc_stampede_sabatons",
    "wc_sparking_pool_slippers", "wc_thunder_lizards_horn",
)
FAERIE_DRAGON = ("wc_firebelcher", "wc_feyscale_cloak", "wc_phase_shifted_bracers")  # the rare's three
SERPENTIS = (
    "wc_serpent_gloves", "wc_savage_trodders", "wc_venomstrike", "wc_footpads_of_the_fang", "wc_serpent_kings_crown",
    "wc_ripclaws_collar",
)
VERDAN = (  # the Seedcloud Buckler is cut (ruling 64)
    "wc_living_root", "wc_sporid_cape", "wc_overgrown_chestguard", "wc_grasping_vine_girdle", "wc_verdans_fist",
    "wc_idol_of_the_everliving",
)
MUTANUS = (
    "wc_slime_encrusted_pads", "wc_deep_fathom_ring", "wc_mutant_scale_breastplate", "wc_devourers_jawplate",
    "wc_leggings_of_the_long_sleep", "wc_nightmare_thorn", "wc_libram_of_the_awakening", "wc_naralexs_dreamcatcher",
)

# The three hard mode items (wailing_caverns_hard_mode.py), one drops on a lit kill.
MUTANUS_HARD_MODE = ("wc_hm_fragment_of_nightmare", "wc_hm_the_devourers_maw", "wc_hm_waking_light")

# normal lootid (the boss's entry), the list, the stock items the list drops on purpose (live group 1 rows no item()
# declares).
SEEDCLOUD_BUCKLER = 6630
SNAKESKIN_BAG = 6446
BOSS_LISTS = (
    (3671, ANACONDRA, (SNAKESKIN_BAG,)),  # Lady Anacondra
    (3653, KRESH, ()),                    # Kresh
    (3669, COBRAHN, ()),                  # Lord Cobrahn
    (3670, PYTHAS, ()),                   # Lord Pythas
    (3674, SKUM, ()),                     # Skum
    (5912, FAERIE_DRAGON, ()),            # the Deviate Faerie Dragon (rare)
    (3673, SERPENTIS, ()),                # Lord Serpentis
    (5775, VERDAN, (SEEDCLOUD_BUCKLER,)),  # Verdan the Everliving
    (3654, MUTANUS, ()),                  # Mutanus the Devourer
)

for _normal, _items, _dropped in BOSS_LISTS:
    boss_loot(_normal, _items, tier="normal", group=LIST_GROUP, replaces_items=_dropped)
    boss_loot(HEROIC_ID[_normal], _items, tier="heroic", group=LIST_GROUP, replaces_items=_dropped)

# The Snakeskin Bag (stock item, no tiers): an extra 10% drop outside Lady Anacondra's list, on both difficulties.
ANACONDRA_ENTRY = 3671
SNAKESKIN_BAG_CHANCE = 10
for _lootid in (ANACONDRA_ENTRY, HEROIC_ID[ANACONDRA_ENTRY]):
    loot_chance(_lootid, SNAKESKIN_BAG, SNAKESKIN_BAG_CHANCE, SNAKESKIN_BAG_GROUP, name="Snakeskin Bag")

# Mutanus's hard mode list (heroic only): one of the three on a lit kill, on top of his heroic list item.
MUTANUS_ENTRY = 3654
boss_loot(HEROIC_ID[MUTANUS_ENTRY], MUTANUS_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP,
          loot_mode=LOOT_MODE_HARD_MODE_1)

# The Gloves of the Fang leave the Druid of the Fang (3840; heroic 310738 reads this lootid). Its 2.34% row is the only
# other drop of a list item; the Gloves are Lord Cobrahn's list now.
DRUID_OF_THE_FANG = 3840
GLOVES_OF_THE_FANG = 10413
remove_loot_rows(DRUID_OF_THE_FANG, (GLOVES_OF_THE_FANG,), group=0,
                 why="the Gloves of the Fang are Lord Cobrahn's list item now (HANDOFF 7 #31 A, ruling 64)")
