"""
The Dire Maul North list items, first half (the gear stage of the Dire Maul build, after the Blackrock Depths,
Stockade and Zul'Gurub precedents): the 24 approved list items of Guard Mol'dar, Stomper Kreeg and Guard Fengus
(docs/dungeons/dire-maul-rework.md ## Loot "The list, by type and slot", calls of hub rulings 115, 118, 120 and 122;
copied in docs/dungeons/dungeon-loot-vanilla.md "### Dire Maul"). Guard Slip'kik, Captain Kromcrush and King Gordok
are dire_maul_north_2.py. Out of scope here: every loot table and chest (the build's loot work package: the Guards'
pool is split by guard and the chest's 20 stock items move onto the henchmen, so Mol'dar's "from the chest" items and
Kreeg's Cyclone Spaulders, Fengus's chest items sit on their list here but drop where the build wires them), the hard
mode items, the four jewelry sets (none of these 24 is a set piece) and the quest items.

Dire Maul is a level 60 dungeon (bosses 58-62), so Normal drops Rare at each stock item's own level (55-58 required;
the shared doc Loot ladder: "Normal, level 60 dungeons: stock, about 60"), Heroic is 66 Epic with the Heroic flag,
then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry is the ladder's Normal tier (`base=`)
and keeps its stock level, required level and Bind on Pickup. **Quality** (hub ruling 115, "green items become rare on
normal"): the eleven stock Uncommon rows (Gallant's Wristguards, Gordok Nose Ring, Kreeg's Mug, Jagged Bone Fist, Ogre
Pocket Knife, Hyena Hide Belt, Unsophisticated Hand Cannon, Mud Stained Boots, Shaggy Leggings, Hyena Hide Jerkin and
Ogre Toothpick Shooter, "U" in the HANDOFF table) take `quality=RARE` on their Normal tier; the other thirteen are
Rare already. Every Heroic and Empowered tier is Epic at required level 60.

**New items** (QUESTIONS G1 A, ruled by the user 2026-12-07): a new item takes its boss's highest stock
item level, required level = item level - 5. Kreeg's list holds Kreeg's Mug 60 / 55 and the moved Cyclone Spaulders
61 / 56, so his four new items are 61 / 56 (`KREEG` below, one line; G1 B and G1 C would make it 60). Mol'dar and Fengus
get no new item. Each copies a stock look (`like=`, look only) and is Bind on Pickup.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. Two secondaries take the two-stat Even shapes (the order of the doc's two secondaries does not
matter to an Even shape). Gordok Nose Ring and Tarnished Elven Ring carry secondaries only (`primary=None`, share 0:
jewelry has no primary). Every shape this list needs exists today (none above 104): no new shape. Dodge, Parry and
Block go on Strength or Agility tank pieces only (the shape rules check it); Elemental Plate Girdle's Parry /
Versatility is the rule-free "Parry/Versatility (Any)" (83), the only Parry / Versatility pair there is.

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot):
  - Bulky Iron Spaulders 18493 (plate shoulder, Strength 17, Spirit 5, Defense 10): Spirit and Defense go
  - Gallant's Wristguards 18459 (plate wrist, Intellect 14 and a flat +spell power Equip): the Plate Intellect wrist
  - Gordok Nose Ring 18464 (ring, Strength 5): the primary goes (jewelry has none)
  - Redoubt Cloak 18495 (cloak, Defense 26): Defense goes, Strength comes
  - Barrier Shield 18499 (shield, Block 11 and a flat Equip): the flat Equip folds into the budget
  - Elemental Plate Girdle 18529 (plate waist, Strength 33; a random property 3499 the HANDOFF did not list): the
    random property is cleared on every tier (`RandomProperty=0`, the Uldaman precedent)
  - Unyielding Maul 18531 (two-hand mace, Defense 40): Defense goes, Agility comes (Dodge, Versatility)
  - Counterattack Lodestone 18537 (trinket, flat Parry and attack power Equips): both slots are replaced by the new
    effect below
  - Kreeg's Mug 18425 (held in off-hand, Stamina 12, Spirit 15, Intellect -10): the Intellect loss goes
  - Cyclone Spaulders 18528 (leather shoulder, Intellect 11, Spirit 9, spell power 15): Intellect and spell power go
  - Jagged Bone Fist 18462 (fist weapon, Strength 8): Agility for the only classes that can wield it
  - Ogre Pocket Knife 18463 (sword, a flat Equip), Hyena Hide Belt 18451 (flat Equip), Mud Stained Boots 18476
    (Strength 10 on leather), Shaggy Leggings 18477 (Intellect 19 and a flat Equip), Hyena Hide Jerkin 18478 (Agility
    20), Ogre Toothpick Shooter 18482 (Agility 6): restated
  - Unsophisticated Hand Cannon 18460 (gun, Strength 8): stays a Strength gun
  - Tarnished Elven Ring 18500 (ring, Agility 15, Hit 10): Agility and Hit go
  Every other stock spell slot (a flat +attack power, +spell power, Defense or resistance Equip) folds into the budget
  (`absorbed_spell_slots`), as the list's stats-only lines ask.

**Effects** (three items, `spells=` naming a spell of dire_maul_effects.py, declared at the Heroic tier with
`scale="budget"` where FX-1 says so; each pays the 0.7 effect discount on every tier and shares one unique-equipped
limit category across its tiers): Counterattack Lodestone (Equip, a Physical strike after a parry), Kreeg's Mug (Use,
a drink: health and mana over 6 sec, 2 min) and Last Call Bell (Use, your next 3 heals cast faster, 90 sec; QUESTIONS
G2 A). The Uses carry their cooldown on the spell itself (the item columns keep -1).

**Weapon-tier role cells.** Every weapon here is level 60 or above, so each reads the 60-100 cell on every tier and no
bucket step arises; no multiplier is declared. Bows and guns need no ammo (`ammo_type=0`, source/world/
ranged_weapons.py skips item-owned entries, so each declaration states it).

**Sockets** (the doc names no pick; designer questions in the STAGE-DMG-LIST-N1 report). The shared rule
(boss-rework-systems.md section 2): about one standalone armor piece or weapon per boss carries 1 socket, from Heroic up
(Normal tiers none, ladders.py); trinkets, jewelry, relics, two-handers, wands and the shield never. The first socket
is red on damage and healing gear and blue on tank gear; the bonus is a stock +4 rating (2874 Crit, 3267 Haste, 2871
Dodge, 2972 Block) by the item's first secondary (Mastery, Cooldown Haste take Haste; Versatility, Proc Chance take
Crit). Picks, one per boss:

    Guard Mol'dar    Bulky Iron Spaulders (plate tank shoulder)   blue   +4 Dodge
    Stomper Kreeg    Cyclone Spaulders (leather Spirit shoulder)   red    +4 Haste
    Guard Fengus     Hyena Hide Belt (leather Agility belt)        red    +4 Crit

Kreeg's three armor and weapon choices all pay the socket out of a level 61 budget that grows only to 66 on Heroic:
the new Stout Drinker's Girdle and Cyclone Spaulders each read one point less primary on Heroic (Strength 20 to 19,
Spirit 20 to 19; every other stat rises), and a socket on Tavern Brawler's Knuckles leaves the thin weapon budget 3
Agility. The pick is Cyclone Spaulders; Mol'dar's Spaulders and Fengus's Belt keep their primary flat (19 and 19).
It is a designer question (STAGE-DMG-LIST-N1 report); no socket on Kreeg's list is the alternative.
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .dire_maul_effects import counterattack_lodestone_217048, kreegs_brew_217046, last_call_217047
from .ladders import VANILLA_DUNGEON

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # "green items become rare on normal" (hub ruling 115)

# The Normal item level of a new item per boss (QUESTIONS G1 A, ruled 2026-12-07): the highest stock item level among
# the stock items on that boss's list (live item_template 2026-12-07). Required level = item level - 5 (the DSL
# default). Mol'dar and Fengus get no new item.
KREEG = 61  # Cyclone Spaulders 61 / 56 (Kreeg's Mug 60 / 55)

# Bows and guns need no ammo (source/world/ranged_weapons.py, hunter-rework Q3). An item() declaration owns its entry,
# so it sets the column itself and the minted tiers copy it.
NO_AMMO = 0

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Guard Mol'dar (the tank pieces; the last five come from the tribute chest, hub ruling 120)

# Plate Tank shoulder. One blue socket.
item("dmaul_bulky_iron_spaulders", base=18493, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Mastery",
     sockets=(B,), socket_bonus=BONUS_DODGE_4)
# Uncommon: Rare on Normal. The dungeon's Plate Intellect wrist.
item("dmaul_gallants_wristguards", base=18459, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Mastery")
item("dmaul_hedgecutter", base=18498, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Parry (Solo)")
# Uncommon: Rare on Normal. Jewelry: secondaries only; the stock Strength goes.
item("dmaul_gordok_nose_ring", base=18464, quality=RARE, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Haste/Versatility", primary_share=0)
# From the chest.
item("dmaul_redoubt_cloak", base=18495, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Parry/Mastery")
item("dmaul_barrier_shield", base=18499, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Block")
# The stock row carries random property 3499 (not in the HANDOFF's "all zero"): cleared on every tier.
item("dmaul_elemental_plate_girdle", base=18529, ladder=VANILLA_DUNGEON, RandomProperty=0,
     primary="Strength (Solo)", secondary="Parry/Versatility (Any)")
item("dmaul_unyielding_maul", base=18531, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Dodge/Versatility")
# Equip: after you parry, your next attack deals bonus Physical damage (dire_maul_effects.py).
item("dmaul_counterattack_lodestone", base=18537, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Parry (Solo)",
     spells=(equip_spell(counterattack_lodestone_217048, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Stomper Kreeg (stock item level 60-61; the moved Cyclone Spaulders is his top)

# Uncommon: Rare on Normal. Use: take a drink (dire_maul_effects.py); the -10 Intellect goes with the restatement.
item("dmaul_kreegs_mug", base=18425, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Versatility (Solo)",
     spells=(use_spell(kreegs_brew_217046, scale="budget"),))
# New: the Strength plate belt (Stonewall Girdle look).
item("dmaul_stout_drinkers_girdle", name="Stout Drinker's Girdle", like=11703, ilvl=KREEG, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Versatility")
# New: brass knuckles (Lefty's Brass Knuckle look). A socket would leave this thin weapon budget 3 Agility on Heroic.
item("dmaul_tavern_brawlers_knuckles", name="Tavern Brawler's Knuckles", like=22317, ilvl=KREEG, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Haste")
# New: the healer trinket, Use: your next 3 heals cast faster (dire_maul_effects.py; QUESTIONS G2 A). A bell look.
item("dmaul_last_call_bell", name="Last Call Bell", like=37835, ilvl=KREEG, bonding=BOP, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste (Solo)",
     spells=(use_spell(last_call_217047),))
# New: the enhancement relic (stats only, no Equip).
item("dmaul_totem_of_the_tapped_keg", name="Totem of the Tapped Keg", like=31031, ilvl=KREEG, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste/Proc")
# From the chest. One red socket (Heroic Spirit 19 against Normal 20: the socket's cost, see the docstring).
item("dmaul_cyclone_spaulders", base=18528, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/CDH",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)

# ---------------------------------------------------------------------------------------------------------------------
# Guard Fengus (the physical damage pieces; the last five come from the tribute chest, hub ruling 120)

# Uncommon: Rare on Normal. The stock Strength (which only warriors could use on a fist weapon) is Agility now.
item("dmaul_jagged_bone_fist", base=18462, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Proc")
item("dmaul_ogre_pocket_knife", base=18463, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste (Solo)")
# One red socket.
item("dmaul_hyena_hide_belt", base=18451, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Haste",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# "Stays a Strength gun": the dungeon's one gun.
item("dmaul_unsophisticated_hand_cannon", base=18460, quality=RARE, ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit (Solo)")
# From the chest.
item("dmaul_mud_stained_boots", base=18476, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="CDH/Versatility")
item("dmaul_shaggy_leggings", base=18477, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Proc")
item("dmaul_hyena_hide_jerkin", base=18478, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Versatility")
item("dmaul_ogre_toothpick_shooter", base=18482, quality=RARE, ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Proc (Solo)")
# Rare already: Hit goes. Jewelry: secondaries only.
item("dmaul_tarnished_elven_ring", base=18500, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Crit/Haste", primary_share=0)
