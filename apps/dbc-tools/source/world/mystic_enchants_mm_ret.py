"""
Classless enchants W5, Marked for Judgement (working name) (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Marksmanship x Retribution (epic)).
Ids, numbers and definitions: `lib/mystic_enchants_w5/mm_ret.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_mm_ret.cpp`.

- 227330: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w5 import mm_ret as P

mm_ret_227330 = kit.enchant_aura(
    P.SPELL_MM_RET_AURA, 'Marked for Judgement', 'Marked for Judgement placeholder.',
    notes='Classless enchants W5, Marked for Judgement: the slotted enchant aura.',
)
