"""
Classless enchants W10, Champion of Justice: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Champion of Justice (Retribution
healer)). The spells are `source/world/mystic_enchants_champion_of_justice.py`, the server side
`src/server/game/Entities/Player/EnchantChampionOfJustice.h` and
`src/server/scripts/Custom/custom_enchant_champion_of_justice.cpp`.

Spells 228220-228239 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import SPIRIT_FOCUS, AddedSpell, Clause, Enchant, all_of

ENCHANT_CHAMPION_OF_JUSTICE = 95
SPELL_CHAMPION_OF_JUSTICE_AURA = 228220
ITEM_SCROLL_CHAMPION_OF_JUSTICE = 79308

# The player spells the enchant names (first ranks).
DIVINE_STORM = 53385  # Divine Storm
CRUSADER_STRIKE = 35395  # Crusader Strike

ICON, TEXTURE = 3027, 'Interface\\Icons\\Ability_Paladin_DivineStorm'

# 1-based, the order of the clauses (EnchantChampionOfJustice.h Clauses).
CLAUSE_CONVERSION, CLAUSE_DIVINE_JUSTICE, CLAUSE_CRUSADERS_JUSTICE = 1, 2, 3

# Stub (W10 WP1): the texts are placeholders. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CHAMPION_OF_JUSTICE, name='Champion of Justice', item=ITEM_SCROLL_CHAMPION_OF_JUSTICE,
        aura=SPELL_CHAMPION_OF_JUSTICE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Champion of Justice placeholder.', all_of(SPIRIT_FOCUS)),
            Clause('Champion of Justice placeholder.', all_of(DIVINE_STORM)),
            Clause('Champion of Justice placeholder.', all_of(CRUSADER_STRIKE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
