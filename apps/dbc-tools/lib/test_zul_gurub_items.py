"""
The Zul'Gurub list items (the gear stage): source/items/zul_gurub.py.

Checks:
  - the list: 112 items on the `raid_t1` ladder, keys `zg_`, 91 `base=` stock entries (all Alter) and 21 new items, the
    bosses' counts (Jeklik 11, Venoxis 10, Mar'li 10, Thekal 11, Arlokk 10, Mandokir 12, Jin'do 12, Hakkar 14,
    Gahz'ranka 10, Edge of Madness 12), no other declaration owning a stock entry;
  - the doc's stats: each item's primary and secondaries are the stats docs/dungeons/zul-gurub-rework.md ## Loot
    "Approved list" names for it (Stamina is everywhere, so it is left out) plus the ruled differences (Z5 C: the four
    primary-only weapons get a Solo secondary; Z9 A: Dodge, Versatility on the two Agility tank items; Z8 A: the Bag
    of Whammies keeps no effect); when the nested docs repo is present, the spec's table and the tracker
    docs/dungeons/raid-loot-t1.md "### Zul'Gurub" are parsed and compared with this file's tables (names, boss, call,
    type, slot, stats), the ruled differences listed (set ZG_DOCS_DIR to a docs/ checkout to run it from a worktree);
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names;
  - levels: every item is Epic at item level 66 on the Normal tier and Epic 76 on the Heroic tier (Z1 B), required
    level 60, Bind on Pickup; the stock levels and qualities are pinned from a live read (65 x13, 66 x8, 68 x54, 71
    x16; 56 Rare and 35 Epic) so the 83 re-leveled rows and the 56 re-qualitied ones are named;
  - the ladder: Normal (step 0, label "Normal") and Heroic (step 1, flag 0x8, no label), sockets on both tiers;
  - every shape exists, jewelry carries secondaries only, every Solo secondary is declared, the tank pieces, the four
    primary-led weapons (Z5 C), Dodge/Versatility on the two Agility tank items (Z9 A);
  - the 21 new items: a look donor of the right type, unused by any other declaration (by registry) and by the crafted
    set data, free names, Bind on Pickup, required level 60;
  - the ten sockets (Z3 B: colors, bonuses, 8 budget points) on both tiers, nobody else socketed;
  - the twelve cleared mini sets (Z4 B) on both tiers, the stock `maxcount` 1 of the 21 unique items on both tiers;
  - the nine effects (Z6 B, Z7 A): a `scale="budget"` spell of zul_gurub_effects.py in the right trigger, rate and
    cooldown, the 0.7 effect discount on both tiers, a limit category for these nine only, no stock spell left on any
    emitted row except as a replacement and every other stock spell slot absorbed;
  - the weapons: the role cells are frozen (no cell is appended), Spell Power from DPS on the caster weapons only, the
    DPS against the stock rows (the weapons read small: ruled);
  - the materialized rows: every shape stat has a point on both tiers, no dead stat.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_items.py
"""

from __future__ import annotations

import os
import re
import sys
import unittest
from dataclasses import dataclass
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl.items import NULL_PRIMARY_SHAPE, Quality, Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

DOCS_DIR = Path(os.environ.get("ZG_DOCS_DIR") or REPO_ROOT / "docs")
R, B = Socket.RED, Socket.BLUE
JEKLIK, VENOXIS, MARLI, THEKAL, ARLOKK = "Jeklik", "Venoxis", "Mar'li", "Thekal", "Arlokk"
MANDOKIR, JINDO, HAKKAR, GAHZRANKA, EDGE = "Mandokir", "Jin'do", "Hakkar", "Gahz'ranka", "Edge of Madness"
BOSS_COUNT = {JEKLIK: 11, VENOXIS: 10, MARLI: 10, THEKAL: 11, ARLOKK: 10, MANDOKIR: 12, JINDO: 12, HAKKAR: 14,
              GAHZRANKA: 10, EDGE: 12}
ILVL, HEROIC_ILVL, REQUIRED_LEVEL = 66, 76, 60
HEROIC_TOOLTIP_FLAG = 0x8

# key -> (boss, stock entry or None for a new item, the spec's stats in the spec's order), from the spec's table.
LIST = {
    "zg_zulian_headdress": (JEKLIK, 22720, "Spi Vers Mastery"),
    "zg_animists_spaulders": (JEKLIK, 19928, "Spi Haste Mastery"),
    "zg_seafury_boots": (JEKLIK, 20262, "Int Crit CDH"),
    "zg_peacekeeper_boots": (JEKLIK, 20265, "Int Haste Vers"),
    "zg_cloak_of_the_hakkari_worshippers": (JEKLIK, 22711, "Int Haste Proc"),
    "zg_jekliks_opaline_talisman": (JEKLIK, 19923, "Vers CDH"),
    "zg_primalists_band": (JEKLIK, 19920, "Haste Mastery"),
    "zg_seal_of_servitude": (JEKLIK, None, "CDH Proc"),
    "zg_jekliks_crusher": (JEKLIK, 19918, "Str"),
    "zg_zulian_defender": (JEKLIK, 19915, "Int Haste Mastery"),
    "zg_bloodseekers_fang": (JEKLIK, None, "Agi Haste"),
    "zg_belt_of_untapped_power": (VENOXIS, 22716, "Int Crit Mastery"),
    "zg_blooddrenched_footpads": (VENOXIS, 19906, "Agi Haste Vers"),
    "zg_runed_bloodstained_hauberk": (VENOXIS, 19904, "Agi Crit Mastery"),
    "zg_gloves_of_the_tormented": (VENOXIS, 22715, "Agi Haste Proc"),
    "zg_chestguard_of_the_shed_skin": (VENOXIS, None, "Int Haste Mastery"),
    "zg_zulian_tigerhide_cloak": (VENOXIS, 19907, "Agi Haste Mastery"),
    "zg_zanzils_band": (VENOXIS, 19905, "Crit Proc"),
    "zg_fang_of_venoxis": (VENOXIS, 19903, "Int Proc"),
    "zg_zulian_stone_axe": (VENOXIS, 19900, "Agi Haste"),
    "zg_totem_of_the_serpents_coil": (VENOXIS, None, "Int Haste"),
    "zg_spinners_silk_mantle": (MARLI, None, "Int Crit Proc"),
    "zg_flowing_ritual_robes": (MARLI, 20032, "Spi Haste CDH"),
    "zg_broodmothers_carapace": (MARLI, None, "Agi Dodge Parry"),
    "zg_bloodstained_greaves": (MARLI, 19919, "Agi Crit Vers"),
    "zg_sacrificial_gauntlets": (MARLI, 22714, "Str Haste Mastery"),
    "zg_talisman_of_protection": (MARLI, 19871, "Vers Mastery"),
    "zg_band_of_jin": (MARLI, 19925, "Haste Vers"),
    "zg_band_of_servitude": (MARLI, 22721, "Crit CDH"),
    "zg_marlis_eye": (MARLI, 19930, "Int CDH"),
    "zg_marlis_touch": (MARLI, 19927, "Spi Haste"),
    "zg_ritualistic_legguards": (THEKAL, 19899, "Spi Crit Vers"),
    "zg_betrayers_boots": (THEKAL, 19897, "Int Haste Vers"),
    "zg_blooddrenched_mask": (THEKAL, 22718, "Agi Crit Proc"),
    "zg_seafury_leggings": (THEKAL, 20260, "Int Haste Mastery"),
    "zg_peacekeeper_leggings": (THEKAL, 20266, "Int Crit CDH"),
    "zg_might_of_the_tribe": (THEKAL, 22712, "Str Dodge Parry"),
    "zg_seal_of_jin": (THEKAL, 19898, "Crit Vers"),
    "zg_band_of_the_gurubashi_berserker": (THEKAL, None, "Vers CDH"),
    "zg_thekals_grasp": (THEKAL, 19896, "Agi Crit"),
    "zg_zulian_slicer": (THEKAL, 19901, "Agi"),
    "zg_libram_of_the_tigers_oath": (THEKAL, None, "Str Crit"),
    "zg_prowlers_hide_jerkin": (ARLOKK, None, "Agi Crit Haste"),
    "zg_shadowstalkers_legguards": (ARLOKK, None, "Agi Dodge Vers"),
    "zg_bloodsoaked_greaves": (ARLOKK, 19913, "Str Dodge Parry"),
    "zg_overlords_onyx_band": (ARLOKK, 19912, "Vers Mastery"),
    "zg_seal_of_the_gurubashi_berserker": (ARLOKK, 22722, "Crit Haste"),
    "zg_arlokks_grasp": (ARLOKK, 19910, "Agi Proc"),
    "zg_zulian_scepter_of_rites": (ARLOKK, 22713, "Spi Mastery"),
    "zg_will_of_arlokk": (ARLOKK, 19909, "Spi Mastery CDH"),
    "zg_arlokks_hoodoo_stick": (ARLOKK, 19922, "Int Crit Haste"),
    "zg_gong_strikers_repeater": (ARLOKK, None, "Agi Crit"),
    "zg_bloodtinged_kilt": (MANDOKIR, 19895, "Int Haste Proc"),
    "zg_blooddrenched_grips": (MANDOKIR, 19869, "Agi Crit Mastery"),
    "zg_animists_leggings": (MANDOKIR, 19877, "Spi Crit CDH"),
    "zg_bloodsoaked_pauldrons": (MANDOKIR, 19878, "Str Dodge Block"),
    "zg_hakkari_loa_cloak": (MANDOKIR, 19870, "Spi Haste Mastery"),
    "zg_primalists_seal": (MANDOKIR, 19863, "Mastery CDH"),
    "zg_overlords_crimson_band": (MANDOKIR, 19873, "Vers Proc"),
    "zg_zanzils_seal": (MANDOKIR, 19893, "Haste Proc"),
    "zg_warblade_of_the_hakkari_off_hand": (MANDOKIR, 19866, "Agi Haste"),
    "zg_bloodlords_defender": (MANDOKIR, 19867, "Str Parry"),
    "zg_halberd_of_smiting": (MANDOKIR, 19874, "Str"),
    "zg_mandokirs_sting": (MANDOKIR, 20038, "Agi Crit Haste"),
    "zg_the_hexxers_cover": (JINDO, 19886, "Int Crit Haste"),
    "zg_bloodtinged_gloves": (JINDO, 19929, "Int Mastery CDH"),
    "zg_blooddrenched_leggings": (JINDO, 19889, "Agi Haste Mastery"),
    "zg_animists_boots": (JINDO, 19892, "Spi Haste Vers"),
    "zg_bloodstained_coif": (JINDO, 19875, "Agi Haste Vers"),
    "zg_bloodstained_legplates": (JINDO, 19887, "Agi Crit Proc"),
    "zg_bloodsoaked_gauntlets": (JINDO, 19894, "Str Dodge Parry"),
    "zg_overlords_embrace": (JINDO, 19888, "Agi Dodge Vers"),
    "zg_jindos_evil_eye": (JINDO, 19885, "Haste CDH"),
    "zg_jindos_hexxer": (JINDO, 19890, "Int Crit"),
    "zg_jindos_judgement": (JINDO, 19884, "Int Haste Vers"),
    "zg_jindos_bag_of_whammies": (JINDO, 19891, "Int Proc"),
    "zg_seafury_gauntlets": (HAKKAR, 20257, "Int Crit Vers"),
    "zg_peacekeeper_gauntlets": (HAKKAR, 20264, "Int Mastery Proc"),
    "zg_bloodsoaked_legplates": (HAKKAR, 19855, "Str Dodge Vers"),
    "zg_cloak_of_consumption": (HAKKAR, 19857, "Int Crit CDH"),
    "zg_the_eye_of_hakkar": (HAKKAR, 19856, "Crit Proc"),
    "zg_soul_corrupters_necklace": (HAKKAR, 19876, "Haste Mastery"),
    "zg_fang_of_the_faceless": (HAKKAR, 19859, "Agi Crit"),
    "zg_ancient_hakkari_manslayer": (HAKKAR, 19852, "Str"),
    "zg_bloodcaller": (HAKKAR, 19864, "Int Haste Mastery"),
    "zg_warblade_of_the_hakkari": (HAKKAR, 19865, "Agi Mastery"),
    "zg_zinrokh_destroyer_of_worlds": (HAKKAR, 19854, "Str Crit Mastery"),
    "zg_aegis_of_the_blood_god": (HAKKAR, 19862, "Str Block Parry"),
    "zg_gurubashi_dwarf_destroyer": (HAKKAR, 19853, "Str Vers Mastery"),
    "zg_touch_of_chaos": (HAKKAR, 19861, "Int Proc"),
    "zg_forors_eyepatch": (GAHZRANKA, 19945, "Agi Haste Vers"),
    "zg_riptide_pauldrons": (GAHZRANKA, None, "Int Crit Mastery"),
    "zg_tidecallers_scale_hauberk": (GAHZRANKA, None, "Int Haste CDH"),
    "zg_legplates_of_the_deep": (GAHZRANKA, None, "Str Haste Mastery"),
    "zg_nat_pagles_broken_reel": (GAHZRANKA, 19947, "Haste Proc"),
    "zg_vial_of_the_low_tide": (GAHZRANKA, None, "Int Mastery"),
    "zg_tigules_harpoon": (GAHZRANKA, 19946, "Agi Crit Vers"),
    "zg_nat_pagles_fish_terminator": (GAHZRANKA, 19944, "Agi Haste Mastery"),
    "zg_frostbitten_shell_bulwark": (GAHZRANKA, None, "Str Dodge Block"),
    "zg_idol_of_the_sea_turtle": (GAHZRANKA, None, "Spi Haste"),
    "zg_hazzarahs_dreamweave_shroud": (EDGE, None, "Int Vers Mastery"),
    "zg_stormwitchs_epaulets": (EDGE, None, "Agi Haste Proc"),
    "zg_iron_blood_breastplate": (EDGE, None, "Str Dodge Parry"),
    "zg_renatakis_thousand_cuts": (EDGE, None, "Agi Crit"),
    "zg_wushoolays_poker": (EDGE, 19965, "Int Mastery"),
    "zg_grileks_carver": (EDGE, 19962, "Str Crit Mastery"),
    "zg_grileks_grinder": (EDGE, 19961, "Str Haste"),
    "zg_renatakis_soul_conduit": (EDGE, 19964, "Spi Crit"),
    "zg_fiery_retributer": (EDGE, 19968, "Str Dodge"),
    "zg_pitchfork_of_madness": (EDGE, 19963, "Agi Dodge Parry"),
    "zg_hoodoo_hunting_bow": (EDGE, 19993, "Agi Vers"),
    "zg_thoughtblighter": (EDGE, 19967, "Spi CDH"),
}

