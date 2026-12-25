"""
Classless enchants W1, Focused Barrage (the Arcane Missiles amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Arcane Missiles)). Ids, numbers and
definitions: `lib/mystic_enchants_w1/amp_arcane_missiles.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_arcane_missiles.cpp`.

- 226910: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import amp_arcane_missiles as P

amp_arcane_missiles_226910 = kit.enchant_aura(
    P.SPELL_AMP_ARCANE_MISSILES_AURA, 'Focused Barrage', 'Focused Barrage placeholder.',
    notes='Classless enchants W1, Focused Barrage: the slotted enchant aura.',
)
