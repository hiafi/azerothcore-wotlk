"""
The Molten Core bosses' loot (WP L of the Molten Core build): the
ten reference lists of the normal and the heroic raid, Ragnaros's hard mode list, the T1 tokens, and the removal of the
stock lists, the 72 stock T1 pieces and the trash belt and bracer roll they replace. The 86 list items are declared in
molten_core_list_a.py, _b.py and _c.py (the gear stage), the four tokens in molten_core_tokens.py and the five hard mode
trinkets in molten_core_hard_mode.py; none of them is this file's.

**How a boss drops its list.** Not as a loot group. The boss file's `OnKill` calls
`AddLoot(BossListRef(slot, Heroic()))` (modules/mod-dungeon-bosses/src/MoltenCore/MoltenCoreRework.h):
`max(1, floor(held / 5))` DISTINCT items drawn with equal
chance from one `reference_loot_template` Entry (`Entry = list AND Reference = 0`, any chance, group or LootMode, one
SELECT per kill: 2 at 10 players, 4 at 20, 8 at 40) and added to the corpse after the engine filled it from the lootid.
So the boss's own lootid still rolls what it keeps (Fiery Core, the elemental mats, the Molten recipe roll, the recipe
pool 30001, Narain's Goggles, the quest items and the legendary rolls) and adds nothing else: every stock gear
reference is cut below. The count follows the held count, which a loot table cannot see, so each list is a pool the code
reads, never a group the engine rolls.

- **Ids** (kListRefNormalFirst, kListRefHeroicFirst, kListRefHardMode): normal 1702010 + slot, heroic 1702020 + slot,
  hard mode 1702030, inside the `loot_reference` block's second range (source/ids.yaml, 1702000-1702999; the
  `molten_core` reservation records them). Slots: Lucifron 0, Magmadar 1, Gehennas 2, Garr 3, Shazzrah 4, Geddon 5,
  Sulfuron 6, Golemagg 7, Majordomo 8, Ragnaros 9. The brand chest (`BrandChestDraws`) reads the heroic lists of the
  seven rune bosses (slots 1 to 7) as one pool, so the chest can also draw a token.
- **The link.** The engine logs a boot error for a `reference_loot_template` Entry no loot table references, so each
  list is also referenced from a lootid by one grouped reference row that never rolls (`boss_loot(picks=2,
  reference=<list>, loot_mode=0x8000, hard_mode_only=True)`: MaxCount 2, Chance 0, LootMode 0x8000). No boss runs the
  loot mode bit 0x8000 (the raid frame sets 1 and, on a hard mode pull, 2; flex bits 4 and 8, list bits 16 and 32 are
  other systems'). The stock gear lives in group 0 of every lootid, so group 1 is free for the link on all nine bodies.
- **Normal lists**: the boss's 8 list items (12 for Ragnaros) at the Normal tier (66, the stock entries of the altered
  stock pieces) on the boss's own lootid, group 1.
- **Heroic lists**: the same keys at the Heroic tier (76) on the heroic body's own lootid, group 1, and Ragnaros's hard
  mode list as his group 2 (below). They are behind the dungeon file's switch as the dungeon loot files do: this file
  reads `source/world/dungeons/molten_core.py` for `_HEROIC_ID` (normal entry -> the heroic id the write run mints) and
  `_HEROIC_BOSS_OWN_LOOT = True` (the shared-file request of the L report: package H's file must give the nine killable
  bodies their own lootid, with `_HEROIC_LOOTID` listing them). Until the flag is on, only the normal lists, links and
  cuts are declared; a heroic body that points at its own lootid with no declaration is an ERROR in generate.py, which
  is why the switch is one flag and not a guess at ids.
- **Tokens** (ruling 102): one extra entry on one list, the tier's own token (a Normal token on the normal list, a
  Heroic one on the heroic list; the hard mode tokens are sold for embers, never dropped): head Garr, chest Golemagg,
  hands Gehennas, feet Shazzrah. No boss lists a piece of its own token slot.
- **No item twice**: no item is on two bosses' lists, and a boss's list holds each key once (a duplicate key fails the
  declaration; a duplicate row would fail the import half way). Thunderstrike (`mc_thunderstrike`, 17223) exists only
  through Shadowstrike's Use and is on no list.

**Hard mode** (Ragnaros, heroic only, rulings 107 and 110): the five hard mode trinkets (`mchm_` keys: Splitting Blow,
Living Meteor, Brand of the Seven Runes, Heart of the Living Flame, Cooled Magma Heart) on the one-tier hard mode ladder
(81) as list 1702030, group 2 of his heroic lootid at the never-set bit. His `OnKill` draws
`max(1, floor(held / 10))` DISTINCT items from it when the hard mode latch was set at the pull, on top of the heroic
list. The frame's own hard mode loot bit (LootMode 2) is set at the pull and nothing here rolls at it, so no group needs
it. The ten Hydraxian pieces (the other `mchm_` items) are the vendor's.

**Majordomo's Cache.** He has no lootid and never dies; his reward is the Cache of the Firelord (gameobject 179703,
lootId 16719), whose stock rows are the two epics of reference 12000 (the same ten items as the list, one from each of
two groups), Fiery Core, Narain's Goggles, the Molten recipe roll and one of the Eye of Divinity and the Ancient
Petrified Leaf. The list is two `loot_pool()`s (1702018 normal, 1702028 heroic) of his ten items; the hand rev
data/sql/updates/pending_db_world/rev_loot_molten_core.sql links them from the Cache's table at the never-set bit and
cuts the stock reference 12000 and its pool. The Cache table cannot scale with the raid, so the instance owes the Cache
the items of the players at his win and the script `mcore_cache_loot` (modules/mod-dungeon-bosses/src/MoltenCore/
instance_molten_core_rework.cpp) draws them from the list into the chest's own fill, at its first open.

**What goes** (live SELECT 2026-12-23, creature_loot_template, reference_loot_template and every other loot table):

  - the stock gear references of the nine killable bosses, all ungrouped 100% rows (Lucifron 30357 and 30488, Magmadar
    30338 to 30340, Gehennas 30365 and 30366, Garr 30352 to 30354, Shazzrah 30367 and 30368, Geddon 30349 and 30350,
    Sulfuron 30355 and 30356, Golemagg 30343 to 30345, Ragnaros 30484, 30485, 30547, 30549 and 30550) and their 24
    pools, which no other creature, gameobject, item or pool uses. They hold 54 of the 72 stock T1 pieces (itemsets
    201 to 209), the stock list items that are on the new lists, and Ragnaros's two Tier 2 leg pools (ruling 103);
  - Ragnaros's old-world pool: his two rolls on reference 30171 (ruling 106). The pool itself stays: Nefarian (11583)
    and reference 30330 still use it;
  - the other 18 of the 72, the T1 belts and bracers (ruling 8): reference 1409000, a 5% roll on 13 trash lootids
    (11658, 11659, 11661, 11662, 11665, 11666, 11667, 11668, 11673, 12076, 12100, 12101, 12119), and the pool; plus the
    same 18 as single rows (0.1% to 0.8%) of both Majordomo guard kinds, 11663 and 11664, which keep every other stock
    row.

**What stays** (every row a test lists): Fiery Core 17010, the elemental mats (7068, 7075, 7076, 7077, 7078, 4787, 8150,
17011), the recipe pool 30001 and the Molten recipe roll 1701001, Narain's Scrying Goggles 20951, the four Hands for
Hydraxis (17329, 17330, 17331, 17332, quest required), Essence of the Firelord 19017, Draconic for Dummies 21110, the
legendary rolls (Eye of Sulfuras 17204, Sulfuron Ingot 17203, both Bindings of the Windseeker 18563 and 18564 at 3%).
They are group 0 of the normal lootids and copy unchanged onto each heroic lootid
(lib/loot_tables.py `derive_heroic_copies`; section 7.7 row u).

**Corpse size.** A corpse holds 18 loot rows (quest items sit in their own 32, LootMgr.cpp `Loot::AddItem`). At 40
players a kill adds 8 list items, or 8 plus 4 hard mode items on Ragnaros. The stock rows that are left and count
against the 18 are at most nine (Golemagg: Fiery Core, four mats, Lava Core, the Ingot, the recipe pool 30001 and the
Molten recipe roll), so the worst kill is Golemagg's 17; Ragnaros's heroic hard mode kill is 12 plus five, also 17.
"""

