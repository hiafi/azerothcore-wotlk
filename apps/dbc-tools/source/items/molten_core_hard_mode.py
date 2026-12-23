"""
The fifteen Molten Core hard mode items (docs/dungeons/molten-core-rework.md ## Loot, "Hard mode: Ragnaros" and "Hard
mode: Hydraxian Waterlords"; the gear HANDOFF section 20): Ragnaros's five trinkets (rulings 107 and 110: one per 10
players, minimum 1, on a hard mode kill) and the ten Hydraxian Waterlords pieces Duke Hydraxis sells for 20 embers each
(rulings 27, 109 and 113; the vendor rows are LIST-C's source/items/molten_core_vendor.py). No loot tables here (the
raid build wires them); the list items are molten_core_list_a.py, _b.py and _c.py.

Every item is new, on the one-tier hard mode ladder (`raid_t1_hard_mode`: 81 Epic, required level 60, label "Hard
Mode"; ladders.py), Bind on Pickup, pays 0.7 of the budget (the effect discount, the default) and is **not**
unique-equipped (G22, the Zul'Gurub Z15 ruling: one tier, no limit category). Keys `mchm_` (HANDOFF section 14.3),
declared in the doc's order: the five Ragnaros trinkets, then the ten Hydraxian pieces.

**Looks** (`like=`, look only, verified live 2026-12-22: class, subclass and slot match; HANDOFF section 14.8): the
trinkets take raid drops of Blackwing Lair, Ahn'Qiraj and the world dragons (GEAR-FACTS section 5's spares plus Shard of
the Fallen Star for the meteor), the rest stock items of the slot no declaration owns or looks like. None is another
declaration's base or look, a quest reward alter, a crafted set's look, a Molten Core drop, one of this stage's 58
bases, the two BWL ids 19339 and 19342, or an item an unbuilt design's doc names. None checked in game.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The ring, the neck and the tank trinket carry secondaries only (`primary=None`, share 0; the
tank trinket the "(Any)" Parry/Versatility shape 83, the ring shape 116 Haste/CDH/Proc from WP-0's shape rev).

**Effects**: molten_core_hard_mode_effects.py (the `molten_core_items` reservation, HM slice 224680-224759). One tier,
so every effect is declared flat at 81: no `scale=`, no copies (G15).

**Sockets** (HANDOFF section 20, G17): one each on the Mantle of the Seven Brands (red, +4 Haste), Tidecarver (blue,
+4 Dodge: tank gear), Waterlord's Scepter (red, +4 Crit), the Mantle of the Rising Tide (red, +4 Haste) and the Bracers
of the Seven Embers (blue, +4 Dodge); none on the trinkets, the ring, the neck or the thrown weapon. Each bonus is the
first secondary's stock +4 (Cooldown Haste and Mastery take Haste's).

**Declared multipliers**: Tidecarver and the Waterlord's Scepter `budget_mult=0.6` (HM_SOCKETED_THIN_MULT, the
Blackrock Depths / Zul'Farrak / Gnomeregan / Stockade precedent: a socketed hard mode one-hander with an effect pays its
socket out of a thin cell budget; on their live cells, 0.4389 and 0.3115, the Scepter had 1 Intellect, 1 Crit and 1
Proc Chance and Tidecarver 4 Strength, 3 Dodge and 2 Versatility). Frozen Ember declares `extra_dps=THROWN_BASELINE_DPS`
(0.0, the Blackrock Spire fix pass, the Razorfen Kraul precedent): the 60-100 thrown cell (+11% DPS, fit on TBC thrown
items that carry no stats) spends the whole discounted budget on DPS and leaves it 0 Agility and 0 Cooldown Haste.
"""

from lib.dsl.items import Socket, equip_spell, item, use_spell

from .ladders import RAID_T1_HARD_MODE
from .molten_core_hard_mode_effects import (
    bracers_of_the_seven_embers_224706,
    brand_of_the_seven_runes_224684,
    cauterizing_ember_224711,
    cooled_magma_heart_224688,
    frozen_ember_224698,
    heart_of_the_living_flame_224686,
    living_meteor_224682,
    mantle_of_the_rising_tide_224702,
    mantle_of_the_seven_brands_224691,
    pearl_of_quenched_embers_224704,
    purging_flame_signet_224693,
    splitting_blow_224680,
    tidecarver_224695,
    waterlords_scepter_224700,
    wrath_of_the_firelord_224709,
)

