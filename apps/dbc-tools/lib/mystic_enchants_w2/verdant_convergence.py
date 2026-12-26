"""
Classless enchants W2, Verdant Convergence: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Verdant Convergence). The spells are
`source/world/mystic_enchants_verdant_convergence.py`, the server side
`src/server/game/Entities/Player/EnchantVerdantConvergence.h` and
`src/server/scripts/Custom/custom_enchant_verdant_convergence.cpp`.

Spells 226620-226639 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_VERDANT_CONVERGENCE = 30
SPELL_VERDANT_CONVERGENCE_AURA = 226620
ITEM_SCROLL_VERDANT_CONVERGENCE = 79220

# The player spells the enchant names (first ranks).
EARTH_SHOCK = 8042              # Earth Shock
ECLIPSE = 48516                 # Eclipse, the talent (Balance row 8)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_VERDANT_CONVERGENCE, name='Verdant Convergence', item=ITEM_SCROLL_VERDANT_CONVERGENCE,
        aura=SPELL_VERDANT_CONVERGENCE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Verdant Convergence placeholder.',
                   all_of(EARTH_SHOCK, ECLIPSE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
