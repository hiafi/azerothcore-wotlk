"""
Classless enchants W5, Arcane Gunslinger: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Arcane Gunslinger). Ids,
numbers and definitions: `lib/mystic_enchants_w5/arcane_gunslinger.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_arcane_gunslinger.cpp`.

- 227210: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w5 import arcane_gunslinger as P

arcane_gunslinger_227210 = kit.enchant_aura(
    P.SPELL_ARCANE_GUNSLINGER_AURA, 'Arcane Gunslinger', 'Arcane Gunslinger placeholder.',
    notes='Classless enchants W5, Arcane Gunslinger: the slotted enchant aura.',
)
