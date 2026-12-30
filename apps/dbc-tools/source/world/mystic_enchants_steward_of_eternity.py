"""
Classless enchants W10, Steward of Eternity: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Steward of Eternity (Discipline x
Arcane Missiles)). Ids, numbers and definitions: `lib/mystic_enchants_w10/steward_of_eternity.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_steward_of_eternity.cpp`.

- 228240: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w10 import steward_of_eternity as P

steward_of_eternity_228240 = kit.enchant_aura(
    P.SPELL_STEWARD_OF_ETERNITY_AURA, 'Steward of Eternity', 'Steward of Eternity placeholder.', icon=P.ICON,
    notes='Classless enchants W10, Steward of Eternity: the slotted enchant aura.',
)
