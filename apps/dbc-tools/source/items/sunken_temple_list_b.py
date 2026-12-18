"""
The Sunken Temple list items, part B (gear stage STG-LIST-B, after the Maraudon precedent maraudon_list_b.py): the 17
approved list items of Jammal'an the Prophet and Ogom the Wretched (one fight: they drop one shared list) and the Avatar
of Hakkar (docs/dungeons/sunken-temple-rework.md ## Loot, decisions 63 and 64; copied in
docs/dungeons/dungeon-loot-vanilla.md "### Sunken Temple"; the gear HANDOFF section 3.2). 13 are stock items (alters)
and 4 are new. List A (Dreamscythe, the Weaver, Morphaz and Hazzas, Atal'alarion) and list C (the Shade of Eranikus,
the six Defenders, the Spawn of Hakkar) are the other two files. Out of scope here: every loot table and loot mode (the
dungeon build's loot work package: each fight's group on its lootid, the Avatar's two picks that replace the stock
shared reference 35012), the hard mode items (sunken_temple_hard_mode.py), the list effects
(sunken_temple_effects.py), the quest rewards, the hard mode triggers and the build's creatures. No set: the tracker
says "No sets".

Sunken Temple is a level 45-55 Finder dungeon (Jammal'an is level 50, Ogom 49, the Avatar 49-50), so Normal drops Rare
at the item's own level, Heroic is 66 Epic with the Heroic flag, then the three empowered steps (ladders.py
`VANILLA_DUNGEON`). A stock entry is the ladder's Normal tier (`base=`) and keeps its stock level and required level;
12 of the 13 are Rare and Bind on Pickup today, with no set, no class or race restriction, no Flags bit and no
FlagsExtra bit (live item_template read 2026-12-18; AllowableClass -1, AllowableRace -1, FlagsExtra 0 and RandomProperty
0 on all 13, B28 checked: no faction or class bit, no suffix); the 13th is the Avatar's 1% epic (Embrace of the Wind
Serpent 12462, Quality 4), which takes `quality=RARE` on Normal (G7 A, the Blackrock Spire precedent: Mark of the Dragon
Lord), Epic from Heroic up. A new item takes its fight's highest stock item level (the Gnomeregan G1 B rule), required
level = item level - 5, `quality=RARE`, Bind on Pickup. One module constant per fight (below) is the item level, one
line to change.

Fight counts: Jammal'an and Ogom 7 (6 stock + 1 new), the Avatar 10 (7 stock + 3 new); 17 in all, 13 alters and 4 new
items. Normal level of a new item: Jammal'an and Ogom 55 / 50 (Vestments, Kilt and Gloves are 55 / 50, the Blade, Fist
and Eater 54 / 49), the Avatar 54 / 49 (the six Rare stock rows are 54 / 49; the 1% epic, Embrace of the Wind Serpent,
is 55 / 50, so G30 A reads the Rare rows: the default, not the epic's level).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. Vial of Corrupted Blood is a trinket with no primary (`primary=None`, share 0): the doc names
none. The shape set is live but for one: Warrior's Embrace takes Dodge/Parry/Versatility, the new shape 112 (G29 A,
INT's `rev_sunken_temple_gear_shapes.sql`, modeled on `rev_razorfen_downs_gear_shapes.sql`: kind 1, dist 4 "Even", stats
Dodge 13, Parry 14, Versatility 23, no rule); until that rev lands `generate.py --check` names it as unknown. Every
other combination of the table is live (Crit/Versatility 32, Haste/Mastery 33, CDH (Solo) 72, Haste/Proc 40,
Haste/Versatility 35, Crit/CDH 37, CDH/Versatility 74, Crit/Haste/Mastery 42, Crit/Proc 39, Mastery/CDH 84, and the Solo
primaries).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; no suffix, no set and no limit
category; live item_template read 2026-12-18):
  - Vestments of the Atal'ai Prophet 10806 (Cloth chest 55 / 50, armor 79, Intellect 7, Spirit 12, Crit rating 12,
    Stamina 14, an empty spell slot): the Spirit line goes (an Intellect piece now), now Intellect, Crit, Versatility
    (shape 32)
  - Kilt of the Atal'ai Prophet 10807 (Cloth legs 55 / 50, armor 69, Spirit 14, Intellect 3, Spell Power 16, Stamina
    14): the Intellect line and the spell power line go (a Spirit piece now), now Spirit, Haste, Mastery (shape 33)
  - Gloves of the Atal'ai Prophet 10808 (Cloth hands 55 / 50, armor 49, Spirit 5, Spell Power 21, Stamina 11): the
    Spirit line and the spell power line go (an Intellect piece now), now Intellect, Cooldown Haste (shape 72)
  - Blade of the Wretched 10803 (Sword, one-hand 54 / 49, delay 2100, 52-98 = 35.71 DPS, no stats and no Stamina, Chance
    on hit Corruption 18088 at 1.7 procs a minute, Equip 9329 +Attack Power): now Agility, Haste, Proc Chance (shape
    40); it **gains Stamina** (every item does); **the stock Corruption slot goes and the rebuilt Corruption takes it**
    (G11 A, G17 A), and the Attack Power Equip in slot 2 folds into the budget (the `spells=` list replaces both stock
    slots; the stock spells are shared and never edited)
  - Fist of the Damned 10804 (Mace, one-hand 54 / 49, delay 1900, 47.60-88.40 = 35.79 DPS, Strength 17, Stamina 8,
    Chance on hit Drain Life 18084 at 1.1 procs a minute): no dead line, now Strength, Haste, Mastery (shape 33);
    **the stock Drain Life slot goes and the rebuilt Drain Life takes it** (G11 A, G15 A)
  - Eater of the Dead 10805 (Axe, one-hand 54 / 49, delay 2200, 55-103 = 35.91 DPS, Stamina 8 only, Equip Undead Slayer
    18074): no primary today, gains Agility; **Undead Slayer goes** (the doc; it folds into the budget through
    `absorbed_spell_slots`, the default, and the stock spell is never edited), now Agility, Crit, Versatility (shape 32)
  - Might of Hakkar 10838 (Mace, one-hand 54 / 49, delay 2400, 60.19-111.79 = 35.83 DPS, Strength 17, Stamina 8): the
    Strength line goes (the one Intellect one-hander, a caster cell), now Intellect, Crit, Cooldown Haste (shape 37)
  - Windscale Sarong 10842 (Leather legs 54 / 49, armor 136, Spirit 6, Intellect 8, Spell Power 18, Stamina 14): the
    Intellect line and the spell power line go (a Spirit piece now), now Spirit, Haste, Versatility (shape 35)
  - Featherskin Cape 10843 (Cloak 54 / 49, armor 39, Intellect 3, Spell Power 15, Stamina 8): the spell power line
    goes, now Intellect, Crit, Versatility (shape 32)
  - Spire of Hakkar 10844 (Staff, two-hand 54 / 49, delay 3400, 110.60-205.40 = 46.47 DPS, Spirit 14, Spell Power 16,
    Stamina 14): the spell power line goes (the weapon's own caster Spell Power line is the budget's, not this one),
    now Spirit, Versatility, Cooldown Haste (shape 74)
  - Warrior's Embrace 10845 (Plate chest 54 / 49, armor 567, Agility 4, Defense 25, Stamina 14, an empty spell slot):
    the Agility line and the Defense line go (a Strength tank piece now), now Strength, Dodge, Parry, Versatility (the
    new shape 112)
  - Bloodshot Greaves 10846 (Mail feet 54 / 49, armor 222, Agility 22, Stamina 11, Equip 9140 +Attack Power): the Equip
    folds into the budget, now Agility, Crit, Versatility (shape 32)
  - Embrace of the Wind Serpent 12462 (Cloth robe 55 / 50 **Epic**, armor 98, Spirit 7, Intellect 10, Spell Power 20,
    Stamina 16): the Spirit line and the spell power line go, **Rare on Normal** (G7 A), now Intellect, Haste, Crit,
    Mastery (shape 42)
Not noted in the doc (HANDOFF section 10): the Attack Power Equips 9329 and 9140 and the empty slots on Vestments and
Warrior's Embrace; the six other rows carry no spell slot.

**Effects** (three items, `spells=` naming a spell of sunken_temple_effects.py, declared at the Heroic tier (66 Epic)
with `scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category
across its tiers, so no wearer can dual-wield two Blades of the Wretched or two Fists of the Damned, of any tiers: G26
A): Blade of the Wretched (Corruption rebuilt on potency), Fist of the Damned (Drain Life rebuilt on potency) and
Vial of Corrupted Blood (Equip: your attacks and damaging spells infect the target, G9 A). The two weapons drop their
stock slot (18088 and 18084) and take the rebuilt spell in its place, the Maraudon Gatorbite Axe and Razorfen Downs
Glutton's Cleaver way (`spells=` replaces the stock spells; the stock spells are never edited).

**Weapon-tier role cells.** Might of Hakkar (an Intellect caster one-hander, level 54) declares the 60-100 physical
cell (`CASTER_MAIN_HAND_MULT` 0.445) on every tier like the earlier caster one-handers below 60 (razorfen_downs_west.py
Coldbringer's Scepter, maraudon_list_c.py Charstone Dirk): a level below 60 would otherwise read the 1-59 cell on the
Normal tier and the 60-100 one from Heroic up, a step the ladder check refuses over 1.5x. The Blade (an Agility
sword), the Fist (a Strength mace), the Eater (an Agility axe), the Spire (a Spirit staff, the Razorfen Downs Femur
way) and the Maul (a Strength two-hand mace) keep the live role cells unless the bucket-step check demanded a declared
multiplier (the lib test pins the declared multipliers and the built weapon DPS, and the report compares them with the
stock rows). The relics read the single slot row (InventoryType 28) and carry no weapon fields.

**Normal weapon DPS floor (G5 A, user 2026-12-18).** A Normal weapon tier more than 10% under its stock DPS is lifted
to stock with `tier_extra_dps={"normal": f}`, paid from the stat budget, never above the item's own Heroic tier. See
the constants below; the report lists each weapon's built DPS per tier against stock.

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration, in the Sunken Temple, Molten Core and T1 raid designs and in
this stage's own 39 stock entries, not a crafted-set look, not a named boss drop of Molten Core (map 409) or Sunken
Temple (map 109) (live creature_loot_template and its references checked 2026-12-18); the visuals are unverified
offline): Libram of the Prophet's Sermon Libram of Wracking 28065, Bloodkeeper's Maul Thornstone Sledgehammer 1722,
Vial of Corrupted Blood Vial of Renewal 37560, Totem of the Soulflayer Totem of the Plains 25645. The relics are stock
relics of the same subclass (libram 7, totem 9; class 4, InventoryType 28), stats only, no Equip.

**Sockets** (the doc names none: designer question in the STG-LIST-B report; G24 A). The shared rule
(boss-rework-systems.md section 2): about one standalone armor piece or one-hand weapon per boss carries 1 from Heroic
up, on an add (the alters keep their stock shape); two-handers, trinkets, jewelry, shields, ranged weapons, relics and
the wand none. Both of this list's bosses have only weapons the rule excludes, relics or trinkets among their adds
(the Libram; the Maul, the Vial and the Totem), so this list carries **no socket**.
"""

