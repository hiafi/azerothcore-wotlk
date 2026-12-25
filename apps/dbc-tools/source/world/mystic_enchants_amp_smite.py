"""
Classless enchants W1, Stoked Fire (the Smite amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Smite)). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_smite.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_smite.cpp`.

- 226970: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import amp_smite as P

amp_smite_226970 = kit.enchant_aura(
    P.SPELL_AMP_SMITE_AURA, 'Stoked Fire', 'Stoked Fire placeholder.',
    notes='Classless enchants W1, Stoked Fire: the slotted enchant aura.',
)
