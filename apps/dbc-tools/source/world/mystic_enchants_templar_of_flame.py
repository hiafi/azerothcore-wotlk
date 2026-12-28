"""
Classless enchants W6, Templar of Flame: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Templar of Flame). Ids, numbers
and definitions: `lib/mystic_enchants_w6/templar_of_flame.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_templar_of_flame.cpp`.

- 227350: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import templar_of_flame as P

templar_of_flame_227350 = kit.enchant_aura(
    P.SPELL_TEMPLAR_OF_FLAME_AURA, 'Templar of Flame', 'Templar of Flame placeholder.',
    notes='Classless enchants W6, Templar of Flame: the slotted enchant aura.',
)
