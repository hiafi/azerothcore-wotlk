"""
The five Maraudon hard mode items (docs/dungeons/maraudon-rework.md ## Loot, "Hard mode list", approved 2026-12-13,
decisions 42 and 43; copied in docs/dungeons/dungeon-loot-vanilla.md "### Maraudon"; the gear HANDOFF section 4.3):
one drops from Princess Theradras's hard mode list (Mother of the Centaur) on every hard mode kill, on top of her heroic
loot. No loot tables here (the dungeon build's loot WP wires them: the hard mode `LootMode 2` group, HANDOFF section
1.2); the 44 list items are maraudon_list_a.py, maraudon_list_b.py and maraudon_list_c.py.

All five are new items on the hard mode ladder (`vanilla_hard_mode`: 71 / 81 / 91 / 101 Epic, required level 60,
ladders.py), Bind on Pickup, unique-equipped across their tiers (automatic for an effect item: one limit category
each), and pay 0.7 of the budget (the effect discount, the default). Keys `mara_hm_` (HANDOFF section 3).

**Blade of Eternal Darkness** (G2 A, user 2026-12-16): decision 42 moves the stock epic 17780 to this list. The DSL
refuses `base=` on a ladder whose first tier has an explicit level (lib/dsl/items.py), so the hard mode Blade is a new
key wearing the stock name and look (`name="Blade of Eternal Darkness"`, `like=17780`), every tier minted. The stock
17780 is never edited: it keeps its 54 epic row and its stock Engulfing Shadows 21978, and stops dropping when the
build's loot WP takes it out of Theradras's reference 35009. The two entries share a name (the test allows exactly the
stock row and this key's minted entries). The stock row's Flags 64 (PLAYERCAST) is not copied (`like=` copies the
look only); its Equip is an aura the item applies, untouched by the flag (STAGE-MARG-HM report, HM-Q4).

**Looks** (`like=`, look only, verified live: class and subclass match, and the slot, but for Mother's Grief): a chain
of links for the Chain (a Scourge Invasion boss's drop), a rune stone for Bond of Stone (a quest reward's, unaltered), a
glowing wooden staff for Zaetar's Last Breath (an epic world drop), a bladed fist for Mother's Grief (Vilerend Slicer
11603, a main hand fist, a Blackrock Depths drop: every level-fit one-hand fist is another declaration's look;
`InventoryType=13` sets the doc's one-hand slot, the Dire Maul Distracting Dagger precedent). None is another
declaration's base or look, a quest reward alter, a name or entry an unbuilt design's doc names (Sunken Temple, the
three Molten Core docs, the T1 raids and sets, and Maraudon's own), the two BWL ids on the T2 donor checklist, a named
Sunken Temple or Molten Core boss drop, or one of this stage's 34 stock entries (the Blade's own 17780 excepted, G2 A)
or the stock twin 17733. None checked in game.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The neck and the trinket carry secondaries only (`primary=None`, share 0; Bond of Stone's
Parry / Versatility is the rule-free "Parry/Versatility (Any)", 83, the Blackrock Spire precedent). No new shape.

**Effects**: maraudon_hard_mode_effects.py (the `maraudon_items` reservation, hard mode slice 218970-218989). All
five grow with the item level, so all are `scale="budget"` (every tier above 71 carries its own copies; Bond of Stone's
Use each its own cooldown, G15 A).

**Sockets** (G21 A, "hard mode items carry 1, trinkets never"): one red socket on the Chain (+4 Crit, its first
secondary), Zaetar's Last Breath (+4 Haste), Mother's Grief (+4 Haste) and the Blade (+4 Crit); none on Bond of Stone
(a trinket).

**Declared multipliers** (the Blackrock gear fix pass, REVIEW S3; the HANDOFF section 4.3): Zaetar's Last Breath takes
HM_CASTER_TWO_HAND_MULT 0.5537 (the 60-100 caster two-hand cell 0.791 times the 0.7 effect discount, the Razorfen Kraul
Jawbone's), Mother's Grief and the Blade HM_SOCKETED_THIN_MULT 0.6 (the floor of the thin socketed hard mode
one-handers with an effect: the Rimeblade, the Void-touched Fang). The neck and the trinket are no weapon-tier slot.
"""

from lib.dsl.items import Socket, equip_spell, item, use_spell

