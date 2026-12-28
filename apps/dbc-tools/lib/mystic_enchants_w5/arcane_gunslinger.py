"""
Classless enchants W5, Arcane Gunslinger: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Arcane Gunslinger). The spells
are `source/world/mystic_enchants_arcane_gunslinger.py`, the server side
`src/server/game/Entities/Player/EnchantArcaneGunslinger.h` and
`src/server/scripts/Custom/custom_enchant_arcane_gunslinger.cpp`.

Spells 227210-227229 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_ARCANE_GUNSLINGER = 58
SPELL_ARCANE_GUNSLINGER_AURA = 227210
ITEM_SCROLL_ARCANE_GUNSLINGER = 79256

# The player spells the enchant names (first ranks).
ARCANE_SHOT = 3044    # Arcane Shot
AUTO_SHOT = 75        # Auto Shot (the stacks count id 75 only)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W5 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ARCANE_GUNSLINGER, name='Arcane Gunslinger', item=ITEM_SCROLL_ARCANE_GUNSLINGER,
        aura=SPELL_ARCANE_GUNSLINGER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Arcane Gunslinger placeholder.',
                   all_of(ARCANE_SHOT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
