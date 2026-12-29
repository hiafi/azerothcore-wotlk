"""
Classless enchants W9, Blooming Growth: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Blooming Growth (druid epic)).
Ids, numbers and definitions: `lib/mystic_enchants_w9/blooming_growth.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_blooming_growth.cpp`.

- 228020: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w9 import blooming_growth as P

blooming_growth_228020 = kit.enchant_aura(
    P.SPELL_BLOOMING_GROWTH_AURA, 'Blooming Growth', 'Blooming Growth placeholder.', icon=P.ICON,
    notes='Classless enchants W9, Blooming Growth: the slotted enchant aura.',
)
