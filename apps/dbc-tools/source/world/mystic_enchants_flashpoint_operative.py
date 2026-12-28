"""
Classless enchants W5, Flashpoint Operative: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Flashpoint Operative). Ids,
numbers and definitions: `lib/mystic_enchants_w5/flashpoint_operative.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_flashpoint_operative.cpp`.

- 227230: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w5 import flashpoint_operative as P

flashpoint_operative_227230 = kit.enchant_aura(
    P.SPELL_FLASHPOINT_OPERATIVE_AURA, 'Flashpoint Operative', 'Flashpoint Operative placeholder.',
    notes='Classless enchants W5, Flashpoint Operative: the slotted enchant aura.',
)
