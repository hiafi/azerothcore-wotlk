"""
The Molten Core list C items (the gear stage of the Molten Core build, after the Zul'Gurub and Sunken Temple
precedents): the 22 approved list items of Majordomo Executus (the Cache of the Firelord, 10) and Ragnaros (12)
(docs/dungeons/molten-core-rework.md ## Loot "Approved list", rulings 8, 14, 27 and 102 to 113; copied in
docs/dungeons/raid-loot-t1.md "### Molten Core"). All 22 are stock items (alters); there is no add. List A (Lucifron,
Magmadar, Gehennas, Garr) and list B (Shazzrah, Baron Geddon, Sulfuron Harbinger, Golemagg) are the other two files.
Out of scope here: every loot table, the brand chest and the ember grants (the raid build), boss code, the five Ragnaros
hard mode trinkets and the ten Hydraxian pieces (molten_core_hard_mode.py), the effect spells (molten_core_effects.py),
the four T1 tokens (molten_core_tokens.py), the Hydraxian Ember, its prices and Duke Hydraxis's stock
(molten_core_vendor.py, source/npcs/molten_core/hydraxis_vendor.py, rev_molten_core_gear_hydraxis.sql).

Bosses (counts): Majordomo Executus 10, Ragnaros 12; 22 stock entries altered, none new. Majordomo has no loot of
his own today: the Cache of the Firelord gives two of the ten. Gear rulings applied (user 2026-12-22, "take all your
recommendations"; Q15 to Q19 "All as recommended"; HANDOFF section 11 of the plan folder molten-core-gear):
  G1   Epic on both tiers: every declaration passes `ilvl=66` and `quality=EPIC` (the stock rows are Epic at 70 to 78);
       Heroic is the minted 76 Epic copy with the stock 0x8 flag (`RAID_T1`, G15, G16)
  G7   damage payouts flat per item level on base potency, heals on spell power potency (the effect spells' business)
  G8   (no row of this file carries a set: neither 17082 nor 18203 is here)
  G10  Normal floors: a Normal tier more than 10% under its stock weapon DPS is lifted with `tier_extra_dps`, never
       above the item's own Heroic DPS (see "Weapons")
  G17  sockets on both tiers where a boss has an add; Majordomo and Ragnaros have none, so none here
  G19  no stock effect spell stays on a rebuilt item: each kept effect is a new `scale="budget"` spell in the stock look
  G20  flat chance plus an internal cooldown, never procs per minute
  G23  every effect item shares one unique-equipped limit category across its tiers (written by the write run)

Every item carries Stamina, so only the primary and the secondaries are listed. Hit, Defense, MP5, Attack Power and
Spell Power as stats are gone, and so are the stock resistance lines of the seven rows that carried one (`*_res=0`,
the Gnomeregan way: 11 lines). A stock entry is the ladder's Normal tier (`base=`): it keeps its id, name, icon, look,
slot and `maxcount`; stats, armor, damage, level, quality and spell slots are rewritten. No stock row of the list
carries a random property or suffix, a start quest or a script name; none has a socket or a set. Every shape is an
`item_shape.name`; Band of Accuria (Crit, Versatility, Proc Chance: shape 114) and Band of Sulfuras (Versatility,
Mastery, Cooldown Haste: shape 115) come from rev_molten_core_gear_shapes.sql (G9 A). Stats are never passed, only
shapes. Required level: every row is 60 in stock, so nobody passes one.

**Effects** (five items; each `spells=` names an item spell of molten_core_effects.py, declared at the Heroic tier 76
Epic; they pay the 0.7 effect discount on both tiers and share one unique-equipped limit category across the two tiers).
The text is the designer's:
  Cauterizing Band 19140         "proc: a heal also mends the target over 6 sec" (the Cauterize HoT, spell power
                                 potency)
  Essence of the Pure Flame 18815 "keeps its fire when struck" (Fire damage to the attacker on base potency)
  Perdition's Blade 18816        "keeps its Firebolt proc" (Fire, base potency, its own range row)
  Spinal Reaper 17104            "keeps its on-kill effect" (20 rage or mana as stock, 20 runic power: Q16 B;
                                 the restore is a plain energize the copy builder does not scale: no `scale=`)
  Bonereaver's Edge 17076        "keeps its armor proc" (Armor Penetration rating stack to 3)
The stock Equip stat spells (21599 Sash of Whispered Secrets, 9331 Core Hound Tooth, 21365 Finkle's Lava Dredger and
Malistar's Defender, 15810 Crown of Destruction, 9329 Band of Accuria) fold into the budget (`absorbed_spell_slots`);
the stock effect spells (23266, 23267, 21185 with 15806, 21153) are replaced and never edited.

**Unique-equipped rows** (the stock Flags 0x80000 stays on both tiers, the Sunken Temple Dire Nail way): Core Hound
Tooth 18805, Band of Accuria 17063 and Band of Sulfuras 19138 carry no effect, so they take no limit category (the
flag keeps each entry unique; the Normal and the Heroic entry are two items). Essence of the Pure Flame 18815 has the
flag and an effect: its limit category comes with the write run and is the one that spans the tiers. Perdition's Blade
keeps its stock maxcount 1 on both tiers. A designer question in the report.

**Weapons** (the role cells are frozen, `item_role_cells.lock`: every (role, slot, quality, bucket) the list needs is
already there, so no cell is appended). Core Hound Tooth is a physical one-hand dagger, Finkle's Lava Dredger an
Intellect two-hand mace (the caster cell is the physical one with its Spell Power carried off budget, WS0b),
Perdition's Blade a physical dagger, Spinal Reaper and Bonereaver's Edge physical two-handers. Stock DPS (live
2026-12-22): Core Hound Tooth 51.25, Finkle's Lava Dredger 51.85, Perdition's Blade 58.33, Spinal Reaper 74.71,
Bonereaver's Edge 75.88. The lib test pins the built DPS per tier and the G10 lifts (Normal / Heroic, stock in
brackets): Core Hound Tooth 47.95 / 57.31 (51.25, within 10%, no lift), Finkle's Lava Dredger 57.14 / 68.29 (51.85,
above stock), Perdition's Blade 52.80 / 57.31 (58.33, lifted 0.10), Spinal Reaper 72.85 / 73.04 (74.71, lifted 0.275),
Bonereaver's Edge 72.85 / 73.04 (75.88, lifted 0.275); the report compares them with the stock rows.

**Sockets**: none (Majordomo and Ragnaros have no adds; HANDOFF 14.7). **Look donors**: none (no new item).
"""

