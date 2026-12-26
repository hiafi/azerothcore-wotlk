"""
Classless enchants W3, Arcane Thunder Seer: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Arcane Thunder Seer). Ids, numbers and
definitions: `lib/mystic_enchants_w3/arcane_thunder_seer.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_arcane_thunder_seer.cpp`.

- 226740: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w3 import arcane_thunder_seer as P

arcane_thunder_seer_226740 = kit.enchant_aura(
    P.SPELL_ARCANE_THUNDER_SEER_AURA, 'Arcane Thunder Seer', 'Arcane Thunder Seer placeholder.',
    notes='Classless enchants W3, Arcane Thunder Seer: the slotted enchant aura.',
)
