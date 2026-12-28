"""
Classless enchants W5, Fire Watch: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 5, Fire Watch). Ids, numbers and definitions: `lib/mystic_enchants_w5/fire_watch.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_fire_watch.cpp`.

- 227310: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w5 import fire_watch as P

fire_watch_227310 = kit.enchant_aura(
    P.SPELL_FIRE_WATCH_AURA, 'Fire Watch', 'Fire Watch placeholder.',
    notes='Classless enchants W5, Fire Watch: the slotted enchant aura.',
)
