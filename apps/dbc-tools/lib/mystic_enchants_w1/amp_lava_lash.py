"""
Classless enchants W1, Molten Lash (the Lava Lash amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Lava Lash)). The spells are
`source/world/mystic_enchants_amp_lava_lash.py`, the server side `src/server/game/Entities/Player/EnchantAmpLavaLash.h`
and `src/server/scripts/Custom/custom_enchant_amp_lava_lash.cpp`.

Spells 226960-226969 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_LAVA_LASH = 27
SPELL_AMP_LAVA_LASH_AURA = 226960
ITEM_SCROLL_AMP_LAVA_LASH = 79240

# The player spells the enchant names (first ranks).
LAVA_LASH = 60103               # Lava Lash

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_LAVA_LASH, name='Molten Lash', item=ITEM_SCROLL_AMP_LAVA_LASH,
        aura=SPELL_AMP_LAVA_LASH_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Molten Lash placeholder.',
                   all_of(LAVA_LASH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
