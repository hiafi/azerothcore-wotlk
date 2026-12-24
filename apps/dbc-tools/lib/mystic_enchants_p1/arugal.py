"""
Classless enchants P1, Disciple of Arugal: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_arugal.py`, the server side `src/server/game/Entities/Player/EnchantArugal.h` and
`src/server/scripts/Custom/custom_enchant_arugal.cpp`.

Spells 226320-226339 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_ARUGAL = 7
SPELL_ARUGAL_AURA = 226320
ITEM_SCROLL_ARUGAL = 79205

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ARUGAL, name='Disciple of Arugal', item=ITEM_SCROLL_ARUGAL,
        aura=SPELL_ARUGAL_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Disciple of Arugal placeholder.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
