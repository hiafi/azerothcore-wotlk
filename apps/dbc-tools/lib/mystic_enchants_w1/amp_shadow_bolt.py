"""
Classless enchants W1, Relentless Shadow (the Shadow Bolt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Shadow Bolt)). The spells are
`source/world/mystic_enchants_amp_shadow_bolt.py`, the server side
`src/server/game/Entities/Player/EnchantAmpShadowBolt.h` and
`src/server/scripts/Custom/custom_enchant_amp_shadow_bolt.cpp`.

Spells 226900-226909 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_SHADOW_BOLT = 21
SPELL_AMP_SHADOW_BOLT_AURA = 226900
ITEM_SCROLL_AMP_SHADOW_BOLT = 79234

# The player spells the enchant names (first ranks).
SHADOW_BOLT = 686               # Shadow Bolt

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_SHADOW_BOLT, name='Relentless Shadow', item=ITEM_SCROLL_AMP_SHADOW_BOLT,
        aura=SPELL_AMP_SHADOW_BOLT_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Relentless Shadow placeholder.',
                   all_of(SHADOW_BOLT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
