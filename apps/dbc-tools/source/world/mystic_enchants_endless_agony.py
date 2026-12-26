"""
Classless enchants W2, Endless Agony: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 5, Endless Agony). Ids, numbers and definitions: `lib/mystic_enchants_w2/endless_agony.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_endless_agony.cpp`.

- 226720: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import endless_agony as P

endless_agony_226720 = kit.enchant_aura(
    P.SPELL_ENDLESS_AGONY_AURA, 'Endless Agony', 'Endless Agony placeholder.',
    notes='Classless enchants W2, Endless Agony: the slotted enchant aura.',
)
