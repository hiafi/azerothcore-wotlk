"""
The Razorfen Kraul boss loot (WP L of the Razorfen Kraul build, after the Wailing Caverns, Dire Maul, Stockade and
Uldaman loot modules): each encounter's approved list (docs/dungeons/razorfen-kraul-rework.md ## Loot "Loot list",
ruling 36, copied in docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Kraul") as one loot group of equal-chance
entries, on the boss's normal lootid at the Normal tier and on the heroic body's own lootid at the Heroic tier
(lib/dsl/loot.py, lib/loot_tables.py). The 44 list items are declared in razorfen_kraul_trunk.py and
razorfen_kraul_warrens.py, the three hard mode items in razorfen_kraul_hard_mode.py (the gear stage, merged).
HANDOFF section 7 #36 A (user, "all as recommended") rules the carriers; the lists and groups below are checked against
the live tables (SELECT 2026-12-10).

- **Lists** (one item per kill, nine encounters, 44 items): Roogug 5, Death Speaker Jargba 5, Aggem Thorncurse 5,
  Overlord Ramtusk 6, Earthcaller Halmgar (rare) 2, Agathelos the Raging 6, the Blind Hunter (rare) 3, Charlga
  Razorflank 8 and The Tainted Blood 4. Every boss but Roogug has its list in live **group 1**: the stock group 1 held
  only declared stock items (the 16 alters), so each list replaces it in place, nothing is cut and no `replaces_items`
  is needed. **Roogug** has no stock item, and his live group 1 is four generic world drop references (24058, 24064,
  24066 and 24068: chances 5, 1, 0.5 and 1) that must keep rolling on top of the list, so his list is **group 2** (the
  Ragefire Chasm and Stratholme shape); his group 0 (the Vial of Phlogiston at 100% quest required, Treshala's Pendant,
  cloth, food) is never touched. The rares' world references (1000227 on the Blind Hunter, 1000327 on Halmgar, group 5)
  and every group 0 row (cloth, food, Treshala's Pendant, Charlga's Heart, Medallion and the Small Scroll) stay.
- **Thornspike** (6681) was Aggem's only item: a 100% row of his **group 0**, outside any list. The list takes it as one
  of five (rfk_thornspike), so the group 0 row goes (`remove_loot_rows`): left in place it would drop on every kill on
  top of the list item, a second copy through a second group (the BRD duplicate-item rule). The heroic copy of group 0
  is made without it (lib/loot_tables.py derive_heroic_copies skips a removed row).
- **Heroic bodies** (source/world/heroic_ids.lock; `_HEROIC_ID` of source/world/dungeons/razorfen_kraul.py) drop from
  their own lootid (`_HEROIC_BOSS_OWN_LOOT = True` and `_HEROIC_LOOTID`, flipped by this WP at the request of H's
  report: the eight bosses above plus The Tainted Blood). Besides the list they keep everything the normal boss drops,
  copied unchanged in the same groups (lib/loot_tables.py derive_heroic_copies): group 0's quest drops (Razorflank's
  Heart and Medallion, the Vial of Phlogiston, Treshala's Pendant), cloth, food, Charlga's Small Scroll, Roogug's
  generic references and the rares' world references. The heroic lootids are PREDICTIONS until the write run (the kit
  units' part of the mint, STAGE-H; lib/test_razorfen_kraul_loot.py
  `test_the_heroic_lootids_are_the_dungeon_files_predicted_mint`). Every other heroic copy (trash, the adds) reads its
  normal row's lootid and drops what that holds. Kit units carry no loot.
- **The Tainted Blood** (301898, the optional mini boss of the lower caves): no stock row, no stock lootid (its
  template row has `lootid` 0 until the shared-file request in STAGE-L-REPORT lands: **normal lootid 301898**), so its
  list is declared on 301898 and on its heroic body's own lootid. Its four items drop on **every difficulty**
  (group 1). On heroic it also drops the **trigger vial** (group 2, below), one per kill.
- **The trigger vial** (Vial of Tainted Blood, the build's own non-equippable item, D8H's file
  source/items/razorfen_kraul_x_hard_mode_trigger.py `TRIGGER_VIAL`, key `rfkt_vial_of_tainted_blood`; **not** the gear
  stage's hard mode trinket `rfk_hm_vial_of_tainted_blood`, a different item of the same name, HANDOFF 7 #36): a
  100% `loot_chance()` row in group 2 of The Tainted Blood's heroic lootid. A group of one row at 100% yields it on
  every heroic kill, once ("one per kill"); the normal lootid has no vial. The item is a hand-picked entry (70920 in
  RazorfenKraul's CharlgaHardModeLogic.h `ITEM_TRIGGER_VIAL`), not an `item()` key, so the row names the entry:
  `TRIGGER_VIAL` below is the contract with D8H (lib/test_razorfen_kraul_loot.py pins it to D8H's file once that
  exists).
- **Hard mode** (Charlga Razorflank, Our New Allies, heroic only; HANDOFF 3.7, 7 #7 A and #36 A): group 2 of her heroic
  lootid (310758) holds the three hard mode items (Jawbone of the Risen Crone, Bulwark of the Boar God, the hard mode
  Vial of Tainted Blood) at the Heroic Hard Mode tier with `LootMode` 2 (`LOOT_MODE_HARD_MODE_1`), one of the three on
  top of her heroic list item. Charlga's true death is the last unit to die (the risen crone is her own body rising),
  so she is the one carrier; the bit is set by the instance at the hard mode pull, never in `JustDied` (`Unit::Kill`
  fills the loot first). Her Heart, Medallion and the Small Scroll stay on her lootid (group 0). The normal lootid gets
  no hard mode group (the hard mode is heroic only).
- **Kraul Guano** (5801, quest 1109 Going, Going, Guano!): the Blind Hunter's `creature_questitem` lists it but his loot
  table never held it. The loot DSL cannot declare a quest-required row, so the row is hand SQL
  (data/sql/updates/pending_db_world/rev_loot_razorfen_kraul.sql: group 0 of 4425, 100% quest required, one); the
  heroic body copies it with the rest of group 0. The Kraul Bats keep their stock 80% quest rows.
- **No pools, no chests, no tokens**: the list is the only gear a corpse drops, so no `reference_loot_template` pool is
  declared (the `loot_reference` range 1700975-1700999 stays unused). Dungeon quests keep their quest drops.
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import LOOT_MODE_HARD_MODE_1, boss_loot, loot_chance, remove_loot_rows

_DUNGEON_FILE = Path(__file__).resolve().parents[1] / "world" / "dungeons" / "razorfen_kraul.py"


def _dungeon_text() -> str:
    return _DUNGEON_FILE.read_text(encoding="utf-8") if _DUNGEON_FILE.is_file() else ""


def _heroic_id_table(text: str) -> dict[int, int]:
    """The dungeon file's `_HEROIC_ID` (normal entry -> the heroic id the write run mints), {} when it has none."""
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


