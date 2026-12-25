"""
Classless enchants W1, Midnight Flames: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Midnight Flames). Ids, numbers and
definitions: `lib/mystic_enchants_w1/midnight_flames.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_midnight_flames.cpp`.

- 226400: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import midnight_flames as P

midnight_flames_226400 = kit.enchant_aura(
    P.SPELL_MIDNIGHT_FLAMES_AURA, 'Midnight Flames', 'Midnight Flames placeholder.',
    notes='Classless enchants W1, Midnight Flames: the slotted enchant aura.',
)
