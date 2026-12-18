"""
The Sunken Temple list C items (gear stage STG-LIST-C, after the Maraudon precedent maraudon_list_c.py): the 18 approved
list items of the Shade of Eranikus, the six Defenders of the pit and the Spawn of Hakkar, the rare
(docs/dungeons/sunken-temple-rework.md ## Loot "### Loot list", decisions 63 and 64; copied in
docs/dungeons/dungeon-loot-vanilla.md "### Sunken Temple"; the gear HANDOFF section 3.3). 15 are stock items (alters)
and 3 are new. List A (Dreamscythe, Weaver, Morphaz and Hazzas, Atal'alarion) and list B (Jammal'an and Ogom, the Avatar
of Hakkar) are the other two files. Out of scope here: every loot table and loot mode (the dungeon build's loot work
package: each fight's group on its lootid, the Shade's two picks and the stock shared reference 35013, the Defenders'
shared reference 35010, the Spawn's world-drop rows), the hard mode items (sunken_temple_hard_mode.py), the list effects
(sunken_temple_effects.py), the quest rewards. No set: the tracker says "No sets".

Sunken Temple is a level 45-55 Finder dungeon (the Shade is level 50, the Defenders 49, the Spawn of Hakkar 49 rank 2),
so Normal drops Rare at the item's own level, Heroic is 66 Epic with the Heroic flag, then the three empowered steps
(ladders.py `VANILLA_DUNGEON`). A stock entry is the ladder's Normal tier (`base=`) and keeps its stock level and
required level. Live item_template read 2026-12-18: all 15 are Bind on Pickup with no set, no limit category, no
resistance, **FlagsExtra 0, AllowableRace -1 and AllowableClass -1** (B28 checked: no faction or class bit); 14 are Rare
and Dragon's Call 10847 is a stock **Epic** (G7 A: Rare on Normal, `quality=RARE`, the Blackrock Spire precedent; Heroic
up is Epic as for every item). **RandomProperty is set on seven rows** (Atal'ai Spaulders 1163, Breastplate 512,
Leggings 573, Boots 846, Gloves 722, Girdle 951 and Dire Nail 5315): each takes `RandomProperty=0` (the Uldaman and
Razorfen Downs precedent: the shape replaces the suffix; G31 A). Dire Nail's stock Flags 524288 (unique-equipped) stays
(G26 A). A new item takes its boss's highest stock item level (the Gnomeregan G1 B rule), required level = item level -
5, `quality=RARE`, Bind on Pickup. One module constant per boss (below) is the item level, one line to change.

Boss counts: the Shade 8 (7 stock + 1 new), the six Defenders 8 (6 stock + 2 new), the Spawn of Hakkar 2 (2 stock, no
add); 18 in all, 15 alters and 3 new items. Normal level of a new item: the Shade 56 / 51 (**G30 A**: the stock rows the
Rare list reads are 56 / 50, the 1% epic Dragon's Call 57 / 52 is not the boss's highest), the Defenders 52 / 47 (their
six stock rows are 52 / 47: no question).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The neck and the Shed Scale of the Dreamer carry secondaries only (`primary=None`, share 0; the
doc's Dragon's Eye keeps no Spirit, a neck takes secondaries only). **One shape is missing today (G29 A)**: Dragon's
Call is Strength with Haste, Versatility and Proc Chance, and no live shape holds that trio; the integration work
package adds it as shape 113 (`Haste/Versatility/Proc`, kind 1, Even, stats Haste 36, Versatility 23, Proc 33, no rule)
in rev_sunken_temple_gear_shapes.sql; until then that one declaration is unresolvable and `generate.py --check --only
items` names it (the Razorfen Downs shape 111 precedent). Every other combination of the table is live (Haste/Proc 40,
Versatility (Solo) 28, Haste/Versatility 35, Crit/CDH 37, Mastery/Versatility 36, Haste (Solo) 26, Crit/Haste 29,
Crit/Versatility 32, Haste/Mastery 33, Mastery (Solo) 27, Crit/CDH 37, Haste/CDH 38, Dodge/Mastery/Versatility 111,
Dodge/Parry/Mastery 100, Dodge/Versatility (Any) 98 and the Solo primaries).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; no set and no limit category;
live item_template read 2026-12-18):
  - Dire Nail 10828 (Dagger, one-hand 56 / 50, delay 1500, 38-72 Physical = 36.67 DPS, Flags 524288, a random property
    5315, Stamina 5, **no primary**): `RandomProperty=0`, gains Agility, now Agility, Haste, Proc Chance (shape 40); the
    stock unique-equipped flag stays
  - The Dragon's Eye 10829 (Neck 56 / 50, Spirit 8, Spell Power 10, Stamina 8): the Spirit and spell power lines go (a
    neck takes secondaries only), now Haste, Versatility (shape 35)
  - Horns of Eranikus 10833 (Mail head 56 / 50, Intellect 31, Stamina 14, Equip 21628 +mana per 5 sec): the Equip folds
    into the budget (`absorbed_spell_slots`, the default; the stock spell is shared and never edited), now Intellect,
    Crit, Cooldown Haste (shape 37)
  - Crest of Supremacy 10835 (Shield 56 / 50, armor 1930, block 35, Intellect 11, Stamina 8, Equip 21362 +mana per 5 sec
    with a 90 s item cooldown): the Equip folds into the budget, now Intellect, Versatility, Mastery (shape 36)
  - Rod of Corrosion 10836 (Wand 56 / 50, InventoryType 26, delay 1300, 48.02-89.18 Nature = 52.77 DPS, Stamina 8 and a
    crit line of value 0): the dead crit line goes, gains Intellect, now Intellect, Haste (Haste (Solo), shape 26); the
    Nature damage type stays (the Noxious Shooter precedent); the Normal tier is lifted toward the stock DPS (G5 A,
    see the weapon paragraph)
  - Tooth of Eranikus 10837 (Axe, one-hand 56 / 50, delay 2400, 62.29-115.69 Physical = 37.08 DPS, Strength 7, Hit 11,
    Stamina 8): the Hit line goes (dead), now Strength, Crit, Haste (shape 29)
  - Dragon's Call 10847 (Sword, one-hand 57 / 52 Epic, delay 2500, 72-135 Physical = 41.40 DPS, **no stat line at all,
    no Stamina**, Chance on hit 13049 Dragon's Call at 0.8 procs a minute): lowered to Rare on Normal (`quality=RARE`),
    gains Strength and Stamina, now Strength, Haste, Versatility, Proc Chance (the new shape 113); **the stock Dragon's
    Call slot goes and the rebuilt whelp takes it** (below)
  - Atal'ai Spaulders 10783 (Leather shoulder 52 / 47, no stat line, a random property 1163): `RandomProperty=0`, gains
    Agility, now Agility, Crit, Versatility (shape 32)
  - Atal'ai Breastplate 10784 (Mail chest 52 / 47, no stat line, a random property 512, Equip 9332 +attack power):
    `RandomProperty=0`, the Equip folds into the budget, gains Agility, now Agility, Haste, Mastery (shape 33)
  - Atal'ai Leggings 10785 (Leather legs 52 / 47, Stamina 17, a random property 573): `RandomProperty=0`, gains Agility,
    now Agility, Mastery (Mastery (Solo))
  - Atal'ai Boots 10786 (Mail feet 52 / 47, Stamina 11, a random property 846): `RandomProperty=0`, gains Intellect (a
    Mail Intellect piece), now Intellect, Haste, Versatility (shape 35)
  - Atal'ai Gloves 10787 (Cloth hands 52 / 47, Spell Power 26, Stamina 11, a random property 722): `RandomProperty=0`,
    the spell power line goes, gains Spirit, now Spirit, Crit, Cooldown Haste (shape 37)
  - Atal'ai Girdle 10788 (Plate waist 52 / 47, Stamina 11, a random property 951): `RandomProperty=0`, gains Strength,
    now Strength, Dodge, Parry, Mastery (shape 100, a Plate Tank piece)
  - Slitherscale Boots 10801 (Leather feet 52 / 47, Intellect 7, Spell Power 18, Stamina 11, Equip 18379 +mana per 5
    sec): the spell power line goes and the Equip folds into the budget, now Intellect, Versatility
  - Wingveil Cloak 10802 (Cloak 52 / 47, Spirit 9, Spell Power 8, Stamina 8): the spell power line goes, now Spirit,
    Haste

Atal'alarion's Tusk Ring is list A's (a Plate waist, not a ring). The empty spell slots (trigger 1, spell 0) on Tooth of
Eranikus are harmless (the alter writes its own slots).

**Effects** (two items, `spells=` naming a spell of sunken_temple_effects.py, declared at the Heroic tier (66 Epic) with
`scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category across
its tiers): Dragon's Call (Chance on hit: calls an Emerald Dragon Whelp that breathes on your target, G11 A, G13 A; the
stock slot 13049 goes and the rebuilt spell takes it, the Maraudon Scepter way) and Shed Scale of the Dreamer (a tank
Use: a flat-per-item-level absorb for 10 sec, 2 min, positive with an APPLY_AURA effect so bots press it, G10 A). The
stock Equips (21628, 21362, 9332, 18379) are not kept: the list asks stats only, so each folds into the budget.

**Weapon-tier role cells.** No Intellect one-hander is on this list, so no `CASTER_MAIN_HAND_MULT` is declared; Dire
Nail (an Agility dagger), Tooth of Eranikus (a Strength axe) and Dragon's Call (a Strength sword) keep the live
physical role cells, the Rod of Corrosion the wand cell and Crest of Supremacy the shield cell. The lib test pins the
built weapon DPS per tier and the G5 lift (the Rod of Corrosion's Normal tier only: the wand cell reads 36.96 against
the stock 52.77, so `tier_extra_dps` lifts it to 45.50, a hair under its Heroic tier's 45.71, the cap; the
other three weapons are within 10% of stock); the report compares them with the stock rows.

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration and in this gear's own lists and hard mode list, not a
crafted-set look, not a stock boss drop of Sunken Temple or Molten Core, not one of this stage's own 39 stock entries,
not named in the Sunken Temple, Molten Core or T1 raid designs and not one of the two BWL ids on the T2 donor checklist;
the visuals are unverified offline): Shed Scale of the Dreamer Fury of the Crimson Drake 37562 (a scale icon, display
22639), Atal'ai Warden's Gauntlets Plated Fist of Hakoo 13071, Atal'ai Warden's Hide Belt Serpentine Sash 13118.

**Sockets** (the doc names none: designer questions in the STG-LIST-C report; G24 A). The shared rule
(boss-rework-systems.md section 2): about one standalone armor piece or one-hand weapon per boss carries 1 from Heroic
up, on an add (the alters keep their stock shape); two-handers, trinkets, jewelry, shields, ranged weapons, the wand and
relics none; the first socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating
(2874 Crit, 3267 Haste, 2871 Dodge), by the item's first secondary (Mastery and Cooldown Haste take Haste; Versatility
and Proc Chance take Crit; Parry takes Dodge). Picks, on an add:

    The Defenders  Atal'ai Warden's Gauntlets (Plate Intellect hands)  red  +4 Haste
                   (Atal'ai Warden's Hide Belt, the Leather Tank waist, carries none: G24 B would add a blue one)
    The Shade, the Spawn of Hakkar: none (the Shade's one add is a trinket, the Spawn has no add)
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .ladders import VANILLA_DUNGEON
from .sunken_temple_effects import dragons_call_223112, shed_scale_of_the_dreamer_223116

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_HASTE_4 = 3267

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already; Dragon's Call is lowered to it)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-18); required level is the item level - 5 (the DSL default).
# The Spawn of Hakkar has no add. Change a boss's level here, one line.
SHADE = 56       # six stock rows 56 / 50 (G30 A: Dragon's Call, the 1% epic 57 / 52, is not read)
DEFENDERS = 52   # all six stock rows 52 / 47
SPAWN = 52       # Slitherscale Boots and Wingveil Cloak 52 / 47 (no add: kept for the record)

ROD_NORMAL_DPS = -0.015

EXTRA_STAMINA = 0.25  # "extra Stamina" on a tank piece: a quarter more than the tier's baseline

R = Socket.RED

# ---------------------------------------------------------------------------------------------------------------------
# Shade of Eranikus (stock item level 56 / 50; one new item 56 / 51)

# One-hand dagger, no primary today: Agility, Haste, Proc Chance (shape 40); the random property goes. The stock
# unique-equipped flag stays (G26 A).
item("sunk_dire_nail", base=10828, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Proc")
# A neck, was Spirit and Spell Power: both go; secondaries only (Haste, Versatility).
item("sunk_the_dragons_eye", base=10829, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Haste/Versatility", primary_share=0)
# Mail head, was Intellect with a mana per 5 Equip (21628, absorbed): Intellect, Crit, Cooldown Haste.
item("sunk_horns_of_eranikus", base=10833, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/CDH")
# Shield, was Intellect with a mana per 5 Equip (21362, absorbed): Intellect, Versatility, Mastery.
item("sunk_crest_of_supremacy", base=10835, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Mastery/Versatility")
# Wand (Nature), a dead crit line (0) goes and it gains Intellect: Intellect, Haste. The Nature damage stays.
item("sunk_rod_of_corrosion", base=10836, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste (Solo)", tier_extra_dps={"normal": ROD_NORMAL_DPS})
# One-hand axe, was Strength and Hit: the Hit line goes. Strength, Crit, Haste.
item("sunk_tooth_of_eranikus", base=10837, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Haste")
# One-hand sword, a stock Epic with no stat line and no Stamina: lowered to Rare on Normal (G7 A), Strength, Haste,
# Versatility, Proc Chance (the new shape 113, G29 A). Chance on hit: calls an Emerald Dragon Whelp that breathes on
# your target (G11 A, G13 A, rebuilt on potency); the stock whelp 13049 is dropped.
item("sunk_dragons_call", base=10847, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Haste/Versatility/Proc",
     spells=(equip_spell(dragons_call_223112, scale="budget"),))
# Tank trinket, no primary: Dodge, Versatility (the rule-free "Any" pair, the Ringside Bell precedent). Use: sheds a
# scale that absorbs damage for 10 sec, 2 min cooldown (G10 A). A scale look. No socket (trinkets carry none).
item("sunk_shed_scale_of_the_dreamer", name="Shed Scale of the Dreamer", like=37562, ilvl=SHADE, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary=None, secondary="Dodge/Versatility (Any)", primary_share=0,
     spells=(use_spell(shed_scale_of_the_dreamer_223116, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# The six Defenders (stock item level 52 / 47; two new items 52 / 47)

# Leather shoulder, no stat line today: Agility, Crit, Versatility (shape 32); the random property goes.
item("sunk_atalai_spaulders", base=10783, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Versatility")
# Mail chest, no stat line and an attack power Equip (9332, absorbed): Agility, Haste, Mastery; the random property
# goes.
item("sunk_atalai_breastplate", base=10784, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Mastery")
# Leather legs, Stamina only today: Agility, Mastery; the random property goes.
item("sunk_atalai_leggings", base=10785, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery (Solo)")
# Mail feet, Stamina only today: Intellect (a Mail Intellect piece), Haste, Versatility; the random property goes.
item("sunk_atalai_boots", base=10786, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Versatility")
# Cloth hands, was Spell Power: the spell power line goes. Spirit, Crit, Cooldown Haste; the random property goes.
item("sunk_atalai_gloves", base=10787, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/CDH")
# Plate Intellect hands: Intellect, Haste, Cooldown Haste; one red socket, Haste bonus (G24 A).
item("sunk_atalai_wardens_gauntlets", name="Atal'ai Warden's Gauntlets", like=13071, ilvl=DEFENDERS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/CDH",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Leather Tank waist: Agility, Dodge, Versatility, Mastery (shape 111), extra Stamina. No socket (G24 A).
item("sunk_atalai_wardens_hide_belt", name="Atal'ai Warden's Hide Belt", like=13118, ilvl=DEFENDERS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Dodge/Mastery/Versatility",
     extra_stamina=EXTRA_STAMINA)
# Plate Tank waist, Stamina only today: Strength, Dodge, Parry, Mastery (shape 100); the random property goes.
item("sunk_atalai_girdle", base=10788, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Parry/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# Spawn of Hakkar, the rare (stock item level 52 / 47; no new item)

# Leather feet, was Intellect, Spell Power and a mana per 5 Equip (18379, absorbed): Intellect, Versatility.
item("sunk_slitherscale_boots", base=10801, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Versatility (Solo)")
# Cloak, was Spirit and Spell Power: the spell power line goes. Spirit, Haste.
item("sunk_wingveil_cloak", base=10802, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste (Solo)")
