"""
Classless enchants W1, Lingering Chaos (the Chaos Bolt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Chaos Bolt)). The spells are
`source/world/mystic_enchants_amp_chaos_bolt.py`, the server side
`src/server/game/Entities/Player/EnchantAmpChaosBolt.h` and
`src/server/scripts/Custom/custom_enchant_amp_chaos_bolt.cpp`.

Spells 226930-226939 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_CHAOS_BOLT = 24
SPELL_AMP_CHAOS_BOLT_AURA = 226930
ITEM_SCROLL_AMP_CHAOS_BOLT = 79237

# The player spells the enchant names (first ranks).
CHAOS_BOLT = 50796              # Chaos Bolt

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_CHAOS_BOLT, name='Lingering Chaos', item=ITEM_SCROLL_AMP_CHAOS_BOLT,
        aura=SPELL_AMP_CHAOS_BOLT_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Lingering Chaos placeholder.',
                   all_of(CHAOS_BOLT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
