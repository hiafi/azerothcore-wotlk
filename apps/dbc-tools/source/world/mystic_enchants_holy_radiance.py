"""
Classless enchants W8, Holy Radiance: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Holy Radiance (priest epic)).
Ids, numbers and definitions: `lib/mystic_enchants_w8/holy_radiance.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_holy_radiance.cpp`.

- 227880: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w8 import holy_radiance as P

holy_radiance_227880 = kit.enchant_aura(
    P.SPELL_HOLY_RADIANCE_AURA, 'Holy Radiance', 'Holy Radiance placeholder.', icon=P.ICON,
    notes='Classless enchants W8, Holy Radiance: the slotted enchant aura.',
)
