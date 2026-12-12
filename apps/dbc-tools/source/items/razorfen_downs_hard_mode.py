"""
The three Razorfen Downs hard mode items (docs/dungeons/razorfen-downs-rework.md ## Loot, "Hard mode: Amnennar the
Coldbringer, The Long Cold", approved, ruling 29; copied in docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Downs";
the gear HANDOFF section 4.3): one drops from Amnennar's hard mode list on every hard mode kill, on top of his heroic
loot. No loot tables here (the dungeon build's loot WP wires them: the hard mode `LootMode 2` group, HANDOFF section
1.2); the 31 list items are razorfen_downs_south.py and razorfen_downs_west.py.

All three are new items on the hard mode ladder (`vanilla_hard_mode`: 71 / 81 / 91 / 101 Epic, required level 60,
ladders.py), Bind on Pickup, unique-equipped across their tiers (automatic for an effect item: one limit category
each), and pay 0.7 of the budget (the effect discount, the default). Keys `rfd_hm_` (HANDOFF section 3). The look of
each is a stock item (`like=`, look only, verified live: class, subclass and slot match; none checked in game): pale
blue scale boots, a frost-forged blade, a frost-white shroud (a placeholder item: look only). None is another
declaration's base or look, a name in an unbuilt design's doc (Maraudon, the T1 raids and sets), a named Maraudon or
Sunken Temple boss drop, or one of the list's 18 stock entries.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed (Even shapes). No new shape: Mastery/Versatility, Haste (Solo) and Crit/Mastery are live.

**Effects**: razorfen_downs_hard_mode_effects.py (the `razorfen_downs_items` reservation, hard mode slice
218890-218914). The Rimeblade's nova and the Shroud's coat grow with the item level, so both are `scale="budget"`
(every tier above 71 carries its own copies). The Greaves's 30% is a percent (G16 A): one spell for every tier, not
scaled.

**Sockets** (G15 A, "hard mode items carry 1, trinkets never"): one red socket on each, with the stock +4 Haste bonus
on the Greaves (Mastery, their first secondary, takes Haste) and on the Rimeblade (Haste its first secondary), and
+4 Crit on the Shroud (Crit its first secondary).

**Declared multiplier** (the Blackrock gear fix pass, REVIEW S3): the Rimeblade takes HM_SOCKETED_THIN_MULT 0.6, the
floor of the thin socketed hard mode one-handers with an effect on every tier (the Void-touched Fang, Zul'Farrak's
Stormcharged Fang, Wailing Caverns' Devourer's Maw). The boots and the cloak are no weapon-tier slot.
"""

from lib.dsl.items import Socket, equip_spell, item

from .ladders import VANILLA_HARD_MODE
from .razorfen_downs_hard_mode_effects import (
    longclimb_greaves_218890,
    rimeblade_of_the_coldbringer_218891,
    shroud_of_the_frost_spectre_218893,
)

BONUS_HASTE_4 = 3267  # stock SpellItemEnchantment, +4 Haste (damage gear's red socket; Mastery takes Haste)
BONUS_CRIT_4 = 2874   # stock SpellItemEnchantment, +4 Crit

HM_SOCKETED_THIN_MULT = 0.6  # a socketed hard mode one-hander with an effect (module docstring)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

LOOK_SAPPHIRONS_SCALE_BOOTS = 13070     # plate feet (4 / 4 / 8), pale blue scale boots (a world drop)
LOOK_COLD_FORGED_BLADE = 19110          # sword, one-hand (2 / 7 / 13), a frost-forged blade (an Alterac Valley reward)
LOOK_GREEN_FROST_SHROUD = 20361         # cloak (4 / 1 / 16), "63 Green Frost Shroud" (a placeholder item: look only)

# --- Amnennar the Coldbringer, The Long Cold -------------------------------------------------------------------------

# Plate feet, Equip: movement slowing effects on you are 30% weaker (a percent: one spell for every tier; G2 A, an MDB
# hook). Strength, Mastery, Versatility. One red socket, +4 Haste.
item("rfd_hm_longclimb_greaves", name="Longclimb Greaves", like=LOOK_SAPPHIRONS_SCALE_BOOTS, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Strength (Solo)", secondary="Mastery/Versatility",
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(longclimb_greaves_218890),))
# One-hand sword, Equip: your critical strikes with damaging spells set off a Frost Nova on the target, Frost damage to
# it and half as much to up to 5 other enemies in combat within 8 yd (scaled; G12 A: no root). Intellect, Haste. One
# red socket, +4 Haste. The socketed one-hander's multiplier.
item("rfd_hm_rimeblade_of_the_coldbringer", name="Rimeblade of the Coldbringer", like=LOOK_COLD_FORGED_BLADE,
     bonding=BOP, ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="Haste (Solo)",
     budget_mult=HM_SOCKETED_THIN_MULT, sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(rimeblade_of_the_coldbringer_218891, scale="budget"),))
# Cloak, Equip: your helpful spells may coat the target in rime, absorbing damage for 8 sec (scaled; G4 A, G13 A).
# Spirit, Crit, Mastery. One red socket, +4 Crit.
item("rfd_hm_shroud_of_the_frost_spectre", name="Shroud of the Frost Spectre", like=LOOK_GREEN_FROST_SHROUD,
     bonding=BOP, ladder=VANILLA_HARD_MODE, primary="Spirit (Solo)", secondary="Crit/Mastery",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(shroud_of_the_frost_spectre_218893, scale="budget"),))
