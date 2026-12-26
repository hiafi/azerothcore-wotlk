"""
Classless enchants W2, Sacred Embers (the Holy Fire amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Holy Fire)). Ids, numbers and
definitions: `lib/mystic_enchants_w2/amp_holy_fire.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_holy_fire.cpp`.

- 227000: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import amp_holy_fire as P

amp_holy_fire_227000 = kit.enchant_aura(
    P.SPELL_AMP_HOLY_FIRE_AURA, 'Sacred Embers', 'Sacred Embers placeholder.',
    notes='Classless enchants W2, Sacred Embers: the slotted enchant aura.',
)