BONUS_CRIT_4 = 2874   # stock SpellItemEnchantment, +4 Crit
BONUS_HASTE_4 = 3267  # stock SpellItemEnchantment, +4 Haste
BONUS_DODGE_4 = 2871  # stock SpellItemEnchantment, +4 Dodge

THROWN_BASELINE_DPS = 0.0  # the thrown keeps the one-hand baseline DPS (module docstring)
HM_SOCKETED_THIN_MULT = 0.6  # a socketed hard mode one-hander with an effect (module docstring)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

LOOK_NATURAL_ALIGNMENT_CRYSTAL = 19344   # trinket (4 / 0 / 12), Blackwing Lair
LOOK_SHARD_OF_THE_FALLEN_STAR = 21891    # trinket (4 / 0 / 12), a fallen star
LOOK_RUNE_OF_METAMORPHOSIS = 19340       # trinket (4 / 0 / 12), Blackwing Lair, a rune
LOOK_LIFEGIVING_GEM = 19341              # trinket (4 / 0 / 12), Blackwing Lair, a red gem
LOOK_AEGIS_OF_PRESERVATION = 19345       # trinket (4 / 0 / 12), Blackwing Lair
LOOK_MANTLE_OF_MAGICAL_MIGHT = 25718     # cloth shoulder (4 / 1 / 3)
LOOK_BAND_OF_REANIMATION = 22961         # ring (4 / 0 / 11)
LOOK_SICKLE_OF_UNYIELDING_STRENGTH = 21392  # one-hand axe (2 / 0 / 13)
LOOK_NETHERSHRIKE = 28258                # thrown (2 / 16 / 25)
LOOK_HAMMER_OF_THE_GATHERING_STORM = 21398  # main-hand mace (2 / 4 / 21)
LOOK_CLOAK_OF_THE_SAVIOR = 21470         # cloak (4 / 1 / 16)
LOOK_TOUCH_OF_FROST = 22935              # neck (4 / 0 / 2)
LOOK_YETI_HIDE_BRACERS = 19113           # leather wrist (4 / 2 / 9)
LOOK_HIBERNATION_CRYSTAL = 20636         # trinket (4 / 0 / 12), the world dragons
LOOK_REJUVENATING_GEM = 19395            # trinket (4 / 0 / 12), Blackwing Lair

# --- Hard mode: Ragnaros (five trinkets) -----------------------------------------------------------------------------

# Trinket, Equip: your hits may split, Fire on the target and up to two other enemies near it (G12 A). No socket.
item("mchm_splitting_blow", name="Splitting Blow", like=LOOK_NATURAL_ALIGNMENT_CRYSTAL, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Strength (Solo)", secondary="Proc (Solo)",
     spells=(equip_spell(splitting_blow_224680),))
# Trinket, Equip: your hits may call a Living Meteor onto the target, Fire within 8 yd of it. No socket.
item("mchm_living_meteor", name="Living Meteor", like=LOOK_SHARD_OF_THE_FALLEN_STAR, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Agility (Solo)", secondary="Mastery (Solo)",
     spells=(equip_spell(living_meteor_224682),))
# Trinket, Use (2 min): for 20 sec each spell you cast lights a rune, Intellect, up to 7. No socket.
item("mchm_brand_of_the_seven_runes", name="Brand of the Seven Runes", like=LOOK_RUNE_OF_METAMORPHOSIS, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Intellect (Solo)", secondary="Proc/CDH",
     spells=(use_spell(brand_of_the_seven_runes_224684),))
# Trinket, Use (2 min): for 15 sec your direct heals leave a Living Flame that heals again after 3 sec. No socket.
item("mchm_heart_of_the_living_flame", name="Heart of the Living Flame", like=LOOK_LIFEGIVING_GEM, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Intellect (Solo)", secondary="Mastery/CDH",
     spells=(use_spell(heart_of_the_living_flame_224686),))
# Trinket, Use (2 min): a Lava Shield absorbs damage and enemies that strike you burn for 10 sec. Secondaries only (the
# "(Any)" tank pair, shape 83). No socket.
item("mchm_cooled_magma_heart", name="Cooled Magma Heart", like=LOOK_AEGIS_OF_PRESERVATION, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary=None, secondary="Parry/Versatility (Any)", primary_share=0,
     spells=(use_spell(cooled_magma_heart_224688),))

# --- Hard mode: Hydraxian Waterlords (ten pieces, 20 embers each at Duke Hydraxis) -----------------------------------

