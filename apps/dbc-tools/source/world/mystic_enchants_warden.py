"""
Classless enchants W1, Warden of Demonreach: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Warden of Demonreach). Ids, numbers
and definitions: `lib/mystic_enchants_w1/warden.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_warden.cpp`.

- 226440: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import warden as P

warden_226440 = kit.enchant_aura(
    P.SPELL_WARDEN_AURA, 'Warden of Demonreach', 'Warden of Demonreach placeholder.',
    notes='Classless enchants W1, Warden of Demonreach: the slotted enchant aura.',
)
