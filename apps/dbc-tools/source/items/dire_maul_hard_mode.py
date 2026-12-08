"""
The Dire Maul hard mode items (docs/dungeons/dire-maul-rework.md ## Loot, "Hard mode lists", approved with the changes
of hub ruling 117; copied in docs/dungeons/dungeon-loot-vanilla.md "### Dire Maul"; the gear HANDOFF section 4.3): nine
new items, one from the hard mode boss's own list on every hard mode kill, on top of his heroic loot. DMG-HM1 declares
Alzzin the Wildshaper's three (The Nightmare Grove) and Immol'thar's three (Chain Him Yourselves); DMG-HM2 appends King
Gordok's three (Da Court) below the last section. No loot tables here (the dungeon build's loot WP wires them, the
tribute chest included); the 117 list items are dire_maul_east.py, dire_maul_west.py, dire_maul_north_1.py and
dire_maul_north_2.py.

All nine are new items on the hard mode ladder (`vanilla_hard_mode`: 71 / 81 / 91 / 101 Epic, required level 60,
ladders.py), Bind on Pickup, unique-equipped across their tiers (automatic for an effect item: one limit category
each), and pay 0.7 of the budget (the effect discount, the default). Keys `dmaul_hm_` (HANDOFF section 3). The look of
each is a stock item (`like=`, look only, verified live: class, subclass and slot match; none checked in game).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed (Even shapes: the doc's order of secondaries does not matter). No new shape: Mastery (Solo),
Crit/Proc, Dodge (Solo), Haste/CDH, Mastery/Versatility (the neck, no primary) and Dodge/Parry, all live.

**Effects**: dire_maul_hard_mode_effects.py (the `dire_maul_items` reservation, HM-1 slice 217090-217119, HM-2 slice
217120-217139). The Seed's bloom, the Hide's haste rating, the Scythe's vine and the Eye's gaze grow with the item
level, so those four are `scale="budget"` (every tier above 71 carries its own copies). Link of the Binding Chain (30%
on every tier, G14 A) and the Cuffs (a reach and a cooldown, G15 A) carry no number that grows: one spell for every
tier (not scaled), so a player holding two tiers shares one cooldown. HM-2: the Gavel's haste rating and the Chain of
Da Court's strike grow (scaled); Kingslayer's Pauldrons (20% on every tier, G17 A, and a lockout) is one spell for
every tier, so two tiers share one lockout.

**Sockets** (G12 A): one on every item but the trinkets and the neck: red on damage and healing gear, the bonus the
first secondary's stock +4 where one exists (Crit 2874, Haste 3267), else by the HANDOFF rule (Mastery and Cooldown
Haste take Haste, Versatility and Proc Chance take Crit); Kingslayer's Pauldrons (HM-2) blue, +4 Dodge 2871.

**Declared multipliers** (HANDOFF section 4.3, where the bucket-step check asks; the Blackrock Depths constants): the
Felvine Scythe, a socketed physical two-hander with an effect, takes HM_PHYSICAL_TWO_HAND_MULT and _DPS (Ragefire
Chasm's Taragaman two-hander precedent); the held-in-off-hand Eye keeps its cell (the Fairbell's Censer precedent);
the chest, the wrist and the trinkets are no weapon-tier slot. HM-2: Cho'Rush's Gavel, a socketed one-hander with an
effect, declares HM_SOCKETED_THIN_MULT 0.6 (the Blackrock Depths and Zul'Farrak constant; no extra DPS).
"""

from lib.dsl.items import Socket, equip_spell, item, use_spell

from .dire_maul_hard_mode_effects import (
    chain_of_da_court_217122,
    chorushs_gavel_217120,
    eye_of_immolthar_217098,
    fel_ripe_seed_217090,
    felvine_scythe_217094,
    kingslayers_pauldrons_217124,
    link_of_the_binding_chain_217096,
    summoners_severed_cuffs_217101,
    wildshapers_hide_217092,
)
from .ladders import VANILLA_HARD_MODE

BONUS_CRIT_4 = 2874   # stock SpellItemEnchantment, +4 Crit
BONUS_HASTE_4 = 3267  # stock SpellItemEnchantment, +4 Haste
BONUS_DODGE_4 = 2871  # stock SpellItemEnchantment, +4 Dodge (HM-2: Kingslayer's Pauldrons' blue socket)

# The Blackrock Depths hard mode weapon multipliers (blackrock_depths.py; HANDOFF section 4.3).
HM_PHYSICAL_TWO_HAND_MULT = 0.5537  # physical InventoryType 17 Quality 4 ilvl 60-100: 0.791 x 0.7
HM_PHYSICAL_TWO_HAND_DPS = 0.0695   # ... and its DPS fraction
HM_SOCKETED_THIN_MULT = 0.6         # a socketed hard mode one-hander with an effect (HM-2: Cho'Rush's Gavel)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

