"""
Classless enchants W6, One With The Light: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, One With The Light). The spells
are `source/world/mystic_enchants_one_with_the_light.py`, the server side
`src/server/game/Entities/Player/EnchantOneWithTheLight.h` and
`src/server/scripts/Custom/custom_enchant_one_with_the_light.cpp`.

Spells 227450-227469 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_ONE_WITH_THE_LIGHT = 70
SPELL_ONE_WITH_THE_LIGHT_AURA = 227450
ITEM_SCROLL_ONE_WITH_THE_LIGHT = 79268

# The player spells the enchant names (first ranks).
CRUSADER_STRIKE = 35395 # Crusader Strike
DIVINE_STORM = 53385    # Divine Storm
HOLY_FIRE = 14914       # Holy Fire

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ONE_WITH_THE_LIGHT, name='One With The Light', item=ITEM_SCROLL_ONE_WITH_THE_LIGHT,
        aura=SPELL_ONE_WITH_THE_LIGHT_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('One With The Light placeholder.',
                   all_of(any_of(CRUSADER_STRIKE, DIVINE_STORM), HOLY_FIRE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
