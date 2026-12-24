"""
Classless enchants P1, Frozen Chaos: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_frozen_chaos.py`, the server side `src/server/game/Entities/Player/EnchantFrozenChaos.h`
and `src/server/scripts/Custom/custom_enchant_frozen_chaos.cpp`.

Spells 226300-226319 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_FROZEN_CHAOS = 6
SPELL_FROZEN_CHAOS_AURA = 226300
ITEM_SCROLL_FROZEN_CHAOS = 79204

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FROZEN_CHAOS, name='Frozen Chaos', item=ITEM_SCROLL_FROZEN_CHAOS,
        aura=SPELL_FROZEN_CHAOS_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Frozen Chaos placeholder.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
