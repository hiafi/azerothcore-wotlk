"""
Classless enchants W11, Curse of Arugal: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Curse of Arugal (Cat x Shadow
priest)). Ids, numbers and definitions: `lib/mystic_enchants_w11/curse_of_arugal.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_curse_of_arugal.cpp`.

- 228280: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w11 import curse_of_arugal as P

curse_of_arugal_228280 = kit.enchant_aura(
    P.SPELL_CURSE_OF_ARUGAL_AURA, 'Curse of Arugal', 'Curse of Arugal placeholder.', icon=P.ICON,
    notes='Classless enchants W11, Curse of Arugal: the slotted enchant aura.',
)
