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
SPELL_FLOWING = 227981            # the count of Healing Touch casts
SPELL_OVERFLOW_BUFF = 227982      # the next Chain Heal is stronger: one charge
ITEM_SCROLL_OVERFLOW = 79302

# The player spells the enchant names (first ranks).
HEALING_TOUCH = 5185  # Healing Touch
CHAIN_HEAL = 1064  # Chain Heal

# [start] numbers of the mapping.
CASTS_PER_OVERFLOW = 3          # EnchantOverflow.h
CHAIN_HEAL_PCT = 50
FLOWING_S = 15
OVERFLOW_S = 15

ICON, TEXTURE = 2862, 'Interface\\Icons\\Ability_Druid_Replenish'
ICON_FLOWING = 962              # Healing Touch's
ICON_OVERFLOW_BUFF = 963        # Chain Heal's


def overflow_text(bonus: str) -> str:
    """The effect text; `bonus` is the Chain Heal percent as the reader sees it (a spell variable in the tooltip, a
    number in the tab)."""
    return (f'Healing Touch gives you Flowing for {FLOWING_S} sec. Your third Healing Touch turns it into Overflow: '
            f'your next Chain Heal within {OVERFLOW_S} sec heals {bonus}% more. If you know the talent Nature\'s '
            'Grace, that Chain Heal also gives you its haste. If you know the talent Living Seed, it plants one on '
            'every ally it heals.')


# One clause: Flowing without Chain Heal would do nothing. The order is EnchantOverflow.h's Clauses.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_OVERFLOW, name='Overflow', item=ITEM_SCROLL_OVERFLOW,
        aura=SPELL_OVERFLOW_AURA, icon=TEXTURE,
        clauses=(
            Clause(overflow_text(str(CHAIN_HEAL_PCT)), all_of(HEALING_TOUCH, CHAIN_HEAL)),
        ),
    ),
)

# Nothing is taught and nothing counts as another spell.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
