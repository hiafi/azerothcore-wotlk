"""
Classless enchants W3, Forked Bolt (the Lightning Bolt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3c (Lightning Bolt)). Ids, numbers and
definitions: `lib/mystic_enchants_w3/amp_lightning_bolt.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_lightning_bolt.cpp`.

- 227010: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import amp_lightning_bolt as P

amp_lightning_bolt_227010 = kit.enchant_aura(
    P.SPELL_AMP_LIGHTNING_BOLT_AURA, 'Forked Bolt', 'Forked Bolt placeholder.',
    notes='Classless enchants W3, Forked Bolt: the slotted enchant aura.',
)
