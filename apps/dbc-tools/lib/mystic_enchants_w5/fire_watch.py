"""
Classless enchants W5, Fire Watch: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Fire Watch). The spells are
`source/world/mystic_enchants_fire_watch.py`, the server side `src/server/game/Entities/Player/EnchantFireWatch.h` and
`src/server/scripts/Custom/custom_enchant_fire_watch.cpp`.

Spells 227310-227329 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_FIRE_WATCH = 63
SPELL_FIRE_WATCH_AURA = 227310
ITEM_SCROLL_FIRE_WATCH = 79261

# The player spells the enchant names (first ranks).
LAVA_LASH = 60103          # Lava Lash
IMMOLATION_TRAP = 13795    # Immolation Trap
EXPLOSIVE_TRAP = 13813     # Explosive Trap

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W5 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FIRE_WATCH, name='Fire Watch', item=ITEM_SCROLL_FIRE_WATCH,
        aura=SPELL_FIRE_WATCH_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Fire Watch placeholder.',
                   all_of(LAVA_LASH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
