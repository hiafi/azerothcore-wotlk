"""
Classless enchants W3, Hydromancer: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Hydromancer). Ids, numbers and definitions: `lib/mystic_enchants_w3/hydromancer.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_hydromancer.cpp`.

- 226760: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import hydromancer as P

hydromancer_226760 = kit.enchant_aura(
    P.SPELL_HYDROMANCER_AURA, 'Hydromancer', 'Hydromancer placeholder.',
    notes='Classless enchants W3, Hydromancer: the slotted enchant aura.',
)
