"""
The Sunken Temple list A items (gear stage STG-LIST-A, after the Maraudon precedent maraudon_list_c.py): the 16 approved
list items of Dreamscythe, the Weaver, Morphaz and Hazzas and Atal'alarion (docs/dungeons/sunken-temple-rework.md ##
Loot, decisions 63 and 64; copied in docs/dungeons/dungeon-loot-vanilla.md "### Sunken Temple"; the gear HANDOFF
section 3.1). 11 are stock items (alters) and 5 are new. List B (Jammal'an and Ogom, the Avatar of Hakkar) and list C
(the Shade of Eranikus, the six Defenders, the Spawn of Hakkar) are the other two files. Out of scope here: every loot
table and loot mode (the dungeon build's loot work package: the three dragon fights splitting the stock shared
reference 35011, Atal'alarion's own lootid), the seven hard mode items (sunken_temple_hard_mode.py: the Shade's three
and Atal'alarion's four jewelry pieces), the list effects (sunken_temple_effects.py), the quest rewards. No set: the
tracker says "No sets".

Sunken Temple is a level 45-55 Finder dungeon (Dreamscythe, the Weaver, Morphaz and Hazzas are level 50, Atal'alarion
49), so Normal drops Rare at the item's own level, Heroic is 66 Epic with the Heroic flag, then the three empowered
steps (ladders.py `VANILLA_DUNGEON`). A stock entry is the ladder's Normal tier (`base=`) and keeps its stock level and
required level; all eleven are Rare and Bind on Pickup today, with no suffix, no set, no limit category, no resistance,
no Flags bit (live item_template read 2026-12-18; FlagsExtra 0, AllowableRace -1 and AllowableClass -1 on all eleven,
B28 checked: no faction or class bit). A new item takes its boss's highest stock item level (the Gnomeregan G1 B rule),
required level = item level - 5, `quality=RARE`, Bind on Pickup. One module constant per boss (below) is the item
level, one line to change.

Boss counts: Dreamscythe 4 (3 stock + 1 new), the Weaver 5 (3 + 2), Morphaz and Hazzas 4 (2 + 2), Atal'alarion 3 (3 +
0); 16 in all, 11 alters and 5 new items. Normal level of a new item: Dreamscythe 54 / 49 (his stock rows are 54 / 49,
53 / 48 and 53 / 48), the Weaver 54 / 49 (54 / 49, 53 / 48, 54 / 49), Morphaz and Hazzas 53 / 48 (both stock rows 53 /
48). Atal'alarion's stock rows are 51 / 46, 51 / 46 and 52 / 47; the doc gives him no add.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The ring carries secondaries only (`primary=None`, share 0). No new shape is needed in this
file: every combination of the table is live (Parry/Proc 77, Dodge/Versatility 87, Crit/CDH 37, Haste/CDH 38,
Haste/Versatility 35, Mastery/Versatility 36, Crit/Versatility 32, Crit/Mastery 30, Haste/Mastery 33, CDH/Versatility
74, Versatility (Solo) 28 and the Solo primaries). The two missing shapes of G29 (112, 113) belong to list B and C.

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; live item_template read
2026-12-18):
  - Smoldering Claw 12243 (Polearm, two-hand 54 / 49, delay 2900, 94.50-175.49 = 46.55 DPS, Strength 23, Stamina 14,
    Chance on hit Fireball 15662 at 1 proc a minute): Strength goes (an Agility piece now), now Agility, Versatility;
    **the stock Fireball slot goes and the rebuilt Fireball takes it** (below)
  - Firebreather 10797 (Sword, one-hand 53 / 48, delay 2200, 54-101 = 35.23 DPS, **no stat line at all, no Stamina**,
    Chance on hit Fireball 16413 at 1 proc a minute): gains Strength and Stamina (every item does), now Strength, Parry,
    Proc Chance (shape 77, a tank sword); **the stock slot goes and the rebuilt Fireball takes it**
  - Nightfall Drape 12465 (Cloak 53 / 48, Dodge 16, Stamina 8, no primary): gains Strength, keeps Dodge as a doc
    secondary, now Strength, Dodge, Versatility (shape 87)
  - Drakestone 10796 (Held in off-hand 54 / 49, RandomProperty 2080, Spell Power 22, Stamina 8): the Spell Power line
    goes, gains Intellect, now Intellect, Haste, Cooldown Haste (shape 38); `RandomProperty=0`
  - Dawnspire Cord 12466 (Cloth waist 53 / 48, Intellect 9, Spirit 5, Hit 8, Stamina 11): the Intellect and Hit lines
    go (a Spirit piece now), now Spirit, Haste, Versatility (shape 35)
  - Drakeclaw Band 10795 (Ring 54 / 49, RandomProperty 3486, Defense 16, Stamina 8): the Defense line goes (a ring takes
    secondaries only), now Mastery, Versatility (shape 36); `RandomProperty=0`
  - Drakefang Butcher 12463 (Sword, two-hand 53 / 48, delay 2700, 86.81-161.21 = 45.93 DPS, Strength 22, Stamina 14,
    Chance on hit Rend 14118 at 1 proc a minute): no dead line, now Strength, Crit, Mastery (shape 30); **the stock
    Rend slot goes and the rebuilt Rend takes it**
  - Bloodfire Talons 12464 (Leather hands 53 / 48, Spirit 7, Intellect 4, Spell Power 13, Stamina 11): the Spirit and
    Spell Power lines go (an Intellect piece now), now Intellect, Haste, Cooldown Haste (shape 38)
  - Atal'alarion's Tusk Ring 10798 (**Plate waist**, not a ring, 51 / 46, Strength 21, Stamina 10): no dead line, now
    Strength, Crit, Mastery (shape 30)
  - Headspike 10799 (Polearm, two-hand 51 / 46, delay 3000, 92.76-172.26 = 44.17 DPS, Strength 21, Stamina 14): no dead
    line, now Strength, Haste, Versatility (shape 35)
  - Darkwater Bracers 10800 (Leather wrist 52 / 47, RandomProperty 1079, Agility 16, Stamina 8): no dead line, now
    Agility, Haste, Mastery (shape 33); `RandomProperty=0`
`RandomProperty=0` is on the three rows of this list that carry one (the Uldaman and Razorfen Downs precedent: the shape
replaces the suffix; ten rows carry one in the whole gear stage, G31; held copies keep their rolled suffix id).

**Effects** (three items, `spells=` naming a spell of sunken_temple_effects.py, declared at the Heroic tier (66 Epic)
with `scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category
across its tiers, so no wearer can dual-wield two Firebreathers of any tiers, G26 A): Smoldering Claw (the Fireball
rebuilt on potency), Firebreather (its own Fireball family) and Drakefang Butcher (the Rend rebuilt). Each drops its
stock Chance on hit slot (15662, 16413, 14118) and takes the rebuilt spell in its place, the Maraudon Gatorbite Axe way
(`spells=` replaces the stock spells; the stock spells are never edited).

**Weapon-tier role cells.** No weapon declares a `budget_mult=`: the gun, the crossbow, the two-handers, the one-hand
sword and the fist weapon all keep the live role cells (the declaration resolves with no bucket-step warning; the lib
test pins the built DPS per tier). The thrown weapon declares `extra_dps=THROWN_BASELINE_DPS` (0.0, the Razorfen Kraul
way): the 60-100 thrown cell (+11% DPS) was fit on TBC thrown items that carry no stats, so the Heroic tier would spend
its budget on DPS. **No G5 lift is needed**: every stock weapon's Normal tier reads within 10% of its stock DPS
(Smoldering Claw 45.42 against 46.55, Firebreather 35.19 against 35.23, Drakefang Butcher 42.28 against 45.93,
Headspike 42.28 against 44.17); the Heroic tier reads 61.11, 48.0, 61.11 and 61.11.

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration, in this gear's own lists and the hard mode list, in the
Sunken Temple, Molten Core and T1 raid designs and in this stage's own 39 stock entries, not a crafted-set look, not
one of the two BWL ids on the T2 donor checklist, not a named boss drop of Molten Core (map 409; live
creature_loot_template and its references checked 2026-12-18); the visuals are unverified offline): Scalespitter
Burstshot Harquebus 13248 (a gun, level 56), Fatebinder's Knuckles Sporeling Claw 25538 (the only one-hand fist weapon
look no declaration owns; a level 94 look), Fatebinder's Needle Dusksteel Throwing Knife 25878, Wingbolt Repeater
Heartseeking Crossbow 13040, Idol of the Lucid Dream Idol of the Wild 28064 (the vanilla idols start at 57 and are all
taken, so a higher-level look; look only). The gun and the crossbow need no ammo (`ammo_type=NO_AMMO`,
ranged_weapons.py, hunter-rework Q3); the thrown weapon has no ammo (hunters cannot shoot it, ruling 40).

**Sockets** (the doc names none: designer question in the STAGE-STG-LIST-A report; G24 A). The shared rule
(boss-rework-systems.md section 2): about one standalone armor piece or one-hand weapon per boss carries 1 from Heroic
up, on an add; two-handers, trinkets, jewelry, relics, shields, held off-hands, ranged weapons, the thrown weapon and
the wand none. The HANDOFF default pick, **Fatebinder's Knuckles (red, +4 Crit), is dropped**: the one-hand fist at the
physical cell has too little budget left after the fixed socket cost and the +4 bonus, and the Heroic tier materializes
Strength 3, Crit 1, Versatility 2 against the Normal tier's 7, 3, 4 (a Heroic item weaker than its Normal one; without
the socket Heroic reads 8, 4, 4). Restoring it is one line (`sockets=(R,), socket_bonus=BONUS_CRIT_4` on the item)
should the designer want it. So no item of this list carries a socket: Dreamscythe's add is a gun, the Weaver's other
add is the thrown weapon, Morphaz and Hazzas' adds are a crossbow and a relic, and Atal'alarion has none.
"""