HEROIC_ID = _heroic_id_table(_dungeon_text())

LIST_GROUP = 1  # every list but Roogug's: the live group 1 (the stock one is replaced in place)
ROOGUG_GROUP = 2  # Roogug's live group 1 is four generic world drop references that keep rolling
HARD_MODE_GROUP = 2  # Charlga's live groups are 0 and 1
VIAL_GROUP = 2  # The Tainted Blood has no live group (its heroic lootid is new)

# --- the encounters' lists (item() keys of razorfen_kraul_trunk.py / razorfen_kraul_warrens.py, the gear stage's) ----

ROOGUG = (
    "rfk_phlogiston_stained_apron", "rfk_firehardened_gauntlets", "rfk_sparkcatcher_gloves", "rfk_phlogiston_sprayer",
    "rfk_volatile_flask",
)
JARGBA = (
    "rfk_death_speaker_mantle", "rfk_death_speaker_robes", "rfk_death_speaker_scepter", "rfk_stolen_visage",
    "rfk_spirit_tether_loop",
)
AGGEM = (  # Thornspike was his 100% group 0 row: it is one of the five now
    "rfk_thornspike", "rfk_thorncurse_wraps", "rfk_bramblehide_spaulders", "rfk_briarwood_crossbow",
    "rfk_totem_of_the_boar_spirit",
)
RAMTUSK = (
    "rfk_tusken_helm", "rfk_corpsemaker", "rfk_bannerbearers_legguards", "rfk_overlords_warblade",
    "rfk_ramtusks_broken_tusk", "rfk_libram_of_the_overlords_guard",
)
HALMGAR = ("rfk_whisperwind_headdress", "rfk_wind_spirit_staff")  # the rare's two
AGATHELOS = (
    "rfk_ferine_leggings", "rfk_swinetusk_shank", "rfk_goreproof_girdle", "rfk_boarhide_stompers",
    "rfk_agathelos_tusk", "rfk_idol_of_the_raging_boar",
)
BLIND_HUNTER = ("rfk_nightstalker_bow", "rfk_batwing_mantle", "rfk_stygian_bone_amulet")  # the rare's three
CHARLGA = (
    "rfk_agamaggans_clutch", "rfk_heart_of_agamaggan", "rfk_pronged_reaver", "rfk_crones_bloodsoaked_leggings",
    "rfk_razorflanks_thornmail", "rfk_kraulthorn_greatsword", "rfk_charlgas_fetish", "rfk_draught_of_the_boar_god",
)
TAINTED_BLOOD = (  # no stock item; every difficulty
    "rfk_clotted_band", "rfk_bloodwarded_vambraces", "rfk_oozeslick_cloak", "rfk_bloodletters_throwing_knives",
)

