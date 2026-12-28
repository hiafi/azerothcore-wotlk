"""
Classless enchants W6, Lava Sweep (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Lava Sweep (epic)). Ids, numbers and
definitions: `lib/mystic_enchants_w6/lava_sweep.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_lava_sweep.cpp`.

- 227470: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import lava_sweep as P

lava_sweep_227470 = kit.enchant_aura(
    P.SPELL_LAVA_SWEEP_AURA, 'Lava Sweep', 'Lava Sweep placeholder.',
    notes='Classless enchants W6, Lava Sweep: the slotted enchant aura.',
)
