"""
Classless enchants W1, Focused Barrage (the Arcane Missiles amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Arcane Missiles)). The spells are
`source/world/mystic_enchants_amp_arcane_missiles.py`, the server side
`src/server/game/Entities/Player/EnchantAmpArcaneMissiles.h` and
`src/server/scripts/Custom/custom_enchant_amp_arcane_missiles.cpp`.

Spells 226910-226919 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_ARCANE_MISSILES = 22
SPELL_AMP_ARCANE_MISSILES_AURA = 226910
ITEM_SCROLL_AMP_ARCANE_MISSILES = 79235

# The player spells the enchant names (first ranks).
ARCANE_MISSILES = 5143          # Arcane Missiles, the channel (its missile is 7268)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_ARCANE_MISSILES, name='Focused Barrage', item=ITEM_SCROLL_AMP_ARCANE_MISSILES,
        aura=SPELL_AMP_ARCANE_MISSILES_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Focused Barrage placeholder.',
                   all_of(ARCANE_MISSILES)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
