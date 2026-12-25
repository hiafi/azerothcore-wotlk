"""
Classless enchants W1, Warden of Demonreach: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Warden of Demonreach). The spells are
`source/world/mystic_enchants_warden.py`, the server side `src/server/game/Entities/Player/EnchantWarden.h` and
`src/server/scripts/Custom/custom_enchant_warden.cpp`.

Spells 226440-226459 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_WARDEN = 13
SPELL_WARDEN_AURA = 226440
ITEM_SCROLL_WARDEN = 79211

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. It needs nothing (the spec).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_WARDEN, name='Warden of Demonreach', item=ITEM_SCROLL_WARDEN,
        aura=SPELL_WARDEN_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Warden of Demonreach placeholder.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
