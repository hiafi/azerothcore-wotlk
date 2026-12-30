"""
Classless enchants W11, Serpent Form: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Serpent Form (Cat x
Assassination)). Ids, numbers and definitions: `lib/mystic_enchants_w11/serpent_form.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_serpent_form.cpp`.

- 228260: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w11 import serpent_form as P

serpent_form_228260 = kit.enchant_aura(
    P.SPELL_SERPENT_FORM_AURA, 'Serpent Form', 'Serpent Form placeholder.', icon=P.ICON,
    notes='Classless enchants W11, Serpent Form: the slotted enchant aura.',
)
