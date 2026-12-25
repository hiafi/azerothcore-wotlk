"""
Classless enchants W1, Controlled Burn: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_controlled_burn.py`, the server side
`src/server/game/Entities/Player/EnchantControlledBurn.h` and
`src/server/scripts/Custom/custom_enchant_controlled_burn.cpp`.

Spells 226520-226539 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_CONTROLLED_BURN = 17
SPELL_CONTROLLED_BURN_AURA = 226520
ITEM_SCROLL_CONTROLLED_BURN = 79215

# The player spells the enchant names (first ranks).
IMMOLATE = 348                  # Immolate

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CONTROLLED_BURN, name='Controlled Burn', item=ITEM_SCROLL_CONTROLLED_BURN,
        aura=SPELL_CONTROLLED_BURN_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Controlled Burn placeholder.',
                   all_of(IMMOLATE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
