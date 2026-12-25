"""
Classless enchants W1, Quickening Frost (the Frostbolt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Frostbolt)). The spells are
`source/world/mystic_enchants_amp_frostbolt.py`, the server side `src/server/game/Entities/Player/EnchantAmpFrostbolt.h`
and `src/server/scripts/Custom/custom_enchant_amp_frostbolt.cpp`.

Spells 226920-226929 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_FROSTBOLT = 23
SPELL_AMP_FROSTBOLT_AURA = 226920
ITEM_SCROLL_AMP_FROSTBOLT = 79236

# The player spells the enchant names (first ranks).
FROSTBOLT = 116                 # Frostbolt

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_FROSTBOLT, name='Quickening Frost', item=ITEM_SCROLL_AMP_FROSTBOLT,
        aura=SPELL_AMP_FROSTBOLT_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Quickening Frost placeholder.',
                   all_of(FROSTBOLT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
