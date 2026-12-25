"""
Classless enchants W1, Swarming Wrath (the Wrath amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Wrath)). The spells are
`source/world/mystic_enchants_amp_wrath.py`, the server side `src/server/game/Entities/Player/EnchantAmpWrath.h` and
`src/server/scripts/Custom/custom_enchant_amp_wrath.cpp`.

Spells 226950-226959 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_WRATH = 26
SPELL_AMP_WRATH_AURA = 226950
ITEM_SCROLL_AMP_WRATH = 79239

# The player spells the enchant names (first ranks).
WRATH = 5176                    # Wrath

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_WRATH, name='Swarming Wrath', item=ITEM_SCROLL_AMP_WRATH,
        aura=SPELL_AMP_WRATH_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Swarming Wrath placeholder.',
                   all_of(WRATH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
