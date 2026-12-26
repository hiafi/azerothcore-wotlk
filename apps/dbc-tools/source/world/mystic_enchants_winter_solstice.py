"""
Classless enchants W2, Winter Solstice: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Winter Solstice). Ids, numbers and
definitions: `lib/mystic_enchants_w2/winter_solstice.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_winter_solstice.cpp`.

- 226640: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import winter_solstice as P

winter_solstice_226640 = kit.enchant_aura(
    P.SPELL_WINTER_SOLSTICE_AURA, 'Winter Solstice', 'Winter Solstice placeholder.',
    notes='Classless enchants W2, Winter Solstice: the slotted enchant aura.',
)
