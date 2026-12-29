"""
Classless enchants W8, Grove Ranger: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Grove Ranger (Hunter x
Restoration Druid)). Ids, numbers and definitions: `lib/mystic_enchants_w8/grove_ranger.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_grove_ranger.cpp`.

- 227840: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w8 import grove_ranger as P

grove_ranger_227840 = kit.enchant_aura(
    P.SPELL_GROVE_RANGER_AURA, 'Grove Ranger', 'Grove Ranger placeholder.', icon=P.ICON,
    notes='Classless enchants W8, Grove Ranger: the slotted enchant aura.',
)
