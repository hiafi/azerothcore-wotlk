"""
Classless enchants W1, Stoked Fire (the Smite amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Smite)). The spells are
`source/world/mystic_enchants_amp_smite.py`, the server side `src/server/game/Entities/Player/EnchantAmpSmite.h` and
`src/server/scripts/Custom/custom_enchant_amp_smite.cpp`.

Spells 226970-226979 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_SMITE = 28
SPELL_AMP_SMITE_AURA = 226970
ITEM_SCROLL_AMP_SMITE = 79241

# The player spells the enchant names (first ranks).
SMITE = 585                     # Smite

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_SMITE, name='Stoked Fire', item=ITEM_SCROLL_AMP_SMITE,
        aura=SPELL_AMP_SMITE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Stoked Fire placeholder.',
                   all_of(SMITE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
