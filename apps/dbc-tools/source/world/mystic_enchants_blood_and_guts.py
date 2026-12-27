"""
Classless enchants W4, Blood and Guts: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 4, Blood and Guts). Ids, numbers and definitions: `lib/mystic_enchants_w4/blood_and_guts.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_blood_and_guts.cpp`.

- 227050: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w4 import blood_and_guts as P

blood_and_guts_227050 = kit.enchant_aura(
    P.SPELL_BLOOD_AND_GUTS_AURA, 'Blood and Guts', 'Blood and Guts placeholder.',
    notes='Classless enchants W4, Blood and Guts: the slotted enchant aura.',
)
