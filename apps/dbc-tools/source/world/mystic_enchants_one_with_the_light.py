"""
Classless enchants W6, One With The Light: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, One With The Light). Ids,
numbers and definitions: `lib/mystic_enchants_w6/one_with_the_light.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_one_with_the_light.cpp`.

- 227450: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import one_with_the_light as P

one_with_the_light_227450 = kit.enchant_aura(
    P.SPELL_ONE_WITH_THE_LIGHT_AURA, 'One With The Light', 'One With The Light placeholder.',
    notes='Classless enchants W6, One With The Light: the slotted enchant aura.',
)
