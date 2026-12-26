"""
Classless enchants W2, Splintering Ice (the Ice Lance amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Ice Lance)). The spells are
`source/world/mystic_enchants_amp_ice_lance.py`, the server side `src/server/game/Entities/Player/EnchantAmpIceLance.h`
and `src/server/scripts/Custom/custom_enchant_amp_ice_lance.cpp`.

Spells 226980-226989 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_ICE_LANCE = 36
SPELL_AMP_ICE_LANCE_AURA = 226980
ITEM_SCROLL_AMP_ICE_LANCE = 79242

# The player spells the enchant names (first ranks).
ICE_LANCE = 30455               # Ice Lance

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_ICE_LANCE, name='Splintering Ice', item=ITEM_SCROLL_AMP_ICE_LANCE,
        aura=SPELL_AMP_ICE_LANCE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Splintering Ice placeholder.',
                   all_of(ICE_LANCE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
