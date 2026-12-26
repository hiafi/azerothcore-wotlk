"""
Classless enchants W3, Holy Ascension: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Holy Ascension). Ids, numbers and definitions: `lib/mystic_enchants_w3/holy_ascension.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_holy_ascension.cpp`.

- 226820: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import holy_ascension as P

holy_ascension_226820 = kit.enchant_aura(
    P.SPELL_HOLY_ASCENSION_AURA, 'Holy Ascension', 'Holy Ascension placeholder.',
    notes='Classless enchants W3, Holy Ascension: the slotted enchant aura.',
)
