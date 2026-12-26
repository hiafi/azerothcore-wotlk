"""
Classless enchants W2, Twilight Paragon: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Twilight Paragon). The spells are
`source/world/mystic_enchants_twilight_paragon.py`, the server side
`src/server/game/Entities/Player/EnchantTwilightParagon.h` and
`src/server/scripts/Custom/custom_enchant_twilight_paragon.cpp`.

Spells 226680-226699 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_TWILIGHT_PARAGON = 33
SPELL_TWILIGHT_PARAGON_AURA = 226680
ITEM_SCROLL_TWILIGHT_PARAGON = 79223

# The player spells the enchant names (first ranks).
EXORCISM = 879                  # Exorcism
SMITE = 585                     # Smite
HOLY_FIRE = 14914               # Holy Fire
PENANCE = 47540                 # Penance
MIND_FLAY = 15407               # Mind Flay
MIND_SEAR = 48045               # Mind Sear

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_TWILIGHT_PARAGON, name='Twilight Paragon', item=ITEM_SCROLL_TWILIGHT_PARAGON,
        aura=SPELL_TWILIGHT_PARAGON_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Twilight Paragon placeholder.',
                   all_of(EXORCISM, any_of(SMITE, HOLY_FIRE, PENANCE), any_of(MIND_FLAY, MIND_SEAR))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
