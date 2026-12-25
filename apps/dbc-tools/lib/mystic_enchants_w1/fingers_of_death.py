"""
Classless enchants W1, Fingers of Death: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Fingers of Death). The spells are
`source/world/mystic_enchants_fingers_of_death.py`, the server side
`src/server/game/Entities/Player/EnchantFingersOfDeath.h` and
`src/server/scripts/Custom/custom_enchant_fingers_of_death.cpp`.

Spells 226480-226499 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_FINGERS_OF_DEATH = 15
SPELL_FINGERS_OF_DEATH_AURA = 226480
ITEM_SCROLL_FINGERS_OF_DEATH = 79213

# The player spells the enchant names (first ranks).
ICE_LANCE = 30455               # Ice Lance
FINGERS_OF_FROST = 44543        # Fingers of Frost, the talent (Frost row 2)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FINGERS_OF_DEATH, name='Fingers of Death', item=ITEM_SCROLL_FINGERS_OF_DEATH,
        aura=SPELL_FINGERS_OF_DEATH_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Fingers of Death placeholder.',
                   all_of(ICE_LANCE, FINGERS_OF_FROST)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
