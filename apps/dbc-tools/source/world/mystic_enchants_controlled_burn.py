"""
Classless enchants W1, Controlled Burn: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). Ids, numbers and definitions:
`lib/mystic_enchants_w1/controlled_burn.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_controlled_burn.cpp`.

- 226520: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import controlled_burn as P

controlled_burn_226520 = kit.enchant_aura(
    P.SPELL_CONTROLLED_BURN_AURA, 'Controlled Burn', 'Controlled Burn placeholder.',
    notes='Classless enchants W1, Controlled Burn: the slotted enchant aura.',
)
