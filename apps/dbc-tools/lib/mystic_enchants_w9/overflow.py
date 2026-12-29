"""
Classless enchants W9, Overflow: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Overflow (Restoration Druid x
Restoration Shaman)). The spells are `source/world/mystic_enchants_overflow.py`, the server side
`src/server/game/Entities/Player/EnchantOverflow.h` and `src/server/scripts/Custom/custom_enchant_overflow.cpp`.

Spells 227980-227999 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_OVERFLOW = 89
SPELL_OVERFLOW_AURA = 227980
ITEM_SCROLL_OVERFLOW = 79302

# The player spells the enchant names (first ranks).
HEALING_TOUCH = 5185  # Healing Touch
CHAIN_HEAL = 1064  # Chain Heal

ICON, TEXTURE = 2862, 'Interface\\Icons\\Ability_Druid_Replenish'

# Stub (W9 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_OVERFLOW, name='Overflow', item=ITEM_SCROLL_OVERFLOW,
        aura=SPELL_OVERFLOW_AURA, icon=TEXTURE,
        clauses=(
            Clause('Overflow placeholder.',
                   all_of(HEALING_TOUCH, CHAIN_HEAL)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
