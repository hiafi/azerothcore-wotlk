"""
The Molten Core list A items (gear stage MC-LIST-A, after zul_gurub.py and sunken_temple_list_a.py): the 32 approved
list items of Lucifron, Magmadar, Gehennas and Garr (docs/dungeons/molten-core-rework.md ## Loot "Approved list", ruling
108; copied in docs/dungeons/raid-loot-t1.md "### Molten Core"; the gear HANDOFF section 17). 20 are stock items (19
alters and Eskhandar's Right Claw, which the tracker calls "Keep") and 12 are new. List B (Shazzrah, Baron Geddon,
Sulfuron Harbinger, Golemagg, and Thunderstrike) and list C (Majordomo Executus and Ragnaros) are the other two files.
Out of scope here: every loot table, the T1 tokens (Garr, Gehennas), the brand chest and boss code (the raid build's),
the 15 hard mode items (molten_core_hard_mode.py), the effect spells (molten_core_effects.py), the tokens, the ember and
Duke Hydraxis's stock (molten_core_list_c.py and the tokens file).

Rulings applied (user 2026-12-22, HANDOFF section 11, G1 to G27; Q15 to Q19 "all as recommended"):
  G1  Epic on both tiers: every declaration passes `ilvl=66` and `quality=EPIC` (a stock row below 66 rises, one above
      falls); Heroic is the ladder's 76 Epic copy with the stock 0x8 flag (`RAID_T1`, G15)
  G5  Eskhandar's Right Claw: its haste proc is rebuilt on potency. The Crit (Solo) of Q5 A is replaced by the user's
      ruling after wave 1 (2026-12-22, D1 A): no secondary stat, Agility plus the effect (`primary_only=True`, the
      opt-out of the level 60 LS2 Solo secondary; primary_share 10000 on both tiers)
  G6  the Right Claw's own set 261 (Spirit of Eskhandar) stays on both tiers (G8): no `itemset` column
  G7  every damage payout is flat per item level on base potency; heals on spell power potency; tank absorbs on base
      potency (the spells are FX's, molten_core_effects.py)
  G17 sockets on both tiers, the picks below
  G19 no stock effect spell stays on any tier: each kept effect is a new spell in the stock look, `scale="budget"` at
      Heroic with the Normal copy from the pool
  G23 every effect item shares one limit category across its tiers (automatic, lib/item_limits.py)

Required level: a `base=` item's first tier keeps the stock required level unless it is passed (HANDOFF 12.1), so the
three stock rows below 60 (Crimson Shocker 58, Flamewaker Legplates 56, Manastorm Leggings 58) pass
`required_level=60`, and so does every new item (the default, item level - 5 = 61, is above the cap).

Every item carries Stamina, so only the primary and the secondaries are listed. Stats are never passed, only shapes
(`item_shape.name` strings, all live: no new shape is needed in this file). Hit, Defense, Spell Power, MP5 and the stock
Dodge, Parry and Block lines on a piece that is not a tank piece are gone; the stock Equip stat spells (21640, 21363,
9336, 13383, 14047, 9332, 18050 and the rest) are absorbed by the budget (`absorbed_spell_slots`). Jewelry (the two
necks and the four rings) carries secondaries only (`primary=None`, `primary_share=0`).

**Alters** (each stock entry is the Normal tier; none changes class, subclass or slot; live item_template read
2026-12-22, ilvl / required):
  Lucifron
  - Manastorm Leggings 18872 (Cloth legs 63 / 58, Intellect 51, Stamina 18, Equip 21640): now Spirit, Mastery, Proc
    Chance; required level 58 to 60
  - Choker of Enlightenment 17109 (Neck 65 / 60, Intellect 8, Spirit 8, Spell Power 15, Stamina 11): now Cooldown
    Haste, Proc Chance (no primary)
  - Heavy Dark Iron Ring 18879 (Ring 66 / 60, Stamina 20, Equip 13383, flag 0x80000): now Versatility (Solo), with a
    quarter more Stamina (`extra_stamina=0.25`, the Blackrock Spire and Blackrock Depths way); stays unique-equipped
  - Crimson Shocker 17077 (Wand 63 / 58, Intellect 15, Stamina 10, 10 Fire resistance): now Intellect, Mastery,
    Cooldown Haste; required level 58 to 60; the fire resistance is cleared
  Magmadar
  - Medallion of Steadfast Might 17065 (Neck 68 / 60, Strength 8, Dodge 11, Defense 11, Stamina 12): now Haste,
    Versatility; Strength, Dodge and Defense go (no primary)
  - Eskhandar's Right Claw 18203 (Fist, main-hand 66 / 60, Agility 15, Stamina 11, 1.5 s, 48.0 DPS, set 261, maxcount 1,
    Chance on hit Eskhandar's Rage 22640 at 2.4 procs a minute): now Agility alone (no secondary, D1 A); set 261
    and maxcount 1 stay; the stock proc slot goes and FX's rebuilt Eskhandar's Rage takes it (+100 Haste rating for 5
    sec)
  - Earthshaker 17073 (Mace, two-hand 66 / 60, 3.5 s, 62.6 DPS, no stats, Chance on hit 21152 at 1 proc a minute and the
    Equip 9332): now Strength, Versatility (Solo); the knockdown proc is rebuilt (FX), 9332 is absorbed
  - Striker's Mark 17069 (Bow 69 / 60, Hit 15, Stamina 12, Equip 9332): now Agility, Crit, Versatility; no ammo
  Gehennas
  - Robe of Volatile Power 19145 (Cloth chest 66 / 60, Intellect 15, Spirit 10, Crit 28, Stamina 10, Equip 14047): now
    Intellect, Crit, Proc Chance
  - Sabatons of the Flamewalker 19144 (Mail feet 68 / 60, Intellect 40, Stamina 16, Equip 9336): now Agility, Mastery,
    Cooldown Haste
  - Flamewaker Legplates 18861 (Plate legs 61 / 56, Strength 29, Dodge 20, Stamina 17, 11 Fire and 11 Shadow
    resistance): now Strength, Dodge, Mastery; required level 56 to 60; both resistances are cleared
  - Ring of Spell Power 19147 (Ring 66 / 60, no stats, Equip 18050): now Proc Chance (Solo); FX's Equip proc replaces
    18050
  - Sorcerous Dagger 18878 (Dagger, main-hand 65 / 60, 1.4 s, 50.5 DPS, Intellect 28, Spell Power 33, Stamina 11,
    maxcount 1): now Intellect, Mastery, Cooldown Haste; maxcount 1 stays
  Garr
  - Deep Earth Spaulders 18829 (Mail shoulder 71 / 60, Intellect 10, Spirit 6, Spell Power 29, Stamina 17): now
    Intellect, Versatility, Cooldown Haste
  - Magma Tempered Boots 18824 (Plate feet 70 / 60, Intellect 19, Spirit 13, Spell Power 10, Stamina 17, 8 Fire
    resistance): now Intellect, Mastery, Proc Chance; the fire resistance is cleared
  - Quick Strike Ring 18821 (Ring 67 / 60, Strength 8, Crit 22, Stamina 11, Equip 9336, flag 0x80000): now Haste,
    Cooldown Haste (shape 38); stays unique-equipped
  - Gutgore Ripper 17071 (Dagger, one-hand 69 / 60, 1.8 s, 50.6 DPS, no stats, Chance on hit Shadow Bolt 21151 at 2.2
    procs a minute): now Agility, Versatility (Solo); the Shadow Bolt is rebuilt on potency and the stock -26 all
    stats debuff is dropped (Q17 B)
  - Aurastone Hammer 17105 (Mace, main-hand 69 / 60, 2.7 s, 51.6 DPS, Intellect 19, Spell Power 47, Stamina 12, Equip
    21363): now Spirit, Versatility, Cooldown Haste
  - Brutality Blade 18832 (Sword, one-hand 70 / 60, 2.5 s, 51.6 DPS, Agility 4, Strength 4, Crit 6, Stamina 12, flag
    0x80000): now Agility, Crit, Versatility; stays unique-equipped
  - Drillborer Disk 17066 (Shield 67 / 60, Block 13, Stamina 11, Equip Thorns 15438 and block value 22852): now
    Strength, Block (Solo); FX's thorns replaces 15438 and the block value is absorbed

The three stock rows that carry the unique-equipped flag 0x80000 and no effect (Heavy Dark Iron Ring, Quick Strike Ring,
Brutality Blade) keep it on every tier (`Flags` is a stock column the declarations do not touch: a wearer holds one of
each entry, and the Normal and Heroic copies are two entries, as every earlier stage). The effect items take the shared
limit category instead (below); none of the 20 carries the flag with a limit category.

**Effects** (seven items, `spells=` naming a spell of molten_core_effects.py, declared at the Heroic tier (76 Epic)
with `scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category
across its tiers): Lucifron's Lifted Doom (Use), Frenzied Hound's Fang (Equip proc), Eskhandar's Right Claw (Equip
proc), Earthshaker (Equip proc), Ring of Spell Power (Equip proc), Gutgore Ripper (Equip proc) and Drillborer Disk
(Equip proc when struck). The seven limit categories are 1248 to 1254 in declaration order of Section 13 (written by
the write run, never here).

**Weapon cells.** No weapon declares a `budget_mult=`: the weapons keep the live role cells (the bucket-step check
passes each on its cell), and the effect weapons pay 0.7 of it. Normal lifts (G10 / Q10 A, `tier_extra_dps`) are
declared only where a Normal tier reads more than 10% under its stock DPS, never above the item's own Heroic DPS; the
report and the lib test pin every weapon's built DPS per tier.

**Sockets** (G17): one per boss on an add that is a standalone armor piece; red on damage and healing gear, blue on tank
gear; the bonus is a stock +4 rating by the first secondary:

    Lucifron   Cuffs of the Unwoven Curse (new)     red   +4 Haste   (Mastery first)
    Magmadar   Belt of the Unfrenzied Hound (new)   blue  +4 Dodge   (Dodge first, a tank belt)
    Gehennas   Cord of the Doused Rune (new)        red   +4 Crit    (Crit first)
    Garr       Rubble-Bound Bracers (new)           blue  +4 Dodge   (Dodge first, a tank piece)

**The 12 new items** copy a stock look (`like=`, look only: class, subclass, display, material, sheath, inventory type,
delay) and are Bind on Pickup Epic at 66 with required level 60. The donors are GEAR-FACTS 5's picks rechecked at launch
(HANDOFF 14.8) with two changes: Cord of the Doused Rune takes Marshal's Leather Cinch 16458 and Cloak of Rained Ash
takes Battle Healer's Cloak 19526 (a Warsong Gulch quartermaster cloak, display 32066, which no other item wears),
because the proposed Sash of Mercy 14553 and Cloak of Flames 3475 are rows of Molten Core's own stock old-world pool
(live creature_loot_template and references, 2026-12-22: the pool the raid build removes, but "never a stock Molten Core
drop" binds this stage). The first swap pick, Mageflame Cloak 13007, is a Ragnaros drop (his reference 30171, review
MAJOR 2), so the fix pass rescanned with Ragnaros, Majordomo's cache and every reference included. Doomspitter takes
Polished Ironwood Crossbow 20599, a stock Emeriss drop (map 409 is not Emeriss; the T2 dragons design names no
crossbow). The visuals are unverified offline. Relics show an icon only. The crossbow and the bow need no ammo
(`ammo_type=NO_AMMO`).
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .ladders import RAID_T1
from .molten_core_effects import (
    drillborer_disk_224612,
    earthshaker_224604,
    eskhandars_right_claw_224606,
    frenzied_hounds_fang_224602,
    gutgore_ripper_224610,
    lucifrons_lifted_doom_224600,
    ring_of_spell_power_224608,
)

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
EPIC = Quality.EPIC  # G1: the Normal tier is Epic as well, every stock row is lifted or lowered to 66
ILVL = 66  # T1 raid Normal; stock levels run 61 to 71
REQUIRED_LEVEL = 60  # a new item would default to ilvl - 5 = 61, above the level 60 cap
NO_AMMO = 0  # a bow, gun or crossbow needs no ammo (hunter rework Q3); ranged_weapons.py skips owned entries
EXTRA_STAMINA = 0.25  # "extra Stamina" on the Heavy Dark Iron Ring: a quarter more than the tier's baseline

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Lucifron (8 items: 4 alters, 4 new)

# New: Cloth wrist, Intellect, Mastery, Proc Chance; the look of 22667 (Bracers of Hope). One red socket, +4 Haste.
item("mc_cuffs_of_the_unwoven_curse", name="Cuffs of the Unwoven Curse", like=22667, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="Mastery/Proc",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Cloth legs: Spirit, Mastery, Proc Chance. Its stock Equip 21640 folds into the budget.
item("mc_manastorm_leggings", base=18872, ilvl=ILVL, quality=EPIC, required_level=REQUIRED_LEVEL, ladder=RAID_T1,
     primary="Spirit (Solo)", secondary="Mastery/Proc")
# Neck: Cooldown Haste, Proc Chance; no primary.
item("mc_choker_of_enlightenment", base=17109, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Proc/CDH", primary_share=0)
# Ring: Versatility, extra Stamina. Its stock Equip 13383 folds into the budget; keeps the stock unique-equipped flag.
item("mc_heavy_dark_iron_ring", base=18879, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Versatility (Solo)", primary_share=0, extra_stamina=EXTRA_STAMINA)
# New: Trinket, Intellect, Versatility. Use: your next 3 heals also remove a curse or magic effect and heal for more
# (FX 1, Q15 A). The look of 833 (Lifestone).
item("mc_lucifrons_lifted_doom", name="Lucifron's Lifted Doom", like=833, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Versatility (Solo)", spells=(use_spell(lucifrons_lifted_doom_224600, scale="budget"),))
# New: Crossbow, Agility, Versatility, Proc Chance; the look of 20599 (Polished Ironwood Crossbow). No ammo, no socket.
item("mc_doomspitter", name="Doomspitter", like=20599, ilvl=ILVL, quality=EPIC, required_level=REQUIRED_LEVEL,
     bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)", secondary="Versatility/Proc", ammo_type=NO_AMMO)
# Wand: Intellect, Mastery, Cooldown Haste; required level 58 to 60; the 10 Fire resistance is cleared.
item("mc_crimson_shocker", base=17077, ilvl=ILVL, quality=EPIC, required_level=REQUIRED_LEVEL, fire_res=0,
     ladder=RAID_T1, primary="Intellect (Solo)", secondary="Mastery/CDH")
# New: Libram, Intellect, Cooldown Haste (stats only, no spell); the look of 29388 (Libram of Repentance).
item("mc_libram_of_lifted_curses", name="Libram of Lifted Curses", like=29388, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="CDH (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Magmadar (8 items: 4 alters including the Right Claw, 4 new)

# New: Leather waist, Agility, Dodge, Versatility (a tank belt); the look of 21675 (Thick Qirajihide Belt). One blue
# socket, +4 Dodge.
item("mc_belt_of_the_unfrenzied_hound", name="Belt of the Unfrenzied Hound", like=21675, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Dodge/Versatility", sockets=(B,), socket_bonus=BONUS_DODGE_4)
# New: Plate wrist, Intellect, Cooldown Haste, Versatility; the look of 19578 (Berserker Bracers).
item("mc_bracers_of_the_quenched_rune", name="Bracers of the Quenched Rune", like=19578, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="CDH/Versatility")
# Neck: Haste, Versatility; Strength, Dodge and Defense go (no primary).
item("mc_medallion_of_steadfast_might", base=17065, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Haste/Versatility", primary_share=0)
# New: Trinket, Agility, Proc Chance. Equip: Frenzy, Crit for 10 sec (FX 2). The look of 17904 (Stormpike Insignia Rank
# 6).
item("mc_frenzied_hounds_fang", name="Frenzied Hound's Fang", like=17904, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)", secondary="Proc (Solo)",
     spells=(equip_spell(frenzied_hounds_fang_224602, scale="budget"),))
# Fist weapon, main-hand: Agility only (D1 A: no secondary stat; `primary_only=True` skips the LS2 Solo secondary, so
# the whole stat budget is Agility); keeps set 261 (G8: the 0.9 set discount) and its stock maxcount 1. The Chance on
# hit Eskhandar's Rage 22640 is rebuilt on potency (FX 4).
item("mc_eskhandars_right_claw", base=18203, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     primary_only=True,
     spells=(equip_spell(eskhandars_right_claw_224606, scale="budget"),))
# Mace, two-hand: Strength, Versatility. The knockdown proc 21152 is rebuilt (FX 3); the stock Equip 9332 folds in.
item("mc_earthshaker", base=17073, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Versatility (Solo)", spells=(equip_spell(earthshaker_224604),))
# Bow: Agility, Crit, Versatility; its stock Hit Equip 9332 folds into the budget. No ammo, no socket.
item("mc_strikers_mark", base=17069, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Versatility", ammo_type=NO_AMMO)
# New: Idol, Agility, Mastery (stats only, no spell); the look of 29390 (Everbloom Idol).
item("mc_idol_of_the_frenzied_pack", name="Idol of the Frenzied Pack", like=29390, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Mastery (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Gehennas (8 items: 5 alters, 3 new)

# Cloth chest: Intellect, Crit, Proc Chance. Its stock Equip 14047 folds into the budget.
item("mc_robe_of_volatile_power", base=19145, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit/Proc")
# New: Cloth wrist, Spirit, Versatility, Cooldown Haste; the look of 19595 (Dryad's Wrist Bindings).
item("mc_wraps_of_the_burned_off_curse", name="Wraps of the Burned-Off Curse", like=19595, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="CDH/Versatility")
# New: Leather waist, Spirit, Crit, Proc Chance; the look of 16458 (Marshal's Leather Cinch; the proposed Sash of Mercy
# is a stock Molten Core drop). One red socket, +4 Crit.
item("mc_cord_of_the_doused_rune", name="Cord of the Doused Rune", like=16458, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Spirit (Solo)", secondary="Crit/Proc",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Mail feet: Agility, Mastery, Cooldown Haste. Its stock Equip 9336 folds into the budget.
item("mc_sabatons_of_the_flamewalker", base=19144, ilvl=ILVL, quality=EPIC, ladder=RAID_T1,
     primary="Agility (Solo)", secondary="Mastery/CDH")
# Plate legs: Strength, Dodge, Mastery; required level 56 to 60; the Fire and Shadow resistances are cleared.
item("mc_flamewaker_legplates", base=18861, ilvl=ILVL, quality=EPIC, required_level=REQUIRED_LEVEL, fire_res=0,
     shadow_res=0, ladder=RAID_T1, primary="Strength (Solo)", secondary="Dodge/Mastery")
# New: Cloak, Spirit, Versatility, Proc Chance; the look of 19526 (Battle Healer's Cloak; the proposed Cloak of Flames
# and the first swap, Mageflame Cloak 13007, are stock Molten Core drops).
item("mc_cloak_of_rained_ash", name="Cloak of Rained Ash", like=19526, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="Versatility/Proc")
# Ring: Proc Chance (Solo); no primary. Equip: Intellect for 10 sec (FX 5); FX's proc replaces the stock Equip 18050.
item("mc_ring_of_spell_power", base=19147, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Proc (Solo)", primary_share=0, spells=(equip_spell(ring_of_spell_power_224608, scale="budget"),))
# Dagger, main-hand: Intellect, Mastery, Cooldown Haste; keeps its stock maxcount 1.
item("mc_sorcerous_dagger", base=18878, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Mastery/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# Garr (8 items: 7 alters, 1 new)

# Mail shoulder: Intellect, Versatility, Cooldown Haste.
item("mc_deep_earth_spaulders", base=18829, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="CDH/Versatility")
# New: Plate wrist, Strength, Dodge, Mastery (a tank piece); the look of 16546 (General's Plate Armguards). One blue
# socket, +4 Dodge.
item("mc_rubble_bound_bracers", name="Rubble-Bound Bracers", like=16546, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Dodge/Mastery", sockets=(B,), socket_bonus=BONUS_DODGE_4)
# Plate feet: Intellect, Mastery, Proc Chance; the 8 Fire resistance is cleared.
item("mc_magma_tempered_boots", base=18824, ilvl=ILVL, quality=EPIC, fire_res=0, ladder=RAID_T1,
     primary="Intellect (Solo)", secondary="Mastery/Proc")
# Ring: Haste, Cooldown Haste (shape 38); keeps the stock unique-equipped flag.
item("mc_quick_strike_ring", base=18821, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Haste/CDH", primary_share=0)
# Dagger, one-hand: Agility, Versatility. The Shadow Bolt 21151 is rebuilt on potency and its -26 all stats debuff is
# dropped (FX 6, Q17 B).
item("mc_gutgore_ripper", base=17071, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Versatility (Solo)", spells=(equip_spell(gutgore_ripper_224610, scale="budget"),))
# Mace, main-hand: Spirit, Versatility, Cooldown Haste. Its stock Equip 21363 folds into the budget.
item("mc_aurastone_hammer", base=17105, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Spirit (Solo)",
     secondary="CDH/Versatility")
# Sword, one-hand: Agility, Crit, Versatility; keeps the stock unique-equipped flag.
item("mc_brutality_blade", base=18832, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Versatility")
# Shield, off-hand: Strength, Block (Solo). Equip: thorns when struck (FX 7); the stock Thorns 15438 and block value
# 22852 are replaced.
item("mc_drillborer_disk", base=17066, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Block (Solo)", spells=(equip_spell(drillborer_disk_224612, scale="budget"),))
