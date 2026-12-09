"""
The three Wailing Caverns hard mode items (docs/dungeons/wailing-caverns-rework.md ## Loot, "Hard mode: Mutanus the
Devourer, Wake Him All at Once", approved, ruling 64; copied in docs/dungeons/dungeon-loot-vanilla.md "### Wailing
Caverns"; the gear HANDOFF section 4.3): one drops from Mutanus the Devourer's hard mode list on every hard mode kill,
on top of his heroic loot. No loot tables here (the dungeon build's loot WP wires them: the hard mode `LootMode 2`
group, HANDOFF section 1.2); the 52 list items are wailing_caverns_pit.py and wailing_caverns_chasm.py.

All three are new items on the hard mode ladder (`vanilla_hard_mode`: 71 / 81 / 91 / 101 Epic, required level 60,
ladders.py), Bind on Pickup, unique-equipped across their tiers (automatic for an effect item: one limit category
each), and pay 0.7 of the budget (the effect discount, the default). Keys `wc_hm_` (HANDOFF section 3). The look of
each is a stock item (`like=`, look only, verified live: class, subclass and slot match; none checked in game).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed (Even shapes). No new shape: Crit (Solo), Parry (Solo) and Crit/CDH (the neck, no primary: the
shared Loot lists rule), all live.

**Effects**: wailing_caverns_hard_mode_effects.py (the `wailing_caverns_items` reservation, hard mode slice
218605-218634). Fragment of Nightmare's burst and The Devourer's Maw's heal grow with the item level, so both are
`scale="budget"` (every tier above 71 carries its own copies; Fed's 2% a stack stays, G9 A). Waking Light (a dispel
and a 3 min cooldown) carries no number that grows: one spell for every tier (not scaled), so a player holding two
tiers shares one cooldown.

**Sockets** (G13 A, the Kingslayer's Pauldrons shape): one blue socket with the stock +4 Dodge bonus on The
Devourer's Maw (a tank weapon: Strength, Parry); none on the trinket or the neck.

**Declared multiplier**: the Maw only, `budget_mult=0.6` (HM_SOCKETED_THIN_MULT, the Blackrock Depths / Zul'Farrak /
Stockade / Dire Maul constant for a socketed hard mode one-hander with an effect: Cho'Rush's Gavel and Blade Left in
the Dark). The trinket and the neck are no weapon-tier slot.
"""

from lib.dsl.items import Socket, equip_spell, item, use_spell

from .ladders import VANILLA_HARD_MODE
from .wailing_caverns_hard_mode_effects import (
    devourers_maw_218608,
    fragment_of_nightmare_218605,
    waking_light_218611,
)

BONUS_DODGE_4 = 2871  # stock SpellItemEnchantment, +4 Dodge (tank gear's blue socket)

HM_SOCKETED_THIN_MULT = 0.6  # a socketed hard mode one-hander with an effect (module docstring)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

LOOK_ABYSS_SHARD = 20534        # trinket (4 / 0 / 12), a dark crystal shard
LOOK_SILENT_FANG = 13953        # one-hand sword (2 / 7 / 13), a fanged blade
LOOK_ARCHLIGHT_TALISMAN = 15856  # neck (4 / 0 / 2), a talisman of light

# --- Mutanus the Devourer, Wake Him All at Once -----------------------------------------------------------------------

# Trinket, Equip: damaging spells may tear a fragment loose at the target's feet; 3 sec later it bursts for Shadow
# damage on enemies in combat within 6 yd (scaled). Intellect, Crit. No socket.
item("wc_hm_fragment_of_nightmare", name="Fragment of Nightmare", like=LOOK_ABYSS_SHARD, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="Crit (Solo)",
     spells=(equip_spell(fragment_of_nightmare_218605, scale="budget"),))
# One-hand sword, Equip: melee hits may Devour: a heal on you and a stack of Fed, +2% damage done for 10 sec, up to 3
# (scaled heal). Strength, Parry. One blue socket, +4 Dodge (tank gear). The socketed one-hander's multiplier.
item("wc_hm_the_devourers_maw", name="The Devourer's Maw", like=LOOK_SILENT_FANG, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Strength (Solo)", secondary="Parry (Solo)", budget_mult=HM_SOCKETED_THIN_MULT,
     sockets=(Socket.BLUE,), socket_bonus=BONUS_DODGE_4,
     spells=(equip_spell(devourers_maw_218608, scale="budget"),))
# Neck, Use (3 min): remove every dispellable harmful Magic, Curse, Disease and Poison effect from an ally. Crit,
# Cooldown Haste: jewelry has no primary. No socket. One spell for every tier.
item("wc_hm_waking_light", name="Waking Light", like=LOOK_ARCHLIGHT_TALISMAN, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary=None, secondary="Crit/CDH", primary_share=0,
     spells=(use_spell(waking_light_218611),))
