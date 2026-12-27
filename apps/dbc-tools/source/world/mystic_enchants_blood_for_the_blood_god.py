"""
Classless enchants W4, Blood for the Blood God: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Blood for the Blood God). Ids,
numbers and definitions: `lib/mystic_enchants_w4/blood_for_the_blood_god.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_blood_for_the_blood_god.cpp`.

- 227150: the hidden aura of the slotted enchant. Its removal takes Bathe in Blood away.
- 227151 Bathe in Blood: the visible stacks, up to 30. A DUMMY: they do nothing until Hunger for Blood spends them.
- 227152 Favor of the Soulflayer: the Physical hit within 8 yards that Hunger for Blood casts. Class set 0 (only
  school modifiers apply); EFFECT_1 carries the stacks spent (a cast value), the script multiplies the hit by them.

Eviscerate 2098, Envenom 32645 and Deadly Throw 26679 carry `spell_enchant_bathe_in_blood`; Hunger for Blood 51662
carries `spell_enchant_blood_for_the_blood_god_spend` beside its stock AuraScript.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w4 import blood_for_the_blood_god as P

TARGET_UNIT_SRC_AREA_ENEMY = 15
TARGET_SRC_CASTER = 22
DMG_CLASS_MELEE = 2                 # melee hit and crit
PREVENTION_TYPE_PACIFY = 2
ATTR0_NO_ACTIVE_DEFENSE = 0x00200000    # never dodged, parried or blocked (Dragon Fury 227112's)

favor_of_the_soulflayer_227152 = spell(
    id=P.SPELL_FAVOR_OF_THE_SOULFLAYER, name='Favor of the Soulflayer', school=School.NORMAL,
    attributes=ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.FAVOR_POTENCY_PER_STACK, potency_kind='direct',
               implicit_target_a=TARGET_SRC_CASTER, implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY,
               radius_yards=P.FAVOR_RADIUS),
        Effect(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=TARGET_SRC_CASTER),
    ],
    spell_icon_id=P.ICON_FAVOR,
    notes='Classless enchants W4, Blood for the Blood God: cast on the caster by '
          'spell_enchant_blood_for_the_blood_god_spend when Hunger for Blood consumes Bathe in Blood. Physical, '
          'attack power only (decision 2), one stack\'s worth of potency; spell_enchant_favor_of_the_soulflayer '
          'multiplies the hit by the stacks spent (EFFECT_1, a cast value) and keeps the enemies in combat with the '
          'caster. Melee damage class (melee hit and crit, armor applies) with NO_ACTIVE_DEFENSE (no dodge, parry or '
          'block), suppresses the caster\'s procs (like Dragon Fury 227112). Class set 0: only school modifiers apply.',
    raw_overrides=kit_raw(
        f'Siphons power from the Blood God, dealing {{pot1}} Physical damage for each stack of Bathe in Blood '
        f'consumed to enemies within {P.FAVOR_RADIUS:g} yards.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=DMG_CLASS_MELEE,
        PreventionType=PREVENTION_TYPE_PACIFY, SpellLevel=P.FAVOR_SPELL_LEVEL,
        SpellVisualID_1=P.VISUAL_FAVOR),
)
scripted_by(favor_of_the_soulflayer_227152, 'spell_enchant_favor_of_the_soulflayer')

_FAVOR = pot_text(favor_of_the_soulflayer_227152)
_FAVOR_AVG = pot_text(favor_of_the_soulflayer_227152, variant='avg')

bathe_in_blood_227151 = spell(
    id=P.SPELL_BATHE_IN_BLOOD, name='Bathe in Blood', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.STACK_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.DUMMY, 0)],
    spell_icon_id=P.ICON_BATHE_IN_BLOOD,
    notes='Classless enchants W4, Blood for the Blood God: the stacks, given by spell_enchant_bathe_in_blood (one per '
          'bleed of the caster\'s on the finisher\'s target, up to 30). A gain below 30 refreshes the duration; at 30 '
          'nothing refreshes it. Hunger for Blood consumes them. Not saved, and removed with the enchant aura.',
    raw_overrides=kit_raw(
        'Bathing in blood.',
        f'Hunger for Blood consumes these stacks, dealing {_FAVOR} Physical damage per stack to enemies within '
        f'{P.FAVOR_RADIUS:g} yards. Cannot be refreshed at {P.MAX_STACKS} stacks.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
        CumulativeAura=P.MAX_STACKS),
)
custom_attr(bathe_in_blood_227151, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

blood_for_the_blood_god_227150 = kit.enchant_aura(
    P.SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA, 'Blood for the Blood God', ' '.join((
        f'Your Eviscerate, Envenom and Deadly Throw have a {P.CHANCE_PCT_PER_POINT}% chance per combo point to give '
        f'you 1 Bathe in Blood for each of your bleeds on the target, up to {P.MAX_STACKS}, for '
        f'{P.STACK_DURATION_S} sec. At {P.MAX_STACKS} stacks it can no longer be refreshed.',
        f'Hunger for Blood consumes them for Favor of the Soulflayer: {_FAVOR_AVG} Physical damage per stack to '
        f'enemies within {P.FAVOR_RADIUS:g} yards.')),
    icon=P.ICON_ENCHANT, school=School.NORMAL,
    notes='Classless enchants W4, Blood for the Blood God: the slotted enchant aura (hidden, never saved). Its removal '
          'takes Bathe in Blood away (spell_enchant_blood_for_the_blood_god_enchant).',
)
scripted_by(blood_for_the_blood_god_227150, 'spell_enchant_blood_for_the_blood_god_enchant')

for _finisher in P.FINISHERS:
    scripted_by(_finisher, 'spell_enchant_bathe_in_blood')
scripted_by(P.HUNGER_FOR_BLOOD, 'spell_enchant_blood_for_the_blood_god_spend')
