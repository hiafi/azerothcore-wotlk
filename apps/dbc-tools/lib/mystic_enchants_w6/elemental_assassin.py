"""
Classless enchants W6, Elemental Assassin: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Elemental Assassin). The spells
are `source/world/mystic_enchants_elemental_assassin.py`, the server side
`src/server/game/Entities/Player/EnchantElementalAssassin.h` and
`src/server/scripts/Custom/custom_enchant_elemental_assassin.cpp`.

Spells 227370-227389 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_ELEMENTAL_ASSASSIN = 66
SPELL_ELEMENTAL_ASSASSIN_AURA = 227370
ITEM_SCROLL_ELEMENTAL_ASSASSIN = 79264

# The player spells the enchant names (first ranks).
BACKSTAB = 53       # Backstab
STORMSTRIKE = 17364 # Stormstrike
EARTH_SHOCK = 8042  # Earth Shock
FLAME_SHOCK = 8050  # Flame Shock
FROST_SHOCK = 8056  # Frost Shock

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ELEMENTAL_ASSASSIN, name='Elemental Assassin', item=ITEM_SCROLL_ELEMENTAL_ASSASSIN,
        aura=SPELL_ELEMENTAL_ASSASSIN_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Elemental Assassin placeholder.',
                   all_of(any_of(BACKSTAB, STORMSTRIKE), any_of(EARTH_SHOCK, FLAME_SHOCK, FROST_SHOCK))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
