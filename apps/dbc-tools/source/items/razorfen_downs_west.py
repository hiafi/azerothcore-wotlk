"""
The Razorfen Downs west arm list items (gear stage RFDG-LIST-W, after the Blackfathom Deeps and Razorfen Kraul
precedents): the 15 approved list items of Glutton, Ragglesnout (the rare) and Amnennar the Coldbringer, the dungeon's
west arm (docs/dungeons/razorfen-downs-rework.md ## Loot, ruling 29; copied in docs/dungeons/dungeon-loot-vanilla.md
"### Razorfen Downs"; the gear HANDOFF section 3.2). 10 are stock items (alters) and 5 are new. The south arm (The Idol,
Tuten'kash, Mordresh) is LIST-S's file (razorfen_downs_south.py). Out of scope here: every loot table and loot mode (the
dungeon build's loot work package: each boss's group on its lootid, Ragglesnout's rare drops, the hard mode group on
Amnennar), the hard mode items (razorfen_downs_hard_mode.py), the list effects (razorfen_downs_effects.py), the quest
rewards and Lady Falther'ess. No set: the tracker says "No sets".

Razorfen Downs is a level 32-42 Finder dungeon (every boss level 37), so Normal drops Rare at the item's own level,
Heroic is 66 Epic with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry is
the ladder's Normal tier (`base=`) and keeps its stock level and required level; all ten are Rare and Bind on Pickup
today, with no suffix, no set, no class restriction and no Flags bit (live item_template read 2026-12-12; FlagsExtra 0
and AllowableRace -1 on all ten, B28 checked: no faction bit). A new item takes its boss's highest stock item level (the
Gnomeregan G1 B rule, ruled for Dire Maul as G1 A, for Mutanus as Wailing Caverns G1 A, for Charlga as Razorfen Kraul
and again for Blackfathom Deeps), required level = item level - 5, `quality=RARE`, Bind on Pickup. Every boss of this
arm has a stock item, so the Blackfathom Deeps G1 (a boss with none) does not arise. One module constant per boss
(below) is the item level, one line to change. Ragglesnout (the rare) has no new item: three alters only.

Boss counts: Glutton 5 (2 stock + 3 new), Ragglesnout 3 (3 + 0), Amnennar 7 (5 + 2); 15 in all, 10 alters and 5 new
items. Normal level of a new item: Glutton 42 / 37 (Fleshhide Shoulders 42 / 37, the Cleaver 41 / 36), Amnennar 44 / 39
(his stock rows are 44 / 37 except Icemetal Barbute 44 / 40 and Bonefingers 43 / 37; the adds follow the rule exactly as
Mutanus's, Charlga's and Aku'mai's did).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The Hand of the Coldbringer carries secondaries only (`primary=None`, share 0: the doc names no
primary). No new shape is needed in this file: every combination of the table is live (Versatility (Solo) 28, Crit/
Haste/Versatility 44, Parry/Versatility (Any) 83, Dodge (Solo) 54, Mastery/CDH 84, Mastery (Solo) 27, Parry/CDH 99,
Haste (Solo) 26, Crit/CDH/Versatility 101, Crit/Versatility 32, CDH/Versatility 74, Haste/Mastery 33, Crit (Solo) 25
and the Solo primaries). Dodge, Parry and Block go on Strength or Agility tank pieces only: Glutton's Bib takes the
rule-free "Parry/Versatility (Any)" (the only Parry / Versatility pair there is: the Dire Maul North and Blackrock
Spire precedent), Second Helping Dodge, Savage Boar's Guard "Parry/CDH" (99).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; no suffix, no set and no limit
category; live item_template read 2026-12-12):
  - Glutton's Cleaver 10772 (Axe, one-hand 41 / 36, delay 2000, 39-73, no stats, Chance on hit Rend 18075 at 1.7 procs a
    minute): now Agility, Versatility; **the stock Rend slot goes and the rebuilt Rend takes it** (below)
  - Fleshhide Shoulders 10774 (Leather shoulder 42 / 37, Strength 7, Agility 8, Stamina 9): the Strength line goes, now
    Agility, Crit, Haste, Versatility (shape 44)
  - X'caliboar 10758 (Sword, two-hand 42 / 35, delay 3300, 86.09-159.89, Strength 13, Stamina 13): no dead line, now
    Strength, Mastery
  - Savage Boar's Guard 10767 (Shield 42 / 37, armor 1287, block 22, Strength 10, Stamina 7): no dead line, now
    Strength, Parry, Cooldown Haste (shape 99)
  - Boar Champion's Belt 10768 (Mail waist 42 / 37, Strength 15, Stamina 9): the Strength line goes (an Agility mail
    piece now), now Agility, Mastery, Cooldown Haste (shape 84)
  - Coldrage Dagger 10761 (Dagger, one-hand 44 / 37, delay 1500, 31-58, no stats, Chance on hit Frostbolt 13439 at 3.3
    procs a minute): now Agility, Haste; **the stock Frostbolt slot goes and the rebuilt one takes it** (below)
  - Robes of the Lich 10762 (Cloth chest 44 / 37, InventoryType 20, Intellect 10, Crit rating 14, Stamina 13): now
    Intellect, Crit, Versatility, Cooldown Haste (shape 101)
  - Icemetal Barbute 10763 (Plate head 44 / 40, Strength 16, Agility 8, Stamina 13, **Frost resistance 10**): the
    Agility line goes (a Plate Strength piece) and **`frost_res=0`** (the Gnomeregan precedent; not noted in the doc,
    HANDOFF section 10), now Strength, Crit, Versatility (shape 32)
  - Deathchill Armor 10764 (Mail chest 44 / 37, Intellect 24, Stamina 13, Equip 18378 +9 mana per 5 sec on 55 stock
    items): the Equip folds into the budget (`absorbed_spell_slots`, the default; the doc's "stock mana regen goes"; the
    stock spell is shared and never edited), now Intellect, Versatility, Cooldown Haste (shape 74)
  - Bonefingers 10765 (Leather hands 43 / 37, Intellect 15, Stamina 9, Equip 21618 +4 mana per 5 sec on 81 stock
    items): the Intellect line goes (a Spirit piece now) and the Equip folds into the budget (the same rule), now
    Spirit, Haste, Mastery (shape 33)

**Effects** (four items, `spells=` naming a spell of razorfen_downs_effects.py, declared at the Heroic tier (66 Epic)
with `scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category
across its tiers, so no wearer can dual-wield two Glutton's Cleavers or two Coldrage Daggers, of any tiers: G18 A):
Glutton's Cleaver (the Rend rebuilt on potency, G5 A), Coldrage Dagger (the Frostbolt rebuilt on potency, its 50% slow
kept, G5 A and G6 A), Second Helping (Equip: falling below half health makes you eat, healing you over 8 sec, G9 A) and
Hand of the Coldbringer (Use: your next 3 damaging spells or attacks Shatter for extra Frost damage, G11 A). The Cleaver
and the Dagger drop their stock slot (18075 and 13439) and take the rebuilt spell in its place, the Blackfathom Deeps
Bite of Serra'kis way (`spells=` replaces the stock spells; the stock spells are never edited: 13439 is also on
Hammer of the Northern Wind, Frost Tiger Blade and Winter's Bite).

**Weapon-tier role cells.** Coldbringer's Scepter (an Intellect caster one-hander, level 44) declares the 60-100
physical cell (0.445) on every tier like the earlier caster one-handers below 60 (blackfathom_deeps_depths.py Jett's
Overloaded Mace, wailing_caverns_pit.py Dreamfang): a level below 60 would otherwise read the 1-59 cell on the Normal
tier and the 60-100 one from Heroic up, a step the ladder check refuses over 1.5x. The Femur (an Intellect staff),
X'caliboar, the Cleaver and the Dagger keep the live role cells unless the bucket-step check demanded a declared
multiplier (the lib test pins the declared multipliers and the built weapon DPS, and the report compares them with the
stock rows).

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration, in the Razorfen Downs, Maraudon, Sunken Temple and T1 raid
designs and in this dungeon's keepers (its 18 stock entries), and is not a crafted-set look; the visuals are unverified
offline): Glutton's Bib Steadfast Cloak 15594, Second Helping Rune of Duty 21567, Marrow-sucked Femur Big Stick 12251,
Coldbringer's Scepter Midnight Mace 936, Hand of the Coldbringer Gyrofreeze Ice Reflector 18634 (a frost look).

**Weapons.** The mace takes its speed from its donor (2.5 s) and the staff from its (3.0 s); the Cleaver (2.0 s), the
Dagger (1.5 s) and X'caliboar (3.3 s) keep their stock speed.

**Sockets** (the doc names none: designer questions in the STAGE-RFDG-LIST-W report; G14 A). The shared rule
(boss-rework-systems.md section 2; wailing_caverns_pit.py): about one standalone armor piece or one-hand weapon per boss
carries 1 from Heroic up, two-handers, trinkets, jewelry, relics, shields, ranged weapons and the wand none; the first
socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating (2874 Crit, 3267 Haste,
2871 Dodge), by the item's first secondary (Mastery, Cooldown Haste take Haste; Versatility and Proc Chance take Crit;
Parry takes Dodge). Picks, on an add:

    Glutton              Glutton's Bib (Strength tank cloak)                   blue   +4 Dodge (Parry leads)
    Ragglesnout (rare)   none (three alters, no add)
    Amnennar             Coldbringer's Scepter (Intellect one-hand mace)       red    +4 Crit
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .ladders import VANILLA_DUNGEON
from .razorfen_downs_effects import (
    coldrage_dagger_218869,
    gluttons_cleaver_218867,
    hand_of_the_coldbringer_218865,
    second_helping_218862,
)

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-12); required level is the item level - 5 (the DSL default).
# Ragglesnout has no new item. Change a boss's level here, one line.
GLUTTON = 42    # Fleshhide Shoulders 42 / 37 (Glutton's Cleaver 41 / 36)
AMNENNAR = 44   # Coldrage Dagger, Robes, Icemetal Barbute, Deathchill Armor 44 (Bonefingers 43)

# Weapon-tier role cell (blackfathom_deeps_depths.py, wailing_caverns_pit.py): a caster one-hander below level 60 would
# take the 1-59 cell on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses over 1.5x.
# The 60-100 cell is declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 13 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
CASTER_MAIN_HAND_MULT = 0.445

R = Socket.RED
B = Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Glutton (stock item level 42 / 37; three new items 42 / 37)

# Axe, no stats today: Agility, Versatility. Chance on hit: wounds the target, causing it to bleed (G5 A, rebuilt on
# potency); the stock Rend 18075 is dropped.
item("rfd_gluttons_cleaver", base=10772, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Versatility (Solo)",
     spells=(equip_spell(gluttons_cleaver_218867, scale="budget"),))
# Leather shoulder, was Strength and Agility: the Strength line goes. Agility, Crit, Haste, Versatility (shape 44).
item("rfd_fleshhide_shoulders", base=10774, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Haste/Versatility")
# Strength tank cloak: Strength, Parry, Versatility (the rule-free shape 83); one blue socket, Dodge bonus.
item("rfd_gluttons_bib", name="Glutton's Bib", like=15594, ilvl=GLUTTON, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Parry/Versatility (Any)",
     sockets=(B,), socket_bonus=BONUS_DODGE_4)
# Tank trinket: Strength, Dodge. Equip: falling below half health makes you eat, healing you over 8 sec (G9 A).
item("rfd_second_helping", name="Second Helping", like=21567, ilvl=GLUTTON, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Dodge (Solo)",
     spells=(equip_spell(second_helping_218862, scale="budget"),))
# Intellect staff (the wave's first outside a hard mode list): Intellect, Mastery, Cooldown Haste (shape 84). No socket
# (two-handers carry none).
item("rfd_marrow_sucked_femur", name="Marrow-sucked Femur", like=12251, ilvl=GLUTTON, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Mastery/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# Ragglesnout, the rare (stock item level 42 / 35-37; no new item: three alters)

# Two-hand sword, no dead line: Strength, Mastery.
item("rfd_xcaliboar", base=10758, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Mastery (Solo)")
# Shield, no dead line: Strength, Parry, Cooldown Haste (shape 99).
item("rfd_savage_boars_guard", base=10767, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Parry/CDH")
# Mail waist, was Strength: an Agility mail piece now. Agility, Mastery, Cooldown Haste (shape 84).
item("rfd_boar_champions_belt", base=10768, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# Amnennar the Coldbringer (stock item level 44 / 37-40; two new items 44 / 39)

# Dagger, no stats today: Agility, Haste. Chance on hit: launches a bolt of frost, slowing the enemy 50% for 5 sec
# (G5 A, G6 A, rebuilt on potency); the stock Frostbolt 13439 is dropped.
item("rfd_coldrage_dagger", base=10761, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste (Solo)",
     spells=(equip_spell(coldrage_dagger_218869, scale="budget"),))
# Cloth chest: Intellect, Crit, Versatility, Cooldown Haste (shape 101).
item("rfd_robes_of_the_lich", base=10762, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/CDH/Versatility")
# Plate head, was Strength and Agility with Frost resistance 10: the Agility line and the resistance go. Strength, Crit,
# Versatility (shape 32).
item("rfd_icemetal_barbute", base=10763, frost_res=0, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Versatility")
# Mail chest, Intellect with an Equip mana regen (18378, absorbed into the budget). Intellect, Versatility, Cooldown
# Haste (shape 74).
item("rfd_deathchill_armor", base=10764, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="CDH/Versatility")
# Leather hands, was Intellect with an Equip mana regen (21618, absorbed): a Spirit piece now. Spirit, Haste, Mastery.
item("rfd_bonefingers", base=10765, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Mastery")
# Caster one-hand mace: Intellect, Crit; the 60-100 physical cell on every tier; one red socket, Crit bonus.
item("rfd_coldbringers_scepter", name="Coldbringer's Scepter", like=936, ilvl=AMNENNAR, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit (Solo)", budget_mult=CASTER_MAIN_HAND_MULT,
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Generic trinket, no primary: Versatility, Cooldown Haste. Use: your next 3 damaging spells or attacks Shatter for
# extra Frost damage, 90 sec cooldown (G11 A).
item("rfd_hand_of_the_coldbringer", name="Hand of the Coldbringer", like=18634, ilvl=AMNENNAR, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary=None, secondary="CDH/Versatility", primary_share=0,
     spells=(use_spell(hand_of_the_coldbringer_218865, scale="budget"),))
