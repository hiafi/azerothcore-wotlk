"""
Classless enchants W1, Gathering Dread (the Haunt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Haunt)). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_haunt.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_haunt.cpp`.

- 226940: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import amp_haunt as P

amp_haunt_226940 = kit.enchant_aura(
    P.SPELL_AMP_HAUNT_AURA, 'Gathering Dread', 'Gathering Dread placeholder.',
    notes='Classless enchants W1, Gathering Dread: the slotted enchant aura.',
)
