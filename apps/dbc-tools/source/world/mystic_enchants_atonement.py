"""
Classless enchants P1, Atonement: the spells (`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`).
Ids, numbers and definitions: `lib/mystic_enchants_p1/atonement.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_p1 import atonement as P

atonement_226380 = kit.enchant_aura(
    P.SPELL_ATONEMENT_AURA, 'Atonement', 'Atonement placeholder.',
    notes='Classless enchants P1, Atonement: the slotted enchant aura (hidden, never saved).',
)