from lib.dsl.items import Quality, equip_spell, item

from .ladders import RAID_T1
from .molten_core_effects import (
    bonereavers_edge_224634,
    cauterizing_band_224626,
    essence_of_the_pure_flame_224628,
    perditions_blade_224630,
    spinal_reaper_224632,
)

EPIC = Quality.EPIC  # G1: the Normal tier is Epic as well, every stock row is re-leveled to 66
ILVL = 66  # T1 raid Normal; stock levels run 70 to 78

# G10: the Normal tier of a weapon more than 10% under its stock DPS takes `tier_extra_dps`, a fraction of the Normal
# baseline paid from the stat budget, capped just under the item's own Heroic DPS. Stock 58.33 / 74.71 / 75.88 against a
# built 47.95 / 61.11 / 61.11 (live 2026-12-22); the Heroic tiers read 57.31 / 73.04 / 73.04 and cap each lift.
# Spinal Reaper and Bonereaver's Edge lift to the cap (72.85 against 73.04). Perdition's Blade lifts only to the first
# DPS inside the 10% band (52.80, 90.5% of stock): its 0.7 dagger cell leaves Agility 5 and Cooldown Haste 5 on
# Normal, so
# the lift to the cap (57.12) would pay both stats down to 0; at 0.10 they read 2 and 3.
PERDITION_NORMAL_DPS = 0.10
REAPER_NORMAL_DPS = 0.275
EDGE_NORMAL_DPS = 0.275

# ---------------------------------------------------------------------------------------------------------------------
# Majordomo Executus (10 items: the Cache of the Firelord)

