"""
Classless enchants W7, Crimson Champion: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-
MAPPING.md` section 4, Crimson Champion (Protection Warrior or Protection Paladin x Power Word: Shield)). Ids, numbers
and definitions: `lib/mystic_enchants_w7/crimson_champion.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_crimson_champion.cpp`.

- 227720: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w7 import crimson_champion as P

crimson_champion_227720 = kit.enchant_aura(
    P.SPELL_CRIMSON_CHAMPION_AURA, 'Crimson Champion', 'Crimson Champion placeholder.', icon=P.ICON,
    notes='Classless enchants W7, Crimson Champion: the slotted enchant aura.',
)
