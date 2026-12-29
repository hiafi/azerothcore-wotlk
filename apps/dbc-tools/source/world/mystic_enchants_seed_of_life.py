"""
Classless enchants W9, Seed of Life: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Seed of Life (Restoration
Druid)). Ids, numbers and definitions: `lib/mystic_enchants_w9/seed_of_life.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_seed_of_life.cpp`.

- 227960: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w9 import seed_of_life as P

seed_of_life_227960 = kit.enchant_aura(
    P.SPELL_SEED_OF_LIFE_AURA, 'Seed of Life', 'Seed of Life placeholder.', icon=P.ICON,
    notes='Classless enchants W9, Seed of Life: the slotted enchant aura.',
)
