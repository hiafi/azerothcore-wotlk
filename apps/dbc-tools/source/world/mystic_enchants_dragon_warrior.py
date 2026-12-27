"""
Classless enchants W4, Dragon Warrior: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 4, Dragon Warrior). Ids, numbers and definitions: `lib/mystic_enchants_w4/dragon_warrior.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_dragon_warrior.cpp`.

- 227110: the hidden aura of the slotted enchant. Its removal takes 227111 away.
- 227111 Dragon Warrior: the visible buff, 15 sec. A landed Bloodthirst 23881 or Execute damage hit 20647 puts it up
  fresh (second bindings beside the stock scripts) and resets Slam's cooldown. No class mask and no spell modifier:
  a second binding on Slam 1464 reads the buff, raises that Slam's hit by 50% and spends the buff, so nothing else
  (Cleave, which Bloodsurge's d0 0x600000 also reaches) can see or spend it.
- 227112 Dragon Fury: the roar the spending Slam casts on the warrior: 40% attack power Physical (decision 2: attack
  power only) to enemies within 8 yd, ignores armor (custom attribute IGNORE_ARMOR), and a 50% slow for 4 sec. Family
  0 with no class mask (no warrior modifier or charge reaches it), melee class with no active defense (it can miss,
  never be dodged or parried), suppresses the caster's procs.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w4 import dragon_warrior as P

TARGET_SRC_CASTER = 22
TARGET_UNIT_SRC_AREA_ENEMY = 15
MECHANIC_SNARE = 11
DMG_CLASS_MELEE = 2
ATTR0_NO_ACTIVE_DEFENSE = 0x00200000    # never dodged, parried or blocked
ATTR0_CU_IGNORE_ARMOR = 0x00008000      # Unit::IsDamageReducedByArmor: false
VISUAL_DEMORALIZING_ROAR = 3949         # Demoralizing Roar 99's
VISUAL_SLAM = 1165                      # Slam 1464's: the buff's look

dragon_fury_227112 = spell(
    id=P.SPELL_DRAGON_FURY, name='Dragon Fury', school=School.NORMAL, attributes=ATTR0_NO_ACTIVE_DEFENSE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.FURY_SLOW_S * 1000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.FURY_AP_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_SRC_CASTER, implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY,
               radius_yards=float(P.FURY_RADIUS)),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED, base_points=-(P.FURY_SLOW_PCT + 1),
               mechanic=MECHANIC_SNARE, implicit_target_a=TARGET_SRC_CASTER,
               implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY, radius_yards=float(P.FURY_RADIUS)),
    ],
    spell_icon_id=P.ICON_DRAGON_FURY,
    notes='Classless enchants W4, Dragon Warrior: the roar a Slam that spends Dragon Warrior casts on the warrior. '
          '40% attack power Physical (decision 2) to enemies within 8 yd, ignores armor (custom attribute '
          'IGNORE_ARMOR), and a 50% slow for 4 sec. Family 0 with no class mask, melee class with NO_ACTIVE_DEFENSE, '
          'suppresses the caster\'s procs. SpellLevel is Slam\'s (the potency anchor).',
    raw_overrides=kit_raw(
        f'Roar explosively, dealing {{pot1}} Physical damage that ignores armor to enemies within $a1 yards and '
        f'slowing them by {P.FURY_SLOW_PCT}% for $d.', f'Movement slowed by {P.FURY_SLOW_PCT}%.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=DMG_CLASS_MELEE, ProcChance=101,
        SpellLevel=P.SPELL_LEVEL_SLAM, SpellVisualID_1=VISUAL_DEMORALIZING_ROAR),
)
custom_attr(dragon_fury_227112, ATTR0_CU_IGNORE_ARMOR)

_FURY_DAMAGE = pot_text(dragon_fury_227112, effect=1)

dragon_warrior_227111 = spell(
    id=P.SPELL_DRAGON_WARRIOR_BUFF, name='Dragon Warrior', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.BUFF_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.SLAM_BONUS_PCT)],
    spell_icon_id=P.ICON,
    notes='Classless enchants W4, Dragon Warrior: the buff a landed Bloodthirst or Execute puts up fresh (the old one '
          'is removed first). EFFECT_0 is the Slam bonus, for the tooltip; the server reads EnchantDragonWarrior.h. '
          'No class mask: only spell_custom_dragon_warrior_slam reads and spends it. Not saved, and removed with the '
          'enchant aura.',
    raw_overrides=kit_raw(
        'Your next Slam deals more damage and triggers Dragon Fury.',
        f'Your next Slam deals $s1% more damage and triggers Dragon Fury, dealing {_FURY_DAMAGE} Physical damage '
        f'that ignores armor to enemies within {P.FURY_RADIUS} yards and slowing them by {P.FURY_SLOW_PCT}% for '
        f'{P.FURY_SLOW_S} sec.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellVisualID_1=VISUAL_SLAM),
)
custom_attr(dragon_warrior_227111, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

dragon_warrior_227110 = kit.enchant_aura(
    P.SPELL_DRAGON_WARRIOR_AURA, 'Dragon Warrior',
    P.TEXT.replace(f'{P.SLAM_BONUS_PCT}%', f'${P.SPELL_DRAGON_WARRIOR_BUFF}s1%', 1)
          .replace('deals Physical damage', f'deals {_FURY_DAMAGE} Physical damage'),
    icon=P.ICON, school=School.NORMAL,
    notes='Classless enchants W4, Dragon Warrior: the slotted enchant aura (hidden, never saved). Its removal takes '
          'Dragon Warrior 227111 away.',
)
scripted_by(dragon_warrior_227110, 'spell_custom_dragon_warrior_enchant')

# Second bindings beside the stock scripts: spell_warr_bloodthirst_fury on 23881; 20647 has no stock binding (Blood
# and Guts binds its own); Slam 1464 has none since warrior-rework W0a.
scripted_by(P.BLOODTHIRST, 'spell_custom_dragon_warrior_grant')
scripted_by(P.EXECUTE_DAMAGE, 'spell_custom_dragon_warrior_grant')
scripted_by(P.SLAM, 'spell_custom_dragon_warrior_slam')
