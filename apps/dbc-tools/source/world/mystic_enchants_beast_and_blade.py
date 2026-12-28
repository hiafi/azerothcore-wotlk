"""
Classless enchants W5, Beast and Blade: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 5, Beast and Blade). Ids, numbers and definitions: `lib/mystic_enchants_w5/beast_and_blade.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_beast_and_blade.cpp`.

- 227290: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w5 import beast_and_blade as P

beast_and_blade_227290 = kit.enchant_aura(
    P.SPELL_BEAST_AND_BLADE_AURA, 'Beast and Blade', 'Beast and Blade placeholder.',
    notes='Classless enchants W5, Beast and Blade: the slotted enchant aura.',
)
