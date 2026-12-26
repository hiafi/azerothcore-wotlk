"""
Classless enchants W2, Verdant Convergence: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Verdant Convergence). Ids, numbers and
definitions: `lib/mystic_enchants_w2/verdant_convergence.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_verdant_convergence.cpp`.

- 226620: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w2 import verdant_convergence as P

verdant_convergence_226620 = kit.enchant_aura(
    P.SPELL_VERDANT_CONVERGENCE_AURA, 'Verdant Convergence', 'Verdant Convergence placeholder.',
    notes='Classless enchants W2, Verdant Convergence: the slotted enchant aura.',
)
