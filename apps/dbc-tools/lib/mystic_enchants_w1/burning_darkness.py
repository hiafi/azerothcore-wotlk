"""
Classless enchants W1, Burning Darkness: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_burning_darkness.py`, the server side
`src/server/game/Entities/Player/EnchantBurningDarkness.h` and
`src/server/scripts/Custom/custom_enchant_burning_darkness.cpp`.

Spells 226560-226579 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_BURNING_DARKNESS = 19
SPELL_BURNING_DARKNESS_AURA = 226560        # the slotted enchant; its spell_proc row is the periodic crits
SPELL_BURNING_DARKNESS_SHADOWFLAME = 226561  # clause 1: Shadowflame's damage over time lasts longer
SPELL_BURNING_DARKNESS_SHADOWBURN = 226562  # clause 4: the stacks for the next Shadowburn
SPELL_BURNING_DARKNESS_CONFLAGRATE = 226563  # clause 5: the stacks for the next Conflagrate
ITEM_SCROLL_BURNING_DARKNESS = 79217

# The player spells the enchant names (one rank each in this fork; Pyroclasm is the talent's first rank).
SHADOWFLAME = 47897             # Shadowflame, the cast (its DoT is 47960)
SHADOWFLAME_DOT = 47960
PYROCLASM = 18096               # the talent; its buffs are 18093, 63243 and 63244
PYROCLASM_BUFFS = (18093, 63243, 63244)
SHADOW_BOLT = 686
UNSTABLE_AFFLICTION = 30108
CORRUPTION = 172
SHADOWBURN = 17877              # the cast; Warlock::SPELL_SHADOWBURN is its debuff 29341
CONFLAGRATE = 17962

# The numbers (CASTER-MAPPING section 5 and the orchestrator's rulings; [start]).
SHADOWFLAME_EXTRA_MS = 6000
PYROCLASM_EXTRA_MS = 5000
PYROCLASM_BONUS_PCT = 10        # Shadow Bolt and Unstable Affliction during Pyroclasm
STACK_PCT = 5                   # [start] per stack
MAX_STACKS = 5                  # [start]
STACK_DURATION_S = 15           # [start]

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_BURNING_DARKNESS, TEXTURE_BURNING_DARKNESS = 1986, 'Interface\\Icons\\Spell_Shadow_ShadowandFlame'
ICON_SHADOWBURN = 1590          # Spell_Shadow_ScourgeBuild, Shadowburn's
ICON_CONFLAGRATE = 12           # Spell_Fire_Fireball, Conflagrate's

SHADOWFLAME_TEXT = f'Your Shadowflame\'s damage over time lasts {SHADOWFLAME_EXTRA_MS // 1000} sec longer.'
PYROCLASM_TEXT = f'Your Pyroclasm lasts {PYROCLASM_EXTRA_MS // 1000} sec longer.'
PYROCLASM_BONUS_TEXT = (
    f'While Pyroclasm is on you, your Shadow Bolt and Unstable Affliction deal {PYROCLASM_BONUS_PCT}% more damage.'
)


def stack_text(spender: str) -> str:
    return (f'Your Corruption and Unstable Affliction critical strikes make your next {spender} deal {STACK_PCT}% '
            f'more damage for {STACK_DURATION_S} sec, stacking up to {MAX_STACKS} times. {spender} spends them.')


SHADOWBURN_TEXT = stack_text('Shadowburn')
CONFLAGRATE_TEXT = stack_text('Conflagrate')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BURNING_DARKNESS, name='Burning Darkness', item=ITEM_SCROLL_BURNING_DARKNESS,
        aura=SPELL_BURNING_DARKNESS_AURA, icon=TEXTURE_BURNING_DARKNESS,
        clauses=(
            Clause(SHADOWFLAME_TEXT, all_of(SHADOWFLAME), aura=SPELL_BURNING_DARKNESS_SHADOWFLAME),
            Clause(PYROCLASM_TEXT, all_of(PYROCLASM)),
            Clause(PYROCLASM_BONUS_TEXT, all_of(PYROCLASM, any_of(SHADOW_BOLT, UNSTABLE_AFFLICTION))),
            Clause(SHADOWBURN_TEXT, all_of(SHADOWBURN, any_of(CORRUPTION, UNSTABLE_AFFLICTION))),
            Clause(CONFLAGRATE_TEXT, all_of(CONFLAGRATE, any_of(CORRUPTION, UNSTABLE_AFFLICTION))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