# Cloth Hands: Spirit, Haste, Proc Chance.
item("mc_gloves_of_the_hypnotic_flame", base=18808, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Spirit (Solo)", secondary="Haste/Proc")
# Cloth Waist: Spirit, Crit, Cooldown Haste. Its stock Equip (21599) folds into the budget.
item("mc_sash_of_whispered_secrets", base=18809, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Spirit (Solo)", secondary="Crit/CDH")
# Leather Shoulder: Agility, Dodge, Mastery. No item_itemization row today: the stock stats are the baseline. Its fire
# resistance goes.
item("mc_fireguard_shoulders", base=19139, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, fire_res=0,
     primary="Agility (Solo)", secondary="Dodge/Mastery")
# Leather Shoulder: Intellect, Versatility, Cooldown Haste.
item("mc_wild_growth_spaulders", base=18810, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Intellect (Solo)", secondary="CDH/Versatility")
# Mail Wrist: Agility, Haste, Proc Chance. Its Hit and Intellect go.
item("mc_wristguards_of_true_flight", base=18812, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Agility (Solo)", secondary="Haste/Proc")
# Plate Feet: Strength, Parry, Versatility (shape 83, the rule-free pair: Parry needs no Strength rule on Versatility).
# Its Defense and its fire and shadow resistance go.
item("mc_core_forged_greaves", base=18806, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, fire_res=0, shadow_res=0,
     primary="Strength (Solo)", secondary="Parry/Versatility (Any)")
# Cloak: Intellect, Versatility, Mastery. Its fire resistance goes.
item("mc_fireproof_cloak", base=18811, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, fire_res=0,
     primary="Intellect (Solo)", secondary="Mastery/Versatility")
# Ring: Mastery (one secondary). Equip proc: a heal also mends the target over 6 sec (FX 14, rebuilt on potency, spell
# power kind). No stock effect today; its Intellect, spell power and Stamina are rewritten.
item("mc_cauterizing_band", base=19140, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Mastery (Solo)", primary_share=0,
     spells=(equip_spell(cauterizing_band_224626, scale="budget"),))
# Dagger One-hand: Agility, Crit, Proc Chance. Its stock Equip (9331) folds into the budget; the stock unique-equipped
# flag stays. The creatures that wear it keep its look (the stat change is invisible to them).
item("mc_core_hound_tooth", base=18805, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Agility (Solo)", secondary="Crit/Proc")
# Mace Two-hand: Intellect, Mastery, Cooldown Haste. Its stock Equip (21365) folds into the budget and its fire
# resistance goes; an Intellect weapon, so it carries its Spell Power off budget (WS0b).
item("mc_finkles_lava_dredger", base=18803, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, fire_res=0,
     primary="Intellect (Solo)", secondary="Mastery/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# Ragnaros (12 items)

# Mail Head: Agility, Crit, Proc Chance. Its stock Equip (15810) folds into the budget and its fire resistance goes.
item("mc_crown_of_destruction", base=18817, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, fire_res=0,
     primary="Agility (Solo)", secondary="Crit/Proc")
# Plate Waist: Strength, Crit, Cooldown Haste. Its Hit goes.
item("mc_onslaught_girdle", base=19137, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Strength (Solo)", secondary="Crit/CDH")
# Cloak: Agility, Versatility, Proc Chance. Its fire and nature resistance go.
item("mc_cloak_of_the_shrouded_mists", base=17102, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, fire_res=0, nature_res=0,
     primary="Agility (Solo)", secondary="Versatility/Proc")
# Cloak: Strength, Dodge, Versatility. Its fire, shadow and arcane resistance go.
item("mc_dragons_blood_cape", base=17107, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, fire_res=0, shadow_res=0,
     arcane_res=0, primary="Strength (Solo)", secondary="Dodge/Versatility")
# Neck: Mastery, Proc Chance. Secondaries only; its Intellect and spell power go.
item("mc_choker_of_the_fire_lord", base=18814, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Mastery/Proc", primary_share=0)
# Ring: Crit, Versatility, Proc Chance (shape 114, G9 A). Its stock Equip (9329) folds into the budget; the stock
# unique-equipped flag stays.
item("mc_band_of_accuria", base=17063, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Crit/Versatility/Proc", primary_share=0)
# Ring: Versatility, Mastery, Cooldown Haste (shape 115, G9 A). Its Intellect and Spirit go; the stock unique-equipped
# flag stays.
item("mc_band_of_sulfuras", base=19138, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Versatility/Mastery/CDH", primary_share=0)
# Trinket: Dodge, Mastery (shape 89, the rule-free pair, no primary). Equip proc: Fire damage to the attacker when
# struck
# (FX 15, rebuilt on base potency; the stock Fiery Aura 23266 is replaced).
item("mc_essence_of_the_pure_flame", base=18815, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Dodge/Mastery (Any)", primary_share=0,
     spells=(equip_spell(essence_of_the_pure_flame_224628, scale="budget"),))
# Dagger One-hand: Agility, Cooldown Haste. Equip proc: Firebolt (FX 16, rebuilt on base potency with its own range
# row; the stock 23267 is replaced). Keeps its stock maxcount 1.
item("mc_perditions_blade", base=18816, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Agility (Solo)", secondary="CDH (Solo)", tier_extra_dps={"normal": PERDITION_NORMAL_DPS},
     spells=(equip_spell(perditions_blade_224630, scale="budget"),))
# Axe Two-hand: Strength, Proc Chance. Equip proc on a killing blow: 20 rage or mana as stock, plus 20 runic power
# (FX 17,
# Q16 B; the stock 21185 and 15806 are replaced). The restore is a plain energize, so no `scale=`.
item("mc_spinal_reaper", base=17104, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Strength (Solo)", secondary="Proc (Solo)", tier_extra_dps={"normal": REAPER_NORMAL_DPS},
     spells=(equip_spell(spinal_reaper_224632),))
# Sword Two-hand: Strength, Crit. Equip proc: an Armor Penetration rating stack to 3 (FX 18; the stock 21153 is
# replaced).
item("mc_bonereavers_edge", base=17076, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Strength (Solo)", secondary="Crit (Solo)", tier_extra_dps={"normal": EDGE_NORMAL_DPS},
     spells=(equip_spell(bonereavers_edge_224634, scale="budget"),))
# Shield Off-hand: Intellect, Versatility, Cooldown Haste. Its stock Equip (21365) folds into the budget.
item("mc_malistars_defender", base=17106, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Intellect (Solo)", secondary="CDH/Versatility")
