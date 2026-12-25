"""
Classless enchants P1, Frozen Chaos: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_frozen_chaos.py`, the server side `src/server/game/Entities/Player/EnchantFrozenChaos.h`
and `src/server/scripts/Custom/custom_enchant_frozen_chaos.cpp`.

Spells 226300-226319 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_FROZEN_CHAOS = 6
SPELL_FROZEN_CHAOS_AURA = 226300
ITEM_SCROLL_FROZEN_CHAOS = 79204

SPELL_FROZEN_CHAOS_CHARGE = 226301

# The player spells the enchant names (one rank each in this fork).
CHAOS_BOLT = 50796
FROSTBOLT = 116
ICE_LANCE = 30455
CONE_OF_COLD = 120
FROST_SHOCK = 8056
CHARGE_SPELLS = (FROSTBOLT, ICE_LANCE, CONE_OF_COLD, FROST_SHOCK)

# The numbers (PILOT-MAPPING section 2; first guesses for feel, not tuned).
MAX_CHARGES = 4
CHARGE_DURATION_S = 20

# SpellIcon.dbc id and its texture path (a stock icon).
ICON_FROZEN_CHAOS, TEXTURE_FROZEN_CHAOS = 2132, 'Interface\\Icons\\Spell_Frost_FrozenCore'

FROZEN_CHAOS_TEXT = (
    'A critical strike with Frostbolt, Ice Lance, Cone of Cold or Frost Shock grants a Frozen Chaos charge for '
    f'{CHARGE_DURATION_S} sec, up to {MAX_CHARGES}. One cast grants at most one charge. While you hold a charge, Chaos '
    'Bolt ignores its cooldown, spends a charge and starts no cooldown.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FROZEN_CHAOS, name='Frozen Chaos', item=ITEM_SCROLL_FROZEN_CHAOS,
        aura=SPELL_FROZEN_CHAOS_AURA, icon=TEXTURE_FROZEN_CHAOS,
        clauses=(
            Clause(FROZEN_CHAOS_TEXT, all_of(CHAOS_BOLT, any_of(*CHARGE_SPELLS))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
