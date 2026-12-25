"""
Classless enchants W1, Midnight Flames: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Midnight Flames). The spells are
`source/world/mystic_enchants_midnight_flames.py`, the server side
`src/server/game/Entities/Player/EnchantMidnightFlames.h` and
`src/server/scripts/Custom/custom_enchant_midnight_flames.cpp`.

Spells 226400-226419 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_MIDNIGHT_FLAMES = 11
SPELL_MIDNIGHT_FLAMES_AURA = 226400     # the slotted enchant; its spell_proc row is the ticks that add a stack
SPELL_SHADOW_KINDLING = 226401          # the stacks on the target, one debuff per caster
ITEM_SCROLL_MIDNIGHT_FLAMES = 79209

# The player spells the enchant names (one rank each in this fork).
PYROBLAST = 11366               # Pyroblast
CORRUPTION = 172                # Corruption
IMMOLATE = 348                  # Immolate
CONFLAGRATE = 17962             # Conflagrate; its DoT is the same spell's EFFECT_1
SHADOWFLAME = 47897             # Shadowflame, the cast (the requirement)
SHADOWFLAME_DOT = 47960         # Shadowflame's Fire DoT, the one that ticks
# The spells whose ticks add a stack (exact ids, through MysticEnchants::OriginalOf).
KINDLING_TICKS = (CORRUPTION, IMMOLATE, CONFLAGRATE, SHADOWFLAME_DOT)

# The numbers (CASTER-MAPPING section 4; [start], first guesses for feel).
MAX_STACKS = 5
STACK_DURATION_S = 15
DIRECT_PCT_PER_STACK = 10

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_MIDNIGHT_FLAMES, TEXTURE_MIDNIGHT_FLAMES = 3317, 'Interface\\Icons\\Ability_Warlock_ShadowFlame'
ICON_SHADOW_KINDLING = 164      # Spell_Shadow_Twilight

MIDNIGHT_FLAMES_TEXT = (
    'Each tick of your Corruption, Immolate, Conflagrate and Shadowflame adds Shadow Kindling to the target, stacking '
    f'up to {MAX_STACKS} times for {STACK_DURATION_S} sec. Your Pyroblast hit spends all your Shadow Kindling on the '
    f'target and deals {DIRECT_PCT_PER_STACK}% more direct damage per stack. Its damage over time is not raised.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MIDNIGHT_FLAMES, name='Midnight Flames', item=ITEM_SCROLL_MIDNIGHT_FLAMES,
        aura=SPELL_MIDNIGHT_FLAMES_AURA, icon=TEXTURE_MIDNIGHT_FLAMES,
        clauses=(
            Clause(MIDNIGHT_FLAMES_TEXT, all_of(PYROBLAST, any_of(CORRUPTION, IMMOLATE, CONFLAGRATE, SHADOWFLAME))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
