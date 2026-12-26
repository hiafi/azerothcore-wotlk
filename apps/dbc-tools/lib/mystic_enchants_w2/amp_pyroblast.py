"""
Classless enchants W2, Spreading Flame (the Pyroblast amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Pyroblast)). The spells are
`source/world/mystic_enchants_amp_pyroblast.py`, the server side `src/server/game/Entities/Player/EnchantAmpPyroblast.h`
and `src/server/scripts/Custom/custom_enchant_amp_pyroblast.cpp`.

Spells 226990-226999 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_PYROBLAST = 37
SPELL_AMP_PYROBLAST_AURA = 226990
ITEM_SCROLL_AMP_PYROBLAST = 79243

# The player spells the enchant names (first ranks).
PYROBLAST = 11366               # Pyroblast

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_PYROBLAST, name='Spreading Flame', item=ITEM_SCROLL_AMP_PYROBLAST,
        aura=SPELL_AMP_PYROBLAST_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Spreading Flame placeholder.',
                   all_of(PYROBLAST)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
