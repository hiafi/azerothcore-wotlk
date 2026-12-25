"""
Classless enchants W1, Fingers of Death: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Fingers of Death). Ids, numbers and
definitions: `lib/mystic_enchants_w1/fingers_of_death.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_fingers_of_death.cpp`.

- 226480: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import fingers_of_death as P

fingers_of_death_226480 = kit.enchant_aura(
    P.SPELL_FINGERS_OF_DEATH_AURA, 'Fingers of Death', 'Fingers of Death placeholder.',
    notes='Classless enchants W1, Fingers of Death: the slotted enchant aura.',
)
