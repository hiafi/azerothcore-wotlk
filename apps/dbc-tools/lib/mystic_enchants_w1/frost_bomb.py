"""
Classless enchants W1, Frost Bomb: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_frost_bomb.py`, the server side `src/server/game/Entities/Player/EnchantFrostBomb.h` and
`src/server/scripts/Custom/custom_enchant_frost_bomb.cpp`.

Spells 226540-226559 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_FROST_BOMB = 18
SPELL_FROST_BOMB_AURA = 226540
ITEM_SCROLL_FROST_BOMB = 79216

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. It needs nothing (the spec).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FROST_BOMB, name='Frost Bomb', item=ITEM_SCROLL_FROST_BOMB,
        aura=SPELL_FROST_BOMB_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Frost Bomb placeholder.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
