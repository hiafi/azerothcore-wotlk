"""
Classless enchants W3, Arcane Thunder Seer: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Arcane Thunder Seer). The spells are
`source/world/mystic_enchants_arcane_thunder_seer.py`, the server side
`src/server/game/Entities/Player/EnchantArcaneThunderSeer.h` and
`src/server/scripts/Custom/custom_enchant_arcane_thunder_seer.cpp`.

Spells 226740-226759 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_ARCANE_THUNDER_SEER = 39
SPELL_ARCANE_THUNDER_SEER_AURA = 226740
ITEM_SCROLL_ARCANE_THUNDER_SEER = 79226

# The player spells the enchant names (first ranks).
ARCANE_MISSILES = 5143          # Arcane Missiles, the channel
LIGHTNING_BOLT = 403            # Lightning Bolt
CHAIN_LIGHTNING = 421           # Chain Lightning

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ARCANE_THUNDER_SEER, name='Arcane Thunder Seer', item=ITEM_SCROLL_ARCANE_THUNDER_SEER,
        aura=SPELL_ARCANE_THUNDER_SEER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Arcane Thunder Seer placeholder.',
                   all_of(ARCANE_MISSILES, any_of(LIGHTNING_BOLT, CHAIN_LIGHTNING))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
