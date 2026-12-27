"""
Classless enchants W4, Glacial Fury (working name) (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Fury x Frost Mage (epic)). The spells
are `source/world/mystic_enchants_fury_frost.py`, the server side `src/server/game/Entities/Player/EnchantFuryFrost.h`
and `src/server/scripts/Custom/custom_enchant_fury_frost.cpp`.

Spells 227190-227209 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_FURY_FROST = 57
SPELL_FURY_FROST_AURA = 227190
ITEM_SCROLL_FURY_FROST = 79255

# The player spells the enchant names (first ranks).
BLOODTHIRST = 23881   # Bloodthirst
WHIRLWIND = 1680      # Whirlwind
ICE_LANCE = 30455     # Ice Lance

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W4 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FURY_FROST, name='Glacial Fury', item=ITEM_SCROLL_FURY_FROST,
        aura=SPELL_FURY_FROST_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Glacial Fury placeholder.',
                   all_of(any_of(BLOODTHIRST, WHIRLWIND), ICE_LANCE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
