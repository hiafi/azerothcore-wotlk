"""
Classless enchants W4, Blood and Guts: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Blood and Guts). The spells are
`source/world/mystic_enchants_blood_and_guts.py`, the server side
`src/server/game/Entities/Player/EnchantBloodAndGuts.h` and
`src/server/scripts/Custom/custom_enchant_blood_and_guts.cpp`.

Spells 227050-227069 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_BLOOD_AND_GUTS = 50
SPELL_BLOOD_AND_GUTS_AURA = 227050
SPELL_BLOOD_AND_GUTS_DISEMBOWEL = 227051       # reserved (W4 WP1): Disembowel, a rogue bleed finisher; WP3
                                               # builds it. Joins Rogue::IsRogueBleed already.
ITEM_SCROLL_BLOOD_AND_GUTS = 79248

# The player spells the enchant names (first ranks).
EXECUTE = 5308            # Execute
SINISTER_STRIKE = 1752    # Sinister Strike
BACKSTAB = 53             # Backstab
MUTILATE = 1329           # Mutilate

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W4 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BLOOD_AND_GUTS, name='Blood and Guts', item=ITEM_SCROLL_BLOOD_AND_GUTS,
        aura=SPELL_BLOOD_AND_GUTS_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Blood and Guts placeholder.',
                   all_of(EXECUTE, any_of(SINISTER_STRIKE, BACKSTAB, MUTILATE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
