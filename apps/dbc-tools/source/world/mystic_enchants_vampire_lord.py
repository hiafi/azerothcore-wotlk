"""
Classless enchants W8, Vampire Lord: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Vampire Lord (Shadow casters x
Holy Paladin)). Ids, numbers and definitions: `lib/mystic_enchants_w8/vampire_lord.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_vampire_lord.cpp`.

- 227820: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w8 import vampire_lord as P

vampire_lord_227820 = kit.enchant_aura(
    P.SPELL_VAMPIRE_LORD_AURA, 'Vampire Lord', 'Vampire Lord placeholder.', icon=P.ICON,
    notes='Classless enchants W8, Vampire Lord: the slotted enchant aura.',
)
