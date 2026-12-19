"""
The seven Sunken Temple hard mode items (docs/dungeons/sunken-temple-rework.md ## Loot, the two hard mode lists; copied
in docs/dungeons/dungeon-loot-vanilla.md "### Sunken Temple"; the gear HANDOFF section 4.3): the Shade of Eranikus,
Wake the Dreamer's three (The Dreamer's Lid, Waking Nightmare, Shroud of the Green Flight) and Atal'alarion, The Wardens
Return's four (Seal of the First Chain, Band of the Banished, Jailer's Torc, Bloodletter's Fetish). No loot tables here
(the dungeon build's loot WP wires them); the list items are sunken_temple_list_a.py, _b.py and _c.py.

All seven are new items on the hard mode ladder (G3 A: `vanilla_hard_mode`, 71 / 81 / 91 / 101 Epic, required level
60, ladders.py), Bind on Pickup, unique-equipped across their tiers (automatic for an effect item: one limit category
each), and pay 0.7 of the budget (the effect discount, the default). Keys `sunk_hm_` (HANDOFF section 3).

**Looks** (`like=`, look only, verified live 2026-12-18: class, subclass and slot match): an eye for the Lid (Eye of
the Beast 13968, a Blackrock Spire quest drop's trinket), a dark staff for Waking Nightmare (Soulkeeper 1607, a world
drop), a green dragonscale cloak for the Shroud (Green Dragonskin Cloak 20579, a world boss drop), a seal ring for the
Seal (Lagrave's Seal 12038), a wraith band for the Band (Band of the Wraith 17000), a chain for the Torc (Selenium Chain
12025) and a dragon amulet for the Fetish (Drakefire Amulet 16309; the item keeps no stock effect, `like=` copies the
look only). None is another declaration's base or look, a quest reward alter, an entry or name an unbuilt design's doc
names (Sunken Temple, the three Molten Core docs, the T1 raids and sets), a Molten Core drop or one of the two BWL ids
on the T2 donor checklist. None checked in game.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The rings and the necks carry secondaries only (`primary=None`, share 0); the trinket keeps
its doc primary (Intellect, the Scarlet Monastery trinkets' precedent). No new shape.

**Effects**: sunken_temple_hard_mode_effects.py (the `sunken_temple_items` reservation, hard mode slice
223140-223179). Waking Nightmare, the Seal, the Torc and the Fetish grow with the item level (flat damage per item
level, the ward on spell power potency; G12 A), so they are `scale="budget"` (every tier above 71 carries its own
copies). The Lid, the Shroud and the Band are percents only (G22 A): one spell family for every tier, and the Lid's one
Use has one shared cooldown (G23).

**Sockets** (G25 A, "one red socket on every hard mode item, trinkets never"): Waking Nightmare +4 Crit, the Shroud
+4 Haste, the Seal +4 Haste, the Band +4 Crit, the Torc +4 Haste, the Fetish +4 Crit; none on the Lid.

**Declared multipliers**: Waking Nightmare takes HM_CASTER_TWO_HAND_MULT 0.5537 (the 60-100 caster two-hand cell 0.791
times the 0.7 effect discount, the Maraudon Zaetar's Last Breath's). The others are no weapon-tier slot.
"""

from lib.dsl.items import Socket, equip_spell, item, use_spell

from .ladders import VANILLA_HARD_MODE
from .sunken_temple_hard_mode_effects import (
    band_of_the_banished_223152,
    bloodletters_fetish_223157,
    jailers_torc_223155,
    seal_of_the_first_chain_223149,
    shroud_of_the_green_flight_223146,
    the_dreamers_lid_223140,
    waking_nightmare_223142,
)

BONUS_HASTE_4 = 3267  # stock SpellItemEnchantment, +4 Haste
BONUS_CRIT_4 = 2874   # stock SpellItemEnchantment, +4 Crit

HM_CASTER_TWO_HAND_MULT = 0.5537  # caster InventoryType 17, the 60-100 cell 0.791 x 0.7 (module docstring)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

