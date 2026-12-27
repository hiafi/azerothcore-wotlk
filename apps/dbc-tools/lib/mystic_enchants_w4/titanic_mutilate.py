"""
Classless enchants W4, Titanic Mutilate (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Titanic Mutilate (epic)). The spells
are `source/world/mystic_enchants_titanic_mutilate.py`, the server side
`src/server/game/Entities/Player/EnchantTitanicMutilate.h` and
`src/server/scripts/Custom/custom_enchant_titanic_mutilate.cpp`.

Spells 227170-227189 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_TITANIC_MUTILATE = 56
SPELL_TITANIC_MUTILATE_AURA = 227170
ITEM_SCROLL_TITANIC_MUTILATE = 79254

# The player spells the enchant names (first ranks).
MUTILATE = 1329    # Mutilate

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W4 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_TITANIC_MUTILATE, name='Titanic Mutilate', item=ITEM_SCROLL_TITANIC_MUTILATE,
        aura=SPELL_TITANIC_MUTILATE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Titanic Mutilate placeholder.',
                   all_of(MUTILATE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