from lib.dsl.items import Quality, equip_spell, item

from .ladders import VANILLA_DUNGEON
from .sunken_temple_effects import (
    blade_of_the_wretched_223106,
    fist_of_the_damned_223108,
    vial_of_corrupted_blood_223110,
)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every Normal tier is Rare (the stock rows are, but the 1% epic, which takes quality=RARE: G7 A)

# The Normal item level of a new item per fight (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the fight (live item_template 2026-12-18); required level is the item level - 5 (the DSL default).
# Change a fight's level here, one line.
JAMMALAN_OGOM = 55  # Vestments, Kilt and Gloves of the Atal'ai Prophet 55 (required 50); the Blade, Fist and Eater 54
# The Avatar's highest stock rows are the 1% epic's (55 / 50); G30 A reads the six Rare rows (54 / 49) instead.
AVATAR = 54  # Might of Hakkar, Sarong, Cape, Spire, Warrior's Embrace and Greaves 54 (required 49)

# Weapon-tier role cell (razorfen_downs_west.py, maraudon_list_c.py): a caster one-hander below level 60 would take the
# 1-59 cell on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses over 1.5x. The 60-100
# cell is declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 13 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
CASTER_MAIN_HAND_MULT = 0.445

# ---------------------------------------------------------------------------------------------------------------------
# Jammal'an the Prophet and Ogom the Wretched (stock item level 55 / 50 and 54 / 49; one new item 55 / 50)

