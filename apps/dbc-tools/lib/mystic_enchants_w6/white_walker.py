"""
Classless enchants W6, White Walker: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, White Walker). The spells are
`source/world/mystic_enchants_white_walker.py`, the server side `src/server/game/Entities/Player/EnchantWhiteWalker.h`
and `src/server/scripts/Custom/custom_enchant_white_walker.cpp`.

Spells 227410-227429 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_WHITE_WALKER = 68
SPELL_WHITE_WALKER_AURA = 227410
ITEM_SCROLL_WHITE_WALKER = 79266

# The player spells the enchant names (first ranks).
SLICE_AND_DICE = 5171   # Slice and Dice
ICE_LANCE = 30455       # Ice Lance
SINISTER_STRIKE = 1752  # Sinister Strike
EVISCERATE = 2098       # Eviscerate
ENVENOM = 32645         # Envenom

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`. The spec also needs a two-handed
# weapon; no requirement kind covers it, so the stub has none.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_WHITE_WALKER, name='White Walker', item=ITEM_SCROLL_WHITE_WALKER,
        aura=SPELL_WHITE_WALKER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('White Walker placeholder.',
                   all_of(SLICE_AND_DICE, ICE_LANCE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
