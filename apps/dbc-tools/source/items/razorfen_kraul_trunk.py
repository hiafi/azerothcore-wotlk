"""
The Razorfen Kraul trunk list items (gear stage RKG-LIST-T, after the Wailing Caverns pit and Stormwind Stockade
precedents): the 21 approved list items of Roogug, Death Speaker Jargba, Aggem Thorncurse and Overlord Ramtusk, the
dungeon's linear route (docs/dungeons/razorfen-kraul-rework.md ## Loot "Loot list", ruling 36; copied in
docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Kraul"; the gear HANDOFF section 3.1). 6 are stock items (alters)
and 15 are new. Out of scope here: every loot table, chest and loot mode (the dungeon build's loot work package: each
boss's group on its lootid, Roogug's new group), the warrens list (razorfen_kraul_warrens.py: Halmgar, Agathelos, the
Blind Hunter, Charlga, The Tainted Blood), the hard mode items (razorfen_kraul_hard_mode.py), the list effects
(razorfen_kraul_effects.py), the quest rewards and the quest drops. No set: the tracker says "No sets".

Razorfen Kraul is a level 22-32 Finder dungeon (bosses 26-27), so Normal drops Rare at the item's own level, Heroic is
66 Epic with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry is the
ladder's Normal tier (`base=`) and keeps its stock level and required level; all six are Rare and Bind on Pickup today,
with no random property, no suffix, no set and no spell slot (live item_template read 2026-12-10). A new item takes its
boss's highest stock item level (the Gnomeregan G1 B rule, ruled for Dire Maul as G1 A and for Mutanus as Wailing
Caverns G1 A), required level = item level - 5, `quality=RARE`, Bind on Pickup. **Roogug has no stock item** (QUESTIONS
G1, ruled A by the user 2026-12-10): his five new items take the nearest stocked boss on the route, Jargba's 33 / 28.
One module constant per boss (below) is the item level, one line to change.

Boss counts: Roogug 5 (0 stock + 5 new), Death Speaker Jargba 5 (3 + 2), Aggem Thorncurse 5 (1 + 4), Overlord Ramtusk 6
(2 + 4); 21 in all, 6 alters and 15 new items. Normal level of a new item: Roogug 33 / 28, Jargba 33 / 28, Aggem 32 /
27, Ramtusk 34 / 29.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The ring carries secondaries only (`primary=None`, share 0). No new shape is needed: every
combination of the table is live (Haste/CDH 38, Crit/Proc 39, Haste/Proc 40, Haste/Versatility 35, Haste/Mastery 33,
Mastery/Proc 75, Crit/Versatility 32, Crit/Haste 29, Crit/Haste/Versatility 44, Parry/Haste 90, Parry/Mastery 76 and
the Solo shapes). Parry/Haste (90) and Parry/Mastery (76) sit on Strength items.

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; no random property, no suffix,
no resistance, no class restriction, no limit category; live item_template read 2026-12-10):
  - Death Speaker Mantle 6685 (Cloth shoulder 30 / 25, Intellect 4, Spirit 2, Spell Power 5, Stamina 8): the Spirit and
    Spell Power lines go, now Intellect, Crit, Versatility
  - Death Speaker Robes 6682 (Cloth robe 31 / 26, InventoryType 20, Intellect 4, Spirit 3, Crit 7, Stamina 12): the
    Spirit and Crit lines go, now Intellect, Haste, Mastery; stays InventoryType 20 (robe)
  - Death Speaker Scepter 2816 (Mace 33 / 27, InventoryType 21 main hand, delay 2800, 42-78, Spirit 1, Spell Power 8,
    Stamina 7): the Spirit and Spell Power lines go, now Intellect, Mastery; **InventoryType 21 kept** (QUESTIONS G6 A:
    the list says "One-hand", an alter changes no slot, a caster mace is a main hand)
  - Thornspike 6681 (Dagger 32 / 27, delay 1700, 24.5-45.5, Agility 7, Stamina 7): now Agility, Proc Chance
  - Tusken Helm 6686 (Mail head 33 / 27, Strength 8, Agility 7, Stamina 12): the Strength line goes (no archetype wears
    Strength on mail), now Agility, Crit, Haste, Versatility (shape 44)
  - Corpsemaker 6687 (Two-hand axe 34 / 27, delay 3800, 77-143, Strength 10, Stamina 12): now Strength, Crit

**Effects** (two items, `spells=` naming a spell of razorfen_kraul_effects.py, declared at the Heroic tier (66 Epic)
with `scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category
across its tiers): Volatile Flask (Equip: your damaging spells may douse and ignite the target for Fire damage over 6
sec, G4 A) and Ramtusk's Broken Tusk (Equip: your melee hits may give you Haste for 10 sec, G5 A and G10 A: Haste
rating, budget scaled). No stock row has a spell slot, so nothing is absorbed or kept.

**Weapon-tier role cells.** The Death Speaker Scepter (an Intellect caster main hand, below level 60) declares the
60-100 physical cell (0.445) on every tier like the earlier caster main-hands (stormwind_stockade.py Stormcaller's
Knucklebone, wailing_caverns_pit.py Dreamfang): a level below 60 would otherwise read the 1-59 cell on the Normal tier
and the 60-100 one from Heroic up, a step the ladder check refuses over 1.5x. Thornspike, Corpsemaker, the gun, the
crossbow and the sword keep the live role cells; the test pins what the bucket-step check accepted.

**Relics** (`like=` a stock relic of the same subclass): stats only, no Equip; class 4, subclass and InventoryType 28
verified live. Totem of the Boar Spirit is an Agility totem (enhancement), Libram of the Overlord's Guard a Strength
libram with Parry (protection).

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration and not a crafted-set look; the visuals are unverified
offline): Phlogiston-stained Apron Superior Tunic 9809, Firehardened Gauntlets Embossed Plate Gauntlets 9967,
Sparkcatcher Gloves Lambent Scale Gloves 3047, Phlogiston Sprayer "Mage-Eye" Blunderbuss 3041, Volatile Flask
Philosopher's Stone 9149, Stolen Visage Headhunter's Headdress 15353, Spirit-tether Loop Ogremind Ring 1993, Thorncurse
Wraps Thistlefur Bands 14197, Bramblehide Spaulders Spiked Chain Shoulder Pads 15523, Briarwood Crossbow Swiftwind
13038, Totem of the Boar Spirit Totem of Impact 27947, Bannerbearer's Legguards Brutish Legguards 14908, Overlord's
Warblade The Butcher 8226, Ramtusk's Broken Tusk Figurine - Truesilver Boar 21763, Libram of the Overlord's Guard Libram
of the Lightbringer 28296. No plate donor below item level 40 exists in vanilla, so the two plate looks are level 43-48
items (look only).

**Weapons.** The sprayer, the crossbow and the warblade take their speed from their donors (2.8, 2.0 and 2.8 s). The
gun and the crossbow need no ammo (`ammo_type=NO_AMMO`, as the earlier lists' bows, guns and crossbows).

**Sockets** (the doc names none: designer questions in the STAGE-RKG-LIST-T report). The shared rule
(boss-rework-systems.md section 2; wailing_caverns_pit.py): about one standalone armor piece or one-hand weapon per
boss carries 1 from Heroic up, two-handers, trinkets, jewelry, relics, shields, ranged weapons and the thrown weapon
none; the first socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating (2874
Crit, 3267 Haste), by the item's first secondary (Mastery, Versatility, Proc Chance and Cooldown Haste take Haste or
Crit: no enchant exists for them). Picks, one per boss:

    Roogug               Firehardened Gauntlets (Plate Strength hands)     red    +4 Crit
    Death Speaker Jargba Stolen Visage (Leather Agility head)              red    +4 Crit
    Aggem Thorncurse     Bramblehide Spaulders (Mail Agility shoulder)     red    +4 Haste (Mastery leads)
    Overlord Ramtusk     Bannerbearer's Legguards (Plate Strength legs)    red    +4 Crit
"""

