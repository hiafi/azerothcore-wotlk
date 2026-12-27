"""
Classless enchants W4, Fury of the Titans: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Fury of the Titans). The spells
are `source/world/mystic_enchants_fury_of_the_titans.py`, the server side
`src/server/game/Entities/Player/EnchantFuryOfTheTitans.h` and
`src/server/scripts/Custom/custom_enchant_fury_of_the_titans.cpp`.

Spells 227070-227089 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_FURY_OF_THE_TITANS = 51
SPELL_FURY_OF_THE_TITANS_AURA = 227070
ITEM_SCROLL_FURY_OF_THE_TITANS = 79249

# The player spells the enchant names (first ranks).
HEROIC_STRIKE = 78      # Heroic Strike
MORTAL_STRIKE = 12294   # Mortal Strike
SLAM = 1464             # Slam

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# The builder clause (W4 WP1, decision 4a / 4b): the hits award the point in C++, once per hit with both 51 and
# 52 slotted (src/server/game/Entities/Player/EnchantWarriorPoints.h). The same text for both enchants.
BUILDER_TEXT = ("Your Heroic Strike, Mortal Strike and Slam hits award 1 combo point, and your combo "
                "points follow you to a new target. With Fury of the Titans and Warrior's Edge both "
                "slotted, a hit still awards 1.")

# Clause 1 is the Titanic Strike placeholder (WP4 writes it; no requirement, a new spell); clause 2 the builder
# clause, no requirement (`EnchantFuryOfTheTitans.h` CLAUSE_TITANIC_STRIKE, CLAUSE_BUILDER).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FURY_OF_THE_TITANS, name='Fury of the Titans', item=ITEM_SCROLL_FURY_OF_THE_TITANS,
        aura=SPELL_FURY_OF_THE_TITANS_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Fury of the Titans placeholder: Titanic Strike.'),
            Clause(BUILDER_TEXT),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
