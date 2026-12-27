"""
Classless enchants W4, Warrior's Edge: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Warrior's Edge). Ids, numbers
and definitions: `lib/mystic_enchants_w4/warriors_edge.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_warriors_edge.cpp`.

- 227090: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.mystic_enchants_w4 import warriors_edge as P

warriors_edge_227090 = kit.enchant_aura(
    P.SPELL_WARRIORS_EDGE_AURA, "Warrior's Edge", P.BUILDER_TEXT, icon=P.ICON_ENCHANT, school=School.NORMAL,
    notes="Classless enchants W4, Warrior's Edge: the slotted enchant aura.",
)
