"""
Classless enchants W4, Glacial Fury (epic, Fury x Frost Mage): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Fury x Frost Mage (epic)). Ids, numbers
and definitions: `lib/mystic_enchants_w4/fury_frost.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_fury_frost.cpp`.

- 227190: the hidden aura of the slotted enchant. Its script takes away a Fingers of Frost the enchant gave when it is
  unslotted (not from a player with the Fingers of Frost talent, whose own charges cannot be told apart).
- Bindings on stock spells, every one gated by MysticEnchants::IsClauseActive:
  - Bloodthirst 23881 and Whirlwind 1680 (spell_custom_fury_frost_strike): one 20% roll per cast on its first landed
    target (Proc Chance applies), granting Fingers of Frost 74396 as Ice Lash does. Script bindings, not a mask row:
    Whirlwind's off-hand 44949 and Bladestorm's 50622 share its class bit.
  - Ice Lance 30455 (spell_custom_fury_frost_ice_lance): notes Fingers of Frost at the cast (before the CAST-phase proc
    spends a charge), credits 15 rage to the Enrage meter after it, and raises the hit by the Enrage bonus while
    Enraged (BeforeHit, so the Splintering Ice copy, which reads the hit in OnHit, always sees the raised hit).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.dsl.registry import scripted_by
from lib.mystic_enchants_w4 import fury_frost as P

fury_frost_227190 = kit.enchant_aura(
    P.SPELL_FURY_FROST_AURA, 'Glacial Fury',
    f'Your Bloodthirst and Whirlwind hits have a {P.FINGERS_CHANCE_PCT}% chance to give you Fingers of Frost. An Ice '
    f'Lance cast with Fingers of Frost counts as {P.ENRAGE_CREDIT_RAGE} rage spent toward Enrage, and while you are '
    'Enraged, Ice Lance gains your Enrage damage bonus.',
    icon=P.ICON, school=School.FROST,
    notes='Classless enchants W4, Glacial Fury: the slotted enchant aura (hidden, never saved). '
          'spell_custom_fury_frost_aura removes the Fingers of Frost charges on unslot for a player without the '
          'talent.',
)
scripted_by(fury_frost_227190, 'spell_custom_fury_frost_aura')

scripted_by(P.BLOODTHIRST, 'spell_custom_fury_frost_strike')
scripted_by(P.WHIRLWIND, 'spell_custom_fury_frost_strike')
scripted_by(P.ICE_LANCE, 'spell_custom_fury_frost_ice_lance')
