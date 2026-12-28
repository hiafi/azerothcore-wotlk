"""
Classless enchants W6, Molten Earth (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Molten Earth (epic)). Ids, numbers and
definitions: `lib/mystic_enchants_w6/molten_earth.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_molten_earth.cpp`.

- 227510: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import molten_earth as P

molten_earth_227510 = kit.enchant_aura(
    P.SPELL_MOLTEN_EARTH_AURA, 'Molten Earth', 'Molten Earth placeholder.',
    notes='Classless enchants W6, Molten Earth: the slotted enchant aura.',
)
