"""
Classless enchants W1, Burning Darkness: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_burning_darkness.py`, the server side
`src/server/game/Entities/Player/EnchantBurningDarkness.h` and
`src/server/scripts/Custom/custom_enchant_burning_darkness.cpp`.

Spells 226560-226579 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_BURNING_DARKNESS = 19
SPELL_BURNING_DARKNESS_AURA = 226560
ITEM_SCROLL_BURNING_DARKNESS = 79217

# The player spells the enchant names (first ranks).
SHADOWFLAME = 47897             # Shadowflame, the cast (its DoT is 47960)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BURNING_DARKNESS, name='Burning Darkness', item=ITEM_SCROLL_BURNING_DARKNESS,
        aura=SPELL_BURNING_DARKNESS_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Burning Darkness placeholder.',
                   all_of(SHADOWFLAME)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
