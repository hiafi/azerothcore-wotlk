"""
The Dire Maul East (Warpwood Quarter) boss list items (wave 6 dungeon items, after the Blackrock Depths and Stockade
precedents): the 27 approved list items of Zevrim Thornhoof, Hydrospawn, Lethtendris (with Pimgib) and Alzzin the
Wildshaper (docs/dungeons/dire-maul-rework.md ## Loot "The list, by type and slot", approved 2026-12-06, hub rulings
115, 117, 118, 120 and 123; copied in docs/dungeons/dungeon-loot-vanilla.md "### Dire Maul"). 25 are stock items
(alters) and 2 are new (the Idol of the Stolen Bark and the Totem of the Undertow). Out of scope here: every loot
table (the dungeon build's loot work package), the other two wings' lists (dire_maul_west.py, dire_maul_north_*.py),
the four jewelry set rows and their bonus spells (dire_maul_sets.py; the five set rings and necks of this file only
pass `itemset=`), the effect spells (dire_maul_effects.py), the hard mode items (dire_maul_hard_mode.py).

Dire Maul is a level 60 dungeon, so Normal drops Rare at the item's stock level (58-60; the shared doc Loot ladder:
"Normal, level 60 dungeons: stock, about 60"), Heroic is 66 Epic with the Heroic flag, then the three empowered steps
(ladders.py `VANILLA_DUNGEON`). Stock items keep their id as the Normal tier (`base=`). The six East items that are
Uncommon today (Gloves of Shadowy Mist, Clever Hat, Breakwater Legguards, Riptide Shoes, Lethtendris's Wand, Band of
Vigor) take `quality=RARE` on Normal (hub ruling 115: "green items become rare on normal"); every other stock row is
Rare already. A new item takes the highest stock item level of its boss's list (QUESTIONS G1 A, ruled by
the user 2026-12-07): Zevrim 58, Hydrospawn 58, required level = item level - 5. One module constant per boss
below, so G1 is a one-line change.

Boss counts: Zevrim Thornhoof 6 (5 stock + 1 new), Hydrospawn 6 (5 + 1), Lethtendris 5 (Pimgib's Collar comes from
Pimgib, who stands beside her), Alzzin the Wildshaper 10 (27 in all; 25 alters, 2 new).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The list's two-secondary lines take the two-stat Even shapes (the order of the doc's two
secondaries does not matter to an Even shape); Energized Chestplate's three take "Crit/Haste/Mastery" (42). Rings
and the neck carry secondaries only (`primary=None`, share 0). Dodge and Parry are tank stats and sit on Strength
pieces here, the Agility relic apart (Dodge takes an Agility or Strength primary).

**Shape this file needs that does not exist yet** (the integration adds it, ids from 105, in the one pending
itemization SQL file): "Crit/Haste/CDH" (stats 32, 36, 24, Even trio, no rule; Quel'dorei Channeling Rod). The
Breakwater Legguards' Parry and Versatility take the existing rule-free "Parry/Versatility (Any)" (83): no Parry /
Versatility shape with the Strength rule exists, and the item's Strength primary satisfies it anyway.

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot):
  - Helm of Awareness 18313 (plate head, no primary today): Strength, Dodge, Mastery
  - Fervent Helm 18319 (mail head, Stamina and a random property, Equip health regen): Agility, Haste, Versatility;
    its random property 3441 goes (`RandomProperty=0`: the shape replaces it)
  - Satyr's Bow 18323 (Hit and Agility): Hit goes, now Agility and Crit
  - Felhide Cap 18325 (Agility 32, Fire and Shadow resistance 8): the resistances go (`fire_res=0`, `shadow_res=0`)
  - Shadewood Cloak 18328 (Strength, Nature resistance 7): Nature resistance goes (`nature_res=0`, the Blackrock Depths
    Rock Golem Bulwark way: an unpriced extra is cleared on every tier)
  - Gloves of Restoration 18309, Energized Chestplate 18312, Merciful Greaves 18318, Energetic Rod 18321 (Spell Power
    lines), Whipvine Cord 18327: the flat Equip spell slots and the Spell Power lines fold into the budget
  - Fiendish Machete 18310: the Elementals-only Equip (22836) goes
  - Quel'dorei Channeling Rod 18311 (Spirit, Intellect, Spell Power): a Spirit staff with three secondaries
  - the four set pieces (Tempest Talisman, Band of Vigor, Ring of Demonic Guile, Ring of Demonic Potency; their
    partners are the West and North lists') keep their stock rows, lose the stock flat Equip (Guile 21626, Potency
    21598), and carry `itemset=` on every tier

**Jewelry sets** (hub "Jewelry sets", rulings 117 and 123; dire_maul_sets.py declares the ItemSet rows and the bonus
spells): this file's four pieces pass `itemset=` (it is not a column the item budget touches, so every tier keeps it,
and the 0.9 set discount applies on every tier): Tempest Talisman 1015 (Emerald Tempest), Ring of Demonic Guile 1016
(Elder Magus's Guile), Ring of Demonic Potency 1014 (Eye of the Demon), Band of Vigor 1017 (Vigor of the Ogre King).
The three rings are `unique_equip=True` (G3 A: the server counts set pieces by `itemset`, so two copies of one ring,
or its Normal and Heroic tiers, would complete the set alone; one limit category each across the tiers).

**Effects** (two items, `spells=` naming a spell of dire_maul_effects.py, declared at the Heroic tier (66 Epic) with
`scale="budget"` where the numbers grow with item level; each pays the 0.7 effect discount on every tier and shares one
unique-equipped limit category across its tiers): Pimgib's Collar (Equip: a damaging spell may call an imp that casts
Firebolt) and Razor Gauntlets (Equip: thorns, rebuilt as a potency spell, G5 A). Pimgib's Collar's stock spell 22855
(warlock Imp Firebolt) and Razor Gauntlets' stock Thorns 20886 are dropped (`absorbed_spell_slots`), never kept.

**Weapon-tier role cells.** Satyr's Bow (item level 58) declares the 60-100 bow cell (0.405) on every tier, as Baelog's
Shortbow and the Blackrock and Stockade bows did, and Energetic Rod (an Intellect caster main-hand mace, level 59)
declares the 60-100 physical cell (0.445) on every tier like the earlier dungeons' caster main-hands (Hallshaper's
Chisel; Blackrock `CASTER_MAIN_HAND_MULT`): a level below 60 would otherwise read the 1-59 cell on the Normal tier and
the 60-100 one from Heroic up, a step the ladder check refuses over 1.5x. Waveslicer, Quel'dorei Channeling Rod,
Fiendish Machete and Lethtendris's Wand keep the role cells (stated in the report when the check asks otherwise).

**Ranged weapons.** The bow declares `ammo_type=NO_AMMO` (0) as Baelog's Shortbow does (source/world/ranged_weapons.py
skips every entry an item declaration owns, so each declaration states it for every minted tier); the wand has none.

**Relics** (`like=` a stock relic of the same subclass, the Blackrock Depths Idol of the Wayward Princess shape):
stats only, no Equip. Idol of the Stolen Bark (the Feral bear relic, Agility, Dodge, Mastery) looks like Idol of
Savagery 27989; Totem of the Undertow (the Elemental relic, Intellect, Crit, Cooldown Haste) like Totem of Lightning
28066. Class 4, subclass 8 / 9 and InventoryType 28 verified live.

**Sockets** (the doc names none: designer questions in the STAGE-DMG-LIST-E report). The shared rule
(boss-rework-systems.md section 2): about one standalone armor piece or weapon per boss carries 1 from Heroic up,
two-handers, trinkets, jewelry, relics and wands none; the first socket is red on damage and healing gear and blue on
tank gear; the bonus is a stock +4 rating (2874 Crit, 3267 Haste, 2871 Dodge, 2972 Block), by the item's first
secondary (Mastery, Versatility, Proc Chance and Cooldown Haste take Haste or Crit: no enchant exists for them).
Picks, one per boss:

    Zevrim Thornhoof     Helm of Awareness (Plate Tank head)         blue   +4 Dodge
    Hydrospawn           Waterspout Boots (Leather Spirit feet)      red    +4 Haste
    Lethtendris          Felhide Cap (Leather Agility head)          red    +4 Crit
    Alzzin the Wildshaper Energized Chestplate (Plate Intellect chest) red   +4 Crit
"""

