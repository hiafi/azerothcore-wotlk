"""
Classless enchants P1, Disciple of Arugal: the spells
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). Ids, numbers and definitions:
`lib/mystic_enchants_p1/arugal.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_p1 import arugal as P

arugal_226320 = kit.enchant_aura(
    P.SPELL_ARUGAL_AURA, 'Disciple of Arugal', 'Disciple of Arugal placeholder.',
    notes='Classless enchants P1, Disciple of Arugal: the slotted enchant aura (hidden, never saved).',
)
