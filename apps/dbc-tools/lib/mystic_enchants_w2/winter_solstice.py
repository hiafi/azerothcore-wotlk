"""
Classless enchants W2, Winter Solstice: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Winter Solstice). The spells are
`source/world/mystic_enchants_winter_solstice.py`, the server side
`src/server/game/Entities/Player/EnchantWinterSolstice.h` and
`src/server/scripts/Custom/custom_enchant_winter_solstice.cpp`.

Spells 226640-226659 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_WINTER_SOLSTICE = 31
SPELL_WINTER_SOLSTICE_AURA = 226640
ITEM_SCROLL_WINTER_SOLSTICE = 79221

# The player spells the enchant names (first ranks).
STARSURGE = 200333              # Starsurge
FROSTBOLT = 116                 # Frostbolt
ICE_LANCE = 30455               # Ice Lance
FINGERS_OF_FROST = 44543        # Fingers of Frost, the talent (Frost row 2)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_WINTER_SOLSTICE, name='Winter Solstice', item=ITEM_SCROLL_WINTER_SOLSTICE,
        aura=SPELL_WINTER_SOLSTICE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Winter Solstice placeholder.',
                   all_of(STARSURGE, any_of(FROSTBOLT, ICE_LANCE), FINGERS_OF_FROST)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
