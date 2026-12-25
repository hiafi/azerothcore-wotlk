"""
Classless enchants W1, Frost Bomb: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 5). Ids, numbers and definitions: `lib/mystic_enchants_w1/frost_bomb.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_frost_bomb.cpp`.

- 226540: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import frost_bomb as P

frost_bomb_226540 = kit.enchant_aura(
    P.SPELL_FROST_BOMB_AURA, 'Frost Bomb', 'Frost Bomb placeholder.',
    notes='Classless enchants W1, Frost Bomb: the slotted enchant aura.',
)
