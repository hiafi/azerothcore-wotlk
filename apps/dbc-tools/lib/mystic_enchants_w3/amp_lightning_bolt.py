"""
Classless enchants W3, Forked Bolt (the Lightning Bolt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3c (Lightning Bolt)). The spells are
`source/world/mystic_enchants_amp_lightning_bolt.py`, the server side
`src/server/game/Entities/Player/EnchantAmpLightningBolt.h` and
`src/server/scripts/Custom/custom_enchant_amp_lightning_bolt.cpp`.

Spells 227010-227019 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_LIGHTNING_BOLT = 47
SPELL_AMP_LIGHTNING_BOLT_AURA = 227010
ITEM_SCROLL_AMP_LIGHTNING_BOLT = 79245

# The player spells the enchant names (first ranks).
LIGHTNING_BOLT = 403            # Lightning Bolt

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_LIGHTNING_BOLT, name='Forked Bolt', item=ITEM_SCROLL_AMP_LIGHTNING_BOLT,
        aura=SPELL_AMP_LIGHTNING_BOLT_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Forked Bolt placeholder.',
                   all_of(LIGHTNING_BOLT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
