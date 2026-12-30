"""
Classless enchants W10, Steward of Eternity: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Steward of Eternity (Discipline x
Arcane Missiles)). The spells are `source/world/mystic_enchants_steward_of_eternity.py`, the server side
`src/server/game/Entities/Player/EnchantStewardOfEternity.h` and
`src/server/scripts/Custom/custom_enchant_steward_of_eternity.cpp`.

Spells 228240-228259 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_STEWARD_OF_ETERNITY = 96
SPELL_STEWARD_OF_ETERNITY_AURA = 228240
ITEM_SCROLL_STEWARD_OF_ETERNITY = 79309

# The player spells the enchant names (first ranks).
BORROWED_TIME = (52795, 52797, 52798)  # Borrowed Time, its three ranks

ICON, TEXTURE = 2899, 'Interface\\Icons\\Spell_Holy_BorrowedTime'

# 1-based, the order of the clauses (EnchantStewardOfEternity.h Clauses).
CLAUSE_ETERNITY = 1

# Stub (W10 WP1): the texts are placeholders. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_STEWARD_OF_ETERNITY, name='Steward of Eternity', item=ITEM_SCROLL_STEWARD_OF_ETERNITY,
        aura=SPELL_STEWARD_OF_ETERNITY_AURA, icon=TEXTURE,
        clauses=(
            Clause('Steward of Eternity placeholder.', all_of(any_of(*BORROWED_TIME))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
