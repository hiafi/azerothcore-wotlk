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
SPELL_BLOOMING_GROWTH_CRIT = 228021   # the next Regrowth's direct heal is a critical strike
ITEM_SCROLL_BLOOMING_GROWTH = 79304

# The player spells the enchant names (first ranks).
SWIFTMEND = 18562  # Swiftmend, a talent
REGROWTH = 8936  # Regrowth

# The numbers (TANK-HEALER-MAPPING section 5; the handoff's WP7).
REGROWTH_CRIT_PCT = 100
CRIT_DURATION_S = 15                # default: the mapping names no duration
SPREAD_ALLIES = 3
SPREAD_RANGE_YARDS = 10

ICON, TEXTURE = 2864, 'Interface\\Icons\\Ability_Druid_Flourish'

SWIFTMEND_TEXT = (f'Swiftmend makes the direct heal of your next Regrowth within {CRIT_DURATION_S} sec a critical '
                  'strike. '
                  "If you know Nature's Grace, Swiftmend also grants its haste.")
SPREAD_TEXT = (f'When the direct heal of Regrowth critically strikes, up to {SPREAD_ALLIES} other injured allies '
               f'within {SPREAD_RANGE_YARDS} yards of the target gain its healing over time. Allies without your '
               'Regrowth come first, then those with the lowest health.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BLOOMING_GROWTH, name='Blooming Growth', item=ITEM_SCROLL_BLOOMING_GROWTH,
        aura=SPELL_BLOOMING_GROWTH_AURA, icon=TEXTURE,
        clauses=(
            Clause(SWIFTMEND_TEXT, all_of(SWIFTMEND, REGROWTH)),
            Clause(SPREAD_TEXT, all_of(REGROWTH)),
        ),
    ),
)

# The spells the enchant adds: none.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
