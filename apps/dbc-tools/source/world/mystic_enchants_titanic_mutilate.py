"""
Classless enchants W4, Titanic Mutilate (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Titanic Mutilate (epic)). Ids, numbers
and definitions: `lib/mystic_enchants_w4/titanic_mutilate.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_titanic_mutilate.cpp`.

- 227170: the hidden aura of the slotted enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w4 import titanic_mutilate as P

titanic_mutilate_227170 = kit.enchant_aura(
    P.SPELL_TITANIC_MUTILATE_AURA, 'Titanic Mutilate', 'Titanic Mutilate placeholder.',
    notes='Classless enchants W4, Titanic Mutilate: the slotted enchant aura.',
)
