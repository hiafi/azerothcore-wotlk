"""
The T1 world boss list items (the gear stage of the world bosses build, after the Uldaman, Gnomeregan and Zul'Farrak
precedents): the 22 approved list items of Azuregos and Lord Kazzak (docs/dungeons/world-bosses-t1-rework.md ## Loot
"Final list", approved 2026-11-25, rulings 45 to 48; copied in docs/dungeons/raid-loot-t1.md "### T1 world bosses").
Out of scope here: every loot table (the build's L work package wires `world_bosses_t1_loot.py` and removes Azuregos's
generic pools and Kazzak's 9.5% world drop), The Eye of Shadow 18665 (an Epic item level 71 trinket-slot item that stays
outside ruling 46), Mature Blue Dragon Sinew, Eskhandar's Right Claw 18203 (Magmadar, Molten Core), the Collar 18205,
and every effect spell, script, creature and C++ (nothing new is needed).

Rulings of the gear stage (user 2026-12-02, G1 to G11 all as recommended):
  G1  Epic at item level 66, as stock (not Rare): every item passes `ilvl=66`, Epic and required level 60 (the 15 stock
      entries whose level is 67 to 71 today are re-leveled down; 17112, 18202, 18204, 18543 and 19135 are 66 already)
  G2  a dedicated single-tier ladder `WORLD_BOSS_T1` (ladders.py) with the green tooltip line "Normal"
  G3  one socket per boss: the Leggings of Arcane Supremacy and the Legplates of the Tainted Scar, red, +4 rating
  G4  look donors Abyssal Mail Pauldrons 20680 and Abyssal Plate Legguards 20671
  G5  Typhoon is retyped from a Two-Hand Sword (class 2, subclass 8) to a Two-Hand Staff (subclass 10); the model stays
  G6  Empyrean Demolisher Strength + Versatility; Eskhandar's Left Claw Agility + Cooldown Haste (not the live
      conversion, so no `itemization="live"`)
  G7  `unique_equip=False` on both effect items: no ItemLimitCategory row is minted
  G8  the stock Haste proc (21165) and Eskhandar's Rake (22639) stay as stock flat spells, with the 0.7 effect discount
  G9  Eskhandar's Pelt is not a set piece (`itemset` 0 stays); the Left Claw stays in set 261 "Spirit of Eskhandar"
  G10 mod-dpssim is not touched (the build reruns refhealth_gear.py after the gear merges)
  G11 the name "Soulbinder Chain Spaulders" is kept

A stock entry is the ladder's one Normal tier (`base=`): it keeps its id, name, icon, look, slot and set and only its
owned columns are rewritten (stats, armor, damage, the level columns the declaration passes, sockets, spells and the
columns below). Stats are never passed, only shapes. Every item carries the budget's Stamina, so only the primary and
the secondaries are listed. Hit, Defense, Spell Power, Attack Power and MP5 as stats are gone and the resistances are
dropped on three of the six stock rows that carry one (`*_res=0`: Leggings of Arcane Supremacy frost and arcane 10,
Doomhide Gauntlets fire and shadow 8, Amberseal Keeper all five at 5); gear G13 B keeps the three flavor resistances
as stock (Unmelting Ice Girdle frost 16, Infernal Headcage fire and shadow 10, Blazefury Medallion fire 12). Buy and
sell prices, durability and disenchant stay as copied (IV9). No stock row carries a random property, a random suffix
or a limit category.

Bosses (counts): Azuregos 10, Lord Kazzak 12 (22 in all; 20 stock entries altered, 2 new items). Both lists are the
stock pools already, so no stock item moves to another boss.

Jewelry (the Blazefury Medallion and the Ring of Entropy) carries secondaries only (`primary=None`, share 0): the stock
Agility of the Medallion is gone. Every Solo secondary is declared (an omitted `secondary=` picks Crit (Solo), the level
60 curve LS2 rule): Cooldown Haste (Solo) is spelled `CDH (Solo)`.

**Kept stock effects** (G8 A; the stock spells are flat, the same on the one tier, and each effect item pays 0.7 of the
budget, EFFECT_BUDGET_MULT):
  - Empyrean Demolisher 17112 (`keep_spells=True`): slot 1, Chance on hit, Haste 21165 (ppm 1.5; MOD_RATING haste, 212
    rating for 10 sec, about 21% Haste during the buff and about 5% on average)
  - Eskhandar's Left Claw 18202 (`keep_spells=True`): slot 1, Chance on hit, Eskhandar's Rake 22639 (ppm 2.5; a Physical
    bleed of about 150 damage over 30 sec and a 62% slow, which both bosses' snare-immune kits ignore)
Every other stock spell slot folds into the budget (`absorbed_spell_slots`, the default): the Attack Power Equips of the
Puissant Cape 14049 and the Doomhide Gauntlets 15809, the MP5 Equips of the Fang of the Mystics 21362, the Snowblind
Shoes 21363 and the Amberseal Keeper 21636, and the crit rating Equips of the Eskhandar's Pelt 7597, the Blacklight
Bracer 18384 and the Ring of Entropy 18384. The stock rows keep the slots in the database (the server clears them at
boot, `item_emit.py`); the materialized itemization row absorbs them.

**Weapons read small.** Weapon stats are DPS led and the role cells are frozen (`item_role_cells.lock`: caster 21, 17
and 26, physical 13, 22 and 17, tank 17, all at quality 3 and 4 in the 60-100 bucket, so no cell is appended). A
caster weapon (Fang of the Mystics, Amberseal Keeper) takes the physical budget and carries its Spell Power from its DPS
(weapon scaling WS0b, off budget); the two kept-effect weapons pay 0.7 of their cell, so the Demolisher is about 7
Strength and 3 Versatility and the Left Claw (also under the set 261 discount of 0.9) about 6 Agility and 2 Cooldown
Haste: the designer's own G6 outcome. Typhoon (the tank cell 17) is a Two-Hand Staff for druids; the in-game animation
of a staff on a sword model is a deploy-day playtest line.

**Set 261 "Spirit of Eskhandar"** has the two claws only (the Right Claw 18203 is Magmadar's, in Molten Core): the Left
Claw stays a member through `base=` and so pays the 0.9 set discount; Eskhandar's Pelt 18204 is not in it (`itemset` 0)
and no ItemSet.dbc row is edited. The Left Claw, the Drape of Benediction and the Pelt keep their stock `maxcount` 1.

**Sockets** (G3 A). One standalone armor piece per boss, never jewelry, tank gear or a weapon; the socket takes 8 budget
points at item level 66. The socket bonus is a stock +4 rating (2874 Crit, 3267 Haste):

    Azuregos      Leggings of Arcane Supremacy (Cloth Intellect legs)    red   +4 Haste
    Lord Kazzak   Legplates of the Tainted Scar (Plate Strength legs)    red   +4 Crit

**The two new items** copy a stock look (`like=`, look only: class, subclass, display, material, sheath, inventory type,
delay, bonding) and are Bind on Pickup: Soulbinder Chain Spaulders (Mail shoulder, Abyssal Mail Pauldrons 20680) and
Legplates of the Tainted Scar (Plate legs, Abyssal Plate Legguards 20671). Neither donor is another declaration's
`like=` or a look donor of `lib/crafting_sets_data.py`; the visuals are unverified offline. A new item's required level
defaults to the item level minus 5 (61), which a level 60 cap cannot wear: `required_level=60`.
"""

