"""
Classless enchants W11, Curse of Arugal: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Curse of Arugal (Cat x Shadow
priest)). Ids, numbers and definitions: `lib/mystic_enchants_w11/curse_of_arugal.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_curse_of_arugal.cpp`.

- 228280: the hidden aura of the slotted enchant.
- 228281: Worgen Form, taught: Cat Form with the look of a worgen (`kit.cat_form`).
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w11 import curse_of_arugal as P

curse_of_arugal_228280 = kit.enchant_aura(
    P.SPELL_CURSE_OF_ARUGAL_AURA, 'Curse of Arugal', 'Curse of Arugal placeholder.', icon=P.ICON,
    notes='Classless enchants W11, Curse of Arugal: the slotted enchant aura.',
)
kit.form_gate(curse_of_arugal_228280)

worgen_form_228281 = kit.cat_form(
    P.SPELL_WORGEN_FORM, 'Worgen Form', kit.NPC_WORGEN_LOOK, icon=P.ICON,
    text='Shapeshift into Worgen Form, increasing melee attack power by $3025s1 plus Agility. Also protects you from '
         'Polymorph effects and frees you from movement impairing effects. All Cat Form abilities can be used in it.'
         '\n\nCounts as Cat Form.',
    aura_text='Immune to Polymorph effects. Melee attack power increased by $3025s1 plus Agility.',
    notes='Classless enchants W11, Curse of Arugal: taught while the enchant is on, cast only while its clause is '
          'usable.',
)

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_DRUID_FERAL)
