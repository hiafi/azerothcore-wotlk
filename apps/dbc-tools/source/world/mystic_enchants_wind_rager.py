"""
Classless enchants W4, Wind Rager: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 4, Wind Rager). Ids, numbers and definitions: `lib/mystic_enchants_w4/wind_rager.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_wind_rager.cpp`.

- 227130: the hidden aura of the slotted enchant. Its `spell_proc` row (family 0 plus a C++ check) is every direct
  Physical hit you land, melee swings and melee-class spells, triggered ones too (Execute's damage 20647, Whirlwind's
  off hand): 10%, once every 6 sec, a charge of Calm Before the Storm (clause 2), none while 2 are held. Its removal
  takes every Wind Rager aura away.
- 227131 / 227132 Wind Strike (taught, warrior tab Fury): the button strikes with the main hand, then casts the
  off-hand strike when the warrior holds an off-hand weapon (dual wield or Titan's Grip). 60% weapon damage each, as
  Nature (decision 2: a weapon strike in another school is weapon damage). 20 rage, 6 sec. Each landed hand gives 1
  Rising Winds (clause 3).
- 227133 / 227134 Hurricane Strike (taught, warrior tab Fury): the same with 90% each; no cost or cooldown, it needs
  and spends a charge of Calm Before the Storm (CasterAuraSpell 227135, so the button greys out without one).
- 227135 Calm Before the Storm: the charges, up to 2, 30 sec.
- 227136 Rising Winds: up to 10 stacks, 20 sec. Whirlwind 1680 casts (not its off hand 44949, not Bladestorm) give 2.
  At 10 they are spent (the rest carries over) for Rampant Tornado.
- 227137 Rampant Tornado: 6 sec on the warrior, a tick every second: 227138, 20% attack power Physical (decision 2:
  attack power only) to enemies within 8 yd. Family 0, melee class with no active defense, suppresses the caster's
  procs.

The strikes are family 4 with fresh bits (Wind Strike d2 b30, Hurricane Strike d2 b29) that nothing reads; they carry
no stock warrior bit (never d2 b3, the damaging-ability group), so no warrior modifier and no charged buff
(Recklessness, Bloodsurge) reaches or spends them.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, PowerType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w4 import wind_rager as P

FAMILY_WARRIOR = 4
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_SRC_CASTER = 22
TARGET_UNIT_SRC_AREA_ENEMY = 15
DMG_CLASS_MELEE = 2
PREVENTION_PACIFY = 2
ATTR0_STRIKE = 0x50010                  # the stock warrior strike buttons (IS_ABILITY and two stock bits)
ATTR0_DO_NOT_DISPLAY = 0x80             # a hidden helper
ATTR0_NO_ACTIVE_DEFENSE = 0x00200000    # never dodged, parried or blocked
ATTR1_STRIKE = 0x8000200                # Mortal Strike's AttributesEx (the Rampage frame)
ATTR3_STRIKE = 0x400                    # Mortal Strike's AttributesEx3
ATTR3_REQUIRES_OFF_HAND_WEAPON = 0x1000000  # m_attackType = OFF_ATTACK: the off-hand weapon and its modifiers
WEAPON_CLASS = 2
WEAPON_SUBCLASSES = 173555              # the stock strike buttons' EquippedItemSubclass: every melee weapon
RANGE_INDEX_MELEE = 2
MELEE_RANGE = 5.0
SCRIPT_CAST_RANGE = 50000.0             # a spell a script casts at another unit needs a real range
GCD_CATEGORY = 133
GCD_MS = 1500
SPELL_LEVEL = 1
VISUAL_WINDFURY_ATTACK = 8251           # Windfury Attack 25504's
VISUAL_STORMSTRIKE = 7660               # Stormstrike 17364's

PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x4
PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x10
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2
SCHOOL_MASK_PHYSICAL = 0x1
CALM_PROC_FLAGS = PROC_FLAG_DONE_MELEE_AUTO_ATTACK | PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS


def _strike_button(spell_id: int, name: str, pct: int, mask: int, icon: int, visual: int, desc: str, notes: str, *,
                   cooldown_ms: int, mana_cost: int, raw_more: dict | None = None):
    """A taught strike's button: the main-hand hit, the stock strike-button frame (Mortal Strike's), melee range,
    any melee weapon, on the GCD. `mana_cost` is the rage cost in tenths; `raw_more` adds raw Spell.dbc columns."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, attributes=ATTR0_STRIKE, cast_time_ms=0,
        cooldown_ms=cooldown_ms, category_cooldown_ms=0, mana_cost=mana_cost, mana_cost_pct=0,
        power_type=PowerType.RAGE, range_yards=MELEE_RANGE,
        effects=[Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=float(pct),
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(
            desc, instant=True, AttributesEx=ATTR1_STRIKE, AttributesEx3=ATTR3_STRIKE, BaseLevel=SPELL_LEVEL,
            SpellLevel=SPELL_LEVEL, DefenseType=DMG_CLASS_MELEE, EquippedItemClass=WEAPON_CLASS,
            EquippedItemSubclass=WEAPON_SUBCLASSES, FacingCasterFlags=1, PreventionType=PREVENTION_PACIFY,
            ProcChance=101, RangeIndex=RANGE_INDEX_MELEE, SpellClassSet=FAMILY_WARRIOR, SpellClassMask_3=mask,
            SpellVisualID_1=visual, StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS,
            **(raw_more or {})),
    )


