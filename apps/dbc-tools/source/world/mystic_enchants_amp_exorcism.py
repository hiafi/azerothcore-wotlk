"""
Classless enchants W3, Purging Fire (the Exorcism amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3c (Exorcism)). Ids, numbers and definitions:
`lib/mystic_enchants_w3/amp_exorcism.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_exorcism.cpp`.

- 227020: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import amp_exorcism as P

amp_exorcism_227020 = kit.enchant_aura(
    P.SPELL_AMP_EXORCISM_AURA, 'Purging Fire', 'Purging Fire placeholder.',
    notes='Classless enchants W3, Purging Fire: the slotted enchant aura.',
)
