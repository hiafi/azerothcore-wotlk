"""
Classless enchants W5, Dark Ranger: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Dark Ranger). The spells are
`source/world/mystic_enchants_dark_ranger.py`, the server side `src/server/game/Entities/Player/EnchantDarkRanger.h` and
`src/server/scripts/Custom/custom_enchant_dark_ranger.cpp`.

Spells 227250-227269 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_DARK_RANGER = 60
SPELL_DARK_RANGER_AURA = 227250
ITEM_SCROLL_DARK_RANGER = 79258

# The player spells the enchant names (first ranks).
CORRUPTION = 172    # Corruption
DRAIN_LIFE = 689    # Drain Life

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W5 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DARK_RANGER, name='Dark Ranger', item=ITEM_SCROLL_DARK_RANGER,
        aura=SPELL_DARK_RANGER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Dark Ranger placeholder.',
                   all_of(any_of(CORRUPTION, DRAIN_LIFE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
