"""
Classless enchants W1, Lingering Chaos (the Chaos Bolt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3, row 4). The spells are
`source/world/mystic_enchants_amp_chaos_bolt.py`, the server side
`src/server/game/Entities/Player/EnchantAmpChaosBolt.h` (the hook in `ApplyChaoticBurn`,
`src/server/scripts/Spells/spell_warlock_destruction.cpp`).

Spells 226930-226939 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_CHAOS_BOLT = 24
SPELL_AMP_CHAOS_BOLT_AURA = 226930
ITEM_SCROLL_AMP_CHAOS_BOLT = 79237

# The player spell the enchant names (one rank in this fork).
CHAOS_BOLT = 50796              # Chaos Bolt

# The numbers (AMPLIFIERS.md section 3; [start]). Stock Chaotic Burn is 25% of the hit (spell_warlock_destruction.cpp).
STOCK_BURN_PCT = 25
BURN_PCT = 50

# SpellIcon.dbc id and its texture path (Chaos Bolt's own).
ICON, TEXTURE = 3178, 'Interface\\Icons\\Ability_Warlock_ChaosBolt'

TEXT = (
    f"Chaotic Burn deals {BURN_PCT}% of Chaos Bolt's damage instead of {STOCK_BURN_PCT}%. A Chaos Bolt on a target "
    'that is still burning adds the damage the old burn had left to the new one, spread over its ticks. Also for the '
    'copies Havoc and Soulburn cast.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_CHAOS_BOLT, name='Lingering Chaos', item=ITEM_SCROLL_AMP_CHAOS_BOLT,
        aura=SPELL_AMP_CHAOS_BOLT_AURA, icon=TEXTURE,
        clauses=(
            Clause(TEXT, all_of(CHAOS_BOLT)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
