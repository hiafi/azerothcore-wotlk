"""
The Zul'Gurub priests' loot (WP L-1 of the Zul'Gurub build, after the world bosses, Uldaman and Scarlet Monastery loot
modules): Jeklik (14517), Venoxis (14507), Mar'li (14510), Thekal (14509) and Arlokk (14515), on normal, heroic and hard
mode. The 52 list items are declared in zul_gurub.py (the gear stage), the 15 tier tokens in zul_gurub_tokens.py, the 10
priest hard mode items in zul_gurub_hard_mode.py. Mandokir, Gahz'ranka, the Edge, Jin'do and Hakkar are WP L-2's:
the second block below the priests' (see "WP L-2" at the end of this docstring).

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
  1700909, Arlokk 1700910 and 1700911. WP L-2 starts at 1700912 and stays below 1700958 (1700958 and 1700959 are
  Hakkar's ladder pools, D10H). The boss files carry the same numbers (`kLootListNormal` and `kLootListHeroic` of
  boss_<priest>_rework.cpp); lib/test_zul_gurub_loot.py pins the two.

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
**WP L-2: Mandokir (11382), Gahz'ranka (15114), the Edge of Madness (15082 to 15085), Jin'do (11380), Hakkar (14834).**
The same mechanism as the priests (a pool the boss's `OnKill` reads through `AddLoot`, linked from its lootid by one
never-rolling row; `max(1, floor(held / 5))` distinct items) with these differences (live SELECT 2026-12-04):

- **No token on any of the five** (rulings 157 and 161: the T1 tokens are the priests'). Pools: Mandokir 12 items
  (1700912 normal, 1700913 heroic), Gahz'ranka 10 (1700914, 1700915), the Edge 12 (1700916, 1700917), Jin'do 12
  (1700918, 1700919), Hakkar 14 (normal 1700920; heroic 1700958). 1700958 is also D10H's ladder list (the chest's 2+
  aspect heroic draw: `kLadderHeroicListRef`), so the corpse's heroic list and the ladder's draw the same pool.
  1700959 is the ladder's hard mode list, Hakkar's six hard mode items at the one-tier hard mode ladder, linked from his
  heroic lootid (group 2) at the never-set bit: his hard mode sets NO loot bit (`hardModeLoot` false, D10H section 7 #7
  A), the six items come only from the chest. Keys: the gear stage's list (zul_gurub.py), the six `zghm_` items.
- **The Edge's body.** The corpse is the body that died last: on normal whichever of the four forms (its template
  lootid 15082 to 15085, the form's own stock rows), on heroic Gri'lek's body (D8). So the Edge's list is linked from
  Gri'lek's lootid (and his heroic lootid, `_HEROIC_LOOTID` of the dungeon file); the other three forms lose their stock
  weapon group (`remove_loot_group`: the weapons are on the pool now) and all four lose the quest tokens (Gri'lek's
  Blood, Hazza'rah's Dream Thread, Renataki's Tooth and Wushoolay's Mane, groups 2 to 4: "the Edge tokens have no
  quest and go", the spec; no quest takes them, live SELECT of quest_template). Fiery Core and the Molten recipe roll
  stay on all four forms.
- **What goes**: Mandokir's Primal Hakkari token reference 34087 (his group 1), his stock list reference 34088 (his
  group 2, which the link replaces) and the Swift Razzashi Raptor (ruling 146: Hakkar's ladder mount); Jin'do's 34087
  and 34089 (his ungrouped references); Hakkar's 30398 (his ungrouped list of 7) and 34090 (his group 1, which the link
  replaces); Gahz'ranka's world drop pool 34003 (ruling 147: it stays for the Dragons of Nightmare that roll it, so
  the pool is NOT removed) and his stock weapon group 1 (the link replaces it). The pools 34087, 34088, 34089, 34090
  and 30398 had no other user (live SELECT of every loot table) and are removed.
- **What stays**: Fiery Core, Powerful and Massive Mojo, the Molten recipe roll; the Primal Hakkari Idol 22637 (Mandokir
  and Jin'do, 100%) and the Heart of Hakkar 19802 (Hakkar, 100%), which feed the Zanza's Idol and Heart quests 8183-8192
  (their stock rewards stay until the Raid Set Tier build, Df-15); Gahz'ranka's fishing junk, the Heavy Crate and the
  Tome of Polymorph: Turtle (ruling 147). They are group 0 of the normal lootid and copy unchanged onto each heroic
  lootid.
- **The Paragons of Power quests 8053-8079** (Df-15): their input, the Primal Hakkari tokens, no longer drops, so they
  are disabled by one `disables` rev, data/sql/updates/pending_db_world/rev_paragons_of_power_zul_gurub.sql.
- **The chest 301426** (D10H) has `lootId` 0: no `gameobject_loot_template` rows, the kit fills it.
- **Corpse size** (18 rows): at 40 players Hakkar's kill is the worst, 8 list items + the Heart + both mojos + Fiery
  Core + the recipe = 13; Mandokir and Jin'do 8 + the Idol + three side rolls (+ the Venom) = under 14.
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import (
    LOOT_MODE_HARD_MODE_1,
    boss_loot,
    remove_loot_group,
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

# --- WP L-2: Mandokir, Gahz'ranka, the Edge of Madness, Jin'do, Hakkar ---------------------------------------------

# The stock rows the five lootids cut (live SELECT 2026-12-04). Each reference below had no user beyond these lootids
# but the pool 34003, which the Dragons of Nightmare (14887-14890) still roll.
MANDOKIR_TOKENS = 34087  # the Primal Hakkari tokens: Mandokir's group 1, Jin'do's ungrouped row
MANDOKIR_LIST = 34088    # Mandokir's stock list of 12: his group 2
JINDO_LIST = 34089       # Jin'do's stock list of 12: ungrouped, rolled twice
HAKKAR_LIST_ONE = 30398  # Hakkar's first stock list of 7: ungrouped
HAKKAR_LIST_TWO = 34090  # Hakkar's second stock list of 7: his group 1
GAHZRANKA_WORLD_DROPS = 34003  # Gahz'ranka's world drop pool (ruling 147); stays: the Dragons of Nightmare roll it
SWIFT_RAZZASHI_RAPTOR = 19872
EDGE_TOKENS = {  # the four quest tokens of the Edge (groups 2 to 4 of each body's lootid)
    15082: 19939,  # Gri'lek's Blood
    15083: 19942,  # Hazza'rah's Dream Thread
    15084: 19940,  # Renataki's Tooth
    15085: 19941,  # Wushoolay's Mane
}
EDGE_TOKEN_GROUPS = (2, 3, 4)
EDGE_BODY = 15082  # the list is linked from Gri'lek's lootid (his heroic body carries the heroic loot, D8)

MANDOKIR = (11382, 1700912, 1700913, (  # Bloodlord Mandokir
    "zg_bloodtinged_kilt", "zg_blooddrenched_grips", "zg_animists_leggings", "zg_bloodsoaked_pauldrons",
    "zg_hakkari_loa_cloak", "zg_primalists_seal", "zg_overlords_crimson_band", "zg_zanzils_seal",
    "zg_warblade_of_the_hakkari_off_hand", "zg_bloodlords_defender", "zg_halberd_of_smiting", "zg_mandokirs_sting",
))
GAHZRANKA = (15114, 1700914, 1700915, (  # Gahz'ranka
    "zg_forors_eyepatch", "zg_riptide_pauldrons", "zg_tidecallers_scale_hauberk", "zg_legplates_of_the_deep",
    "zg_nat_pagles_broken_reel", "zg_vial_of_the_low_tide", "zg_tigules_harpoon", "zg_nat_pagles_fish_terminator",
    "zg_frostbitten_shell_bulwark", "zg_idol_of_the_sea_turtle",
))
EDGE = (EDGE_BODY, 1700916, 1700917, (  # the Edge of Madness
    "zg_hazzarahs_dreamweave_shroud", "zg_stormwitchs_epaulets", "zg_iron_blood_breastplate",
    "zg_renatakis_thousand_cuts", "zg_wushoolays_poker", "zg_grileks_carver", "zg_grileks_grinder",
    "zg_renatakis_soul_conduit", "zg_fiery_retributer", "zg_pitchfork_of_madness", "zg_hoodoo_hunting_bow",
    "zg_thoughtblighter",
))
JINDO = (11380, 1700918, 1700919, (  # Jin'do the Hexxer
    "zg_the_hexxers_cover", "zg_bloodtinged_gloves", "zg_blooddrenched_leggings", "zg_animists_boots",
    "zg_bloodstained_coif", "zg_bloodstained_legplates", "zg_bloodsoaked_gauntlets", "zg_overlords_embrace",
    "zg_jindos_evil_eye", "zg_jindos_hexxer", "zg_jindos_judgement", "zg_jindos_bag_of_whammies",
))
HAKKAR = (14834, 1700920, 1700958, (  # Hakkar: the heroic pool is D10H's ladder list (kLadderHeroicListRef)
    "zg_seafury_gauntlets", "zg_peacekeeper_gauntlets", "zg_bloodsoaked_legplates", "zg_cloak_of_consumption",
    "zg_the_eye_of_hakkar", "zg_soul_corrupters_necklace", "zg_fang_of_the_faceless", "zg_ancient_hakkari_manslayer",
    "zg_bloodcaller", "zg_warblade_of_the_hakkari", "zg_zinrokh_destroyer_of_worlds", "zg_aegis_of_the_blood_god",
    "zg_gurubashi_dwarf_destroyer", "zg_touch_of_chaos",
))
HAKKAR_HARD_MODE_POOL = 1700959  # D10H's ladder hard mode list (kLadderHardModeListRef): the chest draws it
HAKKAR_HARD_MODE = (
    "zghm_zinrokh_devourer_of_worlds", "zghm_heartspike_of_the_blood_god", "zghm_bloodletters_longbow",
    "zghm_staff_of_the_blood_pledge", "zghm_bulwark_of_the_five_loa", "zghm_scepter_of_the_soulflayer",
)

# The stock rows each lootid's link replaces (the group's non-item() rows) and the ungrouped rows it cuts:
# lootid -> (replaces_references of the list's group, the list's group).
_REPLACES = {
    11382: ((MANDOKIR_LIST,), 2),   # the stock list is Mandokir's group 2
    11380: ((), LIST_GROUP),        # Jin'do's stock list is ungrouped (cut below), group 1 is free
    14834: ((HAKKAR_LIST_TWO,), LIST_GROUP),
    15114: ((), LIST_GROUP),
    EDGE_BODY: ((), LIST_GROUP),
}

for _normal, _normal_ref, _heroic_ref, _items in (MANDOKIR, GAHZRANKA, EDGE, JINDO, HAKKAR):
    _replaced, _group = _REPLACES[_normal]
    boss_loot(_normal, _items, tier="normal", group=_group, picks=2, reference=_normal_ref, loot_mode=NEVER_SET,
              hard_mode_only=True, replaces_references=_replaced)
    if HEROIC_OWN_LOOT and _normal in HEROIC_ID:
        _heroic = HEROIC_ID[_normal]
        boss_loot(_heroic, _items, tier="heroic", group=_group, picks=2, reference=_heroic_ref, loot_mode=NEVER_SET,
                  hard_mode_only=True)

# Hakkar's six hard mode items: group 2 of his heroic lootid at the never-set bit (the ladder chest draws them, the
# kit reads the pool; his hard mode sets no loot bit).
if HEROIC_OWN_LOOT and HAKKAR[0] in HEROIC_ID:
    boss_loot(HEROIC_ID[HAKKAR[0]], HAKKAR_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP, picks=2,
              reference=HAKKAR_HARD_MODE_POOL, loot_mode=NEVER_SET, hard_mode_only=True)

# Cuts, per lootid (every row below is a live row; heroic copies are made without them).
remove_loot_rows(11382, references=(MANDOKIR_TOKENS,), group=1,
                 why="the Primal Hakkari tokens are retired as armor tokens (ruling 158)")
remove_loot_rows(11382, (SWIFT_RAZZASHI_RAPTOR,), group=0,
                 why="the Swift Razzashi Raptor is Hakkar's ladder mount (ruling 146)")
remove_loot_rows(11380, references=(MANDOKIR_TOKENS, JINDO_LIST), group=0,
                 why="the Primal Hakkari tokens are retired (ruling 158); his stock list is his own pool (ruling 144)")
remove_loot_rows(14834, references=(HAKKAR_LIST_ONE,), group=0,
                 why="his stock lists are his own pool now (ruling 144); the Heart and the mojos stay")
remove_loot_rows(15114, references=(GAHZRANKA_WORLD_DROPS,), group=0,
                 why="his world drop pool goes (ruling 147); the fishing junk and the Tome stay")
for _body, _token in EDGE_TOKENS.items():
    for _group in EDGE_TOKEN_GROUPS:
        remove_loot_rows(_body, (_token,), group=_group,
                         why="the Edge tokens have no quest and go (the spec's Loot section, ruling 147)")
    if _body != EDGE_BODY:
        remove_loot_group(_body, group=LIST_GROUP,
                          why="the Edge's weapons are on the one list pool of the four bodies (ruling 147)")

for _pool in (MANDOKIR_TOKENS, MANDOKIR_LIST, JINDO_LIST, HAKKAR_LIST_ONE, HAKKAR_LIST_TWO):
    remove_reference_pool(_pool, why="only Mandokir, Jin'do and Hakkar rolled it; their lists are pools of the "
                                     "zul_gurub loot_reference block now (rulings 144, 158)")
