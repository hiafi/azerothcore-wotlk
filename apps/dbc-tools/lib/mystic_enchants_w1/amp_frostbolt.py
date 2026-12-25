"""
Classless enchants W1, Quickening Frost (the Frostbolt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Frostbolt)). The spells are
`source/world/mystic_enchants_amp_frostbolt.py`, the server side `src/server/game/Entities/Player/EnchantAmpFrostbolt.h`
and `src/server/scripts/Custom/custom_enchant_amp_frostbolt.cpp`.

Spells 226920-226929 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_FROSTBOLT = 23
SPELL_AMP_FROSTBOLT_AURA = 226920
SPELL_AMP_FROSTBOLT_BUFF = 226921   # visible, one charge: the next Frostbolt casts faster
ITEM_SCROLL_AMP_FROSTBOLT = 79236

# The player spells the enchant names (first ranks).
FROSTBOLT = 116                 # Frostbolt

CAST_TIME_CUT_PCT = 25          # [start]
BUFF_DURATION_S = 15            # default: the spec names none

ICON, TEXTURE = 188, 'Interface\\Icons\\Spell_Frost_FrostBolt02'     # Frostbolt's own icon (not 186, Ice Lance's)

QUICKENING_FROST_TEXT = (f'Your Frostbolt critical strikes make your next Frostbolt cast {CAST_TIME_CUT_PCT}% faster. '
                         'The Frostbolt that crit is not sped up.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_FROSTBOLT, name='Quickening Frost', item=ITEM_SCROLL_AMP_FROSTBOLT,
        aura=SPELL_AMP_FROSTBOLT_AURA, icon=TEXTURE,
        clauses=(
            Clause(QUICKENING_FROST_TEXT, all_of(FROSTBOLT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
