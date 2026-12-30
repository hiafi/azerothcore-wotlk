"""
Classless enchants W10, Champion of Justice: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Champion of Justice (Retribution
healer)). Ids, numbers and definitions: `lib/mystic_enchants_w10/champion_of_justice.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_champion_of_justice.cpp`.

- 228220: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w10 import champion_of_justice as P

champion_of_justice_228220 = kit.enchant_aura(
    P.SPELL_CHAMPION_OF_JUSTICE_AURA, 'Champion of Justice', 'Champion of Justice placeholder.', icon=P.ICON,
    notes='Classless enchants W10, Champion of Justice: the slotted enchant aura.',
)
