"""
Classless enchants W3, Elemental Destruction: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Elemental Destruction). Ids, numbers
and definitions: `lib/mystic_enchants_w3/elemental_destruction.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_elemental_destruction.cpp`.

- 226780: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import elemental_destruction as P

elemental_destruction_226780 = kit.enchant_aura(
    P.SPELL_ELEMENTAL_DESTRUCTION_AURA, 'Elemental Destruction', 'Elemental Destruction placeholder.',
    notes='Classless enchants W3, Elemental Destruction: the slotted enchant aura.',
)
