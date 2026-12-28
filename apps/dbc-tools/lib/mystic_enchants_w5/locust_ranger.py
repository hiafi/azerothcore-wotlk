"""
Classless enchants W5, Locust Ranger: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Locust Ranger). The spells are
`source/world/mystic_enchants_locust_ranger.py`, the server side `src/server/game/Entities/Player/EnchantLocustRanger.h`
and `src/server/scripts/Custom/custom_enchant_locust_ranger.cpp`.

Spells 227270-227289 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_LOCUST_RANGER = 61
SPELL_LOCUST_RANGER_AURA = 227270
ITEM_SCROLL_LOCUST_RANGER = 79259

# The player spells the enchant names (first ranks).
CHIMERA_SHOT = 53209    # Chimera Shot
SERPENT_STING = 1978    # Serpent Sting (on the target)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W5 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_LOCUST_RANGER, name='Locust Ranger', item=ITEM_SCROLL_LOCUST_RANGER,
        aura=SPELL_LOCUST_RANGER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Locust Ranger placeholder.',
                   all_of(CHIMERA_SHOT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
