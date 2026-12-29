"""
Classless enchants W9, Oracle of the Eclipse: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Oracle of the Eclipse (Holy
Paladin x Restoration Shaman)). Ids, numbers and definitions: `lib/mystic_enchants_w9/oracle_of_the_eclipse.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_oracle_of_the_eclipse.cpp`.

- 227920: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w9 import oracle_of_the_eclipse as P

oracle_of_the_eclipse_227920 = kit.enchant_aura(
    P.SPELL_ORACLE_OF_THE_ECLIPSE_AURA, 'Oracle of the Eclipse', 'Oracle of the Eclipse placeholder.', icon=P.ICON,
    notes='Classless enchants W9, Oracle of the Eclipse: the slotted enchant aura.',
)