# The doc's names.
NAMES = {
    "zg_zulian_headdress": "Zulian Headdress",
    "zg_animists_spaulders": "Animist's Spaulders",
    "zg_seafury_boots": "Seafury Boots",
    "zg_peacekeeper_boots": "Peacekeeper Boots",
    "zg_cloak_of_the_hakkari_worshippers": "Cloak of the Hakkari Worshippers",
    "zg_jekliks_opaline_talisman": "Jeklik's Opaline Talisman",
    "zg_primalists_band": "Primalist's Band",
    "zg_seal_of_servitude": "Seal of Servitude",
    "zg_jekliks_crusher": "Jeklik's Crusher",
    "zg_zulian_defender": "Zulian Defender",
    "zg_bloodseekers_fang": "Bloodseeker's Fang",
    "zg_belt_of_untapped_power": "Belt of Untapped Power",
    "zg_blooddrenched_footpads": "Blooddrenched Footpads",
    "zg_runed_bloodstained_hauberk": "Runed Bloodstained Hauberk",
    "zg_gloves_of_the_tormented": "Gloves of the Tormented",
    "zg_chestguard_of_the_shed_skin": "Chestguard of the Shed Skin",
    "zg_zulian_tigerhide_cloak": "Zulian Tigerhide Cloak",
    "zg_zanzils_band": "Zanzil's Band",
    "zg_fang_of_venoxis": "Fang of Venoxis",
    "zg_zulian_stone_axe": "Zulian Stone Axe",
    "zg_totem_of_the_serpents_coil": "Totem of the Serpent's Coil",
    "zg_spinners_silk_mantle": "Spinner's Silk Mantle",
    "zg_flowing_ritual_robes": "Flowing Ritual Robes",
    "zg_broodmothers_carapace": "Broodmother's Carapace",
    "zg_bloodstained_greaves": "Bloodstained Greaves",
    "zg_sacrificial_gauntlets": "Sacrificial Gauntlets",
    "zg_talisman_of_protection": "Talisman of Protection",
    "zg_band_of_jin": "Band of Jin",
    "zg_band_of_servitude": "Band of Servitude",
    "zg_marlis_eye": "Mar'li's Eye",
    "zg_marlis_touch": "Mar'li's Touch",
    "zg_ritualistic_legguards": "Ritualistic Legguards",
    "zg_betrayers_boots": "Betrayer's Boots",
    "zg_blooddrenched_mask": "Blooddrenched Mask",
    "zg_seafury_leggings": "Seafury Leggings",
    "zg_peacekeeper_leggings": "Peacekeeper Leggings",
    "zg_might_of_the_tribe": "Might of the Tribe",
    "zg_seal_of_jin": "Seal of Jin",
    "zg_band_of_the_gurubashi_berserker": "Band of the Gurubashi Berserker",
    "zg_thekals_grasp": "Thekal's Grasp",
    "zg_zulian_slicer": "Zulian Slicer",
    "zg_libram_of_the_tigers_oath": "Libram of the Tiger's Oath",
    "zg_prowlers_hide_jerkin": "Prowler's Hide Jerkin",
    "zg_shadowstalkers_legguards": "Shadowstalker's Legguards",
    "zg_bloodsoaked_greaves": "Bloodsoaked Greaves",
    "zg_overlords_onyx_band": "Overlord's Onyx Band",
    "zg_seal_of_the_gurubashi_berserker": "Seal of the Gurubashi Berserker",
    "zg_arlokks_grasp": "Arlokk's Grasp",
    "zg_zulian_scepter_of_rites": "Zulian Scepter of Rites",
    "zg_will_of_arlokk": "Will of Arlokk",
    "zg_arlokks_hoodoo_stick": "Arlokk's Hoodoo Stick",
    "zg_gong_strikers_repeater": "Gong-Striker's Repeater",
    "zg_bloodtinged_kilt": "Bloodtinged Kilt",
    "zg_blooddrenched_grips": "Blooddrenched Grips",
    "zg_animists_leggings": "Animist's Leggings",
    "zg_bloodsoaked_pauldrons": "Bloodsoaked Pauldrons",
    "zg_hakkari_loa_cloak": "Hakkari Loa Cloak",
    "zg_primalists_seal": "Primalist's Seal",
    "zg_overlords_crimson_band": "Overlord's Crimson Band",
    "zg_zanzils_seal": "Zanzil's Seal",
    "zg_warblade_of_the_hakkari_off_hand": "Warblade of the Hakkari",
    "zg_bloodlords_defender": "Bloodlord's Defender",
    "zg_halberd_of_smiting": "Halberd of Smiting",
    "zg_mandokirs_sting": "Mandokir's Sting",
    "zg_the_hexxers_cover": "The Hexxer's Cover",
    "zg_bloodtinged_gloves": "Bloodtinged Gloves",
    "zg_blooddrenched_leggings": "Blooddrenched Leggings",
    "zg_animists_boots": "Animist's Boots",
    "zg_bloodstained_coif": "Bloodstained Coif",
    "zg_bloodstained_legplates": "Bloodstained Legplates",
    "zg_bloodsoaked_gauntlets": "Bloodsoaked Gauntlets",
    "zg_overlords_embrace": "Overlord's Embrace",
    "zg_jindos_evil_eye": "Jin'do's Evil Eye",
    "zg_jindos_hexxer": "Jin'do's Hexxer",
    "zg_jindos_judgement": "Jin'do's Judgement",
    "zg_jindos_bag_of_whammies": "Jin'do's Bag of Whammies",
    "zg_seafury_gauntlets": "Seafury Gauntlets",
    "zg_peacekeeper_gauntlets": "Peacekeeper Gauntlets",
    "zg_bloodsoaked_legplates": "Bloodsoaked Legplates",
    "zg_cloak_of_consumption": "Cloak of Consumption",
    "zg_the_eye_of_hakkar": "The Eye of Hakkar",
    "zg_soul_corrupters_necklace": "Soul Corrupter's Necklace",
    "zg_fang_of_the_faceless": "Fang of the Faceless",
    "zg_ancient_hakkari_manslayer": "Ancient Hakkari Manslayer",
    "zg_bloodcaller": "Bloodcaller",
    "zg_warblade_of_the_hakkari": "Warblade of the Hakkari",
    "zg_zinrokh_destroyer_of_worlds": "Zin'rokh, Destroyer of Worlds",
    "zg_aegis_of_the_blood_god": "Aegis of the Blood God",
    "zg_gurubashi_dwarf_destroyer": "Gurubashi Dwarf Destroyer",
    "zg_touch_of_chaos": "Touch of Chaos",
    "zg_forors_eyepatch": "Foror's Eyepatch",
    "zg_riptide_pauldrons": "Riptide Pauldrons",
    "zg_tidecallers_scale_hauberk": "Tidecaller's Scale Hauberk",
    "zg_legplates_of_the_deep": "Legplates of the Deep",
    "zg_nat_pagles_broken_reel": "Nat Pagle's Broken Reel",
    "zg_vial_of_the_low_tide": "Vial of the Low Tide",
    "zg_tigules_harpoon": "Tigule's Harpoon",
    "zg_nat_pagles_fish_terminator": "Nat Pagle's Fish Terminator",
    "zg_frostbitten_shell_bulwark": "Frostbitten Shell Bulwark",
    "zg_idol_of_the_sea_turtle": "Idol of the Sea Turtle",
    "zg_hazzarahs_dreamweave_shroud": "Hazza'rah's Dreamweave Shroud",
    "zg_stormwitchs_epaulets": "Stormwitch's Epaulets",
    "zg_iron_blood_breastplate": "Iron Blood Breastplate",
    "zg_renatakis_thousand_cuts": "Renataki's Thousand Cuts",
    "zg_wushoolays_poker": "Wushoolay's Poker",
    "zg_grileks_carver": "Gri'lek's Carver",
    "zg_grileks_grinder": "Gri'lek's Grinder",
    "zg_renatakis_soul_conduit": "Renataki's Soul Conduit",
    "zg_fiery_retributer": "Fiery Retributer",
    "zg_pitchfork_of_madness": "Pitchfork of Madness",
    "zg_hoodoo_hunting_bow": "Hoodoo Hunting Bow",
    "zg_thoughtblighter": "Thoughtblighter",
}

