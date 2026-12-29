"""
Classless enchants W9, Disciple of the Tides: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Disciple of the Tides
(Restoration Shaman)). Ids, numbers and definitions: `lib/mystic_enchants_w9/disciple_of_the_tides.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_disciple_of_the_tides.cpp`.

- 227940: the hidden aura of the slotted enchant. EFFECT_0 DUMMY = the absorb in percent of the heal, EFFECT_1 DUMMY
  = the percent when all of it was overhealing. Its `spell_proc` row is the heal of Lesser Healing Wave's family bit;
  the script keeps Tidal Shield.
- 227941 Blessed Waves (taught, shaman tab Restoration): the channel, in the shape of Penance's heal half 47757, with
  its bolt at once. The ticks are a PERIODIC_DUMMY: a trigger effect would aim the bolt at the caster, since only target
  45 chains.
- 227942 Blessed Waves: one bolt. Family 11 without a class bit: no Chain Heal, so nothing about Chain Heal or Riptide
  sees it. NOT_A_PROC as Penance's bolt: it sets off procs though it is a triggered cast.
- 227943 Tidal Shield (taught, counts as Lesser Healing Wave 8004): its frame and family bit, bound to its talent
  script. Needs a stack of Tidal Swell (CasterAuraSpell) and spends one in its own script: a `spell_proc` spend on the
  shared family bit would let Lesser Healing Wave spend one.
- 227944 Tidal Shield: the absorb. The script sets the amount.
- 227945 Tidal Swell: the stacks, up to 5, 30 sec.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w9 import disciple_of_the_tides as P

FAMILY_SHAMAN = 11
LESSER_HEALING_WAVE_D0 = 0x00000080
TOOLTIP_HEALING_WAVES = 1220            # source/classes/shaman/shaman_resto_tooltips.py shaman_waves_1220
TARGET_UNIT_TARGET_CHAINHEAL_ALLY = 45
ALL_SCHOOLS = 127
MAX_LEVEL = 80
GCD_CATEGORY, GCD_MS = 133, 1500

ATTR0_NOT_SHAPESHIFTED = 0x10000        # Lesser Healing Wave's
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_NOT_A_PROC = 0x200

# Penance's heal half 47757.
ATTR0_CHANNEL = 536936704
ATTR1_CHANNEL = 335561924
ATTR4_CHANNEL = 134217728
ATTR5_CHANNEL = 0x2000 | 0x200          # haste affects the periodic; one bolt at once
CHANNEL_INTERRUPT_FLAGS = 31756

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x4000
PROC_SPELL_TYPE_HEAL = 0x2
PROC_SPELL_PHASE_HIT = 0x2

VISUAL_CHANNEL = 10980                  # Penance: holy hands while channeling
VISUAL_CHAIN_HEAL = 3659
VISUAL_HEALING_WAVE = 58
VISUAL_WATER_SHIELD = 7358

tidal_swell_227945 = spell(
    id=P.SPELL_TIDAL_SWELL, name='Tidal Swell', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.SWELL_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)],
    spell_icon_id=P.ICON_TIDAL_SWELL,
    notes='Classless enchants W9, Disciple of the Tides: the stacks Tidal Shield needs (its CasterAuraSpell) and '
          'spends. Up to 5 (CumulativeAura), refreshed by every bolt of Blessed Waves. Goes with the enchant aura.',
    raw_overrides=kit_raw('Allows a Tidal Shield.', 'Tidal Shield can be used. Each one spends a stack.', instant=True,
                          AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
                          CumulativeAura=P.SWELL_MAX),
)
custom_attr(tidal_swell_227945, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

blessed_waves_bolt_227942 = spell(
    id=P.SPELL_BLESSED_WAVES_BOLT, name='Blessed Waves', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
    effects=[Effect(type=EffectType.HEAL, sp_potency=P.WAVES_POTENCY, potency_kind='heal',
                    implicit_target_a=TARGET_UNIT_TARGET_CHAINHEAL_ALLY, chain_targets=1 + P.WAVES_JUMPS)],
    spell_icon_id=P.ICON_BLESSED_WAVES,
    notes='Classless enchants W9, Disciple of the Tides: one bolt of Blessed Waves 227941, 40% spell power [start], '
          'cast by the channel\'s script. The engine picks the jumps as for Chain Heal. Family 11 with an empty class '
          'mask: no Chain Heal talent and no Riptide rule.',
    raw_overrides=kit_raw(
        f'Heals the target for {{pot1}} and jumps to {P.WAVES_JUMPS} more injured allies.', instant=True,
        AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_NOT_A_PROC, DefenseType=kit.DEFENSE_MAGIC,
        EffectChainAmplitude_1=(100 - P.WAVES_JUMP_LOSS_PCT) / 100, PreventionType=1, ProcChance=101,
        SpellClassSet=FAMILY_SHAMAN, SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_CHAIN_HEAL),
)

blessed_waves_227941 = spell(
    id=P.SPELL_BLESSED_WAVES, name='Blessed Waves', school=School.NATURE, attributes=ATTR0_CHANNEL, cast_time_ms=0,
    cooldown_ms=P.WAVES_COOLDOWN_S * 1000, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.WAVES_MANA_PCT,
    range_yards=float(P.RANGE_YARDS), duration_ms=P.WAVES_CHANNEL_S * 1000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY,
               apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=kit.TARGET_UNIT_CASTER,
               apply_aura=AuraType.PERIODIC_DUMMY, amplitude=P.WAVES_TICK_S * 1000),
    ],
    spell_icon_id=P.ICON_BLESSED_WAVES,
    notes='Classless enchants W9, Disciple of the Tides: taught while the enchant is on; cast only while clause 1 is '
          'usable (spell_custom_blessed_waves). Penance 47757\'s channel and flags, hasted, a bolt at once and then '
          'every second. Each tick casts 227942 on the ally and grants a stack of Tidal Swell. Class set 0, no '
          'original.',
    raw_overrides=kit_raw(
        f'Sends a wave of healing to a friendly target at once and every $t2 sec for $d, {P.WAVES_BOLTS} in all. Each '
        f'heals for {pot_text(blessed_waves_bolt_227942)} and jumps to {P.WAVES_JUMPS} more injured allies, healing '
        f'{P.WAVES_JUMP_LOSS_PCT}% less with each jump. Does not consume Riptide.\n\nEach wave grants you a stack of '
        f'Tidal Swell, up to {P.SWELL_MAX}.',
        instant=True, AttributesEx=ATTR1_CHANNEL, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx4=ATTR4_CHANNEL, AttributesEx5=ATTR5_CHANNEL, BaseLevel=P.SPELL_LEVEL, SpellLevel=P.SPELL_LEVEL,
        MaxLevel=MAX_LEVEL, ChannelInterruptFlags=CHANNEL_INTERRUPT_FLAGS, InterruptFlags=15, PreventionType=1,
        ProcChance=101, SpellVisualID_1=VISUAL_CHANNEL, StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(blessed_waves_227941, 'spell_custom_blessed_waves')

tidal_shield_absorb_227944 = spell(
    id=P.SPELL_TIDAL_SHIELD_ABSORB, name='Tidal Shield', school=School.NATURE, dispel=DispelType.MAGIC, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
    duration_ms=P.SHIELD_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=ALL_SCHOOLS,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY,
                    potency_excluded='percent-of-heal: the script sets the absorb to 50% of the Tidal Shield heal that '
                                     'left it (10% of a full overheal), which already carries the potency.')],
    spell_icon_id=P.ICON_TIDAL_SHIELD,
    notes='Classless enchants W9, Disciple of the Tides: the absorb of Tidal Shield 227943, cast by '
          'spell_custom_disciple_of_the_tides with the amount. A new one keeps the larger amount and starts the time '
          'again. Class set 0: no shield talent reads it.',
    raw_overrides=kit_raw('Absorbs damage for $d.', 'Absorbs damage.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                          AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
                          ProcChance=101, SpellVisualID_1=VISUAL_WATER_SHIELD),
)
custom_attr(tidal_shield_absorb_227944, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

tidal_shield_227943 = spell(
    id=P.SPELL_TIDAL_SHIELD, name='Tidal Shield', school=School.NATURE, attributes=ATTR0_NOT_SHAPESHIFTED,
    cast_time_ms=1500, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=15,
    range_yards=float(P.RANGE_YARDS),
    effects=[Effect(type=EffectType.HEAL, sp_potency=89.213, potency_kind='heal',
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=P.ICON_TIDAL_SHIELD,
    notes='Classless enchants W9, Disciple of the Tides: taught while the enchant is on; cast only while clause 2 is '
          'usable and a stack of Tidal Swell is up (CasterAuraSpell). Lesser Healing Wave 8004 (counts as it: '
          'OriginalOf) with the same family, class bit, cost, cast time, potency and tooltip variables SDV 1220; a lib '
          'test keeps them equal. Bound to its talent script spell_sha_resto_healing_wave (Undulation, Tidal Waves, '
          'Tidal Force, Tidal Mastery; the Blood Arrow ruling). The absorb is a spell of its own, from the '
          'enchant\'s aura.',
    raw_overrides=kit_raw(
        'Heals a friendly target for {pot1*mult} and shields it, absorbing damage equal to '
        f'${P.SPELL_DISCIPLE_OF_THE_TIDES_AURA}s1% of the heal for ${P.SPELL_TIDAL_SHIELD_ABSORB}d, or '
        f'${P.SPELL_DISCIPLE_OF_THE_TIDES_AURA}s2% if all of the heal was overhealing.\n\nSpends a stack of Tidal '
        'Swell, granted by Blessed Waves.\n\nCounts as Lesser Healing Wave.',
        AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS, BaseLevel=P.SPELL_LEVEL, SpellLevel=P.SPELL_LEVEL,
        CasterAuraSpell=P.SPELL_TIDAL_SWELL, DefenseType=kit.DEFENSE_MAGIC, InterruptFlags=15, PreventionType=1,
        ProcChance=101, SpellClassSet=FAMILY_SHAMAN, SpellClassMask_1=LESSER_HEALING_WAVE_D0,
        SpellDescriptionVariableID=TOOLTIP_HEALING_WAVES, SpellVisualID_1=VISUAL_HEALING_WAVE,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(tidal_shield_227943, 'spell_sha_resto_healing_wave', 'spell_custom_tidal_shield')

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_SHAMAN_RESTORATION)

disciple_of_the_tides_227940 = kit.enchant_aura(
    P.SPELL_DISCIPLE_OF_THE_TIDES_AURA, 'Disciple of the Tides',
    f'Teaches you Blessed Waves, a channel that sends {P.WAVES_BOLTS} jumping waves of healing to an ally and grants a '
    'stack of Tidal Swell with each, and Tidal Shield, which spends a stack, heals an ally and shields it for $s1% of '
    'the heal, or for $s2% if all of it was overhealing.',
    effects=[kit.self_aura(AuraType.DUMMY, P.SHIELD_PCT), kit.self_aura(AuraType.DUMMY, P.SHIELD_OVERHEAL_PCT)],
    icon=P.ICON, school=School.NATURE, ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, ProcChance=100,
    notes='Classless enchants W9, Disciple of the Tides: the slotted enchant aura (hidden, never saved). EFFECT_0 and '
          'EFFECT_1 are the absorb percents, read by spell_custom_disciple_of_the_tides, whose proc is Tidal Shield\'s '
          'heal. Its removal takes the stacks away.',
)
# At the hit: only there the full heal and what of it landed are both known.
procs_on(disciple_of_the_tides_227940, proc_flags=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=FAMILY_SHAMAN,
         family_mask=(LESSER_HEALING_WAVE_D0, 0, 0), spell_type_mask=PROC_SPELL_TYPE_HEAL,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(disciple_of_the_tides_227940, 'spell_custom_disciple_of_the_tides')
