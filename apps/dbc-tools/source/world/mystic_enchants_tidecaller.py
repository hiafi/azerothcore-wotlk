"""
Classless enchants W9, Tidecaller: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Tidecaller (shaman and druid
epic)). Ids, numbers and definitions: `lib/mystic_enchants_w9/tidecaller.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_tidecaller.cpp`.

- 228060: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w9 import tidecaller as P

tidecaller_228060 = kit.enchant_aura(
    P.SPELL_TIDECALLER_AURA, 'Tidecaller', 'Tidecaller placeholder.', icon=P.ICON,
    notes='Classless enchants W9, Tidecaller: the slotted enchant aura.',
)
