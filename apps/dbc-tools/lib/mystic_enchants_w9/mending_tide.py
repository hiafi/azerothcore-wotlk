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
SPELL_MENDING_TIDE_AURA = 228040    # the slotted enchant; its proc row sees the player's own Riptides
SPELL_MENDING_TIDES = 228041        # on the Riptide target: the waves
SPELL_MENDING_TIDES_HEAL = 228042   # one wave's heal on one ally
SPELL_MENDING_CHAINS = 228043       # more healing from the caster's Chain Heal
ITEM_SCROLL_MENDING_TIDE = 79305

# The player spells the enchant names (first ranks).
RIPTIDE = 61295  # Riptide, a talent
CHAIN_HEAL = 1064  # Chain Heal

# The numbers (mapping section 5; [start] where marked).
TIDES_DURATION_S = 6
TIDES_INTERVAL_S = 2
TIDES_ALLIES = 5                # besides the holder
TIDES_RANGE_YARDS = 8
HEAL_SP_POTENCY = 8.0           # [start]
CHAINS_PCT = 15
CHAINS_DURATION_S = 3

ICON, TEXTURE = 963, 'Interface\\Icons\\Spell_Nature_HealingWaveGreater'
ICON_TIDES = 1647               # Healing Stream Totem

CHAINS_TEXT = (
    f'Mending Tides gives every ally it heals Mending Chains for {CHAINS_DURATION_S} sec: your Chain Heal heals them '
    f'for {CHAINS_PCT}% more.'
)
KEEP_TEXT = 'Casting Riptide keeps your next Chain Heal from consuming Riptide.'


def tides_text(heal: str) -> str:
    return (f'Casting Riptide starts Mending Tides on its target for {TIDES_DURATION_S} sec, on one ally at a time. '
            f'Every {TIDES_INTERVAL_S} sec it heals that ally and up to {TIDES_ALLIES} injured allies within '
            f'{TIDES_RANGE_YARDS} yards{heal}.')


# 1-based, the order of the clauses.
CLAUSE_TIDES, CLAUSE_CHAINS, CLAUSE_KEEP_RIPTIDE = 1, 2, 3

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MENDING_TIDE, name='Mending Tide', item=ITEM_SCROLL_MENDING_TIDE,
        aura=SPELL_MENDING_TIDE_AURA, icon=TEXTURE,
        clauses=(
            Clause(tides_text(''), all_of(RIPTIDE)),
            Clause(CHAINS_TEXT, all_of(RIPTIDE, CHAIN_HEAL)),
            Clause(KEEP_TEXT, all_of(RIPTIDE, CHAIN_HEAL)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
