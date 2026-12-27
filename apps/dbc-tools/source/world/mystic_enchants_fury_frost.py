"""
Classless enchants W4, Glacial Fury (working name) (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Fury x Frost Mage (epic)). Ids, numbers
and definitions: `lib/mystic_enchants_w4/fury_frost.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_fury_frost.cpp`.

- 227190: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w4 import fury_frost as P

fury_frost_227190 = kit.enchant_aura(
    P.SPELL_FURY_FROST_AURA, 'Glacial Fury', 'Glacial Fury placeholder.',
    notes='Classless enchants W4, Glacial Fury: the slotted enchant aura.',
)
