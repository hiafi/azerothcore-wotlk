"""
Classless enchants W3, Echoing Light (Smite Priest x Elemental; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Smite Priest x Elemental). Ids,
numbers and definitions: `lib/mystic_enchants_w3/echoing_light.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_echoing_light.cpp`.

- 226840: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import echoing_light as P

echoing_light_226840 = kit.enchant_aura(
    P.SPELL_ECHOING_LIGHT_AURA, 'Echoing Light', 'Echoing Light placeholder.',
    notes='Classless enchants W3, Echoing Light: the slotted enchant aura.',
)
