"""
Classless enchants W9, Overflow: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md`
section 4, Overflow (Restoration Druid x Restoration Shaman)). Ids, numbers and definitions:
`lib/mystic_enchants_w9/overflow.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_overflow.cpp`.

- 227980: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w9 import overflow as P

overflow_227980 = kit.enchant_aura(
    P.SPELL_OVERFLOW_AURA, 'Overflow', 'Overflow placeholder.', icon=P.ICON,
    notes='Classless enchants W9, Overflow: the slotted enchant aura.',
)
