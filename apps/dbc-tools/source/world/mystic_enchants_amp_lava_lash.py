"""
Classless enchants W1, Molten Lash (the Lava Lash amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Lava Lash)). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_lava_lash.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_lava_lash.cpp`.

- 226960: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import amp_lava_lash as P

amp_lava_lash_226960 = kit.enchant_aura(
    P.SPELL_AMP_LAVA_LASH_AURA, 'Molten Lash', 'Molten Lash placeholder.',
    notes='Classless enchants W1, Molten Lash: the slotted enchant aura.',
)
