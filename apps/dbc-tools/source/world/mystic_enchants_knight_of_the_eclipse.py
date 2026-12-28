"""
Classless enchants W6, Knight of the Eclipse: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Knight of the Eclipse). Ids,
numbers and definitions: `lib/mystic_enchants_w6/knight_of_the_eclipse.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_knight_of_the_eclipse.cpp`.

- 227390: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import knight_of_the_eclipse as P

knight_of_the_eclipse_227390 = kit.enchant_aura(
    P.SPELL_KNIGHT_OF_THE_ECLIPSE_AURA, 'Knight of the Eclipse', 'Knight of the Eclipse placeholder.',
    notes='Classless enchants W6, Knight of the Eclipse: the slotted enchant aura.',
)
