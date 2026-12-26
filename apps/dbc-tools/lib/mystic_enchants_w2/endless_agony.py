"""
Classless enchants W2, Endless Agony: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Endless Agony). The spells are
`source/world/mystic_enchants_endless_agony.py`, the server side `src/server/game/Entities/Player/EnchantEndlessAgony.h`
and `src/server/scripts/Custom/custom_enchant_endless_agony.cpp`.

Spells 226720-226739 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_ENDLESS_AGONY = 35
SPELL_ENDLESS_AGONY_AURA = 226720       # the slotted enchant
SPELL_ENDLESS_AGONY_STACK = 226721      # the stacks on the target, one debuff per caster
ITEM_SCROLL_ENDLESS_AGONY = 79225

# The player spells the enchant names (first ranks).
BANE_OF_AGONY = 980             # Bane of Agony
BANE_OF_DOOM = 200825           # Bane of Doom
MIND_FLAY = 15407               # Mind Flay (its ticks build the stacks, decision 6 A)

# Stock spells the scripts hook.
MIND_FLAY_TICK = 58381          # Mind Flay's damage tick

# The numbers (CASTER-MAPPING section 5; [start], first guesses for feel).
BANE_TAKEN_PCT_PER_STACK = 5
MAX_STACKS = 5
STACK_DURATION_S = 15           # not in the spec: the default taken here (Controlled Burn's)

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENDLESS_AGONY, TEXTURE_ENDLESS_AGONY = 544, 'Interface\\Icons\\Spell_Shadow_CurseOfSargeras'
ICON_STACK = 543                # Spell_Shadow_CurseOfMannoroth

ENDLESS_AGONY_TEXT = (
    f'Your Mind Flay ticks add a stack of Endless Agony to the target for {STACK_DURATION_S} sec, stacking up to '
    f'{MAX_STACKS} times. Each stack makes your Bane of Agony and Bane of Doom deal {BANE_TAKEN_PCT_PER_STACK}% more '
    'damage to that target.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ENDLESS_AGONY, name='Endless Agony', item=ITEM_SCROLL_ENDLESS_AGONY,
        aura=SPELL_ENDLESS_AGONY_AURA, icon=TEXTURE_ENDLESS_AGONY,
        clauses=(
            Clause(ENDLESS_AGONY_TEXT, all_of(any_of(BANE_OF_AGONY, BANE_OF_DOOM), MIND_FLAY)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
