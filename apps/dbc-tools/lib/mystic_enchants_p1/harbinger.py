"""
Classless enchants P1, Harbinger of Pestilence: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_harbinger.py`, the server side `src/server/game/Entities/Player/EnchantHarbinger.h` and
`src/server/scripts/Custom/custom_enchant_harbinger.cpp`.

Spells 226340-226359 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_HARBINGER = 8
SPELL_HARBINGER_AURA = 226340
ITEM_SCROLL_HARBINGER = 79206

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HARBINGER, name='Harbinger of Pestilence', item=ITEM_SCROLL_HARBINGER,
        aura=SPELL_HARBINGER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Harbinger of Pestilence placeholder.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
