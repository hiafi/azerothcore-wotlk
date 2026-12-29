"""
Classless enchants W9, Mending Tide: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Mending Tide (shaman epic)). Ids,
numbers and definitions: `lib/mystic_enchants_w9/mending_tide.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_mending_tide.cpp`.

- 228040: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w9 import mending_tide as P

mending_tide_228040 = kit.enchant_aura(
    P.SPELL_MENDING_TIDE_AURA, 'Mending Tide', 'Mending Tide placeholder.', icon=P.ICON,
    notes='Classless enchants W9, Mending Tide: the slotted enchant aura.',
)
