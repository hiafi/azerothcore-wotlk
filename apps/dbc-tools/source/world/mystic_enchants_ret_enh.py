"""
Classless enchants W6, Storm Crusader (Retribution x Enhancement) (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Retribution x Enhancement (epic)). Ids,
numbers and definitions: `lib/mystic_enchants_w6/ret_enh.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_ret_enh.cpp`.

- 227530: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w6 import ret_enh as P

ret_enh_227530 = kit.enchant_aura(
    P.SPELL_RET_ENH_AURA, 'Storm Crusader', 'Storm Crusader placeholder.',
    notes='Classless enchants W6, Storm Crusader: the slotted enchant aura.',
)
