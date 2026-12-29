"""
Classless enchants W8, Cryotherapist: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Cryotherapist (Frost Mage x
Holy Priest)). Ids, numbers and definitions: `lib/mystic_enchants_w8/cryotherapist.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_cryotherapist.cpp`.

- 227800: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w8 import cryotherapist as P

cryotherapist_227800 = kit.enchant_aura(
    P.SPELL_CRYOTHERAPIST_AURA, 'Cryotherapist', 'Cryotherapist placeholder.', icon=P.ICON,
    notes='Classless enchants W8, Cryotherapist: the slotted enchant aura.',
)
