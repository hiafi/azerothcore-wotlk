"""
Classless enchants W6, White Walker: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 6, White Walker). Ids, numbers and definitions: `lib/mystic_enchants_w6/white_walker.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_white_walker.cpp`.

- 227410: the hidden aura of the slotted enchant. Its removal takes the player's Slice and Ice away.
- 227411 Slice and Ice (taught, rogue tab Combat, counts as Slice and Dice 5171): Slice and Dice's row with its
  EFFECT_1 haste aura (138) swapped for MOD_RATING_FROM_STAT (220): 20% [start] of Intellect (misc B 3) as melee crit
  rating (misc 1 << CR_CRIT_MELEE). Same family and class bits (d0 0x40000, d2 0x40000), 25 energy, the finisher frame
  and duration (DurationIndex 185 plus 3 sec per point, FINISHING_MOVE_DURATION), 1 sec GCD, the enemy-targeted DUMMY
  EFFECT_0, SDV 164 (the duration table's variables). SUPPRESS_TARGET_PROCS in its own data (the core adds it to 5171
  by id). The percent is pinned by its aura script (spell_custom_white_walker_slice_and_ice_aura) and written as a
  number in the tooltips, not $s2: the class bits bring Slice and Dice's haste mods (Improved Slice and Dice's EFFECT2
  half, Bonescythe, the all-effects item bonus), which must not raise it (review ruling A); its duration and cost mods
  still apply. Needs one two-handed weapon: EquippedItemClass 2 with the two-hander subclasses, and its cast check
  (spell_custom_white_walker_slice_and_ice) refuses an off-hand weapon. Shares Slice and Dice's place: spell_group 1322,
  rule 2. Adds DO_NOT_RESET_COMBAT_TIMERS.
- No other spell: the launched Ice Lance is the real 30455 (cast by the script inside a "launched" scope that Fingers
  of Frost's second check script and Mage::IsFrozenTarget read), and Fingers of Frost is the real 74396.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, PowerType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell, spell_group, spell_group_rule
from lib.mystic_enchants_w6 import white_walker as P

LINE_ROGUE_COMBAT = 38              # write_class_advancement.SPEC_SKILL_LINES (181: 38)
FAMILY_ROGUE = 8
SLICE_AND_DICE_D0 = 0x40000         # SpellClassMask_1: Slice and Dice 5171 (Improved Slice and Dice's readers)
FINISHER_GROUP_D2 = 0x40000         # SpellClassMask_3: every rogue finisher
ATTR0_SLICE_AND_DICE = 537198608    # 5171's Attributes (0x20050010)
ATTR1_SLICE_AND_DICE = 4195360      # 5171's AttributesEx (0x400420: FINISHING_MOVE_DURATION | NO_THREAT | 0x20)
ATTR2_SLICE_AND_DICE = 4            # 5171's AttributesEx2
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_SLICE_AND_DICE = 1342439424   # 5171's AttributesEx3 (0x50040000)
ATTR3_SUPPRESS_TARGET_PROCS = 0x20000   # SpellInfoCorrections adds it to 5171 by id; the twin carries it itself
ATTR4_SLICE_AND_DICE = 16
ATTR6_SLICE_AND_DICE = 8388612      # 0x800004
DURATION_SLICE_AND_DICE = 185       # 6 sec (21 max)
TOOLTIP_SLICE_AND_DICE = 164        # stock SpellDescriptionVariables: glyph and mult
CU_POSITIVE_EFF0_EFF1 = 0x6000000   # an enemy-targeted DUMMY frame plus a self aura reads as a buff (En Garde, R14)
ITEM_CLASS_WEAPON = 2
TWO_HANDED_WEAPONS = (1 << 1) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 10)  # axe, mace, polearm, sword, staff
CR_CRIT_MELEE = 8
STAT_INTELLECT = 3
PREVENTION_PACIFY = 2
GCD_CATEGORY = 133
GCD_MS = 1000
SPELL_LEVEL = 10                    # Slice and Dice's
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_CASTER = 1
VISUAL_SLICE_AND_DICE = 254         # Slice and Dice 5171's


def _duration_table() -> str:
    lines = [f'   {n} point{"  " if n == 1 else "s"}: ${{({6 + 3 * n}+$<glyph>)*(100+$<mult>)/100}} seconds'
             for n in range(1, 6)]
    return '\r\n'.join(lines)


slice_and_ice_227411 = spell(
    id=P.SPELL_SLICE_AND_ICE, name='Slice and Ice', school=School.NORMAL, attributes=ATTR0_SLICE_AND_DICE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, power_type=PowerType.ENERGY,
    mana_cost=P.SLICE_AND_DICE_ENERGY, mana_cost_pct=0, range_yards=100.0, duration_ms=6000,
    effects=[
        Effect(type=EffectType.DUMMY, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.APPLY_AURA, base_points=P.INTELLECT_TO_CRIT_PCT - 1,
               implicit_target_a=TARGET_UNIT_CASTER, apply_aura=AuraType.MOD_RATING_FROM_STAT,
               misc_value=1 << CR_CRIT_MELEE),
    ],
    spell_icon_id=P.ICON_SLICE_AND_ICE,
    notes='Classless enchants W6, White Walker: taught while the enchant is on (rogue tab Combat); cast only while '
          'clause 1 is usable and one two-handed weapon is held with nothing in the off hand '
          '(spell_custom_white_walker_slice_and_ice). Slice and Dice 5171 (counts as it: OriginalOf) with EFFECT_1 '
          'MOD_RATING_FROM_STAT: 20% [start] of Intellect as melee crit rating, no haste. Same family and class bits, '
          'cost, finisher frame and duration (idx 185 + 3 sec per point), GCD, SDV 164, plus SUPPRESS_TARGET_PROCS '
          '(the core adds it to 5171 by id) and DO_NOT_RESET_COMBAT_TIMERS. EquippedItemClass 2 with the two-hander '
          'subclasses: the core removes the buff when the two-hander comes off. Shares Slice and Dice\'s place '
          '(spell_group 1322, rule 2). Envenom refreshes it instead of adding Slice and Dice '
          '(spell_rogue_assassination).',
    raw_overrides=kit_raw(
        f'Finishing move that turns {P.INTELLECT_TO_CRIT_PCT}% of your Intellect into melee critical strike rating. '
        + P.WEAPONS_TEXT + ' Lasts longer per combo point:\r\n' + _duration_table()
        + '\n\nCounts as Slice and Dice.',
        f'Melee critical strike rating increased by {P.INTELLECT_TO_CRIT_PCT}% of your Intellect.',
        instant=True, AttributesEx=ATTR1_SLICE_AND_DICE,
        AttributesEx2=ATTR2_SLICE_AND_DICE | ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx3=ATTR3_SLICE_AND_DICE | ATTR3_SUPPRESS_TARGET_PROCS, AttributesEx4=ATTR4_SLICE_AND_DICE,
        AttributesEx6=ATTR6_SLICE_AND_DICE, BaseLevel=SPELL_LEVEL, SpellLevel=SPELL_LEVEL,
        DurationIndex=DURATION_SLICE_AND_DICE, EffectMiscValueB_2=STAT_INTELLECT, EquippedItemClass=ITEM_CLASS_WEAPON,
        EquippedItemSubclass=TWO_HANDED_WEAPONS, PreventionType=PREVENTION_PACIFY, ProcChance=101,
        SpellClassSet=FAMILY_ROGUE, SpellClassMask_1=SLICE_AND_DICE_D0, SpellClassMask_3=FINISHER_GROUP_D2,
        SpellDescriptionVariableID=TOOLTIP_SLICE_AND_DICE, SpellPriority=50, SpellVisualID_1=VISUAL_SLICE_AND_DICE,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(slice_and_ice_227411, 'spell_custom_white_walker_slice_and_ice')
custom_attr(slice_and_ice_227411, CU_POSITIVE_EFF0_EFF1)

# Slice and Dice's place: Slice and Ice and Slice and Dice (every stock rank) are one per caster; the newer one
# replaces the older (rule 2, as Harbinger's 1320 and Dark Ranger's 1321).
spell_group(P.GROUP_SLICE_AND_DICE, *P.SLICE_AND_DICE_RANKS, slice_and_ice_227411)
spell_group_rule(P.GROUP_SLICE_AND_DICE, stack_rule=2,
                 description='Slice and Dice and its twins (Slice and Ice): one per caster')

# The lances and the Fingers of Frost roll: beside the stock scripts and the other enchants' bindings on these spells
# (a landed crit of Sinister Strike, Eviscerate or a twin of either; Knight of the Eclipse's Eclipse Strike counts as
# Sinister Strike).
for _strike in (P.SINISTER_STRIKE, P.EVISCERATE, P.ECLIPSE_STRIKE):
    scripted_by(_strike, 'spell_custom_white_walker_strike')

# A launched Ice Lance travels: its hit enters the "launched" scope again (BeforeHit to AfterHit), so the procs of the
# hit (Frozen Core's capstone) read no Fingers of Frost charge either (W6 review finding 3).
scripted_by(P.ICE_LANCE, 'spell_custom_white_walker_ice_lance')

# A launched Ice Lance never spends a Fingers of Frost charge: a second check script on the charges, beside
# spell_mage_fingers_of_frost and Fingers of Death's grant hook.
scripted_by(P.FINGERS_OF_FROST, 'spell_custom_white_walker_fingers_of_frost')

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, LINE_ROGUE_COMBAT)

white_walker_227410 = kit.enchant_aura(
    P.SPELL_WHITE_WALKER_AURA, 'White Walker',
    f'Teaches you Slice and Ice, which counts as Slice and Dice: a finishing move for one two-handed weapon that turns '
    f'{P.INTELLECT_TO_CRIT_PCT}% of your Intellect into melee critical strike rating instead of haste. While it is '
    'on you, Sinister Strike and Eviscerate critical strikes launch an Ice Lance at the target, and Eviscerate has a '
    f'{P.FINGERS_PCT_PER_POINT}% chance per combo point to give you Fingers of Frost.',
    icon=P.ICON_ENCHANT, school=School.FROST,
    notes='Classless enchants W6, White Walker: the slotted enchant aura (hidden, never saved). Its removal takes the '
          'player\'s Slice and Ice away.',
)
scripted_by(white_walker_227410, 'spell_custom_white_walker_enchant')
