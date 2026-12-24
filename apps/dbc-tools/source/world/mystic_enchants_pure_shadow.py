"""
Classless enchants P1, Pure Shadow and its three amplifiers: the spells
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). Ids, numbers and definitions:
`lib/mystic_enchants_p1/pure_shadow.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_p1 import pure_shadow as P

pure_shadow_226220 = kit.enchant_aura(
    P.SPELL_PURE_SHADOW_AURA, 'Pure Shadow', 'Pure Shadow placeholder.',
    notes='Classless enchants P1, Pure Shadow: the slotted enchant aura (hidden, never saved).',
)

deepening_shadow_226240 = kit.enchant_aura(
    P.SPELL_DEEPENING_SHADOW_AURA, 'Deepening Shadow', 'Deepening Shadow placeholder.',
    notes='Classless enchants P1, Deepening Shadow: the slotted enchant aura (hidden, never saved).',
)

piercing_shadow_226260 = kit.enchant_aura(
    P.SPELL_PIERCING_SHADOW_AURA, 'Piercing Shadow', 'Piercing Shadow placeholder.',
    notes='Classless enchants P1, Piercing Shadow: the slotted enchant aura (hidden, never saved).',
)

quickened_fury_226280 = kit.enchant_aura(
    P.SPELL_QUICKENED_FURY_AURA, 'Quickened Fury', 'Quickened Fury placeholder.',
    notes='Classless enchants P1, Quickened Fury: the slotted enchant aura (hidden, never saved).',
)
