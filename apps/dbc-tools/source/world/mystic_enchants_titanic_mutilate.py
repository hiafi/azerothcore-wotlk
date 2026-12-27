"""
Classless enchants W4, Titanic Mutilate (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Titanic Mutilate (epic)). Ids, numbers
and definitions: `lib/mystic_enchants_w4/titanic_mutilate.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_titanic_mutilate.cpp`.

- 227170: the hidden aura of the slotted enchant.
- 227171 Titanic Mutilate (taught, rogue tab Assassination, counts as Mutilate 1329): Mutilate's parent frame (family 8,
  d1 0x200000, 45 energy, 2 combo points, melee range, GCD) with Sinister Strike's weapons (173555: any melee weapon,
  two-handers included) and no off-hand requirement. One TRIGGER_SPELL to its strike. Bound to
  spell_rog_mutilate_rework (the once-per-cast talents: Seal Fate, Focused Attacks, Doomblade, Blindside, Quick
  Recovery, Cold Blood, Remorseless Attacks) and to spell_custom_titanic_mutilate (cast only while the clause is
  usable).
- 227172 Titanic Mutilate's strike (helper, counts as the main-hand hand 203827): the hand's frame (d2 0x100000, main
  hand, NOT_A_PROC so the poisons roll) at 1.5 times its damage, with the same weapons as the parent. Bound to
  spell_rog_dual_strike_hand (the 1.7 speed rescale and +15% per own poison) and to
  spell_custom_titanic_mutilate_strike (+20% against a target with a bleed of yours).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import Effect, EffectType, PowerType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import pot_text, scripted_by, spell
from lib.mystic_enchants_w4 import titanic_mutilate as P

LINE_ROGUE_ASSASSINATION = 253      # write_class_advancement.SPEC_SKILL_LINES (182: 253)
FAMILY_ROGUE = 8
ITEM_CLASS_WEAPON = 2
ANY_MELEE_WEAPON = 173555           # Sinister Strike's: 1H and 2H axes, maces, swords, polearm, staff, fist, dagger
MUTILATE_D1 = 0x200000              # SpellClassMask_2: the Mutilate parent (d1 b21)
MUTILATE_HANDS_D2 = 0x100000        # SpellClassMask_3: the Mutilate hands (d2 b20)
TARGET_UNIT_TARGET_ENEMY = 6

# Mutilate 1329's frame (source/classes/rogue/rogue_spells.py), less REQUIRES_OFF_HAND (0x01000000) in AttributesEx3.
ATTR0_MELEE_STRIKE = 0x50010
ATTR0_DO_NOT_DISPLAY = 0x80
PARENT_ATTR1 = 0x8000200
PARENT_ATTR2 = 0x100000
PARENT_ATTR3 = 0x10400              # SUPPRESS_CASTER_PROCS 0x10000 + REQUIRES_MAIN_HAND 0x400
STRIKE_ATTR3 = 0x600                # NOT_A_PROC 0x200 + REQUIRES_MAIN_HAND 0x400 (the main-hand hand's)
STRIKE_ATTR4 = 0x1
STRIKE_ATTR7 = 58720256
MUTILATE_COST = 45
MUTILATE_POINTS = 2
SPELL_LEVEL = 20
MAX_LEVEL = 80
VISUAL_MUTILATE = 7913
ICON_HAND = 533                     # the hands' icon
GCD_CATEGORY = 133
GCD_MS = 1000

titanic_mutilate_strike_227172 = spell(
    id=P.SPELL_TITANIC_MUTILATE_STRIKE, name='Titanic Mutilate', school=School.NORMAL,
    attributes=ATTR0_MELEE_STRIKE | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    power_type=PowerType.ENERGY, mana_cost=0, mana_cost_pct=0, range_yards=None,
    effects=[
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=P.STRIKE_WEAPON_PCT,
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, sp_potency=P.STRIKE_FLAT_POTENCY, potency_kind='direct',
               time_basis_ms=1500, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=ICON_HAND,
    notes='Classless enchants W4, Titanic Mutilate: its one strike, triggered by 227171. Mutilate\'s main-hand hand '
          '203827 (counts as it: OriginalOf) at 1.5 times its weapon percent and flat part, with any melee weapon '
          '(173555). Same frame: hidden, d2 0x100000 (the hands\' talents), NOT_A_PROC + REQUIRES_MAIN_HAND, '
          'DefenseType 2, RangeIndex 2. Scripts: spell_rog_dual_strike_hand (1.7 speed rescale, +15% per own poison) '
          'and spell_custom_titanic_mutilate_strike (+20% against a target with a bleed of yours).',
    raw_overrides={
        'SpellClassSet': FAMILY_ROGUE, 'EquippedItemClass': ITEM_CLASS_WEAPON, 'EquippedItemSubclass': ANY_MELEE_WEAPON,
        'SpellLevel': SPELL_LEVEL, 'BaseLevel': SPELL_LEVEL, 'CastingTimeIndex': 1, 'DefenseType': 2, 'RangeIndex': 2,
        'ProcChance': 101, 'AttributesEx3': STRIKE_ATTR3, 'AttributesEx4': STRIKE_ATTR4, 'AttributesEx7': STRIKE_ATTR7,
        'SpellClassMask_3': MUTILATE_HANDS_D2,
        'Description_Lang_enUS': 'Attacks with your main-hand weapon for $s1% weapon damage plus {pot2.avg}.',
    },
)
scripted_by(titanic_mutilate_strike_227172, 'spell_rog_dual_strike_hand')
scripted_by(titanic_mutilate_strike_227172, 'spell_custom_titanic_mutilate_strike')

titanic_mutilate_227171 = spell(
    id=P.SPELL_TITANIC_MUTILATE, name='Titanic Mutilate', school=School.NORMAL, attributes=ATTR0_MELEE_STRIKE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, power_type=PowerType.ENERGY, mana_cost=MUTILATE_COST,
    mana_cost_pct=0, range_yards=5.0,
    effects=[
        Effect(type=EffectType.ADD_COMBO_POINTS, base_points=MUTILATE_POINTS - 1, implicit_target_a=6),
        Effect(type=EffectType.TRIGGER_SPELL, die_sides=0, implicit_target_a=6,
               trigger_spell=titanic_mutilate_strike_227172.id),
    ],
    spell_icon_id=P.ICON,
    notes='Classless enchants W4, Titanic Mutilate: taught while the enchant is on; cast only while its clause is '
          'usable (spell_custom_titanic_mutilate). Mutilate 1329 (counts as it: OriginalOf) with one strike instead '
          'of two: same family and parent bit (d1 0x200000), cost, combo points, range, GCD and frame, less '
          'REQUIRES_OFF_HAND; Sinister Strike\'s weapons (173555). Bound to spell_rog_mutilate_rework like 1329.',
    raw_overrides=kit_raw(
        'Instantly attacks with your main-hand weapon for $227172s1% weapon damage plus an additional '
        + pot_text(titanic_mutilate_strike_227172, effect=2, variant='avg') + '. Works with any melee weapon, '
        'two-handers included, and needs no off-hand weapon. Damage is increased by 15% for each of your Poisons on '
        f'the target, and by {P.BLEED_BONUS_PCT}% if the target is bleeding from one of your effects. Awards $s1 combo '
        'points.\n\nCounts as Mutilate.',
        instant=True, AttributesEx=PARENT_ATTR1, AttributesEx2=PARENT_ATTR2, AttributesEx3=PARENT_ATTR3,
        BaseLevel=SPELL_LEVEL, SpellLevel=SPELL_LEVEL, MaxLevel=MAX_LEVEL, DefenseType=2, FacingCasterFlags=1,
        PreventionType=2, ProcChance=101, RangeIndex=2, EquippedItemClass=ITEM_CLASS_WEAPON,
        EquippedItemSubclass=ANY_MELEE_WEAPON, SpellClassSet=FAMILY_ROGUE, SpellClassMask_2=MUTILATE_D1,
        SpellVisualID_1=VISUAL_MUTILATE, StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(titanic_mutilate_227171, 'spell_rog_mutilate_rework')
scripted_by(titanic_mutilate_227171, 'spell_custom_titanic_mutilate')

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, LINE_ROGUE_ASSASSINATION)

titanic_mutilate_227170 = kit.enchant_aura(
    P.SPELL_TITANIC_MUTILATE_AURA, 'Titanic Mutilate',
    'Teaches you Titanic Mutilate: Mutilate with one strike of your main-hand weapon, any melee weapon including '
    f'two-handers, at 1.5 times a hand, and {P.BLEED_BONUS_PCT}% more against a target bleeding from your effects. '
    'Counts as Mutilate.',
    icon=P.ICON, school=School.NORMAL,
    notes='Classless enchants W4, Titanic Mutilate: the slotted enchant aura (hidden, never saved).',
)
