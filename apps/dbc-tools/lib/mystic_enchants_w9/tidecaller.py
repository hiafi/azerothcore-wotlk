"""
Classless enchants W9, Tidecaller: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Tidecaller (shaman and druid
epic)). The spells are `source/world/mystic_enchants_tidecaller.py`, the server side
`src/server/game/Entities/Player/EnchantTidecaller.h` and `src/server/scripts/Custom/custom_enchant_tidecaller.cpp`.

Spells 228060-228079 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_TIDECALLER = 93
SPELL_TIDECALLER_AURA = 228060
ITEM_SCROLL_TIDECALLER = 79306

# The player spells the enchant names (first ranks).
HEALING_RAIN = 202283  # Healing Rain
HEALING_WAVE = 331  # Healing Wave
LESSER_HEALING_WAVE = 8004  # Lesser Healing Wave
REJUVENATION = 774  # Rejuvenation

ICON, TEXTURE = 338, 'Interface\\Icons\\Spell_Nature_ManaRegenTotem'

# Stub (W9 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_TIDECALLER, name='Tidecaller', item=ITEM_SCROLL_TIDECALLER,
        aura=SPELL_TIDECALLER_AURA, icon=TEXTURE,
        clauses=(
            Clause('Tidecaller placeholder.',
                   all_of(HEALING_RAIN)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
