"""
Classless enchants W9, Blooming Growth: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Blooming Growth (druid epic)).
The spells are `source/world/mystic_enchants_blooming_growth.py`, the server side
`src/server/game/Entities/Player/EnchantBloomingGrowth.h` and
`src/server/scripts/Custom/custom_enchant_blooming_growth.cpp`.

Spells 228020-228039 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_BLOOMING_GROWTH = 91
SPELL_BLOOMING_GROWTH_AURA = 228020
ITEM_SCROLL_BLOOMING_GROWTH = 79304

# The player spells the enchant names (first ranks).
SWIFTMEND = 18562  # Swiftmend, a talent
REGROWTH = 8936  # Regrowth

ICON, TEXTURE = 2864, 'Interface\\Icons\\Ability_Druid_Flourish'

# Stub (W9 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BLOOMING_GROWTH, name='Blooming Growth', item=ITEM_SCROLL_BLOOMING_GROWTH,
        aura=SPELL_BLOOMING_GROWTH_AURA, icon=TEXTURE,
        clauses=(
            Clause('Blooming Growth placeholder.',
                   all_of(SWIFTMEND, REGROWTH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
