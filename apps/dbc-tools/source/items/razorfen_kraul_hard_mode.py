"""
The three Razorfen Kraul hard mode items (docs/dungeons/razorfen-kraul-rework.md ## Loot, "Hard mode: Charlga
Razorflank, The Plagued Well", approved, ruling 36; copied in docs/dungeons/dungeon-loot-vanilla.md "### Razorfen
Kraul"; the gear HANDOFF section 4.3): one drops from Charlga Razorflank's hard mode list (and the risen crone's) on
every hard mode kill, on top of the heroic loot. No loot tables here (the dungeon build's loot WP wires them: the hard
mode `LootMode 2` group, HANDOFF section 1.2); the 44 list items are razorfen_kraul_trunk.py and
razorfen_kraul_warrens.py.

All three are new items on the hard mode ladder (`vanilla_hard_mode`: 71 / 81 / 91 / 101 Epic, required level 60,
ladders.py), Bind on Pickup, unique-equipped across their tiers (automatic for an effect item: one limit category
each), and pay 0.7 of the budget (the effect discount, the default). Keys `rfk_hm_` (HANDOFF section 3). The look of
each is a stock item (`like=`, look only, verified live: class, subclass and slot match; none checked in game): a bone
staff, a bristled shield, a vial of blood.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed (Even shapes). No new shape: Crit/Haste, Block/Mastery and the Solo primaries are live. The Vial
is a generic trinket with no primary (the list gives it Crit and Haste only), so it takes the secondaries at full
share, the shared Loot lists rule for jewelry.

**Effects**: razorfen_kraul_hard_mode_effects.py (the `razorfen_kraul_items` reservation, hard mode slice
218690-218719). The Tainted Well's tick grows with the item level, so the Jawbone is `scale="budget"` (every tier above
71 carries its own copies). Swollen (the Bulwark) and the Vial's damage done and burn are percents (G9 A): one spell
for every tier, not scaled, so a player holding two tiers of the Vial shares one cooldown.

**Sockets** (G15 A, "hard mode items carry 1, trinkets never"): one red socket with the stock +4 Crit bonus on the
Jawbone (damage gear, Crit its first secondary) and one blue socket with the stock +4 Block bonus on the Bulwark (tank
gear, Block its first secondary); none on the Vial.

**Declared multipliers** (the Blackrock gear fix pass, REVIEW S1 and S3; the Scarlet Monastery hard mode numbers):
the staff takes HM_CASTER_TWO_HAND_MULT 0.5537 (the 60-100 caster two-hand cell 0.791 times the 0.7 effect discount
on every tier: the 101 tier's 101-200 cell is a TBC-fit jump), as the Staff of the Consecrated Hall; the socketed
shield with an effect takes HM_SOCKETED_THIN_MULT 0.6, as the Garrison Bulwark and the Black Anvil Bulwark. The
trinket is no weapon-tier slot.
"""

from lib.dsl.items import Socket, equip_spell, item, use_spell

from .ladders import VANILLA_HARD_MODE
from .razorfen_kraul_hard_mode_effects import (
    bulwark_of_the_boar_god_218692,
    jawbone_of_the_risen_crone_218690,
    vial_of_tainted_blood_218694,
)

BONUS_CRIT_4 = 2874   # stock SpellItemEnchantment, +4 Crit (damage gear's red socket)
BONUS_BLOCK_4 = 2972  # stock SpellItemEnchantment, +4 Block (tank gear's blue socket)

HM_CASTER_TWO_HAND_MULT = 0.5537  # caster InventoryType 17, the 60-100 cell 0.791 x 0.7 (module docstring)
HM_SOCKETED_THIN_MULT = 0.6       # a socketed hard mode shield with an effect (module docstring)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

LOOK_CRYPTBONE_STAFF = 2013     # staff (2 / 10 / 17), a bone staff
# shield (4 / 6 / 14); boar bristles. Not Savage Boar's Guard 10767: the Razorfen Downs design alters it (m3 A,
# 2026-12-10); no dungeon design lists this one
LOOK_BRISTLEBARK_BUCKLER = 15894
LOOK_DEMONS_BLOOD = 10779       # trinket (4 / 0 / 12), a vial of blood

# --- Charlga Razorflank, The Plagued Well ----------------------------------------------------------------------------

# Staff, Equip: damaging spells may open a Tainted Well under the target for 8 sec, Shadow damage every sec to enemies
# in combat in it (scaled). Intellect, Crit, Haste. One red socket, +4 Crit. The caster two-hander's multiplier.
item("rfk_hm_jawbone_of_the_risen_crone", name="Jawbone of the Risen Crone", like=LOOK_CRYPTBONE_STAFF, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Intellect (Solo)", secondary="Crit/Haste",
     budget_mult=HM_CASTER_TWO_HAND_MULT, sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(jawbone_of_the_risen_crone_218690, scale="budget"),))
# Shield, Equip: blocking may make you Swollen, larger with +5% damage done for 10 sec (a percent: one spell for every
# tier). Strength, Block, Mastery. One blue socket, +4 Block (tank gear). The socketed shield's multiplier.
item("rfk_hm_bulwark_of_the_boar_god", name="Bulwark of the Boar God", like=LOOK_BRISTLEBARK_BUCKLER, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary="Strength (Solo)", secondary="Block/Mastery",
     budget_mult=HM_SOCKETED_THIN_MULT, sockets=(Socket.BLUE,), socket_bonus=BONUS_BLOCK_4,
     spells=(equip_spell(bulwark_of_the_boar_god_218692),))
# Trinket, Use (2 min): +15% damage done for 20 sec while the blood burns you for 2% of your maximum health every 2 sec
# (percents: one spell for every tier). Crit, Haste: a generic trinket, no primary. No socket.
item("rfk_hm_vial_of_tainted_blood", name="Vial of Tainted Blood", like=LOOK_DEMONS_BLOOD, bonding=BOP,
     ladder=VANILLA_HARD_MODE, primary=None, secondary="Crit/Haste", primary_share=0,
     spells=(use_spell(vial_of_tainted_blood_218694),))
