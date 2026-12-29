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

ICON, TEXTURE = 3786, 'Interface\\Icons\\spell_nature_riptide'

# Stub (W9 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_LOW_TIDE, name='Low Tide', item=ITEM_SCROLL_LOW_TIDE,
        aura=SPELL_LOW_TIDE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Low Tide placeholder.',
                   all_of(RIPTIDE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
