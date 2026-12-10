"""
The Zul'Gurub list items (the gear stage of the Zul'Gurub build, after the world bosses, Uldaman, Gnomeregan and
Zul'Farrak precedents): the 112 approved list items of the ten bosses (docs/dungeons/zul-gurub-rework.md ## Loot
"Approved list", rulings 144 to 164; copied in docs/dungeons/raid-loot-t1.md "### Zul'Gurub"). Designer rulings of
the gear stage (user 2026-12-03, Z1 to Z17, final; .agents/plans/zul-gurub-gear/zul-gurub-gear.HANDOFF.md section 0).
Out of scope here: every loot table (the build's L-1 and L-2 wire `zul_gurub_loot.py`), boss code, the 16 hard mode
items (`zul_gurub_hard_mode.py`), the 15 tokens (`zul_gurub_tokens.py`), the effect spells (`zul_gurub_effects.py`),
the 17 tier sets and their pieces, vendors, the Zandalar neck and ring pieces, the Idol 22637 and the Heart 19802,
the mounts 19902 and 19872, the Primal Hakkari tokens 19716-19724, the Edge charms 19951-19959 and the Zandalar class
pieces 19822-19849.

Bosses (counts): Jeklik 11, Venoxis 10, Mar'li 10, Thekal 11, Arlokk 10, Mandokir 12, Jin'do 12, Hakkar 14,
Gahz'ranka 10, Edge of Madness 12 (112 in all: 91 stock entries altered, 21 new items). The lists are the spec's, so ten
of the stock items move to one priest each (22711, 22712, 22713, 22714, 22715, 22716, 22718, 22720, 22721, 22722, the
shared reference 30546 that all five priests roll today): the loot is the build's work.

Rulings applied (Z1 to Z17):
  Z1 B  Epic at item level 66 on the Normal tier (like the world bosses), Epic 76 Heroic (the ladder's second tier),
        Epic 81 hard mode: every declaration passes `ilvl=66` and `quality=EPIC` (56 of the 91 stock rows are Rare
        today; 83 re-level from 65, 68 or 71; the eight already at 66 pass it anyway); a new item also passes
        `required_level=60` (the default, item level minus 5, is 61, above the cap)
  Z2 B  `RAID_T1` (ladders.py): Normal "Normal" step 0, Heroic the stock 0x8 flag step 1; `effect_reference="heroic"`
  Z3 B  sockets on both tiers: the ten picks below
  Z4 B  `itemset` 0 on the twelve stock mini set items (sets 461 to 466) on both tiers (`NO_SET`, the Blackrock Depths
        way); no ItemSet.dbc edit; the tier sets build re-adds the four ring sets 462, 464, 465 and 466
  Z5 C  the four primary-only weapons: Strength weapons Versatility (Solo) (Ancient Hakkari Manslayer 19852, Jeklik's
        Crusher 19918, Halberd of Smiting 19874), the Agility sword Cooldown Haste (Solo) (Zulian Slicer 19901); all
        primary-led (`SOLO_PRIMARY_SHARE`, 8000, the level 60 curve's share for a primary-only Epic)
  Z6 B  the seven kept stock effects are rebuilt as `scale="budget"` potency spells (zul_gurub_effects.py): the five
        chance-on-hit weapons and the two Uses; the Normal tier carries a copy scaled by budget(66 Epic) over
        budget(76 Epic), since the ladder's effect reference is Heroic
  Z7 A  Nat Pagle's Broken Reel's Use is a Haste rating buff, 15 sec, 75 sec cooldown
  Z8 A  Jin'do's Bag of Whammies is a plain Intellect, Proc Chance held off-hand, no effect (its stock 9346 and
        23727 fold into the budget)
  Z9 A  Broodmother's Carapace and Pitchfork of Madness are Agility, Dodge, Versatility (the spec's Parry is dead on
        Agility; the shape is Overlord's Embrace's)
  Z14 A the look donors are GEAR-FACTS 4.2's first picks

Every item carries Stamina, so only the primary and the secondaries are listed. Hit, Defense, MP5, Attack Power and
Spell Power as stats and the vs-creature-type attack power lines are gone. No stock row of the list carries a
resistance, a random property or suffix, a limit category, a script name or a start quest. Buy and sell prices,
durability and disenchant stay as copied (IV9). A stock entry is the ladder's Normal tier (`base=`): it keeps its id,
name, icon, look, slot and `maxcount`; stats, armor, damage, level, quality, sockets and spell slots are rewritten.
Every shape is an `item_shape.name` read from the live table (none is added). Stats are never passed, only shapes.

Jewelry (five necks, twelve rings) carries secondaries only (`primary=None`, `primary_share=0`); Nat Pagle's Broken Reel
(a trinket whose spec line names no primary) is built like jewelry. Every Solo secondary is declared (an omitted
`secondary=` picks Crit (Solo)); Cooldown Haste (Solo) is spelled `CDH (Solo)`.

**Effects** (nine items; each `spells=` names a spell of zul_gurub_effects.py, declared at 76 Epic with
`scale="budget"`; they pay the 0.7 effect discount on both tiers and share one unique-equipped limit category across
their two tiers): Ancient Hakkari Manslayer (hit 216400, 2 ppm), Jeklik's Crusher (hit 216401, 3 ppm), Zulian Slicer
(hit 216402, 1.2 ppm), Halberd of Smiting (Equip 216403), Arlokk's Grasp (hit 216404, 3.5 ppm), Mar'li's Eye (Use
216405, 3 min), Nat Pagle's Broken Reel (Use 216406, 75 sec), Renataki's Thousand Cuts (Equip 216407, new) and Vial of
the Low Tide (Use 216409, 2 min, new). No stock spell stays on a list item (no `keep_spells`); every other stock spell
slot folds into the budget (`absorbed_spell_slots`).

**Weapons read small.** Weapon stats are DPS led and the role cells are frozen (`item_role_cells.lock`: every
(role, slot, quality, bucket 60-100) the list needs is already there for Quality 4), so no cell is appended. A caster
weapon in slots 13, 17, 21 and 22 takes the physical cell and carries its Spell Power from its DPS (weapon scaling
WS0b, off budget); the nine effect items pay 0.7 of their cell.

**Sockets** (Z3 B): one standalone armor piece per boss, never jewelry, a weapon or a trinket; a socket takes 8 budget
points at item levels 66 and 76. The socket bonus is a stock +4 rating (2874 Crit, 3267 Haste, 2871 Dodge):

    Jeklik        Peacekeeper Boots 20265            red   +4 Haste
    Venoxis       Runed Bloodstained Hauberk 19904   red   +4 Crit
    Mar'li        Bloodstained Greaves 19919         red   +4 Crit
    Thekal        Peacekeeper Leggings 20266         red   +4 Crit
    Arlokk        Bloodsoaked Greaves 19913          blue  +4 Dodge (plate tank)
    Mandokir      Blooddrenched Grips 19869          red   +4 Crit
    Jin'do        Blooddrenched Leggings 19889       red   +4 Haste
    Hakkar        Seafury Gauntlets 20257            red   +4 Crit
    Gahz'ranka    Riptide Pauldrons (new)            red   +4 Crit
    Edge          Stormwitch's Epaulets (new)        red   +4 Haste

**Cleared sets** (Z4 B): 19865 and 19866 (461 Twin Blades), 19893 and 19905 (462 Zanzil's Concentration), 19896 and
19910 (463 Primal Blessing), 19912 and 19873 (464 Overlord's Resolution), 19920 and 19863 (465 Prayer of the Primal)
and 19925 and 19898 (466 Major Mojo Infusion).

**Ranged weapons** (the bows 19993 and 20038, the gun 19853 and the new crossbow) declare `ammo_type=NO_AMMO` (0) as
the earlier lists do: source/world/ranged_weapons.py skips every entry an item declaration owns, so each declaration
states it for every minted tier.

**The 21 new items** copy a stock look (`like=`, look only: class, subclass, display, material, sheath, inventory type,
delay, bonding) and are Bind on Pickup. No donor is another declaration's `like=` or `base=` nor a look donor of
`lib/crafting_sets_data.py` (the test checks by registry); the visuals are unverified offline. The three relics have
no free vanilla look (the idol and the libram take the WotLK 50454 and 50455, whose display is only an icon).
"""

