"""
Classless enchants W1, Relentless Shadow (the Shadow Bolt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Shadow Bolt)). Ids, numbers and
definitions: `lib/mystic_enchants_w1/amp_shadow_bolt.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_shadow_bolt.cpp`.

- 226900: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w1 import amp_shadow_bolt as P

amp_shadow_bolt_226900 = kit.enchant_aura(
    P.SPELL_AMP_SHADOW_BOLT_AURA, 'Relentless Shadow', 'Relentless Shadow placeholder.',
    notes='Classless enchants W1, Relentless Shadow: the slotted enchant aura.',
)
