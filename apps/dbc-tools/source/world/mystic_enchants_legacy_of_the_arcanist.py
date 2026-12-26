"""
Classless enchants W3, Legacy of the Arcanist: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Legacy of the Arcanist). Ids, numbers
and definitions: `lib/mystic_enchants_w3/legacy_of_the_arcanist.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_legacy_of_the_arcanist.cpp`.

- 226880: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import legacy_of_the_arcanist as P

legacy_of_the_arcanist_226880 = kit.enchant_aura(
    P.SPELL_LEGACY_OF_THE_ARCANIST_AURA, 'Legacy of the Arcanist', 'Legacy of the Arcanist placeholder.',
    notes='Classless enchants W3, Legacy of the Arcanist: the slotted enchant aura.',
)
