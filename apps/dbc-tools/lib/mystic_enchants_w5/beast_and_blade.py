"""
Classless enchants W5, Beast and Blade: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Beast and Blade). The spells
are `source/world/mystic_enchants_beast_and_blade.py`, the server side
`src/server/game/Entities/Player/EnchantBeastAndBlade.h` and
`src/server/scripts/Custom/custom_enchant_beast_and_blade.cpp`.

Spells 227290-227309 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_BEAST_AND_BLADE = 62
SPELL_BEAST_AND_BLADE_AURA = 227290
ITEM_SCROLL_BEAST_AND_BLADE = 79260

# The player spells the enchant names (first ranks).
AMBUSH = 8676    # Ambush (spends Plan of Attack)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W5 WP1): the clause is a placeholder. The key ability goes first in `all_of`. The spec needs a pet and combo
# points; no requirement kind covers either, so the stub has none.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BEAST_AND_BLADE, name='Beast and Blade', item=ITEM_SCROLL_BEAST_AND_BLADE,
        aura=SPELL_BEAST_AND_BLADE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Beast and Blade placeholder.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
