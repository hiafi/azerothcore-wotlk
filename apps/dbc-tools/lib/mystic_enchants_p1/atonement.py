"""
Classless enchants P1, Atonement: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_atonement.py`, the server side `src/server/game/Entities/Player/EnchantAtonement.h` and
`src/server/scripts/Custom/custom_enchant_atonement.cpp`.

Spells 226380-226399 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_ATONEMENT = 10
SPELL_ATONEMENT_AURA = 226380
ITEM_SCROLL_ATONEMENT = 79208

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ATONEMENT, name='Atonement', item=ITEM_SCROLL_ATONEMENT,
        aura=SPELL_ATONEMENT_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Atonement placeholder.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
