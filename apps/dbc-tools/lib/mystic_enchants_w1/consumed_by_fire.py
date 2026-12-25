"""
Classless enchants W1, Consumed by Fire: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_consumed_by_fire.py`, the server side
`src/server/game/Entities/Player/EnchantConsumedByFire.h` and
`src/server/scripts/Custom/custom_enchant_consumed_by_fire.cpp`.

Spells 226500-226519 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_CONSUMED_BY_FIRE = 16
SPELL_CONSUMED_BY_FIRE_AURA = 226500
ITEM_SCROLL_CONSUMED_BY_FIRE = 79214

# The player spells the enchant names (first ranks).
SOUL_FIRE = 6353                # Soul Fire

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CONSUMED_BY_FIRE, name='Consumed by Fire', item=ITEM_SCROLL_CONSUMED_BY_FIRE,
        aura=SPELL_CONSUMED_BY_FIRE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Consumed by Fire placeholder.',
                   all_of(SOUL_FIRE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
