"""
Classless enchants W6, White Walker: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 6, White Walker). Ids, numbers and definitions: `lib/mystic_enchants_w6/white_walker.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_white_walker.cpp`.

- 227410: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import white_walker as P

white_walker_227410 = kit.enchant_aura(
    P.SPELL_WHITE_WALKER_AURA, 'White Walker', 'White Walker placeholder.',
    notes='Classless enchants W6, White Walker: the slotted enchant aura.',
)