from lib.dsl.items import Quality, Socket, item
from lib.item_variants import SOLO_PRIMARY_SHARE

from .ladders import WORLD_BOSS_T1

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
EPIC = Quality.EPIC  # G1 A: every stock row is Epic already; the two new items state it
ILVL = 66  # T1 normal (spec ruling 46); stock levels run 66 to 71
REQUIRED_LEVEL = 60  # a new item would default to ilvl - 5 = 61, above the level 60 cap
STAFF = 10  # item_template class 2 subclass: Two-Hand Staff (Typhoon is subclass 8, a Two-Hand Sword, today)

# The two spec rows that list a primary only ("Strength; keeps its haste proc", "Agility; keeps Eskhandar's Rake") are
# primary-led: the share the level 60 curve (LS2, `SOLO_PRIMARY_SHARE`, 8000) gives a primary-only Rare or Epic, with
# the Solo secondary G6 names, so an LS2 change moves these two with every other primary-only Epic. The other 20 items
# take the default 6000 (equal points in both).
PRIMARY_LED = SOLO_PRIMARY_SHARE

R = Socket.RED

# ---------------------------------------------------------------------------------------------------------------------
# Azuregos (10 stock items; the stock levels are 66 to 71, the five that are 66 already declare no level)

# Cloth head: Intellect, Crit, Versatility (its stock Spell Power is a dead stat the shapes replace).
item("wbt1_crystal_adorned_crown", base=19132, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Intellect (Solo)", secondary="Crit/Versatility")
# Cloth cloak: Spirit, Crit, Cooldown Haste; keeps its stock maxcount 1 (unique).
item("wbt1_drape_of_benediction", base=18208, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Spirit (Solo)", secondary="Crit/CDH")
# Cloth cloak: Strength, Crit, Haste; Hit and the stock Attack Power Equip (14049) go.
item("wbt1_puissant_cape", base=18541, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Strength (Solo)", secondary="Crit/Haste")
# Plate Strength tank belt: Strength, Dodge, Parry; Defense goes, no socket; keeps its frost resistance (G13 B).
item("wbt1_unmelting_ice_girdle", base=18547, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Strength (Solo)", secondary="Dodge/Parry")
# G3 A: Azuregos's one socket, red with a +4 Haste bonus (8 budget points); the frost and arcane resistances go.
item("wbt1_leggings_of_arcane_supremacy", base=18545, ilvl=ILVL, frost_res=0, arcane_res=0, ladder=WORLD_BOSS_T1,
     primary="Intellect (Solo)", secondary="Haste/Mastery", sockets=(R,), socket_bonus=BONUS_HASTE_4)
# The stock MP5 Equip (21363) folds into the budget.
item("wbt1_snowblind_shoes", base=19131, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Spirit (Solo)", secondary="Haste/CDH")
# The caster dagger: Intellect and Crit, its Spell Power from its DPS; the stock MP5 Equip (21362) folds in.
item("wbt1_fang_of_the_mystics", base=17070, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Intellect (Solo)", secondary="Crit (Solo)")
# G6 B: Agility and Cooldown Haste (not the live conversion); keeps Eskhandar's Rake (22639, 2.5 ppm) and set 261
# (the 0.9 set discount); keeps its stock maxcount 1. Both bosses are snare-immune, so the Rake is decoration there.
item("wbt1_eskhandars_left_claw", base=18202, keep_spells=True, unique_equip=False, ladder=WORLD_BOSS_T1,
     primary="Agility (Solo)", secondary="CDH (Solo)", primary_share=PRIMARY_LED)
# G5 A: the Two-Hand Sword (subclass 8) becomes a Two-Hand Staff (subclass 10), the model stays: the Agility, Dodge tank
# staff of the bears. Parry goes; the pipeline emits the Item.dbc row for the changed subclass. G17 B: sword swing
# sounds on the sword model (SoundOverrideSubclass 8, the stock precedent Soul Harvester 20536).
item("wbt1_typhoon", base=18542, ilvl=ILVL, subclass=STAFF, SoundOverrideSubclass=8, ladder=WORLD_BOSS_T1,
     primary="Agility (Solo)", secondary="Dodge (Solo)")
# A wand (ranged, so no Spell Power from DPS): Intellect and Crit.
item("wbt1_cold_snap", base=19130, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Intellect (Solo)", secondary="Crit (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Lord Kazzak (10 stock items and the 2 new ones, item level 66, required level 60)

# Mail head: Intellect, Crit, Haste; keeps its fire and shadow resistances (G13 B).
item("wbt1_infernal_headcage", base=18546, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Intellect (Solo)", secondary="Crit/Haste")
# New: the Mail Agility shoulder the lists lacked (slot multiplier 0.75).
item("wbt1_soulbinder_chain_spaulders", name="Soulbinder Chain Spaulders", like=20680, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=WORLD_BOSS_T1,
     primary="Agility (Solo)", secondary="Crit/Mastery")
# Agility and Crit; not a set piece (`itemset` 0, G9 A); keeps its stock maxcount 1 (unique). The stock crit rating
# Equip (7597) folds into the budget.
item("wbt1_eskhandars_pelt", base=18204, ladder=WORLD_BOSS_T1,
     primary="Agility (Solo)", secondary="Crit (Solo)")
# The stock crit rating Equip (18384) folds into the budget.
item("wbt1_blacklight_bracer", base=19135, ladder=WORLD_BOSS_T1,
     primary="Spirit (Solo)", secondary="Crit/Mastery")
# The stock Attack Power Equip (15809) folds into the budget; the fire and shadow resistances go.
item("wbt1_doomhide_gauntlets", base=18544, ilvl=ILVL, fire_res=0, shadow_res=0, ladder=WORLD_BOSS_T1,
     primary="Agility (Solo)", secondary="Crit/Haste")
# A Leather belt: Intellect, Crit, Haste.
item("wbt1_flayed_doomguard_belt", base=19134, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Intellect (Solo)", secondary="Crit/Haste")
# Intellect, Crit, Proc Chance.
item("wbt1_fel_infused_leggings", base=19133, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary="Intellect (Solo)", secondary="Crit/Proc")
# New: the Plate Strength piece the lists lacked. G3 A: Kazzak's one socket, red with a +4 Crit bonus.
item("wbt1_legplates_of_the_tainted_scar", name="Legplates of the Tainted Scar", like=20671, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=WORLD_BOSS_T1,
     primary="Strength (Solo)", secondary="Crit/Versatility", sockets=(R,), socket_bonus=BONUS_CRIT_4)
# A neck: secondaries only, the stock Agility is gone; keeps its fire resistance (G13 B).
item("wbt1_blazefury_medallion", base=17111, ilvl=ILVL, ladder=WORLD_BOSS_T1,
     primary=None, secondary="Crit/Haste", primary_share=0)
# A ring: secondaries only. The stock crit rating Equip (18384) folds into the budget.
item("wbt1_ring_of_entropy", base=18543, ladder=WORLD_BOSS_T1,
     primary=None, secondary="Crit/Mastery", primary_share=0)
# G6 A: Strength and Versatility; keeps its stock Haste proc (21165, 1.5 ppm, 0.7 of the cell). An InventoryType 13
# one-hand mace (either hand).
item("wbt1_empyrean_demolisher", base=17112, keep_spells=True, unique_equip=False, ladder=WORLD_BOSS_T1,
     primary="Strength (Solo)", secondary="Versatility (Solo)", primary_share=PRIMARY_LED)
# The Spirit and Mastery two-hand staff (its Spell Power from its DPS); the stock MP5 Equip (21636) folds into the
# budget and the five resistances go.
item("wbt1_amberseal_keeper", base=17113, ilvl=ILVL, fire_res=0, nature_res=0, frost_res=0, shadow_res=0, arcane_res=0,
     ladder=WORLD_BOSS_T1, primary="Spirit (Solo)", secondary="Mastery (Solo)")
