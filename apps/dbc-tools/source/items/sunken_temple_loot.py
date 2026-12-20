"""
The Sunken Temple boss loot (WP L of the Sunken Temple build, after the Maraudon, Zul'Farrak and Dire Maul loot
modules): each fight's approved list (docs/dungeons/sunken-temple-rework.md ## Loot, decisions 63 and 64, copied in
docs/dungeons/dungeon-loot-vanilla.md "### Sunken Temple") on the boss's normal lootid at the Normal tier and on the
heroic body's own lootid at the Heroic tier (lib/dsl/loot.py, lib/loot_tables.py). The 51 list items are declared by the
gear stage (merged, #242) in sunken_temple_list_a.py (Dreamscythe 4, the Weaver 5, the pair 4, Atal'alarion 3),
sunken_temple_list_b.py (Jammal'an and Ogom 7, the Avatar 10) and sunken_temple_list_c.py (the Shade 8, the Defenders 8,
the Spawn 2); the seven hard mode items in sunken_temple_hard_mode.py (the Shade 3, Atal'alarion 4). The lists and
groups below are checked against the live tables (SELECT 2026-12-19) and the replayed pending SQL.

Rulings: HANDOFF 7 #25 A (items per kill) and #26 A (the Defenders), GEAR 10.3, the D3, D4 and D8 queue lines.

- **One item a kill** (group 1, equal chance, always yields): Dreamscythe (5721), the Weaver (5720), Hazzas (5722) and
  Atal'alarion (8580). The three dragons' stock row was a reference into the shared pool 35011 at 40% (eight stock
  alters, `replaces_references=(35011,)`): the pool leaves with the last of its four users and is deleted
  (`remove_reference_pool`). **The pair's list is on Hazzas** (STAGE-D3: Morphaz's corpse is moved back to the waking
  world and keeps his four stock quest rows (Tooth of Morphaz, Azure Key, Blood of Morphaz, Arcane Shard); his own
  group 1 row into 35011 goes (`remove_loot_group`), so nothing of the list drops from him).
- **Two items a kill, two distinct picks** (a reference pool with MinCount = MaxCount = 2, `boss_loot(picks=2)`): the
  Avatar of Hakkar (10, stock reference 35012 at MinCount = MaxCount = 2), the Shade of Eranikus (8, stock 35013 the
  same) and Jammal'an and Ogom (7, the stock group 1 held one of three on each corpse; two bodies, two items).
  Jammal'an and Ogom are one fight with credit and loot at the second death (STAGE-D4: the first corpse is loot mode
  0, no gold, no rows; whichever dies second is the carrier), so **the list sits on both lootids 5710 and 5711** with
  a pool each (a pool belongs to one list). The stock pools 35012 and 35013 are deleted once their only user is
  replaced; nothing else in any loot table names 35010-35013 (live scan of creature, gameobject, item, pickpocketing,
  skinning, fishing, disenchant, prospecting, milling, mail, spell, player and reference loot, SELECT 2026-12-19).
- **The Defenders (#26 A): one shared list, each Defender rolls it once at the stock 36%** (Zolo 5712, Gasher 5713,
  Loro 5714, Hukku 5715, Zul'Lor 5716, Mijan 5717: about two items across the six; the feathers stay stock). The stock
  row was a reference into 35010 at 36%; a list always yields, so the 36% is eight `loot_chance()` rows in group 1 at
  4.5% each (a `loot_chance()` group yields at most one of its rows, so a kill drops one of the eight 36% of the time,
  each item equally likely: the Zul'Farrak rares' mechanism). A `loot_chance()` row names an item_template entry, so
  each row carries the entry of its tier from source/items/item_ids.lock (the stock alters are their own Normal tier,
  the two adds and every Heroic tier are minted lines); the test pins every entry to the lock. Pool 35010 is deleted.
- **The Spawn of Hakkar** (5708, the stock rare patrol, #30 A): its two items keep their stock rates, 47.4333%
  Slitherscale Boots and 26.078% Wingveil Cloak, each in a group of its own (group 1 and 2), so the two still roll
  independently as the stock group 0 rows did (the Normal entry is the stock id, the Heroic entry the lock's). The
  stock group 0 rows go (`remove_loot_rows`), or the heroic copy of group 0 would carry the Normal tier; the
  world-drop group 5 and the other group 0 rows stay. Its heroic body takes its own lootid (the dungeon file's
  override) so the Heroic tier drops.
- **Hard modes** (heroic only, B22): one item of the carrier's own list at the Heroic Hard Mode tier, a `LootMode` 2
  group on top of the heroic list, group 2 (free live: the groups are 0 and 1). The Shade (3: the Dreamer's Lid,
  Waking Nightmare, Shroud of the Green Flight) and Atal'alarion (4: Seal of the First Chain, Band of the Banished,
  Jailer's Torc, Bloodletter's Fetish) are the carriers, the units that die last in their hard mode; the loot bit is
  lit by the instance (`ApplyHardModeLoot` at the pull or trigger, `SLOT_HM_SHADE` and `SLOT_HM_ATALALARION` at the
  kill), never in `JustDied`. The normal lootids get no hard mode group.
- **Heroic bodies** drop from their own lootid (`_HEROIC_BOSS_OWN_LOOT = True` and `_HEROIC_LOOTID` of the dungeon
  file: the 15 boss bodies 5709, 5710, 5711, 5712-5717, 5719-5722, 8443 and 8580, plus the Spawn). Besides the list
  they keep everything the normal boss drops, copied unchanged in the same groups (lib/loot_tables.py
  derive_heroic_copies): group 0's cloth, food, quest items and stock rows, gold, the Spawn's group 5 world pool. The
  heroic lootids are PREDICTIONS until the write run (H's `_HEROIC_ID` table; lib/test_sunk_loot.py pins them to the
  dungeon file's table and, after the write run, to the lock). Morphaz's heroic body copies group 0 only
  (`copy_normal_loot`): his quest items.
- **The Head of Jammal'an** (quest 1446, 100% quest required) is a live group 0 row on 5710 only. The second death may
  be either body, so Ogom needs the row too: it is hand SQL
  (data/sql/updates/pending_db_world/rev_loot_sunken_temple.sql; a quest row is group 0 and QuestRequired, which the
  DSL does not write) and the heroic copy follows from the replay.
- **Quest drops stay** and are never declared here (HANDOFF 2.6): the Head (both bodies), the Fetish of Hakkar (80%,
  both bodies), the class quest items on Morphaz, the Essence of Eranikus, the Essence of Hakkar, the Putrid
  Vine and the Defenders' feathers (100% quest required). Quest reward items (`sunkq_`) are Q's.
- **Tokens**: none. Sunken Temple has no set ("No sets", the tracker), so no `set_token()` key is declared.
- **Nothing is emptied**: every table keeps rows (the stock pools only go once their users are replaced), so no
  `lootid` or gold is zeroed. The first corpse of the pair is emptied by the script, not by data.
- **Pools** (`loot_reference` block, from 1702002): 1702002 Jammal'an and 1702003 Ogom (Normal), 1702004 and 1702005
  (Heroic), 1702006 the Avatar and 1702007 (Heroic), 1702008 the Shade and 1702009 (Heroic).
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import (
    LOOT_MODE_HARD_MODE_1,
    boss_loot,
    copy_normal_loot,
    loot_chance,
    remove_loot_group,
    remove_loot_rows,
    remove_reference_pool,
)

_ITEMS_DIR = Path(__file__).resolve().parent
_DUNGEON_FILE = _ITEMS_DIR.parent / "world" / "dungeons" / "sunken_temple.py"
_ITEM_LOCK = _ITEMS_DIR / "item_ids.lock"


def _dungeon_text() -> str:
    return _DUNGEON_FILE.read_text(encoding="utf-8") if _DUNGEON_FILE.is_file() else ""


def _heroic_id_table(text: str) -> dict[int, int]:
    """The dungeon file's `_HEROIC_ID` (normal entry -> the heroic id the write run mints), {} when it has none."""
    found = re.search(r"^_HEROIC_ID(?:: [^=]+)? = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


def _lock_entries() -> dict[tuple[str, str], int]:
    """item_ids.lock: (item key, tier) -> the item_template entry, the live (not retired) lines only."""
    out: dict[tuple[str, str], int] = {}
    if not _ITEM_LOCK.is_file():
        return out
    for line in _ITEM_LOCK.read_text(encoding="utf-8").splitlines():
        parts = line.split()
        if len(parts) < 3 or not parts[0].isdigit() or "retired" in parts[3:]:
            continue
        out[(parts[1], parts[2])] = int(parts[0])
    return out


HEROIC_ID = _heroic_id_table(_dungeon_text())
LOCK = _lock_entries()

LIST_GROUP = 1  # every list: the live group 1 (the stock rows are replaced in place)
HARD_MODE_GROUP = 2  # the Shade's and Atal'alarion's live groups are 0 and 1
PICKS = 2  # the pair, the Avatar and the Shade drop two distinct items a kill

# loot_reference `more:` range 1702000-1702999 (Maraudon took 1702000-1702001; this build from 1702002).
JAMMALAN_POOL_NORMAL, OGOM_POOL_NORMAL, JAMMALAN_POOL_HEROIC, OGOM_POOL_HEROIC = 1702002, 1702003, 1702004, 1702005
AVATAR_POOL_NORMAL, AVATAR_POOL_HEROIC = 1702006, 1702007
SHADE_POOL_NORMAL, SHADE_POOL_HEROIC = 1702008, 1702009

# The stock shared pools the lists replace: 35010 the Defenders', 35011 Dreamscythe, Weaver, Morphaz and Hazzas,
# 35012 the Avatar's, 35013 the Shade's. Each is deleted once its users are replaced.
DEFENDERS_STOCK_POOL, DRAGONS_STOCK_POOL, AVATAR_STOCK_POOL, SHADE_STOCK_POOL = 35010, 35011, 35012, 35013

# --- the lists (item() keys of sunken_temple_list_a.py / _b.py / _c.py, the gear stage's) --------------------------

DREAMSCYTHE = ("sunk_smoldering_claw", "sunk_firebreather", "sunk_nightfall_drape", "sunk_scalespitter")
WEAVER = (
    "sunk_drakestone", "sunk_dawnspire_cord", "sunk_drakeclaw_band", "sunk_fatebinders_knuckles",
    "sunk_fatebinders_needle",
)
MORPHAZ_HAZZAS = (
    "sunk_drakefang_butcher", "sunk_bloodfire_talons", "sunk_wingbolt_repeater", "sunk_idol_of_the_lucid_dream",
)
ATALALARION = ("sunk_atalalarions_tusk_ring", "sunk_headspike", "sunk_darkwater_bracers")
JAMMALAN_OGOM = (  # seven items, two distinct picks a kill from the second body to die
    "sunk_vestments_of_the_atalai_prophet", "sunk_kilt_of_the_atalai_prophet", "sunk_gloves_of_the_atalai_prophet",
    "sunk_blade_of_the_wretched", "sunk_fist_of_the_damned", "sunk_eater_of_the_dead",
    "sunk_libram_of_the_prophets_sermon",
)
AVATAR = (
    "sunk_might_of_hakkar", "sunk_windscale_sarong", "sunk_featherskin_cape", "sunk_spire_of_hakkar",
    "sunk_warriors_embrace", "sunk_bloodshot_greaves", "sunk_embrace_of_the_wind_serpent", "sunk_bloodkeepers_maul",
    "sunk_vial_of_corrupted_blood", "sunk_totem_of_the_soulflayer",
)
SHADE = (
    "sunk_dire_nail", "sunk_the_dragons_eye", "sunk_horns_of_eranikus", "sunk_crest_of_supremacy",
    "sunk_rod_of_corrosion", "sunk_tooth_of_eranikus", "sunk_dragons_call", "sunk_shed_scale_of_the_dreamer",
)
DEFENDERS = (  # the shared list: each Defender rolls it once at 36%
    "sunk_atalai_spaulders", "sunk_atalai_breastplate", "sunk_atalai_leggings", "sunk_atalai_boots",
    "sunk_atalai_gloves", "sunk_atalai_wardens_gauntlets", "sunk_atalai_wardens_hide_belt", "sunk_atalai_girdle",
)
# The Spawn of Hakkar's two items, with the stock chance of their live group 0 rows (SELECT 2026-12-19).
SPAWN = (("sunk_slitherscale_boots", 47.4333, 1, 10801), ("sunk_wingveil_cloak", 26.078, 2, 10802))

# The hard mode lists (sunken_temple_hard_mode.py): one item on a lit kill.
SHADE_HARD_MODE = ("sunk_hm_the_dreamers_lid", "sunk_hm_waking_nightmare", "sunk_hm_shroud_of_the_green_flight")
ATALALARION_HARD_MODE = (
    "sunk_hm_seal_of_the_first_chain", "sunk_hm_band_of_the_banished", "sunk_hm_jailers_torc",
    "sunk_hm_bloodletters_fetish",
)

# --- the bodies (normal entry = the lootid; the heroic body's lootid is its own heroic entry, `_HEROIC_ID`) ---------

DREAMSCYTHE_ENTRY, WEAVER_ENTRY, MORPHAZ_ENTRY, HAZZAS_ENTRY = 5721, 5720, 5719, 5722
JAMMALAN_ENTRY, OGOM_ENTRY, AVATAR_ENTRY, SHADE_ENTRY, ATALALARION_ENTRY = 5710, 5711, 8443, 5709, 8580
SPAWN_ENTRY = 5708
DEFENDER_ENTRIES = (5712, 5713, 5714, 5715, 5716, 5717)  # Zolo, Gasher, Loro, Hukku, Zul'Lor, Mijan

# normal lootid, the list: one equal-chance item a kill. Dreamscythe's, the Weaver's and Hazzas's stock group 1 row
# was a reference into the shared pool 35011 (replaced); Atal'alarion's group 1 held his three stock items (owned, in
# place).
ONE_ITEM_LISTS = (
    (DREAMSCYTHE_ENTRY, DREAMSCYTHE, (DRAGONS_STOCK_POOL,)),
    (WEAVER_ENTRY, WEAVER, (DRAGONS_STOCK_POOL,)),
    (HAZZAS_ENTRY, MORPHAZ_HAZZAS, (DRAGONS_STOCK_POOL,)),
    (ATALALARION_ENTRY, ATALALARION, ()),
)
for _normal, _items, _stock in ONE_ITEM_LISTS:
    boss_loot(_normal, _items, tier="normal", group=LIST_GROUP, replaces_references=_stock)
    boss_loot(HEROIC_ID[_normal], _items, tier="heroic", group=LIST_GROUP)

# Morphaz drops no list (it is Hazzas's) and keeps the class quest items of group 0: his group 1 row into 35011 goes.
remove_loot_group(MORPHAZ_ENTRY, group=LIST_GROUP, replaces_references=(DRAGONS_STOCK_POOL,),
                  why="the pair's list is Hazzas's (STAGE-D3, HANDOFF 7 #2 A): Morphaz keeps his quest items only")
copy_normal_loot(HEROIC_ID[MORPHAZ_ENTRY], why="Morphaz's heroic body drops his quest items only; the pair's list is "
                                               "on Hazzas (STAGE-D3)")
remove_reference_pool(DRAGONS_STOCK_POOL, why="Dreamscythe's, the Weaver's and Hazzas's lists replace their rolls on "
                                              "it and Morphaz's row goes: nothing else rolls it")

# Two distinct picks a kill. The pair's list is on both bodies (the second to die carries the kill: a pool each).
boss_loot(JAMMALAN_ENTRY, JAMMALAN_OGOM, tier="normal", group=LIST_GROUP, picks=PICKS,
          reference=JAMMALAN_POOL_NORMAL)
boss_loot(HEROIC_ID[JAMMALAN_ENTRY], JAMMALAN_OGOM, tier="heroic", group=LIST_GROUP, picks=PICKS,
          reference=JAMMALAN_POOL_HEROIC)
boss_loot(OGOM_ENTRY, JAMMALAN_OGOM, tier="normal", group=LIST_GROUP, picks=PICKS, reference=OGOM_POOL_NORMAL)
boss_loot(HEROIC_ID[OGOM_ENTRY], JAMMALAN_OGOM, tier="heroic", group=LIST_GROUP, picks=PICKS,
          reference=OGOM_POOL_HEROIC)

boss_loot(AVATAR_ENTRY, AVATAR, tier="normal", group=LIST_GROUP, picks=PICKS, reference=AVATAR_POOL_NORMAL,
          replaces_references=(AVATAR_STOCK_POOL,))
boss_loot(HEROIC_ID[AVATAR_ENTRY], AVATAR, tier="heroic", group=LIST_GROUP, picks=PICKS,
          reference=AVATAR_POOL_HEROIC)
remove_reference_pool(AVATAR_STOCK_POOL, why="the Avatar's ten-item pool replaces his two rolls on it; nothing else "
                                             "rolls it")

boss_loot(SHADE_ENTRY, SHADE, tier="normal", group=LIST_GROUP, picks=PICKS, reference=SHADE_POOL_NORMAL,
          replaces_references=(SHADE_STOCK_POOL,))
boss_loot(HEROIC_ID[SHADE_ENTRY], SHADE, tier="heroic", group=LIST_GROUP, picks=PICKS, reference=SHADE_POOL_HEROIC)
remove_reference_pool(SHADE_STOCK_POOL, why="the Shade's eight-item pool replaces his two rolls on it; nothing else "
                                            "rolls it")

# The hard mode lists: group 2, LootMode 2, on the carrier's heroic lootid only, on top of its heroic list.
boss_loot(HEROIC_ID[SHADE_ENTRY], SHADE_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP,
          loot_mode=LOOT_MODE_HARD_MODE_1)
boss_loot(HEROIC_ID[ATALALARION_ENTRY], ATALALARION_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP,
          loot_mode=LOOT_MODE_HARD_MODE_1)


# --- chance rows: the Defenders and the Spawn (a `loot_chance()` row names the entry of its tier) ------------------


def tier_entry(key: str, tier: str) -> int:
    """The item_template entry of `key` at `tier` from item_ids.lock (a stock alter's Normal tier is its stock id)."""
    return LOCK[(key, tier)]


DEFENDER_DROP_CHANCE = 36.0  # the stock 36% (#26 A): once per Defender, the whole shared list
DEFENDER_ROW_CHANCE = DEFENDER_DROP_CHANCE / len(DEFENDERS)  # 4.5% a row, at most one row a kill

for _normal in DEFENDER_ENTRIES:
    for _key in DEFENDERS:
        _replaces = (DEFENDERS_STOCK_POOL,) if _key == DEFENDERS[0] else ()
        loot_chance(_normal, tier_entry(_key, "normal"), DEFENDER_ROW_CHANCE, LIST_GROUP, name=_key,
                    replaces_references=_replaces)
        loot_chance(HEROIC_ID[_normal], tier_entry(_key, "heroic"), DEFENDER_ROW_CHANCE, LIST_GROUP,
                    name=f"{_key} (Heroic)")
remove_reference_pool(DEFENDERS_STOCK_POOL, why="the six Defenders roll the shared list as chance rows now (#26 A); "
                                                "nothing else rolls it")

remove_loot_rows(SPAWN_ENTRY, tuple(stock for _key, _chance, _group, stock in SPAWN), group=0,
                 why="the Spawn's two items are chance rows in groups of their own (the heroic copy of group 0 must "
                     "not carry the Normal tier)")
for _key, _chance, _group, _stock in SPAWN:
    loot_chance(SPAWN_ENTRY, tier_entry(_key, "normal"), _chance, _group, name=_key)
    loot_chance(HEROIC_ID[SPAWN_ENTRY], tier_entry(_key, "heroic"), _chance, _group, name=f"{_key} (Heroic)")
