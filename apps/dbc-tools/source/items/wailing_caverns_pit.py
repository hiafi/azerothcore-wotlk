"""
The Wailing Caverns Pit of Fangs boss list items and Mutanus the Devourer's (gear stage WCG-LIST-P, after the Dire Maul
East and Stormwind Stockade precedents): the 25 approved list items of Lady Anacondra, Kresh, Lord Cobrahn and Mutanus
the Devourer (docs/dungeons/wailing-caverns-rework.md ## Loot "Loot list", ruling 64; copied in
docs/dungeons/dungeon-loot-vanilla.md "### Wailing Caverns"). 11 are stock items (alters) and 14 are new. Out of scope
here: every loot table, chest and loot mode (the dungeon build's loot work package: one group per boss lootid, the
Gloves of the Fang moved from Druid of the Fang trash to Lord Cobrahn's list), the Winding Chasm list
(wailing_caverns_chasm.py: Pythas, Skum, the rare, Serpentis, Verdan), the Embrace of the Viper set rows and bonuses
(wailing_caverns_sets.py: this file's three Fang pieces only keep their stock `itemset` 162), the effect spell
(wailing_caverns_effects.py), the hard mode items (wailing_caverns_hard_mode.py), Snakeskin Bag 6446, the quest rewards
and the quest drops.

Wailing Caverns is a level 15-25 dungeon (bosses 20), so Normal drops Rare at the item's own level, Heroic is 66 Epic
with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry is the ladder's
Normal tier (`base=`) and keeps its stock level and required level; all eleven are Rare already and Bind on Pickup
except Gloves of the Fang, which is Bind on Equip today and becomes Bind on Pickup on every tier (HANDOFF section 1.5,
loot ruling 31 A: like the other four Fang pieces). A new item takes its boss's highest stock item level (the Gnomeregan
G1 B rule, ruled for Dire Maul as G1 A), required level = item level - 5, `quality=RARE`, Bind on Pickup. Lady
Anacondra's, Kresh's and Lord Cobrahn's stock rows already follow "required = level - 5". **Mutanus's three stock items
are 26-28 and all need only level 20, so his five new items are the one place the rule is ruled** (QUESTIONS G1, ruled
by the user 2026-12-08: A, the rule, 28 / 23). One module constant per boss (below) is the item level; Mutanus also has
`MUTANUS_REQUIRED` (G1 B would make it 20, one line).

Boss counts: Lady Anacondra 5 (2 stock + 3 new), Kresh 6 (2 + 4), Lord Cobrahn 6 (4 + 2; the Gloves of the Fang move
here from trash), Mutanus the Devourer 8 (3 + 5); 25 in all, 11 alters and 14 new items. Normal level of a new item:
Anacondra 23 / 18, Kresh 20 / 15, Cobrahn 24 / 19, Mutanus 28 / 23.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The ring and the neck carry secondaries only (`primary=None`, share 0). No new shape is needed:
every combination of the table exists (shapes end at 108): Mastery/Versatility 36, Haste/CDH 38, Haste/Mastery 33,
Block/Versatility 91, Crit/Mastery 30, Dodge/Mastery 59, Haste/Versatility 35, Crit (Solo) 25, Crit/Versatility 32,
Crit/Proc 39, Haste (Solo) 26, Crit/CDH 37, Haste/Proc 40, Crit/Haste/Mastery 42, Parry/Versatility (Any) 83,
Crit/Haste/Proc 106 and the Solo shapes. Dodge/Mastery (59) and Block/Versatility (91) sit on Strength items, and the
Jawplate's Parry/Versatility is the rule-free (Any) shape (83): the plate Strength primary satisfies the Parry rule
anyway, the Stockade's Tossed Guardsman's Cloak used the same shape.

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; all eleven have no random
property, no suffix, no resistance, no class restriction; live item_template read 2026-12-08):
  - Serpent's Shoulders 5404 (Leather shoulder 23 / 18, Agility 7, Stamina 7): now Agility, Mastery, Versatility
  - Belt of the Fang 10412 (Leather waist 21 / 16, Agility 5, Stamina 7, set 162): now Agility, Mastery, Versatility;
    keeps itemset 162 on every tier
  - Worn Turtle Shell Shield 6447 (shield 20 / 15, armor 513, block 9, no stats): now Strength, Block, Versatility
  - Kresh's Back 13245 (shield 20 / 15, armor 471, block 9, Defense 3, Stamina 6): the Defense line (stat 12) goes and
    the shield becomes a caster shield, now Intellect, Crit, Mastery
  - Robe of the Moccasin 6465 (Cloth robe 22 / 17, Spirit 5, Spell Power 5, Stamina 10): the Spell Power line goes, now
    Spirit, Crit, Mastery; stays InventoryType 20 (robe)
  - Cobrahn's Grasp 6460 (Mail waist 24 / 19, Strength 6, Agility 2, Stamina 8): the Strength line goes (no archetype
    wears Strength on mail), now Agility, Crit, Versatility
  - Leggings of the Fang 10410 (Leather legs 23 / 18, Strength 3, Agility 6, Stamina 10, set 162): the Strength line
    goes, now Agility, Crit, Proc Chance; keeps itemset 162
  - Gloves of the Fang 10413 (Leather hands 19 / 14, Bind on Equip, Agility 2, Strength 2, Stamina 7, set 162): the
    Strength line goes, now Agility, Haste, Versatility; **Bind on Pickup** on every tier (`bonding=BOP`); keeps itemset
    162; stays at the stock 19 / 14 (QUESTIONS G3 A: an alter keeps its row's level)
  - Slime-encrusted Pads 6461 (Cloth shoulder 27 / 20, no stats, Equip +5 mana per 5 sec 21619): the stock Equip slot
    goes (`absorbed_spell_slots`: the spell is shared with 40 other items and stays untouched), now Intellect, Haste,
    Proc Chance
  - Deep Fathom Ring 6463 (ring 26 / 20, Spirit 4, Intellect 2, Stamina 6, unique flag 0x80000): the primaries go, now
    Haste, Versatility (secondaries only); the stock unique-equipped flag stays on every tier (QUESTIONS G15 A: one per
    tier, a Normal and a Heroic copy can still be worn together)
  - Mutant Scale Breastplate 6627 (Mail chest 28 / 20, Strength 12, Stamina 11): the Strength line goes (Strength on
    mail), now Agility, Crit, Haste, Mastery

**Set pieces** (Embrace of the Viper, stock ItemSet 162; wailing_caverns_sets.py restates it): this file's three are
`wc_belt_of_the_fang`, `wc_leggings_of_the_fang` and `wc_gloves_of_the_fang` (the other two Fang pieces are the Chasm
file's). A `base=` piece keeps the stock row's `itemset` 162 on every minted tier (checked in the lib test on the built
rows), pays the budget's 0.9 set discount on every tier, and needs no unique flag (five different slots: no piece
counts twice). No Fang piece carries a socket.

**Effects** (one item, `spells=` naming a spell of wailing_caverns_effects.py, declared at the Heroic tier (66 Epic)
with `scale="budget"`; it pays the 0.7 effect discount on every tier and shares one unique-equipped limit category
across its tiers): Naralex's Dreamcatcher (Equip: your heals may leave a Pleasant Dream on the target, G7 A). Slime-
encrusted Pads' stock slot (21619) is dropped, never kept.

**Weapon-tier role cells.** Dreamfang (an Intellect caster dagger, level 24) declares the 60-100 physical cell (0.445)
on every tier like the earlier dungeons' caster main-hands (stormwind_stockade.py Stormcaller's Knucklebone): a level
below 60 would otherwise read the 1-59 cell on the Normal tier and the 60-100 one from Heroic up, a step the ladder
check refuses over 1.5x. The bucket-step check passed without a declared multiplier for the other four weapon-tier
items, so the Snapjaw Cleaver, Nightmare Thorn, Worn Turtle Shell Shield and Kresh's Back (an Intellect caster shield)
keep the live role cells (0.718, 1.0, 0.732 and 0.638 on Normal).

**Relics** (`like=` a stock relic of the same subclass, the Dire Maul East Idol of the Stolen Bark shape): stats only,
no Equip; class 4, subclass 7 (libram), InventoryType 28 verified live. Libram of the Awakening (the Retribution
libram, Strength, Haste, Mastery) looks like Libram of Zeal 27983.

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration and not a crafted-set look; the visuals are unverified
offline): Bramblethorn Legplates Chromite Legplates 8143, Sower's Handwraps Shimmering Gloves 6565, Dreamseed Pendant
Glowing Green Talisman 5002, Ancient Shell Pauldrons Tyrant's Epaulets 14841, Ricochet Greaves Raider's Boots
9784, Snapjaw Cleaver Orcish Cleaver 4949, Tidewashed Wristwraps Bristlebark Bindings 14569, Dreamfang Venom Web Fang
899, Twin Soul Band Zircon Band 11967, Devourer's Jawplate Tyrant's Helm 14843, Leggings of the Long Sleep Brambleweed
Leggings 5422, Nightmare Thorn Gargoyle's Bite 12989, Libram of the Awakening Libram of Zeal 27983, Naralex's
Dreamcatcher Spirit Relic 2922. No plate donor below item level 40 exists in vanilla, so the three plate looks are
level 40-46 items (look only).

**Weapons.** The Snapjaw Cleaver, Dreamfang and Nightmare Thorn take their speed from their donors (1.8, 1.5 and 2.9 s).
No weapon here is a ranged weapon, so none carries ammo.

**Sockets** (the doc names none: designer questions in the STAGE-WCG-LIST-P report). The shared rule
(boss-rework-systems.md section 2; dire_maul_east.py): about one standalone armor piece or one-hand weapon per boss
carries 1 from Heroic up, two-handers, trinkets, jewelry, relics, wands, shields and set pieces none; the first
socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating (2874 Crit, 3267 Haste,
2871 Dodge, 2972 Block), by the item's first secondary (Mastery, Versatility, Proc Chance and Cooldown Haste take Haste
or Crit: no enchant exists for them; Parry takes Dodge, the Stockade and Dire Maul tank pieces' bonus). Picks, one per
boss:

    Lady Anacondra       Bramblethorn Legplates (Plate Strength legs)       red    +4 Crit
    Kresh                Ancient Shell Pauldrons (Plate Tank shoulder)      blue   +4 Dodge
    Lord Cobrahn         Cobrahn's Grasp (Mail Agility waist)               red    +4 Crit
    Mutanus              Devourer's Jawplate (Plate Tank head)              blue   +4 Dodge
"""

