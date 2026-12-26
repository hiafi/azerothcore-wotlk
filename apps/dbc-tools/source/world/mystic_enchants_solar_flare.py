"""
Classless enchants W2, Solar Flare (Fire Mage x Balance; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Fire Mage x Balance). Ids, numbers and
definitions: `lib/mystic_enchants_w2/solar_flare.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_solar_flare.cpp`.

- 226700: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import solar_flare as P

solar_flare_226700 = kit.enchant_aura(
    P.SPELL_SOLAR_FLARE_AURA, 'Solar Flare', 'Solar Flare placeholder.',
    notes='Classless enchants W2, Solar Flare: the slotted enchant aura.',
)
