"""
Classless enchants P1, Ice Lash: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_ice_lash.py`, the server side `src/server/game/Entities/Player/EnchantIceLash.h` and
`src/server/scripts/Custom/custom_enchant_ice_lash.cpp`.

Spells 226360-226379 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import OFFHAND_WEAPON, AddedSpell, Clause, Enchant, all_of

ENCHANT_ICE_LASH = 9
SPELL_ICE_LASH_AURA = 226360
ITEM_SCROLL_ICE_LASH = 79207

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ICE_LASH, name='Ice Lash', item=ITEM_SCROLL_ICE_LASH,
        aura=SPELL_ICE_LASH_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Ice Lash placeholder.', all_of(OFFHAND_WEAPON)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
