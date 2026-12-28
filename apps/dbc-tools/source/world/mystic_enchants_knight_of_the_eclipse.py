"""
Classless enchants W6, Knight of the Eclipse: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Knight of the Eclipse). Ids,
numbers and definitions: `lib/mystic_enchants_w6/knight_of_the_eclipse.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_knight_of_the_eclipse.cpp`.

- 227390: the hidden aura of the slotted enchant. Its removal takes Solar Knight and Lunar Knight away.
- 227391 Eclipse Strike (taught, rogue tab Combat, counts as Sinister Strike 1752): Sinister Strike's row as Arcane and
  Nature (SchoolMask 72). Same family and class bits (d0 0x800002, d2 0x80000), 40 energy, 1 combo point, any melee
  weapon, melee range, 1 sec GCD, DefenseType MELEE, the same three effects and potency (185% weapon damage plus the
  flat part, then the combo point) and the same tooltip variables (SDV 1350: Improved Sinister Strike x Surprise
  Attacks). Adds DO_NOT_RESET_COMBAT_TIMERS. Bound to Sinister Strike's three talent scripts (Blindside, the Combat
  second strike and Opportunity, Master of Shadows) and to the enchant's own two (the cast check, the Eclipse hit).
- 227392 Solar Knight / 227393 Lunar Knight: clause 3's visible stacks, up to 2, 15 sec (default). The next Wrath or
  Starfire cast (not triggered) spends every stack for 50% more damage per stack [start]
  (spell_custom_knight_of_the_eclipse_payoff on Wrath 5176, Starfire 2912 and Astral Flare 226601).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, PowerType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w6 import knight_of_the_eclipse as P

LINE_ROGUE_COMBAT = 38              # write_class_advancement.SPEC_SKILL_LINES (181: 38)
FAMILY_ROGUE = 8
ASTRAL = School.ARCANE | School.NATURE
SINISTER_STRIKE_D0 = 0x800002       # SpellClassMask_1: Sinister Strike 1752's
DIRECT_BUILDER_GROUP_D2 = 0x80000   # SpellClassMask_3: the single-strike builder group (Seal Fate's row)
ATTR0_STRIKE = 327696               # Sinister Strike 1752's Attributes (0x50010)
ATTR1_STRIKE = 134218240            # Sinister Strike 1752's AttributesEx (0x8000200)
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_STRIKE = 1024                 # Sinister Strike 1752's AttributesEx3 (0x400, REQUIRES_MAIN_HAND)
ITEM_CLASS_WEAPON = 2
ANY_MELEE_WEAPON = 173555           # Sinister Strike's: every melee weapon, two-handers included
DMG_CLASS_MELEE = 2
PREVENTION_PACIFY = 2
RANGE_INDEX_MELEE = 2
GCD_CATEGORY = 133
GCD_MS = 1000                       # the rogue GCD (Sinister Strike's)
SPELL_LEVEL = 1                     # Sinister Strike's
TARGET_UNIT_TARGET_ENEMY = 6
TOOLTIP_SINISTER_STRIKE = 1350      # SpellDescriptionVariables: ssmult (source/classes/rogue/rogue_combat.py)
VISUAL_MOONFIRE = 1263              # Moonfire 8921's

eclipse_strike_227391 = spell(
    id=P.SPELL_ECLIPSE_STRIKE, name='Eclipse Strike', school=ASTRAL, attributes=ATTR0_STRIKE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, power_type=PowerType.ENERGY, mana_cost=P.STRIKE_ENERGY, mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=P.STRIKE_WEAPON_PCT,
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, sp_potency=P.STRIKE_FLAT_POTENCY, potency_kind='direct',
               time_basis_ms=1500, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.ADD_COMBO_POINTS, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_ECLIPSE_STRIKE,
    notes='Classless enchants W6, Knight of the Eclipse: taught while the enchant is on (rogue tab Combat); cast only '
          'while clause 1 is usable (spell_custom_knight_of_the_eclipse_strike). Sinister Strike 1752 (counts as it: '
          'OriginalOf) as Arcane and Nature: same family and class bits, cost, combo point, weapons, range, GCD, '
          'DefenseType MELEE (melee hit and crit), effect layout and potency, tooltip variables SDV 1350. Its school '
          'is not Physical, so armor and Physical-only modifiers skip it (decision 2: weapon damage in another '
          'school). DO_NOT_RESET_COMBAT_TIMERS. Bound to Sinister Strike\'s talent scripts (the Blood Arrow ruling) '
          'and to spell_custom_knight_of_the_eclipse_hit (the Eclipse trigger, the Knight stacks). Moonfire\'s look.',
    raw_overrides=kit_raw(
        'An instant strike that causes ${$s1*$<ssmult>}% weapon damage plus {pot2.avg*ssmult} as Arcane and Nature '
        'damage. It ignores armor. Awards 1 combo point. ' + P.WEAPONS_TEXT + '\n\nCounts as Sinister Strike: your '
        'Sinister Strike talents affect it.',
        instant=True, AttributesEx=ATTR1_STRIKE, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx3=ATTR3_STRIKE, BaseLevel=SPELL_LEVEL, SpellLevel=SPELL_LEVEL, DefenseType=DMG_CLASS_MELEE,
        EquippedItemClass=ITEM_CLASS_WEAPON, EquippedItemSubclass=ANY_MELEE_WEAPON, FacingCasterFlags=1,
        PreventionType=PREVENTION_PACIFY, ProcChance=101, RangeIndex=RANGE_INDEX_MELEE, SpellClassSet=FAMILY_ROGUE,
        SpellClassMask_1=SINISTER_STRIKE_D0, SpellClassMask_3=DIRECT_BUILDER_GROUP_D2,
        SpellDescriptionVariableID=TOOLTIP_SINISTER_STRIKE, SpellVisualID_1=VISUAL_MOONFIRE,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
for _script in P.SINISTER_STRIKE_SCRIPTS:
    scripted_by(eclipse_strike_227391, _script)
scripted_by(eclipse_strike_227391, 'spell_custom_knight_of_the_eclipse_strike')
scripted_by(eclipse_strike_227391, 'spell_custom_knight_of_the_eclipse_hit')


def _knight(spell_id: int, name: str, icon: int, payoff: str, notes: str):
    """A Knight buff: visible stacks on the player, one DUMMY whose value is the percent per stack, not saved."""
    buff = spell(
        id=spell_id, name=name, school=ASTRAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=0.0, duration_ms=P.KNIGHT_DURATION_S * 1000,
        effects=[kit.self_aura(AuraType.DUMMY, P.KNIGHT_PCT_PER_STACK)], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(
            f'Your next {payoff} deals $s1% more damage per stack.',
            f'Your next {payoff} deals $s1% more damage per stack.',
            instant=True, AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
            CumulativeAura=P.KNIGHT_MAX_STACKS),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


solar_knight_227392 = _knight(
    P.SPELL_SOLAR_KNIGHT, 'Solar Knight', P.ICON_SOLAR_KNIGHT, 'Wrath',
    'Classless enchants W6, Knight of the Eclipse: clause 3. Each Eclipse Strike hit during Solar Eclipse 48517 adds a '
    'stack (up to 2, refreshed, 15 sec default). The next Wrath (or twin) the player casts, not triggered, spends '
    'every stack: 50% more damage per stack [start], EFFECT_0\'s value read in C++. Not saved, gone on death and with the '
    'enchant aura.',
)

lunar_knight_227393 = _knight(
    P.SPELL_LUNAR_KNIGHT, 'Lunar Knight', P.ICON_LUNAR_KNIGHT, 'Starfire',
    'Classless enchants W6, Knight of the Eclipse: clause 3. Each Eclipse Strike hit during Lunar Eclipse 48518 adds a '
    'stack (up to 2, refreshed, 15 sec default). The next Starfire (or Astral Flare) the player casts, not triggered, '
    'spends every stack: 50% more damage per stack [start]. Its cleave 200337 is another spell and gets nothing. Not '
    'saved, gone on death and with the enchant aura.',
)

# The payoff, beside the stock and enchant scripts already on these spells: a cast (not triggered) spends the stacks.
for _payoff in (P.WRATH, P.STARFIRE, P.ASTRAL_FLARE):
    scripted_by(_payoff, 'spell_custom_knight_of_the_eclipse_payoff')

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, LINE_ROGUE_COMBAT)

knight_of_the_eclipse_227390 = kit.enchant_aura(
    P.SPELL_KNIGHT_OF_THE_ECLIPSE_AURA, 'Knight of the Eclipse',
    'Teaches you Eclipse Strike, which counts as Sinister Strike: its damage as Arcane and Nature, ignoring armor. Its '
    'hits trigger whichever Eclipse is ready, on your Eclipse talent\'s rules. During Solar Eclipse they give Solar '
    f'Knight, during Lunar Eclipse Lunar Knight: your next Wrath or Starfire deals {P.KNIGHT_PCT_PER_STACK}% more '
    f'per stack, up to {P.KNIGHT_MAX_STACKS}.',
    icon=P.ICON_ENCHANT, school=ASTRAL,
    notes='Classless enchants W6, Knight of the Eclipse: the slotted enchant aura (hidden, never saved). Its removal '
          'takes Solar Knight and Lunar Knight away.',
)
scripted_by(knight_of_the_eclipse_227390, 'spell_custom_knight_of_the_eclipse_enchant')
