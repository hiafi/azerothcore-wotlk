"""
Classless enchants W1, Quickening Frost (the Frostbolt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Frostbolt)). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_frostbolt.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_frostbolt.cpp`.

- 226920: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import amp_frostbolt as P

amp_frostbolt_226920 = kit.enchant_aura(
    P.SPELL_AMP_FROSTBOLT_AURA, 'Quickening Frost', 'Quickening Frost placeholder.',
    notes='Classless enchants W1, Quickening Frost: the slotted enchant aura.',
)