LOOK_EYE_OF_THE_BEAST = 13968         # trinket (4 / 0 / 12), an eye
LOOK_SOULKEEPER = 1607                # staff (2 / 10 / 17), a dark staff
LOOK_GREEN_DRAGONSKIN_CLOAK = 20579   # cloak (4 / 1 / 16), green dragonscale
LOOK_LAGRAVES_SEAL = 12038            # ring (4 / 0 / 11), a seal ring
LOOK_BAND_OF_THE_WRAITH = 17000       # ring (4 / 0 / 11), a wraith band
LOOK_SELENIUM_CHAIN = 12025           # neck (4 / 0 / 2), a chain
LOOK_DRAKEFIRE_AMULET = 16309         # neck (4 / 0 / 2), a dragon amulet

# --- The Shade of Eranikus, Wake the Dreamer: hard mode --------------------------------------------------------------

# Trinket, Use: you sleep for 2 sec taking 90% less damage, then your damage and healing done rise 45% for 10 sec; 2 min
# (one spell, G21 A, G23). Intellect, Cooldown Haste. No socket.
item("sunk_hm_the_dreamers_lid", name="The Dreamer's Lid", like=LOOK_EYE_OF_THE_BEAST, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="CDH (Solo)",
     spells=(use_spell(the_dreamers_lid_223140),))
# Staff, Equip: your damaging spells may call a Nightmare Whelp that bolts your target for Shadow damage every 2 sec for
# 10 sec (scaled; G14 A). Intellect, Crit. One red socket, +4 Crit. The caster two-hander's multiplier.
item("sunk_hm_waking_nightmare", name="Waking Nightmare", like=LOOK_SOULKEEPER, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="Crit (Solo)",
     budget_mult=HM_CASTER_TWO_HAND_MULT, sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(waking_nightmare_223142, scale="budget"),))
# Cloak, Equip: a hit that leaves you below a third of your health fades you into the Dream, 80% less damage taken for
# 3 sec; once every 2 min (one spell, G22 A). Agility, Mastery. One red socket, +4 Haste.
item("sunk_hm_shroud_of_the_green_flight", name="Shroud of the Green Flight", like=LOOK_GREEN_DRAGONSKIN_CLOAK,
     bonding=BOP, ladder=VANILLA_HARD_MODE, primary="Agility (Solo)", secondary="Mastery (Solo)",
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(shroud_of_the_green_flight_223146),))

# --- Atal'alarion, The Wardens Return: hard mode ---------------------------------------------------------------------

# Ring, Equip: your attacks and damaging spells may lash the target with a chain for Physical damage, each lash within
# 10 sec of the last 50% harder, up to 3 times (scaled; G19 A). Haste, Mastery. One red socket, +4 Haste.
item("sunk_hm_seal_of_the_first_chain", name="Seal of the First Chain", like=LOOK_LAGRAVES_SEAL, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary=None, secondary="Haste/Mastery", primary_share=0,
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(seal_of_the_first_chain_223149, scale="budget"),))
# Ring, Equip: a hit that leaves you below a third of your health makes you Unbound, 40% less damage taken for 6 sec;
# once every 2 min, its own lockout (one spell, G20 A). Versatility, Cooldown Haste. One red socket, +4 Crit.
item("sunk_hm_band_of_the_banished", name="Band of the Banished", like=LOOK_BAND_OF_THE_WRAITH, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary=None, secondary="CDH/Versatility", primary_share=0,
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(band_of_the_banished_223152),))
# Neck, Equip: your helpful spells may bind the target in a ward that absorbs damage for 10 sec (scaled; G8 A).
# Haste, Cooldown Haste. One red socket, +4 Haste.
item("sunk_hm_jailers_torc", name="Jailer's Torc", like=LOOK_SELENIUM_CHAIN, bonding=BOP, ladder=VANILLA_HARD_MODE,
     primary=None, secondary="Haste/CDH", primary_share=0, sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(jailers_torc_223155, scale="budget"),))
# Neck, Equip: your critical hits make the target bleed for Physical damage every 2 sec for 6 sec; no stack (scaled;
# G18 A). Crit, Proc Chance. One red socket, +4 Crit.
item("sunk_hm_bloodletters_fetish", name="Bloodletter's Fetish", like=LOOK_DRAKEFIRE_AMULET, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary=None, secondary="Crit/Proc", primary_share=0, sockets=(Socket.RED,),
     socket_bonus=BONUS_CRIT_4, spells=(equip_spell(bloodletters_fetish_223157, scale="budget"),))
