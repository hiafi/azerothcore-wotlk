"""
Classless enchants W4, Fury of the Titans: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Fury of the Titans). Ids,
numbers and definitions: `lib/mystic_enchants_w4/fury_of_the_titans.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_fury_of_the_titans.cpp`.

- 227070: the hidden aura of the slotted enchant. Its removal takes Titanic Momentum and the press marker away
  (spell_custom_fury_of_the_titans_enchant).
- 227071 Titanic Strike (taught, warrior tab Fury): a warrior finishing move (family 4, AttributesEx
  FINISHING_MOVE_DAMAGE), so the core needs 1 combo point on the target and spends them in the cast's finish phase.
  Mortal Strike's strike frame (melee, weapon required, facing, GCD), 30 rage, 6 sec. Its main-hand strike is 80%
  weapon damage; spell_custom_titanic_strike raises it by 20% per point, casts the off-hand strike 227072 when an
  off-hand weapon is wielded, and sets Titanic Momentum 227073 to 3 stacks, both at the cast (each hand rolls its own
  hit, so a main-hand miss still gives them). Its own class bit d2 b20.
- 227072 Titanic Strike (off hand): hidden, script cast, the Rampage off-hand strike frame (REQUIRES_OFF_HAND_WEAPON
  so it reads the off-hand weapon and Dual Wield Specialization, EquippedItemClass -1 with the script's weapon guard,
  no procs), 80% weapon damage raised by 20% per point by spell_custom_titanic_strike_off_hand.
- 227073 Titanic Momentum: the visible buff, 3 stacks for 15 sec. Each other direct warrior ability spends one (C++):
  15% more damage for that press and 1 combo point. A DUMMY: the amount is for the tooltip, the core names the same
  number (EnchantFuryOfTheTitans.h MOMENTUM_PCT, pinned by a test).
- 227074: hidden, 2 sec, the press that spent the last stack (its spell id is the effect's amount). Its hits, and
  the hits of the spells that share a class bit with it (Execute 20647, Whirlwind's off hand, the Rampage strikes,
  the Heroic Leap landing), deal the 15% more.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, PowerType, RANGE_SELF, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w4 import fury_of_the_titans as P

FAMILY_WARRIOR = 4
ATTR0_ABILITY_STRIKE = 0x50010              # the stock warrior strike buttons (Mortal Strike, Rampage)
ATTR0_DO_NOT_DISPLAY = 0x80
ATTR1_STRIKE = 0x8000200                    # Mortal Strike's AttributesEx
ATTR1_FINISHING_MOVE_DAMAGE = 0x00100000
ATTR3_STRIKE = 0x400                        # Mortal Strike's AttributesEx3
ATTR3_REQUIRES_OFF_HAND_WEAPON = 0x1000000
ATTR4_SUPPRESS_WEAPON_PROCS = 0x800000
TARGET_UNIT_TARGET_ENEMY = 6
DMG_CLASS_MELEE = 2
PREVENTION_PACIFY = 2
RANGE_INDEX_MELEE = 2
WEAPON_CLASS = 2
WEAPON_SUBCLASSES = 173555                  # the stock strike buttons' melee weapons
SCRIPT_CAST_RANGE = 50000.0                 # a spell a script casts at another unit (bug log 570)
GCD_CATEGORY = 133
GCD_MS = 1500
VISUAL_MORTAL_STRIKE = 39
SPELL_LEVEL = 1
MAX_LEVEL = 80


def _weapon_strike() -> Effect:
    return Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=float(P.WEAPON_PCT),
                  implicit_target_a=TARGET_UNIT_TARGET_ENEMY)


titanic_strike_227071 = spell(
    id=P.SPELL_TITANIC_STRIKE, name='Titanic Strike', school=School.NORMAL, attributes=ATTR0_ABILITY_STRIKE,
    category=0, cast_time_ms=0, cooldown_ms=P.COOLDOWN_MS, category_cooldown_ms=0, power_type=PowerType.RAGE,
    mana_cost=P.RAGE * 10, mana_cost_pct=0, range_yards=5.0, effects=[_weapon_strike()],
    spell_icon_id=P.ICON_TITANIC_STRIKE,
    notes='Classless enchants W4, Fury of the Titans: taught while the enchant is on; cast only while clause 1 is '
          'usable (spell_custom_titanic_strike). A warrior finishing move (AttributesEx FINISHING_MOVE_DAMAGE): the '
          'core needs 1 combo point on the target and spends them. Mortal Strike\'s strike frame. 80% weapon damage, '
          'raised by 20% per point by the script; the script casts the off-hand strike 227072 and sets Titanic '
          'Momentum 227073 to 3 stacks. Own class bit d2 b20 only (not the d2 b3 group).',
    raw_overrides=kit_raw(
        'Finishing move that strikes with both weapons, each strike dealing $s1% weapon damage plus '
        f'{P.PER_POINT_PCT}% weapon damage per combo point. Afterward your next {P.MOMENTUM_STACKS} other direct '
        f'Warrior abilities each deal {P.MOMENTUM_PCT}% more damage and award 1 combo point.\n\n'
        'The off-hand strike needs dual wield or Titan\'s Grip.',
        instant=True, AttributesEx=ATTR1_STRIKE | ATTR1_FINISHING_MOVE_DAMAGE, AttributesEx3=ATTR3_STRIKE,
        BaseLevel=SPELL_LEVEL, SpellLevel=SPELL_LEVEL, MaxLevel=MAX_LEVEL, DefenseType=DMG_CLASS_MELEE,
        PreventionType=PREVENTION_PACIFY, FacingCasterFlags=1, RangeIndex=RANGE_INDEX_MELEE,
        EquippedItemClass=WEAPON_CLASS, EquippedItemSubclass=WEAPON_SUBCLASSES, SpellClassSet=FAMILY_WARRIOR,
        SpellClassMask_3=P.TITANIC_STRIKE_MASK_D2, SpellVisualID_1=VISUAL_MORTAL_STRIKE, SpellPriority=50,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(titanic_strike_227071, 'spell_custom_titanic_strike')

titanic_strike_off_hand_227072 = spell(
    id=P.SPELL_TITANIC_STRIKE_OFF_HAND, name='Titanic Strike', school=School.NORMAL, attributes=ATTR0_DO_NOT_DISPLAY,
    category=0, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=SCRIPT_CAST_RANGE, effects=[_weapon_strike()], spell_icon_id=P.ICON_TITANIC_STRIKE,
    notes='Classless enchants W4, Fury of the Titans: Titanic Strike\'s off-hand strike, cast triggered by '
          'spell_custom_titanic_strike only when an off-hand weapon is wielded. The Rampage off-hand strike frame '
          '(204632): hidden, 50000 yd, no facing, REQUIRES_OFF_HAND_WEAPON (off-hand weapon, Dual Wield '
          'Specialization), EquippedItemClass -1, SUPPRESS_CASTER_PROCS and SUPPRESS_WEAPON_PROCS. 80% weapon damage, '
          'raised by 20% per point by spell_custom_titanic_strike_off_hand. Titanic Strike\'s class bit d2 b20.',
    raw_overrides=kit_raw(
        'Strike the target with your off-hand weapon.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS | ATTR3_REQUIRES_OFF_HAND_WEAPON,
        AttributesEx4=ATTR4_SUPPRESS_WEAPON_PROCS, BaseLevel=SPELL_LEVEL, SpellLevel=SPELL_LEVEL, MaxLevel=MAX_LEVEL,
        DefenseType=DMG_CLASS_MELEE, PreventionType=PREVENTION_PACIFY, SpellClassSet=FAMILY_WARRIOR,
        SpellClassMask_3=P.TITANIC_STRIKE_MASK_D2, SpellVisualID_1=VISUAL_MORTAL_STRIKE),
)
scripted_by(titanic_strike_off_hand_227072, 'spell_custom_titanic_strike_off_hand')

titanic_momentum_227073 = spell(
    id=P.SPELL_TITANIC_MOMENTUM, name='Titanic Momentum', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.MOMENTUM_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.MOMENTUM_PCT)],
    spell_icon_id=P.ICON_MOMENTUM,
    notes='Classless enchants W4, Fury of the Titans: a Titanic Strike cast sets it to 3 stacks (removed first, then '
          'added fresh). Each other direct warrior ability (family 4, not triggered, Warrior::IsStrikeCast) spends '
          'one in C++ (custom_enchant_fury_of_the_titans_cast): 15% more damage for that press and 1 combo point. A '
          'DUMMY: the amount is for the tooltip. Not saved, removed by death and with the enchant aura.',
    raw_overrides=kit_raw(
        'Your next other direct Warrior ability deals $s1% more damage and awards 1 combo point.',
        'Your next other direct Warrior ability deals $s1% more damage and awards 1 combo point.', instant=True,
        CumulativeAura=P.MOMENTUM_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(titanic_momentum_227073, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

titanic_momentum_press_227074 = spell(
    id=P.SPELL_TITANIC_MOMENTUM_PRESS, name='Titanic Momentum', school=School.NORMAL,
    attributes=ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.PRESS_WINDOW_MS,
    effects=[kit.self_aura(AuraType.DUMMY, 0)],
    spell_icon_id=P.ICON_MOMENTUM,
    notes='Classless enchants W4, Fury of the Titans: hidden, the press that spent a Titanic Momentum stack. The C++ '
          'puts the press\'s spell id in the amount; for 2 sec, or until the next direct warrior ability, that '
          'spell\'s hits and those of the spells sharing a class bit with it deal 15% more. Not saved, removed by '
          'death and with the enchant aura.',
    raw_overrides=kit_raw(instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(titanic_momentum_press_227074, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

kit.taught_spell_rows(P.ADDED_SPELLS[0], P.LINE_WARRIOR_FURY)

fury_of_the_titans_227070 = kit.enchant_aura(
    P.SPELL_FURY_OF_THE_TITANS_AURA, 'Fury of the Titans',
    'Teaches you Titanic Strike, a finishing move that strikes with both weapons, more per combo point, and '
    'empowers your next 3 other direct Warrior abilities: each deals 15% more damage and awards 1 combo point. Your '
    'Heroic Strike, Mortal Strike and Slam hits award 1 combo point, and your combo points follow you to a new target.',
    icon=P.ICON_ENCHANT, school=School.NORMAL,
    notes='Classless enchants W4, Fury of the Titans: the slotted enchant aura (hidden, never saved). Its removal '
          'takes Titanic Momentum and the press marker away (spell_custom_fury_of_the_titans_enchant).',
)
scripted_by(fury_of_the_titans_227070, 'spell_custom_fury_of_the_titans_enchant')
