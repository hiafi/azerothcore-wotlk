"""
Classless enchants W5, Fire Watch: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Fire Watch). The spells are
`source/world/mystic_enchants_fire_watch.py`, the server side `src/server/game/Entities/Player/EnchantFireWatch.h` and
`src/server/scripts/Custom/custom_enchant_fire_watch.cpp`.

Spells 227310-227329 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_FIRE_WATCH = 63
SPELL_FIRE_WATCH_AURA = 227310          # the slotted enchant (hidden); its removal takes the Fire Watch stacks away
SPELL_EXPLOSIVE_CHARGE = 227311         # the charge on the enemy, 3 sec; explodes when it ends
SPELL_EXPLOSIVE_CHARGE_BLAST = 227312   # the explosion: Fire on melee attack power, the target and enemies near it
SPELL_FIRE_WATCH_BUFF = 227313          # the trap stacks on the hunter
ITEM_SCROLL_FIRE_WATCH = 79261

# The player spells the enchant names (first ranks).
LAVA_LASH = 60103          # Lava Lash
IMMOLATION_TRAP = 13795    # Immolation Trap
EXPLOSIVE_TRAP = 13813     # Explosive Trap

# The Lava Lash twins that carry the charge binding (each counts as Lava Lash through OriginalOf).
ICE_LASH = 226361          # Ice Lash's Lava Lash (enchant 9)
LAVA_SWEEP = 227471        # Lava Sweep's cone (enchant 71): a charge on its main target only
LAVA_LASH_SPELLS = (LAVA_LASH, ICE_LASH, LAVA_SWEEP)

# The numbers (MELEE-MAPPING section 4; [start] where marked).
CHARGE_DELAY_S = 3
CHARGE_AP_POTENCY = 40.0        # [start] melee attack power (ruled A, 2026-12-27)
CHARGE_RADIUS = 8
STACK_PCT = 5                   # [start] more trap damage per stack
STACK_MAX = 5
STACK_DURATION_S = 15
STACK_GAP_MS = 1000             # default: at most one stack a second, so one blast on a pack gives one stack
SPELL_LEVEL_LAVA_LASH = 30      # Lava Lash 60103's level: the potency anchor of the explosion

# SpellIcon.dbc ids and texture paths (stock icons).
ICON, TEXTURE = 37, 'Interface\\Icons\\Spell_Fire_SelfDestruct'   # Explosive Trap's own icon
ICON_EXPLOSIVE_CHARGE = 355     # INV_Misc_Bomb_05

CHARGE_TEXT = (
    f'Your Lava Lash leaves an Explosive Charge on the target. After {CHARGE_DELAY_S} sec it explodes, dealing Fire '
    f'damage to the target and enemies within {CHARGE_RADIUS} yards. Ice Lash and Lava Sweep count as Lava Lash.'
)
STACKS_TEXT = (
    f'Damage from your Immolation Trap and Explosive Trap grants Fire Watch for {STACK_DURATION_S} sec, stacking up '
    f'to {STACK_MAX} times: each stack increases your trap damage by {STACK_PCT}%.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FIRE_WATCH, name='Fire Watch', item=ITEM_SCROLL_FIRE_WATCH,
        aura=SPELL_FIRE_WATCH_AURA, icon=TEXTURE,
        clauses=(
            Clause(CHARGE_TEXT, all_of(LAVA_LASH)),
            Clause(STACKS_TEXT, all_of(any_of(IMMOLATION_TRAP, EXPLOSIVE_TRAP))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
