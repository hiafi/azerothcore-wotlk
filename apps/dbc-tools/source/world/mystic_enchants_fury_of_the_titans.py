"""
Classless enchants W4, Fury of the Titans: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Fury of the Titans). Ids,
numbers and definitions: `lib/mystic_enchants_w4/fury_of_the_titans.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_fury_of_the_titans.cpp`.

- 227070: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w4 import fury_of_the_titans as P

fury_of_the_titans_227070 = kit.enchant_aura(
    P.SPELL_FURY_OF_THE_TITANS_AURA, 'Fury of the Titans', 'Fury of the Titans placeholder.',
    notes='Classless enchants W4, Fury of the Titans: the slotted enchant aura.',
)
