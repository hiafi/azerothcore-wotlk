"""
Classless enchants W4, Master of Shadows: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Master of Shadows). The spells
are `source/world/mystic_enchants_master_of_shadows.py`, the server side
`src/server/game/Entities/Player/EnchantMasterOfShadows.h` and
`src/server/scripts/Custom/custom_enchant_master_of_shadows.cpp`.

Spells 227030-227049 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_MASTER_OF_SHADOWS = 49
SPELL_MASTER_OF_SHADOWS_AURA = 227030
ITEM_SCROLL_MASTER_OF_SHADOWS = 79247

# The player spells the enchant names (first ranks).
SINISTER_STRIKE = 1752    # Sinister Strike
EVISCERATE = 2098         # Eviscerate
RUPTURE = 1943            # Rupture

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W4 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MASTER_OF_SHADOWS, name='Master of Shadows', item=ITEM_SCROLL_MASTER_OF_SHADOWS,
        aura=SPELL_MASTER_OF_SHADOWS_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Master of Shadows placeholder.',
                   all_of(SINISTER_STRIKE, any_of(EVISCERATE, RUPTURE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
