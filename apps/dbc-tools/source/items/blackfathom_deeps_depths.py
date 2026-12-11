"""
The Blackfathom Deeps depths list items (gear stage BFDG-LIST-D, after the Razorfen Kraul trunk and warrens
precedents): the 25 approved list items of Lorgus Jett, Twilight Lord Kelris, Old Serra'kis and Aku'mai, the second
half of the dungeon's route (docs/dungeons/blackfathom-deeps-rework.md ## Loot "Loot list", ruling 58; copied in
docs/dungeons/dungeon-loot-vanilla.md "### Blackfathom Deeps"; the gear HANDOFF section 3.2). 8 are stock items
(alters) and 17 are new. The shallows (Baron Aquanis, Ghamoo-ra, Lady Sarevess, Gelihast) are LIST-S's file
(blackfathom_deeps_shallows.py). Out of scope here: every loot table, chest and loot mode (the dungeon build's loot work
package: each boss's group on its lootid, Lorgus Jett's new group, the hard mode group on Aku'mai), the hard mode items
(blackfathom_deeps_hard_mode.py), the list effects (blackfathom_deeps_effects.py), the quest rewards and the quest
drops. No set: the tracker says "No sets".

Blackfathom Deeps is a level 19-29 Finder dungeon (bosses 23-24), so Normal drops Rare at the item's own level, Heroic
is 66 Epic with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry is the
ladder's Normal tier (`base=`) and keeps its stock level and required level; all eight are Rare and Bind on Pickup
today, with no random property, no suffix, no set and no Flags bit (live item_template read 2026-12-11). A new item
takes its boss's highest stock item level (the Gnomeregan G1 B rule, ruled for Dire Maul as G1 A, for Mutanus as Wailing
Caverns G1 A and for Charlga as Razorfen Kraul), required level = item level - 5, `quality=RARE`, Bind on Pickup.
**Lorgus Jett has no stock item** (QUESTIONS G1, ruled A by the user 2026-12-11): his five new items take the nearest
stocked boss on the route, Gelihast's 28 / 23 (LIST-S's boss, Gelihast's Algae Fists). One module constant per boss
(below) is the item level, one line to change.

Boss counts: Lorgus Jett 5 (0 stock + 5 new), Twilight Lord Kelris 6 (2 + 4), Old Serra'kis 6 (3 + 3), Aku'mai 8
(3 + 5); 25 in all, 8 alters and 17 new items. Normal level of a new item: Lorgus Jett 28 / 23, Kelris 29 / 24, Old
Serra'kis 29 / 24, Aku'mai 31 / 26 (her stock rows need only 24, exactly as Mutanus's and Charlga's adds did).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The ring and the neck carry secondaries only (`primary=None`, share 0). No new shape is needed
in this file: every combination of the table is live (Mastery/Proc 75, CDH/Versatility 74, Haste/Mastery 33,
Crit/Mastery 30, Crit/Proc 39, Crit/CDH 37, Haste/CDH 38, Crit/Mastery/Versatility 45, Haste/Versatility 35,
Dodge/Versatility 87, Crit/Haste/Versatility 44, Crit/Haste 29, Mastery/Versatility 36, Crit/Haste/Mastery 42,
Mastery/CDH 84, Haste/Proc 40 and the Solo shapes).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; no random property, no
suffix, no resistance, no class restriction, no limit category; live item_template read 2026-12-11):
  - Rod of the Sleepwalker 1155 (Staff 29 / 24, InventoryType 17, delay 2800, 46.55-86.45, Intellect 6, Spirit 6,
    Stamina 11): the Intellect line goes (a Spirit caster staff now), now Spirit, Haste, Cooldown Haste
  - Gaze Dreamer Pants 6903 (Cloth legs 28 / 23, Intellect 4, Spirit 3, Spell Power 6, Stamina 11): the Spirit and
    Spell Power lines go, now Intellect, Mastery, Versatility, Crit (shape 45)
  - Glowing Thresher Cape 6901 (Cloak 29 / 24, Spirit 5, Intellect 2, Stamina 6): the Intellect line goes (not noted in
    the doc, HANDOFF section 10), now Spirit, Haste, Versatility
  - Bands of Serra'kis 6902 (Leather wrist 27 / 22, Strength 3, Agility 4, Stamina 6): the Strength line goes (a Leather
    Tank piece now), now Agility, Dodge, Versatility (shape 87)
  - Bite of Serra'kis 6904 (Dagger, one-hand 28 / 23, delay 1300, 16-30, no stats, Chance on hit Poison 8313 at 2.2
    procs a minute): now Agility, Haste; **the stock Poison slot goes and the rebuilt Poison takes it** (below)
  - Strike of the Hydra 6909 (Sword, two-hand 31 / 24, delay 3300, 67-102, no stats, Chance on hit Corrosive Poison
    13526 at 1 proc a minute): now Strength, Proc Chance; **the stock Corrosive Poison slot goes and the rebuilt one
    takes it**
  - Leech Pants 6910 (Cloth legs 31 / 24, Intellect 4, Spirit 10, Stamina 12): the Intellect line goes, now Spirit,
    Crit, Haste
  - Moss Cinch 6911 (Leather waist 31 / 24, Intellect 10, Stamina 9): was Intellect, a Spirit piece now: Spirit,
    Versatility, Mastery

**Effects** (four items, `spells=` naming a spell of blackfathom_deeps_effects.py, declared at the Heroic tier (66 Epic)
with `scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category
across its tiers, so no wearer can dual-wield two Bites of Serra'kis, of any tiers: G18 A): Twilight Dreamstone (Use:
become Lucid, gaining Crit for 15 sec, G10 A), Fang of Aku'mai (Equip: your melee hits may Corrode the target for Nature
damage over 6 sec, stacking 3 times, G9 A), Bite of Serra'kis (the Poison proc rebuilt on potency, G5 A) and Strike of
the Hydra (the Corrosive Poison proc rebuilt on potency, the armor reduction goes, G5 A and G6 A). Bite of Serra'kis
and Strike of the Hydra drop their stock slot (8313 and 13526) and take the rebuilt spell in its place, the Wailing
Caverns Stinging Viper and Venomstrike way (`spells=` replaces the stock spells; the stock spells are never edited).

**Weapon-tier role cells.** Jett's Overloaded Mace (an Intellect caster one-hander, level 28) declares the 60-100
physical cell (0.445) on every tier like the earlier caster one-handers below 60 (wailing_caverns_pit.py Dreamfang,
razorfen_kraul_trunk.py Death Speaker Scepter): a level below 60 would otherwise read the 1-59 cell on the Normal tier
and the 60-100 one from Heroic up, a step the ladder check refuses over 1.5x. The other weapons keep the live role
cells unless the bucket-step check demanded a declared multiplier (see the test's DECLARED_MULTS).

**Relics** (`like=` a stock relic of the same subclass): stats only, no Equip; class 4, subclass and InventoryType 28
verified live. Totem of the Full Charge is an Agility totem (enhancement), Idol of the Thresher an Agility idol (feral),
Libram of the Sunken Moon an Intellect libram (holy).

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration, in the Razorfen Downs, Maraudon, Sunken Temple and T1 raid
designs and in this dungeon's keepers (its 15 stock entries and the world rares), and is not a crafted-set look; the
visuals are unverified offline): Stormcall Shoulderguards Sparkleshell Mantle 13131, Earthed Sabatons Highlander's Plate
Greaves 20128, Jett's Overloaded Mace Looming Gavel 13048, Static Loop Thunderbrow Ring 13097, Totem of the Full
Charge Totem of the Void 28248, Dreamer's Cowl Enduring Cap 3020, Nightmare's Edge Claw of the Shadowmancer 2912,
Lucid Pendant Spectral Necklace 12047, Twilight Dreamstone Mind Quickening Gem 19339, Threshfin Hide Legguards
Bluegill Breeches 3022, Murkwater Coif Banded Helm 10408, Idol of the Thresher Idol of Feral Shadows 28372, Corroded
Scale Breastplate Jade Breastplate 14915, Slippers of Clean Water Raincaller Boots 14195, Hydrascale Cloak Lambent
Scale Cloak 4706, Libram of the Sunken Moon Libram of Souls Redeemed 28592, Fang of Aku'mai Venomous Totem 19342. No
plate donor below item level 40 exists in vanilla, so the two plate looks are level 43-53 items (look only).

**Weapons.** The mace and the dagger take their speed from their donors (2.4 and 1.9 s); Bite of Serra'kis keeps its
stock 1.3 s, Rod of the Sleepwalker 2.8 s and Strike of the Hydra 3.3 s.

**Sockets** (the doc names none: designer questions in the STAGE-BFDG-LIST-D report). The shared rule
(boss-rework-systems.md section 2; wailing_caverns_pit.py): about one standalone armor piece or one-hand weapon per
boss carries 1 from Heroic up, two-handers, trinkets, jewelry, relics, shields, ranged weapons and the wand none; the
first socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating (2874 Crit, 3267
Haste, 2871 Dodge), by the item's first secondary (Mastery, Cooldown Haste take Haste; Versatility and Proc Chance take
Crit; Parry takes Dodge). Picks, one per boss:

    Lorgus Jett          Stormcall Shoulderguards (Mail Intellect shoulder)    red    +4 Haste (Mastery leads)
    Twilight Lord Kelris Dreamer's Cowl (Leather Intellect head)               red    +4 Crit
    Old Serra'kis        Threshfin Hide Legguards (Leather Agility legs)       red    +4 Crit
    Aku'mai              Corroded Scale Breastplate (Plate Strength chest)     red    +4 Haste (Haste leads)
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .blackfathom_deeps_effects import (
    bite_of_serrakis_218767,
    fang_of_akumai_218771,
    lucid_218766,
    strike_of_the_hydra_218769,
)
from .ladders import VANILLA_DUNGEON

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)
NO_AMMO = 0  # bows, guns and crossbows need no ammo (source/world/ranged_weapons.py, hunter rework Q3)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-11); required level is the item level - 5 (the DSL default).
# Lorgus Jett has no stock item: QUESTIONS G1 A (user 2026-12-11) gives him Gelihast's level, the nearest stocked boss
# on the route. Change a boss's level here, one line.
LORGUS_JETT = 28  # G1 A: no stock item; Gelihast's 28 / 23
KELRIS = 29       # Rod of the Sleepwalker 29 / 24 (Gaze Dreamer Pants 28 / 23)
SERAKIS = 29      # Glowing Thresher Cape 29 / 24 (Bite of Serra'kis 28 / 23, Bands of Serra'kis 27 / 22)
AKUMAI = 31       # Strike of the Hydra, Leech Pants and Moss Cinch 31 / 24 (the adds take 31 / 26)

# Weapon-tier role cell (wailing_caverns_pit.py, razorfen_kraul_trunk.py): a caster one-hander below level 60 would
# take the 1-59 cell on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses over 1.5x.
# The 60-100 cell is declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 13 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
CASTER_MAIN_HAND_MULT = 0.445

R = Socket.RED

# ---------------------------------------------------------------------------------------------------------------------
# Lorgus Jett (no stock item; five new items 28 / 23: G1 A)

# Mail shoulder: Intellect, Mastery, Proc Chance; one red socket, Haste bonus (Mastery takes Haste).
item("bfd_stormcall_shoulderguards", name="Stormcall Shoulderguards", like=13131, ilvl=LORGUS_JETT, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Mastery/Proc",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Plate Intellect feet: Intellect, Versatility, Cooldown Haste (shape 74).
item("bfd_earthed_sabatons", name="Earthed Sabatons", like=20128, ilvl=LORGUS_JETT, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="CDH/Versatility")
# Caster one-hand mace: Intellect, Mastery, Haste. The 60-100 physical cell on every tier (the Dreamfang precedent).
item("bfd_jetts_overloaded_mace", name="Jett's Overloaded Mace", like=13048, ilvl=LORGUS_JETT, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/Mastery",
     budget_mult=CASTER_MAIN_HAND_MULT)
# A ring: secondaries only (Mastery, Proc Chance).
item("bfd_static_loop", name="Static Loop", like=13097, ilvl=LORGUS_JETT, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Mastery/Proc", primary_share=0)
# The enhancement relic (stats only, no Equip): Agility, Haste, Proc Chance.
item("bfd_totem_of_the_full_charge", name="Totem of the Full Charge", like=28248, ilvl=LORGUS_JETT, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste/Proc")

# ---------------------------------------------------------------------------------------------------------------------
# Twilight Lord Kelris (stock item level 29 / 24; four new items 29 / 24)

# Caster staff, was Intellect and Spirit: the Intellect line goes. Spirit, Haste, Cooldown Haste.
item("bfd_rod_of_the_sleepwalker", base=1155, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/CDH")
# Cloth legs: the Spirit and Spell Power lines go. Intellect, Mastery, Versatility, Crit (shape 45).
item("bfd_gaze_dreamer_pants", base=6903, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Mastery/Versatility")
# Leather head: Intellect, Crit, Mastery; one red socket, Crit bonus.
item("bfd_dreamers_cowl", name="Dreamer's Cowl", like=3020, ilvl=KELRIS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Dagger: Agility, Crit, Proc Chance.
item("bfd_nightmares_edge", name="Nightmare's Edge", like=2912, ilvl=KELRIS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Proc")
# A neck: secondaries only (Crit, Cooldown Haste).
item("bfd_lucid_pendant", name="Lucid Pendant", like=12047, ilvl=KELRIS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Crit/CDH", primary_share=0)
# Intellect trinket. Use: become Lucid, gaining Crit for 15 sec, 2 min cooldown (G10 A).
item("bfd_twilight_dreamstone", name="Twilight Dreamstone", like=19339, ilvl=KELRIS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Mastery (Solo)",
     spells=(use_spell(lucid_218766, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Old Serra'kis (stock item level 29 / 24; three new items 29 / 24)

# Cloak, was Spirit and Intellect: the Intellect line goes. Spirit, Haste, Versatility.
item("bfd_glowing_thresher_cape", base=6901, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Versatility")
# Leather wrist, was Strength and Agility: the Strength line goes (a Leather Tank piece). Agility, Dodge, Versatility.
item("bfd_bands_of_serrakis", base=6902, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Dodge/Versatility")
# Dagger, no stats today: Agility, Haste. Chance on hit: poisons the enemy (G5 A, rebuilt on potency); the stock
# Poison 8313 is dropped.
item("bfd_bite_of_serrakis", base=6904, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste (Solo)",
     spells=(equip_spell(bite_of_serrakis_218767, scale="budget"),))
# Leather legs: Agility, Crit, Proc Chance; one red socket, Crit bonus.
item("bfd_threshfin_hide_legguards", name="Threshfin Hide Legguards", like=3022, ilvl=SERAKIS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Proc",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Mail head: Agility, Crit, Versatility, Haste (shape 44).
item("bfd_murkwater_coif", name="Murkwater Coif", like=10408, ilvl=SERAKIS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Haste/Versatility")
# The feral relic (stats only, no Equip): Agility, Crit, Mastery.
item("bfd_idol_of_the_thresher", name="Idol of the Thresher", like=28372, ilvl=SERAKIS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# Aku'mai (stock item level 31 / 24; five new items 31 / 26)

# Two-hand sword, no stats today: Strength, Proc Chance. Chance on hit: Corrosive Poison (G5 A, rebuilt on potency, the
# armor reduction goes: G6 A); the stock Corrosive Poison 13526 is dropped.
item("bfd_strike_of_the_hydra", base=6909, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Proc (Solo)",
     spells=(equip_spell(strike_of_the_hydra_218769, scale="budget"),))
# Cloth legs, was Intellect and Spirit: the Intellect line goes. Spirit, Crit, Haste.
item("bfd_leech_pants", base=6910, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Haste")
# Leather waist, was Intellect: a Spirit piece now. Spirit, Versatility, Mastery.
item("bfd_moss_cinch", base=6911, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Mastery/Versatility")
# Plate chest: Strength, Haste, Crit, Mastery (shape 42); one red socket, Haste bonus.
item("bfd_corroded_scale_breastplate", name="Corroded Scale Breastplate", like=14915, ilvl=AKUMAI, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Cloth feet: Spirit, Mastery, Cooldown Haste (shape 84).
item("bfd_slippers_of_clean_water", name="Slippers of Clean Water", like=14195, ilvl=AKUMAI, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Mastery/CDH")
# Cloak: Agility, Crit, Mastery.
item("bfd_hydrascale_cloak", name="Hydrascale Cloak", like=4706, ilvl=AKUMAI, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Mastery")
# The holy relic (stats only, no Equip): Intellect, Haste, Crit.
item("bfd_libram_of_the_sunken_moon", name="Libram of the Sunken Moon", like=28592, ilvl=AKUMAI, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Haste")
# Strength trinket. Equip: your melee hits may Corrode the target for Nature damage over 6 sec, stacking 3 times (G9 A).
item("bfd_fang_of_akumai", name="Fang of Aku'mai", like=19342, ilvl=AKUMAI, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit (Solo)",
     spells=(equip_spell(fang_of_akumai_218771, scale="budget"),))
