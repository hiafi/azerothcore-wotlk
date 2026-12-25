"""
Classless enchants W1, Lingering Chaos (the Chaos Bolt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Chaos Bolt)). Ids, numbers and
definitions: `lib/mystic_enchants_w1/amp_chaos_bolt.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_chaos_bolt.cpp`.

- 226930: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import amp_chaos_bolt as P

amp_chaos_bolt_226930 = kit.enchant_aura(
    P.SPELL_AMP_CHAOS_BOLT_AURA, 'Lingering Chaos', 'Lingering Chaos placeholder.',
    notes='Classless enchants W1, Lingering Chaos: the slotted enchant aura.',
)