from lib.dsl.items import Quality, Socket, equip_spell, item

from .ladders import VANILLA_DUNGEON
from .razorfen_kraul_effects import ramtusks_broken_tusk_218662, volatile_flask_218660

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)
NO_AMMO = 0  # bows, guns and crossbows need no ammo (source/world/ranged_weapons.py, hunter rework Q3)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-10); required level is the item level - 5 (the DSL default).
# Roogug has no stock item: QUESTIONS G1 A (user 2026-12-10) gives him Jargba's level, the next boss on the route.
# Change a boss's level here, one line.
ROOGUG = 33   # G1 A: no stock item; Death Speaker Jargba's 33 / 28
JARGBA = 33   # Death Speaker Scepter 33 / 27 (Robes 31 / 26, Mantle 30 / 25)
AGGEM = 32    # Thornspike 32 / 27
RAMTUSK = 34  # Corpsemaker 34 / 27 (Tusken Helm 33 / 27)

# Weapon-tier role cell (stormwind_stockade.py, wailing_caverns_pit.py): a caster main hand below level 60 would take
# the 1-59 cell on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses over 1.5x. The
# 60-100 cell is declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 13 / 21 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
CASTER_MAIN_HAND_MULT = 0.445

R = Socket.RED

# ---------------------------------------------------------------------------------------------------------------------
# Roogug (no stock item; five new items 33 / 28: G1 A)

