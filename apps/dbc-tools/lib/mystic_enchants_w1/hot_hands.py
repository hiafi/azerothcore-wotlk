"""
Classless enchants W1, Hot Hands: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Hot Hands). The spells are
`source/world/mystic_enchants_hot_hands.py`, the server side `src/server/game/Entities/Player/EnchantHotHands.h` and
`src/server/scripts/Custom/custom_enchant_hot_hands.cpp`.

Spells 226420-226439 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_HOT_HANDS = 12
SPELL_HOT_HANDS_AURA = 226420
ITEM_SCROLL_HOT_HANDS = 79210

# The player spells the enchant names (first ranks).
PYROBLAST = 11366               # Pyroblast
HOT_STREAK = 44445              # Hot Streak, the talent (Fire row 8)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HOT_HANDS, name='Hot Hands', item=ITEM_SCROLL_HOT_HANDS,
        aura=SPELL_HOT_HANDS_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Hot Hands placeholder.',
                   all_of(PYROBLAST, HOT_STREAK)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
