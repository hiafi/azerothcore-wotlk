"""
Classless enchants W1, Hot Hands: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Hot Hands). Ids, numbers and definitions: `lib/mystic_enchants_w1/hot_hands.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_hot_hands.cpp`.

- 226420: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import hot_hands as P

hot_hands_226420 = kit.enchant_aura(
    P.SPELL_HOT_HANDS_AURA, 'Hot Hands', 'Hot Hands placeholder.',
    notes='Classless enchants W1, Hot Hands: the slotted enchant aura.',
)