from lib.dsl.items import Quality, Socket, equip_spell, item

from .dire_maul_effects import pimgibs_collar_217040, razor_gauntlets_217051
from .ladders import VANILLA_DUNGEON

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # the six Uncommon stock rows become Rare on Normal (hub ruling 115)

# The Normal item level of a new item per boss (QUESTIONS G1 A, ruled 2026-12-07; Zevrim's and Hydrospawn's stock
# items are all 58 / 53, live item_template 2026-12-07). Required level is the item level - 5 (the DSL default). Change
# a boss's level here, one line.
ZEVRIM = 58      # Helm of Awareness .. Clever Hat, all 58 / 53
HYDROSPAWN = 58  # Tempest Talisman .. Riptide Shoes, all 58 / 53

# Bows need no ammo (source/world/ranged_weapons.py, hunter-rework Q3). An item() declaration owns its entry, so it
# sets the column itself and the minted tiers copy it.
NO_AMMO = 0

# Weapon-tier role cells (blackrock_depths.py S2, stormwind_stockade.py): a caster main-hand or a bow below level 60
# would take the 1-59 cell on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check refuses over
# 1.5x. The 60-100 cell is declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 13 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
CASTER_MAIN_HAND_MULT = 0.445
# physical InventoryType 15 ilvl 60-100: a bow below level 60
BOW_MULT = 0.405

