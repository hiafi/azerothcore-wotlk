"""
Classless enchants W3, Elemental Destruction: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Elemental Destruction). The spells are
`source/world/mystic_enchants_elemental_destruction.py`, the server side
`src/server/game/Entities/Player/EnchantElementalDestruction.h` and
`src/server/scripts/Custom/custom_enchant_elemental_destruction.cpp`.

Spells 226780-226799 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_ELEMENTAL_DESTRUCTION = 41
SPELL_ELEMENTAL_DESTRUCTION_AURA = 226780
ITEM_SCROLL_ELEMENTAL_DESTRUCTION = 79228

# The player spells the enchant names (first ranks).
LIGHTNING_BOLT = 403            # Lightning Bolt
IMMOLATE = 348                  # Immolate

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ELEMENTAL_DESTRUCTION, name='Elemental Destruction', item=ITEM_SCROLL_ELEMENTAL_DESTRUCTION,
        aura=SPELL_ELEMENTAL_DESTRUCTION_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Elemental Destruction placeholder.',
                   all_of(LIGHTNING_BOLT, IMMOLATE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
