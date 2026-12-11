"""
The three Blackfathom Deeps hard mode items (docs/dungeons/blackfathom-deeps-rework.md ## Loot, "Hard mode: Aku'mai,
The Void", approved, ruling 58; copied in docs/dungeons/dungeon-loot-vanilla.md "### Blackfathom Deeps"; the gear
HANDOFF section 4.3): one drops from Aku'mai's hard mode list on every hard mode kill, on top of her heroic loot. No
loot tables here (the dungeon build's loot WP wires them: the hard mode `LootMode 2` group, HANDOFF section 1.2); the
46 list items are blackfathom_deeps_shallows.py and blackfathom_deeps_depths.py.

All three are new items on the hard mode ladder (`vanilla_hard_mode`: 71 / 81 / 91 / 101 Epic, required level 60,
ladders.py), Bind on Pickup, unique-equipped across their tiers (automatic for an effect item: one limit category
each), and pay 0.7 of the budget (the effect discount, the default). Keys `bfd_hm_` (HANDOFF section 3). The look of
each is a stock item (`like=`, look only, verified live: class, subclass and slot match; none checked in game): a dark
dagger, a dark cloak, a small blue vial. None is another declaration's base or look, a name in an unbuilt design's doc
(Razorfen Downs, Maraudon, the T1 raids and sets), a named Maraudon or Sunken Temple boss drop, or one of this list's
15 stock entries.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed (Even shapes). No new shape: Haste (Solo), Dodge/Parry and CDH (Solo) are live. The Vial's
primary is Spirit, as listed (G3 A, user 2026-12-11).

**Effects**: blackfathom_deeps_hard_mode_effects.py (the `blackfathom_deeps_items` reservation, hard mode slice
218800-218829). The Cloak's absorb and the Vial's heal grow with the item level, so both are `scale="budget"` (every
tier above 71 carries its own copies; each tier's Vial its own cooldown, G17 A). Shadow Seep's 1% a stack is a percent
(G16 A): the Fang is one spell for every tier, not scaled.

**Sockets** (G15 A, "hard mode items carry 1, trinkets never"): one red socket with the stock +4 Haste bonus on the
Void-touched Fang (damage gear, Haste its first secondary) and one blue socket with the stock +4 Dodge bonus on the
Cloak of Dark Protection (tank gear, Dodge its first secondary); none on the Vial.

**Declared multiplier** (the Blackrock gear fix pass, REVIEW S3): the Fang takes HM_SOCKETED_THIN_MULT 0.6, the floor
of the thin socketed hard mode one-handers with an effect on every tier (Zul'Farrak's Stormcharged Fang, a socketed
Intellect dagger, and Wailing Caverns' Devourer's Maw). The cloak and the trinket are no weapon-tier slot.
"""

from lib.dsl.items import Socket, equip_spell, item, use_spell

from .blackfathom_deeps_hard_mode_effects import (
    clean_water_218805,
    cloak_of_dark_protection_218802,
    void_touched_fang_218800,
)
from .ladders import VANILLA_HARD_MODE

BONUS_HASTE_4 = 3267  # stock SpellItemEnchantment, +4 Haste (damage gear's red socket)
BONUS_DODGE_4 = 2871  # stock SpellItemEnchantment, +4 Dodge (tank gear's blue socket)

HM_SOCKETED_THIN_MULT = 0.6  # a socketed hard mode one-hander with an effect (module docstring)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

LOOK_SHADOWBLADE = 2163                 # dagger, one-hand (2 / 15 / 13), a dark blade
LOOK_DARK_PHANTOM_CAPE = 13122          # cloak (4 / 1 / 16), a dark cape
LOOK_REPLENISHING_FONT = 2478           # trinket (4 / 0 / 12), a small blue vial (a deprecated item: look only)

# --- Aku'mai, The Void -----------------------------------------------------------------------------------------------

# One-hand dagger, Equip: damaging spells may leave Shadow Seep on the target, +1% damage from your spells a stack for
# 10 sec, up to 3 (a percent: one spell for every tier). Intellect, Haste. One red socket, +4 Haste. The socketed
# one-hander's multiplier.
item("bfd_hm_void_touched_fang", name="Void-touched Fang", like=LOOK_SHADOWBLADE, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="Haste (Solo)", budget_mult=HM_SOCKETED_THIN_MULT,
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(void_touched_fang_218800),))
# Cloak, Equip: a hit that leaves you below 35% health wraps you in Dark Protection, an absorb for 8 sec (scaled); once
# every 2 min (a visible lockout). Strength, Dodge, Parry. One blue socket, +4 Dodge (tank gear).
item("bfd_hm_cloak_of_dark_protection", name="Cloak of Dark Protection", like=LOOK_DARK_PHANTOM_CAPE, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Strength (Solo)", secondary="Dodge/Parry",
     sockets=(Socket.BLUE,), socket_bonus=BONUS_DODGE_4,
     spells=(equip_spell(cloak_of_dark_protection_218802, scale="budget"),))
# Trinket, Use (2 min): pour a Cleansing Pool at your feet for 10 sec; every 2 sec allies in it are healed (scaled) and
# lose one harmful Magic, Poison or Disease effect. Spirit, Cooldown Haste (G3 A). No socket.
item("bfd_hm_vial_of_clean_water", name="Vial of Clean Water", like=LOOK_REPLENISHING_FONT, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Spirit (Solo)", secondary="CDH (Solo)",
     spells=(use_spell(clean_water_218805, scale="budget"),))
