"""
Classless enchants W4, Wind Rager: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Wind Rager). The spells are
`source/world/mystic_enchants_wind_rager.py`, the server side `src/server/game/Entities/Player/EnchantWindRager.h` and
`src/server/scripts/Custom/custom_enchant_wind_rager.cpp`.

Spells 227130-227149 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_WIND_RAGER = 54
SPELL_WIND_RAGER_AURA = 227130
ITEM_SCROLL_WIND_RAGER = 79252

# The player spells the enchant names (first ranks).
WHIRLWIND = 1680    # Whirlwind

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W4 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_WIND_RAGER, name='Wind Rager', item=ITEM_SCROLL_WIND_RAGER,
        aura=SPELL_WIND_RAGER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Wind Rager placeholder.',
                   all_of(WHIRLWIND)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
