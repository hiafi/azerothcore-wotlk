"""
The Razorfen Downs south arm list items (gear stage RFDG-LIST-S, after the Blackfathom Deeps and Razorfen Kraul
precedents): the 16 approved list items of The Idol (Plaguemaw the Rotting), Tuten'kash and Mordresh Fire Eye, the
dungeon's south arm (docs/dungeons/razorfen-downs-rework.md ## Loot, ruling 29; copied in
docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Downs"; the gear HANDOFF section 3.1). 8 are stock items (alters)
and 8 are new. The west arm (Glutton, Ragglesnout, Amnennar) is LIST-W's file (razorfen_downs_west.py). Out of scope
here: every loot table and loot mode (the dungeon build's loot work package: each boss's group on its lootid, The
Idol's list on Plaguemaw the Rotting 7356), the hard mode items (razorfen_downs_hard_mode.py), the list effects
(razorfen_downs_effects.py), the quest rewards and Lady Falther'ess. No set: the tracker says "No sets".

Razorfen Downs is a level 32-42 Finder dungeon (every boss level 37), so Normal drops Rare at the item's own level,
Heroic is 66 Epic with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry
is the ladder's Normal tier (`base=`) and keeps its stock level and required level; all eight are Rare and Bind on
Pickup today, with no suffix, no set and no Flags bit (live item_template read 2026-12-12; FlagsExtra 0 and
AllowableRace -1 on all eight, B28 checked: no faction bit). A new item takes its boss's highest stock item level (the
Gnomeregan G1 B rule, ruled for Dire Maul as G1 A, for Mutanus as Wailing Caverns G1 A, for Charlga as Razorfen Kraul
and again for Blackfathom Deeps), required level = item level - 5, `quality=RARE`, Bind on Pickup. Every boss of this
arm has a stock item, so the Blackfathom Deeps G1 (a boss with none) does not arise. One module constant per boss
(below) is the item level, one line to change.

Boss counts: The Idol 6 (2 stock + 4 new), Tuten'kash 5 (3 + 2), Mordresh Fire Eye 5 (3 + 2); 16 in all, 8 alters and
8 new items. Normal level of a new item: The Idol 40 / 35 (Plaguerot Sprig 40 / 35, Swine Fists 39 / 34), Tuten'kash
42 / 37 (the stock Carapace, Cape and Gloves are 42 with required 40 / 35 / 37), Mordresh Fire Eye 41 / 36.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The neck and the ring carry secondaries only (`primary=None`, share 0). **One shape is missing
today**: Carapace of Tuten'kash is Strength with Dodge, Mastery and Versatility, and no live shape holds that trio.
The integration work package adds it as shape 111 (`Dodge/Mastery/Versatility`, kind 1, Even, stats Dodge, Mastery,
Versatility, no rule) in rev_razorfen_downs_gear_shapes.sql; until then that one declaration is unresolvable and
`generate.py --check --only items` names it. Every other combination of the table is live (Dodge/Versatility 87,
Versatility (Solo) 28, Crit/CDH 37, CDH/Versatility 74, Haste/Versatility 35, Haste/CDH 38, Mastery/CDH 84,
Crit/Versatility 32, Mastery/Versatility 36, Crit/Mastery 30 and the Solo primaries).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; no suffix, no set and no limit
category; live item_template read 2026-12-12):
  - Swine Fists 10760 (Leather hands 39 / 34, Strength 7, Agility 7, Stamina 9): the Strength line goes (a Leather Tank
    piece now), now Agility, Dodge, Versatility (shape 87)
  - Plaguerot Sprig 10766 (Wand 40 / 35, InventoryType 26, delay 1600, 40.24-74.73 Nature, Stamina 7, **mage only**,
    AllowableClass 128): the stock spell power line (value 0) goes, now Spirit, Versatility; **`AllowableClass=-1`**
    (G7 A, the Dire Maul Pimgib's Collar precedent: a Spirit healer wand must reach priests and druids); the Nature
    damage stays; the Normal tier keeps the stock DPS 35.93 (LS-Q1, user 2026-12-12: `tier_extra_dps=`, Normal only)
  - Carapace of Tuten'kash 10775 (Plate chest 42 / 40, Strength 11, Agility 9, Stamina 13): the Agility line goes (a
    Plate Tank piece now), now Strength, Dodge, Mastery, Versatility (the new shape 111)
  - Silky Spider Cape 10776 (Cloak 42 / 35, Spirit 11, Stamina 7): no dead line, now Spirit, Haste, Cooldown Haste
  - Arachnid Gloves 10777 (Leather hands 42 / 37, no stat line at all, a random property 739 and Nature resistance 10):
    **`RandomProperty=0`** (the Uldaman and Gnomeregan precedent: the shape replaces the suffix) and
    **`nature_res=0`** (the Gnomeregan precedent), now Agility, Mastery, Cooldown Haste (neither is noted in the doc,
    HANDOFF section 10)
  - Glowing Eye of Mordresh 10769 (Neck 41 / 36, Crit rating 8, Spell Power 4, Stamina 7): the spell power and crit
    rating lines go (a neck takes the shape's secondaries only: the crit line is not noted in the doc), now Versatility,
    Cooldown Haste (shape 74)
  - Mordresh's Lifeless Skull 10770 (Held in off-hand 41 / 36, Spell Power 15, Stamina 7): the spell power line goes,
    now Intellect, Crit, Cooldown Haste (shape 37)
  - Deathmage Sash 10771 (Cloth waist 41 / 36, Intellect 7, Spell Power 9, Stamina 9): the spell power line goes, now
    Intellect, Haste, Versatility (shape 35)

**Effects** (one item, `spells=` naming a spell of razorfen_downs_effects.py, declared at the Heroic tier (66 Epic)
with `scale="budget"`; it pays the 0.7 effect discount on every tier and shares one unique-equipped limit category
across its tiers): Cinder of the Quenched Idol (Equip: your melee and ranged hits may spit a gout of flame at the
target for Fire damage, G10 A). No stock slot in this arm: none of the eight alters carries a spell slot today.

**Weapon-tier role cells.** The Tenderizer (an Agility two-hand mace), the Sprig (a Spirit wand) and the Skull (an
Intellect held-in-off-hand piece) keep the live role cells; the bucket-step check passed them (the lib test pins the
declared multipliers and the built weapon DPS). One lift (LS-Q1, ruled by the user 2026-12-12): the Sprig's Normal
tier takes the stock DPS 35.93 instead of the cell's 26.96 (`tier_extra_dps={"normal": SPRIG_NORMAL_DPS}`, paid from
its stat budget); Heroic and the empowered tiers keep the wand cell (45.71 at Heroic).

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration and in this gear's own lists, not a crafted-set look, not a
stock boss drop of Maraudon or Sunken Temple, not one of the dungeon's 18 stock entries, not named in the Razorfen
Downs, Maraudon or T1 raid designs and not one of the two BWL ids on the T2 donor checklist; the visuals are
unverified offline): The Chef's Tenderizer Stone Hammer 15260, Ovenkeeper's Legplates Revenant Leggings 10133, Captain's
Command Grips Captain's Gauntlets 7489, Cinder of the Quenched Idol Figurine - Ruby Serpent 21769, Strandwalker
Slippers Silksand Boots 14418, Strand-wound Band Band of Thorns 5007, Flockburner Pauldrons Demonheart Spaulders 18320,
Skullpile Shoulderguards Alabaster Plate Pauldrons 8319. No plate donor below item level 40 exists in vanilla, so the
two plate looks are level 52-55 items (look only).

**Weapons.** The two-hand mace takes its speed from its donor (3.0 s); Plaguerot Sprig keeps its stock 1.6 s.

**Sockets** (the doc names none: designer questions in the STAGE-RFDG-LIST-S report). The shared rule
(boss-rework-systems.md section 2; blackfathom_deeps_depths.py): about one standalone armor piece or one-hand weapon per
boss carries 1 from Heroic up; two-handers, trinkets, jewelry, shields, ranged weapons and the wand none; the first
socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating (2874 Crit, 3267 Haste,
2871 Dodge), by the item's first secondary (Mastery and Cooldown Haste take Haste; Versatility takes Crit). Picks, one
per boss (G14 A):

    The Idol (Plaguemaw)  Captain's Command Grips (Mail Agility hands)      red    +4 Haste
    Tuten'kash            Strandwalker Slippers (Cloth Spirit feet)          red    +4 Crit
    Mordresh Fire Eye     Flockburner Pauldrons (Mail Intellect shoulder)    red    +4 Crit
"""

