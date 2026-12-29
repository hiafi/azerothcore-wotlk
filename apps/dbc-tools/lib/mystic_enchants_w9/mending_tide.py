"""
Classless enchants W9, Mending Tide: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Mending Tide (shaman epic)). The
spells are `source/world/mystic_enchants_mending_tide.py`, the server side
`src/server/game/Entities/Player/EnchantMendingTide.h` and `src/server/scripts/Custom/custom_enchant_mending_tide.cpp`.

Spells 228040-228059 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_MENDING_TIDE = 92
SPELL_MENDING_TIDE_AURA = 228040
ITEM_SCROLL_MENDING_TIDE = 79305

# The player spells the enchant names (first ranks).
RIPTIDE = 61295  # Riptide, a talent
CHAIN_HEAL = 1064  # Chain Heal

ICON, TEXTURE = 963, 'Interface\\Icons\\Spell_Nature_HealingWaveGreater'

# Stub (W9 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MENDING_TIDE, name='Mending Tide', item=ITEM_SCROLL_MENDING_TIDE,
        aura=SPELL_MENDING_TIDE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Mending Tide placeholder.',
                   all_of(RIPTIDE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