from lib.dsl.items import Quality, Socket, equip_spell, item

from .ladders import VANILLA_DUNGEON
from .wailing_caverns_effects import naralexs_dreamcatcher_218569

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-08). Required level is the item level - 5 (the DSL default),
# except Mutanus's, whose stock rows all need 20 (QUESTIONS G1, ruled A by the user 2026-12-08: the rule, 28 / 23).
# Change a boss's level here, one line.
ANACONDRA = 23  # Serpent's Shoulders 23 / 18 (Belt of the Fang 21 / 16)
KRESH = 20      # Worn Turtle Shell Shield and Kresh's Back 20 / 15
COBRAHN = 24    # Cobrahn's Grasp 24 / 19 (Robe of the Moccasin 22 / 17, Leggings of the Fang 23 / 18, Gloves 19 / 14)
MUTANUS = 28    # Mutant Scale Breastplate 28 / 20 (Slime-encrusted Pads 27 / 20, Deep Fathom Ring 26 / 20)
MUTANUS_REQUIRED = MUTANUS - 5  # G1 A; G1 B would be 20 (his stock rows' required level)

# Weapon-tier role cell (stormwind_stockade.py, uldaman.py): a caster one-hand below level 60 would take the 1-59 cell
# on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses over 1.5x. The 60-100 cell is
# declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 13 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
CASTER_MAIN_HAND_MULT = 0.445

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Lady Anacondra (stock item level 23 / 18; three new items 23 / 18)

