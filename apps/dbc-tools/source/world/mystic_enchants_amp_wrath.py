"""
Classless enchants W1, Swarming Wrath (the Wrath amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Wrath)). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_wrath.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_wrath.cpp`.

- 226950: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import amp_wrath as P

amp_wrath_226950 = kit.enchant_aura(
    P.SPELL_AMP_WRATH_AURA, 'Swarming Wrath', 'Swarming Wrath placeholder.',
    notes='Classless enchants W1, Swarming Wrath: the slotted enchant aura.',
)
