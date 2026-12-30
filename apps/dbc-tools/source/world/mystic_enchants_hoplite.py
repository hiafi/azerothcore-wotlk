"""
Classless enchants W11, Hoplite: the spells (`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md`
section 4, Hoplite (warrior with spear and shield)). Ids, numbers and definitions: `lib/mystic_enchants_w11/hoplite.py`.
Shared pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_hoplite.cpp`.

- 228300: the hidden aura of the slotted enchant.
- 228301 Thrust (taught, rogue tab Combat, counts as Sinister Strike 1752): 45 energy, 100% weapon damage, 1 combo
  point. Sinister Strike's class bits, talent scripts, tooltip variables and rogue GCD.
- 228302 Shield Strike (taught, warrior tab Protection, counts as Shield Slam 23922): 20 rage finisher, 30% of Shield
  Slam's potency per combo point, 2 sec off Bloodrage per point spent. Shield Slam's class bits and scripts; no
  cooldown, no category 1209 (so no block value part and no shared cooldown), no spell_threat row.
- 228303 Phalanx Stance: the visible state, on exactly while Battle Stance, polearm and shield hold.

One row holds one item class: Thrust asks for the polearm, Shield Strike for the shield, and the script
`spell_custom_hoplite_ability` checks the other item. Battle Stance is each row's own stance mask.
"""

from lib import mystic_enchants_kit as kit
from lib import potency
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, PowerType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w11 import hoplite as P

LINE_ROGUE_COMBAT, LINE_WARRIOR_PROTECTION = 38, 257    # write_class_advancement.SPEC_SKILL_LINES
FAMILY_WARRIOR, FAMILY_ROGUE = 4, 8
ATTR0_STRIKE = 327696                   # Sinister Strike's and Shield Slam's Attributes (0x50010)
ATTR1_STRIKE = 134218240                # their AttributesEx (0x8000200)
ATTR1_FINISHING_MOVE_DAMAGE = 0x00100000
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_REQUIRES_MAIN_HAND = 0x400
ITEM_CLASS_WEAPON, ITEM_CLASS_ARMOR = 2, 4
SUBCLASS_POLEARM, SUBCLASS_SHIELD = 1 << 6, 1 << 6
STANCES_BATTLE = 0x10000                # form 17, Battle Stance only
DMG_CLASS_MELEE = 2
PREVENTION_PACIFY = 2
RANGE_INDEX_MELEE = 2
GCD_CATEGORY = 133
TOOLTIP_SINISTER_STRIKE = 1350          # SpellDescriptionVariables: ssmult (source/classes/rogue/rogue_combat.py)
VISUAL_SINISTER_STRIKE, VISUAL_SHIELD_SLAM = 253, 42
SHIELD_SLAM_LEVEL = 40

NEEDS = 'Needs Battle Stance, a polearm and a shield.'


def _ability(spell_id: int, name: str, *, power: PowerType, cost: int, effects: list[Effect], icon: int, text: str,
             notes: str, **raw):
    """What both abilities share: Physical, instant, melee range, Battle Stance only, no cooldown and no category."""
    ability = spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=ATTR0_STRIKE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, power_type=power, mana_cost=cost, mana_cost_pct=0, range_yards=5.0, effects=effects,
        spell_icon_id=icon, notes=f'Classless enchants W11, Hoplite: {notes} DO_NOT_RESET_COMBAT_TIMERS.',
        raw_overrides=kit_raw(text, instant=True, **{
            'AttributesEx2': ATTR2_DO_NOT_RESET_COMBAT_TIMERS, 'DefenseType': DMG_CLASS_MELEE, 'FacingCasterFlags': 1,
            'PreventionType': PREVENTION_PACIFY, 'ProcChance': 101, 'RangeIndex': RANGE_INDEX_MELEE,
            'ShapeshiftMask': STANCES_BATTLE, 'StartRecoveryCategory': GCD_CATEGORY, **raw}),
    )
    scripted_by(ability, 'spell_custom_hoplite_ability')
    return ability


_ENEMY = dict(implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)

thrust_228301 = _ability(
    P.SPELL_THRUST, 'Thrust', power=PowerType.ENERGY, cost=P.THRUST_ENERGY, effects=[
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=P.THRUST_WEAPON_PCT, **_ENEMY),
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, base_points=-1, **_ENEMY),    # no flat part
        Effect(type=EffectType.ADD_COMBO_POINTS, **_ENEMY),
    ], icon=P.ICON_THRUST,
    text='An instant thrust that causes ${$s1*$<ssmult>}% weapon damage.  Awards 1 combo point.  '
         f'{NEEDS}\n\nCounts as Sinister Strike.',
    notes='Sinister Strike 1752 (OriginalOf) with its own cost and weapon percent and no flat part: its class bits, '
          'effect layout, GCD, visual, tooltip variables SDV 1350 and scripts. The row asks for the polearm.',
    AttributesEx=ATTR1_STRIKE, AttributesEx3=ATTR3_REQUIRES_MAIN_HAND, BaseLevel=1, SpellLevel=1,
    EquippedItemClass=ITEM_CLASS_WEAPON, EquippedItemSubclass=SUBCLASS_POLEARM, SpellClassSet=FAMILY_ROGUE,
    SpellClassMask_1=0x800002, SpellClassMask_3=0x80000, SpellDescriptionVariableID=TOOLTIP_SINISTER_STRIKE,
    SpellVisualID_1=VISUAL_SINISTER_STRIKE, StartRecoveryTime=1000,
)
scripted_by(thrust_228301, *P.SINISTER_STRIKE_SCRIPTS)