# Cloth chest, was Intellect, Spirit and Crit rating: the Spirit line goes. Intellect, Crit, Versatility (shape 32).
item("sunk_vestments_of_the_atalai_prophet", base=10806, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Versatility")
# Cloth legs, was Spirit, Intellect and spell power: the Intellect line and the spell power line go (a Spirit piece
# now). Spirit, Haste, Mastery (shape 33).
item("sunk_kilt_of_the_atalai_prophet", base=10807, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Mastery")
# Cloth hands, was Spirit and spell power: both go (an Intellect piece now). Intellect, Cooldown Haste (shape 72).
item("sunk_gloves_of_the_atalai_prophet", base=10808, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="CDH (Solo)")
# One-hand sword, no stats and no Stamina today: gains Agility and Stamina. Agility, Haste, Proc Chance (shape 40).
# Chance on hit: corrupts the target (G11 A, G17 A, rebuilt on potency); the stock Corruption 18088 and the Attack Power
# Equip 9329 in slot 2 (absorbed) are dropped.
item("sunk_blade_of_the_wretched", base=10803, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Proc",
     spells=(equip_spell(blade_of_the_wretched_223106, scale="budget"),))
# One-hand mace, Strength today: no dead line. Strength, Haste, Mastery (shape 33). Chance on hit: drains the target's
# life (G11 A, G15 A, rebuilt on potency); the stock Drain Life 18084 is dropped.
item("sunk_fist_of_the_damned", base=10804, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Haste/Mastery",
     spells=(equip_spell(fist_of_the_damned_223108, scale="budget"),))
# One-hand axe, Stamina only today: gains Agility. Agility, Crit, Versatility (shape 32); Undead Slayer 18074 goes.
item("sunk_eater_of_the_dead", base=10805, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Versatility")
# Libram (a Strength relic: the paladin's Retribution relic), stats only: Strength, Crit, Cooldown Haste (shape 37). No
# Equip, no socket (relics carry none).
item("sunk_libram_of_the_prophets_sermon", name="Libram of the Prophet's Sermon", like=28065, ilvl=JAMMALAN_OGOM,
     quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# Avatar of Hakkar (stock item level 54 / 49, the 1% epic 55 / 50; three new items 54 / 49, G30 A)

# Caster one-hand mace, was Strength: the Strength line goes. Intellect, Crit, Cooldown Haste (shape 37); the 60-100
# physical cell on every tier.
item("sunk_might_of_hakkar", base=10838, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/CDH", budget_mult=CASTER_MAIN_HAND_MULT)
# Leather legs, was Spirit, Intellect and spell power: the Intellect line and the spell power line go. Spirit, Haste,
# Versatility (shape 35).
item("sunk_windscale_sarong", base=10842, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Versatility")
# Cloak, was Intellect and spell power: the spell power line goes. Intellect, Crit, Versatility (shape 32).
item("sunk_featherskin_cape", base=10843, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Versatility")
# Spirit staff, two-hand, was Spirit and spell power: the spell power line goes. Spirit, Versatility, Cooldown Haste
# (shape 74); the live role cell. No socket (two-handers carry none).
item("sunk_spire_of_hakkar", base=10844, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="CDH/Versatility")
# Plate chest, was Agility and Defense: both go (a Strength tank piece now). Strength, Dodge, Parry, Versatility (the
# new shape 112, G29 A).
item("sunk_warriors_embrace", base=10845, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Parry/Versatility")
# Mail feet, Agility with an Attack Power Equip (9140, absorbed into the budget). Agility, Crit, Versatility (shape 32).
item("sunk_bloodshot_greaves", base=10846, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Versatility")
# Cloth robe, the stock 1% epic (Rare on Normal, G7 A), was Spirit, Intellect and spell power: the Spirit line and the
# spell power line go. Intellect, Haste, Crit, Mastery (shape 42).
item("sunk_embrace_of_the_wind_serpent", base=12462, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Haste/Mastery")
# Two-hand mace: Strength, Haste, Versatility (shape 35). No socket (two-handers carry none).
item("sunk_bloodkeepers_maul", name="Bloodkeeper's Maul", like=1722, ilvl=AVATAR, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Haste/Versatility")
# Generic trinket, no primary: Crit, Proc Chance (shape 39). Equip: your attacks and damaging spells have a chance to
# infect the target with Corrupted Blood (G9 A). No socket (trinkets carry none).
item("sunk_vial_of_corrupted_blood", name="Vial of Corrupted Blood", like=37560, ilvl=AVATAR, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary=None, secondary="Crit/Proc", primary_share=0,
     spells=(equip_spell(vial_of_corrupted_blood_223110, scale="budget"),))
# Shaman relic (a totem), stats only: Intellect, Mastery, Cooldown Haste (shape 84). No Equip, no socket
# (relics carry none).
item("sunk_totem_of_the_soulflayer", name="Totem of the Soulflayer", like=25645, ilvl=AVATAR, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Mastery/CDH")
