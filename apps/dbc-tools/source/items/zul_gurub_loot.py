"""
The Zul'Gurub priests' loot (WP L-1 of the Zul'Gurub build, after the world bosses, Uldaman and Scarlet Monastery loot
modules): Jeklik (14517), Venoxis (14507), Mar'li (14510), Thekal (14509) and Arlokk (14515), on normal, heroic and hard
mode. The 52 list items are declared in zul_gurub.py (the gear stage), the 15 tier tokens in zul_gurub_tokens.py, the 10
priest hard mode items in zul_gurub_hard_mode.py. Mandokir, Gahz'ranka, the Edge, Jin'do and Hakkar are WP L-2's and
append their own block below.

**How a priest drops its list.** Not as a loot group (the world bosses' way, lib/loot_tables.py `picks=`). The raid
frame (mod-dungeon-bosses Kit/DungeonKitRaid.h) holds the raid count of the pull, and the boss's `OnKill` calls
`AddLoot(Heroic() ? kLootListHeroic : kLootListNormal)`: `max(1, floor(held / 5))` DISTINCT items drawn with equal
chance from a `reference_loot_template` Entry (`Entry = list AND Reference = 0`, one SELECT per kill; 2 at 10 players, 4
at 20, 8 at 40). The count follows the held count, which a loot table cannot see, so each list is a pool the code reads.

- **Two pools a priest**, one per difficulty (the pool rows carry that difficulty's tier of every item): the Normal pool
  (66) and the Heroic pool (76). Each is the boss's 10 or 11 list items plus the boss's T1 token as one more
  equal-chance entry (ruling 161: "an extra entry"): Jeklik the wrist token, Venoxis the waist, Mar'li the shoulders,
  Thekal the legs, Arlokk the Zandalar neck token. The token is the tier's own (a Normal token on a normal pool, a
  Heroic one on a heroic pool, ruling 151).
- **The link.** The engine logs a boot error for a `reference_loot_template` Entry no loot table references. So each
  pool is also referenced from its lootid by one grouped reference row that never rolls (`boss_loot(picks=2,
  reference=<pool>, loot_mode=0x8000, hard_mode_only=True)`: MaxCount 2, Chance 0, `LootMode` 0x8000). No priest runs
  the loot mode bit 0x8000 (the raid frame sets 1 and, on a hard mode pull, 2; flex bits 4, 8, list bits 16, 32 are
  other systems'), so the engine skips the row and the list drops only through the kit. The link replaces the stock
  group 1 (the boss's stock items, which are the pool's Normal entries now): group 1 is the link's.
- **Pool ids** (the `loot_reference` block of source/ids.yaml, the `zul_gurub` reservation 1700902-1700959): Jeklik
  1700902 (normal) and 1700903 (heroic), Venoxis 1700904 and 1700905, Mar'li 1700906 and 1700907, Thekal 1700908 and
  1700909, Arlokk 1700910 and 1700911. WP L-2 starts at 1700912. The boss files carry the same numbers
  (`kLootListNormal` and `kLootListHeroic` of boss_<priest>_rework.cpp); lib/test_zul_gurub_loot.py pins the two.

**Hard mode** (heroic only, ruling 12, the five priests' lists of spec rulings 148, 151 and 161 and the spec's "Hard
mode: ..." tables): group 2 of the heroic lootid, `LootMode` 2 (`LOOT_MODE_HARD_MODE_1`), three equal-chance entries at
the hard mode tier (81): the priest's two hard mode items and the priest's hard mode token, which drop ONE of the three
on every hard mode kill, on top of the heroic list (shared doc section 2, "Hard mode loot": one item on every hard mode
kill). The bit is the raid frame's: `RaidBossSpec::hardModeLoot` (true on every priest) sets `LOOT_MODE_HARD_MODE_1` at
the pull of a hard mode fight (never in `JustDied`: `Unit::Kill` fills the loot first). The group sits on the heroic
lootid of the unit that dies last, which is the priest's own body in all five fights (STAGE-D1H to D5H reports):

  - Jeklik and Venoxis: the one body (Hethiss's spirit and the molt are not units that carry loot);
  - Mar'li: her body. The Avatar of Shadra (301427, lootid 0) shares her bar, and the pool's death tick runs the Avatar
    first and her last (D3H section 10), her death is the frame's kill;
  - Thekal: Lor'Khan and Zath (lootid 0, never loot) die first, then Thekal by `Unit::Kill(loot recipient, Thekal)`
    (D4H), his death is the frame's kill;
  - Arlokk: Bethekk is her own body in a second phase (D5H: no separate creature), the second death is the kill.

The hard mode token needs the loot rule's one exception (lib/loot_tables.py: a hard mode group on a heroic lootid also
drops the ladder's explicit `heroic_hm` tier, for the three-tier set ladder `raid_t1_set`): the 10 hard mode items sit
on the one-tier ladder `raid_t1_hard_mode` and need nothing. `hard_mode_only=True` is set on the group because the
lootid's default list is the kit's pool, not a default-mode group the loader can see.

**The heroic lootids** are the heroic bodies' own entries (a heroic creature on a lootid of its own needs a declaration,
or it drops nothing, lib/loot_tables.py). They are the mint order of source/world/heroic_ids.lock, which the dungeon
file predicts as `_HEROIC_ID` (Venoxis 310629, Thekal 310630, Mar'li 310631, Arlokk 310632, Jeklik 310633 on 2026-12-04,
lock tail 310626); this file reads that table, so a reconciled `_HEROIC_ID` (HANDOFF Df-29) moves the declarations with
it. The heroic declarations go live with the dungeon file's `_HEROIC_BOSS_OWN_LOOT = True` and `_HEROIC_LOOTID` (the
shared-file request of the L-1 report): until then the heroic bodies still point at the normal lootid, a declaration on
their own entry would be an ERROR, and only the normal pools, links and cuts are declared (the Scarlet Monastery wave 2
switch, scarlet_monastery_loot.py `_WAVE_2_BOUND`).

**What goes** (live SELECT 2026-12-04, creature_loot_template and reference_loot_template of the five lootids):

  - the shared priest list, reference 30546 (the 10 items 22711 to 22722, now on one priest each: 22720 and 22711
    Jeklik, 22716 and 22715 Venoxis, 22714 and 22721 Mar'li, 22712 and 22718 Thekal, 22713 and 22722 Arlokk), and the
    Primal Hakkari armor tokens, reference 34086 (19716 to 19724, "retired as armor tokens", spec): the five priests'
    ungrouped reference rows, and both pools, which no other creature, gameobject, item or pool uses (live SELECT of
    every loot table 2026-12-04; the Mandokir, Jin'do and Edge token pool 34087 is L-2's);
  - Channeler's Head 19881 (100%, quest required: "no quest and go", spec Guaranteed) on all five;
  - Swift Zulian Tiger 19902 (Thekal, 2%): the tiger is Hakkar's ladder mount now (ruling 146);
  - Panther Hide Sack 19914 on Arlokk's stock group 1 (a bag, not on the approved list).

**What stays** (every row a test lists): Fiery Core 17010 (50%, 1-2), Powerful Mojo 12804 (24%, 1-4), Massive Mojo 19943
(9%), the custom Molten recipe roll (reference 1701001, 20%), Primal Bat Leather 19767 (Jeklik) and Primal Tiger Leather
19768 (Thekal) at 24%, Venoxis's Venom Sac 22216 (100%, quest required: the Perfect Poison 9023 is kept, Df-15), the
gold and the pickpocket tables. They are group 0 of the normal lootids and copy unchanged onto each heroic lootid
(lib/loot_tables.py `derive_heroic_copies`). The 27 Paragons of Power quests (Df-15) lose their input with the Primal
Hakkari tokens; disabling them is not a loot table (a shared-file request of the L-1 report).

**Corpse size.** A corpse holds 18 loot rows. At 40 players a kill adds 8 list items; the stock rows that remain are at
most seven (Fiery Core, both mojos, the leather, the recipe, the Venom Sac) and a hard mode kill adds one: 16 rows,
under the cap (the kit stops adding at 18 and logs it).
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import (
    LOOT_MODE_HARD_MODE_1,
    boss_loot,
    remove_loot_rows,
    remove_reference_pool,
)

LIST_GROUP = 1  # the pool link replaces the stock group 1 (the boss's stock items)
HARD_MODE_GROUP = 2  # a priest's live groups are 0 and 1
# A LootMode bit no priest ever sets: the pool's link row never rolls (see the docstring).
NEVER_SET = 0x8000

# The two stock reference pools every priest rolls once, in ungrouped rows (group 0): the shared 10-item list and the
# Primal Hakkari armor tokens. No other loot table uses either.
SHARED_PRIEST_LIST = 30546
PRIMAL_HAKKARI_TOKENS = 34086
CHANNELERS_HEAD = 19881
SWIFT_ZULIAN_TIGER = 19902
PANTHER_HIDE_SACK = 19914

_DUNGEON_FILE = Path(__file__).resolve().parents[1] / "world" / "dungeons" / "zul_gurub.py"


def _dungeon_text() -> str:
    return _DUNGEON_FILE.read_text(encoding="utf-8") if _DUNGEON_FILE.is_file() else ""


def _heroic_id_table(text: str) -> dict[int, int]:
    """The dungeon file's `_HEROIC_ID` (normal entry -> the heroic id the write run mints), {} when it has none."""
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