from lib.dsl.items import Quality, Socket, equip_spell, hit_spell, item, use_spell
from lib.item_variants import SOLO_PRIMARY_SHARE

from .ladders import RAID_T1
from .zul_gurub_effects import (
    arlokks_shadow_bolt_216404,
    brain_boost_216405,
    broken_reel_216406,
    decapitate_216403,
    hakkari_drain_life_216400,
    jekliks_crushing_blow_216401,
    low_tide_216409,
    renatakis_thousand_cuts_216407,
    zulian_slice_216402,
)

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
EPIC = Quality.EPIC  # Z1 B: the Normal tier is Epic as well, every stock Rare row is lifted
ILVL = 66  # T1 raid Normal; stock levels run 65 to 71
REQUIRED_LEVEL = 60  # a new item would default to ilvl - 5 = 61, above the level 60 cap
NO_AMMO = 0  # a bow, gun or crossbow needs no ammo (hunter rework Q3); ranged_weapons.py skips owned entries
NO_SET = {"itemset": 0}  # Z4 B: the stock mini sets 461 to 466 are dissolved on every tier (the BRD way)

# The four primary-only weapons (Z5 C) are primary-led: the share the level 60 curve (LS2, `SOLO_PRIMARY_SHARE`, 8000)
# gives a primary-only Epic, with the Solo secondary Z5 names. Every other item takes the default 6000 (or 0 on
# jewelry).
PRIMARY_LED = SOLO_PRIMARY_SHARE

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Jeklik (11 items)