LOOK_GRACE_OF_EARTH = 21181         # trinket (4 / 0 / 12), INV_Misc_Herb_02: a seed
LOOK_GRIZZLED_PELT = 22274          # leather chest (4 / 2 / 5)
LOOK_GRIM_REAPER = 13054            # polearm (2 / 6 / 17), a scythe
LOOK_CHAINED_ESSENCE = 10455        # trinket (4 / 0 / 12), Chained Essence of Eranikus
LOOK_EYE_OF_PALETH = 2943           # held in off-hand (4 / 0 / 23), an orb
LOOK_MANACLE_CUFFS = 11962          # cloth wrist (4 / 1 / 9)
LOOK_THE_JAW_BREAKER = 22322        # one-hand mace (2 / 4 / 13), an ogre's hammer (HM-2)
LOOK_ANIMATED_CHAIN_NECKLACE = 18723  # neck (4 / 0 / 2), a chain (HM-2)
LOOK_BLOODSOAKED_PAULDRONS = 19878  # plate shoulder (4 / 4 / 3) (HM-2)

# --- Alzzin the Wildshaper, The Nightmare Grove (DMG-HM1) ------------------------------------------------------------

# Trinket, Use (2 min): plant a seed; after 4 sec it blooms and heals up to 5 injured allies within 8 yd every sec for
# 8 sec (scaled). Spirit, Mastery. No socket.
item("dmaul_hm_fel_ripe_seed", name="Fel-ripe Seed", like=LOOK_GRACE_OF_EARTH, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Spirit (Solo)", secondary="Mastery (Solo)",
     spells=(use_spell(fel_ripe_seed_217090, scale="budget"),))
# Leather chest, Equip: attacks may give the Wildshaper's shape for 10 sec, haste rating and movement speed, a look
# only (scaled). Agility, Crit, Proc Chance. One red socket, +4 Crit.
item("dmaul_hm_wildshapers_hide", name="Wildshaper's Hide", like=LOOK_GRIZZLED_PELT, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Agility (Solo)", secondary="Crit/Proc",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(wildshapers_hide_217092, scale="budget"),))
# Polearm, Equip: hits may wrap the target in felvine (Nature over 8 sec); it jumps on the target's death (scaled).
# Agility, Mastery. One red socket, +4 Haste (Mastery takes Haste).
item("dmaul_hm_felvine_scythe", name="Felvine Scythe", like=LOOK_GRIM_REAPER, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Agility (Solo)", secondary="Mastery (Solo)",
     budget_mult=HM_PHYSICAL_TWO_HAND_MULT, extra_dps=HM_PHYSICAL_TWO_HAND_DPS,
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(felvine_scythe_217094, scale="budget"),))

# --- Immol'thar, Chain Him Yourselves (DMG-HM1) ----------------------------------------------------------------------

# Trinket, Use (2 min): for 10 sec, 30% of each hit taken is spread over the next 6 sec. Strength, Dodge. No socket.
# One spell for every tier.
item("dmaul_hm_link_of_the_binding_chain", name="Link of the Binding Chain", like=LOOK_CHAINED_ESSENCE, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Strength (Solo)", secondary="Dodge (Solo)",
     spells=(use_spell(link_of_the_binding_chain_217096),))
# Held in off-hand, Equip: damaging spells may open an eye that gazes at the target for 8 sec, Shadow damage growing
# each sec (scaled). Intellect, Crit, Proc Chance. One red socket, +4 Crit.
item("dmaul_hm_eye_of_immolthar", name="Eye of Immol'thar", like=LOOK_EYE_OF_PALETH, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="Crit/Proc",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(eye_of_immolthar_217098, scale="budget"),))
# Cloth wrist, Equip: a heal over time cast also lands on a second injured ally within 10 yd, once every 20 sec.
# Spirit, Haste, Cooldown Haste. One red socket, +4 Haste. One spell for every tier.
item("dmaul_hm_summoners_severed_cuffs", name="Summoner's Severed Cuffs", like=LOOK_MANACLE_CUFFS, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Spirit (Solo)", secondary="Haste/CDH",
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(summoners_severed_cuffs_217101),))

# --- King Gordok, Da Court (DMG-HM2) --------------------------------------------------------------------------------

# One-hand mace, Equip: an interrupt by one of your spells gives haste rating for 8 sec (scaled). Intellect, Haste,
# Cooldown Haste. One red socket, +4 Haste. The socketed hard mode one-hander's multiplier (Zul'Farrak's Stormcharged
# Fang, an Intellect one-hander with an effect).
item("dmaul_hm_chorushs_gavel", name="Cho'Rush's Gavel", like=LOOK_THE_JAW_BREAKER, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="Haste/CDH", budget_mult=HM_SOCKETED_THIN_MULT,
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(chorushs_gavel_217120, scale="budget"),))
# Neck, Equip: every fifth melee or ranged hit in a row on one target strikes again for 165 potency (scaled).
# Versatility, Mastery: jewelry has no primary. No socket (G12 A).
item("dmaul_hm_chain_of_da_court", name="Chain of Da Court", like=LOOK_ANIMATED_CHAIN_NECKLACE, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary=None, secondary="Mastery/Versatility", primary_share=0,
     spells=(equip_spell(chain_of_da_court_217122, scale="budget"),))
# Plate shoulder, Equip: a hit that takes you below 30% health gives 20% less damage taken for 8 sec, then a 2 min
# lockout. Strength, Dodge, Parry. One blue socket, +4 Dodge (tank gear). One spell for every tier.
item("dmaul_hm_kingslayers_pauldrons", name="Kingslayer's Pauldrons", like=LOOK_BLOODSOAKED_PAULDRONS, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Strength (Solo)", secondary="Dodge/Parry",
     sockets=(Socket.BLUE,), socket_bonus=BONUS_DODGE_4,
     spells=(equip_spell(kingslayers_pauldrons_217124),))
