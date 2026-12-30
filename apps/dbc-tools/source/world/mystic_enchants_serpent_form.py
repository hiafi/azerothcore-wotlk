"""
Classless enchants W11, Serpent Form: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Serpent Form (Cat x
Assassination)). Ids, numbers and definitions: `lib/mystic_enchants_w11/serpent_form.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_serpent_form.cpp`.

- 228260: the hidden aura of the slotted enchant.
- 228261: Serpent Form, taught: Cat Form with the look of a serpent (`kit.cat_form`).
"""

from lib import mystic_enchants_kit as kit
from lib.mystic_enchants_w11 import serpent_form as P

serpent_form_228260 = kit.enchant_aura(
    P.SPELL_SERPENT_FORM_AURA, 'Serpent Form', 'Serpent Form placeholder.', icon=P.ICON,
    notes='Classless enchants W11, Serpent Form: the slotted enchant aura.',
)
kit.form_gate(serpent_form_228260)

serpent_form_228261 = kit.cat_form(
    P.SPELL_SERPENT_FORM, 'Serpent Form', kit.NPC_SERPENT_LOOK, icon=P.ICON,
    text='Shapeshift into Serpent Form, increasing melee attack power by $3025s1 plus Agility. Also protects you from '
         'Polymorph effects and frees you from movement impairing effects. All Cat Form abilities can be used in it.'
         '\n\nCounts as Cat Form.',
    aura_text='Immune to Polymorph effects. Melee attack power increased by $3025s1 plus Agility.',
    notes='Classless enchants W11, Serpent Form: taught while the enchant is on, cast only while its clause is '
          'usable.',
)

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_DRUID_FERAL)
