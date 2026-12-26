"""
Classless enchants W3, Purging Fire (the Exorcism amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3c (Exorcism)). The spells are
`source/world/mystic_enchants_amp_exorcism.py`, the server side `src/server/game/Entities/Player/EnchantAmpExorcism.h`
and `src/server/scripts/Custom/custom_enchant_amp_exorcism.cpp`.

Spells 227020-227029 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_EXORCISM = 48
SPELL_AMP_EXORCISM_AURA = 227020
ITEM_SCROLL_AMP_EXORCISM = 79246

# The player spells the enchant names (first ranks).
EXORCISM = 879                  # Exorcism

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_EXORCISM, name='Purging Fire', item=ITEM_SCROLL_AMP_EXORCISM,
        aura=SPELL_AMP_EXORCISM_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Purging Fire placeholder.',
                   all_of(EXORCISM)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