# The doc's (type, slot), normalized (see `_norm`): cloaks are "cloak", jewelry has no type.
TYPES = {
    "zg_zulian_headdress": ('cloth', 'head'),
    "zg_animists_spaulders": ('leather', 'shoulder'),
    "zg_seafury_boots": ('mail', 'feet'),
    "zg_peacekeeper_boots": ('plate', 'feet'),
    "zg_cloak_of_the_hakkari_worshippers": ('cloak', 'back'),
    "zg_jekliks_opaline_talisman": ('', 'neck'),
    "zg_primalists_band": ('', 'finger'),
    "zg_seal_of_servitude": ('', 'finger'),
    "zg_jekliks_crusher": ('mace', 'two hand'),
    "zg_zulian_defender": ('shield', 'off hand'),
    "zg_bloodseekers_fang": ('thrown', 'ranged'),
    "zg_belt_of_untapped_power": ('cloth', 'waist'),
    "zg_blooddrenched_footpads": ('leather', 'feet'),
    "zg_runed_bloodstained_hauberk": ('mail', 'chest'),
    "zg_gloves_of_the_tormented": ('mail', 'hands'),
    "zg_chestguard_of_the_shed_skin": ('plate', 'chest'),
    "zg_zulian_tigerhide_cloak": ('cloak', 'back'),
    "zg_zanzils_band": ('', 'finger'),
    "zg_fang_of_venoxis": ('dagger', 'main hand'),
    "zg_zulian_stone_axe": ('axe', 'two hand'),
    "zg_totem_of_the_serpents_coil": ('relic', 'relic'),
    "zg_spinners_silk_mantle": ('cloth', 'shoulder'),
    "zg_flowing_ritual_robes": ('cloth', 'chest'),
    "zg_broodmothers_carapace": ('leather', 'chest'),
    "zg_bloodstained_greaves": ('mail', 'feet'),
    "zg_sacrificial_gauntlets": ('plate', 'hands'),
    "zg_talisman_of_protection": ('', 'neck'),
    "zg_band_of_jin": ('', 'finger'),
    "zg_band_of_servitude": ('', 'finger'),
    "zg_marlis_eye": ('trinket', 'trinket'),
    "zg_marlis_touch": ('wand', 'ranged'),
    "zg_ritualistic_legguards": ('cloth', 'legs'),
    "zg_betrayers_boots": ('cloth', 'feet'),
    "zg_blooddrenched_mask": ('leather', 'head'),
    "zg_seafury_leggings": ('mail', 'legs'),
    "zg_peacekeeper_leggings": ('plate', 'legs'),
    "zg_might_of_the_tribe": ('cloak', 'back'),
    "zg_seal_of_jin": ('', 'finger'),
    "zg_band_of_the_gurubashi_berserker": ('', 'finger'),
    "zg_thekals_grasp": ('fist weapon', 'main hand'),
    "zg_zulian_slicer": ('sword', 'one hand'),
    "zg_libram_of_the_tigers_oath": ('relic', 'relic'),
    "zg_prowlers_hide_jerkin": ('leather', 'chest'),
    "zg_shadowstalkers_legguards": ('leather', 'legs'),
    "zg_bloodsoaked_greaves": ('plate', 'feet'),
    "zg_overlords_onyx_band": ('', 'finger'),
    "zg_seal_of_the_gurubashi_berserker": ('', 'finger'),
    "zg_arlokks_grasp": ('fist weapon', 'off hand'),
    "zg_zulian_scepter_of_rites": ('mace', 'main hand'),
    "zg_will_of_arlokk": ('staff', 'two hand'),
    "zg_arlokks_hoodoo_stick": ('held in off hand', 'off hand'),
    "zg_gong_strikers_repeater": ('crossbow', 'ranged'),
    "zg_bloodtinged_kilt": ('cloth', 'legs'),
    "zg_blooddrenched_grips": ('leather', 'hands'),
    "zg_animists_leggings": ('leather', 'legs'),
    "zg_bloodsoaked_pauldrons": ('plate', 'shoulder'),
    "zg_hakkari_loa_cloak": ('cloak', 'back'),
    "zg_primalists_seal": ('', 'finger'),
    "zg_overlords_crimson_band": ('', 'finger'),
    "zg_zanzils_seal": ('', 'finger'),
    "zg_warblade_of_the_hakkari_off_hand": ('sword', 'one hand'),
    "zg_bloodlords_defender": ('sword', 'one hand'),
    "zg_halberd_of_smiting": ('polearm', 'two hand'),
    "zg_mandokirs_sting": ('bow', 'ranged'),
    "zg_the_hexxers_cover": ('cloth', 'head'),
    "zg_bloodtinged_gloves": ('cloth', 'hands'),
    "zg_blooddrenched_leggings": ('leather', 'legs'),
    "zg_animists_boots": ('leather', 'feet'),
    "zg_bloodstained_coif": ('mail', 'head'),
    "zg_bloodstained_legplates": ('mail', 'legs'),
    "zg_bloodsoaked_gauntlets": ('plate', 'hands'),
    "zg_overlords_embrace": ('cloak', 'back'),
    "zg_jindos_evil_eye": ('', 'neck'),
    "zg_jindos_hexxer": ('mace', 'main hand'),
    "zg_jindos_judgement": ('staff', 'two hand'),
    "zg_jindos_bag_of_whammies": ('held in off hand', 'off hand'),
    "zg_seafury_gauntlets": ('mail', 'hands'),
    "zg_peacekeeper_gauntlets": ('plate', 'hands'),
    "zg_bloodsoaked_legplates": ('plate', 'legs'),
    "zg_cloak_of_consumption": ('cloak', 'back'),
    "zg_the_eye_of_hakkar": ('', 'neck'),
    "zg_soul_corrupters_necklace": ('', 'neck'),
    "zg_fang_of_the_faceless": ('dagger', 'one hand'),
    "zg_ancient_hakkari_manslayer": ('axe', 'one hand'),
    "zg_bloodcaller": ('sword', 'main hand'),
    "zg_warblade_of_the_hakkari": ('sword', 'main hand'),
    "zg_zinrokh_destroyer_of_worlds": ('sword', 'two hand'),
    "zg_aegis_of_the_blood_god": ('shield', 'off hand'),
    "zg_gurubashi_dwarf_destroyer": ('gun', 'ranged'),
    "zg_touch_of_chaos": ('wand', 'ranged'),
    "zg_forors_eyepatch": ('leather', 'head'),
    "zg_riptide_pauldrons": ('mail', 'shoulder'),
    "zg_tidecallers_scale_hauberk": ('mail', 'chest'),
    "zg_legplates_of_the_deep": ('plate', 'legs'),
    "zg_nat_pagles_broken_reel": ('trinket', 'trinket'),
    "zg_vial_of_the_low_tide": ('trinket', 'trinket'),
    "zg_tigules_harpoon": ('polearm', 'two hand'),
    "zg_nat_pagles_fish_terminator": ('staff', 'two hand'),
    "zg_frostbitten_shell_bulwark": ('shield', 'off hand'),
    "zg_idol_of_the_sea_turtle": ('relic', 'relic'),
    "zg_hazzarahs_dreamweave_shroud": ('cloth', 'chest'),
    "zg_stormwitchs_epaulets": ('leather', 'shoulder'),
    "zg_iron_blood_breastplate": ('plate', 'chest'),
    "zg_renatakis_thousand_cuts": ('trinket', 'trinket'),
    "zg_wushoolays_poker": ('dagger', 'main hand'),
    "zg_grileks_carver": ('axe', 'two hand'),
    "zg_grileks_grinder": ('mace', 'one hand'),
    "zg_renatakis_soul_conduit": ('sword', 'main hand'),
    "zg_fiery_retributer": ('sword', 'one hand'),
    "zg_pitchfork_of_madness": ('polearm', 'two hand'),
    "zg_hoodoo_hunting_bow": ('bow', 'ranged'),
    "zg_thoughtblighter": ('wand', 'ranged'),
}

# The 91 stock entries as read live 2026-12-03 (GEAR-FACTS 2.2)
STOCK = {  # entry -> (quality, item level, stock maxcount, stock itemset, ((spell slot, spell id), ...))
    19852: (4, 68, 0, 0, ((1, 24585),)),
    19853: (4, 68, 1, 0, ((1, 9336),)),
    19854: (4, 68, 1, 0, ((1, 15821),)),
    19855: (4, 68, 0, 0, ()),
    19856: (4, 68, 0, 0, ((2, 14049),)),
    19857: (4, 68, 0, 0, ()),
    19859: (4, 68, 0, 0, ((2, 9335),)),
    19861: (4, 68, 0, 0, ()),
    19862: (4, 68, 0, 0, ((1, 23562),)),
    19863: (3, 71, 0, 465, ()),
    19864: (4, 68, 1, 0, ()),
    19865: (4, 68, 1, 461, ((1, 9335),)),
    19866: (4, 66, 0, 461, ((1, 14049),)),
    19867: (4, 66, 1, 0, ()),
    19869: (3, 71, 0, 0, ((1, 15806),)),
    19870: (3, 71, 0, 0, ()),
    19871: (3, 68, 0, 0, ()),
    19873: (3, 71, 0, 464, ()),
    19874: (4, 66, 0, 0, ((1, 25669),)),
    19875: (3, 71, 0, 0, ((2, 9335),)),
    19876: (4, 68, 0, 0, ()),
    19877: (3, 71, 0, 0, ()),
    19878: (3, 71, 0, 0, ()),
    19884: (4, 66, 0, 0, ((2, 21641),)),
    19885: (4, 66, 1, 0, ((1, 17371),)),
    19886: (3, 71, 0, 0, ()),
    19887: (3, 71, 0, 0, ()),
    19888: (3, 71, 0, 0, ()),
    19889: (3, 71, 0, 0, ()),
    19890: (4, 66, 1, 0, ()),
    19891: (4, 66, 1, 0, ((1, 9346), (2, 23727))),
    19892: (3, 71, 0, 0, ()),
    19893: (3, 71, 0, 462, ()),
    19894: (3, 71, 0, 0, ()),
    19895: (3, 71, 0, 0, ()),
    19896: (4, 65, 1, 463, ()),
    19897: (4, 65, 0, 0, ()),
    19898: (3, 68, 0, 466, ((2, 9331),)),
    19899: (3, 68, 0, 0, ()),
    19900: (3, 68, 0, 0, ((1, 15810),)),
    19901: (3, 68, 0, 0, ((1, 24251), (2, 9141), (3, 24591))),
    19903: (4, 65, 1, 0, ((2, 18379),)),
    19904: (4, 65, 0, 0, ((1, 15815),)),
    19905: (3, 68, 0, 462, ((2, 21618),)),
    19906: (3, 68, 0, 0, ()),
    19907: (3, 68, 0, 0, ()),
    19909: (4, 65, 1, 0, ()),
    19910: (4, 65, 1, 463, ((1, 18205),)),
    19912: (3, 68, 0, 464, ()),
    19913: (3, 68, 0, 0, ()),
    19915: (3, 68, 0, 0, ()),
    19918: (4, 65, 0, 0, ((1, 24257),)),
    19919: (3, 68, 0, 0, ()),
    19920: (3, 68, 0, 465, ((1, 21626),)),
    19922: (3, 68, 1, 0, ()),
    19923: (3, 68, 0, 0, ((2, 21625),)),
    19925: (3, 68, 0, 466, ()),
    19927: (4, 65, 0, 0, ()),
    19928: (3, 68, 0, 0, ()),
    19929: (3, 71, 0, 0, ()),
    19930: (3, 68, 0, 0, ((1, 24268),)),
    19944: (4, 65, 1, 0, ()),
    19945: (4, 65, 1, 0, ((2, 15810),)),
    19946: (3, 68, 0, 0, ((2, 18207),)),
    19947: (3, 68, 1, 0, ((1, 24610),)),
    19961: (3, 68, 0, 0, ((1, 24291),)),
    19962: (3, 68, 0, 0, ((1, 24292),)),
    19963: (3, 68, 0, 0, ((1, 14098),)),
    19964: (3, 68, 1, 0, ((2, 21627),)),
    19965: (3, 68, 1, 0, ((2, 21627),)),
    19967: (3, 68, 0, 0, ((1, 21363),)),
    19968: (3, 68, 1, 0, ()),
    19993: (3, 68, 0, 0, ()),
    20032: (4, 65, 1, 0, ()),
    20038: (4, 66, 0, 0, ()),
    20257: (4, 68, 0, 0, ((3, 21364),)),
    20260: (3, 68, 0, 0, ()),
    20262: (3, 68, 0, 0, ((2, 21363),)),
    20264: (4, 68, 0, 0, ((2, 21619),)),
    20265: (3, 68, 0, 0, ((1, 18379),)),
    20266: (3, 68, 0, 0, ((2, 21364),)),
    22711: (3, 68, 0, 0, ()),
    22712: (3, 68, 0, 0, ((1, 9335),)),
    22713: (3, 68, 1, 0, ((2, 21362),)),
    22714: (3, 68, 0, 0, ()),
    22715: (3, 68, 0, 0, ()),
    22716: (3, 68, 0, 0, ()),
    22718: (3, 68, 0, 0, ()),
    22720: (3, 68, 0, 0, ()),
    22721: (4, 65, 0, 0, ()),
    22722: (4, 65, 0, 0, ((1, 14049),)),
}