# The damage of one combo point as text: the client has no placeholder for it. The server resolves the per point line
# without a mid-roll (periodic), at the effect's direct time basis.
_POINT = '${' + potency.tooltip_expression(potency.resolve(
    potency.PotencyEffect(ap_potency=P.SHIELD_STRIKE_CP_POTENCY, kind=potency.KIND_PERIODIC, t_ms=1500.0),
    spell_level=SHIELD_SLAM_LEVEL)) + '}'

shield_strike_228302 = _ability(
    P.SPELL_SHIELD_STRIKE, 'Shield Strike', power=PowerType.RAGE, cost=P.SHIELD_STRIKE_RAGE * 10, effects=[
        Effect(type=EffectType.DUMMY, **_ENEMY),    # Shield Slam's dispel: only its place, modifiers name effect 2
        Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=0.0, cp_ap_potency=P.SHIELD_STRIKE_CP_POTENCY,
               potency_kind='direct', time_basis_ms=1500, **_ENEMY),
    ], icon=P.ICON_SHIELD_STRIKE,
    text=f'Finishing move that slams the target with your shield, causing {_POINT} damage per combo point.  Takes '
         f'{P.BLOODRAGE_CUT_S} sec off the remaining cooldown of Bloodrage per combo point.  {NEEDS}'
         '\n\nCounts as Shield Slam.',
    notes='Shield Slam 23922 (OriginalOf) as a finisher: its class bits, GCD, visual and scripts, the damage on effect '
          '2 as there. Without the dispel, the cooldown, category 1209 and the spell_threat row, so it takes no block '
          'value and never locks Shield Slam. The row asks for the shield. spell_custom_hoplite_shield_strike cuts '
          'Bloodrage 2687 on a landed hit.',
    AttributesEx=ATTR1_STRIKE | ATTR1_FINISHING_MOVE_DAMAGE, BaseLevel=SHIELD_SLAM_LEVEL, SpellLevel=SHIELD_SLAM_LEVEL,
    EquippedItemClass=ITEM_CLASS_ARMOR, EquippedItemSubclass=SUBCLASS_SHIELD, SpellClassSet=FAMILY_WARRIOR,
    SpellClassMask_2=0x200, SpellClassMask_3=0x8, SpellVisualID_1=VISUAL_SHIELD_SLAM, StartRecoveryTime=1500,
)
scripted_by(shield_strike_228302, *P.SHIELD_SLAM_SCRIPTS, 'spell_custom_hoplite_shield_strike')

_PHALANX_TEXT = 'You can use Thrust and Shield Strike.'

phalanx_stance_228303 = spell(
    id=P.SPELL_PHALANX_STANCE, name='Phalanx Stance', school=School.NORMAL, attributes=kit.ATTR0_NO_AURA_CANCEL,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1, effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=P.ICON_PHALANX,
    notes='Classless enchants W11, Hoplite: the visible state, put on and taken off by MysticEnchants::Hoplite::Sync. '
          'It holds no effect and is no tank mark (Hero::TANK_AURAS). Not saved, not cancelable.',
    raw_overrides=kit_raw(
        _PHALANX_TEXT, _PHALANX_TEXT, instant=True, DurationIndex=kit.DURATION_INFINITE,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx2=kit.ATTR2_ALLOW_DEAD_TARGET,
        AttributesEx3=kit.ATTR3_ALLOW_AURA_WHILE_DEAD | kit.ATTR3_SUPPRESS_CASTER_PROCS,
        AttributesEx4=kit.ATTR4_ALLOW_ENTERING_ARENA),
)
custom_attr(phalanx_stance_228303, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

hoplite_228300 = kit.enchant_aura(
    P.SPELL_HOPLITE_AURA, 'Hoplite',
    'You can wear a shield beside a polearm. With both, Battle Stance is a Phalanx Stance, in which you can use Thrust '
    'and Shield Strike. Thrust costs energy, awards a combo point and counts as Sinister Strike. Shield Strike is a '
    'finishing move that costs rage and counts as Shield Slam: it also takes '
    f'{P.BLOODRAGE_CUT_S} sec off Bloodrage\'s cooldown per combo point.',
    icon=P.ICON, school=School.NORMAL,
    notes='Classless enchants W11, Hoplite: the slotted enchant aura.',
)
scripted_by(hoplite_228300, 'spell_custom_hoplite')

_thrust, _shield_strike = P.ADDED_SPELLS
kit.taught_spell_rows(_thrust, LINE_ROGUE_COMBAT)
kit.taught_spell_rows(_shield_strike, LINE_WARRIOR_PROTECTION)
