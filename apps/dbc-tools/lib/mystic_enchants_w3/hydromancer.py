"""
Classless enchants W3, Hydromancer: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Hydromancer). The spells are
`source/world/mystic_enchants_hydromancer.py`, the server side `src/server/game/Entities/Player/EnchantHydromancer.h`
and `src/server/scripts/Custom/custom_enchant_hydromancer.cpp`.

Spells 226760-226779 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_HYDROMANCER = 40
SPELL_HYDROMANCER_AURA = 226760
ITEM_SCROLL_HYDROMANCER = 79227

# The player spells the enchant names (first ranks).
FROSTBOLT = 116                 # Frostbolt
LIGHTNING_BOLT = 403            # Lightning Bolt
CHAIN_LIGHTNING = 421           # Chain Lightning

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HYDROMANCER, name='Hydromancer', item=ITEM_SCROLL_HYDROMANCER,
        aura=SPELL_HYDROMANCER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Hydromancer placeholder.',
                   all_of(FROSTBOLT, any_of(LIGHTNING_BOLT, CHAIN_LIGHTNING))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
