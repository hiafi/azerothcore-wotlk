"""
Classless enchants W7, Carnage Incarnate: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-
MAPPING.md` section 4, Carnage Incarnate (Bear x Arms)). Ids, numbers and definitions:
`lib/mystic_enchants_w7/carnage_incarnate.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_carnage_incarnate.cpp`.

- 227760: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w7 import carnage_incarnate as P

carnage_incarnate_227760 = kit.enchant_aura(
    P.SPELL_CARNAGE_INCARNATE_AURA, 'Carnage Incarnate', 'Carnage Incarnate placeholder.', icon=P.ICON,
    notes='Classless enchants W7, Carnage Incarnate: the slotted enchant aura.',
)
