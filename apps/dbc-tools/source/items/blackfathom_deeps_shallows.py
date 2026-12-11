"""
The Blackfathom Deeps shallows boss list items (gear stage BFDG-LIST-S, after the Razorfen Kraul warrens and Wailing
Caverns precedents): the 21 approved list items of Baron Aquanis, Ghamoo-ra, Lady Sarevess and Gelihast, the first four
bosses of the route up to the dead end at Gelihast (docs/dungeons/blackfathom-deeps-rework.md ## Loot "Loot list",
ruling 58; copied in docs/dungeons/dungeon-loot-vanilla.md "### Blackfathom Deeps"; the gear HANDOFF section 3.1). 7 are
stock items (alters) and 14 are new. The other 25 list items (Lorgus Jett, Twilight Lord Kelris, Old Serra'kis, Aku'mai)
are blackfathom_deeps_depths.py. Out of scope here: every loot table, chest and loot mode (the dungeon build's loot work
package: each boss's group on its lootid, Baron Aquanis's new group), the list effects
(blackfathom_deeps_effects.py), the three hard mode items (blackfathom_deeps_hard_mode.py), the quest rewards (`bfdq_`,
blackfathom_deeps_x_quest_rewards.py), the Strange Water Globe and the creatures. No set (the tracker: "No sets"), so no
item here carries an `itemset`.

Blackfathom Deeps is a level 19-29 Finder dungeon (bosses 23-24), so Normal drops Rare at the item's own level, Heroic
is 66 Epic with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry is
the ladder's Normal tier (`base=`) and keeps its stock level and required level; all seven are Rare and Bind on Pickup
today, with no random property, no suffix, no set, no class restriction and Flags 0 (live item_template read
2026-12-11). A new item takes its boss's highest stock item level (the Gnomeregan G1 B rule, ruled for Dire Maul as
G1 A, for Mutanus as Wailing Caverns G1 A and for Charlga as Razorfen Kraul), required level = item level - 5,
`quality=RARE`, Bind on Pickup: Ghamoo-ra 25 / 20 (Tortoise Armor and Ghamoo-ra's Bind), Lady Sarevess 27 / 22 (Naga
Battle Gloves), Gelihast 28 / 23 (Algae Fists). **Baron Aquanis has no stock item** (QUESTIONS G1, ruled A by the user
2026-12-11): the nearest stocked boss on the route, Ghamoo-ra's 25 / 20. One module constant per boss (below) is the
item level, one line to change.

Boss counts: Baron Aquanis 4 (4 new), Ghamoo-ra 5 (2 stock + 3 new), Lady Sarevess 6 (3 + 3), Gelihast 6 (2 + 4); 21 in
all, 7 alters and 14 new items. Normal level of a new item: Baron Aquanis 25 / 20, Ghamoo-ra 25 / 20, Lady Sarevess 27 /
22, Gelihast 28 / 23.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The ring carries secondaries only (`primary=None`, share 0). **One shape is missing today:
Oracle's Tidewrap (Spirit; Haste, Cooldown Haste, Versatility) names `Haste/CDH/Versatility`, the new shape 110 (kind 1,
Even, stats 36, 24, 23, no rule) that the integration work package adds in
`data/sql/updates/pending_db_world/itemization_templates_v2/rev_blackfathom_deeps_gear_shapes.sql`**; until it lands
that one declaration does not resolve (its lib test cases skip it, `generate.py --check` names it). Every other
combination exists: Haste/Mastery 33, Haste/Versatility 35, Crit/Mastery 30, Crit/Haste 29, Crit/Versatility 32,
Crit/Proc 39, Haste/CDH 38, Haste/Proc 40, Mastery/Versatility 36, Block/Mastery 93, Dodge/Versatility 87 and the Solo
shapes.

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; live item_template read
2026-12-11):
  - Tortoise Armor 6907 (Mail chest 25 / 20, armor 311, Stamina 6 only): takes Agility, now Agility, Versatility,
    Mastery (the catalog names the pair Mastery/Versatility, shape 36)
  - Ghamoo-ra's Bind 6908 (Cloth waist 25 / 20, Intellect 3, Spell Power 6, Stamina 8): the Spell Power line goes, now
    Intellect, Crit, Versatility
  - Naga Battle Gloves 888 (Leather hands 27 / 22, Agility 6, Strength 3, Stamina 8): the Strength line goes, now
    Agility, Crit, Haste
  - Naga Heartpiercer 3078 (Bow 26 / 21, delay 1.8 s, Agility 2, Stamina 6): now Agility, Crit; no ammo; the bow cell
    (below)
  - Darkwater Talwar 11121 (one-hand sword 26 / 21, delay 2.2 s, Strength 4, Stamina 6, Chance on hit 16408 Shadow Bolt,
    1 proc per minute): now Strength, Haste, Versatility; its stock spell slot is replaced by the rebuilt Shadow Bolt
    (below)
  - Reef Axe 6905 (two-hand axe 27 / 22, delay 3.3 s, Stamina 10, Equip 9331 Attack Power 20): the Equip slot goes (the
    item absorbs it, `keep_spells` is never set), now Strength, Crit, Mastery
  - Algae Fists 6906 (Mail hands 28 / 23, armor 116, Strength 9, Stamina 8): the Strength line goes (Strength on mail),
    now Agility, Haste, Mastery

**Effects** (three items, `spells=` naming a spell of blackfathom_deeps_effects.py, declared at the Heroic tier (66
Epic) with `scale="budget"` where the effect module says so; each pays the 0.7 effect discount on every tier and shares
one unique-equipped limit category across its tiers, G18 A): Geyser Stone (Equip: your helpful spells may burst a geyser
under the target, G4 A), Puffer Bladder (Use: throw a pufferfish that bursts after 2 sec, G8 A) and the Darkwater Talwar
(Equip: chance on hit, a Shadow Bolt rebuilt on potency, G5 A). The Talwar is `spells=`, not `keep_spells`: the stock
spell 16408 is dropped from every tier and the rebuilt spell takes slot 1 (the Wailing Caverns Stinging Viper way), and
the stock spell is never edited.

**Weapon-tier role cells.** Naga Heartpiercer takes BOW_MULT 0.405 (a bow below level 60: the Stockade / Uldaman /
Blackrock / Razorfen Kraul precedent; the check refuses it without). The two-hand axe, the one-hand sword, the polearm,
the wand and the shield keep their own cells (the bucket-step check passes them; the lib test pins the built weapon DPS
and the report compares it with the stock rows').

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration and not a crafted-set look, not a stock drop of Maraudon or
Sunken Temple, not named in an unbuilt design doc; the visuals are unverified offline): Swellwater Mantle Raincaller
Mantle 14186, Stepping Stone Treads Wrangler's Boots 15330, Floodtide Legguards Sunscale Legplates 14850, Baron's Frozen
Signet Cerulean Ring 7426, Snapper's Shellguard Green Carapace Shield 2021, Spinshell Pauldrons Heavy Lamellar Pauldrons
10245, Geyser Stone Relic Stone of Piety 3789, Sea Witch's Diadem Sage's Circlet 10288, Chilled Scale Leggings Lambent
Scale Legguards 3048, Stormfork Wand Thunderwood 13062, Netcord Belt Vanguard Girdle 14856, Oracle's Tidewrap Loch
Croc Hide Vest 6197, Murloc Chieftain's Spear Pearl-encrusted Spear 1406, Puffer Bladder Rune of Perfection 21566. No
plate legs, shoulder or waist below item level 45 exists in vanilla, so those three looks are higher-level items (look
only). Two first picks were crafted-set looks (Rigid Moccasins 15111, Thick Murloc Armor 5782) and were replaced.

**Weapons.** The polearm, the wand and the bow take their speed from their donors or the stock row (3.2 s, 1.9 s,
1.8 s).
The Naga Heartpiercer needs no ammo (`ammo_type=NO_AMMO`, ranged_weapons.py, hunter-rework Q3); the wand needs none.

**Sockets** (the doc names none: designer questions in the STAGE-BFDG-LIST-S report). The shared rule
(boss-rework-systems.md section 2; wailing_caverns_chasm.py): about one standalone armor piece or one-hand weapon per
boss carries 1 from Heroic up; two-handers, trinkets, jewelry, relics, shields, ranged weapons and the wand none; the
first socket is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating (2874 Crit, 3267
Haste, 2871 Dodge), by the item's first secondary (Mastery, Versatility, Proc Chance and Cooldown Haste take Haste or
Crit: no enchant exists for them). Picks, one per boss (Baron Aquanis included, HANDOFF section 1 item 3):

    Baron Aquanis   Floodtide Legguards (Plate Strength legs)               red    +4 Crit
    Ghamoo-ra       Spinshell Pauldrons (Plate Tank shoulder)               blue   +4 Dodge
    Lady Sarevess   Sea Witch's Diadem (Cloth Intellect head)               red    +4 Crit
    Gelihast        Netcord Belt (Plate Strength waist)                     red    +4 Crit
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .blackfathom_deeps_effects import darkwater_talwar_218762, geyser_stone_218760, throw_pufferfish_218764
from .ladders import VANILLA_DUNGEON

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# Bows, guns and crossbows need no ammo (source/world/ranged_weapons.py, hunter-rework Q3). An item() declaration owns
# its entry, so it sets the column itself; the minted tiers copy it.
NO_AMMO = 0

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-11); required level is the item level - 5 (the DSL default).
# Change a boss's level here, one line.
BARON_AQUANIS = 25  # G1 A (user 2026-12-11): no stock item; Ghamoo-ra's 25 / 20, the nearest stocked boss on the route
GHAMOO_RA = 25      # Tortoise Armor and Ghamoo-ra's Bind 25 / 20
LADY_SAREVESS = 27  # Naga Battle Gloves 27 / 22 (Naga Heartpiercer and Darkwater Talwar 26 / 21)
GELIHAST = 28       # Algae Fists 28 / 23 (Reef Axe 27 / 22)

# Weapon-tier role cell (stormwind_stockade.py, wailing_caverns_chasm.py, razorfen_kraul_warrens.py): a bow below level
# 60 would take the 1-59 cell on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses
# over 1.5x. The 60-100 cell is declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 15 ilvl 60-100 (item_role_cells.lock)
BOW_MULT = 0.405

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Baron Aquanis (no stock item; four new items 25 / 20: G1 A)

# Cloth shoulder: Intellect, Haste, Mastery.
item("bfd_swellwater_mantle", name="Swellwater Mantle", like=14186, ilvl=BARON_AQUANIS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/Mastery")
# Leather feet: Agility, Haste, Versatility.
item("bfd_stepping_stone_treads", name="Stepping Stone Treads", like=15330, ilvl=BARON_AQUANIS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste/Versatility")
# Plate Strength legs: Strength, Crit, Mastery; one red socket, Crit bonus.
item("bfd_floodtide_legguards", name="Floodtide Legguards", like=14850, ilvl=BARON_AQUANIS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# A ring: secondaries only, Crit and Haste.
item("bfd_barons_frozen_signet", name="Baron's Frozen Signet", like=7426, ilvl=BARON_AQUANIS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary=None, secondary="Crit/Haste", primary_share=0)

# ---------------------------------------------------------------------------------------------------------------------
# Ghamoo-ra (stock item level 25 / 20; three new items 25 / 20)

# Mail chest, stock Stamina only: Agility, Versatility, Mastery (the catalog's pair is Mastery/Versatility, shape 36).
item("bfd_tortoise_armor", base=6907, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery/Versatility")
# Cloth waist: the Spell Power line goes. Intellect, Crit, Versatility.
item("bfd_ghamooras_bind", base=6908, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Versatility")
# A tank shield (shape 93): Strength, Block, Mastery. No socket (shields carry none).
item("bfd_snappers_shellguard", name="Snapper's Shellguard", like=2021, ilvl=GHAMOO_RA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Block/Mastery")
# Plate Tank shoulder (shape 87): Strength, Dodge, Versatility; one blue socket, Dodge bonus.
item("bfd_spinshell_pauldrons", name="Spinshell Pauldrons", like=10245, ilvl=GHAMOO_RA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Dodge/Versatility",
     sockets=(B,), socket_bonus=BONUS_DODGE_4)
# Healer trinket. Equip: your helpful spells may burst a geyser under the target, healing allies within 8 yd (G4 A).
# Intellect, Haste. No socket.
item("bfd_geyser_stone", name="Geyser Stone", like=3789, ilvl=GHAMOO_RA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste (Solo)",
     spells=(equip_spell(geyser_stone_218760, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Lady Sarevess (stock item level 27 / 21-22; three new items 27 / 22)

# Leather hands: the Strength line goes. Agility, Crit, Haste.
item("bfd_naga_battle_gloves", base=888, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Haste")
# Bow, no ammo, the 60-100 bow cell on every tier: Agility, Crit.
item("bfd_naga_heartpiercer", base=3078, ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit (Solo)", budget_mult=BOW_MULT)
# One-hand sword, Strength, Haste, Versatility. Equip: chance on hit, a Shadow Bolt rebuilt on potency (G5 A); the stock
# Chance on hit 16408 is replaced.
item("bfd_darkwater_talwar", base=11121, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Haste/Versatility",
     spells=(equip_spell(darkwater_talwar_218762, scale="budget"),))
# Cloth head, an Intellect caster piece: Intellect, Crit, Proc Chance; one red socket, Crit bonus.
item("bfd_sea_witchs_diadem", name="Sea Witch's Diadem", like=10288, ilvl=LADY_SAREVESS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Proc",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Mail legs, an Intellect caster piece: Intellect, Haste, Cooldown Haste.
item("bfd_chilled_scale_leggings", name="Chilled Scale Leggings", like=3048, ilvl=LADY_SAREVESS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/CDH")
# The wand cell (no socket): Intellect, Proc Chance.
item("bfd_stormfork_wand", name="Stormfork Wand", like=13062, ilvl=LADY_SAREVESS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Proc (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Gelihast (stock item level 28 / 22-23; four new items 28 / 23)

# Two-hand axe: the Equip 9331 Attack Power slot goes. Strength, Crit, Mastery.
item("bfd_reef_axe", base=6905, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Mastery")
# Mail hands, was Strength: Agility, Haste, Mastery.
item("bfd_algae_fists", base=6906, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Mastery")
# Plate waist: Strength, Crit, Versatility; one red socket, Crit bonus.
item("bfd_netcord_belt", name="Netcord Belt", like=14856, ilvl=GELIHAST, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Versatility",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Leather chest, a Spirit healer piece: Spirit, Haste, Cooldown Haste, Versatility: the new shape 110
# (Haste/CDH/Versatility), added by the integration work package (module docstring).
item("bfd_oracles_tidewrap", name="Oracle's Tidewrap", like=6197, ilvl=GELIHAST, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Haste/CDH/Versatility")
# Two-hand polearm: Agility, Haste, Proc Chance.
item("bfd_murloc_chieftains_spear", name="Murloc Chieftain's Spear", like=1406, ilvl=GELIHAST, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste/Proc")
# Agility trinket. Use: throw a pufferfish that bursts after 2 sec (G8 A). Agility, Crit. No socket.
item("bfd_puffer_bladder", name="Puffer Bladder", like=21566, ilvl=GELIHAST, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit (Solo)",
     spells=(use_spell(throw_pufferfish_218764, scale="budget"),))
