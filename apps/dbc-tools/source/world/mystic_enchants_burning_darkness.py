"""
Classless enchants W1, Burning Darkness: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). Ids, numbers and definitions:
`lib/mystic_enchants_w1/burning_darkness.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_burning_darkness.cpp`.

- 226560: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import burning_darkness as P

burning_darkness_226560 = kit.enchant_aura(
    P.SPELL_BURNING_DARKNESS_AURA, 'Burning Darkness', 'Burning Darkness placeholder.',
    notes='Classless enchants W1, Burning Darkness: the slotted enchant aura.',
)
