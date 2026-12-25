"""
Classless enchants W1, Lingering Chaos (the Chaos Bolt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3, row 4). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_chaos_bolt.py`. Shared pieces: `lib/mystic_enchants_kit.py`.

- 226930: the hidden aura of the slotted enchant. It needs no script: `ApplyChaoticBurn`
  (`src/server/scripts/Spells/spell_warlock_destruction.cpp`) asks for the clause and calls
  `MysticEnchants::AmpChaosBolt` (`src/server/game/Entities/Player/EnchantAmpChaosBolt.cpp`).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.mystic_enchants_w1 import amp_chaos_bolt as P

amp_chaos_bolt_226930 = kit.enchant_aura(
    P.SPELL_AMP_CHAOS_BOLT_AURA, 'Lingering Chaos', P.TEXT, icon=P.ICON, school=School.FIRE,
    notes='Classless enchants W1, Lingering Chaos: the slotted enchant aura (hidden, never saved). No script: '
          'ApplyChaoticBurn reads the clause.',
)
