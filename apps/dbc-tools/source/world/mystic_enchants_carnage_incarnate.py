"""
Classless enchants W7, Carnage Incarnate: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-
MAPPING.md` section 4, Carnage Incarnate (Bear x Arms)). Ids, numbers and definitions:
`lib/mystic_enchants_w7/carnage_incarnate.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_carnage_incarnate.cpp`.

- 227760: the hidden aura of the slotted enchant, with the bear gate.
- 227761 Rend (Carnage) (taught, druid tab Feral, counts as Rend 772): Rend's row, usable as a bear (Stances 0x90, the
  forms of every bear ability) and without a weapon. It keeps Rend's class bit, so Taste for Blood rolls on it and the
  Arms Rend talents apply, and Rend's script. One Rend per caster on a target: spell_group 1323, rule 2.
- 227762 Empowered Swipe: put up by a Taste for Blood proc (the apply of 204403) in form 8. +100% threat of Swipe
  (Bear); the Swipe that reads it draws Blood and takes it off.
- 227763 Blood: up to 12 stacks. The twelfth spends them for 227764.
- 227764 Carnage Incarnate: 10 sec, 15% less Physical damage taken; each second the script heals and casts 227765.
- 227765: the damage each second, to enemies within 8 yd already in the fight. Threat x1.5.
- 227766: the heal's combat log row.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, PowerType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell, spell_group, spell_group_rule
from lib.mystic_enchants_w7 import carnage_incarnate as P

FAMILY_WARRIOR, FAMILY_DRUID = 4, 7
REND_D0 = 0x20                      # SpellClassMask_1: Rend 772
SWIPE_BEAR_D1 = 0x100000            # SpellClassMask_2: Swipe (Bear) 779
STANCES_BEAR = 0x90                 # forms 5 and 8: Maul, Mangle, Swipe and Lacerate
ATTR0_BEAR_ABILITY = 0x40010        # Rend's Attributes less NOT_SHAPESHIFTED (0x10000); Swipe (Bear)'s own
ATTR0_NO_ACTIVE_DEFENSE = 0x00200000    # never dodged, parried or blocked (Dragon Fury 227112's)
ATTR1_REND = 134218240              # Rend 772's AttributesEx
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR6_REND = 8388608                # Rend 772's AttributesEx6
MECHANIC_BLEED = 15
TOOLTIP_IMPROVED_REND = 1388        # SpellDescriptionVariables: ir (source/classes/warrior/warrior_spells.py)
DMG_CLASS_MELEE = 2
PREVENTION_PACIFY = 2
RANGE_INDEX_MELEE = 2
GCD_CATEGORY, GCD_MS = 133, 1500
REND_LEVEL, SWIPE_LEVEL = 4, 16     # the potency anchors
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_SRC_CASTER, TARGET_UNIT_SRC_AREA_ENEMY = 22, 15
SCHOOL_MASK_PHYSICAL = 1
VISUAL_LACERATE = 8146              # Lacerate 33745's: a bear's swing
VISUAL_ENRAGE = 47                  # Blood Frenzy's and Bloodrage's look
VISUAL_BLOOD = 5119                 # Hemorrhage's, as Blood and Guts' splash

rend_carnage_227761 = spell(
    id=P.SPELL_REND_CARNAGE, name='Rend (Carnage)', school=School.NORMAL, mechanic=MECHANIC_BLEED,
    attributes=ATTR0_BEAR_ABILITY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, power_type=PowerType.RAGE,
    mana_cost=100, mana_cost_pct=0, range_yards=5.0, duration_ms=15000,
    effects=[Effect(type=EffectType.APPLY_AURA, ap_potency=7.6899, potency_kind='periodic', mechanic=MECHANIC_BLEED,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=3000)],
    spell_icon_id=P.ICON_REND_CARNAGE,
    notes='Classless enchants W7, Carnage Incarnate: taught while the enchant is on (druid tab Feral); cast only by a '
          'player who knows Swipe (Bear) (spell_custom_carnage_incarnate_rend). Rend 772 (counts as it: OriginalOf) '
          'with the same family, class bit, cost, potency, duration, bleed mechanics, GCD and tooltip variables SDV '
          '1388. Differs: Stances 0x90 in place of NOT_SHAPESHIFTED, no weapon (EquippedItemClass -1, no '
          'REQUIRES_MAIN_HAND_WEAPON), DO_NOT_RESET_COMBAT_TIMERS, Lacerate\'s look. A lib test keeps the potency '
          'equal to Rend\'s. Bound to Rend\'s talent script spell_warr_rend_arms (the Blood Arrow ruling).',
    raw_overrides=kit_raw(
        'Wounds the target, causing it to bleed for {pot1*ir} every $t1 sec for $d. Usable in Bear Form, Dire '
        'Bear Form and Bestial Fury. Needs no weapon.\n\nCounts as Rend: your Rend talents affect it.', 'Bleeding.',
        instant=True, AttributesEx=ATTR1_REND, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx6=ATTR6_REND, BaseLevel=REND_LEVEL, SpellLevel=REND_LEVEL, DefenseType=DMG_CLASS_MELEE,
        EquippedItemClass=-1, FacingCasterFlags=1, PreventionType=PREVENTION_PACIFY, ProcChance=101,
        RangeIndex=RANGE_INDEX_MELEE, ShapeshiftMask=STANCES_BEAR, SpellClassSet=FAMILY_WARRIOR,
        SpellClassMask_1=REND_D0, SpellDescriptionVariableID=TOOLTIP_IMPROVED_REND, SpellVisualID_1=VISUAL_LACERATE,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(rend_carnage_227761, 'spell_warr_rend_arms', 'spell_custom_carnage_incarnate_rend')

# Rend's place: Rend (every client rank) and Rend (Carnage) are one per caster; the newer one replaces the older.
spell_group(P.GROUP_REND, *P.REND_RANKS, rend_carnage_227761)
spell_group_rule(P.GROUP_REND, stack_rule=2, description='Rend and its twins (Rend (Carnage)): one per caster')

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_DRUID_FERAL)

empowered_swipe_227762 = kit.threat_window(
    P.SPELL_EMPOWERED_SWIPE, 'Empowered Swipe', P.SWIPE_THREAT_PCT, family=FAMILY_DRUID,
    masks=(0, SWIPE_BEAR_D1, 0), duration_ms=P.EMPOWERED_DURATION_S * 1000, icon=P.ICON_EMPOWERED_SWIPE,
    text='Your next Swipe in Bear Form or Dire Bear Form causes $s1% more threat and draws 1 Blood from each enemy it '
         'hits.',
    notes='Classless enchants W7, Carnage Incarnate: from a Taste for Blood proc in form 8 '
          '(spell_custom_carnage_incarnate_taste). No charges: spell_custom_carnage_incarnate_swipe reads it in '
          'BeforeCast and removes it in AfterCast. Not saved.',
)


def _self_buff(spell_id: int, name: str, duration_s: int, effects: list[Effect], icon: int, text: str, notes: str,
               **raw):
    buff = spell(
        id=spell_id, name=name, school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_s * 1000, effects=effects,
        spell_icon_id=icon, notes=f'Classless enchants W7, Carnage Incarnate: {notes} Not saved.',
        raw_overrides=kit_raw(text, text, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, **raw),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


blood_227763 = _self_buff(
    P.SPELL_BLOOD, 'Blood', P.BLOOD_DURATION_S, [kit.self_aura(AuraType.DUMMY, 0)], P.ICON_BLOOD,
    f'At {P.MAX_BLOOD} Blood you become Carnage Incarnate.',
    'one stack per enemy an empowered Swipe hits (spell_custom_carnage_incarnate_swipe); each gain refreshes it.',
    CumulativeAura=P.MAX_BLOOD,
)

carnage_pulse_227765 = spell(
    id=P.SPELL_CARNAGE_PULSE, name='Carnage Incarnate', school=School.NORMAL, attributes=ATTR0_NO_ACTIVE_DEFENSE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=P.PULSE_RADIUS_YARDS,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.PULSE_AP_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_SRC_CASTER, implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY,
                    radius_yards=P.PULSE_RADIUS_YARDS)],
    spell_icon_id=P.ICON_PULSE,
    notes='Classless enchants W7, Carnage Incarnate: cast on the player each second of 227764 (triggered). 10% attack '
          'power [start] Physical. Melee class with NO_ACTIVE_DEFENSE (Dragon Fury\'s shape: each enemy rolls hit and '
          'crit, armor applies). Family 0, no class mask, suppresses the caster\'s procs: it draws no Blood and '
          'empowers nothing. spell_custom_carnage_incarnate_pulse keeps it to enemies already in the fight.',
    raw_overrides=kit_raw(
        'Deals {pot1} Physical damage to enemies in combat within $a1 yards.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=DMG_CLASS_MELEE, PreventionType=PREVENTION_PACIFY,
        ProcChance=101, SpellLevel=SWIPE_LEVEL, SpellVisualID_1=VISUAL_BLOOD),
)
scripted_by(carnage_pulse_227765, 'spell_custom_carnage_incarnate_pulse')
kit.threat_row(carnage_pulse_227765, P.PULSE_THREAT)

_PULSE = pot_text(carnage_pulse_227765, variant='avg')

carnage_incarnate_state_227764 = _self_buff(
    P.SPELL_CARNAGE_INCARNATE, 'Carnage Incarnate', P.STATE_DURATION_S,
    [kit.self_aura(AuraType.MOD_DAMAGE_PERCENT_TAKEN, -P.PHYSICAL_TAKEN_PCT, misc_value=SCHOOL_MASK_PHYSICAL),
     kit.self_aura(AuraType.PERIODIC_DUMMY, P.HEAL_PCT, amplitude=1000)],
    P.ICON,
    f'Physical damage taken reduced by {P.PHYSICAL_TAKEN_PCT}%. Each second, you heal $s2% of your maximum health and '
    f'deal {_PULSE} Physical damage to enemies in combat within {P.PULSE_RADIUS_YARDS:g} yards.',
    '12 Blood spent. EFFECT_2 ticks each second; spell_custom_carnage_incarnate_state heals its amount as a percent of '
    'maximum health and casts 227765.',
    SpellVisualID_1=VISUAL_ENRAGE,
)
scripted_by(carnage_incarnate_state_227764, 'spell_custom_carnage_incarnate_state')

carnage_heal_227766 = kit.self_heal(
    P.SPELL_CARNAGE_HEAL, 'Carnage Incarnate', 'Heals you for a share of your maximum health.', school=School.NORMAL,
    icon=P.ICON, notes='Classless enchants W7, Carnage Incarnate: the combat log row of 227764\'s heal. Never cast.',
)

carnage_incarnate_227760 = kit.enchant_aura(
    P.SPELL_CARNAGE_INCARNATE_AURA, 'Carnage Incarnate',
    'Teaches you Rend (Carnage), a bleed you can use as a bear. Counts as Rend. In Bear Form or Dire Bear Form, Taste '
    f'for Blood empowers your next Swipe: ${P.SPELL_EMPOWERED_SWIPE}s1% more threat and 1 Blood from each enemy hit. '
    f'At {P.MAX_BLOOD} Blood you become Carnage Incarnate for ${P.SPELL_CARNAGE_INCARNATE}d: '
    f'{P.PHYSICAL_TAKEN_PCT}% less Physical damage taken, and each second you heal ${P.SPELL_CARNAGE_INCARNATE}s2% of '
    f'your maximum health and deal {_PULSE} Physical damage to enemies in combat within '
    f'{P.PULSE_RADIUS_YARDS:g} yards.',
    icon=P.ICON, school=School.NORMAL,
    notes='Classless enchants W7, Carnage Incarnate: the slotted enchant aura. The bear gate ends the empowered Swipe '
          'and the state outside form 8; its removal takes the Blood too.',
)
kit.bear_gate(carnage_incarnate_227760)

scripted_by(P.OVERPOWER_CHARGE, 'spell_custom_carnage_incarnate_taste')
for _swipe in P.SWIPE_BEAR_RANKS:
    scripted_by(_swipe, 'spell_custom_carnage_incarnate_swipe')