import ast
import re
from pathlib import Path

from lib.dsl.loot import boss_loot, loot_pool, remove_loot_rows, remove_reference_pool

LIST_GROUP = 1
HARD_MODE_GROUP = 2
# A LootMode bit no Molten Core boss ever sets: a link row never rolls (see the docstring).
NEVER_SET = 0x8000

# The slots of MoltenCoreRework.h and the list ids of BossListRef(): normal 1702010 + slot, heroic 1702020 + slot.
NORMAL_FIRST = 1702010
HEROIC_FIRST = 1702020
HARD_MODE_LIST = 1702030

SLOT_LUCIFRON, SLOT_MAGMADAR, SLOT_GEHENNAS, SLOT_GARR, SLOT_SHAZZRAH = 0, 1, 2, 3, 4
SLOT_GEDDON, SLOT_SULFURON, SLOT_GOLEMAGG, SLOT_MAJORDOMO, SLOT_RAGNAROS = 5, 6, 7, 8, 9

# Majordomo's Cache (gameobject 179703, gameobject_loot_template 16719): two pools the hand rev links.
MAJORDOMO_CACHE_LISTS = (NORMAL_FIRST + SLOT_MAJORDOMO, HEROIC_FIRST + SLOT_MAJORDOMO)

# The stock 1409000 belt and bracer pool (18 T1 pieces) every trash kind rolls at 5%, ruling 8.
TRASH_BELT_BRACER_POOL = 1409000
TRASH_LOOTIDS = (11658, 11659, 11661, 11662, 11665, 11666, 11667, 11668, 11673, 12076, 12100, 12101, 12119)
# The same 18 pieces (itemsets 201 to 209: belts and bracers) as single rows of both Majordomo guard kinds.
GUARD_LOOTIDS = (11663, 11664)
T1_BELTS_AND_BRACERS = (
    16799, 16802, 16804, 16806, 16817, 16819, 16825, 16827, 16828, 16830, 16838, 16840, 16850, 16851, 16857, 16858,
    16861, 16864,
)
# Ragnaros's two rolls on the old-world pool (ruling 106); the pool stays for its other users.
OLD_WORLD_POOL = 30171

