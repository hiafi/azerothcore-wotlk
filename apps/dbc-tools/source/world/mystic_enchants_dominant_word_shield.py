"""
Classless enchants W8, Dominant Word: Shield: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Dominant Word: Shield (priest
epic)). Ids, numbers and definitions: `lib/mystic_enchants_w8/dominant_word_shield.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_dominant_word_shield.cpp`.

- 227900: the hidden aura of the slotted enchant. EFFECT_0 is the percent of the normal absorb, EFFECT_1 the health the
  target must be below, EFFECT_2 the percent of Rapture's normal mana. spell_priest.cpp reads them through
  `MysticEnchants::DominantWordShield` (Absorb, RaptureMana).
- Power Word: Shield 17: a second script pair, for the 5 sec and the shorter cooldown.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, School
from lib.dsl.registry import scripted_by
from lib.mystic_enchants_w8 import dominant_word_shield as P

dominant_word_shield_227900 = kit.enchant_aura(
    P.SPELL_DOMINANT_WORD_SHIELD_AURA, 'Dominant Word: Shield', f'{P.shield_text("$s1", "$s2")} {P.RAPTURE_TEXT}',
    effects=[kit.self_aura(AuraType.DUMMY, P.ABSORB_PCT), kit.self_aura(AuraType.DUMMY, P.BELOW_HEALTH_PCT),
             kit.self_aura(AuraType.DUMMY, P.RAPTURE_MANA_PCT)],
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W8, Dominant Word: Shield: the slotted enchant aura (hidden, never saved). EFFECT_0: '
          'Power Word: Shield absorbs 250% on a target below EFFECT_1 (75%) health. EFFECT_2: Rapture restores 200% of '
          'its mana. The 5 sec and the 1 sec cooldown cut are in EnchantDominantWordShield.h.',
)
scripted_by(P.POWER_WORD_SHIELD, 'spell_custom_dominant_word_shield')
