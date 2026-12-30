"""
Classless enchants W11, Thermal Void: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Thermal Void (Frost mage tank)).
Ids, numbers and definitions: `lib/mystic_enchants_w11/thermal_void.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_thermal_void.cpp`.

- 228320: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w11 import thermal_void as P

thermal_void_228320 = kit.enchant_aura(
    P.SPELL_THERMAL_VOID_AURA, 'Thermal Void', 'Thermal Void placeholder.', icon=P.ICON,
    notes='Classless enchants W11, Thermal Void: the slotted enchant aura.',
)
