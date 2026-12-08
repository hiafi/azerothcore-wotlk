"""
The Dire Maul North list items, second half (LIST-N2, Dire Maul gear stage): the 31 approved list items of Guard
Slip'kik, Captain Kromcrush and King Gordok (docs/dungeons/dire-maul-rework.md ## Loot, calls approved 2026-12-06, hub
rulings 115, 117, 118, 120 and 122; copied in docs/dungeons/dungeon-loot-vanilla.md "### Dire Maul"). Guard Mol'dar,
Stomper Kreeg and Guard Fengus are LIST-N1's (dire_maul_north_1.py), East and West have their own files. Out of scope
here: every loot table, chest and loot mode (the build's loot work package: the Guards' pool split by guard, the chest's
20 items moved, Cho'Rush's four joining the King), the hard mode items, the quest items and the tribute chest's
consumables.

Dire Maul is a level 60 dungeon, so the ladder is `VANILLA_DUNGEON` (ladders.py): Normal at each stock item's own level
(Rare), Heroic 66 Epic with the Heroic flag, then the three empowered steps 76 / 86 / 96 Epic (required 60). A stock
entry is the ladder's Normal tier (`base=`) and keeps its stock level and required level (60 / 55 to 63 / 58 here).
Quality (hub ruling 115, "green items become rare on normal"): the six Uncommon stock rows (Robe of Combustion, Modest
Armguards, Oddly Magical Belt, Carrion Scorpid Helm, Scarab Plate Helm, Skullcracking Mace) take `quality=RARE` on
Normal; every other stock row is Rare already, and **Treant's Bane stays Epic on Normal** (63 / 58, the list's own
note: `quality` is left alone on it).

Bosses (counts): Guard Slip'kik 8, Captain Kromcrush 8, King Gordok 15 (31 in all: 30 altered stock entries, 1 new
item). The chest's moved items are on their new boss's list: Oddly Magical Belt, Carrion Scorpid Helm and Mindsurge
Robe (Slip'kik); Skullcracking Mace, Ogre Forged Hauberk and Gordok Bracers of Power plus Scarab Plate Helm
(Kromcrush); Treant's Bane and Rod of the Ogre Magi (the King), and Cho'Rush's four (Mana Channeling Wand, Cho'Rush's
Blade, Observer's Shield, Insightful Hood) join the King's list.

**New item.** Libram of the Challenge (King Gordok, a protection relic) copies a stock libram's look (`like=24386`:
class 4, subclass 7, InventoryType 28, no spell slot is copied) and takes the King's highest stock item level, 63 / 58
(QUESTIONS G1 A, ruled 2026-12-07: `GORDOK` below is the one-line switch; the King's lowest stock level,
Cho'Rush's items, would be 61 / 56). It is Bind on Pickup. A relic carries stats only: Strength, Parry and Versatility
on the rule-free "Parry/Versatility (Any)" shape (83), the Stockade's Strength shield cloak pick.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. Two-secondary lines take the two-stat Even shapes, three-secondary lines the trio shapes
(Crit/Haste/Mastery 42 for the Hood, the Crown and the Rod; Dodge/Parry/Mastery 100 for Kromcrush's Chestplate). The
ring carries secondaries only (`primary=None`, share 0).

**Shapes this file needs that do not exist yet** (the integration adds them from id 105, in one pending itemization
SQL file, the Stockade's way): "Crit/Haste/Proc" (Barbarous Blade, Leggings of Destruction) and "Crit/Mastery/Proc"
(Treant's Bane), both Even trio shapes (kind 1, three stats, the Crit/Haste/Mastery 42 distribution); 68 "Proc/Crit/
Mastery, Proc lead" is a lead split, not Even, so it does not do. The lib test runs against a scratch copy of them
(`PENDING_SHAPES`).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot): every stat line is
restated. Dead lines go: the flat Equip spell slots (Robe of Combustion, Modest Armguards, Oddly Magical Belt,
Carrion Scorpid Helm, Mana Channeling Wand, Cho'Rush's Blade, Barbarous Blade, Mindsurge Robe: eight slots, folded
through `absorbed_spell_slots`), the stock Spell Power lines (Denwatcher's Shoulders, Sublime Wristguards, Insightful
Hood, Boots of the Full Moon, Bracers of Prosperity, Harmonious Gauntlets, Rod of the Ogre Magi, Brightly Glowing
Stone), Defense (Monstrous Glaive, Kromcrush's Chestplate), Expertise (Mugger's Belt), the stray primaries (Intellect
on the plate helm, Agility on the mace, Intellect and Strength on the mail chest, Strength on the ring, Intellect on
the Hood and the legs, Spirit on the crown, the shield and the staff) and the Parry on the glaive. No item keeps a
stock effect and none is rebuilt.

**Weapon-tier role cells.** Every stock level here is 60 or more, so every tier (Normal 60-63 and Heroic up) reads the
same 60-100 cell and no ladder step crosses an item level bucket: no `budget_mult` or `extra_dps` is declared (the
Blackrock bucket-step multipliers are for items below level 60). The caster pieces (the wand, the staff, the shield
and the held off-hand) and the physical weapons take the cells their shapes pick; the report lists each DPS against
stock.

**Jewelry set.** Band of the Ogre King is Vigor of the Ogre King's second piece (ItemSet 1017, Band of Vigor from
Lethtendris East being the first, dire_maul_sets.py): `itemset=1017` on every tier (the server counts worn pieces by
`item_template.itemset`) and `unique_equip=True` (QUESTIONS G3 A, ruled 2026-12-07: one limit category
across its tiers, so a ring worn twice cannot complete the set alone). Every tier pays the 0.9 set discount.

**Sockets.** The doc names no pick; the shared rule (boss-rework-systems section 2: about one standalone armor piece
or weapon per boss, from Heroic up; two-handers, trinkets, jewelry, relics and wands none) is applied and every pick
is a designer question (the STAGE-DMG-LIST-N2 report). All three are red, with the stock +4 rating bonus by the first
secondary (2874 Crit, 3267 Haste; Mastery and Cooldown Haste take Haste, Versatility and Proc Chance take Crit).
A socket costs the Heroic tier about as much budget as the step up from a 62-63 Normal item gives, so a socketed
piece whose stock level is 62 or 63 would read a point or two less primary on Heroic than on Normal (Kromcrush's
Chestplate Strength 27 to 26, Grimy Metal Boots 20 to 19, Leggings of Destruction Agility 28 to 26, the Crown of the
Ogre King 28 to 26); the picks are the lowest-level standalone pieces of each boss, whose Heroic tier never reads
less:

    Guard Slip'kik     Denwatcher's Shoulders (Mail Intellect shoulder, 60)  red  +4 Haste
    Captain Kromcrush  Scarab Plate Helm (Plate Strength head, 60)           red  +4 Haste
    King Gordok        Insightful Hood (Leather Spirit head, 61)             red  +4 Crit
"""

