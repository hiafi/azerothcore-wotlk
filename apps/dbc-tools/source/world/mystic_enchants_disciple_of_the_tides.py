"""
Classless enchants W9, Disciple of the Tides: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Disciple of the Tides
(Restoration Shaman)). Ids, numbers and definitions: `lib/mystic_enchants_w9/disciple_of_the_tides.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_disciple_of_the_tides.cpp`.

- 227940: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w9 import disciple_of_the_tides as P

disciple_of_the_tides_227940 = kit.enchant_aura(
    P.SPELL_DISCIPLE_OF_THE_TIDES_AURA, 'Disciple of the Tides', 'Disciple of the Tides placeholder.', icon=P.ICON,
    notes='Classless enchants W9, Disciple of the Tides: the slotted enchant aura.',
)
