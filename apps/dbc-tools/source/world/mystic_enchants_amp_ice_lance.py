"""
Classless enchants W2, Splintering Ice (the Ice Lance amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Ice Lance)). Ids, numbers and
definitions: `lib/mystic_enchants_w2/amp_ice_lance.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_ice_lance.cpp`.

- 226980: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import amp_ice_lance as P

amp_ice_lance_226980 = kit.enchant_aura(
    P.SPELL_AMP_ICE_LANCE_AURA, 'Splintering Ice', 'Splintering Ice placeholder.',
    notes='Classless enchants W2, Splintering Ice: the slotted enchant aura.',
)
