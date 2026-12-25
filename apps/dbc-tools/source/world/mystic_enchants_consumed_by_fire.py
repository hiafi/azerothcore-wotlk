"""
Classless enchants W1, Consumed by Fire: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). Ids, numbers and definitions:
`lib/mystic_enchants_w1/consumed_by_fire.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_consumed_by_fire.cpp`.

- 226500: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import consumed_by_fire as P

consumed_by_fire_226500 = kit.enchant_aura(
    P.SPELL_CONSUMED_BY_FIRE_AURA, 'Consumed by Fire', 'Consumed by Fire placeholder.',
    notes='Classless enchants W1, Consumed by Fire: the slotted enchant aura.',
)