# Cloth Head: Spirit, Versatility, Mastery.
item("zg_zulian_headdress", base=22720, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Mastery/Versatility")
# Leather Shoulder: Spirit, Haste, Mastery.
item("zg_animists_spaulders", base=19928, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Haste/Mastery")
# Mail Feet: Intellect, Crit, Cooldown Haste. Its stock MP5 spell folds into the budget.
item("zg_seafury_boots", base=20262, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit/CDH")
# Plate Feet: Intellect, Haste, Versatility. One red socket, +4 Haste (Z3 B). Its stock MP5 spell folds into the
# budget.
item("zg_peacekeeper_boots", base=20265, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Haste/Versatility", sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Cloak Back: Intellect, Haste, Proc Chance.
item("zg_cloak_of_the_hakkari_worshippers", base=22711, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Intellect (Solo)", secondary="Haste/Proc")
# Neck: Versatility, Cooldown Haste. Its stock MP5 spell folds into the budget.
item("zg_jekliks_opaline_talisman", base=19923, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="CDH/Versatility", primary_share=0)
# Ring: Haste, Mastery. Its stock MP5 spell folds into the budget; stock set 465 cleared (Z4 B).
item("zg_primalists_band", base=19920, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None, secondary="Haste/Mastery",
     primary_share=0, **NO_SET)
# Ring: Cooldown Haste, Proc Chance. New: the look of 21399 (Ring of the Gathering Storm).
item("zg_seal_of_servitude", name="Seal of Servitude", like=21399, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary=None, secondary="Proc/CDH", primary_share=0)
# Mace Two-hand: Strength, Versatility (Z5 C). Z6 B: Chance on hit Crushing Blow rebuilt on potency (216401, 3 ppm,
# stock 24257).
item("zg_jekliks_crusher", base=19918, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Versatility (Solo)", primary_share=PRIMARY_LED,
     spells=(hit_spell(jekliks_crushing_blow_216401, ppm=3, scale="budget"),))
# Shield Off-hand: Intellect, Haste, Mastery.
item("zg_zulian_defender", base=19915, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Haste/Mastery")
# Thrown Ranged: Agility, Haste. New: the look of 29210 (Assassin's Throwing Axe).
item("zg_bloodseekers_fang", name="Bloodseeker's Fang", like=29210, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)", secondary="Haste (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Venoxis (10 items)

# Cloth Waist: Intellect, Crit, Mastery.
item("zg_belt_of_untapped_power", base=22716, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit/Mastery")
# Leather Feet: Agility, Haste, Versatility.
item("zg_blooddrenched_footpads", base=19906, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Haste/Versatility")
# Mail Chest: Agility, Crit, Mastery. One red socket, +4 Crit (Z3 B). Its stock Attack Power spell folds into the
# budget.
item("zg_runed_bloodstained_hauberk", base=19904, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Mastery", sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Mail Hands: Agility, Haste, Proc Chance.
item("zg_gloves_of_the_tormented", base=22715, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Haste/Proc")
# Plate Chest: Intellect, Haste, Mastery. New: the look of 22872 (Legionnaire's Plate Hauberk).
item("zg_chestguard_of_the_shed_skin", name="Chestguard of the Shed Skin", like=22872, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="Haste/Mastery")
# Cloak Back: Agility, Haste, Mastery.
item("zg_zulian_tigerhide_cloak", base=19907, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Haste/Mastery")
# Ring: Crit, Proc Chance. Its stock MP5 spell folds into the budget; stock set 462 cleared (Z4 B).
item("zg_zanzils_band", base=19905, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None, secondary="Crit/Proc",
     primary_share=0, **NO_SET)
# Dagger Main-hand: Intellect, Proc Chance. Its stock MP5 spell folds into the budget; keeps its stock maxcount 1.
item("zg_fang_of_venoxis", base=19903, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Proc (Solo)")
# Axe Two-hand: Agility, Haste. Its stock Attack Power spell folds into the budget.
item("zg_zulian_stone_axe", base=19900, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Haste (Solo)")
# Relic: Intellect, Haste. New: the look of 22345 (Totem of Rebirth).
item("zg_totem_of_the_serpents_coil", name="Totem of the Serpent's Coil", like=22345, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="Haste (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Mar'li (10 items)

# Cloth Shoulder: Intellect, Crit, Proc Chance. New: the look of 16924 (Pauldrons of Transcendence).
item("zg_spinners_silk_mantle", name="Spinner's Silk Mantle", like=16924, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="Crit/Proc")
# Cloth Chest: Spirit, Haste, Cooldown Haste. Keeps its stock maxcount 1.
item("zg_flowing_ritual_robes", base=20032, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Haste/CDH")
# Leather Chest: Agility, Dodge, Versatility (Z9 A: Parry is dead on Agility). New: the look of 21467 (Thick Silithid
# Chestguard).
item("zg_broodmothers_carapace", name="Broodmother's Carapace", like=21467, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Dodge/Versatility")
# Mail Feet: Agility, Crit, Versatility. One red socket, +4 Crit (Z3 B).
item("zg_bloodstained_greaves", base=19919, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Versatility", sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Plate Hands: Strength, Haste, Mastery.
item("zg_sacrificial_gauntlets", base=22714, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Haste/Mastery")
# Neck: Versatility, Mastery.
item("zg_talisman_of_protection", base=19871, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Mastery/Versatility", primary_share=0)
# Ring: Haste, Versatility. Stock set 466 cleared (Z4 B).
item("zg_band_of_jin", base=19925, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None, secondary="Haste/Versatility",
     primary_share=0, **NO_SET)
# Ring: Crit, Cooldown Haste.
item("zg_band_of_servitude", base=22721, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None, secondary="Crit/CDH",
     primary_share=0)
# Trinket: Intellect, Cooldown Haste. Z6 B: the Use rebuilt on potency (216405, 3 min, stock 24268).
item("zg_marlis_eye", base=19930, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="CDH (Solo)", spells=(use_spell(brain_boost_216405, cooldown=180000, scale="budget"),))
# Wand Ranged: Spirit, Haste.
item("zg_marlis_touch", base=19927, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Haste (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Thekal (11 items)

# Cloth Legs: Spirit, Crit, Versatility.
item("zg_ritualistic_legguards", base=19899, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Crit/Versatility")
# Cloth Feet: Intellect, Haste, Versatility.
item("zg_betrayers_boots", base=19897, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Haste/Versatility")
# Leather Head: Agility, Crit, Proc Chance.
item("zg_blooddrenched_mask", base=22718, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Proc")
# Mail Legs: Intellect, Haste, Mastery.
item("zg_seafury_leggings", base=20260, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Haste/Mastery")
# Plate Legs: Intellect, Crit, Cooldown Haste. One red socket, +4 Crit (Z3 B). Its stock MP5 spell folds into the
# budget.
item("zg_peacekeeper_leggings", base=20266, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit/CDH", sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Cloak Back: Strength, Dodge, Parry. Its stock Attack Power spell folds into the budget.
item("zg_might_of_the_tribe", base=22712, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Dodge/Parry")
# Ring: Crit, Versatility. Its stock Attack Power spell folds into the budget; stock set 466 cleared (Z4 B).
item("zg_seal_of_jin", base=19898, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None, secondary="Crit/Versatility",
     primary_share=0, **NO_SET)
# Ring: Versatility, Cooldown Haste. New: the look of 21620 (Ring of the Martyr).
item("zg_band_of_the_gurubashi_berserker", name="Band of the Gurubashi Berserker", like=21620, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary=None, secondary="CDH/Versatility",
     primary_share=0)
# Fist Main-hand: Agility, Crit. Stock set 463 cleared (Z4 B); keeps its stock maxcount 1.
item("zg_thekals_grasp", base=19896, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit (Solo)", **NO_SET)
# Sword One-hand: Agility, Cooldown Haste (Z5 C). Z6 B: Chance on hit Zulian Slice rebuilt on potency (216402, 1.2
# ppm, stock 24251; its junk slots 9141 and 24591 go).
item("zg_zulian_slicer", base=19901, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="CDH (Solo)", primary_share=PRIMARY_LED,
     spells=(hit_spell(zulian_slice_216402, ppm=1.2, scale="budget"),))
# Relic: Strength, Crit. New: the look of 50455 (Libram of Three Truths).
item("zg_libram_of_the_tigers_oath", name="Libram of the Tiger's Oath", like=50455, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)", secondary="Crit (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Arlokk (10 items)

# Leather Chest: Agility, Crit, Haste. New: the look of 15056 (Stormshroud Armor).
item("zg_prowlers_hide_jerkin", name="Prowler's Hide Jerkin", like=15056, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)", secondary="Crit/Haste")
# Leather Legs: Agility, Dodge, Versatility. New: the look of 20627 (Dark Heart Pants).
item("zg_shadowstalkers_legguards", name="Shadowstalker's Legguards", like=20627, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Dodge/Versatility")
# Plate Feet: Strength, Dodge, Parry. One blue socket, +4 Dodge (Z3 B).
item("zg_bloodsoaked_greaves", base=19913, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Dodge/Parry", sockets=(B,), socket_bonus=BONUS_DODGE_4)
# Ring: Versatility, Mastery. Stock set 464 cleared (Z4 B).
item("zg_overlords_onyx_band", base=19912, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Mastery/Versatility", primary_share=0, **NO_SET)
# Ring: Crit, Haste. Its stock Attack Power spell folds into the budget.
item("zg_seal_of_the_gurubashi_berserker", base=22722, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Crit/Haste", primary_share=0)
# Fist Off-hand: Agility, Proc Chance. Z6 B: Chance on hit Shadow Bolt rebuilt on potency (216404, 3.5 ppm, stock
# 18205). Stock set 463 cleared (Z4 B); keeps its stock maxcount 1.
item("zg_arlokks_grasp", base=19910, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Proc (Solo)", spells=(hit_spell(arlokks_shadow_bolt_216404, ppm=3.5, scale="budget"),), **NO_SET)
# Mace Main-hand: Spirit, Mastery. Its stock MP5 spell folds into the budget; keeps its stock maxcount 1.
item("zg_zulian_scepter_of_rites", base=22713, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Mastery (Solo)")
# Staff Two-hand: Spirit, Mastery, Cooldown Haste. Keeps its stock maxcount 1.
item("zg_will_of_arlokk", base=19909, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Mastery/CDH")
# Held off-hand: Intellect, Crit, Haste. Keeps its stock maxcount 1.
item("zg_arlokks_hoodoo_stick", base=19922, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit/Haste")
# Crossbow Ranged: Agility, Crit. New: the look of 22347 (Fahrad's Reloading Repeater).
item("zg_gong_strikers_repeater", name="Gong-Striker's Repeater", like=22347, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)", secondary="Crit (Solo)",
     ammo_type=NO_AMMO)

# ---------------------------------------------------------------------------------------------------------------------
# Mandokir (12 items)

# Cloth Legs: Intellect, Haste, Proc Chance.
item("zg_bloodtinged_kilt", base=19895, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Haste/Proc")
# Leather Hands: Agility, Crit, Mastery. One red socket, +4 Crit (Z3 B). Its stock Attack Power spell folds into the
# budget.
item("zg_blooddrenched_grips", base=19869, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Mastery", sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Leather Legs: Spirit, Crit, Cooldown Haste.
item("zg_animists_leggings", base=19877, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Crit/CDH")
# Plate Shoulder: Strength, Dodge, Block.
item("zg_bloodsoaked_pauldrons", base=19878, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Dodge/Block")
# Cloak Back: Spirit, Haste, Mastery.
item("zg_hakkari_loa_cloak", base=19870, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Haste/Mastery")
# Ring: Mastery, Cooldown Haste. Stock set 465 cleared (Z4 B).
item("zg_primalists_seal", base=19863, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None, secondary="Mastery/CDH",
     primary_share=0, **NO_SET)
# Ring: Versatility, Proc Chance. Stock set 464 cleared (Z4 B).
item("zg_overlords_crimson_band", base=19873, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Versatility/Proc", primary_share=0, **NO_SET)
# Ring: Haste, Proc Chance. Stock set 462 cleared (Z4 B).
item("zg_zanzils_seal", base=19893, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None, secondary="Haste/Proc",
     primary_share=0, **NO_SET)
# Sword One-hand: Agility, Haste. Its stock Attack Power spell folds into the budget; stock set 461 cleared (Z4 B).
item("zg_warblade_of_the_hakkari_off_hand", base=19866, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Agility (Solo)", secondary="Haste (Solo)", **NO_SET)
# Sword One-hand: Strength, Parry. Keeps its stock maxcount 1.
item("zg_bloodlords_defender", base=19867, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Parry (Solo)")
# Polearm Two-hand: Strength, Versatility (Z5 C). Z6 B: the beheading Equip rebuilt on potency (216403, stock 25669
# casting 24241).
item("zg_halberd_of_smiting", base=19874, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Versatility (Solo)", primary_share=PRIMARY_LED,
     spells=(equip_spell(decapitate_216403, scale="budget"),))
# Bow Ranged: Agility, Crit, Haste.
item("zg_mandokirs_sting", base=20038, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Haste", ammo_type=NO_AMMO)

# ---------------------------------------------------------------------------------------------------------------------
# Jin'do (12 items)

# Cloth Head: Intellect, Crit, Haste.
item("zg_the_hexxers_cover", base=19886, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit/Haste")
# Cloth Hands: Intellect, Mastery, Cooldown Haste.
item("zg_bloodtinged_gloves", base=19929, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Mastery/CDH")
# Leather Legs: Agility, Haste, Mastery. One red socket, +4 Haste (Z3 B).
item("zg_blooddrenched_leggings", base=19889, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Haste/Mastery", sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Leather Feet: Spirit, Haste, Versatility.
item("zg_animists_boots", base=19892, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Haste/Versatility")
# Mail Head: Agility, Haste, Versatility. Its stock Attack Power spell folds into the budget.
item("zg_bloodstained_coif", base=19875, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Haste/Versatility")
# Mail Legs: Agility, Crit, Proc Chance.
item("zg_bloodstained_legplates", base=19887, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Proc")
# Plate Hands: Strength, Dodge, Parry.
item("zg_bloodsoaked_gauntlets", base=19894, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Dodge/Parry")
# Cloak Back: Agility, Dodge, Versatility.
item("zg_overlords_embrace", base=19888, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Dodge/Versatility")
# Neck: Haste, Cooldown Haste. Its stock Spell Power spell folds into the budget; keeps its stock maxcount 1.
item("zg_jindos_evil_eye", base=19885, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None, secondary="Haste/CDH",
     primary_share=0)
# Mace Main-hand: Intellect, Crit. Keeps its stock maxcount 1.
item("zg_jindos_hexxer", base=19890, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit (Solo)")
# Staff Two-hand: Intellect, Haste, Versatility. Its stock MP5 spell folds into the budget.
item("zg_jindos_judgement", base=19884, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Haste/Versatility")
# Held off-hand: Intellect, Proc Chance. Z8 A: a plain Intellect, Proc Chance held off-hand, no effect; its stock 9346
# and 23727 fold into the budget. Keeps its stock maxcount 1.
item("zg_jindos_bag_of_whammies", base=19891, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Proc (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Hakkar (14 items)

# Mail Hands: Intellect, Crit, Versatility. One red socket, +4 Crit (Z3 B). Its stock MP5 spell folds into the budget.
item("zg_seafury_gauntlets", base=20257, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit/Versatility", sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Plate Hands: Intellect, Mastery, Proc Chance. Its stock MP5 spell folds into the budget.
item("zg_peacekeeper_gauntlets", base=20264, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Mastery/Proc")
# Plate Legs: Strength, Dodge, Versatility.
item("zg_bloodsoaked_legplates", base=19855, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Dodge/Versatility")
# Cloak Back: Intellect, Crit, Cooldown Haste.
item("zg_cloak_of_consumption", base=19857, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit/CDH")
# Neck: Crit, Proc Chance. Its stock Attack Power spell folds into the budget.
item("zg_the_eye_of_hakkar", base=19856, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None, secondary="Crit/Proc",
     primary_share=0)
# Neck: Haste, Mastery.
item("zg_soul_corrupters_necklace", base=19876, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Haste/Mastery", primary_share=0)
# Dagger One-hand: Agility, Crit. Its stock Attack Power spell folds into the budget.
item("zg_fang_of_the_faceless", base=19859, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit (Solo)")
# Axe One-hand: Strength, Versatility (Z5 C). Z6 B: Chance on hit Drain Life rebuilt on potency (216400, 2 ppm, stock
# 24585).
item("zg_ancient_hakkari_manslayer", base=19852, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Versatility (Solo)", primary_share=PRIMARY_LED,
     spells=(hit_spell(hakkari_drain_life_216400, ppm=2, scale="budget"),))
# Sword Main-hand: Intellect, Haste, Mastery. Keeps its stock maxcount 1.
item("zg_bloodcaller", base=19864, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Haste/Mastery")
# Sword Main-hand: Agility, Mastery. Its stock Attack Power spell folds into the budget; stock set 461 cleared (Z4 B);
# keeps its stock maxcount 1.
item("zg_warblade_of_the_hakkari", base=19865, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Mastery (Solo)", **NO_SET)
# Sword Two-hand: Strength, Crit, Mastery. Its stock Attack Power spell folds into the budget; keeps its stock
# maxcount 1.
item("zg_zinrokh_destroyer_of_worlds", base=19854, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Crit/Mastery")
# Shield Off-hand: Strength, Block, Parry. Its stock block value gives way to the shield curve.
item("zg_aegis_of_the_blood_god", base=19862, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Parry/Block")
# Gun Ranged: Strength, Versatility, Mastery. Its stock Attack Power spell folds into the budget; keeps its stock
# maxcount 1.
item("zg_gurubashi_dwarf_destroyer", base=19853, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Mastery/Versatility", ammo_type=NO_AMMO)
# Wand Ranged: Intellect, Proc Chance.
item("zg_touch_of_chaos", base=19861, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Proc (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Gahz'ranka (10 items)

# Leather Head: Agility, Haste, Versatility. Its stock Attack Power spell folds into the budget; keeps its stock
# maxcount 1.
item("zg_forors_eyepatch", base=19945, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Haste/Versatility")
# Mail Shoulder: Intellect, Crit, Mastery. One red socket, +4 Crit (Z3 B). New: the look of 23260 (Champion's Mail
# Pauldrons).
item("zg_riptide_pauldrons", name="Riptide Pauldrons", like=23260, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="Crit/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Mail Chest: Intellect, Haste, Cooldown Haste. New: the look of 12624 (Wildthorn Mail).
item("zg_tidecallers_scale_hauberk", name="Tidecaller's Scale Hauberk", like=12624, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="Haste/CDH")
# Plate Legs: Strength, Haste, Mastery. New: the look of 21495 (Legplates of the Qiraji Command).
item("zg_legplates_of_the_deep", name="Legplates of the Deep", like=21495, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)", secondary="Haste/Mastery")
# Trinket: Haste, Proc Chance. Z7 A: the Use is a Haste rating buff on potency (216406, 15 sec, 75 sec cooldown, stock
# 24610 was spell hit). Keeps its stock maxcount 1.
item("zg_nat_pagles_broken_reel", base=19947, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Haste/Proc", primary_share=0, spells=(use_spell(broken_reel_216406, cooldown=75000, scale="budget"),))
# Trinket: Intellect, Mastery. Use: Mastery for 20 sec, 2 min cooldown (216409). New: the look of 19958 (Hazza'rah's
# Charm of Healing).
item("zg_vial_of_the_low_tide", name="Vial of the Low Tide", like=19958, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="Mastery (Solo)",
     spells=(use_spell(low_tide_216409, cooldown=120000, scale="budget"),))
# Polearm Two-hand: Agility, Crit, Versatility. The stock vs-creature Attack Power Equip folds into the budget.
item("zg_tigules_harpoon", base=19946, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Versatility")
# Staff Two-hand: Agility, Haste, Mastery. Keeps its stock maxcount 1.
item("zg_nat_pagles_fish_terminator", base=19944, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Haste/Mastery")
# Shield Off-hand: Strength, Dodge, Block. New: the look of 17066 (Drillborer Disk).
item("zg_frostbitten_shell_bulwark", name="Frostbitten Shell Bulwark", like=17066, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)", secondary="Dodge/Block")
# Relic: Spirit, Haste. New: the look of 50454 (Idol of the Black Willow).
item("zg_idol_of_the_sea_turtle", name="Idol of the Sea Turtle", like=50454, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Spirit (Solo)", secondary="Haste (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Edge of Madness (12 items)

# Cloth Chest: Intellect, Versatility, Mastery. New: the look of 10806 (Atal'ai Prophet Vestments).
item("zg_hazzarahs_dreamweave_shroud", name="Hazza'rah's Dreamweave Shroud", like=10806, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Mastery/Versatility")
# Leather Shoulder: Agility, Haste, Proc Chance. One red socket, +4 Haste (Z3 B). New: the look of 18810 (Wild Growth
# Spaulders).
item("zg_stormwitchs_epaulets", name="Stormwitch's Epaulets", like=18810, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)", secondary="Haste/Proc",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Plate Chest: Strength, Dodge, Parry. New: the look of 21814 (Breastplate of Annihilation).
item("zg_iron_blood_breastplate", name="Iron Blood Breastplate", like=21814, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)", secondary="Dodge/Parry")
# Trinket: Agility, Crit. Equip: hits may raise Agility for 10 sec (216407 triggers 216408). New: the look of 19954
# (Renataki's Charm of Trickery).
item("zg_renatakis_thousand_cuts", name="Renataki's Thousand Cuts", like=19954, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)", secondary="Crit (Solo)",
     spells=(equip_spell(renatakis_thousand_cuts_216407, scale="budget"),))
# Dagger Main-hand: Intellect, Mastery. Its stock MP5 spell folds into the budget; keeps its stock maxcount 1.
item("zg_wushoolays_poker", base=19965, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Mastery (Solo)")
# Axe Two-hand: Strength, Crit, Mastery. The stock vs-creature Attack Power Equip folds into the budget.
item("zg_grileks_carver", base=19962, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Crit/Mastery")
# Mace One-hand: Strength, Haste. The stock vs-creature Attack Power Equip folds into the budget.
item("zg_grileks_grinder", base=19961, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Haste (Solo)")
# Sword Main-hand: Spirit, Crit. Its stock MP5 spell folds into the budget; keeps its stock maxcount 1.
item("zg_renatakis_soul_conduit", base=19964, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Crit (Solo)")
# Sword One-hand: Strength, Dodge. Keeps its stock maxcount 1.
item("zg_fiery_retributer", base=19968, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Dodge (Solo)")
# Polearm Two-hand: Agility, Dodge, Versatility (Z9 A: Parry is dead on Agility). The stock vs-creature Attack Power
# Equip folds into the budget.
item("zg_pitchfork_of_madness", base=19963, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Dodge/Versatility")
# Bow Ranged: Agility, Versatility.
item("zg_hoodoo_hunting_bow", base=19993, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Versatility (Solo)", ammo_type=NO_AMMO)
# Wand Ranged: Spirit, Cooldown Haste. Its stock MP5 spell folds into the budget.
item("zg_thoughtblighter", base=19967, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="CDH (Solo)")
