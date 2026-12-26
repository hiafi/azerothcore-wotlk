"""
Classless enchants W3, Surging Echoes (stem echoing_light): the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Smite Priest x Elemental). Ids,
numbers and definitions: `lib/mystic_enchants_w3/echoing_light.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_echoing_light.cpp`.

- 226840: the hidden aura of the slotted enchant. No spell of its own: clause 1 casts the stock Surge of Light buff
  33151 from the overload script (EchoingLight::OnOverloadCopy), clause 2 adds Echo through Shaman::AddEcho from a
  second script on Smite 585.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.dsl.registry import scripted_by
from lib.mystic_enchants_w3 import echoing_light as P

echoing_light_226840 = kit.enchant_aura(
    P.SPELL_ECHOING_LIGHT_AURA, P.NAME, f'{P.CLAUSE_SURGE_TEXT} {P.CLAUSE_ECHO_TEXT}', icon=P.ICON,
    school=School.HOLY,
    notes='Classless enchants W3, Surging Echoes: the slotted enchant aura (hidden, never saved). Clause 1: '
          'spell_sha_ele_lightning_overload calls EchoingLight::OnOverloadCopy after each copy it casts; the clause '
          'rolls Surge of Light\'s own chance for the rank held. Clause 2: spell_custom_echoing_light_smite on Smite.',
)

# Smite: a third binding beside spell_pri_holy_word_engine and spell_pri_surge_of_light_consume. It records the buff
# at BeforeCast as the consume does, so the order of the two AfterCasts does not matter.
scripted_by(P.SMITE, 'spell_custom_echoing_light_smite')
