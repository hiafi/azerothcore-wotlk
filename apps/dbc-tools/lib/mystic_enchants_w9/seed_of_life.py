"""
Classless enchants W9, Seed of Life: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Seed of Life (Restoration Druid);
the binding version is WP5 of the W9 handoff, `classless-fusions.STAGE-W9-HANDOFF.md`). The spells are
`source/world/mystic_enchants_seed_of_life.py`, the server side `src/server/game/Entities/Player/EnchantSeedOfLife.h`
and `src/server/scripts/Custom/custom_enchant_seed_of_life.cpp`.

Spells 227960-227979 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_SEED_OF_LIFE = 88
SPELL_SEED_OF_LIFE_AURA = 227960
ITEM_SCROLL_SEED_OF_LIFE = 79301

# The player spells the enchant names (first ranks).
REJUVENATION = 774  # Rejuvenation
REGROWTH = 8936  # Regrowth
BLOOM = 200560  # Bloom, a talent

ICON, TEXTURE = 2860, 'Interface\\Icons\\Ability_Druid_GiftoftheEarthmother'

# Stub (W9 WP1): the clause texts are placeholders; the server header counts on their order (EnchantSeedOfLife.h). The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SEED_OF_LIFE, name='Seed of Life', item=ITEM_SCROLL_SEED_OF_LIFE,
        aura=SPELL_SEED_OF_LIFE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Seed of Life placeholder: planting.',
                   all_of(any_of(REJUVENATION, REGROWTH))),
            Clause('Seed of Life placeholder: Bloom.',
                   all_of(BLOOM)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
