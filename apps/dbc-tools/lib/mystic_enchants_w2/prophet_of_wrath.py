"""
Classless enchants W2, Prophet of Wrath: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Prophet of Wrath). The spells are
`source/world/mystic_enchants_prophet_of_wrath.py`, the server side
`src/server/game/Entities/Player/EnchantProphetOfWrath.h` and
`src/server/scripts/Custom/custom_enchant_prophet_of_wrath.cpp`.

Spells 226660-226679 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_PROPHET_OF_WRATH = 32
SPELL_PROPHET_OF_WRATH_AURA = 226660
ITEM_SCROLL_PROPHET_OF_WRATH = 79222

# The player spells the enchant names (first ranks).
DIVINE_ILLUMINATION = 31842     # Divine Illumination (Holy row 6)
SMITE = 585                     # Smite
HOLY_FIRE = 14914               # Holy Fire
ARCANE_BLAST = 30451            # Arcane Blast
ARCANE_MISSILES = 5143          # Arcane Missiles

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_PROPHET_OF_WRATH, name='Prophet of Wrath', item=ITEM_SCROLL_PROPHET_OF_WRATH,
        aura=SPELL_PROPHET_OF_WRATH_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Prophet of Wrath placeholder.',
                   all_of(DIVINE_ILLUMINATION, any_of(SMITE, HOLY_FIRE), any_of(ARCANE_BLAST, ARCANE_MISSILES))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
