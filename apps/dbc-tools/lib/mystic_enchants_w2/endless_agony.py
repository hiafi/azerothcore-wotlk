"""
Classless enchants W2, Endless Agony: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Endless Agony). The spells are
`source/world/mystic_enchants_endless_agony.py`, the server side `src/server/game/Entities/Player/EnchantEndlessAgony.h`
and `src/server/scripts/Custom/custom_enchant_endless_agony.cpp`.

Spells 226720-226739 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_ENDLESS_AGONY = 35
SPELL_ENDLESS_AGONY_AURA = 226720
ITEM_SCROLL_ENDLESS_AGONY = 79225

# The player spells the enchant names (first ranks).
BANE_OF_AGONY = 980             # Bane of Agony
BANE_OF_DOOM = 200825           # Bane of Doom
MIND_FLAY = 15407               # Mind Flay (its ticks build the stacks, decision 6 A)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ENDLESS_AGONY, name='Endless Agony', item=ITEM_SCROLL_ENDLESS_AGONY,
        aura=SPELL_ENDLESS_AGONY_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Endless Agony placeholder.',
                   all_of(any_of(BANE_OF_AGONY, BANE_OF_DOOM), MIND_FLAY)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
