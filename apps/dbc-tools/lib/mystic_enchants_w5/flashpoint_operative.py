"""
Classless enchants W5, Flashpoint Operative: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Flashpoint Operative). The
spells are `source/world/mystic_enchants_flashpoint_operative.py`, the server side
`src/server/game/Entities/Player/EnchantFlashpointOperative.h` and
`src/server/scripts/Custom/custom_enchant_flashpoint_operative.cpp`.

Spells 227230-227249 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_FLASHPOINT_OPERATIVE = 59
SPELL_FLASHPOINT_OPERATIVE_AURA = 227230
ITEM_SCROLL_FLASHPOINT_OPERATIVE = 79257

# The player spells the enchant names (first ranks).
EXPLOSIVE_SHOT = 53301    # Explosive Shot
AIMED_SHOT = 19434        # Aimed Shot
PYROBLAST = 11366         # Pyroblast (the Powder Burn spend)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W5 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FLASHPOINT_OPERATIVE, name='Flashpoint Operative', item=ITEM_SCROLL_FLASHPOINT_OPERATIVE,
        aura=SPELL_FLASHPOINT_OPERATIVE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Flashpoint Operative placeholder.',
                   all_of(any_of(EXPLOSIVE_SHOT, AIMED_SHOT))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
