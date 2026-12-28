"""
Classless enchants W6, Spell Shredder: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 6, Spell Shredder). Ids, numbers and definitions: `lib/mystic_enchants_w6/spell_shredder.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_spell_shredder.cpp`.

- 227430: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import spell_shredder as P

spell_shredder_227430 = kit.enchant_aura(
    P.SPELL_SPELL_SHREDDER_AURA, 'Spell Shredder', 'Spell Shredder placeholder.',
    notes='Classless enchants W6, Spell Shredder: the slotted enchant aura.',
)
