"""
Classless enchants W8, Cauterizing Flames: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Cauterizing Flames (Holy Priest
x Fire Mage)). Ids, numbers and definitions: `lib/mystic_enchants_w8/cauterizing_flames.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_cauterizing_flames.cpp`.

- 227780: the hidden aura of the slotted enchant. EFFECT_0 and EFFECT_1 are the heal percents of Holy Fire and of
  Cauterizing Fire. Its proc row lets every Holy damage hit and tick through; the script picks by spell.
- 227781 Cauterizing Fire (taught, Priest Holy tab): the button. It hits nothing itself: its script casts 227782 on an
  enemy or 227783 on an ally, as Holy Shock and Penance do.
- 227784: the heals from damage in the combat log.

All of them have class set 0, so no Holy Fire, Fireball or Atonement rule and no class modifier reaches them; school
modifiers do.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w8 import cauterizing_flames as P

RADIANT = School.HOLY | School.FIRE
TARGET_UNIT_TARGET_ANY = 25
RANGE_INDEX_30_ENEMY_40_ALLY = 160      # Penance's
RANGE_CHILD_YARDS = 100.0               # the button already checked the range
SPEED = 24.0                            # Fireball's

ATTR0_NOT_SHAPESHIFTED = 0x10000        # Holy Fire's and Fireball's
SHAPESHIFT_EXCLUDE_SHADOWFORM = 134217728   # Holy Fire's: no Holy spells in Shadowform
ATTR1_NO_REFLECTION = 0x80              # a reflected button would heal the caster; the damage can be reflected
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_NOT_A_PROC = 0x200                # the triggered halves proc like a cast, as Holy Shock's

PROC_FLAGS = 0x10000 | 0x40000          # done: harmful magic spells, periodic
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2      # 227782 is a triggered cast

VISUAL_BUTTON = 31                      # Fireball's casting and throw, no bolt and no impact of its own
VISUAL_DAMAGE = 67                      # Fireball's bolt and impact
VISUAL_HEAL = 10981                     # Penance's healing bolt

_TICK_MS = P.OVER_TIME_TICK_S * 1000
# A tick's time basis is its own period, the hit's is the cast: this makes the ticks together OVER_TIME_POTENCY (as
# Verdant Convergence's Sunburst).
_TICK_POTENCY = P.OVER_TIME_POTENCY * P.CAST_MS / (P.OVER_TIME_S * 1000)

cauterizing_fire_damage_227782 = spell(
    id=P.SPELL_CAUTERIZING_FIRE_DAMAGE, name='Cauterizing Fire', school=RADIANT, dispel=DispelType.MAGIC,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_CHILD_YARDS, duration_ms=P.OVER_TIME_S * 1000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.DAMAGE_POTENCY, potency_kind='direct',
               time_basis_ms=P.CAST_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, sp_potency=_TICK_POTENCY,
               potency_kind='periodic', amplitude=_TICK_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_CAUTERIZING_FIRE,
    notes='Classless enchants W8, Cauterizing Flames: Cauterizing Fire on an enemy, cast by the button 227781. Its hit '
          'and ticks reach the proc row of 227780, so it must not suppress caster procs.',
    raw_overrides=kit_raw(
        'Burns the enemy for {pot1} Holy and Fire damage and an additional {pot2.total} over $d.',
        '{pot2} Holy and Fire damage every $t2 sec.', instant=True, AttributesEx3=ATTR3_NOT_A_PROC,
        DefenseType=kit.DEFENSE_MAGIC, PreventionType=1, ProcChance=101, Speed=SPEED, SpellLevel=P.SPELL_LEVEL,
        SpellVisualID_1=VISUAL_DAMAGE),
)
custom_attr(cauterizing_fire_damage_227782, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

cauterizing_fire_heal_227783 = spell(
    id=P.SPELL_CAUTERIZING_FIRE_HEAL, name='Cauterizing Fire', school=RADIANT, dispel=DispelType.MAGIC,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_CHILD_YARDS, duration_ms=P.OVER_TIME_S * 1000,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=P.HEAL_POTENCY, potency_kind='heal', time_basis_ms=P.CAST_MS,
               implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, sp_potency=_TICK_POTENCY,
               potency_kind='heal_periodic', amplitude=_TICK_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY),
    ],
    spell_icon_id=P.ICON_CAUTERIZING_FIRE,
    notes='Classless enchants W8, Cauterizing Flames: Cauterizing Fire on an ally or the caster, cast by the button '
          '227781. A real heal: it can crit and roll heal procs.',
    raw_overrides=kit_raw(
        'Heals the ally for {pot1} and an additional {pot2.total} over $d.', 'Heals {pot2} every $t2 sec.',
        instant=True, AttributesEx3=ATTR3_NOT_A_PROC, DefenseType=kit.DEFENSE_MAGIC, PreventionType=1,
        ProcChance=101, Speed=SPEED, SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_HEAL),
)
custom_attr(cauterizing_fire_heal_227783, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

_DAMAGE = pot_text(cauterizing_fire_damage_227782)
_DAMAGE_OVER_TIME = pot_text(cauterizing_fire_damage_227782, effect=2, variant='total')
_HEAL = pot_text(cauterizing_fire_heal_227783)
_HEAL_OVER_TIME = pot_text(cauterizing_fire_heal_227783, effect=2, variant='total')

cauterizing_fire_227781 = spell(
    id=P.SPELL_CAUTERIZING_FIRE, name='Cauterizing Fire', school=RADIANT, attributes=ATTR0_NOT_SHAPESHIFTED,
    cast_time_ms=P.CAST_MS, cooldown_ms=P.COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=P.MANA_PCT, range_yards=30.0,     # to an enemy; the raw RangeIndex has the ally's 40
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=P.ICON_CAUTERIZING_FIRE,
    notes='Classless enchants W8, Cauterizing Flames: taught while the enchant is on; cast only while clause 2 is '
          'usable (spell_custom_cauterizing_fire). Counts as no other spell. The button always hits and procs nothing: '
          'the half it casts rolls the hit and the procs. DefenseType magic, or haste would not shorten the cast.',
    raw_overrides=kit_raw(
        f'Hurls cauterizing fire. An enemy takes {_DAMAGE} Holy and Fire damage and {_DAMAGE_OVER_TIME} more over '
        f'${P.SPELL_CAUTERIZING_FIRE_DAMAGE}d, and this damage heals up to {P.HEAL_ALLIES} injured allies within '
        f'{P.RANGE_NEAR_TARGET} yards of it for ${P.SPELL_CAUTERIZING_FLAMES_AURA}s2% each. On an ally '
        f'or yourself it heals for {_HEAL} and {_HEAL_OVER_TIME} more over ${P.SPELL_CAUTERIZING_FIRE_HEAL}d instead.',
        AttributesEx=ATTR1_NO_REFLECTION, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx3=(kit.ATTR3_SUPPRESS_CASTER_PROCS | kit.ATTR3_SUPPRESS_TARGET_PROCS | kit.ATTR3_ALWAYS_HIT),
        DefenseType=kit.DEFENSE_MAGIC, InterruptFlags=15, PreventionType=1, ProcChance=101,
        RangeIndex=RANGE_INDEX_30_ENEMY_40_ALLY, ShapeshiftExclude=SHAPESHIFT_EXCLUDE_SHADOWFORM, SpellPriority=50,
        SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_BUTTON, StartRecoveryCategory=133, StartRecoveryTime=1500),
)
scripted_by(cauterizing_fire_227781, 'spell_custom_cauterizing_fire')

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_PRIEST_HOLY)

cauterizing_flames_heal_227784 = kit.ally_heal(
    P.SPELL_CAUTERIZING_FLAMES_HEAL, 'Cauterizing Flames', 'Healed by Holy Fire or Cauterizing Fire damage.',
    school=RADIANT, icon=P.ICON,
    notes='Classless enchants W8, Cauterizing Flames: the heals from damage in the combat log. Never cast.',
)

cauterizing_flames_227780 = kit.enchant_aura(
    P.SPELL_CAUTERIZING_FLAMES_AURA, 'Cauterizing Flames',
    f'Holy Fire damage heals up to {P.HEAL_ALLIES} injured allies within {P.RANGE_NEAR_CASTER} yards of you, yourself '
    'included, for $s1% each. Teaches you Cauterizing Fire: it burns an enemy, healing up to '
    f'{P.HEAL_ALLIES} injured allies within {P.RANGE_NEAR_TARGET} yards of it for $s2% of the damage each, or heals an '
    'ally.',
    effects=[kit.self_aura(AuraType.DUMMY, P.HOLY_FIRE_HEAL_PCT),
             kit.self_aura(AuraType.DUMMY, P.CAUTERIZING_FIRE_HEAL_PCT)],
    icon=P.ICON, school=School.HOLY, ProcTypeMask=PROC_FLAGS, ProcChance=100,
    notes='Classless enchants W8, Cauterizing Flames: the slotted enchant aura (hidden, never saved). EFFECT_0 and '
          'EFFECT_1 DUMMY are the heal percents of clause 1 and 2, read by spell_custom_cauterizing_flames.',
)
# Family 0: no Holy Fire bit, which creature spells share. The script asks for the spell.
procs_on(cauterizing_flames_227780, proc_flags=PROC_FLAGS, school_mask=int(School.HOLY),
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
scripted_by(cauterizing_flames_227780, 'spell_custom_cauterizing_flames')
