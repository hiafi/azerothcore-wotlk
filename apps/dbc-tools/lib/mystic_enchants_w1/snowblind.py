"""
Classless enchants W1, Snowblind: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Snowblind). The spells are
`source/world/mystic_enchants_snowblind.py`, the server side `src/server/game/Entities/Player/EnchantSnowblind.h` and
`src/server/scripts/Custom/custom_enchant_snowblind.cpp`.

Spells 226460-226479 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_SNOWBLIND = 14
SPELL_SNOWBLIND_AURA = 226460
ITEM_SCROLL_SNOWBLIND = 79212

# The player spells the enchant names (first ranks).
FROSTBOLT = 116                 # Frostbolt
CONE_OF_COLD = 120              # Cone of Cold
SMITE = 585                     # Smite
HOLY_FIRE = 14914               # Holy Fire
PENANCE = 47540                 # Penance
EXORCISM = 879                  # Exorcism
HOLY_SHOCK = 20473              # Holy Shock
HOLY_WORD_CHASTISE = 200223     # Holy Word: Chastise

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W1 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SNOWBLIND, name='Snowblind', item=ITEM_SCROLL_SNOWBLIND,
        aura=SPELL_SNOWBLIND_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Snowblind placeholder.',
                   all_of(any_of(FROSTBOLT, CONE_OF_COLD),
                          any_of(SMITE, HOLY_FIRE, PENANCE, EXORCISM, HOLY_SHOCK, HOLY_WORD_CHASTISE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
