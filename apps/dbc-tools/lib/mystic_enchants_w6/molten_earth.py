"""
Classless enchants W6, Molten Earth (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Molten Earth (epic)). The spells are
`source/world/mystic_enchants_molten_earth.py`, the server side `src/server/game/Entities/Player/EnchantMoltenEarth.h`
and `src/server/scripts/Custom/custom_enchant_molten_earth.cpp`.

Spells 227510-227529 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_MOLTEN_EARTH = 73
SPELL_MOLTEN_EARTH_AURA = 227510
ITEM_SCROLL_MOLTEN_EARTH = 79271

# The player spells the enchant names (first ranks).
LAVA_LASH = 60103 # Lava Lash

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MOLTEN_EARTH, name='Molten Earth', item=ITEM_SCROLL_MOLTEN_EARTH,
        aura=SPELL_MOLTEN_EARTH_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Molten Earth placeholder.',
                   all_of(LAVA_LASH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