# Leather chest: Intellect, Haste, Cooldown Haste.
item("rfk_phlogiston_stained_apron", name="Phlogiston-stained Apron", like=9809, ilvl=ROOGUG, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/CDH")
# Plate Strength hands: Strength, Crit, Haste; one red socket, Crit bonus.
item("rfk_firehardened_gauntlets", name="Firehardened Gauntlets", like=9967, ilvl=ROOGUG, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Haste",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Mail hands: Intellect, Haste, Versatility.
item("rfk_sparkcatcher_gloves", name="Sparkcatcher Gloves", like=3047, ilvl=ROOGUG, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/Versatility")
# A gun, no ammo, no socket: Agility, Proc Chance.
item("rfk_phlogiston_sprayer", name="Phlogiston Sprayer", like=3041, ilvl=ROOGUG, quality=RARE, bonding=BOP,
     ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Proc (Solo)")
# Intellect trinket. Equip: your damaging spells may douse and ignite the target for Fire damage over 6 sec (G4 A).
item("rfk_volatile_flask", name="Volatile Flask", like=9149, ilvl=ROOGUG, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Proc (Solo)",
     spells=(equip_spell(volatile_flask_218660, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Death Speaker Jargba (stock item level 33 / 27; two new items 33 / 28)

# Cloth shoulder: the Spirit and Spell Power lines go. Intellect, Crit, Versatility.
item("rfk_death_speaker_mantle", base=6685, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Versatility")
# Cloth robe (stays InventoryType 20): the Spirit and Crit lines go. Intellect, Haste, Mastery.
item("rfk_death_speaker_robes", base=6682, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Mastery")
# Caster mace, stays InventoryType 21 (main hand, G6 A): the Spirit and Spell Power lines go. Intellect, Mastery. The
# 60-100 physical cell on every tier (the Knucklebone and Dreamfang precedent).
item("rfk_death_speaker_scepter", base=2816, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Mastery (Solo)", budget_mult=CASTER_MAIN_HAND_MULT)
# Leather head: Agility, Crit, Proc Chance; one red socket, Crit bonus.
item("rfk_stolen_visage", name="Stolen Visage", like=15353, ilvl=JARGBA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Proc",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# A ring: secondaries only.
item("rfk_spirit_tether_loop", name="Spirit-tether Loop", like=1993, ilvl=JARGBA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Crit/Proc", primary_share=0)

# ---------------------------------------------------------------------------------------------------------------------
# Aggem Thorncurse (stock item level 32 / 27; four new items 32 / 27)

# Dagger: Agility, Proc Chance.
item("rfk_thornspike", base=6681, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Proc (Solo)")
# Cloth wrist: Spirit, Haste, Versatility.
item("rfk_thorncurse_wraps", name="Thorncurse Wraps", like=14197, ilvl=AGGEM, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Haste/Versatility")
# Mail shoulder: Agility, Mastery, Proc Chance; one red socket, Haste bonus (Mastery takes Haste).
item("rfk_bramblehide_spaulders", name="Bramblehide Spaulders", like=15523, ilvl=AGGEM, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Mastery/Proc",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# A crossbow, no ammo, no socket: Agility, Haste, Mastery.
item("rfk_briarwood_crossbow", name="Briarwood Crossbow", like=13038, ilvl=AGGEM, quality=RARE, bonding=BOP,
     ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste/Mastery")
# The enhancement relic (stats only, no Equip): Agility, Haste, Proc Chance.
item("rfk_totem_of_the_boar_spirit", name="Totem of the Boar Spirit", like=27947, ilvl=AGGEM, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste/Proc")

# ---------------------------------------------------------------------------------------------------------------------
# Overlord Ramtusk (stock item level 34 / 27; four new items 34 / 29)

# Mail head, was Strength: Agility, Crit, Haste, Versatility (shape 44).
item("rfk_tusken_helm", base=6686, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Haste/Versatility")
# Two-hand axe: Strength, Crit.
item("rfk_corpsemaker", base=6687, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit (Solo)")
# Plate legs: Strength, Crit, Versatility; one red socket, Crit bonus.
item("rfk_bannerbearers_legguards", name="Bannerbearer's Legguards", like=14908, ilvl=RAMTUSK, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Versatility",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# One-hand sword, a tank weapon (shape 90): Strength, Parry, Haste. No socket (the ruled pick is the legguards).
item("rfk_overlords_warblade", name="Overlord's Warblade", like=8226, ilvl=RAMTUSK, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Parry/Haste")
# Strength trinket. Equip: your melee hits may give you Haste for 10 sec (G5 A, G10 A).
item("rfk_ramtusks_broken_tusk", name="Ramtusk's Broken Tusk", like=21763, ilvl=RAMTUSK, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Mastery (Solo)",
     spells=(equip_spell(ramtusks_broken_tusk_218662, scale="budget"),))
# The protection libram (stats only, no Equip; shape 76): Strength, Parry, Mastery.
item("rfk_libram_of_the_overlords_guard", name="Libram of the Overlord's Guard", like=28296, ilvl=RAMTUSK,
     quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Parry/Mastery")