from lib.dsl.items import Quality, equip_spell, item

from .ladders import VANILLA_DUNGEON
from .sunken_temple_effects import drakefang_butcher_223104, firebreather_223102, smoldering_claw_223100

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# Bows, guns and crossbows need no ammo (source/world/ranged_weapons.py, hunter-rework Q3). An item() declaration owns
# its entry, so it sets the column itself; the minted tiers copy it.
NO_AMMO = 0

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-18); required level is the item level - 5 (the DSL default).
# Atal'alarion has no new item. Change a boss's level here, one line.
DREAMSCYTHE = 54       # Smoldering Claw 54 / 49, Firebreather and Nightfall Drape 53 / 48
WEAVER = 54            # Drakestone and Drakeclaw Band 54 / 49, Dawnspire Cord 53 / 48
MORPHAZ_HAZZAS = 53    # Drakefang Butcher and Bloodfire Talons 53 / 48

# Thrown weapons (blackrock_spire.py fix pass): the 60-100 thrown cell (+11% DPS) was fit on TBC thrown items that carry
# no stats, so the Heroic tier spent its budget on DPS. The vanilla thrown cell keeps the baseline DPS: extra_dps=0.
THROWN_BASELINE_DPS = 0.0

# ---------------------------------------------------------------------------------------------------------------------
# Dreamscythe (stock item level 54 / 49; one new item 54 / 49)

