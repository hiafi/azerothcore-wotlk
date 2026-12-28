"""
Classless enchants W6, Elemental Assassin: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Elemental Assassin). Ids,
numbers and definitions: `lib/mystic_enchants_w6/elemental_assassin.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_elemental_assassin.cpp`.

- 227370: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import elemental_assassin as P

elemental_assassin_227370 = kit.enchant_aura(
    P.SPELL_ELEMENTAL_ASSASSIN_AURA, 'Elemental Assassin', 'Elemental Assassin placeholder.',
    notes='Classless enchants W6, Elemental Assassin: the slotted enchant aura.',
)
