"""
Classless enchants W6, Templar of Flame: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Templar of Flame). The spells
are `source/world/mystic_enchants_templar_of_flame.py`, the server side
`src/server/game/Entities/Player/EnchantTemplarOfFlame.h` and
`src/server/scripts/Custom/custom_enchant_templar_of_flame.cpp`.

Spells 227350-227369 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_TEMPLAR_OF_FLAME = 65
SPELL_TEMPLAR_OF_FLAME_AURA = 227350
ITEM_SCROLL_TEMPLAR_OF_FLAME = 79263

# The player spells the enchant names (first ranks).
SEAL_OF_RIGHTEOUSNESS = 21084 # Seal of Righteousness
JUDGEMENT = 201060            # Judgement (the fork's Judgement, census W4-C 1.2)
FLAMESTRIKE = 2120            # Flamestrike (Mage; the burn spread)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_TEMPLAR_OF_FLAME, name='Templar of Flame', item=ITEM_SCROLL_TEMPLAR_OF_FLAME,
        aura=SPELL_TEMPLAR_OF_FLAME_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Templar of Flame placeholder.',
                   all_of(SEAL_OF_RIGHTEOUSNESS)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
