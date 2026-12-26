"""
Classless enchants W3, Holy Ascension: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Holy Ascension). The spells are
`source/world/mystic_enchants_holy_ascension.py`, the server side
`src/server/game/Entities/Player/EnchantHolyAscension.h` and
`src/server/scripts/Custom/custom_enchant_holy_ascension.cpp`.

Spells 226820-226839 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_HOLY_ASCENSION = 43
SPELL_HOLY_ASCENSION_AURA = 226820
ITEM_SCROLL_HOLY_ASCENSION = 79230

# The player spells the enchant names (first ranks).
HOLY_FIRE = 14914               # Holy Fire
EXORCISM = 879                  # Exorcism
HOLY_SHOCK = 20473              # Holy Shock (Holy row 4)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HOLY_ASCENSION, name='Holy Ascension', item=ITEM_SCROLL_HOLY_ASCENSION,
        aura=SPELL_HOLY_ASCENSION_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Holy Ascension placeholder.',
                   all_of(HOLY_FIRE, any_of(EXORCISM, HOLY_SHOCK))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