# The 21 new items' look donors (Z14 A, GEAR-FACTS 4.2 first picks): key -> stock entry.
DONORS = {
    "zg_spinners_silk_mantle": 16924,
    "zg_hazzarahs_dreamweave_shroud": 10806,
    "zg_stormwitchs_epaulets": 18810,
    "zg_prowlers_hide_jerkin": 15056,
    "zg_broodmothers_carapace": 21467,
    "zg_shadowstalkers_legguards": 20627,
    "zg_riptide_pauldrons": 23260,
    "zg_tidecallers_scale_hauberk": 12624,
    "zg_iron_blood_breastplate": 21814,
    "zg_chestguard_of_the_shed_skin": 22872,
    "zg_legplates_of_the_deep": 21495,
    "zg_seal_of_servitude": 21399,
    "zg_band_of_the_gurubashi_berserker": 21620,
    "zg_renatakis_thousand_cuts": 19954,
    "zg_vial_of_the_low_tide": 19958,
    "zg_frostbitten_shell_bulwark": 17066,
    "zg_gong_strikers_repeater": 22347,
    "zg_bloodseekers_fang": 29210,
    "zg_idol_of_the_sea_turtle": 50454,
    "zg_libram_of_the_tigers_oath": 50455,
    "zg_totem_of_the_serpents_coil": 22345,
}

# The ten sockets (Z3 B), on both tiers: key -> (colors, bonus); +4 Crit 2874, +4 Haste 3267, +4 Dodge 2871.
SOCKETS = {
    "zg_peacekeeper_boots": ((R,), 3267),
    "zg_runed_bloodstained_hauberk": ((R,), 2874),
    "zg_bloodstained_greaves": ((R,), 2874),
    "zg_peacekeeper_leggings": ((R,), 2874),
    "zg_bloodsoaked_greaves": ((B,), 2871),
    "zg_blooddrenched_grips": ((R,), 2874),
    "zg_blooddrenched_leggings": ((R,), 3267),
    "zg_seafury_gauntlets": ((R,), 2874),
    "zg_riptide_pauldrons": ((R,), 2874),
    "zg_stormwitchs_epaulets": ((R,), 3267),
}

# The twelve stock mini set items (Z4 B): key -> the stock set (461-466) the declaration clears on both tiers.
CLEARED_SETS = {
    "zg_warblade_of_the_hakkari": 461, "zg_warblade_of_the_hakkari_off_hand": 461,
    "zg_zanzils_seal": 462, "zg_zanzils_band": 462, "zg_thekals_grasp": 463, "zg_arlokks_grasp": 463,
    "zg_overlords_onyx_band": 464, "zg_overlords_crimson_band": 464, "zg_primalists_band": 465,
    "zg_primalists_seal": 465, "zg_band_of_jin": 466, "zg_seal_of_jin": 466,
}

# The ruled differences from the spec's stats cell (the built stats, in the spec's short names): Z5 C (the four
# primary-only weapons get a Solo secondary), Z9 A (Parry is dead on Agility). Z8 A changes the Bag's text, not its
# stats.
RULED_STATS = {
    "zg_ancient_hakkari_manslayer": "Str Vers", "zg_jekliks_crusher": "Str Vers", "zg_halberd_of_smiting": "Str Vers",
    "zg_zulian_slicer": "Agi CDH", "zg_broodmothers_carapace": "Agi Dodge Vers",
    "zg_pitchfork_of_madness": "Agi Dodge Vers",
}
PRIMARY_LED_KEYS = {"zg_ancient_hakkari_manslayer", "zg_jekliks_crusher", "zg_halberd_of_smiting", "zg_zulian_slicer"}

# The nine effect items (Z6 B, Z7 A, section 5.1 of the handoff): key -> (spell id, trigger, ppm, item cooldown ms).
EFFECTS = {
    "zg_ancient_hakkari_manslayer": (216400, SpellTrigger.CHANCE_ON_HIT, 2.0, -1),
    "zg_jekliks_crusher": (216401, SpellTrigger.CHANCE_ON_HIT, 3.0, -1),
    "zg_zulian_slicer": (216402, SpellTrigger.CHANCE_ON_HIT, 1.2, -1),
    "zg_halberd_of_smiting": (216403, SpellTrigger.ON_EQUIP, 0.0, -1),
    "zg_arlokks_grasp": (216404, SpellTrigger.CHANCE_ON_HIT, 3.5, -1),
    "zg_marlis_eye": (216405, SpellTrigger.USE, 0.0, 180000),
    "zg_nat_pagles_broken_reel": (216406, SpellTrigger.USE, 0.0, 75000),
    "zg_renatakis_thousand_cuts": (216407, SpellTrigger.ON_EQUIP, 0.0, -1),
    "zg_vial_of_the_low_tide": (216409, SpellTrigger.USE, 0.0, 120000),
}
EFFECT_STOCK_ENTRIES = {19852, 19918, 19901, 19874, 19910, 19930, 19947}  # the seven stock effects replaced (Z6 B)
TRINKETS = {"zg_marlis_eye", "zg_nat_pagles_broken_reel", "zg_renatakis_thousand_cuts", "zg_vial_of_the_low_tide"}
EFFECT_SLOT_FAMILY = {
    "zg_ancient_hakkari_manslayer": 13, "zg_jekliks_crusher": 17, "zg_zulian_slicer": 13, "zg_halberd_of_smiting": 17,
    "zg_arlokks_grasp": 22,
}  # the weapon effect items' InventoryType (the role cell's slot)

# The stock DB damage per second of each stock weapon (damage columns over delay), read live 2026-12-03.
STOCK_DPS = {
    19852: 49.8, 19853: 47.7, 19854: 64.6, 19859: 49.7, 19861: 51.3, 19864: 51.3, 19865: 49.7, 19866: 47.9,
    19867: 50.7, 19874: 62.6, 19884: 50.7, 19890: 50.7, 19896: 47.0, 19900: 51.3, 19901: 44.8, 19903: 50.5,
    19909: 50.5, 19910: 42.0, 19918: 56.5, 19927: 50.5, 19944: 61.4, 19946: 58.5, 19961: 44.8, 19962: 58.5,
    19963: 58.4, 19964: 51.3, 19965: 51.3, 19967: 71.7, 19968: 51.3, 19993: 43.9, 20038: 46.4, 22713: 51.3,
}
# The materialized damage per second of each weapon on its (Normal, Heroic) tier (the frozen cells, pinned to 0.1: a
# baseline or DPS fraction change shows up here and not only a wrong cell).
BUILT_DPS = {
    "zg_jekliks_crusher": (61.11, 73.04),
    "zg_bloodseekers_fang": (64.61, 77.22),
    "zg_fang_of_venoxis": (48.0, 57.37),
    "zg_zulian_stone_axe": (61.11, 73.04),
    "zg_marlis_touch": (45.71, 54.63),
    "zg_thekals_grasp": (47.97, 57.33),
    "zg_zulian_slicer": (47.95, 57.31),
    "zg_arlokks_grasp": (47.92, 57.28),
    "zg_zulian_scepter_of_rites": (48.0, 57.37),
    "zg_will_of_arlokk": (57.14, 68.29),
    "zg_gong_strikers_repeater": (57.14, 68.29),
    "zg_warblade_of_the_hakkari_off_hand": (47.92, 57.28),
    "zg_bloodlords_defender": (48.0, 57.37),
    "zg_halberd_of_smiting": (61.11, 73.04),
    "zg_mandokirs_sting": (57.14, 68.29),
    "zg_jindos_hexxer": (48.0, 57.37),
    "zg_jindos_judgement": (57.14, 68.29),
    "zg_fang_of_the_faceless": (47.95, 57.31),
    "zg_ancient_hakkari_manslayer": (47.95, 57.31),
    "zg_bloodcaller": (48.0, 57.37),
    "zg_warblade_of_the_hakkari": (47.97, 57.33),
    "zg_zinrokh_destroyer_of_worlds": (61.11, 73.04),
    "zg_gurubashi_dwarf_destroyer": (57.14, 68.29),
    "zg_touch_of_chaos": (45.71, 54.63),
    "zg_tigules_harpoon": (61.11, 73.04),
    "zg_nat_pagles_fish_terminator": (61.11, 73.04),
    "zg_wushoolays_poker": (48.0, 57.37),
    "zg_grileks_carver": (61.11, 73.04),
    "zg_grileks_grinder": (47.95, 57.31),
    "zg_renatakis_soul_conduit": (48.0, 57.37),
    "zg_fiery_retributer": (48.0, 57.37),
    "zg_pitchfork_of_madness": (60.89, 72.78),
    "zg_hoodoo_hunting_bow": (57.14, 68.29),
    "zg_thoughtblighter": (45.71, 54.63),
}

