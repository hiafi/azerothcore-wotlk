"""
Classless enchants W6, Stormborn (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Stormborn (epic)). Ids, numbers and
definitions: `lib/mystic_enchants_w6/stormborn.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_stormborn.cpp`.

- 227490: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import stormborn as P

stormborn_227490 = kit.enchant_aura(
    P.SPELL_STORMBORN_AURA, 'Stormborn', 'Stormborn placeholder.',
    notes='Classless enchants W6, Stormborn: the slotted enchant aura.',
)