from .ladders import VANILLA_HARD_MODE
from .maraudon_hard_mode_effects import (
    blade_of_eternal_darkness_218970,
    bond_of_stone_218976,
    chain_of_the_first_khans_218973,
    mothers_grief_218981,
    zaetars_last_breath_218978,
)

BONUS_HASTE_4 = 3267  # stock SpellItemEnchantment, +4 Haste
BONUS_CRIT_4 = 2874   # stock SpellItemEnchantment, +4 Crit

HM_CASTER_TWO_HAND_MULT = 0.5537  # caster InventoryType 17, the 60-100 cell 0.791 x 0.7 (module docstring)
HM_SOCKETED_THIN_MULT = 0.6       # a socketed hard mode one-hander with an effect (module docstring)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
INVTYPE_WEAPON = 13  # one-hand

LOOK_BLADE_OF_ETERNAL_DARKNESS = 17780  # dagger (2 / 15 / 13): the stock Blade itself (G2 A)
LOOK_CHAINS_OF_THE_LICH = 23125         # neck (4 / 0 / 2), a chain of links (Balzaphon's drop)
LOOK_SCOURGEBANE = 30696                # trinket (4 / 0 / 12), a carved rune stone (a quest reward, unaltered)
LOOK_GLOWING_BRIGHTWOOD_STAFF = 812     # staff (2 / 10 / 17), a glowing wooden staff (an epic world drop)
LOOK_VILEREND_SLICER = 11603            # fist weapon (2 / 13), a main hand bladed fist (BRD): one-hand here

# --- Princess Theradras, Mother of the Centaur: hard mode ------------------------------------------------------------

# Neck, Equip: your attacks and damaging spells may call a spectral Khan who charges the target for Physical damage
# (scaled; G6 A). Crit, Haste. One red socket, +4 Crit.
item("mara_hm_chain_of_the_first_khans", name="Chain of the First Khans", like=LOOK_CHAINS_OF_THE_LICH, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary=None, secondary="Crit/Haste", primary_share=0,
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(chain_of_the_first_khans_218973, scale="budget"),))
# Trinket, Use: you take 20% less damage for 8 sec; each hit you take meanwhile (at most 10) adds to a Nature burst
# around you when it ends (scaled; G24 A). Parry, Versatility (tank). No socket.
item("mara_hm_bond_of_stone", name="Bond of Stone", like=LOOK_SCOURGEBANE, bonding=BOP, ladder=VANILLA_HARD_MODE,
     primary=None, secondary="Parry/Versatility (Any)", primary_share=0,
     spells=(use_spell(bond_of_stone_218976, scale="budget"),))
# Staff, Equip: your helpful spells may leave a bloom at the target that heals allies within 6 yd over 6 sec (scaled;
# G5 A). Intellect, Haste. One red socket, +4 Haste. The caster two-hander's multiplier.
item("mara_hm_zaetars_last_breath", name="Zaetar's Last Breath", like=LOOK_GLOWING_BRIGHTWOOD_STAFF, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="Haste (Solo)",
     budget_mult=HM_CASTER_TWO_HAND_MULT, sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(zaetars_last_breath_218978, scale="budget"),))
# One-hand fist weapon, Equip: each melee hit grants a stack of Grief, haste rating, up to 5 stacks, falling 4 sec after
# the last hit (scaled; G17 A). Agility, Haste. One red socket, +4 Haste. The socketed one-hander's multiplier.
item("mara_hm_mothers_grief", name="Mother's Grief", like=LOOK_VILEREND_SLICER, InventoryType=INVTYPE_WEAPON,
     bonding=BOP, ladder=VANILLA_HARD_MODE, primary="Agility (Solo)", secondary="Haste (Solo)",
     budget_mult=HM_SOCKETED_THIN_MULT, sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(mothers_grief_218981, scale="budget"),))
# One-hand dagger, Equip: your damaging spells may strike the target for Shadow damage and restore mana (Engulfing
# Shadows rebuilt, scaled; G2 A: a new key wearing the stock 17780's name and look). Intellect, Crit. One red socket,
# +4 Crit. The socketed one-hander's multiplier.
item("mara_hm_blade_of_eternal_darkness", name="Blade of Eternal Darkness", like=LOOK_BLADE_OF_ETERNAL_DARKNESS,
     bonding=BOP, ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="Crit (Solo)",
     budget_mult=HM_SOCKETED_THIN_MULT, sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(blade_of_eternal_darkness_218970, scale="budget"),))
