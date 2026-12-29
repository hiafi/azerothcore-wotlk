"""
Classless enchants W9, Low Tide: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md`
section 5, Low Tide (shaman epic)). Ids, numbers and definitions: `lib/mystic_enchants_w9/low_tide.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_low_tide.cpp`.

- 228000: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w9 import low_tide as P

low_tide_228000 = kit.enchant_aura(
    P.SPELL_LOW_TIDE_AURA, 'Low Tide', 'Low Tide placeholder.', icon=P.ICON,
    notes='Classless enchants W9, Low Tide: the slotted enchant aura.',
)