# item_template stat_type -> short name (the materialized rows).
STAT_NAMES = {"Str": "Strength", "Agi": "Agility", "Int": "Intellect", "Spi": "Spirit", "Crit": "Crit",
              "Haste": "Haste", "Mastery": "Mastery", "Vers": "Versatility", "CDH": "CDH", "Proc": "Proc",
              "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
DOC_STATS = {"Strength": "Str", "Agility": "Agi", "Intellect": "Int", "Spirit": "Spi", "Crit": "Crit", "Haste": "Haste",
             "Mastery": "Mastery", "Versatility": "Vers", "Cooldown Haste": "CDH", "Proc Chance": "Proc",
             "Dodge": "Dodge", "Parry": "Parry", "Block": "Block"}
PRIMARIES = {"Strength", "Agility", "Intellect", "Spirit"}
STAT_TYPES = {3: "Agi", 4: "Str", 5: "Int", 6: "Spi", 7: "Sta", 13: "Dodge", 14: "Parry", 15: "Block", 22: "Mastery",
              23: "Vers", 24: "CDH", 32: "Crit", 33: "Proc", 36: "Haste", 45: "SP"}
SOCKET_COST = {66: 8, 76: 6.5}  # item_gem_value_curve by item level

# The doc's (type, slot) to the (class, subclass, InventoryType) triples it allows (see `allowed_triples`).
ARMOR_SUBCLASS = {"cloth": 1, "leather": 2, "mail": 3, "plate": 4}
ARMOR_SLOT_INV = {"head": {1}, "shoulder": {3}, "chest": {5, 20}, "hands": {10}, "waist": {6}, "legs": {7}, "feet": {8}}
ONE_HAND_SUBCLASS = {"dagger": 15, "fist weapon": 13, "axe": 0, "mace": 4, "sword": 7}
TWO_HAND_SUBCLASS = {"axe": 1, "mace": 5, "sword": 8, "polearm": 6, "staff": 10}
RANGED_SUBCLASS = {"bow": 2, "gun": 3, "crossbow": 18, "thrown": 16, "wand": 19}
ONE_HAND_SLOT_INV = {"main hand": {21, 13}, "one hand": {13, 21, 22}, "off hand": {22, 13}}
JEWELRY = {"zg_jekliks_opaline_talisman", "zg_talisman_of_protection", "zg_jindos_evil_eye", "zg_the_eye_of_hakkar",
           "zg_soul_corrupters_necklace", "zg_primalists_band", "zg_seal_of_servitude", "zg_zanzils_band",
           "zg_band_of_jin", "zg_band_of_servitude", "zg_band_of_the_gurubashi_berserker", "zg_seal_of_jin",
           "zg_overlords_onyx_band", "zg_seal_of_the_gurubashi_berserker", "zg_primalists_seal",
           "zg_overlords_crimson_band", "zg_zanzils_seal", "zg_nat_pagles_broken_reel"}  # the Reel is built like one
RELICS = {"zg_totem_of_the_serpents_coil", "zg_libram_of_the_tigers_oath", "zg_idol_of_the_sea_turtle"}
# Item levels: 13 at 65, 8 at 66, 54 at 68, 16 at 71 (the GEAR-FACTS 2.2 read); 56 Rare and 35 Epic.
STOCK_LEVEL_COUNTS = {65: 13, 66: 8, 68: 54, 71: 16}


def allowed_triples(kind: str, slot: str) -> set[tuple[int, int, int]]:
    """The (class, subclass, InventoryType) triples the doc's (type, slot) pair allows."""
    if kind in ARMOR_SUBCLASS:
        return {(4, ARMOR_SUBCLASS[kind], inv) for inv in ARMOR_SLOT_INV[slot]}
    simple = {("cloak", "back"): {(4, 1, 16)}, ("", "neck"): {(4, 0, 2)}, ("", "finger"): {(4, 0, 11)},
              ("trinket", "trinket"): {(4, 0, 12)}, ("shield", "off hand"): {(4, 6, 14)},
              ("held in off hand", "off hand"): {(4, 0, 23)}, ("relic", "relic"): {(4, 7, 28), (4, 8, 28), (4, 9, 28)}}
    if (kind, slot) in simple:
        return simple[(kind, slot)]
    if slot == "two hand":
        return {(2, TWO_HAND_SUBCLASS[kind], 17)}
    if slot == "ranged":
        return {(2, RANGED_SUBCLASS[kind], inv) for inv in (15, 25, 26)}
    return {(2, ONE_HAND_SUBCLASS[kind], inv) for inv in ONE_HAND_SLOT_INV[slot]}


def stat_names(decl) -> set[str]:
    """The stats a declaration's shapes name, as the doc spells them (Stamina left out)."""
    names = set()
    for shape in (decl.primary, decl.secondary):
        if shape is None or shape == NULL_PRIMARY_SHAPE:
            continue
        for part in shape.replace(" (Solo)", "").replace(" (Any)", "").split("/"):
            names.add({"Proc": "Proc", "CDH": "CDH"}.get(part.strip(), part.strip()))
    return names


def _short(stats_cell: str) -> set[str]:
    """{short stat names} of a doc stats cell ("Agility; keeps its proc" -> {Agi})."""
    return {DOC_STATS[s.strip()] for s in stats_cell.split(";")[0].split(",")}


def _norm(kind: str, slot: str) -> tuple[str, str]:
    """A doc (type, slot) cell pair as this file's TYPES spells it."""
    kind, slot = kind.strip().lower().replace("-", " "), slot.strip().lower().replace("-", " ")
    if slot == "back":
        kind = "cloak"
    if kind in ("neck", "ring"):
        kind = ""
    return kind, slot


def _parse_item(cell: str) -> tuple[str, int | None]:
    cell = re.sub(r"\s*\(off-hand\)$", "", cell.strip("*"))
    match = re.match(r"(.*?)(?:\s+(\d{5}))?$", cell)
    return match.group(1), int(match.group(2)) if match.group(2) else None


def _table(path: Path, start_re: str, stop_re: str, width: int) -> list[list[str]]:
    """The rows (cell lists) of the markdown table that follows the line matching `start_re`."""
    lines = path.read_text(encoding="utf-8").splitlines()
    start = next(i for i, line in enumerate(lines) if re.match(start_re, line))
    rows = []
    for line in lines[start + 1:]:
        if re.match(stop_re, line):
            break
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < width or cells[0] in ("Type", "Boss", "Item") or set(cells[0]) <= {"-", " "}:
            continue
        rows.append(cells)
    return rows


@dataclass
class Built:
    """One item tier as generate.py builds it (`item_emit.build`)."""

    row: dict
    plan: dict
    breakdown: dict
    stats: dict  # stat type short name -> value, Stamina and zero lines left out

    @property
    def dps(self) -> float:
        delay = int(self.row["delay"])
        return (float(self.row["dmg_min1"]) + float(self.row["dmg_max1"])) / 2 / (delay / 1000) if delay else 0.0


def materialize(decls: dict):
    """({key: {tier name: Built}}, the FrozenRoleCells used, the `item_emit.build` emission, {key: ResolvedItem}): each
    item resolved the way `item_variants.expand` does it (the frozen role cells lock, the physical cells a caster
    weapon reads, the effect discount, sockets) with a synthetic entry for every minted tier and new item (the write
    run mints the real ones). A copy of an effect spell for the Normal tier is not built here (`ResolvedTier.spells`
    stays None: the declaration's 76 spell)."""
    from lib import item_emit, item_variants, weapon_spell_power  # noqa: PLC0415

    tables, catalog = item_variants.load_itemization_tables()
    live_rows = id_blocks.spell_tables.load_live_item_template_rows()
    cells = item_variants.FrozenRoleCells(
        item_variants.RoleCells(), item_variants.parse_cells_lock(item_variants.CELLS_LOCK_PATH.read_text()),
    )
    cells.physical = weapon_spell_power.PhysicalCells(dict(cells.frozen), cells.live)
    shape_index = item_variants._shape_index(catalog)
    columns = tuple(id_blocks.spell_tables.ITEM_TEMPLATE_COLUMNS)
    defaults = id_blocks.spell_tables.ITEM_TEMPLATE_DEFAULTS
    items, resolved = [], {}
    synthetic = 80_000_000
    for key, decl in decls.items():
        errors, warnings = [], []
        result = item_variants._resolve_item(decl, live_rows, tables, catalog, shape_index, columns, errors, warnings,
                                             cells)
        if result is None or errors:
            raise AssertionError(f"{key}: does not resolve: {errors}")
        if warnings:
            raise AssertionError(f"{key}: warnings: {warnings}")
        item, plans = result
        variant_base = None
        for plan in plans:
            spec = plan["spec"]
            if plan["first"] and decl.base is not None:
                entry = decl.base
            else:
                entry, synthetic = synthetic, synthetic + 1
            item.tiers.append(item_variants.ResolvedTier(
                key=key, tier=spec.name, label=spec.label, entry=entry, stock=plan["first"] and decl.base is not None,
                ilvl=plan["ilvl"], quality=plan["quality"], required_level=plan["required"],
                heroic_flag=spec.heroic_flag, variant_base=variant_base, itemization=plan["itemization"],
                columns=plan["columns"], baselines=plan["baselines"], number=plan["number"], sockets=plan["sockets"],
                max_durability=plan["max_durability"], budget_source=plan["budget_source"],
                spell_power_mult=plan["spell_power_mult"]))
            if variant_base is None:
                variant_base = entry
        items.append(item)
        resolved[key] = item
    emission = item_emit.build(item_variants.ItemExpansion(items=items, tables=tables, catalog=catalog),
                               columns=columns, defaults=defaults)
    if emission.errors:
        raise AssertionError(f"item_emit.build: {emission.errors}")
    out = {}
    for rows in emission.tiers:
        stats = {STAT_TYPES[a["stat_type"]]: a["rounded"] for a in rows.breakdown["allocations"] if a["rounded"]}
        plan = {"ilvl": rows.tier.ilvl, "quality": rows.tier.quality, "required": rows.tier.required_level,
                "itemization": rows.tier.itemization}
        out.setdefault(rows.tier.key, {})[rows.tier.tier] = Built(rows.row, plan, rows.breakdown, stats)
    return out, cells, emission, resolved


def _lock_entries() -> set[int]:
    """Entries item_ids.lock holds for this file's keys (empty before the write run)."""
    lock = TOOL_ROOT / "source" / "items" / "item_ids.lock"
    return {int(entry) for entry, key, *_ in (line.split() for line in lock.read_text().splitlines() if line.strip())
            if key in LIST}


class ZulGurubItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("zg_")}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission, cls.resolved = materialize(cls.decls)
        # every item declaration of source/items (all files), for the one-owner and donor checks (WB REVIEW M3: a
        # variable `like=` or `base=` would slip past a grep of the source text)
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if not e["id"].startswith("zg_")]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 112)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), set(STOCK))
        self.assertEqual(len(bases), 91)
        self.assertEqual(len(self.decls) - len(bases), 21)  # 21 new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertEqual(decl.ladder.name, "raid_t1", key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))
        # the list is in declaration order boss by boss (GEAR-FACTS 4.1 order)
        order = [LIST[k][0] for k in self.decls]
        self.assertEqual([b for i, b in enumerate(order) if i == 0 or order[i - 1] != b],
                         [JEKLIK, VENOXIS, MARLI, THEKAL, ARLOKK, MANDOKIR, JINDO, HAKKAR, GAHZRANKA, EDGE])

    def test_nobody_else_owns_these_entries(self):
        """The registry holds every source file's declarations: no other declaration owns any of the 91 stock entries
        and no other declaration is on this ladder."""
        self.assertGreater(len(self.others), 1000)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK}, "an entry another declaration owns")
        # the Molten Core gear (keys `mc_`) shares RAID_T1 by ruling G15 (HANDOFF 11): nobody else may be on it
        self.assertEqual([d.key for d in self.others if d.ladder.name == "raid_t1" and not d.key.startswith("mc_")], [])
        self.assertEqual(len({id(d.ladder) for d in self.decls.values()}), 1)  # one ladder object for all 112

    def test_the_ladder(self):
        """Normal (step 0, label "Normal") then Heroic (step 1, 76 Epic, flag 0x8, no label), the effect reference
        Heroic; sockets stay on both tiers (Z3 B)."""
        ladder = next(iter({id(d.ladder): d.ladder for d in self.decls.values()}.values()))
        self.assertEqual([t.name for t in ladder.tiers], ["normal", "heroic"])
        normal, heroic = ladder.tiers
        self.assertEqual((normal.step, normal.label, normal.sockets, normal.heroic_flag), (0, "Normal", True, False))
        self.assertEqual((heroic.step, heroic.ilvl, int(heroic.quality), heroic.required_level, heroic.heroic_flag,
                          heroic.label, heroic.sockets), (1, HEROIC_ILVL, 4, REQUIRED_LEVEL, True, "Heroic", True))
        self.assertEqual(ladder.effect_reference, "heroic")
        for key in self.decls:
            self.assertEqual(set(self.built[key]), {"normal", "heroic"}, key)
            self.assertEqual(int(self.built[key]["normal"].row["Flags"]) & HEROIC_TOOLTIP_FLAG, 0, key)
            self.assertEqual(int(self.built[key]["heroic"].row["Flags"]) & HEROIC_TOOLTIP_FLAG, HEROIC_TOOLTIP_FLAG,
                             key)
        # 112 Normal labels, none on the Heroic tier (its flag prints the client's own line)
        self.assertEqual(sorted(set(self.emission.labels.values())), ["Normal"])
        self.assertEqual(len(self.emission.labels), 112)
        entries = {self.built[k]["normal"].row["entry"] for k in self.decls}
        self.assertEqual(set(self.emission.labels), {int(e) for e in entries})

    # --- the doc ----------------------------------------------------------------------------------------------------

    def test_the_doc_stats(self):
        for key, (_, _, stats) in LIST.items():
            wanted = {STAT_NAMES[s] for s in RULED_STATS.get(key, stats).split()}
            decl = self.decls[key]
            self.assertEqual(stat_names(decl), wanted, key)
            # a primary shape names exactly one primary; a secondary shape only secondaries
            self.assertEqual(len(stat_names(decl) & PRIMARIES), 0 if decl.primary is None else 1, key)
            self.assertFalse(
                set(decl.secondary.replace(" (Solo)", "").replace(" (Any)", "").split("/")) & PRIMARIES, key)
        # the ruled differences are exactly the six named (Z5 C x4, Z9 A x2)
        differing = {k for k, (_, _, stats) in LIST.items() if k in RULED_STATS and RULED_STATS[k] != stats}
        self.assertEqual(differing, set(RULED_STATS))

    def test_the_doc_coverage_counts(self):
        """The spec's own stat counts of the Loot checks ("Crit is on 33 of 112, Haste on 42, Mastery 32, Versatility
        25, Proc Chance 18, Cooldown Haste 16") against this file's spec column; then the built counts after the rulings
        (handoff section 11 item 12: Versatility +5, Cooldown Haste +1, Parry -2)."""
        spec, built = {}, {}
        for key, (_, _, stats) in LIST.items():
            for stat in stats.split():
                spec[stat] = spec.get(stat, 0) + 1
            for stat in RULED_STATS.get(key, stats).split():
                built[stat] = built.get(stat, 0) + 1
        self.assertEqual({s: spec[s] for s in ("Crit", "Haste", "Mastery", "Vers", "Proc", "CDH")},
                         {"Crit": 33, "Haste": 42, "Mastery": 32, "Vers": 25, "Proc": 18, "CDH": 16})
        self.assertEqual(built["Vers"] - spec["Vers"], 5)
        self.assertEqual(built["CDH"] - spec["CDH"], 1)
        self.assertEqual(built["Parry"] - spec["Parry"], -2)

    def test_the_doc_tables_when_present(self):
        """The spec's approved list and the tracker's copy, parsed: names, boss, call, type, slot and stats equal this
        file's tables, apart from the ruled differences. The docs/ checkout is a nested private repo and may be absent
        (CI): a skip."""
        main = DOCS_DIR / "dungeons" / "zul-gurub-rework.md"
        copy = DOCS_DIR / "dungeons" / "raid-loot-t1.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/zul-gurub-rework.md is not checked out here")
        by_name = {(NAMES[key], LIST[key][1]): key for key in LIST}
        # spec: Type | Slot | Stats | Item | Boss | Call
        parsed = {}
        for cells in _table(main, r"^\| Type \| Slot \| Stats \| Item \| Boss \| Call", r"^\*\*Hard mode", 6):
            kind, slot, stats, item, who, call = cells[:6]
            parsed[_parse_item(item)] = (who, call, _norm(kind, slot), _short(stats))
        self.assertEqual(set(parsed), set(by_name))
        # tracker: Boss | Item | Call | Type | Slot | Stats
        copied = {}
        for cells in _table(copy, r"^### Zul'Gurub", r"^## Coverage", 6):
            who, item, call, kind, slot, stats = cells[:6]
            copied[_parse_item(item)] = (who, call, _norm(kind, slot), _short(stats))
        self.assertEqual(parsed, copied)  # the two docs agree on every row
        for ident, (who, call, type_slot, stats) in parsed.items():
            key = by_name[ident]
            self.assertEqual(who, LIST[key][0], key)
            self.assertEqual(call, "Alter" if LIST[key][1] else "Add", key)
            self.assertEqual(type_slot, TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    # --- type, slot, names ----------------------------------------------------------------------------------------

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type; no
        declaration passes a class, subclass, slot or display column."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            declared = dict(decl.columns)
            self.assertFalse({"class", "subclass", "InventoryType", "displayid"} & set(declared), key)
            got = (int(row["class"]), int(row["subclass"]), int(row["InventoryType"]))
            self.assertIn(got, allowed_triples(*TYPES[key]), key)
            built = self.built[key]["normal"].row
            self.assertEqual((int(built["class"]), int(built["subclass"]), int(built["InventoryType"])), got, key)

    def test_stock_names(self):
        """A stock entry's live name is the doc's; a new item's name is free in the live item_template and in every
        source file (the write run mints them: those entries are then live under their own names)."""
        minted = _lock_entries()
        names = {row["name"] for entry, row in self.rows.items() if entry not in minted}
        declared = [d.name for d in self.others if d.name]
        for key, decl in self.decls.items():
            if decl.base is not None:
                self.assertEqual(self.rows[decl.base]["name"], NAMES[key], key)
            else:
                self.assertEqual(decl.name, NAMES[key], key)
                self.assertNotIn(NAMES[key], names, key)
                self.assertNotIn(NAMES[key], declared, key)
        self.assertEqual(len({d.name for d in self.decls.values() if d.name}), 21)

    # --- levels ---------------------------------------------------------------------------------------------------

    def test_stock_levels(self):
        """A stock entry's live level and quality (pinned): 83 are re-leveled to 66 (the eight at 66 already pass it
        too), 56 Rare rows become Epic; after the write run the live rows already read 66 Epic. Required level 60,
        Bind on Pickup and `AllowableClass` -1 (or the all-classes mask) on all 91; nobody passes a required level."""
        levels, rare, epic = {}, 0, 0
        for entry, (quality, ilvl, *_rest) in STOCK.items():
            levels[ilvl] = levels.get(ilvl, 0) + 1
            rare, epic = rare + (quality == 3), epic + (quality == 4)
        self.assertEqual(levels, STOCK_LEVEL_COUNTS)
        self.assertEqual((rare, epic), (56, 35))
        self.assertEqual(sum(1 for _quality, il, *_rest in STOCK.values() if il != ILVL), 83)
        for key, decl in self.decls.items():
            self.assertEqual((decl.ilvl, int(decl.quality)), (ILVL, int(Quality.EPIC)), key)  # every item passes both
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            quality, ilvl = STOCK[decl.base][:2]
            self.assertEqual((int(row["Quality"]), int(row["ItemLevel"])),
                             (4, ILVL) if self.written else (quality, ilvl), key)
            self.assertEqual((int(row["RequiredLevel"]), int(row["bonding"])), (60, 1), key)
            self.assertIn(int(row["AllowableClass"]), (-1, 1535), key)
            self.assertIsNone(decl.required_level, key)
            self.assertEqual(decl.overrides, (), key)

    def test_new_items(self):
        """The 21 new items: a look donor, Bind on Pickup, Epic, item level 66, required level 60 (the default would be
        61, above the level 60 cap), no effect except the two new trinkets'."""
        for key, decl in self.decls.items():
            if decl.base is not None:
                continue
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)
            self.assertEqual(decl.like, DONORS[key], key)
            self.assertEqual((decl.ilvl, int(decl.quality), decl.required_level),
                             (ILVL, int(Quality.EPIC), REQUIRED_LEVEL), key)
            self.assertFalse(decl.keep_spells, key)
            self.assertEqual(decl.spells is not None, key in EFFECTS, key)

    def test_resolved_level_quality_binding(self):
        """Every materialized row: Epic, required level 60, Bind on Pickup; item level 66 on the Normal tier and 76 on
        the Heroic one (Z1 B)."""
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                ilvl = ILVL if tier == "normal" else HEROIC_ILVL
                row = built.row
                self.assertEqual((int(row["ItemLevel"]), int(row["Quality"]), int(row["RequiredLevel"]),
                                  int(row["bonding"])), (ilvl, 4, REQUIRED_LEVEL, 1), f"{key} {tier}")

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
        by_name = {shape["name"]: sid for sid, shape in catalog.items()}
        # the Solo secondaries by id: Crit 25, Haste 26, Mastery 27, Versatility 28, Dodge (Solo) 54, Parry (Solo) 55,
        # CDH 72, Proc 73; the Agility tank pair Overlord's Embrace's Dodge/Versatility 87
        self.assertEqual([by_name[n] for n in ("Crit (Solo)", "Haste (Solo)", "Mastery (Solo)", "Versatility (Solo)",
                                               "Dodge (Solo)", "Parry (Solo)", "CDH (Solo)", "Proc (Solo)")],
                         [25, 26, 27, 28, 54, 55, 72, 73])
        self.assertEqual(by_name["Dodge/Versatility"], 87)

    def test_solo_secondaries_are_declared(self):
        """An omitted `secondary=` silently picks Crit (Solo): every item declares one, and a Solo secondary is the
        whole secondary of the single-secondary items only."""
        for key, decl in self.decls.items():
            self.assertIsNotNone(decl.secondary, key)
            single = len(RULED_STATS.get(key, LIST[key][2]).split()) - (0 if decl.primary is None else 1) == 1
            self.assertEqual(decl.secondary.endswith("(Solo)"), single, key)

    def test_jewelry(self):
        """Necks and rings carry secondaries only (Systems.md), as the Reel does; no socket, no primary, no Agility."""
        for key in JEWELRY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
            self.assertIsNone(decl.sockets, key)
            for tier, built in self.built[key].items():
                self.assertFalse(set(built.stats) & {"Agi", "Str", "Int", "Spi"}, f"{key} {tier}")
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, JEWELRY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
            if TYPES[key][1] in ("finger", "neck"):
                self.assertIn(key, JEWELRY, key)
        self.assertEqual(len([k for k in JEWELRY if TYPES[k][1] in ("finger", "neck")]), 17)

    def test_tank_pieces(self):
        """Parry goes on a Strength primary only; Dodge and Block on Strength or Agility (Z9 A: the two Agility pieces
        the spec gives Parry get Dodge, Versatility)."""
        parry = {k for k, d in self.decls.items() if "Parry" in d.secondary}
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block", decl.secondary):
                self.assertIn(decl.primary, ("Strength (Solo)", "Agility (Solo)"), key)
                if "Parry" in decl.secondary:
                    self.assertEqual(decl.primary, "Strength (Solo)", key)
        self.assertTrue(parry)
        for key in ("zg_broodmothers_carapace", "zg_pitchfork_of_madness"):
            self.assertEqual((self.decls[key].primary, self.decls[key].secondary),
                             ("Agility (Solo)", "Dodge/Versatility"), key)
        # the Agility tank pieces: Overlord's Embrace (stock), the Carapace, the Pitchfork, Shadowstalker's Legguards
        agility_tank = {k for k, d in self.decls.items()
                        if d.primary == "Agility (Solo)" and re.search(r"Dodge", d.secondary)}
        self.assertEqual(agility_tank, {"zg_broodmothers_carapace", "zg_pitchfork_of_madness", "zg_overlords_embrace",
                                        "zg_shadowstalkers_legguards"})

    def test_the_z5_primary_led_weapons(self):
        """Z5 C: Manslayer, Crusher and Halberd are Strength, Versatility; the Slicer Agility, Cooldown Haste; all four
        primary-led (share 8000), so the primary reads at least twice the secondary. Nobody else declares a share
        except the 17 jewelry pieces (0)."""
        from lib.item_variants import SOLO_PRIMARY_SHARE  # noqa: PLC0415

        self.assertEqual(SOLO_PRIMARY_SHARE, 8000)
        for key in PRIMARY_LED_KEYS:
            decl = self.decls[key]
            self.assertEqual(decl.primary_share, SOLO_PRIMARY_SHARE, key)
            want = ("Agility (Solo)", "CDH (Solo)") if key == "zg_zulian_slicer" else ("Strength (Solo)",
                                                                                   "Versatility (Solo)")
            self.assertEqual((decl.primary, decl.secondary), want, key)
            for tier, built in self.built[key].items():
                primary, secondary = ("Agi", "CDH") if key == "zg_zulian_slicer" else ("Str", "Vers")
                self.assertEqual(set(built.stats), {primary, secondary}, f"{key} {tier}")
                self.assertGreaterEqual(built.stats[primary], 2 * built.stats[secondary], f"{key} {tier}")
        shares = {k: d.primary_share for k, d in self.decls.items() if d.primary_share is not None}
        self.assertEqual({k for k, v in shares.items() if v == SOLO_PRIMARY_SHARE}, PRIMARY_LED_KEYS)
        self.assertEqual({k for k, v in shares.items() if v == 0}, JEWELRY)

    # --- the new items' look --------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay,
        bonding): the right type and slot, never another declaration's donor or stock entry nor a crafted set look
        donor (`lib/crafting_sets_data.py`); the visuals are unverified offline."""
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertIn((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])),
                          allowed_triples(*TYPES[key]), key)
            built = self.built[key]["normal"].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
            self.assertEqual(int(built["bonding"]), 1, key)  # a Bind on Equip donor still binds on pickup
        self.assertEqual(len(set(DONORS.values())), 21)
        # Sunken Temple gear G27 A: the Vestments of the Atal'ai Prophet (10806) keep their stock look as an alter
        # (`sunk_vestments_of_the_atalai_prophet`, base=10806) while Hazza'rah's Dreamweave Shroud wears it too: the one
        # look twin (a second one follows), exempted by key and entry so any other owner of the donor still fails
        twins = {("sunk_vestments_of_the_atalai_prophet", 10806)}
        # Molten Core gear: the Drillborer Disk (17066) and Wild Growth Spaulders (18810) are stock Molten Core pieces
        # the gear alters in place (`base=`), and two Zul'Gurub items already wear their look: two more look twins
        twins |= {("mc_drillborer_disk", 17066), ("mc_wild_growth_spaulders", 18810)}
        taken = {entry for d in self.others for entry in (d.like, d.base)
                 if entry is not None and (d.key, entry) not in twins}
        self.assertFalse(set(DONORS.values()) & taken, "a donor another declaration looks like or owns")
        self.assertFalse(set(DONORS.values()) & set(STOCK))
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        """Z3 B: exactly the ten picks, one per boss, never jewelry, a weapon or a trinket, on both tiers, each with
        its color, a stock +4 bonus and the tier's socket cost."""
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            for tier, built in self.built[key].items():
                colors = tuple(int(built.row[f"socketColor_{n}"]) for n in (1, 2, 3))
                want = (int(SOCKETS[key][0][0]), 0, 0) if key in SOCKETS else (0, 0, 0)
                self.assertEqual(colors, want, f"{key} {tier}")
                self.assertEqual(int(built.row["socketBonus"]), SOCKETS[key][1] if key in SOCKETS else 0,
                                 f"{key} {tier}")
                self.assertEqual(built.breakdown["socket_count"], 1 if key in SOCKETS else 0, f"{key} {tier}")
                cost = SOCKET_COST[int(built.row["ItemLevel"])] if key in SOCKETS else 0
                self.assertAlmostEqual(built.breakdown["socket_budget_cost"], cost, places=4, msg=f"{key} {tier}")
        self.assertEqual(len({LIST[k][0] for k in SOCKETS}), 10)
        self.assertFalse(set(SOCKETS) & (JEWELRY | RELICS | TRINKETS))
        for key in SOCKETS:
            self.assertEqual(TYPES[key][0] in ARMOR_SUBCLASS, True, key)  # an armor piece, never a weapon
        self.assertEqual(SOCKETS["zg_bloodsoaked_greaves"], ((B,), 2871))  # the plate tank piece is blue, Dodge

    def test_column_edits(self):
        """The only columns a declaration sets: `itemset` 0 on the twelve mini set items (Z4 B), `ammo_type` 0 on the
        bows, the gun and the crossbow, and on a new item Bind on Pickup. A stock entry has no random property, suffix,
        limit category, resistance, script or start quest to clear."""
        ranged = {k for k, t in TYPES.items() if t[0] in ("bow", "gun", "crossbow")}
        self.assertEqual(len(ranged), 4)
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            expected = {}
            if decl.base is None:
                expected["bonding"] = 1
            if key in CLEARED_SETS:
                expected["itemset"] = 0
            if key in ranged:
                expected["ammo_type"] = 0
            self.assertEqual(columns, expected, key)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            for column in ("RandomProperty", "RandomSuffix", "startquest"):
                self.assertEqual(int(row[column]), 0, f"{key} {column}")
            self.assertEqual(row["ScriptName"] or "", "", key)
            for column in ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res"):
                self.assertEqual(int(row[column]), 0, f"{key} {column}")

    def test_the_mini_sets_are_cleared(self):
        """Z4 B: `itemset` 0 on both tiers of the twelve stock set items (the six stock sets 461-466, two members
        each), no set discount, nothing else changes `itemset`."""
        self.assertEqual(len(CLEARED_SETS), 12)
        by_set = {}
        for key, stock_set in CLEARED_SETS.items():
            by_set.setdefault(stock_set, []).append(key)
        self.assertEqual({s: len(v) for s, v in by_set.items()}, {461: 2, 462: 2, 463: 2, 464: 2, 465: 2, 466: 2})
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            stock_set = STOCK[decl.base][3]
            self.assertEqual(key in CLEARED_SETS, stock_set != 0, key)  # exactly the stock set members
            if key in CLEARED_SETS:
                self.assertEqual(stock_set, CLEARED_SETS[key], key)
                if not self.written:
                    self.assertEqual(int(self.rows[decl.base]["itemset"]), stock_set, key)
        for key in self.decls:
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["itemset"]), 0, f"{key} {tier}")
                self.assertFalse(built.breakdown["is_set_piece"], f"{key} {tier}")
                self.assertEqual(built.breakdown["set_discount"], 1.0, f"{key} {tier}")

    def test_stock_maxcount(self):
        """The 21 stock `maxcount` 1 items keep it on both tiers (a minted tier copies the base row); nobody passes it,
        and no new item is unique."""
        unique = {k for k, d in self.decls.items() if d.base is not None and STOCK[d.base][2] == 1}
        self.assertEqual(len(unique), 21)
        self.assertEqual({d.base for k, d in self.decls.items() if k in unique},
                         {19853, 19854, 19864, 19865, 19867, 19885, 19890, 19891, 19896, 19903, 19909, 19910, 19922,
                          19944, 19945, 19947, 19964, 19965, 19968, 20032, 22713})
        for key, decl in self.decls.items():
            self.assertNotIn("maxcount", dict(decl.columns), key)
            for tier, built in self.built[key].items():
                self.assertEqual(int(built.row["maxcount"]), 1 if key in unique else 0, f"{key} {tier}")

    # --- effects --------------------------------------------------------------------------------------------------

    def test_the_effects(self):
        """Nine effect items declare `spells=` naming a spell of zul_gurub_effects.py with `scale="budget"` (Z6 B, Z7
        A): the right id, trigger, rate and item cooldown; nobody keeps a stock spell; the nine rows carry exactly that
        one spell on slot 1."""
        spell_by_id = {int(e["id"]): e for e in self.reg.spells}
        self.assertEqual({k for k, d in self.decls.items() if d.spells is not None}, set(EFFECTS))
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set())
        for key, (spell_id, trigger, ppm, cooldown) in EFFECTS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            spell = decl.spells[0]
            self.assertEqual((spell.spell_id, int(spell.trigger), spell.ppm, spell.cooldown),
                             (spell_id, int(trigger), ppm, cooldown), key)
            self.assertEqual(spell.scale, "budget", key)
            self.assertEqual(spell.charges, 0, key)
            self.assertIn(spell_id, spell_by_id, key)  # declared in zul_gurub_effects.py
            self.assertTrue(216400 <= spell_id <= 216419, key)  # the list effects' slice of `zul_gurub_items`
            self.assertEqual(spell.spell.id, spell_id, key)
            for tier, built in self.built[key].items():
                row = built.row
                self.assertEqual((int(row["spellid_1"]), int(row["spelltrigger_1"]), float(row["spellppmRate_1"]),
                                  int(row["spellcooldown_1"])), (spell_id, int(trigger), ppm, cooldown),
                                 f"{key} {tier}")
                self.assertFalse(any(int(row[f"spellid_{n}"]) for n in range(2, 6)), f"{key} {tier}")
        self.assertEqual(len({s[0] for s in EFFECTS.values()}), 9)

    def test_no_stock_spell_survives(self):
        """Every stock spell slot is absorbed into the budget (the `absorbed_spell_slots` mask: stat Equips and MP5,
        Attack Power and Spell Power spells) or, on the seven stock effect items, replaced by the declared spell: the
        stock slots minus the absorbed ones are empty on every emitted row (the minted Heroic tiers clear them, the
        stock row keeps the columns until the server clears them at boot)."""
        stock_spell_ids = {sid for slots in (s[4] for s in STOCK.values()) for _, sid in slots}
        replaced = {19852: 24585, 19918: 24257, 19901: 24251, 19874: 25669, 19910: 18205, 19930: 24268, 19947: 24610}
        self.assertEqual({d.base for k, d in self.decls.items() if k in EFFECTS and d.base}, EFFECT_STOCK_ENTRIES)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            slots = STOCK[decl.base][4]
            for tier, built in self.built[key].items():
                emitted = {int(built.row[f"spellid_{n}"]) for n in range(1, 6) if int(built.row[f"spellid_{n}"])}
                if key in EFFECTS:
                    self.assertFalse(emitted & stock_spell_ids, f"{key} {tier}: a stock spell survived")
                    self.assertEqual(int(built.plan["itemization"]["absorbed_spell_slots"]), 0, f"{key} {tier}")
                    self.assertIn(replaced[decl.base], {sid for _, sid in slots}, key)
                elif tier == "heroic":
                    self.assertEqual(emitted, set(), f"{key} {tier}")  # a minted copy clears the absorbed slots
                    self.assertEqual(int(built.plan["itemization"]["absorbed_spell_slots"]),
                                     sum(1 << (n - 1) for n, _ in slots), f"{key} {tier}")
                else:
                    mask = int(built.plan["itemization"]["absorbed_spell_slots"])
                    survives = {sid for n, sid in slots if not mask >> (n - 1) & 1}
                    self.assertEqual(survives, set(), f"{key} {tier}")
                    self.assertEqual(mask, sum(1 << (n - 1) for n, _ in slots), f"{key} {tier}")
        # the Bag of Whammies (Z8 A) and the two junk slots of the Slicer are gone
        self.assertEqual(STOCK[19891][4], ((1, 9346), (2, 23727)))
        bag = self.built["zg_jindos_bag_of_whammies"]
        self.assertEqual({int(bag["heroic"].row[f"spellid_{n}"]) for n in range(1, 6)}, {0})
        self.assertEqual(int(bag["normal"].plan["itemization"]["absorbed_spell_slots"]), 0b11)
        self.assertEqual(STOCK[19901][4], ((1, 24251), (2, 9141), (3, 24591)))
        for tier, built in self.built["zg_zulian_slicer"].items():
            self.assertEqual([int(built.row[f"spellid_{n}"]) for n in range(1, 6)], [216402, 0, 0, 0, 0], tier)

    def test_the_effect_discount_and_limit_categories(self):
        """Each effect item pays 0.7 of its budget on both tiers (EFFECT_BUDGET_MULT: the role cell times 0.7 on a
        weapon, 0.7 on a trinket), and exactly those nine want a shared unique-equipped limit category (the write run
        mints 1133-1141): nobody passes `unique_equip`, the 21 stock maxcount items keep theirs apart."""
        from lib import item_limits  # noqa: PLC0415
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        frozen = self.cells.frozen
        for key in EFFECTS:
            for tier, built in self.built[key].items():
                mult = float(built.plan["itemization"]["budget_mult"])
                if key in TRINKETS:
                    self.assertEqual(mult, 0.7, f"{key} {tier}")
                else:
                    inv = EFFECT_SLOT_FAMILY[key]
                    cell = frozen[("physical", inv, 4, 1)][0]
                    self.assertEqual(mult, round(cell * 0.7, 4), f"{key} {tier}")
        self.assertEqual({k for k, item in self.resolved.items() if item_limits.wants_limit(item)}, set(EFFECTS))
        for key, decl in self.decls.items():
            self.assertIsNone(decl.unique_equip, key)
            self.assertNotIn("ItemLimitCategory", dict(decl.columns), key)
        lock = TOOL_ROOT / "source" / "items" / "item_limit_ids.lock"
        if lock.is_file() and not self.written:
            self.assertNotRegex(lock.read_text(encoding="utf-8"), r"\bzg_")

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells_are_frozen(self):
        """Every weapon cell these items need already sits in item_role_cells.lock (Quality 4, 60-100): no cell is
        appended to the lock, and no caster weapon falls back to a neighboring physical cell."""
        from lib import item_variants  # noqa: PLC0415

        frozen = item_variants.parse_cells_lock(item_variants.CELLS_LOCK_PATH.read_text())
        for role, inv in (("physical", 13), ("physical", 15), ("physical", 17), ("physical", 21), ("physical", 22),
                          ("physical", 25), ("physical", 26), ("caster", 13), ("caster", 14), ("caster", 17),
                          ("caster", 21), ("caster", 23), ("caster", 26), ("tank", 13), ("tank", 14), ("tank", 17)):
            self.assertIsNotNone(frozen.get((role, inv, 4, 1)), (role, inv))
        # a relic has no role cell at any quality (the lock says `none`): the three relics take the plain default budget
        for role in ("physical", "caster", "tank"):
            self.assertIn((role, 28, 4, 1), frozen)
            self.assertIsNone(frozen[(role, 28, 4, 1)], role)
        for key in RELICS:
            for tier, built in self.built[key].items():
                self.assertEqual(float(built.plan["itemization"]["budget_mult"]), 1.0, f"{key} {tier}")
        self.assertEqual(self.cells.appended, {})
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_the_weapon_budgets(self):
        """A caster weapon in slots 13, 17, 21 and 22 takes the physical budget and carries its Spell Power from its
        DPS (off budget, WS0b); no other item carries a Spell Power line; no weapon declares its own multiplier or
        DPS; armor and jewelry carry no weapon fields."""
        weapons = {k for k, t in TYPES.items() if allowed_triples(*t) and next(iter(allowed_triples(*t)))[0] == 2}
        self.assertEqual(len(weapons), 34)  # the spec's 34 weapons
        caster_spell_power = set()
        for key in self.decls:
            decl = self.decls[key]
            for tier, built in self.built[key].items():
                has_sp = built.breakdown["weapon_spell_power"] > 0
                if has_sp:
                    caster_spell_power.add(key)
                if key not in weapons:
                    self.assertEqual(float(built.row["dmg_min1"]) + float(built.row["dmg_max1"]), 0.0, key)
                    self.assertFalse(has_sp, key)
                self.assertNotIn("SP", built.stats, f"{key} {tier}")  # the off-budget line, never a shape stat
        for key in weapons:
            decl = self.decls[key]
            self.assertEqual((decl.budget_mult, decl.extra_dps, decl.free_dps, decl.weapon_role),
                             (None, None, False, None), key)
            row = self.built[key]["normal"].row
            caster = decl.primary in ("Intellect (Solo)", "Spirit (Solo)") and int(row["InventoryType"]) in (13, 17,
                                                                                                         21, 22)
            self.assertEqual(key in caster_spell_power, caster, key)
        self.assertTrue(caster_spell_power)

    def test_weapon_dps_against_stock(self):
        """The materialized DPS of each stock weapon on both tiers against the stock DB damage columns: the weapons read
        small (the frozen cells are the ruled system, WB G14 A), none is zero, the speed is the stock's, the Heroic tier
        reads more than the Normal one."""
        weapons = {k for k, t in TYPES.items() if next(iter(allowed_triples(*t)))[0] == 2}
        for key in weapons:
            decl = self.decls[key]
            normal, heroic = self.built[key]["normal"], self.built[key]["heroic"]
            for built in (normal, heroic):
                dps = built.dps
                self.assertAlmostEqual(dps, built.breakdown["final_dps"], delta=0.3, msg=key)
                self.assertGreater(dps, 0, key)
            self.assertGreater(heroic.dps, normal.dps, key)
            if decl.base is not None:
                self.assertEqual(int(normal.row["delay"]), int(self.rows[decl.base]["delay"]), key)
                self.assertEqual(int(heroic.row["delay"]), int(self.rows[decl.base]["delay"]), key)
                if not self.written:
                    stock = (float(self.rows[decl.base]["dmg_min1"]) + float(self.rows[decl.base]["dmg_max1"])) / 2 / (
                        int(self.rows[decl.base]["delay"]) / 1000)
                    self.assertAlmostEqual(stock, STOCK_DPS[decl.base], delta=0.1, msg=key)
            if key in BUILT_DPS:
                self.assertAlmostEqual(normal.dps, BUILT_DPS[key][0], delta=0.1, msg=key)
                self.assertAlmostEqual(heroic.dps, BUILT_DPS[key][1], delta=0.1, msg=key)
        if BUILT_DPS:
            self.assertEqual(set(BUILT_DPS), weapons)

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_the_row(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point on both
        tiers (Blackrock gear review S3: the declaration named the stat, the thin budget dropped it). Every item carries
        Stamina."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            wanted = set()
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    wanted |= {STAT_TYPES[s] for s in by_name[name]["stats"]}
            wanted.discard("SP")
            for tier, built in self.built[key].items():
                got = set(built.stats)
                self.assertFalse(sorted(wanted - got), f"{key} {tier}: a shape stat rounds to 0 ({built.stats})")
                self.assertEqual(got, wanted, f"{key} {tier}")
                stamina = [int(built.row[f"stat_value{n}"]) for n in range(1, 11)
                           if int(built.row[f"stat_type{n}"]) == 7]
                self.assertTrue(stamina and stamina[0] > 0, f"{key} {tier}: no Stamina line")

    def test_no_dead_stats(self):
        """Hit, Defense, MP5, Attack Power and Spell Power are not stats of any materialized armor piece or jewelry
        (a caster weapon's off-budget Spell Power line aside)."""
        dead = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
        for key, tiers in self.built.items():
            for tier, built in tiers.items():
                types = {int(built.row[f"stat_type{n}"]) for n in range(1, 11) if int(built.row[f"stat_value{n}"])}
                if built.breakdown["weapon_spell_power"] > 0:
                    types.discard(45)
                self.assertFalse(types & dead, f"{key} {tier}: {sorted(types & dead)}")

    def test_the_heroic_tier_reads_more(self):
        """Heroic over Normal is about +10% primary and +35% secondary (Z1 B): every Heroic stat line reads at least as
        much as its Normal one."""
        for key, tiers in self.built.items():
            for stat, value in tiers["normal"].stats.items():
                self.assertGreaterEqual(tiers["heroic"].stats[stat], value, f"{key} {stat}")


if __name__ == "__main__":
    unittest.main()
