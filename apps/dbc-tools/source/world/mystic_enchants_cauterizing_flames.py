"""
Classless enchants W8, Cauterizing Flames: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Cauterizing Flames (Holy Priest
x Fire Mage)). Ids, numbers and definitions: `lib/mystic_enchants_w8/cauterizing_flames.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_cauterizing_flames.cpp`.

- 227780: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w8 import cauterizing_flames as P

cauterizing_flames_227780 = kit.enchant_aura(
    P.SPELL_CAUTERIZING_FLAMES_AURA, 'Cauterizing Flames', 'Cauterizing Flames placeholder.', icon=P.ICON,
    notes='Classless enchants W8, Cauterizing Flames: the slotted enchant aura.',
)
