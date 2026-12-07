"""
The Dire Maul West boss list items (wave 6 dungeon items, after the Blackrock Depths, Stormwind Stockade and Zul'Gurub
precedents): the 35 approved list items of the five West encounters (docs/dungeons/dire-maul-rework.md ## Loot "The
list, by type and slot", approved 2026-12-06, hub rulings 115 to 123; copied in docs/dungeons/dungeon-loot-vanilla.md
"### Dire Maul"). Out of scope here: the East, North and hard mode items (dire_maul_east.py, dire_maul_north_*.py,
dire_maul_hard_mode.py), the jewelry set rows and their bonus spells (dire_maul_sets.py: this file only passes
`itemset=` on the three West pieces), every loot table and chest (the build's loot work package), Lord Hel'nurath's
four items, Tsu'zee's and Ferra's world drops.

Dire Maul is a level 60 dungeon, so Normal drops Rare at each stock item's own level (the shared doc Loot ladder:
"Normal, level 60 dungeons: stock, about 60"), Heroic is 66 Epic with the Heroic flag, then the three empowered steps
(ladders.py `VANILLA_DUNGEON`). A stock entry is the ladder's Normal tier (`base=`) and keeps its stock level and
required level (live `item_template` read 2026-12-07: Tendris's, Illyanna's and Kalendris's items 61 / 56 apart from
Tanglemoss Leggings 61 / 57 and Flamescarred Shoulders 62 / 57, the Prince's and Immol'thar's 62 / 57, Elder Magus
Pendant 61 / 56; Tanglemoss Leggings keeps its stock 57 requirement). All 35 stock rows are Bind on Pickup already.

Bosses (counts): Tendris Warpwood 5, Illyanna Ravenoak 4, Magister Kalendris 5, Prince Tortheldrin 11, Immol'thar 10
(35 in all; 33 altered stock entries, 2 new items).

**New items** (the Gnomeregan G1 B rule; QUESTIONS G1 A, ruled by the user 2026-12-07: a new item takes
its boss's highest stock item level, required level the item level - 5): Idol of the Ironbark 61 / 56 (Tendris's top),
Libram of the Shen'dralar 62 / 57 (the Prince's top). `TENDRIS` and `PRINCE` below are the one-line switches for G1 B
(the boss's lowest: Tendris 61, the Prince 62, the same here) or C (60). Both are relics: `like=` a stock relic of the
same subclass (verified live: class 4, Idol subclass 8 or Libram subclass 7, InventoryType 28), stats only, no Equip
(the Blackrock Depths Idol of the Wayward Princess shape).

**Quality** (the call "green items become rare on normal", hub ruling 115): the six Uncommon stock rows of the West
(Petrified Bark Shield, Stoneflower Staff, Well Balanced Axe, Gauntlets of Accuracy, Amplifying Cloak, Magically Sealed
Bracers) take `quality=RARE` on their Normal tier. The other 27 stock rows are Rare already. Heroic and up are Epic.

**Alters**: every stat line is restated (Stamina, a primary, the doc's secondaries; jewelry has no primary), so Hit,
Defense, Expertise, spell power, attack power, mana and health regen and every flat Equip go: the stock spell slots
fold into the budget (`absorbed_spell_slots`). Two stock rows carry a Fire resistance (Flamescarred Shoulders, Elder
Magus Pendant: 10): cleared on every tier (`fire_res=0`, the Blackrock Depths Rock Golem Bulwark way). Fluctuating
Cloak carries the random property 3458 on its live row (the HANDOFF read "all RandomProperty 0"): cleared
(`RandomProperty=0`, the Uldaman way). Quickdraw Gloves, the dungeon's Leather Tank piece, take a quarter more Stamina
(`extra_stamina=0.25`).

**Type or slot change**: Distracting Dagger 18392 is off-hand only today (InventoryType 22) and becomes One-hand (13,
`InventoryType=13`; class and subclass unchanged: the dagger stays a dagger); the BRD Black Steel Bindings
`InventoryType` column way.

**Effects** (dire_maul_effects.py, written by the DMG-FX1 work package; both `scale="budget"`, declared at the Heroic
tier, an effect item pays 0.7 of the budget and shares one unique-equipped limit category across its tiers):
Mindtap Talisman (Equip: your spells may restore mana) and Vigilance Charm (Use: Dodge rating for 15 sec, 2 min). No
other West item has an effect.

**Jewelry sets** (hub "Jewelry sets", rulings 117 and 123; the ItemSet rows and the bonus spells are
dire_maul_sets.py's): Evil Eye Pendant is a piece of Eye of the Demon (ItemSet 1014), Emerald Flame Ring of Emerald
Tempest (1015) and Elder Magus Pendant of Elder Magus's Guile (1016). `itemset=` goes on every tier (the server counts
worn pieces by `item_template.itemset`) and every tier pays the budget's 0.9 set discount. The ring is
unique-equipped across its tiers (QUESTIONS G3 A: `unique_equip=True`), so one ring cannot complete a set alone; the
two pendants need nothing (one neck slot).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. Two-secondary lines take the two-stat Even shapes (the order of the doc's two secondaries does
not matter to an Even shape), the two three-secondary lines the existing trio shapes (Chestplate of Tranquility
"Haste/Mastery/Versatility" 43, Robe of Everlasting Night "Crit/Haste/Mastery" 42). Jewelry and the primary-less tank
trinket carry secondaries only (`primary=None`, share 0). Vigilance Charm takes the rule-free "Dodge/Versatility (Any)"
(98), the HANDOFF's pick for a primary-less tank trinket.

**Shape this list needs that does not exist yet**: Distracting Dagger is an Agility dagger with Parry and Proc Chance.
Every Parry shape (55, 60, 77, 90, 99 ...) carries `item_shape_rule` kind 1 "primary is Strength" and the one rule-free
Parry pair is Parry/Versatility (83) or Parry/Mastery (104), so no existing shape fits (the three combinations the
HANDOFF 3.4 lists lack an Even shape too, and this is a fourth, found here): "Parry/Proc (Any)", the rule-free copy of
77 Parry/Proc, an Even pair (stat types 14, 33), like 83 Parry/Versatility (Any) and 104 Parry/Mastery (Any). INT
adds it in the one pending itemization file; `DAGGER_SHAPE` below is the one-line switch (the alternative is a
Strength dagger, which changes the doc's stat list).

**Weapon-tier role cells**: the weapons read their frozen cells (caster Intellect weapons the caster cells, the tank
Parry dagger the tank cell), no declared multiplier is needed at these levels (all in the 60-100 bucket on every tier:
the Blackrock Depths S2 below-60 correction does not apply). Stoneshatter needs no ammo (`ammo_type=NO_AMMO`).

**Sockets** (the doc names no per-item pick: designer questions in the STAGE-DMG-LIST-W report). The shared rule
(boss-rework-systems.md section 2): about one standalone armor piece or weapon per boss carries 1, two-handers,
trinkets, jewelry, relics and wands never, Normal tiers none (ladders.py). The first socket is red on damage and
healing gear and blue on tank gear. The socket bonus is a stock +4 rating (2874 Crit, 3267 Haste, 2871 Dodge, 2972
Block): Mastery and Cooldown Haste items take Haste, Versatility and Proc Chance items take Crit (no enchant exists for
the custom stats). Picks, one per boss:

    Tendris Warpwood     Warpwood Binding (Mail Agility waist)               red    +4 Crit
    Illyanna Ravenoak    Force Imbued Gauntlets (Plate Tank hands)           blue   +4 Dodge
    Magister Kalendris   Flamescarred Shoulders (Leather Agility shoulder)   red    +4 Haste
    Prince Tortheldrin   Eldritch Reinforced Legplates (Plate Strength legs) red    +4 Crit
    Immol'thar           Robe of Everlasting Night (Cloth Intellect chest)   red    +4 Crit
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .dire_maul_effects import mindtap_talisman_217043, vigilance_217045
from .ladders import VANILLA_DUNGEON

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE
EXTRA_STAMINA = 0.25  # "extra Stamina" on a tank piece: a quarter more than the tier's baseline

# The Normal item level of a new item per boss (QUESTIONS G1 A: the boss's highest stock item level, live
# item_template 2026-12-07; required level is the item level - 5, the DSL default). Change a boss's level here, one
# line (G1 B, the boss's lowest: the same two values; G1 C: 60 / 55).
TENDRIS = 61   # Petrified Bark Shield, Stoneflower Staff, Tanglemoss Leggings, Warpwood Binding: all 61 (stock)
PRINCE = 62    # the Prince's ten stock items: all 62 (stock)

# Dire Maul ItemSet ids (dire_maul_sets.py declares the rows; the `item_set` block, 1014-1017).
SET_EYE_OF_THE_DEMON = 1014
SET_EMERALD_TEMPEST = 1015
SET_ELDER_MAGUSS_GUILE = 1016

# Bows, guns and crossbows need no ammo (source/world/ranged_weapons.py, hunter-rework Q3). An item() declaration owns
# its entry, so it sets the column itself and the minted tiers copy it.
NO_AMMO = 0

# Distracting Dagger: an Agility dagger with Parry and Proc Chance has no existing shape (every Parry shape requires a
# Strength primary): the rule-free copy of 77 Parry/Proc, which INT adds (see the module docstring).
DAGGER_SHAPE = "Parry/Proc (Any)"
INVTYPE_ONE_HAND = 13  # InventoryType: Distracting Dagger is off-hand only (22) today

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Tendris Warpwood (one new item 61 / 56; four stock items 61 / 56, Tanglemoss Leggings 61 / 57)

# Uncommon today: Rare on Normal. Strength shield (Block / Mastery): off-hand, no socket.
item("dmaul_petrified_bark_shield", base=18352, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Block/Mastery")
# Uncommon today: Rare on Normal. Two-hander: no socket. Caster staff cell.
item("dmaul_stoneflower_staff", base=18353, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit (Solo)")
# Stock required level 57 (a stock quirk: kept).
item("dmaul_tanglemoss_leggings", base=18390, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/CDH")
# Tendris's pick: one red socket, Crit bonus.
item("dmaul_warpwood_binding", base=18393, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# New: the restoration druid relic (stats only; Idol of Longevity's look).
item("dmaul_idol_of_the_ironbark", name="Idol of the Ironbark", like=23004, ilvl=TENDRIS, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Haste/Versatility")

# ---------------------------------------------------------------------------------------------------------------------
# Illyanna Ravenoak (four stock items; Ferra drops a world pool)

# Uncommon today: Rare on Normal.
item("dmaul_well_balanced_axe", base=18347, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Versatility (Solo)")
# Uncommon today: Rare on Normal. The stock Hit goes (the slot is absorbed).
item("dmaul_gauntlets_of_accuracy", base=18349, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Proc")
# Plate Tank hands (Defense goes): Strength, Dodge, Versatility. Illyanna's pick: one blue socket, Dodge bonus.
item("dmaul_force_imbued_gauntlets", base=18383, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Versatility",
     sockets=(B,), socket_bonus=BONUS_DODGE_4)
item("dmaul_padres_trousers", base=18386, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# Magister Kalendris (five stock items; Flamescarred Shoulders 62 / 57)

# Intellect caster trinket. Equip: your spells may restore mana (dire_maul_effects.py, DMG-FX1).
item("dmaul_mindtap_talisman", base=18371, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="CDH (Solo)",
     spells=(equip_spell(mindtap_talisman_217043, scale="budget"),))
# Kalendris's pick: one red socket, Haste bonus. The stock Fire resistance goes.
item("dmaul_flamescarred_shoulders", base=18374, fire_res=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Neck, Elder Magus's Guile (ItemSet 1016): secondaries only; the stock Fire resistance goes.
item("dmaul_elder_magus_pendant", base=18397, itemset=SET_ELDER_MAGUSS_GUILE, fire_res=0, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Crit/CDH", primary_share=0)
# Uncommon today: Rare on Normal.
item("dmaul_amplifying_cloak", base=18350, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Proc")
# Uncommon today: Rare on Normal. Plate Tank wrist: Strength, Parry, Mastery.
item("dmaul_magically_sealed_bracers", base=18351, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Parry/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# Prince Tortheldrin (one new item 62 / 57; ten stock items 62 / 57; the Prince dies before Immol'thar, ruling 47)

# Leather Intellect chest: three secondaries, the Even trio.
item("dmaul_chestplate_of_tranquility", base=18373, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Mastery/Versatility")
item("dmaul_bracers_of_the_eclipse", base=18375, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/CDH")
item("dmaul_timeworn_mace", base=18376, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Mastery (Solo)")
item("dmaul_silvermoon_leggings", base=18378, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/CDH")
# The Prince's pick: Plate Strength legs, one red socket, Crit bonus.
item("dmaul_eldritch_reinforced_legplates", base=18380, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Haste",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# The live row carries a random property (3458): cleared.
item("dmaul_fluctuating_cloak", base=18382, RandomProperty=0, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Dodge/Versatility")
# A crossbow needs no ammo.
item("dmaul_stoneshatter", base=18388, ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery (Solo)")
# Off-hand only today: now One-hand (InventoryType 13), still a dagger. Agility, Parry, Proc Chance (new shape).
item("dmaul_distracting_dagger", base=18392, InventoryType=INVTYPE_ONE_HAND, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary=DAGGER_SHAPE)
# Ring, Emerald Tempest (ItemSet 1015), unique-equipped across its tiers (G3 A): secondaries only.
item("dmaul_emerald_flame_ring", base=18395, itemset=SET_EMERALD_TEMPEST, unique_equip=True, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Haste/Mastery", primary_share=0)
# Intellect main-hand sword (caster cell).
item("dmaul_mind_carver", base=18396, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Versatility (Solo)")
# New: the holy paladin relic (stats only; Libram of Zeal's look).
item("dmaul_libram_of_the_shendralar", name="Libram of the Shen'dralar", like=27949, ilvl=PRINCE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# Immol'thar (ten stock items; Immol'thar is the hard mode boss, his hard mode items are dire_maul_hard_mode.py's)

# Tank trinket with no primary: Dodge, Versatility. Use: Dodge rating for 15 sec, 2 min (dire_maul_effects.py).
item("dmaul_vigilance_charm", base=18370, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Dodge/Versatility (Any)", primary_share=0,
     spells=(use_spell(vigilance_217045, scale="budget"),))
# Caster dagger (the caster one-hand cell).
item("dmaul_blade_of_the_new_moon", base=18372, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Proc (Solo)")
# The dungeon's one Leather Tank piece: Agility, Dodge, extra Stamina.
item("dmaul_quickdraw_gloves", base=18377, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Dodge (Solo)", extra_stamina=EXTRA_STAMINA)
item("dmaul_odious_greaves", base=18379, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Proc")
# Neck, Eye of the Demon (ItemSet 1014): secondaries only.
item("dmaul_evil_eye_pendant", base=18381, itemset=SET_EYE_OF_THE_DEMON, ladder=VANILLA_DUNGEON,
     primary=None, secondary="CDH/Versatility", primary_share=0)
item("dmaul_bile_etched_spaulders", base=18384, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Parry/CDH")
# Immol'thar's pick: Cloth Intellect chest, three secondaries (the Even trio), one red socket, Crit bonus.
item("dmaul_robe_of_everlasting_night", base=18385, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
item("dmaul_cloak_of_the_cosmos", base=18389, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/CDH")
item("dmaul_eyestalk_cord", base=18391, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Versatility/Proc")
item("dmaul_demon_howl_wristguards", base=18394, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Versatility")
