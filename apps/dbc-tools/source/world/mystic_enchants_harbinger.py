"""
Classless enchants P1, Harbinger of Pestilence: the spells
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). Ids, numbers and definitions:
`lib/mystic_enchants_p1/harbinger.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_p1 import harbinger as P

harbinger_226340 = kit.enchant_aura(
    P.SPELL_HARBINGER_AURA, 'Harbinger of Pestilence', 'Harbinger of Pestilence placeholder.',
    notes='Classless enchants P1, Harbinger of Pestilence: the slotted enchant aura (hidden, never saved).',
)
