"""
The Razorfen Downs boss loot (WP L of the Razorfen Downs build, after the Blackfathom Deeps, Razorfen Kraul, Wailing
Caverns, Dire Maul, Stockade and Uldaman loot modules): each encounter's approved list (docs/dungeons/
razorfen-downs-rework.md ## Loot, ruling 29, copied in docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Downs") as
one loot group of equal-chance entries, on the boss's normal lootid at the Normal tier and on the heroic body's own
lootid at the Heroic tier (lib/dsl/loot.py, lib/loot_tables.py). The 31 list items are declared in
razorfen_downs_south.py (The Idol, Tuten'kash, Mordresh Fire Eye: 16) and razorfen_downs_west.py (Glutton, Ragglesnout,
Amnennar: 15), the three hard mode items in razorfen_downs_hard_mode.py (the gear stage, merged, #212). The lists and
groups below are checked against the live tables (SELECT 2026-12-13).

- **Lists** (one item per kill, six bodies, 31 items): The Idol 6 (on Plaguemaw the Rotting 7356, the event's last unit
  and the credit unit of the new encounter row 1179), Tuten'kash 5, Mordresh Fire Eye 5, Glutton 5, Ragglesnout 3 (the
  30% rare) and Amnennar the Coldbringer 7. Every body has its list in live **group 1**: the stock group 1 held only
  declared stock items (the 18 alters: Plaguemaw's two at chances 60 and 40, Ragglesnout's X'caliboar at 20 and the
  rest at 0), so each list replaces it in place, nothing is cut and no `replaces_items` is needed. The group is the
  list's whatever its stock chances were: a list is equal-chance entries that always yield an item (the loot rule).
  Every group 0 row (the cloth, the stock drops, the generic references 1129000 on Ragglesnout,
  Mordresh and Amnennar, the shared green pool 1000337 in group 5 of the same three) stays and rolls on top: the spec
  keeps both generic pools, and no row is cut ("Loot approved", ruling 29; nothing in the design names an extra the
  list does not keep).
- **Plaguemaw** (7356) is a summoned unit with a stock lootid of his own (7356), the loot the Idol's last wave leaves on
  his corpse (his corpse stays 30 minutes, IdolLogic.h). His heroic body (`_HEROIC_ID` 7356, `extra=` of the dungeon
  file) carries the heroic copy: the normal row 7356 keeps its lootid, the heroic row's lootid is its own heroic entry
  once `_HEROIC_LOOTID` names it (the flag flip below).
- **Heroic bodies** (source/world/heroic_ids.lock; `_HEROIC_ID` of source/world/dungeons/razorfen_downs.py) drop from
  their own lootid (`_HEROIC_BOSS_OWN_LOOT = True` and `_HEROIC_LOOTID`, flipped by this WP at the request of H's
  report, item 3: the six bodies 7354, 7355, 7356, 7357, 7358, 8567). Besides the list they keep everything the normal
  boss drops, copied unchanged in the same groups (lib/loot_tables.py derive_heroic_copies): group 0's cloth and
  stock rows, the generic references, Amnennar's Skull of the Coldbringer (10420, 100% quest required). The heroic
  lootids are PREDICTIONS until the write run (the stock set is certain, the replay recomputes it: STAGE-H;
  lib/test_razorfen_downs_loot.py `test_the_heroic_lootids_are_the_dungeon_files_predicted_mint`). Every other heroic
  copy (trash, the adds) reads its normal row's lootid and drops what that holds. Kit units carry no loot.
- **Tokens**: none. Razorfen Downs has no set ("No sets", the tracker), so no `set_token()` key is declared and no
  token rides a heroic lootid.
- **Quest drops stay** on the normal lootids and are never declared here (HANDOFF 2.6): the Skull of the Coldbringer
  10420 (Amnennar, 100% quest required, group 0; the heroic copy derives it) and Ambassador Malcin's Head 17009
  (Malcin 12865, 100%; Malcin is normal only and skipped by the heroic rollout, so his lootid is untouched). Quest
  reward items (`rfdq_`) are Q's.
- **Hard mode** (Amnennar the Coldbringer, The Long Cold, heroic only; HANDOFF 3.7, rulings 25-28): group 2 of his
  heroic lootid holds the three hard mode items (Longclimb Greaves, Rimeblade of the Coldbringer, Shroud of the Frost
  Spectre) at the Heroic Hard Mode tier with `LootMode` 2 (`LOOT_MODE_HARD_MODE_1`), one of the three on top of his
  heroic list item. He is the one carrier (the unit that dies last: the climbs and the spectres are his fight; D6H
  adds no body of its own that carries loot), and the instance lights the bit on his body at the hard mode pull,
  never in `JustDied` (`Unit::Kill` fills the loot first; `DungeonKit::SetHardModeLoot(amnennar, ...)` in
  instance_razorfen_downs_rework.cpp `ApplyLongColdLoot`, and RazorfenDownsRework.h `LongColdLootLit`). The normal
  lootid gets no hard mode group (heroic only). Group 2 is free on 7358: his live groups are 0, 1 and 5.
- **No pools, no chests**: the list is the only gear a corpse drops, so no `reference_loot_template` pool is declared.
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import LOOT_MODE_HARD_MODE_1, boss_loot

_DUNGEON_FILE = Path(__file__).resolve().parents[1] / "world" / "dungeons" / "razorfen_downs.py"


def _dungeon_text() -> str:
    return _DUNGEON_FILE.read_text(encoding="utf-8") if _DUNGEON_FILE.is_file() else ""


def _heroic_id_table(text: str) -> dict[int, int]:
    """The dungeon file's `_HEROIC_ID` (normal entry -> the heroic id the write run mints), {} when it has none."""
    found = re.search(r"^_HEROIC_ID(?:: [^=]+)? = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


HEROIC_ID = _heroic_id_table(_dungeon_text())

LIST_GROUP = 1  # every list: the live group 1 (the stock one is replaced in place)
HARD_MODE_GROUP = 2  # Amnennar's live groups are 0, 1 and 5

# --- the encounters' lists (item() keys of razorfen_downs_south.py / razorfen_downs_west.py, the gear stage's) ------

IDOL = (  # Plaguemaw the Rotting
    "rfd_swine_fists", "rfd_plaguerot_sprig", "rfd_the_chefs_tenderizer", "rfd_ovenkeepers_legplates",
    "rfd_captains_command_grips", "rfd_cinder_of_the_quenched_idol",
)
TUTENKASH = (
    "rfd_carapace_of_tutenkash", "rfd_silky_spider_cape", "rfd_arachnid_gloves", "rfd_strandwalker_slippers",
    "rfd_strandwound_band",
)
MORDRESH = (
    "rfd_glowing_eye_of_mordresh", "rfd_mordreshs_lifeless_skull", "rfd_deathmage_sash", "rfd_flockburner_pauldrons",
    "rfd_skullpile_shoulderguards",
)
GLUTTON = (
    "rfd_gluttons_cleaver", "rfd_fleshhide_shoulders", "rfd_gluttons_bib", "rfd_second_helping",
    "rfd_marrow_sucked_femur",
)
RAGGLESNOUT = ("rfd_xcaliboar", "rfd_savage_boars_guard", "rfd_boar_champions_belt")  # the rare's three
AMNENNAR = (
    "rfd_coldrage_dagger", "rfd_robes_of_the_lich", "rfd_icemetal_barbute", "rfd_deathchill_armor", "rfd_bonefingers",
    "rfd_coldbringers_scepter", "rfd_hand_of_the_coldbringer",
)

# The three hard mode items (razorfen_downs_hard_mode.py), one drops on a lit kill.
AMNENNAR_HARD_MODE = (
    "rfd_hm_longclimb_greaves", "rfd_hm_rimeblade_of_the_coldbringer", "rfd_hm_shroud_of_the_frost_spectre",
)

# normal lootid (the body's entry), the list, its group. No body drops a live stock item the list does not declare, so
# no `replaces_items` anywhere (see the module docstring).
BOSS_LISTS = (
    (7356, IDOL, LIST_GROUP),         # The Idol: Plaguemaw the Rotting
    (7355, TUTENKASH, LIST_GROUP),    # Tuten'kash
    (7357, MORDRESH, LIST_GROUP),     # Mordresh Fire Eye
    (8567, GLUTTON, LIST_GROUP),      # Glutton
    (7354, RAGGLESNOUT, LIST_GROUP),  # Ragglesnout (the 30% rare)
    (7358, AMNENNAR, LIST_GROUP),     # Amnennar the Coldbringer
)

for _normal, _items, _group in BOSS_LISTS:
    boss_loot(_normal, _items, tier="normal", group=_group)
    boss_loot(HEROIC_ID[_normal], _items, tier="heroic", group=_group)

# Amnennar's hard mode list (heroic only): one of the three on a lit kill, on top of his heroic list item.
AMNENNAR_ENTRY = 7358
boss_loot(HEROIC_ID[AMNENNAR_ENTRY], AMNENNAR_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP,
          loot_mode=LOOT_MODE_HARD_MODE_1)
