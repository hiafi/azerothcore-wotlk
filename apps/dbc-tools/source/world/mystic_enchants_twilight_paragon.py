"""
Classless enchants W2, Twilight Paragon: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Twilight Paragon). Ids, numbers and
definitions: `lib/mystic_enchants_w2/twilight_paragon.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_twilight_paragon.cpp`.

- 226680: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import twilight_paragon as P

twilight_paragon_226680 = kit.enchant_aura(
    P.SPELL_TWILIGHT_PARAGON_AURA, 'Twilight Paragon', 'Twilight Paragon placeholder.',
    notes='Classless enchants W2, Twilight Paragon: the slotted enchant aura.',
)
