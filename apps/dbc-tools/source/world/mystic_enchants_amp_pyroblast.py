"""
Classless enchants W2, Spreading Flame (the Pyroblast amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Pyroblast)). Ids, numbers and
definitions: `lib/mystic_enchants_w2/amp_pyroblast.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_pyroblast.cpp`.

- 226990: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import amp_pyroblast as P

amp_pyroblast_226990 = kit.enchant_aura(
    P.SPELL_AMP_PYROBLAST_AURA, 'Spreading Flame', 'Spreading Flame placeholder.',
    notes='Classless enchants W2, Spreading Flame: the slotted enchant aura.',
)
