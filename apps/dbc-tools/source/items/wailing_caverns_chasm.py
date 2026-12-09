"""
The Wailing Caverns Winding Chasm boss list items (gear stage WCG-LIST-C, after the Dire Maul East and Stormwind
Stockade precedents): the 27 approved list items of Lord Pythas, Skum, the Deviate Faerie Dragon (the rare), Lord
Serpentis and Verdan the Everliving (docs/dungeons/wailing-caverns-rework.md ## Loot "Loot list", ruling 64; copied
in docs/dungeons/dungeon-loot-vanilla.md "### Wailing Caverns"). 12 are stock items (alters) and 15 are new. Out of
scope here: every loot table, chest and loot mode (the dungeon build's loot work package, one group per boss lootid,
the rare's own group), the Pit of Fangs and Mutanus list (wailing_caverns_pit.py: Anacondra, Kresh, Cobrahn, Mutanus),
the Embrace of the Viper set rows and bonuses (wailing_caverns_sets.py: this file's two Fang pieces only keep their
stock `itemset` 162), the effect spells (wailing_caverns_effects.py), the hard mode items
(wailing_caverns_hard_mode.py), Seedcloud Buckler 6630 (cut: its stock row stays, nothing declares it), the quest
rewards and the quest drops.

Wailing Caverns is a level 15-25 dungeon (bosses 20, the rare 19), so Normal drops Rare at the item's own level, Heroic
is 66 Epic with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry is the
ladder's Normal tier (`base=`) and keeps its stock level and required level; all twelve are Rare and Bind on Pickup
already. A new item takes its boss's highest stock item level (the Gnomeregan G1 B rule, ruled for Dire Maul as G1 A),
required level = item level - 5 (the DSL default), `quality=RARE`, Bind on Pickup. Every boss's stock rows already
follow "required = level - 5" here, so one module constant per boss (below) is the whole rule.

Boss counts: Lord Pythas 6 (2 stock + 4 new), Skum 6 (2 + 4), Deviate Faerie Dragon 3 (2 + 1; a rare, not a boss
list), Lord Serpentis 6 (4 + 2), Verdan the Everliving 6 (2 + 4); 27 in all, 12 alters and 15 new items. Normal level of
a new item: Pythas 24 / 19, Skum 22 / 17, the rare 20 / 15, Serpentis 24 / 19, Verdan 25 / 20.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. No new shape is needed: every combination of the table exists (shapes end at 108): Haste/CDH 38,
Haste/Proc 40, Crit/Proc 39, Mastery/Proc 75, Haste/Mastery 33, Haste/Versatility 35, Crit/Versatility 32,
Crit/Mastery 30, Mastery/CDH 84, Mastery/Versatility 36, Dodge/Versatility 87, Crit/Haste/Mastery 42,
Crit/Haste/Versatility 44 and the Solo shapes. The Dodge/Versatility shape (87) sits on an Agility item
(Grasping Vine Girdle), which satisfies its rule. No item here is jewelry (no primary-less shape).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; all twelve have no random
property, no suffix, no resistance and no class restriction; live item_template read 2026-12-08):
  - Armor of the Fang 6473 (Leather chest 23 / 18, Strength 9, Stamina 10, set 162): Strength goes, now Agility, Haste,
    Mastery; keeps itemset 162 on every tier
  - Stinging Viper 6472 (mace 24 / 19, 2.8 s, no stats, Chance on hit 18197, 7 Nature every 3 sec): Agility and Proc
    Chance; the stock Chance on hit slot is dropped (its spell is shared with Serpent's Kiss 5426 and stays untouched)
    and the item carries the rebuilt potency poison of wailing_caverns_effects.py instead (G4 A)
  - Tail Spike 6448 (dagger 22 / 17, 1.8 s, Agility 2, Strength 3, Stamina 6): the Strength line goes, now Agility, Crit
  - Glowing Lizardscale Cloak 6449 (cloak 22 / 17, Agility 5, Stamina 6): Agility, Haste, Versatility
  - Firebelcher 5243 (wand 20 / 15, 1.7 s, 24-45 Fire, no stats): Intellect and Crit; keeps its Fire damage type
  - Feyscale Cloak 6632 (cloak 20 / 15, Spell Power 5, Stamina 6): the Spell Power line goes, now Intellect, Cooldown
    Haste, Mastery
  - Serpent Gloves 5970 (cloth hands 23 / 18, Intellect 4, Spell Power 4, Stamina 7): the Spell Power line goes, now
    Intellect, Crit, Mastery
  - Savage Trodders 6459 (Mail feet 23 / 18, Stamina 9 only): takes Intellect, Haste, Versatility
  - Venomstrike 6469 (bow 24 / 19, 2.4 s, no stats, Equip 29636 Venom Shot): Agility and Proc Chance; the stock slot is
    dropped and the rebuilt potency Venom Shot of wailing_caverns_effects.py replaces it (G4 A)
  - Footpads of the Fang 10411 (Leather feet 23 / 18, Agility 7, Stamina 7, set 162): Agility, Crit, Versatility; keeps
    itemset 162 on every tier
  - Living Root 6631 (staff 25 / 20, 2.9 s, Spirit 5, Spell Power 3, Stamina 11): the Spell Power line goes (the staff's
    weapon Spell Power returns from the weapon scaling), now Spirit, Crit, Haste, Versatility
  - Sporid Cape 6629 (cloak 23 / 18, Spirit 6, Stamina 6): now Spirit, Versatility, Mastery

**Set pieces** (Embrace of the Viper, stock ItemSet 162; wailing_caverns_sets.py restates it): the two pieces of this
file are `wc_armor_of_the_fang` and `wc_footpads_of_the_fang` (the other three Fang pieces are the Pit file's). A
`base=` piece keeps the stock row's `itemset` 162 on every minted tier (checked in the lib test on the built rows),
pays the budget's 0.9 set discount on every tier, and needs no unique flag (five different slots: no piece counts
twice). Armor of the Fang and Footpads of the Fang carry no socket (set pieces).

**Effects** (five items, `spells=` naming a spell of wailing_caverns_effects.py, declared at the Heroic tier (66 Epic)
with `scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category
across its tiers): Stinging Viper (Equip, a poison proc, G4 A), Venomstrike (Equip, a Venom Shot proc, G4 A), Pythas's
Lightning Rod (Equip, a lightning strike on a damaging spell), Thunder Lizard's Horn (Use, a Haste rating buff, 2 min)
and Ripclaw's Collar (Use, Ripclaw pounces the target, 2 min). The Uses carry the doc's 2 min cooldown on the spell
itself, so the item columns keep the spell's own (-1) and every tier's copy has it (Gnomeregan G2 A). The stock slots
of Stinging Viper (18197) and Venomstrike (29636) are not kept (`keep_spells` is never set): the items drop them and the
stock spells stay untouched for their other users.

**Weapon-tier role cells.** Below level 60 a weapon reads the 1-59 role cell on its Normal tier and the 60-100 cell
from Heroic up; the ladder check refuses a step of more than 1.5x between two tiers' cells. Only Venomstrike (the bow,
an effect item) trips it (the 60-100 bow cell 0.405 is 1.51x the 1-59 cell 0.269), so it declares `budget_mult=`
0.2835 = 0.405 x the effect discount 0.7 on every tier, as the Dire Maul East, Stockade and Uldaman bows declare 0.405:
a declared multiplier replaces the effect discount, so the 0.7 is in the number (Uldaman's
`CASTER_MAIN_HAND_EFFECT_MULT`). Tail
Spike (a physical dagger) and Stinging Viper (a physical mace with an effect) step DOWN from the 1-59 cell to the
60-100 one, which the check allows, so they keep their own cells (Normal at the stock DPS); the wand, the staff and the
two-hand mace keep their own cells too. No role cell is missing from the frozen lock, so this list appends none.

**Ranged weapons.** Venomstrike declares `ammo_type=NO_AMMO` (0) as Baelog's Shortbow, Satyr's Bow and the Stockade
longbow do (source/world/ranged_weapons.py skips every entry an item declaration owns, so each declaration states it
for every minted tier). Firebelcher is a wand and has no ammo column.

**Relics** (`like=` a stock relic of the same subclass, the Dire Maul East Idol of the Stolen Bark shape): stats only,
no Equip; class 4, subclass 9 (totem) / 8 (idol), InventoryType 28 verified live. Totem of the Gathering Storm (the
Elemental relic, Intellect, Crit, Proc Chance) looks like Totem of the Astral Winds 27815; Idol of the Everliving (the
Restoration relic, Spirit, Haste, Mastery) like Harold's Rejuvenating Broach 25643. Every relic already used by another
declaration was passed over.

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot; never a stat or a
spell; the donor is free in every other declaration and not a crafted-set look): Stormcaller's Chain Hauberk
Outrunner's Chestguard 15500, Thunderclap Gauntlets Warbringer's Gauntlets 14942, Pythas's Lightning Rod Holy Relic
Shard 3006, Charged Scale Leggings Scalemail Pants 286, Stampede Sabatons Warbringer's Sabatons 14940, Sparking Pool
Slippers Pagan Shoes 14159, Thunder Lizard's Horn Relic Horn of Justice 3002, Phase-shifted Bracers Bright Bracers
3647, Serpent King's Crown Whisperwind Headdress 6688, Ripclaw's Collar Ferra's Collar 18355, Overgrown Chestguard
Embossed Plate Armor 9966, Grasping Vine Girdle Bristlebark Belt 14567, Verdan's Fist Ironwood Treebranch 911. No
Plate armor exists below level 40, so the three plate pieces look like the lowest free ones (level 42-45): the
look is the only thing copied.

**Sockets** (the doc names none: designer questions in the STAGE-WCG-LIST-C report). The shared rule
(boss-rework-systems.md section 2; dire_maul_east.py): about one standalone armor piece or one-hand weapon per boss
carries 1 from Heroic up, two-handers, trinkets, jewelry, relics, wands, shields and set pieces none; the first
socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating (2874 Crit, 3267 Haste,
2871 Dodge, 2972 Block), by the item's first secondary (Mastery, Versatility, Proc Chance and Cooldown Haste take Haste
or Crit: no enchant exists for them). The rare's list holds none (it is not a boss list, the Stockade Bruegal and
Gnomeregan Ambassador precedent). Picks, one per boss:

    Lord Pythas          Thunderclap Gauntlets (Plate Strength hands)       red    +4 Haste
    Skum                 Charged Scale Leggings (Mail Agility legs)         red    +4 Haste
    Lord Serpentis       Serpent Gloves (Cloth Intellect hands)             red    +4 Crit
    Verdan the Everliving Grasping Vine Girdle (Leather Tank waist)         blue   +4 Dodge
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .ladders import VANILLA_DUNGEON
from .wailing_caverns_effects import (
    call_ripclaw_218565,
    pythass_lightning_rod_218560,
    stinging_viper_218562,
    thunderous_bellow_218564,
    venomstrike_218567,
)

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-08). Required level is the item level - 5 (the DSL default).
# Change a boss's level here, one line.
PYTHAS = 24       # Stinging Viper 24 / 19 (Armor of the Fang 23 / 18)
SKUM = 22         # Tail Spike and Glowing Lizardscale Cloak 22 / 17
RARE_DRAGON = 20  # Firebelcher and Feyscale Cloak 20 / 15 (the Deviate Faerie Dragon, level 19)
SERPENTIS = 24    # Venomstrike 24 / 19 (Serpent Gloves, Savage Trodders, Footpads of the Fang 23 / 18)
VERDAN = 25       # Living Root 25 / 20 (Sporid Cape 23 / 18)

# Bows, guns and crossbows need no ammo (source/world/ranged_weapons.py, hunter-rework Q3). An item() declaration owns
# its entry, so it sets the column itself and the minted tiers copy it.
NO_AMMO = 0

# Weapon-tier role cell (stormwind_stockade.py, uldaman.py): a bow below level 60 would take the 1-59 cell on its
# Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses over 1.5x. The 60-100 cell is
# declared on every tier instead, so the step is the budget curve's alone. A declared `budget_mult` replaces the
# effect discount, so the effect bow states the cell times 0.7 (Uldaman's CASTER_MAIN_HAND_EFFECT_MULT precedent).
# physical InventoryType 15 ilvl 60-100: a bow below level 60, times the effect discount 0.7 (0.405 x 0.7)
BOW_EFFECT_MULT = 0.2835

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Lord Pythas (stock item level 24 / 19; four new items 24 / 19)

# Leather chest, Embrace of the Viper set (162, kept from the stock row): Strength goes, now Agility, Haste, Mastery.
item("wc_armor_of_the_fang", base=6473, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Mastery")
# Mace, no stats today: Agility and Proc Chance. Equip: your melee hits may poison the target (G4 A, rebuilt on
# potency); the stock Chance on hit 18197 is dropped.
item("wc_stinging_viper", base=6472, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Proc (Solo)",
     spells=(equip_spell(stinging_viper_218562, scale="budget"),))
item("wc_stormcallers_chain_hauberk", name="Stormcaller's Chain Hauberk", like=15500, ilvl=PYTHAS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/Proc")
# Plate Strength hands; one red socket, Haste bonus.
item("wc_thunderclap_gauntlets", name="Thunderclap Gauntlets", like=14942, ilvl=PYTHAS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Haste/CDH", sockets=(R,),
     socket_bonus=BONUS_HASTE_4)
# The Elemental relic (stats only, no Equip).
item("wc_totem_of_the_gathering_storm", name="Totem of the Gathering Storm", like=27815, ilvl=PYTHAS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Proc")
# Intellect trinket. Equip: your damaging spells may call a lightning strike on the target.
item("wc_pythass_lightning_rod", name="Pythas's Lightning Rod", like=3006, ilvl=PYTHAS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste (Solo)",
     spells=(equip_spell(pythass_lightning_rod_218560, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Skum (stock item level 22 / 17; four new items 22 / 17)

# Dagger: the Strength line goes, now Agility and Crit.
item("wc_tail_spike", base=6448, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit (Solo)")
item("wc_glowing_lizardscale_cloak", base=6449, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Versatility")
# Mail Agility legs; one red socket, Haste bonus (Mastery takes Haste).
item("wc_charged_scale_leggings", name="Charged Scale Leggings", like=286, ilvl=SKUM, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Mastery/Proc", sockets=(R,),
     socket_bonus=BONUS_HASTE_4)
item("wc_stampede_sabatons", name="Stampede Sabatons", like=14940, ilvl=SKUM, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Haste/Versatility")
item("wc_sparking_pool_slippers", name="Sparking Pool Slippers", like=14159, ilvl=SKUM, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Versatility")
# Strength trinket. Use: bellow and gain Haste for 15 sec, 2 min.
item("wc_thunder_lizards_horn", name="Thunder Lizard's Horn", like=3002, ilvl=SKUM, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit (Solo)",
     spells=(use_spell(thunderous_bellow_218564, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Deviate Faerie Dragon, a rare (stock item level 20 / 15; one new item 20 / 15; no socket on a rare list)

# A wand: stock has no stats, now Intellect and Crit (a caster wand); keeps its Fire damage type. Its own cell.
item("wc_firebelcher", base=5243, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit (Solo)")
# The Spell Power line goes: Intellect, Cooldown Haste, Mastery.
item("wc_feyscale_cloak", base=6632, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Mastery/CDH")
# Cloth wrist, Spirit.
item("wc_phase_shifted_bracers", name="Phase-shifted Bracers", like=3647, ilvl=RARE_DRAGON, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Crit/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# Lord Serpentis (stock item level 24 / 19; two new items 24 / 19)

# The Spell Power line goes: Intellect, Crit, Mastery; one red socket, Crit bonus.
item("wc_serpent_gloves", base=5970, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Mail feet, no primary today: Intellect, Haste, Versatility.
item("wc_savage_trodders", base=6459, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)",
     secondary="Haste/Versatility")
# Bow, no ammo, no stats today: Agility and Proc Chance. Equip: your ranged attacks may strike with a Venom Shot (G4 A,
# rebuilt on potency); the stock Chance on hit 29636 is dropped. The 60-100 bow cell times 0.7 on every tier.
item("wc_venomstrike", base=6469, ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON, primary="Agility (Solo)",
     secondary="Proc (Solo)", budget_mult=BOW_EFFECT_MULT, spells=(equip_spell(venomstrike_218567, scale="budget"),))
# Leather feet, Embrace of the Viper set (162, kept from the stock row).
item("wc_footpads_of_the_fang", base=10411, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Versatility")
# Leather Spirit head: Spirit, Crit, Haste, Mastery.
item("wc_serpent_kings_crown", name="Serpent King's Crown", like=6688, ilvl=SERPENTIS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Crit/Haste/Mastery")
# Agility trinket. Use: Ripclaw pounces your target, 2 min.
item("wc_ripclaws_collar", name="Ripclaw's Collar", like=18355, ilvl=SERPENTIS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Mastery (Solo)",
     spells=(use_spell(call_ripclaw_218565, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Verdan the Everliving (stock item level 25 / 20; four new items 25 / 20)

# Spirit staff: the Spell Power line goes; Spirit, Crit, Haste, Versatility (a three-secondary standout).
item("wc_living_root", base=6631, ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Crit/Haste/Versatility")
item("wc_sporid_cape", base=6629, ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Mastery/Versatility")
# Plate Intellect chest.
item("wc_overgrown_chestguard", name="Overgrown Chestguard", like=9966, ilvl=VERDAN, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/Versatility")
# Leather Tank waist: Agility, Dodge, Versatility; one blue socket, Dodge bonus.
item("wc_grasping_vine_girdle", name="Grasping Vine Girdle", like=14567, ilvl=VERDAN, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Dodge/Versatility", sockets=(B,),
     socket_bonus=BONUS_DODGE_4)
item("wc_verdans_fist", name="Verdan's Fist", like=911, ilvl=VERDAN, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Mastery")
# The Restoration relic (stats only, no Equip).
item("wc_idol_of_the_everliving", name="Idol of the Everliving", like=25643, ilvl=VERDAN, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Haste/Mastery")
