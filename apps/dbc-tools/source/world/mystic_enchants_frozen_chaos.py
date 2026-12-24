"""
Classless enchants P1, Frozen Chaos: the spells (`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`).
Ids, numbers and definitions: `lib/mystic_enchants_p1/frozen_chaos.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_p1 import frozen_chaos as P

frozen_chaos_226300 = kit.enchant_aura(
    P.SPELL_FROZEN_CHAOS_AURA, 'Frozen Chaos', 'Frozen Chaos placeholder.',
    notes='Classless enchants P1, Frozen Chaos: the slotted enchant aura (hidden, never saved).',
)
