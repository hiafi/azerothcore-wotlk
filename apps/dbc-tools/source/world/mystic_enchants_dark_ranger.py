"""
Classless enchants W5, Dark Ranger: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 5, Dark Ranger). Ids, numbers and definitions: `lib/mystic_enchants_w5/dark_ranger.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_dark_ranger.cpp`.

- 227250: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w5 import dark_ranger as P

dark_ranger_227250 = kit.enchant_aura(
    P.SPELL_DARK_RANGER_AURA, 'Dark Ranger', 'Dark Ranger placeholder.',
    notes='Classless enchants W5, Dark Ranger: the slotted enchant aura.',
)
