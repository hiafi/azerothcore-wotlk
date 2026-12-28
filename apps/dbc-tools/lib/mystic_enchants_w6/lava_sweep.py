"""
Classless enchants W6, Lava Sweep (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Lava Sweep (epic)). The spells are
`source/world/mystic_enchants_lava_sweep.py`, the server side `src/server/game/Entities/Player/EnchantLavaSweep.h` and
`src/server/scripts/Custom/custom_enchant_lava_sweep.cpp`.

Spells 227470-227489 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_LAVA_SWEEP = 71
SPELL_LAVA_SWEEP_AURA = 227470
ITEM_SCROLL_LAVA_SWEEP = 79269

# The player spells the enchant names (first ranks).
LAVA_LASH = 60103 # Lava Lash

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_LAVA_SWEEP, name='Lava Sweep', item=ITEM_SCROLL_LAVA_SWEEP,
        aura=SPELL_LAVA_SWEEP_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Lava Sweep placeholder.',
                   all_of(LAVA_LASH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