# The three hard mode items (razorfen_kraul_hard_mode.py), one drops on a lit kill.
CHARLGA_HARD_MODE = ("rfk_hm_jawbone_of_the_risen_crone", "rfk_hm_bulwark_of_the_boar_god",
                     "rfk_hm_vial_of_tainted_blood")

# normal lootid (the boss's entry), the list, its group. No boss drops a live stock item the list does not declare, so
# no `replaces_items` anywhere (see the module docstring).
BOSS_LISTS = (
    (6168, ROOGUG, ROOGUG_GROUP),         # Roogug
    (4428, JARGBA, LIST_GROUP),           # Death Speaker Jargba
    (4424, AGGEM, LIST_GROUP),            # Aggem Thorncurse
    (4420, RAMTUSK, LIST_GROUP),          # Overlord Ramtusk
    (4842, HALMGAR, LIST_GROUP),          # Earthcaller Halmgar (rare)
    (4422, AGATHELOS, LIST_GROUP),        # Agathelos the Raging
    (4425, BLIND_HUNTER, LIST_GROUP),     # the Blind Hunter (rare)
    (4421, CHARLGA, LIST_GROUP),          # Charlga Razorflank
    (301898, TAINTED_BLOOD, LIST_GROUP),  # The Tainted Blood (mini boss)
)

for _normal, _items, _group in BOSS_LISTS:
    boss_loot(_normal, _items, tier="normal", group=_group)
    boss_loot(HEROIC_ID[_normal], _items, tier="heroic", group=_group)

# Charlga's hard mode list (heroic only): one of the three on a lit kill, on top of her heroic list item.
CHARLGA_ENTRY = 4421
boss_loot(HEROIC_ID[CHARLGA_ENTRY], CHARLGA_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP,
          loot_mode=LOOT_MODE_HARD_MODE_1)

# The trigger vial (D8H's item, the contract above): heroic only, one per kill, a 100% row of its own group.
TAINTED_BLOOD_ENTRY = 301898
# CharlgaHardModeLogic.h ITEM_TRIGGER_VIAL; D8H's source/items/razorfen_kraul_x_hard_mode_trigger.py TRIGGER_VIAL
TRIGGER_VIAL = 70920
loot_chance(HEROIC_ID[TAINTED_BLOOD_ENTRY], TRIGGER_VIAL, 100, VIAL_GROUP, name="Vial of Tainted Blood")

# Thornspike (6681) leaves Aggem's group 0 (a 100% row): it is a list item now. The heroic copy of group 0 is made
# without it.
AGGEM_ENTRY = 4424
THORNSPIKE = 6681
remove_loot_rows(AGGEM_ENTRY, (THORNSPIKE,), group=0,
                 why="Thornspike is one of Aggem's five list items now (HANDOFF 7 #36 A, ruling 36)")
