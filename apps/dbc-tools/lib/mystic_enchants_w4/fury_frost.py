"""
Classless enchants W4, Glacial Fury (epic, Fury x Frost Mage): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Fury x Frost Mage (epic)). The spells
are `source/world/mystic_enchants_fury_frost.py`, the server side `src/server/game/Entities/Player/EnchantFuryFrost.h`
and `src/server/scripts/Custom/custom_enchant_fury_frost.cpp`.

Spells 227190-227209 (`reservations.mystic_enchants_2`).

No new spell: the enchant binds scripts to Bloodthirst 23881, Whirlwind 1680 and Ice Lance 30455. Fingers of Frost is
granted as Ice Lash grants it (the charges 74396 cast on yourself), so no mage talent or roll is touched. Deep Freeze
deals no damage here (its damage was removed in the mage rework), so the Enrage bonus has nothing to raise on it.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_FURY_FROST = 57
SPELL_FURY_FROST_AURA = 227190
ITEM_SCROLL_FURY_FROST = 79255

# The player spells the enchant names (first ranks).
BLOODTHIRST = 23881     # Bloodthirst
WHIRLWIND = 1680        # Whirlwind
ICE_LANCE = 30455       # Ice Lance
ENRAGE = 12317          # Enrage, the Fury talent (first rank)

FINGERS_CHANCE_PCT = 20     # per Bloodthirst or Whirlwind cast that lands [start]
ENRAGE_CREDIT_RAGE = 15     # rage a Fingers of Frost Ice Lance counts toward Enrage [start]

ICON = 142                  # Spell_Frost_IceClaw
TEXTURE = 'Interface\\Icons\\Spell_Frost_IceClaw'

FINGERS_TEXT = (f'Your Bloodthirst and Whirlwind hits have a {FINGERS_CHANCE_PCT}% chance to give you Fingers of '
                'Frost, once per cast.')
ENRAGE_TEXT = (f'An Ice Lance cast with Fingers of Frost counts as {ENRAGE_CREDIT_RAGE} rage spent toward Enrage, and '
               'while you are Enraged, Ice Lance gains your Enrage damage bonus.')

CLAUSE_FINGERS = 1
CLAUSE_ENRAGE = 2

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FURY_FROST, name='Glacial Fury', item=ITEM_SCROLL_FURY_FROST,
        aura=SPELL_FURY_FROST_AURA, icon=TEXTURE,
        clauses=(
            Clause(FINGERS_TEXT, all_of(any_of(BLOODTHIRST, WHIRLWIND), ICE_LANCE)),
            Clause(ENRAGE_TEXT, all_of(ICE_LANCE, ENRAGE)),
        ),
    ),
)

# The spells the enchant adds: none (scripts on stock spells only).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
