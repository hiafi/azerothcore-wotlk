"""
Classless enchants W1, Snowblind: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Snowblind). Ids, numbers and definitions: `lib/mystic_enchants_w1/snowblind.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_snowblind.cpp`.

- 226460: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import snowblind as P

snowblind_226460 = kit.enchant_aura(
    P.SPELL_SNOWBLIND_AURA, 'Snowblind', 'Snowblind placeholder.',
    notes='Classless enchants W1, Snowblind: the slotted enchant aura.',
)
