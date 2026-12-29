"""
Classless enchants W8, Dominant Word: Shield: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Dominant Word: Shield (priest
epic)). The spells are `source/world/mystic_enchants_dominant_word_shield.py`, the server side
`src/server/game/Entities/Player/EnchantDominantWordShield.h` and
`src/server/scripts/Custom/custom_enchant_dominant_word_shield.cpp`.

Spells 227900-227919 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_DOMINANT_WORD_SHIELD = 85
SPELL_DOMINANT_WORD_SHIELD_AURA = 227900
ITEM_SCROLL_DOMINANT_WORD_SHIELD = 79298

# The player spells the enchant names (first ranks).
POWER_WORD_SHIELD = 17  # Power Word: Shield

ICON, TEXTURE = 566, 'Interface\\Icons\\Spell_Holy_PowerWordShield'

# Stub (W8 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DOMINANT_WORD_SHIELD, name='Dominant Word: Shield', item=ITEM_SCROLL_DOMINANT_WORD_SHIELD,
        aura=SPELL_DOMINANT_WORD_SHIELD_AURA, icon=TEXTURE,
        clauses=(
            Clause('Dominant Word: Shield placeholder.',
                   all_of(POWER_WORD_SHIELD)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
