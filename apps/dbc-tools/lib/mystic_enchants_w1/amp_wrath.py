"""
Classless enchants W1, Swarming Wrath (the Wrath amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3, row 6). The spells are
`source/world/mystic_enchants_amp_wrath.py`, the server side `src/server/game/Entities/Player/EnchantAmpWrath.h` and
`src/server/scripts/Custom/custom_enchant_amp_wrath.cpp`.

Spells 226950-226959 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_WRATH = 26
SPELL_AMP_WRATH_AURA = 226950
ITEM_SCROLL_AMP_WRATH = 79239

# The player spell the enchant names (one rank in this fork).
WRATH = 5176                    # Wrath

# The numbers (AMPLIFIERS.md section 3; [start]).
EXTEND_S = 2
CAP_S = 6                       # for each application of Insect Swarm

# SpellIcon.dbc id and its texture path (Wrath's own).
ICON, TEXTURE = 263, 'Interface\\Icons\\Spell_Nature_AbolishMagic'

TEXT = (
    f'Critical strikes with Wrath lengthen your Insect Swarm or Plague on the target by {EXTEND_S} sec, up to '
    f'{CAP_S} sec for each time you apply it.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_WRATH, name='Swarming Wrath', item=ITEM_SCROLL_AMP_WRATH,
        aura=SPELL_AMP_WRATH_AURA, icon=TEXTURE,
        clauses=(
            Clause(TEXT, all_of(WRATH)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