def _heroic_own_loot(text: str) -> bool:
    """True once the dungeon file gives the priests' heroic bodies their own lootid (`_HEROIC_BOSS_OWN_LOOT = True`)."""
    return re.findall(r"^_HEROIC_BOSS_OWN_LOOT\s*=\s*(True|False)\s*$", text, re.MULTILINE) == ["True"]


_TEXT = _dungeon_text()
HEROIC_ID = _heroic_id_table(_TEXT)
HEROIC_OWN_LOOT = _heroic_own_loot(_TEXT)

# Normal lootid (the priest's entry), its normal and heroic pools, the list (item() keys of zul_gurub.py: the gear
# stage's list, in its order), the T1 token (set_token() key of zul_gurub_tokens.py), the hard mode items
# (zul_gurub_hard_mode.py), the stock group 1 rows the list leaves out on purpose, the stock group 0 item rows cut.
PRIESTS = (
    (14517, 1700902, 1700903, (  # High Priestess Jeklik (wrist token)
        "zg_zulian_headdress", "zg_animists_spaulders", "zg_seafury_boots", "zg_peacekeeper_boots",
        "zg_cloak_of_the_hakkari_worshippers", "zg_jekliks_opaline_talisman", "zg_primalists_band",
        "zg_seal_of_servitude", "zg_jekliks_crusher", "zg_zulian_defender", "zg_bloodseekers_fang",
    ), "zg_token_wrist", ("zghm_hireeks_screech", "zghm_wings_of_vengeance"), (), (CHANNELERS_HEAD,)),
    (14507, 1700904, 1700905, (  # High Priest Venoxis (waist token); the Venom Sac stays
        "zg_belt_of_untapped_power", "zg_blooddrenched_footpads", "zg_runed_bloodstained_hauberk",
        "zg_gloves_of_the_tormented", "zg_chestguard_of_the_shed_skin", "zg_zulian_tigerhide_cloak", "zg_zanzils_band",
        "zg_fang_of_venoxis", "zg_zulian_stone_axe", "zg_totem_of_the_serpents_coil",
    ), "zg_token_waist", ("zghm_hethiss_shed_fang", "zghm_censer_of_serenity"), (), (CHANNELERS_HEAD,)),
    (14510, 1700906, 1700907, (  # High Priestess Mar'li (shoulder token)
        "zg_spinners_silk_mantle", "zg_flowing_ritual_robes", "zg_broodmothers_carapace", "zg_bloodstained_greaves",
        "zg_sacrificial_gauntlets", "zg_talisman_of_protection", "zg_band_of_jin", "zg_band_of_servitude",
        "zg_marlis_eye", "zg_marlis_touch",
    ), "zg_token_shoulders", ("zghm_shadras_spinneret", "zghm_broodmothers_silk_leggings"), (), (CHANNELERS_HEAD,)),
    (14509, 1700908, 1700909, (  # High Priest Thekal (legs token); the Swift Zulian Tiger goes to Hakkar's ladder
        "zg_ritualistic_legguards", "zg_betrayers_boots", "zg_blooddrenched_mask", "zg_seafury_leggings",
        "zg_peacekeeper_leggings", "zg_might_of_the_tribe", "zg_seal_of_jin", "zg_band_of_the_gurubashi_berserker",
        "zg_thekals_grasp", "zg_zulian_slicer", "zg_libram_of_the_tigers_oath",
    ), "zg_token_legs", ("zghm_shirvallahs_oath", "zghm_tigers_rend"), (), (CHANNELERS_HEAD, SWIFT_ZULIAN_TIGER)),
    (14515, 1700910, 1700911, (  # High Priestess Arlokk (the Zandalar neck token); the Panther Hide Sack is cut
        "zg_prowlers_hide_jerkin", "zg_shadowstalkers_legguards", "zg_bloodsoaked_greaves", "zg_overlords_onyx_band",
        "zg_seal_of_the_gurubashi_berserker", "zg_arlokks_grasp", "zg_zulian_scepter_of_rites", "zg_will_of_arlokk",
        "zg_arlokks_hoodoo_stick", "zg_gong_strikers_repeater",
    ), "zg_token_neck", ("zghm_bethekks_shroud", "zghm_mark_of_arlokk"), (PANTHER_HIDE_SACK,), (CHANNELERS_HEAD,)),
)

