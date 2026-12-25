"""
Classless enchants W1, Gathering Dread (the Haunt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Haunt)). The spells are
`source/world/mystic_enchants_amp_haunt.py`, the server side `src/server/game/Entities/Player/EnchantAmpHaunt.h` and
`src/server/scripts/Custom/custom_enchant_amp_haunt.cpp`.

Spells 226940-226949 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_HAUNT = 25
SPELL_AMP_HAUNT_AURA = 226940
ITEM_SCROLL_AMP_HAUNT = 79238

# The player spells the enchant names (first ranks).
HAUNT = 48181                   # Haunt

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_HAUNT, name='Gathering Dread', item=ITEM_SCROLL_AMP_HAUNT,
        aura=SPELL_AMP_HAUNT_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Gathering Dread placeholder.',
                   all_of(HAUNT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
