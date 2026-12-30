"""
Classless enchants W10, Forbidden Technique: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Forbidden Technique (Subtlety x
hunter shots)). Ids, numbers and definitions: `lib/mystic_enchants_w10/forbidden_technique.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_forbidden_technique.cpp`.

- 228200: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w10 import forbidden_technique as P

forbidden_technique_228200 = kit.enchant_aura(
    P.SPELL_FORBIDDEN_TECHNIQUE_AURA, 'Forbidden Technique', 'Forbidden Technique placeholder.', icon=P.ICON,
    notes='Classless enchants W10, Forbidden Technique: the slotted enchant aura.',
)