# Polearm, two-hand, was Strength: Agility, Versatility. Chance on hit: hurls a fiery ball at the enemy and burns it
# (G11 A, G16 A, rebuilt on potency); the stock Fireball 15662 is dropped.
item("sunk_smoldering_claw", base=12243, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Versatility (Solo)",
     spells=(equip_spell(smoldering_claw_223100, scale="budget"),))
# One-hand sword, no stat line today: Strength, Parry, Proc Chance (shape 77; it gains Stamina too). A tank sword.
# Chance on hit: its own Fireball family (G11 A, G16 A); the stock Fireball 16413 is dropped.
item("sunk_firebreather", base=10797, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Parry/Proc",
     spells=(equip_spell(firebreather_223102, scale="budget"),))
# Cloak, Dodge only today: gains Strength, keeps Dodge as the doc's secondary. Strength, Dodge, Versatility (shape 87).
item("sunk_nightfall_drape", base=12465, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Versatility")
# Gun (ranged 26), no ammo, no socket: Agility, Crit, Cooldown Haste (shape 37).
item("sunk_scalespitter", name="Scalespitter", like=13248, ilvl=DREAMSCYTHE, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/CDH", ammo_type=NO_AMMO)

# ---------------------------------------------------------------------------------------------------------------------
# The Weaver (stock item level 54 / 49; two new items 54 / 49)

# Held in off-hand, was Spell Power: the Spell Power line goes. Intellect, Haste, Cooldown Haste (shape 38). No random
# property any more.
item("sunk_drakestone", base=10796, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/CDH")
# Cloth waist, was Intellect, Spirit and Hit: the Intellect and Hit lines go (a Spirit piece now). Spirit, Haste,
# Versatility (shape 35).
item("sunk_dawnspire_cord", base=12466, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Versatility")
# A ring, was Defense: the Defense line goes, secondaries only (Mastery, Versatility; shape 36). No random property any
# more.
item("sunk_drakeclaw_band", base=10795, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Mastery/Versatility", primary_share=0)
# Fist weapon, one-hand: Strength, Crit, Versatility. No socket (see the module docstring: the socket leaves the Heroic
# tier below the Normal one).
item("sunk_fatebinders_knuckles", name="Fatebinder's Knuckles", like=25538, ilvl=WEAVER, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Versatility")
# The thrown weapon: Agility, Versatility; baseline DPS on every tier (above); no ammo, no socket (hunters cannot shoot
# it, ruling 40).
item("sunk_fatebinders_needle", name="Fatebinder's Needle", like=25878, ilvl=WEAVER, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Versatility (Solo)",
     extra_dps=THROWN_BASELINE_DPS)

# ---------------------------------------------------------------------------------------------------------------------
# Morphaz and Hazzas (stock item level 53 / 48; two new items 53 / 48)

# Sword, two-hand, no dead line: Strength, Crit, Mastery (shape 30). Chance on hit: wounds the target, causing it to
# bleed (G11 A, rebuilt on potency); the stock Rend 14118 is dropped.
item("sunk_drakefang_butcher", base=12463, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Mastery",
     spells=(equip_spell(drakefang_butcher_223104, scale="budget"),))
# Leather hands, was Spirit, Intellect and Spell Power: the Spirit and Spell Power lines go. Intellect, Haste, Cooldown
# Haste (shape 38).
item("sunk_bloodfire_talons", base=12464, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/CDH")
# Crossbow (ranged 26), no ammo, no socket: Agility, Versatility, Mastery (shape 36).
item("sunk_wingbolt_repeater", name="Wingbolt Repeater", like=13040, ilvl=MORPHAZ_HAZZAS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Mastery/Versatility", ammo_type=NO_AMMO)
# The Intellect idol (stats only, no Equip): Intellect, Cooldown Haste, Versatility (shape 74).
item("sunk_idol_of_the_lucid_dream", name="Idol of the Lucid Dream", like=28064, ilvl=MORPHAZ_HAZZAS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="CDH/Versatility")

# ---------------------------------------------------------------------------------------------------------------------
# Atal'alarion (stock item level 51-52 / 46-47; no new item: three alters)

# Plate waist (not a ring, despite the name), no dead line: Strength, Crit, Mastery (shape 30).
item("sunk_atalalarions_tusk_ring", base=10798, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Mastery")
# Polearm, two-hand, no dead line: Strength, Haste, Versatility (shape 35).
item("sunk_headspike", base=10799, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Haste/Versatility")
# Leather wrist, Agility today: no dead line. Agility, Haste, Mastery (shape 33). No random property any more.
item("sunk_darkwater_bracers", base=10800, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Mastery")
