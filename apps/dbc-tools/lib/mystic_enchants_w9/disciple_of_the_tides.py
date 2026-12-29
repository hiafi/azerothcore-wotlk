"""
Classless enchants W9, Disciple of the Tides: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Disciple of the Tides
(Restoration Shaman)). The spells are `source/world/mystic_enchants_disciple_of_the_tides.py`, the server side
`src/server/game/Entities/Player/EnchantDiscipleOfTheTides.h` and
`src/server/scripts/Custom/custom_enchant_disciple_of_the_tides.cpp`.

Spells 227940-227959 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_DISCIPLE_OF_THE_TIDES = 87
SPELL_DISCIPLE_OF_THE_TIDES_AURA = 227940
ITEM_SCROLL_DISCIPLE_OF_THE_TIDES = 79300

# The player spells the enchant names (first ranks).
LESSER_HEALING_WAVE = 8004  # Lesser Healing Wave

ICON, TEXTURE = 3057, 'Interface\\Icons\\Spell_Shaman_TidalWaves'

# Stub (W9 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DISCIPLE_OF_THE_TIDES, name='Disciple of the Tides', item=ITEM_SCROLL_DISCIPLE_OF_THE_TIDES,
        aura=SPELL_DISCIPLE_OF_THE_TIDES_AURA, icon=TEXTURE,
        clauses=(
            Clause('Disciple of the Tides placeholder.',
                   all_of(LESSER_HEALING_WAVE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
