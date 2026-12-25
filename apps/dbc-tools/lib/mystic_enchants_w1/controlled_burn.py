"""
Classless enchants W1, Controlled Burn: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_controlled_burn.py`, the server side
`src/server/game/Entities/Player/EnchantControlledBurn.h` and
`src/server/scripts/Custom/custom_enchant_controlled_burn.cpp`.

Spells 226520-226539 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_CONTROLLED_BURN = 17
SPELL_CONTROLLED_BURN_AURA = 226520             # the slotted enchant
SPELL_CONTROLLED_BURN_DURATION_AURA = 226521    # clause 1: Immolate's duration modifier
SPELL_CONTROLLED_BURN_STACK_AURA = 226522       # clause 2: the builders' proc
SPELL_CONTROLLED_BURN_STACK = 226523            # clause 2: the stacks on the target, one debuff per caster
SPELL_CONTROLLED_BURN_SAVE = 226524             # clause 3: the saved Immolate's marker on the target, per caster
SPELL_CONTROLLED_BURN_HOT_STREAK_AURA = 226525  # clause 4: Conflagrate's hits counted toward Hot Streak
ITEM_SCROLL_CONTROLLED_BURN = 79215

# The player spells the enchant names (one rank each in this fork).
IMMOLATE = 348                  # Immolate
CHAOS_BOLT = 50796              # Chaos Bolt
INCINERATE = 29722              # Incinerate
SEARING_PAIN = 5676             # Searing Pain
SCORCH = 2948                   # Scorch (Mage)
CONFLAGRATE = 17962             # Conflagrate
HOT_STREAK = 44445              # Hot Streak, the talent (first rank)
STACK_BUILDERS = (CHAOS_BOLT, INCINERATE, SEARING_PAIN, SCORCH)

# The numbers (CASTER-MAPPING section 5; [start], first guesses for feel).
IMMOLATE_EXTRA_MS = 3000
FIRE_TAKEN_PCT_PER_STACK = 2
MAX_STACKS = 5
STACK_DURATION_S = 15           # not in the spec: the default taken here (Shadow Kindling's)
SAVE_MAX_DURATION_MS = 30000    # the marker's data duration; the script sets it to the saved Immolate's time left

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_CONTROLLED_BURN, TEXTURE_CONTROLLED_BURN = 1920, 'Interface\\Icons\\Spell_Fire_MasterOfElements'
ICON_STACK = 2998               # Ability_Mage_Burnout
ICON_SAVE = 2456                # Spell_Fire_BlueImmolation

DURATION_TEXT = f'Your Immolate lasts {IMMOLATE_EXTRA_MS // 1000} sec longer.'
STACK_TEXT = (
    'Your Chaos Bolt, Incinerate, Searing Pain and Scorch hits make the target take '
    f'{FIRE_TAKEN_PCT_PER_STACK}% more Fire damage from you for {STACK_DURATION_S} sec, stacking up to {MAX_STACKS} '
    'times.'
)
SAVE_TEXT = (
    'Your Chaos Bolt hit refreshes your Immolate on the target, and your next Conflagrate on it does not consume that '
    'Immolate.'
)
HOT_STREAK_TEXT = 'Your Conflagrate hits count toward Hot Streak, as Fireball does.'
CONTROLLED_BURN_TEXT = ' '.join((DURATION_TEXT, STACK_TEXT, SAVE_TEXT, HOT_STREAK_TEXT))

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CONTROLLED_BURN, name='Controlled Burn', item=ITEM_SCROLL_CONTROLLED_BURN,
        aura=SPELL_CONTROLLED_BURN_AURA, icon=TEXTURE_CONTROLLED_BURN,
        clauses=(
            Clause(DURATION_TEXT, all_of(IMMOLATE), aura=SPELL_CONTROLLED_BURN_DURATION_AURA),
            Clause(STACK_TEXT, all_of(any_of(*STACK_BUILDERS)), aura=SPELL_CONTROLLED_BURN_STACK_AURA),
            Clause(SAVE_TEXT, all_of(CHAOS_BOLT, IMMOLATE)),
            Clause(HOT_STREAK_TEXT, all_of(CONFLAGRATE, HOT_STREAK), aura=SPELL_CONTROLLED_BURN_HOT_STREAK_AURA),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
