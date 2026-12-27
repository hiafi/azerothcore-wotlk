"""
Classless enchants W4, Dragon Warrior: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 4, Dragon Warrior). Ids, numbers and definitions: `lib/mystic_enchants_w4/dragon_warrior.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_dragon_warrior.cpp`.

- 227110: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w4 import dragon_warrior as P

dragon_warrior_227110 = kit.enchant_aura(
    P.SPELL_DRAGON_WARRIOR_AURA, 'Dragon Warrior', 'Dragon Warrior placeholder.',
    notes='Classless enchants W4, Dragon Warrior: the slotted enchant aura.',
)
