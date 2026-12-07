"""
The three Stormwind Stockade hard mode items (docs/dungeons/stormwind-stockade-rework.md ## Loot, "Hard mode: Bazil
Thredd, Storm the Room", approved 2026-11-30, rulings 41 and 47; copied in docs/dungeons/dungeon-loot-vanilla.md
"### Stormwind Stockade"): one drops on every hard mode kill of Bazil Thredd, on top of his heroic list item. No loot
tables here (the dungeon build's loot WP wires them); the 34 list items are stormwind_stockade.py.

All three are new items on the hard mode ladder (`vanilla_hard_mode`: 71 / 81 / 91 / 101 Epic, required level 60,
ladders.py), Bind on Pickup, unique-equipped across their tiers (automatic for an effect item), and pay 0.7 of the
budget (the effect discount, the default). Keys `stockade_hm_` (HANDOFF section 3). The look of each is a stock item
(`like=`, look only, verified live: class, subclass and slot match).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed (Even shapes). No new shape: Crit/Versatility, Dodge (Solo) (the Gnomeregan Oscillating Power
Hammer's) and Crit/Proc.

**Effects**: stormwind_stockade_hard_mode_effects.py (the `stormwind_stockade_items` reservation, hard mode slice
216520-216539). The Blade's strike and the Whistle guards' Riot Strike (user ruling G3 B + C, 2026-12-05) grow with
the item level, so both are `scale="budget"` (every tier above 71 carries its own copies). The Lantern (10% on every
tier, G5 A) carries no number that grows: one spell for every tier, so a player with two tiers shares one cooldown.

**Sockets** (HANDOFF section 5, SG-HM; the Uldaman G21 A shape): one red socket with the stock +4 Crit bonus on the
Lantern and on the Blade (damage and healing gear), none on the trinket.

**Declared multiplier**: the Blade only, `budget_mult=0.6` (the Blackrock Depths / Zul'Farrak / Gnomeregan
HM_SOCKETED_THIN_MULT: a socketed hard mode one-hander with an effect pays its socket out of a thin cell budget, which
left Proc Chance at 0 on the 71 tier). The held-in-off-hand Lantern keeps its cell (the Fairbell's Censer precedent);
the trinket needs none.
"""

from lib.dsl.items import Socket, equip_spell, item, use_spell

from .ladders import VANILLA_HARD_MODE
from .stormwind_stockade_hard_mode_effects import (
    blade_left_in_the_dark_216526,
    riot_leaders_whistle_216524,
    stockade_guards_lantern_216520,
)

BONUS_CRIT_4 = 2874  # stock SpellItemEnchantment, +4 Crit

HM_SOCKETED_THIN_MULT = 0.6  # socketed hard mode one-hander with an effect (module docstring)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

LOOK_EERIE_STABLE_LANTERN = 6341        # held in off-hand (4 / 0 / 23)
LOOK_DOG_WHISTLE = 3456                 # trinket (4 / 0 / 12); the Zul'Farrak Sergeant's Whistle's look
LOOK_BLADE_OF_ETERNAL_DARKNESS = 17780  # dagger, one-hand (2 / 15 / 13)

# Held in off-hand, Use (3 min): hang the lantern at your feet for 10 sec; allies within 8 yd take 10% less damage;
# Night Blind 3 min. Spirit, Crit, Versatility. One red socket. One spell for every tier.
item("stockade_hm_stockade_guards_lantern", name="Stockade Guard's Lantern", like=LOOK_EERIE_STABLE_LANTERN,
     bonding=BOP, ladder=VANILLA_HARD_MODE, primary="Spirit (Solo)", secondary="Crit/Versatility",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(use_spell(stockade_guards_lantern_216520),))
# Trinket, Use (3 min): two killable Stockade Guards hold and strike non-boss enemies for 15 sec (G3 B + C; scaled).
# Strength, Dodge (ruling 41). No socket.
item("stockade_hm_riot_leaders_whistle", name="Riot Leader's Whistle", like=LOOK_DOG_WHISTLE, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Strength (Solo)", secondary="Dodge (Solo)",
     spells=(use_spell(riot_leaders_whistle_216524, scale="budget"),))
# Dagger, one-hand, Equip: melee hits may mark the target; 2 sec later a strike from the shadows (scaled). Agility,
# Crit, Proc Chance. One red socket.
item("stockade_hm_blade_left_in_the_dark", name="Blade Left in the Dark", like=LOOK_BLADE_OF_ETERNAL_DARKNESS,
     bonding=BOP, ladder=VANILLA_HARD_MODE, primary="Agility (Solo)", secondary="Crit/Proc",
     budget_mult=HM_SOCKETED_THIN_MULT, sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(blade_left_in_the_dark_216526, scale="budget"),))