def _off_hand_strike(spell_id: int, name: str, pct: int, mask: int, icon: int, visual: int, notes: str):
    """A taught strike's off-hand hit, cast (triggered) by the button's script when the warrior holds an off-hand
    weapon: hidden, no cost, a script cast's range, EquippedItemClass -1 (the script's HasOffhandWeaponForAttack is
    the gate), REQUIRES_OFF_HAND_WEAPON for the off-hand weapon and its modifiers."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, attributes=ATTR0_DO_NOT_DISPLAY, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=SCRIPT_CAST_RANGE,
        effects=[Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=float(pct),
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(
            f'Strike the target with your off-hand weapon for {pct}% weapon damage as Nature.', instant=True,
            AttributesEx3=ATTR3_REQUIRES_OFF_HAND_WEAPON, BaseLevel=SPELL_LEVEL, SpellLevel=SPELL_LEVEL,
            DefenseType=DMG_CLASS_MELEE, PreventionType=PREVENTION_PACIFY, ProcChance=101,
            SpellClassSet=FAMILY_WARRIOR, SpellClassMask_3=mask, SpellVisualID_1=visual),
    )


def _buff(spell_id: int, name: str, duration_s: int, stacks: int, icon: int, desc: str, aura_desc: str, notes: str):
    """A visible stack on the warrior: one DUMMY, not saved."""
    buff = spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_s * 1000,
        effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, CumulativeAura=stacks),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


_WEAPONS = P.WEAPONS_TEXT

wind_strike_227131 = _strike_button(
    P.SPELL_WIND_STRIKE, 'Wind Strike', P.WIND_STRIKE_PCT, P.WIND_STRIKE_D2, P.ICON_WIND_STRIKE,
    VISUAL_WINDFURY_ATTACK,
    f'Strike the target with each weapon for $s1% weapon damage as Nature. {_WEAPONS}',
    'Classless enchants W4, Wind Rager: taught while the enchant is on (warrior tab Fury); cast only while clause 1 '
    'is usable. The main-hand hit; spell_custom_wind_rager_strike casts the off-hand 227132 after it when the warrior '
    'holds an off-hand weapon, and gives 1 Rising Winds per landed hand (clause 3). 60% weapon damage as Nature, 20 '
    'rage, 6 sec. Mortal Strike\'s button frame. Family 4, d2 b30 only (read by nothing).',
    cooldown_ms=P.WIND_STRIKE_COOLDOWN_S * 1000, mana_cost=P.WIND_STRIKE_RAGE * 10,
)
scripted_by(wind_strike_227131, 'spell_custom_wind_rager_strike')

wind_strike_off_hand_227132 = _off_hand_strike(
    P.SPELL_WIND_STRIKE_OFF_HAND, 'Wind Strike', P.WIND_STRIKE_PCT, P.WIND_STRIKE_D2, P.ICON_WIND_STRIKE,
    VISUAL_WINDFURY_ATTACK,
    'Classless enchants W4, Wind Rager: Wind Strike\'s off-hand hit, 60% weapon damage as Nature, cast triggered by '
    'the button\'s script. Family 4, d2 b30 only.',
)
scripted_by(wind_strike_off_hand_227132, 'spell_custom_wind_rager_off_hand')

hurricane_strike_227133 = _strike_button(
    P.SPELL_HURRICANE_STRIKE, 'Hurricane Strike', P.HURRICANE_STRIKE_PCT, P.HURRICANE_STRIKE_D2,
    P.ICON_HURRICANE_STRIKE, VISUAL_STORMSTRIKE,
    f'Strike the target with each weapon for $s1% weapon damage as Nature. Spends a charge of Calm Before the Storm. '
    f'{_WEAPONS}',
    'Classless enchants W4, Wind Rager: taught while the enchant is on (warrior tab Fury); cast only while clause 2 '
    'is usable and a charge of Calm Before the Storm is up (CasterAuraSpell 227135), which it spends. The main-hand '
    'hit; spell_custom_wind_rager_strike casts the off-hand 227134 after it and gives 1 Rising Winds per landed hand '
    '(clause 3). 90% weapon damage as Nature, no cost or cooldown. Mortal Strike\'s button frame. Family 4, d2 b29 '
    'only (read by nothing).',
    cooldown_ms=0, mana_cost=0, raw_more={'CasterAuraSpell': P.SPELL_CALM_BEFORE_THE_STORM},
)
scripted_by(hurricane_strike_227133, 'spell_custom_wind_rager_strike')

hurricane_strike_off_hand_227134 = _off_hand_strike(
    P.SPELL_HURRICANE_STRIKE_OFF_HAND, 'Hurricane Strike', P.HURRICANE_STRIKE_PCT, P.HURRICANE_STRIKE_D2,
    P.ICON_HURRICANE_STRIKE, VISUAL_STORMSTRIKE,
    'Classless enchants W4, Wind Rager: Hurricane Strike\'s off-hand hit, 90% weapon damage as Nature, cast triggered '
    'by the button\'s script. Family 4, d2 b29 only.',
)
scripted_by(hurricane_strike_off_hand_227134, 'spell_custom_wind_rager_off_hand')

calm_before_the_storm_227135 = _buff(
    P.SPELL_CALM_BEFORE_THE_STORM, 'Calm Before the Storm', P.CALM_DURATION_S, P.CALM_MAX, P.ICON_CALM,
    'Allows a Hurricane Strike.',
    'Hurricane Strike can be used. Each Hurricane Strike spends one charge.',
    'Classless enchants W4, Wind Rager: the charges Hurricane Strike needs (its CasterAuraSpell) and spends one of. Up '
    'to 2 (CumulativeAura), 30 sec, refreshed by each new charge. The enchant aura\'s proc grants them. Not saved, '
    'and removed with the enchant aura.',
)

rising_winds_227136 = _buff(
    P.SPELL_RISING_WINDS, 'Rising Winds', P.RISING_WINDS_DURATION_S, P.RISING_WINDS_AT, P.ICON_RISING_WINDS,
    'Builds toward a Rampant Tornado.',
    f'At {P.RISING_WINDS_AT} stacks you unleash a Rampant Tornado.',
    'Classless enchants W4, Wind Rager: clause 3\'s stacks, up to 10 (CumulativeAura), 20 sec. Whirlwind casts give 2, '
    'each landed Wind Strike and Hurricane Strike hand 1; at 10 the script spends 10 (the rest carries over) and '
    'casts Rampant Tornado. Not saved, and removed with the enchant aura.',
)

TORNADO_TICK = Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.TORNADO_AP_POTENCY, potency_kind='direct',
                      time_basis_ms=P.TORNADO_TICK_S * 1000, implicit_target_a=TARGET_SRC_CASTER,
                      implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY, radius_yards=float(P.TORNADO_RADIUS))

rampant_tornado_damage_227138 = spell(
    id=P.SPELL_RAMPANT_TORNADO_DAMAGE, name='Rampant Tornado', school=School.NORMAL,
    attributes=ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, effects=[TORNADO_TICK], spell_icon_id=P.ICON_TORNADO,
    notes='Classless enchants W4, Wind Rager: a Rampant Tornado tick, every second for 6 sec: 20% attack power '
          'Physical (decision 2; time basis 1 sec, the tick\'s) to enemies within 8 yd of the warrior. Family 0 with '
          'no class mask, melee class with NO_ACTIVE_DEFENSE, suppresses the caster\'s procs (so it never grants Calm '
          'Before the Storm). SpellLevel is Whirlwind\'s (the potency anchor).',
    raw_overrides=kit_raw(
        'Deals {pot1} Physical damage to enemies within $a1 yards.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=DMG_CLASS_MELEE, ProcChance=101,
        SpellLevel=P.SPELL_LEVEL_WHIRLWIND, SpellVisualID_1=VISUAL_WINDFURY_ATTACK),
)

_TORNADO_TICK_DAMAGE = pot_text(rampant_tornado_damage_227138, effect=1)
_TORNADO_TICK_AVG = pot_text(rampant_tornado_damage_227138, effect=1, variant='avg')

rampant_tornado_227137 = spell(
    id=P.SPELL_RAMPANT_TORNADO, name='Rampant Tornado', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.TORNADO_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_TRIGGER_SPELL,
                    amplitude=P.TORNADO_TICK_S * 1000, trigger_spell=P.SPELL_RAMPANT_TORNADO_DAMAGE,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=P.ICON_TORNADO,
    notes='Classless enchants W4, Wind Rager: the tornado around the warrior, 6 sec; PERIODIC_TRIGGER_SPELL every '
          'second casts the tick 227138. Reaching 10 Rising Winds again while it runs puts it up fresh. Not saved, '
          'and removed with the enchant aura.',
    raw_overrides=kit_raw(
        f'Deals {_TORNADO_TICK_DAMAGE} Physical damage to enemies within {P.TORNADO_RADIUS} yards every second for $d.',
        f'A tornado rages around you, dealing {_TORNADO_TICK_DAMAGE} Physical damage to enemies within '
        f'{P.TORNADO_RADIUS} yards every second.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(rampant_tornado_227137, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

kit.taught_spell_rows(P.ADDED_SPELLS[0], P.LINE_WARRIOR_FURY)
kit.taught_spell_rows(P.ADDED_SPELLS[1], P.LINE_WARRIOR_FURY)

wind_rager_227130 = kit.enchant_aura(
    P.SPELL_WIND_RAGER_AURA, 'Wind Rager',
    # The three clauses in short: AuraDescription holds 550 characters.
    f'You learn Wind Strike and Hurricane Strike: they strike with each weapon for ${P.SPELL_WIND_STRIKE}s1% and '
    f'${P.SPELL_HURRICANE_STRIKE}s1% weapon damage as Nature. '
    f'Hurricane Strike spends a charge of Calm Before the Storm: your direct Physical hits have a {P.CALM_CHANCE_PCT}% '
    f'chance to grant one (once every {P.CALM_COOLDOWN_S} sec, up to {P.CALM_MAX}). Whirlwind grants '
    f'{P.RISING_WINDS_PER_WHIRLWIND} Rising Winds, each Wind Strike and Hurricane Strike hit '
    f'{P.RISING_WINDS_PER_STRIKE_HIT}. At {P.RISING_WINDS_AT} a Rampant Tornado deals {_TORNADO_TICK_AVG} Physical '
    f'damage to enemies within {P.TORNADO_RADIUS} yards every second for {P.TORNADO_DURATION_S} sec.',
    icon=P.ICON, school=School.NATURE,
    notes='Classless enchants W4, Wind Rager: the slotted enchant aura (hidden, never saved). Its spell_proc row is '
          'every direct Physical hit the warrior lands (melee swings and melee-class spells, triggered ones too); '
          'spell_custom_wind_rager_enchant keeps a player\'s own damaging hit while clause 2 is active and fewer than '
          '2 charges are held, and grants a charge of Calm Before the Storm. Its removal takes Calm Before the Storm, '
          'Rising Winds and Rampant Tornado away.',
    ProcTypeMask=CALM_PROC_FLAGS, ProcChance=P.CALM_CHANCE_PCT,
)
# Family 0 (the core has no family-blind school filter otherwise): SchoolMask Physical, damage only, phase HIT, normal
# and critical hits, triggered casts too (Execute's 20647 is triggered). The core scales the chance and the internal
# cooldown by Proc Chance. The C++ check keeps the owner's own hits with damage above 0 while clause 2 is active.
procs_on(wind_rager_227130, CALM_PROC_FLAGS, school_mask=SCHOOL_MASK_PHYSICAL, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=P.CALM_CHANCE_PCT, cooldown_ms=P.CALM_COOLDOWN_S * 1000)
scripted_by(wind_rager_227130, 'spell_custom_wind_rager_enchant')

# A second binding beside spell_warr_whirlwind_seismic (1680 only; the off hand 44949 is a separate spell).
scripted_by(P.WHIRLWIND, 'spell_custom_wind_rager_whirlwind')