# Leather shoulder: Agility, Mastery, Versatility.
item("wc_serpents_shoulders", base=5404, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery/Versatility")
# Leather waist, Embrace of the Viper set (162, kept from the stock row): Agility, Mastery, Versatility.
item("wc_belt_of_the_fang", base=10412, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery/Versatility")
# Plate Strength legs; one red socket, Crit bonus (the first secondary is Versatility).
item("wc_bramblethorn_legplates", name="Bramblethorn Legplates", like=8143, ilvl=ANACONDRA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Mastery/Versatility",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
item("wc_sowers_handwraps", name="Sower's Handwraps", like=6565, ilvl=ANACONDRA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Haste/CDH")
# A neck: secondaries only.
item("wc_dreamseed_pendant", name="Dreamseed Pendant", like=5002, ilvl=ANACONDRA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Haste/Mastery", primary_share=0)

# ---------------------------------------------------------------------------------------------------------------------
# Kresh (stock item level 20 / 15; four new items 20 / 15)

# Strength tank shield, no stats today: Strength, Block, Versatility. An off-hand takes no socket.
item("wc_worn_turtle_shell_shield", base=6447, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Block/Versatility")
# Defense (stat 12) goes; a caster shield: Intellect, Crit, Mastery.
item("wc_kreshs_back", base=13245, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Mastery")
# Plate Tank shoulder: Strength, Dodge, Mastery; one blue socket, Dodge bonus.
item("wc_ancient_shell_pauldrons", name="Ancient Shell Pauldrons", like=14841, ilvl=KRESH, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Dodge/Mastery",
     sockets=(B,), socket_bonus=BONUS_DODGE_4)
item("wc_ricochet_greaves", name="Ricochet Greaves", like=9784, ilvl=KRESH, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste/Versatility")
item("wc_snapjaw_cleaver", name="Snapjaw Cleaver", like=4949, ilvl=KRESH, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit (Solo)")
item("wc_tidewashed_wristwraps", name="Tidewashed Wristwraps", like=14569, ilvl=KRESH, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/Versatility")

# ---------------------------------------------------------------------------------------------------------------------
# Lord Cobrahn (stock item level 24 / 19; two new items 24 / 19)

# Cloth robe (stays InventoryType 20): the Spell Power line goes. Spirit, Crit, Mastery.
item("wc_robe_of_the_moccasin", base=6465, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Mastery")
# Mail waist, was Strength: Agility, Crit, Versatility. One red socket, Crit bonus.
item("wc_cobrahns_grasp", base=6460, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Versatility", sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Leather legs, Embrace of the Viper set (162, kept from the stock row): the Strength line goes.
item("wc_leggings_of_the_fang", base=10410, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Proc")
# Leather hands, Embrace of the Viper set (162, kept): moved from Druid of the Fang trash, Bind on Equip today and Bind
# on Pickup on every tier (loot ruling 31 A); stays at the stock 19 / 14 (G3 A); the Strength line goes.
item("wc_gloves_of_the_fang", base=10413, bonding=BOP, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Versatility")
# An Intellect caster dagger below level 60: the 60-100 physical cell on every tier (the Knucklebone precedent).
item("wc_dreamfang", name="Dreamfang", like=899, ilvl=COBRAHN, quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste (Solo)", budget_mult=CASTER_MAIN_HAND_MULT)
# A ring: secondaries only.
item("wc_twin_soul_band", name="Twin Soul Band", like=11967, ilvl=COBRAHN, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Crit/CDH", primary_share=0)

# ---------------------------------------------------------------------------------------------------------------------
# Mutanus the Devourer (stock item level 28 / 20; five new items 28 / 23: G1 A)

# Cloth shoulder: the stock Equip slot (21619, +5 mana per 5 sec) goes. Intellect, Haste, Proc Chance.
item("wc_slime_encrusted_pads", base=6461, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Proc")
# Ring: the stock primaries (Spirit, Intellect) go; secondaries only. Keeps its stock unique-equipped flag (G15 A).
item("wc_deep_fathom_ring", base=6463, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Haste/Versatility", primary_share=0)
# Mail chest, was Strength: Agility, Crit, Haste, Mastery.
item("wc_mutant_scale_breastplate", base=6627, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Haste/Mastery")
# Plate Tank head: Strength, Parry, Versatility (the rule-free Any shape); one blue socket, Dodge bonus.
item("wc_devourers_jawplate", name="Devourer's Jawplate", like=14843, ilvl=MUTANUS, required_level=MUTANUS_REQUIRED,
     quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON, primary="Strength (Solo)",
     secondary="Parry/Versatility (Any)", sockets=(B,), socket_bonus=BONUS_DODGE_4)
item("wc_leggings_of_the_long_sleep", name="Leggings of the Long Sleep", like=5422, ilvl=MUTANUS,
     required_level=MUTANUS_REQUIRED, quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Versatility")
# Agility two-hand polearm: Agility, Crit, Haste, Proc Chance.
item("wc_nightmare_thorn", name="Nightmare Thorn", like=12989, ilvl=MUTANUS, required_level=MUTANUS_REQUIRED,
     quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Haste/Proc")
# The Retribution libram (stats only, no Equip).
item("wc_libram_of_the_awakening", name="Libram of the Awakening", like=27983, ilvl=MUTANUS,
     required_level=MUTANUS_REQUIRED, quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Haste/Mastery")
# Intellect healer trinket. Equip: your heals may leave a Pleasant Dream on the target, healing it over 6 sec (G7 A).
item("wc_naralexs_dreamcatcher", name="Naralex's Dreamcatcher", like=2922, ilvl=MUTANUS,
     required_level=MUTANUS_REQUIRED, quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit (Solo)",
     spells=(equip_spell(naralexs_dreamcatcher_218569, scale="budget"),))
