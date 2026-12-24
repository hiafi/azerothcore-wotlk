"""
Classless enchants P1, Ice Lash: the spells (`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`).
Ids, numbers and definitions: `lib/mystic_enchants_p1/ice_lash.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_p1 import ice_lash as P

ice_lash_226360 = kit.enchant_aura(
    P.SPELL_ICE_LASH_AURA, 'Ice Lash', 'Ice Lash placeholder.',
    notes='Classless enchants P1, Ice Lash: the slotted enchant aura (hidden, never saved).',
)