# (slot, boss name, normal lootid, normal list key tuple, T1 token key or None, stock gear references cut from the
# normal lootid's group 0). Keys are the gear stage's (molten_core_list_a/b/c.py), in its table order.
BOSSES = (
    (SLOT_LUCIFRON, "Lucifron", 12118, (
        "mc_cuffs_of_the_unwoven_curse", "mc_manastorm_leggings", "mc_choker_of_enlightenment",
        "mc_heavy_dark_iron_ring", "mc_lucifrons_lifted_doom", "mc_doomspitter", "mc_crimson_shocker",
        "mc_libram_of_lifted_curses",
    ), None, (30357, 30488)),
    (SLOT_MAGMADAR, "Magmadar", 11982, (
        "mc_belt_of_the_unfrenzied_hound", "mc_bracers_of_the_quenched_rune", "mc_medallion_of_steadfast_might",
        "mc_frenzied_hounds_fang", "mc_eskhandars_right_claw", "mc_earthshaker", "mc_strikers_mark",
        "mc_idol_of_the_frenzied_pack",
    ), None, (30338, 30339, 30340)),
    (SLOT_GEHENNAS, "Gehennas", 12259, (
        "mc_robe_of_volatile_power", "mc_wraps_of_the_burned_off_curse", "mc_cord_of_the_doused_rune",
        "mc_sabatons_of_the_flamewalker", "mc_flamewaker_legplates", "mc_cloak_of_rained_ash", "mc_ring_of_spell_power",
        "mc_sorcerous_dagger",
    ), "mc_token_hands", (30365, 30366)),
    (SLOT_GARR, "Garr", 12057, (
        "mc_deep_earth_spaulders", "mc_rubble_bound_bracers", "mc_magma_tempered_boots", "mc_quick_strike_ring",
        "mc_gutgore_ripper", "mc_aurastone_hammer", "mc_brutality_blade", "mc_drillborer_disk",
    ), "mc_token_head", (30352, 30353, 30354)),
    (SLOT_SHAZZRAH, "Shazzrah", 12264, (
        "mc_aged_core_leather_gloves", "mc_belt_of_the_blink_step", "mc_salamander_scale_pants",
        "mc_helm_of_the_lifegiver", "mc_bracers_of_the_linked_gate", "mc_pendant_of_the_counterspell",
        "mc_shazzrahs_gate_shard", "mc_fire_runed_grimoire",
    ), "mc_token_feet", (30367, 30368)),
    (SLOT_GEDDON, "Baron Geddon", 12056, (
        "mc_mana_igniting_cord", "mc_cinderhide_wristwraps", "mc_girdle_of_the_second_detonation",
        "mc_flameguard_gauntlets", "mc_seal_of_the_archmagus", "mc_shard_of_the_flame",
        "mc_talisman_of_ephemeral_power", "mc_totem_of_the_living_bomb",
    ), None, (30349, 30350)),
    (SLOT_SULFURON, "Sulfuron Harbinger", 12098, (
        "mc_mantle_of_the_dark_mending", "mc_wristguards_of_stability", "mc_pauldrons_of_the_flame_standard",
        "mc_drape_of_the_harbinger", "mc_flamewaker_priests_kris", "mc_flamewakers_hatchet",
        "mc_harbingers_flameblade", "mc_shadowstrike",
    ), None, (30355, 30356)),
    (SLOT_GOLEMAGG, "Golemagg", 11988, (
        "mc_corehound_leash_girdle", "mc_magmaforged_vambraces", "mc_link_of_the_burning_chain",
        "mc_golemaggs_knuckle", "mc_azuresong_mageblade", "mc_obsidian_edged_blade", "mc_staff_of_dominance",
        "mc_blastershot_launcher",
    ), "mc_token_chest", (30343, 30344, 30345)),
    (SLOT_RAGNAROS, "Ragnaros", 11502, (
        "mc_crown_of_destruction", "mc_onslaught_girdle", "mc_cloak_of_the_shrouded_mists", "mc_dragons_blood_cape",
        "mc_choker_of_the_fire_lord", "mc_band_of_accuria", "mc_band_of_sulfuras", "mc_essence_of_the_pure_flame",
        "mc_perditions_blade", "mc_spinal_reaper", "mc_bonereavers_edge", "mc_malistars_defender",
    ), None, (OLD_WORLD_POOL, 30484, 30485, 30547, 30549, 30550)),
)

