"""
Classless enchants W6, Stormborn (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Stormborn (epic)). The spells are
`source/world/mystic_enchants_stormborn.py`, the server side `src/server/game/Entities/Player/EnchantStormborn.h` and
`src/server/scripts/Custom/custom_enchant_stormborn.cpp`.

Spells 227490-227509 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_STORMBORN = 72
SPELL_STORMBORN_AURA = 227490
ITEM_SCROLL_STORMBORN = 79270

# The player spells the enchant names (first ranks).
STORMSTRIKE = 17364      # Stormstrike
SHAMANISTIC_RAGE = 30823 # Shamanistic Rage (decision 8 A)
MAELSTROM_WEAPON = 51528 # Maelstrom Weapon, the talent (rank 1)
LIGHTNING_BOLT = 403     # Lightning Bolt
CHAIN_LIGHTNING = 421    # Chain Lightning

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_STORMBORN, name='Stormborn', item=ITEM_SCROLL_STORMBORN,
        aura=SPELL_STORMBORN_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Stormborn placeholder.',
                   all_of(STORMSTRIKE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
