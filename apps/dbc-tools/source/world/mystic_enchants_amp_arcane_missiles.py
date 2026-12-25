"""
Classless enchants W1, Focused Barrage (the Arcane Missiles amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Arcane Missiles)). Ids, numbers and
definitions: `lib/mystic_enchants_w1/amp_arcane_missiles.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_arcane_missiles.cpp`.

- 226910: the hidden aura of the slotted enchant. Its script removes the stacks when the enchant goes.
- 226911 Focused Barrage: the visible stacks, +10% crit chance each on the Arcane Missile class bit (family 3, dword 0
  0x200000). The channel script on Arcane Missiles 5143 and Shadow Missiles 226321 sets the stacks to the number of
  missiles the channel already fired, right before each missile launches (its crit is rolled at launch), and removes
  them when a channel starts and ends.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w1 import amp_arcane_missiles as P

FAMILY_MAGE = 3
# SpellClassMask_1 (dword 0): every Arcane Missile missile, Shadow Missile 226322 included, and nothing else (Spell.dbc
# and spell_dbc scan: 7268, 7269, 7270, 8418, 8419, 10273, 10274, 25346, 27076, 31751, 32224, 38700, 38703, 42844,
# 42845, 226322). The channels 5143 / 226321 carry 0x800, not this bit.
ARCANE_MISSILE_MASK = 0x200000
BUFF_TEXT = ('Critical strike chance of your Arcane Missiles increased by $s1% per stack for the rest of this '
             'channel.')

amp_arcane_missiles_226910 = kit.enchant_aura(
    P.SPELL_AMP_ARCANE_MISSILES_AURA, 'Focused Barrage',
    P.focused_barrage_text(f'${P.SPELL_AMP_ARCANE_MISSILES_BUFF}s1'), icon=P.ICON, school=School.ARCANE,
    notes='Classless enchants W1, Focused Barrage: the slotted enchant aura (hidden, never saved). Its script removes '
          'the stacks when the enchant goes.',
)
scripted_by(amp_arcane_missiles_226910, 'spell_custom_amp_arcane_missiles_enchant')

amp_arcane_missiles_buff_226911 = spell(
    id=P.SPELL_AMP_ARCANE_MISSILES_BUFF, name='Focused Barrage', school=School.ARCANE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.BUFF_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.ADD_FLAT_MODIFIER, P.CRIT_PCT_PER_MISSILE,
                           misc_value=int(SpellModOp.CRITICAL_CHANCE))],
    spell_icon_id=P.ICON,
    notes=f'Classless enchants W1, Focused Barrage: the stacks, up to {P.MAX_STACKS}, one per missile the channel '
          'already fired. SPELLMOD_CRITICAL_CHANCE flat +10 per stack on the Arcane Missile bit (family 3, '
          'EffectSpellClassMaskA_1 0x200000), so only missiles gain it. Visible, never saved, gone on death and with '
          'the channel.',
    raw_overrides=kit_raw(BUFF_TEXT, BUFF_TEXT, instant=True,
                          CumulativeAura=P.MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellClassSet=FAMILY_MAGE,
                          EffectSpellClassMaskA_1=ARCANE_MISSILE_MASK),
)
custom_attr(amp_arcane_missiles_buff_226911, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

for _channel in P.CHANNELS:
    scripted_by(_channel, 'spell_custom_amp_arcane_missiles_channel')
