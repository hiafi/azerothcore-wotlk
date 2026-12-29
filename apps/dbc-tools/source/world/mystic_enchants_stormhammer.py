"""
Classless enchants W7, Stormhammer: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-
MAPPING.md` section 4, Stormhammer (Protection Warrior x shaman lightning)). Ids, numbers and definitions:
`lib/mystic_enchants_w7/stormhammer.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_stormhammer.cpp`.

- 227700: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w7 import stormhammer as P

stormhammer_227700 = kit.enchant_aura(
    P.SPELL_STORMHAMMER_AURA, 'Stormhammer', 'Stormhammer placeholder.', icon=P.ICON,
    notes='Classless enchants W7, Stormhammer: the slotted enchant aura.',
)
