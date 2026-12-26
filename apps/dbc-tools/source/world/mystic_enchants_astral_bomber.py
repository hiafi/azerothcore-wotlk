"""
Classless enchants W2, Astral Bomber: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Astral Bomber). Ids, numbers and definitions: `lib/mystic_enchants_w2/astral_bomber.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_astral_bomber.cpp`.

- 226600: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import astral_bomber as P

astral_bomber_226600 = kit.enchant_aura(
    P.SPELL_ASTRAL_BOMBER_AURA, 'Astral Bomber', 'Astral Bomber placeholder.',
    notes='Classless enchants W2, Astral Bomber: the slotted enchant aura.',
)
