"""
Classless enchants W7, Corrupted Bear Form: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-
HEALER-MAPPING.md` section 4, Corrupted Bear Form (Bear x Affliction)). Ids, numbers and definitions:
`lib/mystic_enchants_w7/corrupted_bear_form.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_corrupted_bear_form.cpp`.

- 227740: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w7 import corrupted_bear_form as P

corrupted_bear_form_227740 = kit.enchant_aura(
    P.SPELL_CORRUPTED_BEAR_FORM_AURA, 'Corrupted Bear Form', 'Corrupted Bear Form placeholder.', icon=P.ICON,
    notes='Classless enchants W7, Corrupted Bear Form: the slotted enchant aura.',
)
