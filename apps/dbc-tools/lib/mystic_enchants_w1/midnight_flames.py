"""
Classless enchants W1, Midnight Flames: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Midnight Flames). The spells are
`source/world/mystic_enchants_midnight_flames.py`, the server side
`src/server/game/Entities/Player/EnchantMidnightFlames.h` and
`src/server/scripts/Custom/custom_enchant_midnight_flames.cpp`.

Spells 226400-226419 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_MIDNIGHT_FLAMES = 11
SPELL_MIDNIGHT_FLAMES_AURA = 226400
ITEM_SCROLL_MIDNIGHT_FLAMES = 79209

# The player spells the enchant names (first ranks).
PYROBLAST = 11366               # Pyroblast
CORRUPTION = 172                # Corruption
IMMOLATE = 348                  # Immolate
CONFLAGRATE = 17962             # Conflagrate
SHADOWFLAME = 47897             # Shadowflame, the cast (its DoT is 47960)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MIDNIGHT_FLAMES, name='Midnight Flames', item=ITEM_SCROLL_MIDNIGHT_FLAMES,
        aura=SPELL_MIDNIGHT_FLAMES_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Midnight Flames placeholder.',
                   all_of(PYROBLAST, any_of(CORRUPTION, IMMOLATE, CONFLAGRATE, SHADOWFLAME))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