from lib.dsl.items import Quality, Socket, item

from .ladders import VANILLA_DUNGEON

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # the six Uncommon stock rows (hub ruling 115: green items become rare on normal)

# The Normal item level of a new item per boss (QUESTIONS G1 A, ruled by the user 2026-12-07): the boss's
# highest stock item level (live item_template 2026-12-07), required level the item level - 5 (the DSL default). Only
# King Gordok gets a new item here; the other two are the records G1 B / C would read. G1 B would make GORDOK 61.
SLIPKIK = 62    # Mindsurge Robe 62 / 57 (the boss's highest; no new item)
KROMCRUSH = 63  # Gordok Bracers of Power 63 / 58 (the boss's highest; no new item)
GORDOK = 63     # Barbarous Blade, Grimy Metal Boots, Brightly Glowing Stone ... Treant's Bane 63 / 58

# The two Even trio shapes that do not exist yet (see the module docstring): the integration adds them from id 105.
SHAPE_CRIT_HASTE_PROC = "Crit/Haste/Proc"
SHAPE_CRIT_MASTERY_PROC = "Crit/Mastery/Proc"

SET_VIGOR_OF_THE_OGRE_KING = 1017  # ItemSet 1017 (dire_maul_sets.py), pieces: Band of Vigor and Band of the Ogre King

R = Socket.RED

# ---------------------------------------------------------------------------------------------------------------------
# Guard Slip'kik (stock item levels 60 / 55 to 62 / 57; the caster pieces of the Guards' pool, the chest's three)

