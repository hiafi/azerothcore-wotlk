"""
Classless enchants W8, Dark Surgeon: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Dark Surgeon (Assassination x
Holy Priest)). Ids, numbers and definitions: `lib/mystic_enchants_w8/dark_surgeon.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_dark_surgeon.cpp`.

- 227860: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w8 import dark_surgeon as P

dark_surgeon_227860 = kit.enchant_aura(
    P.SPELL_DARK_SURGEON_AURA, 'Dark Surgeon', 'Dark Surgeon placeholder.', icon=P.ICON,
    notes='Classless enchants W8, Dark Surgeon: the slotted enchant aura.',
)
