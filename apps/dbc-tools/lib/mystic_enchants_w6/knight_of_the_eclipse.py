"""
Classless enchants W6, Knight of the Eclipse: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Knight of the Eclipse). The
spells are `source/world/mystic_enchants_knight_of_the_eclipse.py`, the server side
`src/server/game/Entities/Player/EnchantKnightOfTheEclipse.h` and
`src/server/scripts/Custom/custom_enchant_knight_of_the_eclipse.cpp`.

Spells 227390-227409 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_KNIGHT_OF_THE_ECLIPSE = 67
SPELL_KNIGHT_OF_THE_ECLIPSE_AURA = 227390
ITEM_SCROLL_KNIGHT_OF_THE_ECLIPSE = 79265

# The player spells the enchant names (first ranks).
SINISTER_STRIKE = 1752  # Sinister Strike
ECLIPSE = 48516         # Eclipse, the talent (Balance row 8; the trigger)
WRATH = 5176            # Wrath (the Solar Knight payoff)
STARFIRE = 2912         # Starfire (the Lunar Knight payoff)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_KNIGHT_OF_THE_ECLIPSE, name='Knight of the Eclipse', item=ITEM_SCROLL_KNIGHT_OF_THE_ECLIPSE,
        aura=SPELL_KNIGHT_OF_THE_ECLIPSE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Knight of the Eclipse placeholder.',
                   all_of(SINISTER_STRIKE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