# Cloth shoulder, Equip: your damaging spells may burn a brand into the target, Fire over 7 sec. Red, +4 Haste.
item("mchm_mantle_of_the_seven_brands", name="Mantle of the Seven Brands", like=LOOK_MANTLE_OF_MAGICAL_MIGHT,
     bonding=BOP, ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Intellect (Solo)", secondary="Proc/CDH",
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(mantle_of_the_seven_brands_224691),))
# Ring, Equip: using an ability with a base cooldown of 1 min or longer raises your Proc Chance for 10 sec (Q18 A).
# Secondaries only (shape 116). No socket.
item("mchm_purging_flame_signet", name="Purging Flame Signet", like=LOOK_BAND_OF_REANIMATION, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary=None, secondary="Haste/CDH/Proc", primary_share=0,
     spells=(equip_spell(purging_flame_signet_224693),))
# One-hand axe (tank), Equip: a dodge or parry arms your next hit to splash the target for Frost (Q19 A). Blue, +4
# Dodge.
item("mchm_tidecarver", name="Tidecarver", like=LOOK_SICKLE_OF_UNYIELDING_STRENGTH, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Strength (Solo)", secondary="Dodge/Versatility",
     budget_mult=HM_SOCKETED_THIN_MULT,
     sockets=(Socket.BLUE,), socket_bonus=BONUS_DODGE_4,
     spells=(equip_spell(tidecarver_224695),))
# Thrown, Equip: your critical strikes may deal Frost damage to the target. No socket (a ranged weapon). The baseline
# DPS (module docstring): the thrown cell alone leaves it no stat.
item("mchm_frozen_ember", name="Frozen Ember", like=LOOK_NETHERSHRIKE, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary="Agility (Solo)", secondary="CDH (Solo)", extra_dps=THROWN_BASELINE_DPS,
     spells=(equip_spell(frozen_ember_224698),))
# Main-hand mace (caster), Equip: your damaging spells may send a water bolt at the target, Frost. Red, +4 Crit.
item("mchm_waterlords_scepter", name="Waterlord's Scepter", like=LOOK_HAMMER_OF_THE_GATHERING_STORM, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Intellect (Solo)", secondary="Crit/Proc",
     budget_mult=HM_SOCKETED_THIN_MULT,
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(waterlords_scepter_224700),))
# Cloak (healer), Equip: your heals may wash over the target and heal the lowest ally within 10 yd of it. Red, +4
# Haste.
item("mchm_mantle_of_the_rising_tide", name="Mantle of the Rising Tide", like=LOOK_CLOAK_OF_THE_SAVIOR, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Intellect (Solo)", secondary="Mastery/CDH",
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(mantle_of_the_rising_tide_224702),))
# Neck, Equip: taking Fire damage shields you against the next Fire damage, once every 30 sec. Secondaries only. No
# socket.
item("mchm_pearl_of_quenched_embers", name="Pearl of Quenched Embers", like=LOOK_TOUCH_OF_FROST, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary=None, secondary="Haste/Proc", primary_share=0,
     spells=(equip_spell(pearl_of_quenched_embers_224704),))
# Leather wrist, Equip: falling below 35% health raises your Dodge for 10 sec, once a minute. Blue, +4 Dodge.
item("mchm_bracers_of_the_seven_embers", name="Bracers of the Seven Embers", like=LOOK_YETI_HIDE_BRACERS,
     bonding=BOP, ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Agility (Solo)", secondary="Dodge/Mastery",
     sockets=(Socket.BLUE,), socket_bonus=BONUS_DODGE_4,
     spells=(equip_spell(bracers_of_the_seven_embers_224706),))
# Trinket (caster), Equip: your damaging spells may loose a Wrath of Ragnaros, Fire on the target and enemies within
# 6 yd of it. No socket.
item("mchm_wrath_of_the_firelord", name="Wrath of the Firelord", like=LOOK_HIBERNATION_CRYSTAL, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Intellect (Solo)", secondary="Crit/Versatility",
     spells=(equip_spell(wrath_of_the_firelord_224709),))
# Trinket (healer), Equip: healing a target below 35% health may cauterize it, a shield against the next damage it
# takes. No socket.
item("mchm_cauterizing_ember", name="Cauterizing Ember", like=LOOK_REJUVENATING_GEM, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Spirit (Solo)", secondary="Versatility (Solo)",
     spells=(equip_spell(cauterizing_ember_224711),))
