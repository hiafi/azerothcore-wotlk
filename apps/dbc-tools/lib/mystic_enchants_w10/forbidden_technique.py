"""
Classless enchants W10, Forbidden Technique: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Forbidden Technique (Subtlety x
hunter shots)). The spells are `source/world/mystic_enchants_forbidden_technique.py`, the server side
`src/server/game/Entities/Player/EnchantForbiddenTechnique.h` and
`src/server/scripts/Custom/custom_enchant_forbidden_technique.cpp`.

Spells 228200-228219 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_FORBIDDEN_TECHNIQUE = 94
SPELL_FORBIDDEN_TECHNIQUE_AURA = 228200
ITEM_SCROLL_FORBIDDEN_TECHNIQUE = 79307

# The player spells the enchant names (first ranks).
AMBUSH = 8676  # Ambush

ICON, TEXTURE = 2959, 'Interface\\Icons\\Ability_Rogue_ShadowDance'

# 1-based, the order of the clauses (EnchantForbiddenTechnique.h Clauses).
CLAUSE_TECHNIQUE = 1

# Stub (W10 WP1): the texts are placeholders. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FORBIDDEN_TECHNIQUE, name='Forbidden Technique', item=ITEM_SCROLL_FORBIDDEN_TECHNIQUE,
        aura=SPELL_FORBIDDEN_TECHNIQUE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Forbidden Technique placeholder.', all_of(AMBUSH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