from lib.dsl.items import Quality, Socket, equip_spell, item

from .ladders import VANILLA_DUNGEON
from .razorfen_downs_effects import cinder_of_the_quenched_idol_218860

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-12); required level is the item level - 5 (the DSL default).
# Change a boss's level here, one line.
THE_IDOL = 40   # Plaguerot Sprig 40 / 35 (Swine Fists 39 / 34)
TUTENKASH = 42  # Carapace, Silky Spider Cape and Arachnid Gloves 42 (required 40 / 35 / 37)
MORDRESH = 41   # Glowing Eye, Lifeless Skull and Deathmage Sash 41 / 36

R = Socket.RED

# Plaguerot Sprig's Normal DPS fraction (LS-Q1, ruled by the user 2026-12-12): the caster wand cell cuts the item level
# 40 Rare baseline (33.70) by 20% to 26.96, a quarter under the stock 10766 (40.24-74.73 at 1.6 s = 35.93). +6.63% of
# the baseline is the stock 35.93, on the Normal tier alone; the DPS is paid from the stat budget (extra_dps= rules).
SPRIG_NORMAL_DPS = 0.0663

# ---------------------------------------------------------------------------------------------------------------------
# The Idol: Plaguemaw the Rotting (stock item level 40 / 35; four new items 40 / 35)