# Majordomo Executus: ten items (the Cache's list), no token. His lootid is 0.
MAJORDOMO_ITEMS = (
    "mc_gloves_of_the_hypnotic_flame", "mc_sash_of_whispered_secrets", "mc_fireguard_shoulders",
    "mc_wild_growth_spaulders", "mc_wristguards_of_true_flight", "mc_core_forged_greaves", "mc_fireproof_cloak",
    "mc_cauterizing_band", "mc_core_hound_tooth", "mc_finkles_lava_dredger",
)

# Ragnaros's hard mode list (item level 81, one per ten players): the five trinkets of the spec's hard mode table.
RAGNAROS_HARD_MODE = (
    "mchm_splitting_blow", "mchm_living_meteor", "mchm_brand_of_the_seven_runes", "mchm_heart_of_the_living_flame",
    "mchm_cooled_magma_heart",
)

# The pools the stock cuts leave unused (every stock gear reference above except the old-world pool).
REMOVED_POOLS = tuple(sorted(ref for _slot, _name, _lootid, _keys, _token, refs in BOSSES for ref in refs
                             if ref != OLD_WORLD_POOL))

_DUNGEON_FILE = Path(__file__).resolve().parents[1] / "world" / "dungeons" / "molten_core.py"


def _dungeon_text() -> str:
    return _DUNGEON_FILE.read_text(encoding="utf-8") if _DUNGEON_FILE.is_file() else ""


