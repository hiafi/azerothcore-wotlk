"""
The Maraudon list items, part B (gear stage MARG-LIST-B, after the Razorfen Downs, Blackfathom Deeps and Razorfen Kraul
precedents): the 14 approved list items of Celebras the Cursed, Rotgrip and Landslide, the dungeon's second and third
bosses of the Pristine Waters and Foulspore arm (docs/dungeons/maraudon-rework.md ## Loot, decision 42; copied in
docs/dungeons/dungeon-loot-vanilla.md "### Maraudon"; the gear HANDOFF section 3.2). 10 are stock items (alters) and 4
are new. List A (Noxxion, Razorlash, Vyletongue, Meshlok) is MARG-LIST-A's file (maraudon_list_a.py), List C (Gizlock,
Theradras) MARG-LIST-C's (maraudon_list_c.py). Out of scope here: every loot table and loot mode (the dungeon build's
loot work package: each boss's group on its lootid), the hard mode items (maraudon_hard_mode.py), the list effects
(maraudon_effects.py), the quest rewards, the hard mode trigger and the build's creatures. No set: the tracker says "No
sets".

Maraudon is a level 39-53 Finder dungeon (these three bosses are level 46, 48 and 48), so Normal drops Rare at the
item's own level, Heroic is 66 Epic with the Heroic flag, then the three empowered steps (ladders.py
`VANILLA_DUNGEON`). A stock
entry is the ladder's Normal tier (`base=`) and keeps its stock level and required level; all ten are Rare and Bind on
Pickup today, with no suffix, no set, no class or race restriction, no Flags bit and no FlagsExtra bit (live
item_template read 2026-12-16; AllowableClass -1, AllowableRace -1 and FlagsExtra 0 on all ten, B28 checked: no faction
or class bit). A new item takes its boss's highest stock item level (the Gnomeregan G1 B rule, ruled for every gear
stage since), required level = item level - 5, `quality=RARE`, Bind on Pickup. One module constant per boss (below) is
the item level, one line to change.

Boss counts: Celebras the Cursed 5 (3 stock + 2 new), Rotgrip 4 (3 + 1), Landslide 5 (4 + 1); 14 in all, 10 alters and 4
new items. Normal level of a new item: Celebras 52 / 47 (the stock Claw, Drape and Headdress are 52 with required level
46), Rotgrip 53 / 48, Landslide 53 / 48 (the stock rows are all 53 / 48).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. Shardling Core is a trinket with no primary (`primary=None`, share 0): the doc names none, and a
tank stat on it takes the rule-free "Dodge/Versatility (Any)" (shape 98, the Gnomeregan Ringside Bell precedent), not
shape 87, which requires a Strength or Agility primary the trinket does not have. No new shape is needed in this file:
every combination of the table is live (Haste (Solo) 26, Mastery (Solo) 27, CDH (Solo) 72, Crit/Haste 29, Crit/CDH 37,
Crit/Versatility 32, Haste/Mastery 33, Mastery/Versatility 36, Dodge/Parry 62, Dodge/Mastery 59, CDH/Versatility 74,
Dodge/Versatility (Any) 98 and the Solo primaries).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; no suffix, no set and no limit
category; live item_template read 2026-12-16):
  - Claw of Celebras 17738 (Fist weapon, off-hand 52 / 46, InventoryType 22, delay 1800, 43-81, no stats, Chance on hit
    Poison 21952 at 2 procs a minute): now Agility, Haste; **the stock Poison slot goes and the rebuilt poison takes
    it** (G7 A, G11 A: any landed melee hit of either hand)
  - Grovekeeper's Drape 17739 (Cloak 52 / 46, Agility 16, Stamina 8): no dead line, now Agility, Versatility, Cooldown
    Haste (shape 74)
  - Soothsayer's Headdress 17740 (Leather head 52 / 46, Intellect 7, Spell Power 26, Stamina 14): the Intellect line and
    the spell power line go (a Spirit piece now), now Spirit, Crit, Versatility (shape 32)
  - Gatorbite Axe 17730 (Axe, two-hand 53 / 48, delay 3200, 117-176, no stats, Chance on hit Rend 21949 at 1 proc a
    minute): now Strength, Mastery; it **gains Stamina** (the budget's baseline, as every item does; the stock row has
    none); **the stock Rend slot goes and the rebuilt Rend takes it** (G7 A)
  - Albino Crocscale Boots 17728 (Leather feet 53 / 48, Agility 18, Hit 4, Stamina 11): the Hit line goes, now Agility,
    Crit, Cooldown Haste (shape 37)
  - Rotgrip Mantle 17732 (Cloth shoulder 53 / 48, Intellect 13, Spirit 9, Stamina 11): the Spirit line goes (an
    Intellect piece now), now Intellect, Mastery, Versatility (shape 36)
  - Helm of the Mountain 17734 (Plate head 53 / 48, Defense 29, Stamina 14): the Defense line goes (it has no Strength
    line today; a Plate Tank piece now), now Strength, Dodge, Parry (shape 62)
  - Rockgrip Gauntlets 17736 (Mail hands 53 / 48, Intellect 22, Stamina 11, Equip 9335 +Attack Power on 28 stock
    items): the Equip folds into the budget (`absorbed_spell_slots`, the default; the stock spell is shared and never
    edited), now Intellect, Haste, Mastery (shape 33)
  - Cloud Stone 17737 (Held in off-hand 53 / 48, Intellect 6, Spirit 6, Spell Power 8, Stamina 8): the Spirit line and
    the spell power line go, now Intellect, Crit, Versatility (shape 32)
  - Fist of Stone 17943 (Mace, one-hand 53 / 48, InventoryType 13, delay 1800, 44-83, no stats, Chance on hit Fist of
    Stone 21951 at 2 procs a minute, restores 50 mana): now Intellect, Cooldown Haste; **the stock slot goes and the
    rebuilt mana proc takes it** (G7 A, G10 A: your helpful spells). The stock twin 17733 (also "Fist of Stone", Flags
    16, Spirit 15, not a Maraudon drop) and the stock spell 21951 stay untouched.
Not noted in the doc (HANDOFF section 10): none of these ten carries a resistance or a dead spell slot beyond the
Equip and the three proc slots named above.

**Effects** (five items, `spells=` naming a spell of maraudon_effects.py, declared at the Heroic tier (66 Epic) with
`scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category across
its tiers, so no wearer can dual-wield two Claws of Celebras or two Fists of Stone, of any tiers: G18 A): Claw of
Celebras (Poison rebuilt on potency), Gatorbite Axe (Rend rebuilt), Fist of Stone (the mana proc rebuilt), Keeper's
Lucid Charm (Use: heals the party over 6 sec) and Shardling Core (Equip: a dodge or parry flings a shard). The three
rebuilt procs drop their stock slot (21952, 21949, 21951) and take the rebuilt spell in its place, the Razorfen Downs
Glutton's Cleaver way (`spells=` replaces the stock spells; the stock spells are never edited: 21951 is also on the
stock twin 17733).

**Weapon-tier role cells.** Fist of Stone (an Intellect caster one-hander, level 53) declares the 60-100 physical cell
(0.445) times the 0.7 effect discount, 0.3115, on every tier (a declared `budget_mult=` replaces the discount: the
Razorfen Kraul HM_CASTER_TWO_HAND_MULT way) like the earlier caster one-handers below 60 (razorfen_downs_west.py
Coldbringer's Scepter, blackfathom_deeps_depths.py Jett's Overloaded Mace): a level below 60 would otherwise read the 1-59 cell on the Normal
tier and the 60-100 one from Heroic up, a step the ladder check refuses over 1.5x. Claw of Celebras (an Agility fist
weapon) and Gatorbite Axe (a Strength two-hand axe) keep the live role cells unless the bucket-step check demanded a
declared multiplier (the lib test pins the declared multipliers and the built weapon DPS, and the report compares them
with the stock rows). The Claw's Normal tier reads a role cell no lock line holds yet (off-hand fist 22, Rare, 1-59,
0.547): the write run freezes it, and the lib test adds that line itself before the run so its numbers are the same in
both write states.

**Normal weapon DPS floor (G4 A, user 2026-12-16).** A Normal weapon tier more than 10% under its stock DPS is lifted to
stock with `tier_extra_dps={"normal": f}`, paid from the stat budget, never above the item's own Heroic tier. See the
constants below; the report lists each weapon's built DPS per tier against stock.

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration, in the Sunken Temple, Molten Core and T1 raid designs and in
this stage's own 34 stock entries, not a crafted-set look, not a named boss drop of Sunken Temple (map 109) or Molten
Core (map 409) (live creature_loot_template and its references checked 2026-12-16); the visuals are unverified offline):
Cursebreaker Pauldrons Ebonhold Shoulderpads 8272, Keeper's Lucid Charm Figurine - Emerald Owl 21777, Bloodwater
Gauntlets Lofty Gauntlets 14926, Shardling Core Rune of Perfection 21565.

**Sockets** (the doc names none: designer questions in the STAGE-MARG-LIST-B report). The shared rule
(boss-rework-systems.md section 2; razorfen_downs_south.py): about one standalone armor piece or one-hand weapon per
boss carries 1 from Heroic up; two-handers, trinkets, jewelry, shields, ranged weapons and the wand none; the first
socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating (2874 Crit, 3267 Haste,
2871 Dodge), by the item's first secondary (Mastery and Cooldown Haste take Haste; Versatility and Proc Chance take
Crit; Parry takes Dodge). Picks (G14 A), one per boss with an add that is a standalone armor piece or a one-hand weapon:

    Celebras             Cursebreaker Pauldrons (Mail Intellect shoulder)      red    +4 Crit
    Rotgrip              Bloodwater Gauntlets (Plate Strength tank hands)       blue   +4 Dodge
    Landslide            none (the add is a trinket; the stock rows keep their shape)
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .ladders import VANILLA_DUNGEON
from .maraudon_effects import (
    claw_of_celebras_218949,
    fist_of_stone_218953,
    gatorbite_axe_218951,
    keepers_lucid_charm_218944,
    shardling_core_218945,
)

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-16); required level is the item level - 5 (the DSL default).
# Change a boss's level here, one line.
CELEBRAS = 52   # Claw of Celebras, Grovekeeper's Drape, Soothsayer's Headdress 52 (required 46)
ROTGRIP = 53    # Gatorbite Axe, Albino Crocscale Boots, Rotgrip Mantle 53 (required 48)
LANDSLIDE = 53  # Helm of the Mountain, Rockgrip Gauntlets, Cloud Stone, Fist of Stone 53 (required 48)

# Weapon-tier role cell (razorfen_downs_west.py): a caster one-hander below level 60 would take the 1-59 cell on its
# Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses over 1.5x. The 60-100 cell is declared
# on every tier instead, so the step is the budget curve's alone. A declared budget_mult= replaces the 0.7 effect
# discount, so the constant carries it: 0.445 x 0.7.
# physical InventoryType 13 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
EFFECT_CASTER_MAIN_HAND_MULT = 0.3115

R = Socket.RED
B = Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Celebras the Cursed (stock item level 52 / 46; two new items 52 / 47)

# Fist weapon, off-hand, no stats today: Agility, Haste. Chance on hit: poisons the target (G7 A, G11 A, rebuilt on
# potency); the stock Poison 21952 is dropped.
item("mara_claw_of_celebras", base=17738, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste (Solo)",
     spells=(equip_spell(claw_of_celebras_218949, scale="budget"),))
# Cloak, Agility today: no dead line. Agility, Versatility, Cooldown Haste (shape 74).
item("mara_grovekeepers_drape", base=17739, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="CDH/Versatility")
# Leather head, was Intellect and spell power: both go (a Spirit piece now). Spirit, Crit, Versatility.
item("mara_soothsayers_headdress", base=17740, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Versatility")
# Mail shoulder, an Intellect caster piece: Intellect, Crit, Haste; one red socket, Crit bonus.
item("mara_cursebreaker_pauldrons", name="Cursebreaker Pauldrons", like=8272, ilvl=CELEBRAS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Haste",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Healer trinket: Intellect, Cooldown Haste. Use: heals your party members within 30 yd over 6 sec, 2 min cooldown.
# No socket (trinkets carry none).
item("mara_keepers_lucid_charm", name="Keeper's Lucid Charm", like=21777, ilvl=CELEBRAS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="CDH (Solo)",
     spells=(use_spell(keepers_lucid_charm_218944, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Rotgrip (stock item level 53 / 48; one new item 53 / 48)

# Axe, two-hand, no stats today: Strength, Mastery; it gains Stamina. Chance on hit: wounds the target, causing it to
# bleed (G7 A, rebuilt on potency); the stock Rend 21949 is dropped. No socket (two-handers carry none).
item("mara_gatorbite_axe", base=17730, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Mastery (Solo)",
     spells=(equip_spell(gatorbite_axe_218951, scale="budget"),))
# Leather feet, Agility with Hit today: the Hit line goes. Agility, Crit, Cooldown Haste (shape 37).
item("mara_albino_crocscale_boots", base=17728, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/CDH")
# Cloth shoulder, Intellect and Spirit today: the Spirit line goes. Intellect, Mastery, Versatility (shape 36).
item("mara_rotgrip_mantle", base=17732, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Mastery/Versatility")
# Plate hands, a Strength tank piece: Strength, Dodge, Mastery (shape 59); one blue socket, Dodge bonus.
item("mara_bloodwater_gauntlets", name="Bloodwater Gauntlets", like=14926, ilvl=ROTGRIP, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Dodge/Mastery",
     sockets=(B,), socket_bonus=BONUS_DODGE_4)

# ---------------------------------------------------------------------------------------------------------------------
# Landslide (stock item level 53 / 48; one new item 53 / 48)

# Plate head, Defense only today: the Defense line goes (no Strength line existed; a Plate Tank piece now). Strength,
# Dodge, Parry (shape 62).
item("mara_helm_of_the_mountain", base=17734, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Parry")
# Mail hands, Intellect with an Equip Attack Power (9335, absorbed into the budget). Intellect, Haste, Mastery.
item("mara_rockgrip_gauntlets", base=17736, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Mastery")
# Held in off-hand, Intellect, Spirit and spell power today: the Spirit and spell power lines go. Intellect, Crit,
# Versatility.
item("mara_cloud_stone", base=17737, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Versatility")
# Caster one-hand mace: Intellect, Cooldown Haste; the 60-100 physical cell on every tier. Equip: your helpful spells
# have a chance to restore mana (G7 A, G10 A, rebuilt on potency); the stock Fist of Stone 21951 is dropped.
item("mara_fist_of_stone", base=17943, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="CDH (Solo)", budget_mult=EFFECT_CASTER_MAIN_HAND_MULT,
     spells=(equip_spell(fist_of_stone_218953, scale="budget"),))
# Tank trinket, no primary: Dodge, Versatility (the rule-free "Any" pair, the Ringside Bell precedent). Equip: when you
# dodge or parry, you fling a shard at the attacker for Nature damage, once every 3 sec. No socket (trinkets carry
# none).
item("mara_shardling_core", name="Shardling Core", like=21565, ilvl=LANDSLIDE, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Dodge/Versatility (Any)", primary_share=0,
     spells=(equip_spell(shardling_core_218945, scale="budget"),))
