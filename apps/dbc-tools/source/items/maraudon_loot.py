"""
The Maraudon boss loot (WP L of the Maraudon build, after the Razorfen Downs, Razorfen Kraul, Blackfathom Deeps,
Wailing Caverns and Dire Maul loot modules): each encounter's approved list (docs/dungeons/maraudon-rework.md ## Loot,
decision 42, copied in docs/dungeons/dungeon-loot-vanilla.md "### Maraudon") as one loot group of equal-chance entries,
on the boss's normal lootid at the Normal tier and on the heroic body's own lootid at the Heroic tier (lib/dsl/loot.py,
lib/loot_tables.py). The 44 list items are declared by the gear stage (merged, #234) in maraudon_list_a.py (Noxxion,
Razorlash, Lord Vyletongue, Meshlok: 16), maraudon_list_b.py (Celebras, Rotgrip, Landslide: 14) and maraudon_list_c.py
(Gizlock, Theradras: 14); the five hard mode items in maraudon_hard_mode.py. The lists and groups below are checked
against the live tables (SELECT 2026-12-17).

- **Lists** (one item per kill, nine bodies, 44 items): Noxxion 4, Razorlash 5, Lord Vyletongue 4, Meshlok the
  Harvester 3 (the 15% rare), Celebras the Cursed 5, Rotgrip 4, Landslide 5, Tinkerer Gizlock 5 and Princess Theradras
  9. Every body but Theradras has its list in live **group 1**, which held only that body's stock list items (the 33
  stock alters: Noxious Shooter 20% and Gatorbite Axe 20%, the rest at chance 0), so each list replaces it in place:
  nothing is cut and no `replaces_items` is needed. Every list is equal chance and always yields an item (the loot
  rule: the stock 20% rolls become equal-chance entries). Every group 0 row (the cloth and food, Theradric Crystal
  Carving at 80% quest required, the Celebrian Rod on Noxxion and Diamond on Vyletongue at 100% quest required, the
  gold and the stock drops) stays and rolls on top, and Meshlok's group 5 (world loot level 46, reference 1000246)
  stays too: the generic pools roll on top of a list, as the spec keeps them.
- **Theradras** rolls twice: her stock group 1 is a single reference row into reference 35009 (MinCount = MaxCount =
  2) over her seven stock items and the Blade of Eternal Darkness 17780 at 0.3%. Her nine items are one pool of two
  distinct picks (`picks=2`, ids 1702000 normal and 1702001 heroic, the first ids of `loot_reference`'s `more:` range
  1702000-1702999): the reference row replaces the stock one (`replaces_references=(35009,)`) and the stock pool is
  deleted, since nothing else rolls it (`remove_reference_pool`). That removes the stock **Blade 17780** from her normal
  and her heroic loot (gear G2 A, HANDOFF 7 #17 A): the hard mode list carries the new Blade (`mara_hm_blade_of_eternal_
  darkness`), and the stock item row stays as it is. Nothing else drops 17780 (live scan of every loot table, SELECT
  2026-12-17).
- **Heroic bodies** (source/world/heroic_ids.lock; `_HEROIC_ID` of source/world/dungeons/maraudon.py) drop from their
  own lootid (`_HEROIC_BOSS_OWN_LOOT = True` and `_HEROIC_LOOTID`, flipped by this WP at the request of H's report: the
  nine bosses 12201, 12203, 12225, 12236, 12237, 12258, 13282, 13596, 13601). Besides the list they keep everything the
  normal boss drops, copied unchanged in the same groups (lib/loot_tables.py derive_heroic_copies): group 0's cloth,
  food, quest and stock rows, gold, Meshlok's group 5 pool. The heroic lootids are PREDICTIONS until the write run (all
  nine are stock entries, so the ids are the certain half of the mint: lib/test_mara_loot.py pins them to the dungeon
  file's table and, after the write run, to the lock). Kit units and the Khans carry nothing new.
- **Tokens**: none. Maraudon has no set ("No sets", the tracker), so no `set_token()` key is declared and no token
  rides a heroic lootid.
- **Quest drops stay** on the normal lootids and are never declared here (HANDOFF 2.6): the Theradric Crystal Carving
  (Twisted Evils) on every boss, the Rod and the Diamond (Legends of Maraudon), and the five Khans' gems and the
  Amulet of Spirits (the hard mode trigger's items: the Khans' group 0 stays). Quest reward items (`maraq_`) are Q's.
- **The five Khans** (13738-13742; F-1d, R-1-LOOT M1, provisional designer default A): each one's stock group 1 is
  cut (`remove_loot_group`). It held only reference rows into upstream Outland pools (Hellreaver 24044, Band of
  Renewal 24045, Khorium Inferno Band 24082, Flashing Living Ruby 24036, the Stars of Elune, Outland herbs), which the
  hard mode's ghosts now make farmable inside Maraudon on both difficulties (their heroic copies keep the normal
  lootid). The pools stay (Outland mobs roll them). Group 0 (the Khan's gem, the Carving, cloth, food) and the gold
  stay: the gems are the Amulet of Union's, the hard mode trigger. Blackrock Depths cut the same pools.
- **Hard mode** (Princess Theradras, Mother of the Centaur, heroic only; HANDOFF 3.7, rulings 9 and 23): group 2 of her
  heroic lootid holds the five hard mode items (Chain of the First Khans, Bond of Stone, Zaetar's Last Breath,
  Mother's Grief, the new Blade of Eternal Darkness) at the Heroic Hard Mode tier with `LootMode` 2
  (`LOOT_MODE_HARD_MODE_1`): one of the five on top of her heroic pair of list items. She is the one carrier (the
  unit that dies last: the five Khans fall before her Free phase and carry no hard mode loot), and the instance lights
  the bit on her body at the hard mode pull (instance_maraudon_rework.cpp `ApplyHardModeLoot` /
  `DungeonKit::SetHardModeLoot`), never in `JustDied` (`Unit::Kill` fills the loot first). The normal lootid gets no
  hard mode group. Group 2 is free on 12201: her live groups are 0 and 1.
- **Nothing is emptied**: no loot table or gold of any unit is cut (every list replaces its own group in place and
  the Khans keep their stock gold and gems), so no `lootid` or gold is zeroed.
- **Pools**: the only declared pools are Theradras's two (the picks pools above); the generic references stay.
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import LOOT_MODE_HARD_MODE_1, boss_loot, remove_loot_group, remove_reference_pool

_DUNGEON_FILE = Path(__file__).resolve().parents[1] / "world" / "dungeons" / "maraudon.py"


def _dungeon_text() -> str:
    return _DUNGEON_FILE.read_text(encoding="utf-8") if _DUNGEON_FILE.is_file() else ""


def _heroic_id_table(text: str) -> dict[int, int]:
    """The dungeon file's `_HEROIC_ID` (normal entry -> the heroic id the write run mints), {} when it has none."""
    found = re.search(r"^_HEROIC_ID(?:: [^=]+)? = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


HEROIC_ID = _heroic_id_table(_dungeon_text())

LIST_GROUP = 1  # every list: the live group 1 (the stock one is replaced in place)
HARD_MODE_GROUP = 2  # Theradras's live groups are 0 and 1
PICKS = 2  # Theradras rolls her list twice (two distinct items)
THERADRAS_STOCK_POOL = 35009  # her stock reference pool: seven list items and the Blade of Eternal Darkness (17780)
THERADRAS_POOL_NORMAL = 1702000  # loot_reference `more:` range 1702000-1702999, the first build to use it
THERADRAS_POOL_HEROIC = 1702001

# --- the encounters' lists (item() keys of maraudon_list_a.py / _b.py / _c.py, the gear stage's) -------------------

NOXXION = ("mara_noxious_shooter", "mara_heart_of_noxxion", "mara_noxxions_shackles", "mara_reabsorbed_grips")
RAZORLASH = (
    "mara_vinerot_sandals", "mara_phytoskin_spaulders", "mara_chloromesh_girdle", "mara_brusslehide_leggings",
    "mara_reaping_hook",
)
VYLETONGUE = (
    "mara_satyrs_lash", "mara_infernal_trickster_leggings", "mara_satyrmane_sash", "mara_smokeglass_band",
)
MESHLOK = ("mara_bloomsprout_headpiece", "mara_fungus_shroud_armor", "mara_natures_embrace")  # the 15% rare's three
CELEBRAS = (
    "mara_claw_of_celebras", "mara_grovekeepers_drape", "mara_soothsayers_headdress", "mara_cursebreaker_pauldrons",
    "mara_keepers_lucid_charm",
)
ROTGRIP = (
    "mara_gatorbite_axe", "mara_albino_crocscale_boots", "mara_rotgrip_mantle", "mara_bloodwater_gauntlets",
)
LANDSLIDE = (
    "mara_helm_of_the_mountain", "mara_rockgrip_gauntlets", "mara_cloud_stone", "mara_fist_of_stone",
    "mara_shardling_core",
)
GIZLOCK = (
    "mara_megashot_rifle", "mara_gizlocks_hypertech_buckler", "mara_inventors_focal_sword", "mara_minefield_stompers",
    "mara_dud_detonator",
)
THERADRAS = (  # two distinct picks per kill
    "mara_gemshard_heart", "mara_charstone_dirk", "mara_elemental_rockridge_leggings", "mara_blackstone_ring",
    "mara_bracers_of_the_stone_princess", "mara_eye_of_theradras", "mara_princess_theradras_scepter",
    "mara_mourners_stone_mantle", "mara_stonemothers_bindings",
)

# The five hard mode items (maraudon_hard_mode.py), one drops on a lit kill.
THERADRAS_HARD_MODE = (
    "mara_hm_chain_of_the_first_khans", "mara_hm_bond_of_stone", "mara_hm_zaetars_last_breath",
    "mara_hm_mothers_grief", "mara_hm_blade_of_eternal_darkness",
)

# normal lootid (the body's entry), the list. No body but Theradras drops a live stock item the list does not declare,
# so no `replaces_items` anywhere (see the module docstring).
BOSS_LISTS = (
    (13282, NOXXION),    # Noxxion
    (12258, RAZORLASH),  # Razorlash
    (12236, VYLETONGUE),  # Lord Vyletongue
    (12237, MESHLOK),    # Meshlok the Harvester (the 15% rare)
    (12225, CELEBRAS),   # Celebras the Cursed
    (13596, ROTGRIP),    # Rotgrip
    (12203, LANDSLIDE),  # Landslide
    (13601, GIZLOCK),    # Tinkerer Gizlock
)

for _normal, _items in BOSS_LISTS:
    boss_loot(_normal, _items, tier="normal", group=LIST_GROUP)
    boss_loot(HEROIC_ID[_normal], _items, tier="heroic", group=LIST_GROUP)

# Princess Theradras: two distinct items of her nine. The pool replaces the stock reference row into 35009 (which also
# held the stock Blade 17780: it leaves her normal and heroic loot for the hard mode list).
THERADRAS_ENTRY = 12201
boss_loot(THERADRAS_ENTRY, THERADRAS, tier="normal", group=LIST_GROUP, picks=PICKS, reference=THERADRAS_POOL_NORMAL,
          replaces_references=(THERADRAS_STOCK_POOL,))
boss_loot(HEROIC_ID[THERADRAS_ENTRY], THERADRAS, tier="heroic", group=LIST_GROUP, picks=PICKS,
          reference=THERADRAS_POOL_HEROIC)
remove_reference_pool(THERADRAS_STOCK_POOL, why="Theradras's nine-item pool replaces her two rolls on it; no other "
                                                "loot table rolls it, and the stock Blade of Eternal Darkness 17780 "
                                                "leaves with it (the hard mode list carries the new Blade)")

# Her hard mode list (heroic only): one of the five on a lit kill, on top of her heroic pair of list items.
boss_loot(HEROIC_ID[THERADRAS_ENTRY], THERADRAS_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP,
          loot_mode=LOOT_MODE_HARD_MODE_1)

# The five Khans' stock group 1 (SELECT 2026-12-17): reference rows only (Item = Reference), every one an upstream
# Outland pool. Cut on the normal lootid, which their heroic copies share; group 0 and the gold stay.
KHAN_TBC_REFERENCES = {
    13738: (24025, 24036, 24043, 24044, 24045),                         # Veng
    13739: (24036, 24041, 24042, 24043, 24044, 24045, 24082),           # Maraudos
    13740: (24036, 24037, 24039, 24040, 24041, 24043),                  # Magra
    13741: (24036, 24037, 24039, 24041),                                # Gelk
    13742: (24036, 24037, 24038, 24039, 24040, 24041, 24042, 24043),    # Kolk
}
for _khan, _refs in KHAN_TBC_REFERENCES.items():
    remove_loot_group(_khan, group=LIST_GROUP, replaces_references=_refs,
                      why="the Khan's upstream Outland pools (TBC blues, gems and herbs) leave a level 45 dungeon; "
                          "group 0 (his gem, the Carving) and the gold stay")
