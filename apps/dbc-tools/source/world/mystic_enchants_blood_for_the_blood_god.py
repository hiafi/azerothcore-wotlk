"""
Classless enchants W4, Blood for the Blood God: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Blood for the Blood God). Ids,
numbers and definitions: `lib/mystic_enchants_w4/blood_for_the_blood_god.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_blood_for_the_blood_god.cpp`.

- 227150: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w4 import blood_for_the_blood_god as P

blood_for_the_blood_god_227150 = kit.enchant_aura(
    P.SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA, 'Blood for the Blood God', 'Blood for the Blood God placeholder.',
    notes='Classless enchants W4, Blood for the Blood God: the slotted enchant aura.',
)
