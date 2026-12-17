"""
The Maraudon list C items (gear stage MARG-LIST-C, after the Razorfen Downs precedent razorfen_downs_south.py): the 14
approved list items of Tinkerer Gizlock and Princess Theradras, the last two bosses of Pristine Waters
(docs/dungeons/maraudon-rework.md ## Loot, decision 42; copied in docs/dungeons/dungeon-loot-vanilla.md "### Maraudon";
the gear HANDOFF section 3.3). 10 are stock items (alters) and 4 are new. List A (Noxxion, Razorlash, Vyletongue,
Meshlok) and list B (Celebras, Rotgrip, Landslide) are the other two files. Out of scope here: every loot table and loot
mode (the dungeon build's loot work package: each boss's group on its lootid, Theradras's two rolls and her reference
35009, her hard mode group), the five hard mode items of Princess Theradras (maraudon_hard_mode.py, among them the
Blade of Eternal Darkness, the 34th stock item, moved there by decision 42), the list effects
(maraudon_effects.py), the quest rewards. No set: the tracker says "No sets".

Maraudon is a level 39-53 Finder dungeon (Gizlock and Theradras are level 48), so Normal drops Rare at the item's own
level, Heroic is 66 Epic with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock
entry is the ladder's Normal tier (`base=`) and keeps its stock level and required level; all ten are Rare and Bind on
Pickup today, with no suffix, no set and no limit category (live item_template read 2026-12-16; FlagsExtra 0,
AllowableRace -1, AllowableClass -1 and RandomProperty 0 on all ten, B28 checked: no faction or class bit, no suffix).
A new item takes its boss's highest stock item level (the Gnomeregan G1 B rule), required level = item level - 5,
`quality=RARE`, Bind on Pickup. One module constant per boss (below) is the item level, one line to change.

Boss counts: Gizlock 5 (3 stock + 2 new), Theradras 9 (7 stock + 2 new); 14 in all, 10 alters and 4 new items. Normal
level of a new item: Gizlock 53 / 48 (his stock rows are 53 / 48), Theradras 54 / 49 (her stock rows are 54 / 48, so
the adds need one level more than the stock rows, as Amnennar's did: no question).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The neck, the ring and the Dud Detonator carry secondaries only (`primary=None`, share 0). No
new shape is needed: every combination of the table is live (Crit/Proc 39, Crit/CDH 37, Crit (Solo) 25, Haste/Mastery
33, Haste/Versatility 35, Versatility/Proc 85, Crit/Haste 29, Crit/Versatility 32, Crit/Mastery 30, Haste (Solo) 26,
Dodge (Solo) 54 and the Solo primaries).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; no suffix, no set and no limit
category; live item_template read 2026-12-16):
  - Megashot Rifle 17717 (Gun, InventoryType 26, 53 / 48, delay 1700, 41.30-76.71 Physical = 34.71 DPS, Hit 14,
    Stamina 8, Equip 21433 +ranged Attack Power): the Hit line goes (dead) and the Equip folds into the budget
    (`absorbed_spell_slots`, the default; the stock spell is shared and never edited), now Agility, Crit, Proc Chance
    (shape 39)
  - Gizlock's Hypertech Buckler 17718 (Shield 53 / 48, armor 1835, block 32, Intellect 10, Stamina 8, Equip 21618 +4
    mana per 5 sec): the Equip folds into the budget (the same rule), now Intellect, Crit, Cooldown Haste (shape 37)
  - Inventor's Focal Sword 17719 (Sword, one-hand 53 / 48, delay 2200, 54.25-100.76 = 35.23 DPS, Crit rating 16,
    Stamina 8, **no primary**): gains Intellect (a caster cell), now Intellect, Crit
  - Gemshard Heart 17707 (Neck 54 / 48, Flags 64, Intellect 10, Spirit 6, Stamina 8): the Intellect and Spirit lines go
    (a neck takes secondaries only), now Haste, Versatility (shape 35); the stock Flags 64 (PLAYERCAST) stays (G19)
  - Charstone Dirk 17710 (Dagger, one-hand 54 / 48, delay 1600, 40.25-74.76 = 35.94 DPS, Intellect 15, Stamina 8,
    Equip 21623 +mana per 5 sec): the Equip folds into the budget, now Intellect, Haste, Mastery (shape 33)
  - Elemental Rockridge Leggings 17711 (Plate legs 54 / 48, Strength 19, Crit rating 10, Stamina 14): no dead line,
    now Strength, Crit, Haste (shape 29)
  - Blackstone Ring 17713 (Ring 54 / 48, Flags 524288 unique-equipped, Hit 16, Stamina 8, Equip 9331 +Attack Power):
    the Hit line goes (dead) and the Equip folds into the budget, now Versatility, Proc Chance (shape 85); the stock
    unique-equipped flag stays (G19: a Normal and a Heroic ring are different entries, so both can be worn)
  - Bracers of the Stone Princess 17714 (Mail wrist 54 / 48, Intellect 16, Stamina 8, Equip 9336 +Attack Power): the
    Intellect line goes (an Agility mail piece now) and the Equip folds into the budget, now Agility, Crit,
    Versatility (shape 32)
  - Eye of Theradras 17715 (Cloth head 54 / 48, Intellect 19, Spirit 10, Stamina 14): the Spirit line goes, now
    Intellect, Crit, Mastery (shape 30)
  - Princess Theradras' Scepter 17766 (Mace, two-hand 54 / 48, delay 3400, 126-190 = 46.47 DPS, **no stat line at
    all, no Stamina**, Chance on hit 21961 Wound at 1 proc a minute): gains Stamina (every item does), now Strength,
    Haste; **the stock Wound slot goes and the rebuilt Wound takes it** (below)

**Effects** (two items, `spells=` naming a spell of maraudon_effects.py, declared at the Heroic tier (66 Epic) with
`scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category across
its tiers): Dud Detonator (Equip: your attacks and damaging spells may drop a mine at the target that blasts enemies in
combat within 5 yd, G9 A; no primary, so a caster wears it too) and Princess Theradras' Scepter (Chance on hit: wounds
the target for Physical damage and lowers its armor by 5% for 30 sec, G7 A, G12 A). The Scepter drops its stock slot
(21961) and takes the rebuilt spell in its place, the Razorfen Downs Glutton's Cleaver way (`spells=` replaces the stock
spells; the stock Wound is never edited). The Megashot Rifle, the Buckler, the Dirk and the Ring's stock Equips (21433,
21618, 21623, 9331) and the Bracers' (9336) are not kept: the list asks stats only, so each folds into the budget.

**Weapon-tier role cells.** The two Intellect one-handers (Inventor's Focal Sword, Charstone Dirk) declare the 60-100
physical cell (`CASTER_MAIN_HAND_MULT` 0.445) on every tier like the earlier caster one-handers below 60
(razorfen_downs_west.py Coldbringer's Scepter, blackfathom_deeps_depths.py Jett's Overloaded Mace): a level below 60
would otherwise read the 1-59 cell on the Normal tier and the 60-100 one from Heroic up, a step the ladder check
refuses over 1.5x. The Megashot Rifle (a gun), the Scepter (a two-hand mace) and the Buckler keep the live role cells.
The lib test pins the declared multipliers, the built weapon DPS per tier and the G4 lifts; the report compares them
with the stock rows.

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration and in this gear's own lists, not a crafted-set look, not a
stock boss drop of Sunken Temple or Molten Core, not one of this stage's own 34 stock entries or the stock twin 17733,
not named in the Sunken Temple, Molten Core or T1 raid designs and not one of the two BWL ids on the T2 donor
checklist; the visuals are unverified offline): Minefield Stompers Ironhide Greaves 15642, Dud Detonator Gnomish Shrink
Ray 10716, Mourner's Stone Mantle High Chief's Pauldrons 14963, Stonemother's Bindings Pridelord Bands 14672.

**Sockets** (the doc names none: designer questions in the STAGE-MARG-LIST-C report; G14 A). The shared rule
(boss-rework-systems.md section 2): about one standalone armor piece or one-hand weapon per boss carries 1 from Heroic
up, on an add (the alters keep their stock shape); two-handers, trinkets, jewelry, shields, ranged weapons and the
wand none; the first socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating
(2874 Crit, 3267 Haste, 2871 Dodge), by the item's first secondary (Mastery and Cooldown Haste take Haste; Versatility
and Proc Chance take Crit; Parry takes Dodge). Picks, on an add:

    Gizlock    Minefield Stompers (Mail Agility feet)             red    +4 Haste
    Theradras  Mourner's Stone Mantle (Plate Intellect shoulder)  red    +4 Haste
               (Stonemother's Bindings, her Leather Tank wrist, carries none: she rolls two, but one socketed add a
               boss is the default)
"""

