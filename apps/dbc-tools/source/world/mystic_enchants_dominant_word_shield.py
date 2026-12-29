"""
Classless enchants W8, Dominant Word: Shield: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Dominant Word: Shield (priest
epic)). Ids, numbers and definitions: `lib/mystic_enchants_w8/dominant_word_shield.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_dominant_word_shield.cpp`.

- 227900: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w8 import dominant_word_shield as P

dominant_word_shield_227900 = kit.enchant_aura(
    P.SPELL_DOMINANT_WORD_SHIELD_AURA, 'Dominant Word: Shield', 'Dominant Word: Shield placeholder.', icon=P.ICON,
    notes='Classless enchants W8, Dominant Word: Shield: the slotted enchant aura.',
)
