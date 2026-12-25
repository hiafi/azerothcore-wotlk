"""
Classless enchants W1, Relentless Shadow (the Shadow Bolt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3, row 1). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_shadow_bolt.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_shadow_bolt.cpp`.

- 226900: the hidden aura of the slotted enchant. Its removal takes the stacks away.
- 226901 Relentless Shadow: the visible stacks (up to 5, 30 sec, each Shadow Bolt renews them). The target they
  belong to is kept by the script.
- Shadow Bolt 686 gets a script: the bonus at the hit, then the stack.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w1 import amp_shadow_bolt as P

amp_shadow_bolt_226900 = kit.enchant_aura(
    P.SPELL_AMP_SHADOW_BOLT_AURA, 'Relentless Shadow', P.TEXT, icon=P.ICON,
    notes='Classless enchants W1, Relentless Shadow: the slotted enchant aura (hidden, never saved). Its removal '
          'takes the stacks away (spell_enchant_amp_shadow_bolt_aura).',
)
scripted_by(amp_shadow_bolt_226900, 'spell_enchant_amp_shadow_bolt_aura')

amp_shadow_bolt_buff_226901 = spell(
    id=P.SPELL_AMP_SHADOW_BOLT_BUFF, name='Relentless Shadow', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.BUFF_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.PCT_PER_STACK)],
    spell_icon_id=P.ICON,
    notes='Classless enchants W1, Relentless Shadow: the stacks, one per Shadow Bolt in a row on one target. The next '
          'Shadow Bolt on that target deals 5% more per stack. A DUMMY: the script reads the stack count, the amount '
          'is only for the tooltip. Not saved, removed by death and with the enchant aura.',
    raw_overrides=kit_raw(
        'Your next Shadow Bolt on the same target deals $s1% more damage per stack.',
        'Your next Shadow Bolt on the same target deals $s1% more damage per stack.', instant=True,
        CumulativeAura=P.MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(amp_shadow_bolt_buff_226901, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

scripted_by(P.SHADOW_BOLT, 'spell_enchant_amp_shadow_bolt')
