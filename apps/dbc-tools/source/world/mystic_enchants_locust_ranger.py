"""
Classless enchants W5, Locust Ranger: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 5, Locust Ranger). Ids, numbers and definitions: `lib/mystic_enchants_w5/locust_ranger.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_locust_ranger.cpp`.

- 227270: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w5 import locust_ranger as P

locust_ranger_227270 = kit.enchant_aura(
    P.SPELL_LOCUST_RANGER_AURA, 'Locust Ranger', 'Locust Ranger placeholder.',
    notes='Classless enchants W5, Locust Ranger: the slotted enchant aura.',
)
