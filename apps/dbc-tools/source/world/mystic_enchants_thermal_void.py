"""
Classless enchants W11, Thermal Void: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Thermal Void (Frost mage tank)).
Ids, numbers and definitions: `lib/mystic_enchants_w11/thermal_void.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_thermal_void.cpp`.

- 228320: the hidden aura of the slotted enchant. Its removal takes 228321, 228322 and 228324 away.
- 228321: hidden, aura 143 on armor. It adds item armor (BASE_VALUE), which Rockbiter Weapon's +60% multiplies; an
  ordinary armor aura (22) would not be. The script sets the amount to three times the armor of the worn cloth.
- 228322 Snowstorm: 12 sec, each second the script casts 228323. An aura on the player, no ground effect.
- 228323: the damage each second, to enemies within 8 yd already in the fight. Threat x1.5.
- 228324 Clad in Frost: 12 sec, 20% less damage taken, Frost threat +50%. The script cuts Ice Barrier's cooldown.
- 228325 Frost Blast (taught, shaman tab Enhancement, counts as Frost Shock 8056): Frost Shock's row with its class bit,
  slow, cost and own 6 sec cooldown, at 60 potency. CasterAuraSpell: Rockbiter Weapon. Threat x2.

Bindings beside the stock scripts: Ice Barrier 11426 (the storm, Clad in Frost, the larger shield stays).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, DispelType, Effect, EffectType, Mechanic, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w11 import thermal_void as P

FAMILY_SHAMAN = 11
FROST_SHOCK_D0 = 0x80000000             # SpellClassMask_1: Frost Shock 8056
ATTR0_FROST_SHOCK = 0x50000             # 8056's Attributes
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
AURA_MOD_RESISTANCE_EXCLUSIVE = 143     # adds to UnitMods BASE_VALUE, beside the armor of the items
SCHOOL_MASK_NORMAL, SCHOOL_MASK_FROST, SCHOOL_MASK_ALL = 1, 16, 127
PREVENTION_SILENCE = 1
GCD_CATEGORY, GCD_MS = 133, 1500
FROST_SHOCK_LEVEL, ICE_BARRIER_LEVEL = 20, 40   # the potency anchors
TARGET_SRC_CASTER, TARGET_UNIT_SRC_AREA_ENEMY = 22, 15
TOOLTIP_SHOCKS = 1212                   # SpellDescriptionVariables: the shocks' talents (shaman_spells.py)
VISUAL_FROST_SHOCK = 144
VISUAL_SNOWFLAKES = 9983                # Snowflakes 44755: snow falling around the unit
VISUAL_BLIZZARD_HIT = 9487              # Blizzard's damage 42208
VISUAL_FROST_ARMOR = 7834               # Frost Armor 31256: a sheet of ice on the chest

cloth_armor_228321 = kit.enchant_aura(
    P.SPELL_CLOTH_ARMOR, 'Thermal Void',
    f'The armor of your cloth items is increased by {P.CLOTH_ARMOR_PCT}%. {P.FORMS_TEXT}',
    icon=P.ICON, school=School.FROST,
    effects=[kit.self_aura(AURA_MOD_RESISTANCE_EXCLUSIVE, 0, misc_value=SCHOOL_MASK_NORMAL)],
    notes='Classless enchants W11, Thermal Void: clause 1. The amount is the script\'s '
          '(spell_custom_thermal_void_armor): three times the armor of the worn cloth. On only with Ice Armor 7302, '
          'Rockbiter Weapon 8017 and a cloth chest, not in form 5, 8 or 23, which multiply item armor themselves; '
          'compared on every update of the player.',
)
scripted_by(cloth_armor_228321, 'spell_custom_thermal_void_armor')

snowstorm_hit_228323 = spell(
    id=P.SPELL_SNOWSTORM_HIT, name='Snowstorm', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=P.STORM_RADIUS_YARDS, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.STORM_SP_POTENCY, ap_potency=P.STORM_AP_POTENCY,
                    potency_kind='direct', implicit_target_a=TARGET_SRC_CASTER,
                    implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY, radius_yards=P.STORM_RADIUS_YARDS)],
    spell_icon_id=P.ICON_SNOWSTORM,
    notes='Classless enchants W11, Thermal Void: cast on the player each second of 228322 (triggered). 10% spell power '
          'and a quarter of that on attack power [start]. Family 0 and no class mask: no mage talent reads it, Frost '
          'Channeling\'s threat cut included. It suppresses the caster\'s procs. '
          'spell_custom_thermal_void_snowstorm_hit keeps it to enemies already in the fight. spell_threat x1.5.',
    raw_overrides=kit_raw(
        'Deals {pot1} Frost damage to enemies in combat within $a1 yards.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=kit.DEFENSE_MAGIC,
        PreventionType=PREVENTION_SILENCE, ProcChance=101, SpellLevel=ICE_BARRIER_LEVEL,
        SpellVisualID_1=VISUAL_BLIZZARD_HIT),
)
scripted_by(snowstorm_hit_228323, 'spell_custom_thermal_void_snowstorm_hit')
kit.threat_row(snowstorm_hit_228323, P.STORM_THREAT)

_STORM = pot_text(snowstorm_hit_228323, variant='avg')


def _state(spell_id: int, name: str, effects: list[Effect], icon: int, visual: int, text: str, notes: str):
    buff = spell(
        id=spell_id, name=name, school=School.FROST, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.STORM_DURATION_S * 1000, effects=effects,
        spell_icon_id=icon, notes=f'Classless enchants W11, Thermal Void: {notes} Not saved.',
        raw_overrides=kit_raw(text, text, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellVisualID_1=visual),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


snowstorm_228322 = _state(
    P.SPELL_SNOWSTORM, 'Snowstorm', [kit.self_aura(AuraType.PERIODIC_DUMMY, 0, amplitude=1000)],
    P.ICON_SNOWSTORM, VISUAL_SNOWFLAKES,
    f'Each second, enemies in combat within {P.STORM_RADIUS_YARDS:g} yards take {_STORM} Frost damage. Causes a high '
    'amount of threat.',
    'from a cast of Ice Barrier. Each second spell_custom_thermal_void_snowstorm casts 228323. It ends with Rockbiter '
    'Weapon, the cloth chest and the enchant.',
)
scripted_by(snowstorm_228322, 'spell_custom_thermal_void_snowstorm')

clad_in_frost_228324 = _state(
    P.SPELL_CLAD_IN_FROST, 'Clad in Frost',
    [kit.self_aura(AuraType.MOD_DAMAGE_PERCENT_TAKEN, -P.CLAD_DAMAGE_TAKEN_PCT, misc_value=SCHOOL_MASK_ALL),
     kit.self_aura(AuraType.MOD_THREAT, P.CLAD_FROST_THREAT_PCT, misc_value=SCHOOL_MASK_FROST)],
    P.ICON_CLAD_IN_FROST, VISUAL_FROST_ARMOR,
    f'Damage taken reduced by {P.CLAD_DAMAGE_TAKEN_PCT}%. Your Frost spells cause $s2% more threat, and each one you '
    f'cast, other than Ice Barrier, takes {P.CLAD_CUT_S} sec off the cooldown of Ice Barrier.',
    'from a cast of Ice Barrier, beside 228322. The cuts are the script\'s (custom_enchant_thermal_void_cast): one per '
    'Frost spell the player casts, never a tick, a helper or a triggered hit. No proc row, so nothing else fires it.',
)

frost_blast_228325 = spell(
    id=P.SPELL_FROST_BLAST, name='Frost Blast', school=School.FROST, dispel=DispelType.MAGIC,
    attributes=ATTR0_FROST_SHOCK, cast_time_ms=0, cooldown_ms=P.BLAST_COOLDOWN_S * 1000, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=P.BLAST_MANA_PCT, range_yards=25.0, duration_ms=8000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-51, mechanic=Mechanic.SNARE,
               implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.MOD_DECREASE_SPEED),
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.BLAST_SP_POTENCY, ap_potency=P.BLAST_AP_POTENCY,
               potency_kind='direct', time_basis_ms=1500, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_FROST_BLAST,
    notes='Classless enchants W11, Thermal Void: taught while the enchant is on; cast only with Rockbiter Weapon up '
          '(CasterAuraSpell) and clause 3 usable (spell_custom_thermal_void_frost_blast). Frost Shock 8056\'s family, '
          'class bit, slow, cost, range, GCD and tooltip variables, so every shaman talent on Frost Shock reads it; '
          'its cooldown is its own (decision 19). 60% spell power and a quarter of that on attack power [start]. '
          'spell_threat x2. DO_NOT_RESET_COMBAT_TIMERS: a taught spell never resets the swing.',
    raw_overrides=kit_raw(
        f'Blasts the enemy with frost, dealing {{pot2*mult}} Frost damage, causing a high amount of threat and slowing '
        f'its movement speed by $s1% for $d. If it hits, it takes {P.BLAST_CUT_S} sec off the cooldown of Ice Barrier '
        f'and grants you {P.BLAST_STONESKIN} Stoneskin.\n\nNeeds Rockbiter Weapon on your weapon and a cloth chest '
        'piece. Counts as Frost Shock but has its own cooldown.',
        'Movement speed slowed.',
        instant=True, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS, BaseLevel=FROST_SHOCK_LEVEL,
        CasterAuraSpell=P.ROCKBITER_WEAPON, DefenseType=kit.DEFENSE_MAGIC, EquippedItemClass=-1, FacingCasterFlags=1,
        PreventionType=PREVENTION_SILENCE, ProcChance=101, SpellClassMask_1=FROST_SHOCK_D0,
        SpellClassSet=FAMILY_SHAMAN, SpellDescriptionVariableID=TOOLTIP_SHOCKS, SpellLevel=FROST_SHOCK_LEVEL,
        SpellVisualID_1=VISUAL_FROST_SHOCK, StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
# Frost Shock's own scripts (Reverberation and Icefury, the Elemental Assassin blades), then the enchant's.
scripted_by(frost_blast_228325, 'spell_sha_ele_spell_hooks')
scripted_by(frost_blast_228325, 'spell_custom_elemental_assassin_shock')
scripted_by(frost_blast_228325, 'spell_custom_thermal_void_frost_blast')
kit.threat_row(frost_blast_228325, P.BLAST_THREAT)

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_SHAMAN_ENHANCEMENT)

thermal_void_228320 = kit.enchant_aura(
    P.SPELL_THERMAL_VOID_AURA, 'Thermal Void',
    'With Rockbiter Weapon and a cloth chest piece: while Ice Armor is up, the armor of your cloth items is increased '
    f'by {P.CLOTH_ARMOR_PCT}%. Ice Barrier surrounds you with a Snowstorm for {P.STORM_DURATION_S} sec ({_STORM} Frost '
    f'damage each second within {P.STORM_RADIUS_YARDS:g} yards) and leaves you Clad in Frost, and you can recast it '
    'over your own. You know Frost Blast, which counts as Frost Shock.',
    icon=P.ICON, school=School.FROST,
    notes='Classless enchants W11, Thermal Void: the slotted enchant aura (hidden, never saved). Its removal ends the '
          'armor, the storm and Clad in Frost (spell_custom_thermal_void).',
)
scripted_by(thermal_void_228320, 'spell_custom_thermal_void')

# A binding beside spell_mage_ice_barrier and spell_mage_ice_barrier_aura.
scripted_by(P.ICE_BARRIER, 'spell_custom_thermal_void_ice_barrier')