# ItemSet ids of the four jewelry sets (dire_maul_sets.py declares the rows; the ids come from the `item_set` block).
SET_EYE_OF_THE_DEMON = 1014     # tank:     Ring of Demonic Potency + Evil Eye Pendant
SET_EMERALD_TEMPEST = 1015      # healer:   Tempest Talisman + Emerald Flame Ring
SET_ELDER_MAGUSS_GUILE = 1016   # caster:   Ring of Demonic Guile + Elder Magus Pendant
SET_VIGOR_OF_THE_OGRE_KING = 1017  # physical: Band of Vigor + Band of the Ogre King

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Zevrim Thornhoof (stock item level 58 / 53; one new item 58 / 53: G1 A)

# Plate Tank head, was no primary: Strength, Dodge, Mastery. One blue socket, Dodge bonus.
item("dmaul_helm_of_awareness", base=18313, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Mastery",
     sockets=(B,), socket_bonus=BONUS_DODGE_4)
# Mail head: Vitality (health regen) goes, and its random property. Agility, Haste, Versatility.
item("dmaul_fervent_helm", base=18319, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Versatility")
# Bow, no ammo; Hit goes. The 60-100 bow cell on every tier (stock level 58).
item("dmaul_satyrs_bow", base=18323, ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit (Solo)", budget_mult=BOW_MULT)
# Uncommon on Normal today: Rare.
item("dmaul_gloves_of_shadowy_mist", base=18306, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Proc")
item("dmaul_clever_hat", base=18308, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/CDH")
# New: the bear relic (stats only, no Equip).
item("dmaul_idol_of_the_stolen_bark", name="Idol of the Stolen Bark", like=27989, ilvl=ZEVRIM, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Dodge/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# Hydrospawn (stock item level 58 / 53; one new item 58 / 53: G1 A)

# Neck, Emerald Tempest set (1015): secondaries only.
item("dmaul_tempest_talisman", base=18317, itemset=SET_EMERALD_TEMPEST, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Crit/Versatility", primary_share=0)
# Leather Spirit feet; one red socket, Haste bonus.
item("dmaul_waterspout_boots", base=18322, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
item("dmaul_waveslicer", base=18324, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit (Solo)")
# Plate Tank legs (Uncommon today): Strength, Parry, Versatility. The only Parry / Versatility shape is the rule-free
# "(Any)" one; the Strength primary meets the Parry rule anyway.
item("dmaul_breakwater_legguards", base=18305, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Parry/Versatility (Any)")
item("dmaul_riptide_shoes", base=18307, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Versatility")
# New: the Elemental relic (stats only, no Equip).
item("dmaul_totem_of_the_undertow", name="Totem of the Undertow", like=28066, ilvl=HYDROSPAWN, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# Lethtendris (stock item level 58 / 53; Pimgib's Collar 60 / 55 from Pimgib; no new item)

# Spirit staff, three secondaries (NEW SHAPE "Crit/Haste/CDH", the integration adds it; no Even shape exists).
item("dmaul_queldorei_channeling_rod", base=18311, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Haste/CDH")
# Uncommon on Normal today: Rare. A wand: its own cell.
item("dmaul_lethtendriss_wand", base=18301, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Proc (Solo)")
# Ring (Uncommon today), Vigor of the Ogre King set (1017), unique across tiers (G3 A).
item("dmaul_band_of_vigor", base=18302, quality=RARE, itemset=SET_VIGOR_OF_THE_OGRE_KING, unique_equip=True,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Crit/Mastery", primary_share=0)
# Leather Agility head: Fire and Shadow resistance go. One red socket, Crit bonus.
item("dmaul_felhide_cap", base=18325, fire_res=0, shadow_res=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Versatility",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Trinket (from Pimgib, who stands beside Lethtendris), 60 / 55. Equip: a damaging spell may call an imp that casts
# Firebolt (G6 A). The stock warlock-Imp-only Firebolt slot (22855) is replaced, and the stock class restriction (a
# warlock mask, `AllowableClass` 31488) goes with it: the new effect works for every class.
item("dmaul_pimgibs_collar", base=18354, AllowableClass=-1, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Proc (Solo)",
     spells=(equip_spell(pimgibs_collar_217040, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Alzzin the Wildshaper (stock item level 59 / 54; no new item)

item("dmaul_gloves_of_restoration", base=18309, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Mastery")
# The Elementals-only Equip (22836) goes.
item("dmaul_fiendish_machete", base=18310, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Proc (Solo)")
# The dungeon's East Plate Intellect chest. One red socket, Crit bonus.
item("dmaul_energized_chestplate", base=18312, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Ring, Elder Magus's Guile set (1016), unique across tiers (G3 A).
item("dmaul_ring_of_demonic_guile", base=18314, itemset=SET_ELDER_MAGUSS_GUILE, unique_equip=True,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Haste/Proc", primary_share=0)
# Ring, Eye of the Demon set (1014), unique across tiers (G3 A).
item("dmaul_ring_of_demonic_potency", base=18315, itemset=SET_EYE_OF_THE_DEMON, unique_equip=True,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Mastery/Versatility", primary_share=0)
item("dmaul_merciful_greaves", base=18318, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Versatility")
# Caster main-hand mace (the caster cell, the 60-100 cell on every tier: stock level 59).
item("dmaul_energetic_rod", base=18321, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste (Solo)", budget_mult=CASTER_MAIN_HAND_MULT)
# Thorns (stock 20886, 3 Arcane damage to an attacker) is rebuilt as a potency spell (G5 A): Equip, a melee hit taken
# casts Arcane damage at the attacker.
item("dmaul_razor_gauntlets", base=18326, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Proc",
     spells=(equip_spell(razor_gauntlets_217051, scale="budget"),))
item("dmaul_whipvine_cord", base=18327, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Mastery/Versatility")
# Strength cloak: Nature resistance goes.
item("dmaul_shadewood_cloak", base=18328, nature_res=0, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Versatility")
