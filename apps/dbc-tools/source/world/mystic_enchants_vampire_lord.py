"""
Classless enchants W8, Vampire Lord: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Vampire Lord (Shadow casters x
Holy Paladin)). Ids, numbers and definitions: `lib/mystic_enchants_w8/vampire_lord.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_vampire_lord.cpp`.

- 227820: the hidden aura of the slotted enchant. EFFECT_0 DUMMY = the leech percent of a direct hit, EFFECT_1 = of
  damage over time and channels, EFFECT_2 = the Beacon's percent. Its `spell_proc` row lets every damage event with a
  Shadow school bit through; `EnchantVampireLord.h` RateOf decides which count.
- 227821: the leech in the combat log, never cast (`MysticEnchants::AllyHeal`).
- 227822 Beacon of Shadow, taught: a dummy aura on one ally (LIMIT_N), not the caster. Not Beacon of Light: no paladin
  family, no bit. Shadow Bolt 686 gets no script: the enchant aura's proc sees its hit.
- 227823: the Beacon's heal in the combat log, never cast.

No row carries a ShapeshiftExclude, so everything works in Shadowform.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w8 import vampire_lord as P

ATTR0_NOT_SHAPESHIFTED = 0x00010000         # as Shadow Bolt: Shadowform allows it, animal forms do not
ATTR1_EXCLUDE_CASTER = 0x00080000           # "Cannot be self-cast"
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
ATTR5_LIMIT_N = 0x00000020                  # one target per caster, as Beacon of Light
AURA_INTERRUPT_CHANGE_MAP = 0x00080000      # as Beacon of Light
DEFENSE_MAGIC, PREVENTION_SILENCE = 1, 1
GCD_CATEGORY, GCD_MS = 133, 1500

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
PROC_FLAG_DONE_PERIODIC = 0x00040000
PROC_FLAGS = PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_PERIODIC
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2          # Mind Flay's hit and Shadow Missile are triggered casts
SCHOOL_MASK_SHADOW = 0x20

vampire_lord_227820 = kit.enchant_aura(
    P.SPELL_VAMPIRE_LORD_AURA, 'Vampire Lord',
    f'{P.leech_text("$s1", "$s2")} With Beacon of Shadow on an ally, {P.beacon_text("$s3")}', icon=P.ICON,
    effects=[kit.self_aura(AuraType.DUMMY, P.LEECH_PCT), kit.self_aura(AuraType.DUMMY, P.LEECH_PERIODIC_PCT),
             kit.self_aura(AuraType.DUMMY, P.BEACON_PCT)],
    ProcTypeMask=PROC_FLAGS, ProcChance=100,
    notes='Classless enchants W8, Vampire Lord: the slotted enchant aura (hidden, never saved). EFFECT_0 to EFFECT_2 '
          'DUMMY = the percents of a direct hit, of periodic damage and of the Beacon, read by '
          'spell_custom_vampire_lord. Its removal takes the Beacon off.',
)
# Every family: the rule is the school and the damage class (decision 8a), tested in C++.
procs_on(vampire_lord_227820, proc_flags=PROC_FLAGS, school_mask=SCHOOL_MASK_SHADOW,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
scripted_by(vampire_lord_227820, 'spell_custom_vampire_lord')

vampire_lord_heal_227821 = kit.ally_heal(
    P.SPELL_VAMPIRE_LORD_HEAL, 'Vampire Lord', 'Healed by Shadow damage.', school=School.SHADOW, icon=P.ICON,
    notes='Classless enchants W8, Vampire Lord: the leech in the combat log. Never cast (AllyHeal).',
)

beacon_of_shadow_227822 = spell(
    id=P.SPELL_BEACON_OF_SHADOW, name='Beacon of Shadow', school=School.SHADOW, dispel=DispelType.MAGIC,
    attributes=ATTR0_NOT_SHAPESHIFTED, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=P.BEACON_MANA_PCT, range_yards=float(P.BEACON_RANGE_YARDS), duration_ms=P.BEACON_DURATION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=P.ICON_BEACON,
    notes='Classless enchants W8, Vampire Lord: taught while the enchant is on. A dummy on one ally (LIMIT_N, not the '
          'caster) that spell_custom_vampire_lord reads through the caster\'s single-target auras. Family 0. Cost, '
          'dispel type and map change as Beacon of Light; its look is Shadow Mend\'s.',
    raw_overrides=kit_raw(
        'Marks an ally as your Beacon of Shadow for $d. Your Shadow Bolt damage also heals the Beacon for '
        f'${P.SPELL_VAMPIRE_LORD_AURA}s3% of the damage while it is within {P.BEACON_HEAL_RANGE_YARDS} yards of you. '
        'Only one ally at a time can be your Beacon, and you cannot mark yourself.',
        "Healed by the caster's Shadow Bolt damage.",
        instant=True, AttributesEx=ATTR1_EXCLUDE_CASTER, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx5=ATTR5_LIMIT_N, AuraInterruptFlags=AURA_INTERRUPT_CHANGE_MAP, DefenseType=DEFENSE_MAGIC,
        PreventionType=PREVENTION_SILENCE, InterruptFlags=15, ProcChance=101, SpellVisualID_1=P.VISUAL_BEACON,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
custom_attr(beacon_of_shadow_227822, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

scripted_by(beacon_of_shadow_227822, 'spell_custom_beacon_of_shadow')

beacon_of_shadow_heal_227823 = kit.ally_heal(
    P.SPELL_BEACON_OF_SHADOW_HEAL, 'Beacon of Shadow', 'Healed by Shadow Bolt damage.', school=School.SHADOW,
    icon=P.ICON_BEACON,
    notes='Classless enchants W8, Vampire Lord: the Beacon\'s heal in the combat log. Never cast (AllyHeal).',
)

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_WARLOCK_AFFLICTION)
