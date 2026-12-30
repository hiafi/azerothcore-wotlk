"""
Classless enchants W11, Hoplite: the spells (`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md`
section 4, Hoplite (warrior with spear and shield)). Ids, numbers and definitions: `lib/mystic_enchants_w11/hoplite.py`.
Shared pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_hoplite.cpp`.

- 228300: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w11 import hoplite as P

hoplite_228300 = kit.enchant_aura(
    P.SPELL_HOPLITE_AURA, 'Hoplite', 'Hoplite placeholder.', icon=P.ICON,
    notes='Classless enchants W11, Hoplite: the slotted enchant aura.',
)
