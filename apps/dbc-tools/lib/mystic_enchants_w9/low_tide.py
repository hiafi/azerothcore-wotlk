"""
Classless enchants W9, Low Tide: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Low Tide (shaman epic)). The
spells are `source/world/mystic_enchants_low_tide.py`, the server side
`src/server/game/Entities/Player/EnchantLowTide.h` and `src/server/scripts/Custom/custom_enchant_low_tide.cpp`.

Spells 228000-228019 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_LOW_TIDE = 90
SPELL_LOW_TIDE_AURA = 228000
ITEM_SCROLL_LOW_TIDE = 79303

# The player spells the enchant names (first ranks).
RIPTIDE = 61295  # Riptide, a talent
HEALING_WAVE = 331  # Healing Wave

# The numbers (mapping section 5; [start] where marked).
CRIT_PCT = 20                   # flat percent, as aura 308
SPREAD_RANGE_YARDS = 20         # around the ally Healing Wave healed
EXTENSION_S = 1                 # [start]
EXTENSION_LIMIT_S = 6           # [start] per Riptide

ICON, TEXTURE = 3786, 'Interface\\Icons\\spell_nature_riptide'

CRIT_TEXT = f'Your Nature heals have {CRIT_PCT}% more chance to be critical on allies with your Riptide.'
SPREAD_TEXT = (
    f'Your Healing Wave criticals spread Riptide to the most injured ally within {SPREAD_RANGE_YARDS} yards that does '
    'not have it.'
)
EXTENSION_TEXT = (
    f'When Riptide\'s healing over time is critical, that Riptide lasts {EXTENSION_S} sec longer, up to '
    f'{EXTENSION_LIMIT_S} sec more.'
)

# 1-based, the order of the clauses.
CLAUSE_CRIT, CLAUSE_SPREAD, CLAUSE_EXTENSION = 1, 2, 3

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_LOW_TIDE, name='Low Tide', item=ITEM_SCROLL_LOW_TIDE,
        aura=SPELL_LOW_TIDE_AURA, icon=TEXTURE,
        clauses=(
            Clause(CRIT_TEXT, all_of(RIPTIDE)),
            Clause(SPREAD_TEXT, all_of(RIPTIDE, HEALING_WAVE)),
            Clause(EXTENSION_TEXT, all_of(RIPTIDE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
