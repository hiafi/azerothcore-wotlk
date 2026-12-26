"""
Classless enchants W3, Demonic Persistence: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Demonic Persistence). Ids, numbers and
definitions: `lib/mystic_enchants_w3/demonic_persistence.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_demonic_persistence.cpp`.

- 226860: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import demonic_persistence as P

demonic_persistence_226860 = kit.enchant_aura(
    P.SPELL_DEMONIC_PERSISTENCE_AURA, 'Demonic Persistence', 'Demonic Persistence placeholder.',
    notes='Classless enchants W3, Demonic Persistence: the slotted enchant aura.',
)