from lib.dsl.items import Quality, Socket, equip_spell, item

from .ladders import VANILLA_DUNGEON
from .maraudon_effects import dud_detonator_218940, princess_theradras_scepter_218955

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_HASTE_4 = 3267

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-16); required level is the item level - 5 (the DSL default).
# Change a boss's level here, one line.
GIZLOCK = 53    # Megashot Rifle, Buckler and Focal Sword 53 / 48
THERADRAS = 54  # all seven stock rows 54 / 48 (the Blade of Eternal Darkness is her hard mode item)

EXTRA_STAMINA = 0.25  # "extra Stamina" on a tank piece: a quarter more than the tier's baseline

# Weapon-tier role cell (razorfen_downs_west.py, blackfathom_deeps_depths.py): a caster one-hander below level 60 would
# take the 1-59 cell on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses over 1.5x.
# The 60-100 cell is declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 13 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
CASTER_MAIN_HAND_MULT = 0.445

R = Socket.RED

# ---------------------------------------------------------------------------------------------------------------------
# Tinkerer Gizlock (stock item level 53 / 48; two new items 53 / 48)

# Gun (ranged 26), was Hit and a ranged Attack Power Equip (21433, absorbed): Agility, Crit, Proc Chance (shape 39).
item("mara_megashot_rifle", base=17717, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Proc")
# Shield, was Intellect with a mana per 5 Equip (21618, absorbed): Intellect, Crit, Cooldown Haste (shape 37).
item("mara_gizlocks_hypertech_buckler", base=17718, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/CDH")
# One-hand sword, no primary today: gains Intellect. Intellect, Crit; the 60-100 physical cell on every tier.
item("mara_inventors_focal_sword", base=17719, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit (Solo)", budget_mult=CASTER_MAIN_HAND_MULT)
# Mail Agility feet: Agility, Haste, Mastery; one red socket, Haste bonus.
item("mara_minefield_stompers", name="Minefield Stompers", like=15642, ilvl=GIZLOCK, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Generic trinket, no primary: Crit, Proc Chance. Equip: your attacks and damaging spells may drop a mine at the target
# that blasts enemies in combat within 5 yd (G9 A). No socket (trinkets carry none).
item("mara_dud_detonator", name="Dud Detonator", like=10716, ilvl=GIZLOCK, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Crit/Proc", primary_share=0,
     spells=(equip_spell(dud_detonator_218940, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Princess Theradras (stock item level 54 / 48; two new items 54 / 49)

# A neck: the Intellect and Spirit lines go; secondaries only (Haste, Versatility).
item("mara_gemshard_heart", base=17707, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Haste/Versatility", primary_share=0)
# Dagger, was Intellect with a mana per 5 Equip (21623, absorbed): Intellect, Haste, Mastery; the caster cell.
item("mara_charstone_dirk", base=17710, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Mastery", budget_mult=CASTER_MAIN_HAND_MULT)
# Plate legs, no dead line: Strength, Crit, Haste.
item("mara_elemental_rockridge_leggings", base=17711, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Haste")
# A ring, was Hit and an Attack Power Equip (9331, absorbed): secondaries only (Versatility, Proc Chance).
item("mara_blackstone_ring", base=17713, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Versatility/Proc", primary_share=0)
# Mail wrist, was Intellect with an Attack Power Equip (9336, absorbed): the Intellect line goes. Agility, Crit,
# Versatility.
item("mara_bracers_of_the_stone_princess", base=17714, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Versatility")
# Cloth head, was Intellect and Spirit: the Spirit line goes. Intellect, Crit, Mastery.
item("mara_eye_of_theradras", base=17715, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Mastery")
# Two-hand mace, no stat line and no Stamina today: Strength, Haste (and Stamina, as every item). Chance on hit: wounds
# the target for Physical damage and lowers its armor by 5% for 30 sec (G7 A, G12 A, rebuilt on potency); the stock
# Wound 21961 is dropped.
item("mara_princess_theradras_scepter", base=17766, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Haste (Solo)",
     spells=(equip_spell(princess_theradras_scepter_218955, scale="budget"),))
# Plate Intellect shoulder (her add takes the boss's highest stock level, 54 / 49): Intellect, Haste, Versatility; one
# red socket, Haste bonus.
item("mara_mourners_stone_mantle", name="Mourner's Stone Mantle", like=14963, ilvl=THERADRAS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/Versatility",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Leather Tank wrist: Agility, Dodge, extra Stamina.
item("mara_stonemothers_bindings", name="Stonemother's Bindings", like=14672, ilvl=THERADRAS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Dodge (Solo)",
     extra_stamina=EXTRA_STAMINA)