def _heroic_id_table(text: str) -> dict[int, int]:
    """The dungeon file's `_HEROIC_ID` (normal entry -> the heroic id the write run mints), {} when it has none."""
    found = re.search(r"^_HEROIC_ID = (\{.*?\n\})", text, re.MULTILINE | re.DOTALL)
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1])) if found else {}


def _heroic_own_loot(text: str) -> bool:
    """True once the dungeon file gives the bosses' heroic bodies their own lootid (`_HEROIC_BOSS_OWN_LOOT = True`)."""
    return re.findall(r"^_HEROIC_BOSS_OWN_LOOT\s*=\s*(True|False)\s*$", text, re.MULTILINE) == ["True"]


_TEXT = _dungeon_text()
HEROIC_ID = _heroic_id_table(_TEXT)
HEROIC_OWN_LOOT = _heroic_own_loot(_TEXT)


def normal_list_ref(slot: int) -> int:
    return NORMAL_FIRST + slot


def heroic_list_ref(slot: int) -> int:
    return HEROIC_FIRST + slot


def declare_normal() -> None:
    """The normal lists with their links, the stock cuts, the Cache's two pools and the trash cuts."""
    for slot, _name, lootid, keys, token, refs in BOSSES:
        pool = (*keys, token) if token else keys
        boss_loot(lootid, pool, tier="normal", group=LIST_GROUP, picks=2, reference=normal_list_ref(slot),
                  loot_mode=NEVER_SET, hard_mode_only=True)
        remove_loot_rows(
            lootid, group=0, references=refs,
            why="the stock gear lists and the 72 stock T1 pieces are on the boss's own list now (rulings 102, 103, "
                "106, 108); the mats, the recipe rolls, the quest items and the legendary rolls stay"
        )
    loot_pool(normal_list_ref(SLOT_MAJORDOMO), MAJORDOMO_ITEMS, tier="normal",
              why="Majordomo Executus, the Cache of the Firelord")
    loot_pool(heroic_list_ref(SLOT_MAJORDOMO), MAJORDOMO_ITEMS, tier="heroic",
              why="Majordomo Executus, the Cache of the Firelord")

    for lootid in TRASH_LOOTIDS:
        remove_loot_rows(lootid, group=0, references=(TRASH_BELT_BRACER_POOL,),
                         why="the trash belt and bracer roll goes; the standalone wrists and waists are on the bosses' "
                             "lists (ruling 8)")
    for lootid in GUARD_LOOTIDS:
        remove_loot_rows(lootid, T1_BELTS_AND_BRACERS, group=0,
                         why="the stock T1 belts and bracers stop dropping directly (ruling 8); the guards keep "
                             "their other stock rows")
    for pool in (TRASH_BELT_BRACER_POOL, *REMOVED_POOLS):
        remove_reference_pool(pool, why="its users are cut above: the stock gear lists and the T1 belts and bracers "
                                        "are on the bosses' own lists now (rulings 8, 102, 108)")


def declare_heroic(heroic_id: dict[int, int]) -> None:
    """The heroic lists on the heroic bodies' own lootids (`heroic_id`: normal entry -> heroic entry) and Ragnaros's
    hard mode list as his group 2."""
    for slot, _name, lootid, keys, token, _refs in BOSSES:
        heroic = heroic_id[lootid]
        pool = (*keys, token) if token else keys
        boss_loot(heroic, pool, tier="heroic", group=LIST_GROUP, picks=2, reference=heroic_list_ref(slot),
                  loot_mode=NEVER_SET, hard_mode_only=True)
        if slot == SLOT_RAGNAROS:
            boss_loot(heroic, RAGNAROS_HARD_MODE, tier="heroic_hm", group=HARD_MODE_GROUP, picks=2,
                      reference=HARD_MODE_LIST, loot_mode=NEVER_SET, hard_mode_only=True)


declare_normal()
if HEROIC_OWN_LOOT:
    _missing = [lootid for _s, _n, lootid, _k, _t, _r in BOSSES if lootid not in HEROIC_ID]
    if _missing:
        raise ValueError(f"molten_core.py sets _HEROIC_BOSS_OWN_LOOT but _HEROIC_ID has no heroic entry for {_missing}")
    declare_heroic(HEROIC_ID)
