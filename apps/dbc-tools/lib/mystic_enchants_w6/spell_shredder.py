"""
Classless enchants W6, Spell Shredder: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Spell Shredder). The spells are
`source/world/mystic_enchants_spell_shredder.py`, the server side
`src/server/game/Entities/Player/EnchantSpellShredder.h` and
`src/server/scripts/Custom/custom_enchant_spell_shredder.cpp`.

Spells 227430-227449 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_SPELL_SHREDDER = 69
SPELL_SPELL_SHREDDER_AURA = 227430
ITEM_SCROLL_SPELL_SHREDDER = 79267

# The player spells the enchant names (first ranks).
MORTAL_STRIKE = 12294  # Mortal Strike (Arms row 2)
FIREBALL = 133         # Fireball
FROSTBOLT = 116        # Frostbolt
LIGHTNING_BOLT = 403   # Lightning Bolt

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SPELL_SHREDDER, name='Spell Shredder', item=ITEM_SCROLL_SPELL_SHREDDER,
        aura=SPELL_SPELL_SHREDDER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Spell Shredder placeholder.',
                   all_of(MORTAL_STRIKE, any_of(FIREBALL, FROSTBOLT, LIGHTNING_BOLT))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
