"""
Classless enchants W4, Master of Shadows: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Master of Shadows). Ids,
numbers and definitions: `lib/mystic_enchants_w4/master_of_shadows.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_master_of_shadows.cpp`.

- 227030: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w4 import master_of_shadows as P

master_of_shadows_227030 = kit.enchant_aura(
    P.SPELL_MASTER_OF_SHADOWS_AURA, 'Master of Shadows', 'Master of Shadows placeholder.',
    notes='Classless enchants W4, Master of Shadows: the slotted enchant aura.',
)
