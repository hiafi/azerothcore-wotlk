"""
Classless enchants W4, Wind Rager: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 4, Wind Rager). Ids, numbers and definitions: `lib/mystic_enchants_w4/wind_rager.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_wind_rager.cpp`.

- 227130: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w4 import wind_rager as P

wind_rager_227130 = kit.enchant_aura(
    P.SPELL_WIND_RAGER_AURA, 'Wind Rager', 'Wind Rager placeholder.',
    notes='Classless enchants W4, Wind Rager: the slotted enchant aura.',
)