# Leather hands, was Strength and Agility: the Strength line goes (a Leather Tank piece). Agility, Dodge, Versatility.
item("rfd_swine_fists", base=10760, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Dodge/Versatility")
# Wand (Nature), mage only today: AllowableClass -1 (G7 A). The spell power line (0) goes. Spirit, Versatility. Normal
# lifted to the stock DPS (LS-Q1, user 2026-12-12); Heroic and up keep the wand cell.
item("rfd_plaguerot_sprig", base=10766, AllowableClass=-1, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Versatility (Solo)", tier_extra_dps={"normal": SPRIG_NORMAL_DPS})
# Two-hand mace, the wave's first Agility two-hander: Agility, Crit, Cooldown Haste. No socket (two-handers carry none).
item("rfd_the_chefs_tenderizer", name="The Chef's Tenderizer", like=15260, ilvl=THE_IDOL, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/CDH")
# Plate Intellect legs: Intellect, Versatility, Cooldown Haste (shape 74).
item("rfd_ovenkeepers_legplates", name="Ovenkeeper's Legplates", like=10133, ilvl=THE_IDOL, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="CDH/Versatility")
# Mail hands: Agility, Haste, Versatility; one red socket, Haste bonus.
item("rfd_captains_command_grips", name="Captain's Command Grips", like=7489, ilvl=THE_IDOL, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste/Versatility",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Agility trinket: Agility, Versatility. Equip: your melee and ranged hits may spit a gout of flame at the target for
# Fire damage (G10 A). No socket (trinkets carry none).
item("rfd_cinder_of_the_quenched_idol", name="Cinder of the Quenched Idol", like=21769, ilvl=THE_IDOL,
     quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Versatility (Solo)",
     spells=(equip_spell(cinder_of_the_quenched_idol_218860, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Tuten'kash (stock item level 42 / 35-40; two new items 42 / 37)

# Plate chest, was Strength and Agility: the Agility line goes (a Plate Tank piece). Strength, Dodge, Mastery,
# Versatility: the new shape 111 (Dodge/Mastery/Versatility), added by the integration work package (module docstring).
item("rfd_carapace_of_tutenkash", base=10775, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Mastery/Versatility")
# Cloak, Spirit today: no dead line. Spirit, Haste, Cooldown Haste.
item("rfd_silky_spider_cape", base=10776, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/CDH")
# Leather hands, no stat line today (a random suffix and Nature resistance only): RandomProperty and Nature resistance
# go. Agility, Mastery, Cooldown Haste (shape 84).
item("rfd_arachnid_gloves", base=10777, RandomProperty=0, nature_res=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery/CDH")
# Cloth feet, a Spirit healer piece: Spirit, Crit, Versatility; one red socket, Crit bonus.
item("rfd_strandwalker_slippers", name="Strandwalker Slippers", like=14418, ilvl=TUTENKASH, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Crit/Versatility",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# A ring: secondaries only (Versatility, Mastery; the catalog's pair is Mastery/Versatility, shape 36).
item("rfd_strandwound_band", name="Strand-wound Band", like=5007, ilvl=TUTENKASH, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Mastery/Versatility", primary_share=0)

# ---------------------------------------------------------------------------------------------------------------------
# Mordresh Fire Eye (stock item level 41 / 36; two new items 41 / 36)

# A neck: the spell power and crit rating lines go; secondaries only (Versatility, Cooldown Haste).
item("rfd_glowing_eye_of_mordresh", base=10769, ladder=VANILLA_DUNGEON,
     primary=None, secondary="CDH/Versatility", primary_share=0)
# Held in off-hand: the spell power line goes. Intellect, Crit, Cooldown Haste.
item("rfd_mordreshs_lifeless_skull", base=10770, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/CDH")
# Cloth waist: the spell power line goes. Intellect, Haste, Versatility.
item("rfd_deathmage_sash", base=10771, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Versatility")
# Mail shoulder, an Intellect caster piece: Intellect, Crit, Mastery; one red socket, Crit bonus.
item("rfd_flockburner_pauldrons", name="Flockburner Pauldrons", like=18320, ilvl=MORDRESH, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Plate shoulder, a Strength piece: Strength, Haste, Versatility. No socket (G14 A: one per boss).
item("rfd_skullpile_shoulderguards", name="Skullpile Shoulderguards", like=8319, ilvl=MORDRESH, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Haste/Versatility")
