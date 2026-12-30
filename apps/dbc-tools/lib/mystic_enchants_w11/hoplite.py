"""
Classless enchants W11, Hoplite: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Hoplite (warrior with spear and
shield)). The spells are `source/world/mystic_enchants_hoplite.py`, the server side
`src/server/game/Entities/Player/EnchantHoplite.h` and `src/server/scripts/Custom/custom_enchant_hoplite.cpp`.

Spells 228300-228319 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import POLEARM, SHIELD, AddedSpell, Clause, Enchant, all_of

ENCHANT_HOPLITE = 99
SPELL_HOPLITE_AURA = 228300
SPELL_THRUST = 228301  # taught; knowing it allows a shield beside a polearm (EnchantHoplite.h KeepsShield)
SPELL_SHIELD_STRIKE = 228302  # taught
SPELL_PHALANX_STANCE = 228303  # the stance's aura
ITEM_SCROLL_HOPLITE = 79312

# The player spells the enchant names (first ranks).
BATTLE_STANCE = 2457  # Battle Stance

ICON, TEXTURE = 1629, 'Interface\\Icons\\INV_Spear_07'

# 1-based, the order of the clauses (EnchantHoplite.h Clauses).
CLAUSE_PHALANX = 1

# Stub (W11 WP1): the texts are placeholders. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HOPLITE, name='Hoplite', item=ITEM_SCROLL_HOPLITE,
        aura=SPELL_HOPLITE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Hoplite placeholder.', all_of(BATTLE_STANCE, POLEARM, SHIELD)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
