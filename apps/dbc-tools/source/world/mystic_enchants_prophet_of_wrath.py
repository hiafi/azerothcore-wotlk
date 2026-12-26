"""
Classless enchants W2, Prophet of Wrath: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Prophet of Wrath). Ids, numbers and
definitions: `lib/mystic_enchants_w2/prophet_of_wrath.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_prophet_of_wrath.cpp`.

- 226660: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import prophet_of_wrath as P

prophet_of_wrath_226660 = kit.enchant_aura(
    P.SPELL_PROPHET_OF_WRATH_AURA, 'Prophet of Wrath', 'Prophet of Wrath placeholder.',
    notes='Classless enchants W2, Prophet of Wrath: the slotted enchant aura.',
)
