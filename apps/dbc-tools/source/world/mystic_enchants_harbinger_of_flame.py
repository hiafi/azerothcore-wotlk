"""
Classless enchants W1, Harbinger of Flame: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). Ids, numbers and definitions:
`lib/mystic_enchants_w1/harbinger_of_flame.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_harbinger_of_flame.cpp`.

- 226580: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import harbinger_of_flame as P

harbinger_of_flame_226580 = kit.enchant_aura(
    P.SPELL_HARBINGER_OF_FLAME_AURA, 'Harbinger of Flame', 'Harbinger of Flame placeholder.',
    notes='Classless enchants W1, Harbinger of Flame: the slotted enchant aura.',
)
