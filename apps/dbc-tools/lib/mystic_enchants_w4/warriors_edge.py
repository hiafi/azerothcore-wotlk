"""
Classless enchants W4, Warrior's Edge: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Warrior's Edge). The spells are
`source/world/mystic_enchants_warriors_edge.py`, the server side `src/server/game/Entities/Player/EnchantWarriorsEdge.h`
and `src/server/scripts/Custom/custom_enchant_warriors_edge.cpp`.

Spells 227090-227109 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_WARRIORS_EDGE = 52
SPELL_WARRIORS_EDGE_AURA = 227090
ITEM_SCROLL_WARRIORS_EDGE = 79250

# The player spells the enchant names (first ranks).
HEROIC_STRIKE = 78      # Heroic Strike
MORTAL_STRIKE = 12294   # Mortal Strike
SLAM = 1464             # Slam

ICON_ENCHANT = 1477             # Ability_Warrior_PunishingBlow
TEXTURE = 'Interface\\Icons\\Ability_Warrior_PunishingBlow'

# The builder clause (W4 WP1, decision 4a / 4b): the hits award the point in C++, once per hit with both 51 and
# 52 slotted (src/server/game/Entities/Player/EnchantWarriorPoints.h). The same text for both enchants.
BUILDER_TEXT = ("Your Heroic Strike, Mortal Strike and Slam hits award 1 combo point, and your combo "
                "points follow you to a new target. With Fury of the Titans and Warrior's Edge both "
                "slotted, a hit still awards 1.")

# Warrior's Edge has only the builder clause; Heroic Strike first in its requirement
# (`EnchantWarriorsEdge.h` CLAUSE_BUILDER).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_WARRIORS_EDGE, name="Warrior's Edge", item=ITEM_SCROLL_WARRIORS_EDGE,
        aura=SPELL_WARRIORS_EDGE_AURA, icon=TEXTURE,
        clauses=(
            Clause(BUILDER_TEXT,
                   all_of(any_of(HEROIC_STRIKE, MORTAL_STRIKE, SLAM))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
