"""
Classless enchants W3, Legacy of the Arcanist: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Legacy of the Arcanist). The spells
are `source/world/mystic_enchants_legacy_of_the_arcanist.py`, the server side
`src/server/game/Entities/Player/EnchantLegacyOfTheArcanist.h` and
`src/server/scripts/Custom/custom_enchant_legacy_of_the_arcanist.cpp`.

Spells 226880-226899 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_LEGACY_OF_THE_ARCANIST = 46
SPELL_LEGACY_OF_THE_ARCANIST_AURA = 226880
ITEM_SCROLL_LEGACY_OF_THE_ARCANIST = 79233

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. It needs nothing (any build).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_LEGACY_OF_THE_ARCANIST, name='Legacy of the Arcanist', item=ITEM_SCROLL_LEGACY_OF_THE_ARCANIST,
        aura=SPELL_LEGACY_OF_THE_ARCANIST_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Legacy of the Arcanist placeholder.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