for _normal, _normal_ref, _heroic_ref, _items, _token, _hard_mode, _cut_list, _cut_rows in PRIESTS:
    _pool = (*_items, _token)
    boss_loot(_normal, _pool, tier="normal", group=LIST_GROUP, picks=2, reference=_normal_ref, loot_mode=NEVER_SET,
              hard_mode_only=True, replaces_items=_cut_list)
    remove_loot_rows(
        _normal, _cut_rows, group=0, references=(SHARED_PRIEST_LIST, PRIMAL_HAKKARI_TOKENS),
        why="the shared priest list and the Primal Hakkari tokens are on the boss's own pool (rulings 144, 158); "
            "Channeler's Heads have no quest and the tiger is Hakkar's ladder mount (rulings 145, 146)"
    )
    if HEROIC_OWN_LOOT and _normal in HEROIC_ID:
        _heroic = HEROIC_ID[_normal]
        boss_loot(_heroic, _pool, tier="heroic", group=LIST_GROUP, picks=2, reference=_heroic_ref, loot_mode=NEVER_SET,
                  hard_mode_only=True)
        # One of the priest's two hard mode items or its hard mode token on a hard mode kill (the frame's loot bit).
        boss_loot(_heroic, (*_hard_mode, _token), tier="heroic_hm", group=HARD_MODE_GROUP,
                  loot_mode=LOOT_MODE_HARD_MODE_1, hard_mode_only=True)

remove_reference_pool(SHARED_PRIEST_LIST, why="the five priests alone rolled it; each item is on one priest's pool now")
remove_reference_pool(PRIMAL_HAKKARI_TOKENS, why="the five priests alone rolled it; the Primal Hakkari tokens are "
                                                  "retired as armor tokens (the T1 tokens replace them)")