# Stock Uncommon: Rare on Normal. The stock flat Equip folds away.
item("dmaul_robe_of_combustion", base=18450, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Proc")
item("dmaul_heliotrope_cloak", base=18496, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Mastery")
item("dmaul_sublime_wristguards", base=18497, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Haste")
# The boss's one socket: red, +4 Haste (the Mastery and Cooldown Haste picks take Haste).
item("dmaul_denwatchers_shoulders", base=18494, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Mastery/CDH",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Stock Uncommon: Rare on Normal. The stock flat Equip folds away.
item("dmaul_modest_armguards", base=18458, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Proc")
# From the chest. Stock Uncommon: Rare on Normal.
item("dmaul_oddly_magical_belt", base=18475, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/CDH")
# From the chest. Stock Uncommon: Rare on Normal.
item("dmaul_carrion_scorpid_helm", base=18479, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/CDH")
# From the chest. Spirit, Haste, Cooldown Haste; the stock Intellect 45 and its Equip go.
item("dmaul_mindsurge_robe", base=18532, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# Captain Kromcrush (stock item levels 60 / 55 to 63 / 58; the chest's four)

item("dmaul_monstrous_glaive", base=18502, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Dodge/Mastery")
# The three-tank-stat chest (shape 100).
item("dmaul_kromcrushs_chestplate", base=18503, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Parry/Mastery")
item("dmaul_muggers_belt", base=18505, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery/Proc")
item("dmaul_boots_of_the_full_moon", base=18507, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Versatility")
# Stock Uncommon, was Intellect on plate: now Strength. Rare on Normal. The boss's one socket: red, +4 Haste.
item("dmaul_scarab_plate_helm", base=18480, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# From the chest. Stock Uncommon: Rare on Normal.
item("dmaul_skullcracking_mace", base=18481, quality=RARE, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Mastery (Solo)")
# From the chest.
item("dmaul_ogre_forged_hauberk", base=18530, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery/Proc")
# From the chest.
item("dmaul_gordok_bracers_of_power", base=18533, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# King Gordok (stock item levels 61 / 56 to 63 / 58; Cho'Rush's four join his list)

# Cho'Rush's stock list: the wand; the stock flat mana regen Equip folds away.
item("dmaul_mana_channeling_wand", base=18483, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="CDH (Solo)")
# Cho'Rush's stock list.
item("dmaul_chorushs_blade", base=18484, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Versatility (Solo)")
# Cho'Rush's stock list: the caster shield (Intellect; the stock Spirit goes).
item("dmaul_observers_shield", base=18485, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Versatility")
# Cho'Rush's stock list: the stock Intellect-and-Spell-Power mix goes. The King's one socket: red, +4 Crit.
item("dmaul_insightful_hood", base=18490, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# A three-secondary two-hander with no Even shape (Crit / Haste / Proc): the new "Crit/Haste/Proc".
item("dmaul_barbarous_blade", base=18520, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary=SHAPE_CRIT_HASTE_PROC)
item("dmaul_grimy_metal_boots", base=18521, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Dodge/Versatility")
# Vigor of the Ogre King's second piece (Band of Vigor is Lethtendris's): set 1017 on every tier, unique across tiers.
item("dmaul_band_of_the_ogre_king", base=18522, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Crit/Proc", primary_share=0,
     itemset=SET_VIGOR_OF_THE_OGRE_KING, unique_equip=True)
item("dmaul_brightly_glowing_stone", base=18523, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/CDH")
# Three secondaries with no Even shape (Crit / Haste / Proc): the new "Crit/Haste/Proc".
item("dmaul_leggings_of_destruction", base=18524, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary=SHAPE_CRIT_HASTE_PROC)
item("dmaul_bracers_of_prosperity", base=18525, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Mastery/Versatility")
item("dmaul_crown_of_the_ogre_king", base=18526, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Haste/Mastery")
item("dmaul_harmonious_gauntlets", base=18527, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Versatility")
# New: the protection relic (stats only, no Equip), the King's highest stock level (G1 A).
item("dmaul_libram_of_the_challenge", name="Libram of the Challenge", like=24386, ilvl=GORDOK, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Parry/Versatility (Any)")
# From the tribute chest's stock list. Stays Epic on Normal (no `quality=`): 63 / 58. Strength, Crit, Mastery and Proc
# Chance have no Even shape: the new "Crit/Mastery/Proc".
item("dmaul_treants_bane", base=18538, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary=SHAPE_CRIT_MASTERY_PROC)
# From the tribute chest's stock list.
item("dmaul_rod_of_the_ogre_magi", base=18534, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/Haste/Mastery")
