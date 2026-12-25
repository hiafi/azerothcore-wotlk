"""
Classless enchants W1, Harbinger of Flame: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_harbinger_of_flame.py`, the server side
`src/server/game/Entities/Player/EnchantHarbingerOfFlame.h` and
`src/server/scripts/Custom/custom_enchant_harbinger_of_flame.cpp`.

Spells 226580-226599 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_HARBINGER_OF_FLAME = 20
SPELL_HARBINGER_OF_FLAME_AURA = 226580
ITEM_SCROLL_HARBINGER_OF_FLAME = 79218

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. It needs nothing (the spec).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HARBINGER_OF_FLAME, name='Harbinger of Flame', item=ITEM_SCROLL_HARBINGER_OF_FLAME,
        aura=SPELL_HARBINGER_OF_FLAME_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Harbinger of Flame placeholder.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
