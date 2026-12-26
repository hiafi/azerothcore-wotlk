"""
Classless enchants W3, Righteous Flames: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Righteous Flames). Ids, numbers and
definitions: `lib/mystic_enchants_w3/righteous_flames.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_righteous_flames.cpp`.

- 226800: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import righteous_flames as P

righteous_flames_226800 = kit.enchant_aura(
    P.SPELL_RIGHTEOUS_FLAMES_AURA, 'Righteous Flames', 'Righteous Flames placeholder.',
    notes='Classless enchants W3, Righteous Flames: the slotted enchant aura.',
)
