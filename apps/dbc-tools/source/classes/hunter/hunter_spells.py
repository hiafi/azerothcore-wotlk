"""
Hunter - player-castable spells (real cast_time_ms/cooldown_ms, not marked passive).

Split from a single source/classes/hunter.py via split_class_file.py (.agents/plans/spell-source-dsl/spell-source-dsl.PLAN.md) - see source/classes/README.md for the multi-file layout and lib/dsl/registry.py's load_class_package for how cross-file references (`from .hunter_...` below) resolve.
"""

from lib.dsl import AuraType, DispelType, Effect, EffectType, Mechanic, PowerType, School
from lib.dsl.registry import knows, pot_text, product, spell, talent_mult, tooltip_vars, trained_by, unbind_bonus_coefficients
from . import _masks as m
from . import _pet_kits as kits
from .hunter_bm_spells import (
    KILL_COMMAND_BW_REDUCTION_MS,
    bm_dragonhawk_1155,
    bm_kill_command_1160,
    bm_steady_shot_1150,
)
from .hunter_mm_spells import (
    CHIMERA_SERPENT_BURST_PCT, CHIMERA_SNIPER_CRIT_DAMAGE, mm_arcane_shot_1151, mm_serpent_sting_1152, mm_volley_1172,
)
from .hunter_pet import PET_AP_FROM_RAP_PCT, PET_AP_FROM_SP_PCT
from .hunter_shared_spells import aspect_of_the_dragonhawk_explosion_201601
from .hunter_sv_spells import sv_explosive_1180, sv_strike_1153, sv_trap_1181
from .hunter_trigger_spells import (
    explosive_shot_53352, explosive_trap_effect_13812, immolation_trap_13797, t_n_t_56333, t_n_t_56336, t_n_t_56337,
    trap_mastery_19376, trap_mastery_63457, trap_mastery_63458, volley_42243,
)


def _c(row):
    """A const() row's value as tooltip text (100 -> '100'), BM's interpolation (TOOLTIP-RECONCILE X10)."""
    value = row['value']
    return str(int(value)) if float(value).is_integer() else str(value)


# Immolation Trap's tick count times Glyph of Immolation Trap (56846: -6 sec, so 3 ticks, and
# +$56846m2% DoT damage), replacing stock entry 121, which priced the glyph against the old
# $RAP coefficient. Multiplies 13797's per-tick {pot1} into the trap's total.
# hunter-rework S3a A16 (SURVIVAL 7.3, X14): `ticks` kept; T.N.T.'s and Trap Mastery's DOT % (both reach 13797's
# d2 b17 through SV_TNT_DOT / TRAP_MASTERY_DOT) added, and `immo` = ticks x tntdot x tmdot is 13795's figure.
immolation_trap_tooltip = tooltip_vars(
    1001, "Immolation Trap total: ticks x Glyph of Immolation Trap x T.N.T. x Trap Mastery",
    ticks=knows(56846, "3*($56846m2*0.01+1)", 5),
    tntdot=talent_mult([t_n_t_56333, t_n_t_56336, t_n_t_56337], effect=2),
    tmdot=talent_mult([trap_mastery_19376, trap_mastery_63457, trap_mastery_63458], effect=2),
    immo=product('ticks', 'tntdot', 'tmdot'),
)


mend_pet_136 = spell(
    id=136,
    name='Mend Pet',
    school=School.NATURE,
    dispel=DispelType.MAGIC,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=9,
    range_yards=45.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, sp_potency=35.3, potency_kind='heal_periodic', implicit_target_a=5, apply_aura=AuraType.PERIODIC_HEAL, amplitude=3000),
    ],
    spell_icon_id=267,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 12); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 10 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P7 (hunter pass): converted to sp_potency=35.3 (potency-report default, base/coef already agreed).',
    raw_overrides={'AttributesEx4': 64, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Heals {pot1} every $t1 sec.', 'BaseLevel': 12, 'CastingTimeIndex': 1, 'ChannelInterruptFlags': 31756, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Heals your pet for {pot1.total} health over $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_1': 8388608, 'SpellClassSet': 9, 'SpellDescriptionVariableID': 31, 'SpellLevel': 12, 'SpellPriority': 50, 'SpellVisualID_1': 652, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'TargetCreatureType': 1},
)


disengage_781 = spell(
    id=781,
    name='Disengage',
    school=School.NORMAL,
    attributes=1376256,
    cast_time_ms=0,
    cooldown_ms=25000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=5,
    range_yards=50000.0,
    effects=[
        Effect(type=138, base_points=74, implicit_target_a=1, misc_value=200),
    ],
    spell_icon_id=539,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 67108864, 'AttributesEx3': 1073938432, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'You attempt to disengage from combat, leaping backwards.', 'BaseLevel': 20, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'You attempt to disengage from combat, leaping backwards. Can only be used while in combat.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'SpellClassMask_2': 16384, 'SpellClassSet': 9, 'SpellLevel': 20, 'SpellVisualID_1': 12305},
)


eyes_of_the_beast_1002 = spell(
    id=1002,
    name='Eyes of the Beast',
    school=School.NATURE,
    attributes=1114112,
    cast_time_ms=2000,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=1,
    range_yards=50000.0,
    duration_ms=60000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=5, apply_aura=128, radius_yards=100.0),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=5, apply_aura=79, misc_value=127),
    ],
    spell_icon_id=49,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 67248132, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Directly controlling pet.', 'BaseLevel': 14, 'CastingTimeIndex': 5, 'ChannelInterruptFlags': 27692, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Take direct control of your pet and see through its eyes for $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 15, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_1': 4194304, 'SpellClassSet': 9, 'SpellLevel': 14, 'SpellPriority': 50, 'SpellVisualID_1': 6039, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'TargetCreatureType': 1},
)


hunter_s_mark_1130 = spell(
    id=1130,
    name="Hunter's Mark",
    school=School.ARCANE,
    dispel=DispelType.MAGIC,
    attributes=67174400,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=2,
    range_yards=100.0,
    duration_ms=300000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=6, apply_aura=68),
        Effect(type=EffectType.APPLY_AURA, base_points=19, points_per_level=6.486486486486487, implicit_target_a=6, apply_aura=127),
    ],
    spell_icon_id=538,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 6); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 5 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80',
    raw_overrides={'AttributesEx': 1024, 'AttributesEx3': 196609, 'AttributesEx4': 1048576, 'AttributesEx5': 32, 'AttributesEx6': 4, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'All attackers gain $s2 ranged attack power against this target.', 'BaseLevel': 6, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Places the Hunter's Mark on the target, increasing the ranged attack power of all attackers against that target by $s2.  In addition, the target of this ability can always be seen by the hunter whether it stealths or turns invisible.  The target also appears on the mini-map.  Lasts for $d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMultipleValue_1': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'SpellClassMask_1': 1024, 'SpellClassSet': 9, 'SpellLevel': 6, 'SpellPriority': 50, 'SpellVisualID_1': 3239, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


track_beasts_1494 = spell(
    id=1494,
    name='Track Beasts',
    school=School.NORMAL,
    attributes=151257104,
    category=1239,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1500,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=44, misc_value=1),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=168, misc_value=127),
    ],
    spell_icon_id=179,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 268566560, 'AttributesEx3': 1048576, 'AttributesEx4': 2097152, 'AttributesEx6': 4096, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Tracking Beasts.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Shows the location of all nearby beasts on the minimap.  Only one form of tracking can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_3': 2, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 316, 'StartRecoveryCategory': 133},
)


mongoose_bite_1495 = spell(
    id=1495,
    name='Mongoose Bite',
    school=School.NORMAL,
    attributes=327680,
    category=65,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=6000,
    mana_cost=0,
    mana_cost_pct=3,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=54.6754, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=257,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 16); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P7 (hunter pass): converted to potency (74.8 then; ap_potency=130 since the H0 strike retune). hunter-rework S3a A15: TOOLTIP-RECONCILE (a) wording, {pot1*df} with tooltip_vars 1153 (Deadly Focus). Effect 1 ap_potency 97.5 -> 107.25 (2026-11-15, balance round 2 on the Normal-tier kits, user ruling: Mongoose Bite +10%).'
    ' Effect 1 ap_potency 107.25 -> 73.895 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: SV x0.689).'
    ' Effect 1 ap_potency 73.895 -> 66.5055 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: SV x0.90).'
    ' Effect 1 ap_potency 66.5055 -> 69.1657 (2026-11-26, raid-buff-sets retune R1, user ruling: Survival x1.04).'
    ' Effect 1 ap_potency 69.1657 -> 58.7908 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Survival x0.85 on its Survival-only abilities, SV 1,708 -> ~1,520). Effect 1 ap_potency 58.7908 -> 54.6754 (x0.93) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Survival x0.93 on its Survival-only abilities (x0.936 uniform, landed for the untouched Auto Shot and snakes)).',
    tooltip_vars=sv_strike_1153,
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'A quick bite that deals {pot1*df} Physical damage.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 12, 'SpellClassMask_1': 2, 'SpellClassSet': 9, 'SpellLevel': 16, 'SpellVisualID_1': 342, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


freezing_trap_1499 = spell(
    id=1499,
    name='Freezing Trap',
    school=School.FROST,
    attributes=65536,
    category=411,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=30000,
    mana_cost=0,
    mana_cost_pct=3,
    range_yards=30.0,
    duration_ms=30000,
    effects=[
        Effect(type=104, die_sides=0, implicit_target_a=87, misc_value=2561, radius_yards=2.0),
    ],
    spell_icon_id=180,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 20); RealPointsPerLevel from rank1->covers-60 (anchor rank 3 @ level 60); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 20, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Throw a frost trap at the target location that freezes the first enemy that approaches, preventing all action for up to $3355d.  Any damage caused will break the ice.  Trap will exist for $d.  Only one trap can be active at a time.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 4, 'SpellClassMask_1': 128, 'SpellClassSet': 9, 'SpellLevel': 20, 'SpellVisualID_1': 3302, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'Targets': 0x40},
)


volley_1510 = spell(
    id=1510,
    name='Volley',
    school=School.ARCANE,
    attributes=4259842,
    category=49,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=17,
    range_yards=35.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.PERSISTENT_AREA_AURA, base_points=49, points_per_level=1.5, implicit_target_a=28, apply_aura=AuraType.DUMMY, radius_yards=8.0),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.PERIODIC_TRIGGER_SPELL, amplitude=1000, trigger_spell=volley_42243.id),
    ],
    spell_icon_id=126,
    tooltip_vars=mm_volley_1172,   # S2a (MM 5.12): Barrage x Rain of Arrows
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 40); RealPointsPerLevel from rank1->covers-60 (anchor rank 3 @ level 60); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80 2026-10-03: the damage number now comes from pot_text(volley_42243), the trigger spell\'s own potency text, replacing a stock $RAP*<old coefficient>+$<id>m1 cross-reference that showed the converted BasePoints.',
    raw_overrides={'AttributesEx': 268435612, 'AttributesEx2': 4325376, 'AttributesEx3': 32, 'AttributesEx4': 134217728, 'AttributesEx5': 8192, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 40, 'CastingTimeIndex': 18, 'ChannelInterruptFlags': 31756, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Continuously fires a volley of ammo at the target area, causing ' + pot_text(volley_42243, var='mult') + ' Arcane damage to enemy targets within $a1 yards every ${$1510d/6}.2 $Lsecond:seconds; for $1510d.', 'EffectBonusMultiplier_1': 0.14300000667572021, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'ImplicitTargetA_3': 1, 'InterruptFlags': 9, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'Speed': 30.0, 'SpellClassMask_1': 8192, 'SpellClassSet': 9, 'SpellLevel': 40, 'SpellVisualID_1': 10384, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'Targets': 64},
)


scare_beast_1513 = spell(
    id=1513,
    name='Scare Beast',
    school=School.NATURE,
    dispel=DispelType.MAGIC,
    mechanic=Mechanic.FEAR,
    attributes=1073807360,
    category=33,
    cast_time_ms=1500,
    cooldown_ms=0,
    category_cooldown_ms=30000,
    mana_cost=0,
    mana_cost_pct=2,
    range_yards=30.0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=6, apply_aura=AuraType.MOD_FEAR),
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=6, apply_aura=AuraType.MOD_INCREASE_SPEED),
    ],
    spell_icon_id=958,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 14); RealPointsPerLevel from rank1->covers-60 (anchor rank 3 @ level 60); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80',
    raw_overrides={'AttributesEx5': 32, 'AttributesEx6': 8388608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Feared.', 'BaseLevel': 14, 'CastingTimeIndex': 16, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Scares a beast, causing it to run in fear for up to $d.  Damage caused may interrupt the effect.  Only one beast can be feared at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 15, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 100, 'ProcTypeMask': 664232, 'SpellClassMask_2': 65536, 'SpellClassSet': 9, 'SpellLevel': 14, 'SpellVisualID_1': 336, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'TargetCreatureType': 1},
)


flare_1543 = spell(
    id=1543,
    name='Flare',
    school=School.ARCANE,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=20000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=2,
    range_yards=30.0,
    duration_ms=20000,
    effects=[
        Effect(type=EffectType.PERSISTENT_AREA_AURA, base_points=-1, implicit_target_a=28, apply_aura=41, misc_value=5, radius_yards=10.0),
        Effect(type=EffectType.PERSISTENT_AREA_AURA, base_points=-1, implicit_target_a=28, apply_aura=41, misc_value=6, radius_yards=10.0),
    ],
    spell_icon_id=136,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 164864, 'AttributesEx2': 4194304, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Hidden and invisible units are revealed.', 'BaseLevel': 32, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Exposes all hidden and invisible enemies within $a1 yards of the targeted area for $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'Speed': 5.0, 'SpellClassMask_2': 32768, 'SpellClassSet': 9, 'SpellLevel': 32, 'SpellVisualID_1': 10387, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'Targets': 64},
)


serpent_sting_1978 = spell(
    id=1978,
    name='Serpent Sting',
    school=School.NATURE,
    dispel=DispelType.POISON,
    attributes=65538,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=9,
    range_yards=35.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, ap_potency=4.8831, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=3000),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=6, apply_aura=271, misc_value=127),
    ],
    spell_icon_id=536,
    tooltip_vars=mm_serpent_sting_1152,   # S2a (MM 5.12): Improved Stings x Serpent's Swiftness
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 4); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 12 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P7 (hunter pass): converted to ap_potency=33.5 (potency-report default, base/coef already agreed).'
    ' Effect 1 ap_potency 10.0 -> 6.64 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: MM x0.664).'
    ' Effect 1 ap_potency 6.64 -> 5.976 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: BM / MM / SV x0.90 (shared shot)).'
    ' Effect 1 ap_potency 5.976 -> 5.3784 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Hunter BM / MM shared shot x0.90 (Steady Shot, Arcane Shot, Serpent Sting), BM 1,732 and MM 1,682 -> ~1,520).'
    ' Effect 1 ap_potency 5.3784 -> 5.217 (x0.97; Chimera Shot - Serpent 53353 follows) (2026-11-28, gear-scaling GS5 M3, user ruling: BM -2.5% / MM -2% DPS-neutral trim, Hunter BM / MM shared shot x0.97 (Steady Shot, Arcane Shot, Serpent Sting)). Effect 1 ap_potency 5.217 -> 4.8831 (x0.936; Chimera Shot - Serpent 53353 follows) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Hunter shared x0.936 (BM and SV factor; MM compensated on its MM-only abilities)).',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx4': 0x4000, 'AttributesEx6': 8388608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Causes {pot1} Nature damage every $t1 seconds.', 'BaseLevel': 4, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Stings the target, causing {pot1.total*sting} Nature damage over $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': 162311, 'EffectSpellClassMaskB_2': 0x88820100, 'EffectSpellClassMaskB_3': 0x2003c201, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_1': 16384, 'SpellClassSet': 9, 'SpellLevel': 4, 'SpellVisualID_1': 3179, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


multi_shot_2643 = spell(
    id=2643,
    name='Multi-Shot',
    school=School.NORMAL,
    attributes=65538,
    category=85,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=10000,
    mana_cost=0,
    mana_cost_pct=9,
    range_yards=35.0,
    effects=[
        # 2026-11-01 potency audit F14: the stock flat (6.5645 per level from 18 = 275 at 60) is sp_potency 103 (avg
        # 275.5 at 60); the 100% normalized ranged weapon hit that effect 121 carries stays implicit and gets its own
        # percent in effect 1. Flat first, percent second, so the 100% leaves the hit (W + 275) exactly as it was.
        Effect(type=121, sp_potency=68.392, potency_kind='direct', time_basis_ms=1500, implicit_target_a=6, chain_targets=3),
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=66, implicit_target_a=6, chain_targets=3),
    ],
    spell_icon_id=85,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 18); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 8 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. S2-FIX F-2 (user ruling): CastingTimeIndex 18 (was 1): index 1 plus the engine\'s +500 ms ranged-slot add was a hidden 0.5 s cast. Potency audit F14 (2026-11-01): effect 0 hand flat (6.5645 per level, 275 at 60) -> sp_potency 103 (275.5 at 60, on the potency curve with the 5% direct variance), new effect 1 WEAPON_PERCENT_DAMAGE weapon_potency 100 (chain 3 like effect 0; the 100% weapon hit is unchanged), BaseLevel 18 / MaxLevel 80 now generated (MaxLevel 0), the stray stock spell_bonus_data row (ap 0.2) unbound; spell_hun_multi_shot_mm trims effect 1\'s chain too'
    ' Effect 1 sp_potency 103 -> 68.392 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: MM x0.664). Effect'
    ' 2 weapon_potency 100 -> 66 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: MM x0.664).',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx5': 32768, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Fires several missiles, hitting $x1 targets.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'InterruptFlags': 9, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 30.0, 'SpellClassMask_1': 4096, 'SpellClassSet': 9, 'SpellLevel': 18, 'SpellPriority': 50, 'SpellVisualID_1': 567, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)

unbind_bonus_coefficients(multi_shot_2643)  # stray stock spell_bonus_data ap 0.2 (inert on a weapon effect; D1)


growl_2649 = spell(
    id=2649,
    name='Growl',
    school=School.NORMAL,
    attributes=65536,
    category=82,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=5000,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.THREAT, base_points=49, points_per_level=14.987341772151899, implicit_target_a=6),
    ],
    spell_icon_id=201,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 9 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. H0-P1 (PET.md 4.4): 0 Focus',
    raw_overrides={'AttributesEx': 512, 'AttributesEx2': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet growls at the target, generating threat and increasing the likelihood the target will attack it.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 34},
)


raptor_strike_2973 = spell(
    id=2973,
    name='Raptor Strike',
    school=School.NORMAL,
    attributes=327680,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=4,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=50.9796, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=26,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 11 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. hunter-rework S3a A15 (user ruling 6): the mana clause is dropped (2973 has no EFFECT_1; the 5% base-mana restore is the capstone of Deadly Focus rank 2 202081 and is described there); TOOLTIP-RECONCILE (a) wording.'
    ' Effect 1 ap_potency 100.0 -> 68.9 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: SV x0.689).'
    ' Effect 1 ap_potency 68.9 -> 62.01 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: SV x0.90).'
    ' Effect 1 ap_potency 62.01 -> 64.4904 (2026-11-26, raid-buff-sets retune R1, user ruling: Survival x1.04).'
    ' Effect 1 ap_potency 64.4904 -> 54.8168 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Survival x0.85 on its Survival-only abilities, SV 1,708 -> ~1,520). Effect 1 ap_potency 54.8168 -> 50.9796 (x0.93) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Survival x0.93 on its Survival-only abilities (x0.936 uniform, landed for the untouched Auto Shot and snakes)).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'A strike that deals {pot1} Physical damage.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'EquippedItemInvTypes': 0, 'FacingCasterFlags': 1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 12, 'SpellClassMask_3': 65536, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 39, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


wing_clip_2974 = spell(
    id=2974,
    name='Wing Clip',
    school=School.NORMAL,
    attributes=327680,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=6,
    range_yards=5.0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-51, mechanic=Mechanic.SNARE, implicit_target_a=6, apply_aura=AuraType.MOD_DECREASE_SPEED),
    ],
    spell_icon_id=517,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 512, 'AttributesEx3': 1032, 'AttributesEx6': 8388608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Movement speed reduced by $s1%.', 'BaseLevel': 12, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Maims the enemy, reducing the target's movement speed by $s1% for $d.", 'EffectBasePoints_2': -1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EquippedItemClass': 2, 'EquippedItemSubclass': 173555, 'FacingCasterFlags': 1, 'NameSubtext_Lang_Mask': 16712190, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_1': 64, 'SpellClassSet': 9, 'SpellLevel': 12, 'SpellPriority': 50, 'SpellVisualID_1': 556, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


viper_sting_3034 = spell(
    id=3034,
    name='Viper Sting',
    school=School.NATURE,
    dispel=DispelType.POISON,
    attributes=65538,
    category=1175,
    cooldown_ms=0,
    category_cooldown_ms=15000,
    mana_cost=0,
    mana_cost_pct=8,
    range_yards=35.0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.HASTE_ALL, base_points=-21, implicit_target_a=6),
    ],
    spell_icon_id=253,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx6': 8388608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Attack and casting speed slowed by $s1%.', 'BaseLevel': 36, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Stings the target, slowing its attack and casting speed by $s1% for $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_2': 128, 'SpellClassSet': 9, 'SpellLevel': 36, 'SpellVisualID_1': 3181, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


scorpid_sting_3043 = spell(
    id=3043,
    name='Scorpid Sting',
    school=School.NATURE,
    dispel=DispelType.POISON,
    attributes=65538,
    cooldown_ms=120000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=11,
    range_yards=35.0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, misc_value=127, base_points=-11, implicit_target_a=6),
    ],
    spell_icon_id=256,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx6': 8388608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Damage dealt reduced by $s1%.', 'BaseLevel': 22, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Stings the target, reducing its damage dealt by $s1% for $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_1': 32768, 'SpellClassSet': 9, 'SpellLevel': 22, 'SpellVisualID_1': 3219, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


arcane_shot_3044 = spell(
    id=3044,
    name='Arcane Shot',
    school=School.ARCANE,
    attributes=65538,
    category=1173,
    cooldown_ms=0,
    category_cooldown_ms=6000,
    mana_cost=0,
    mana_cost_pct=5,
    range_yards=35.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=31.7405, potency_kind='direct', implicit_target_a=6),   # TUNE1: was 130
        Effect(type=EffectType.DUMMY, base_points=199),   # 20.0% of BASE mana (GetCreateMana) per cast, in tenths of a percent (PT-6, user ruling 2026-10-15)
    ],
    spell_icon_id=218,
    tooltip_vars=mm_arcane_shot_1151,   # S2a (MM 5.12): RWS x Arcane Attunement x Ferocious Inspiration
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 6); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 11 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P7 (hunter pass): converted to ap_potency=135.7 (potency-report default, base/coef already agreed).'
    ' Effect 1 ap_potency 65.0 -> 43.16 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: MM x0.664).'
    ' Effect 1 ap_potency 43.16 -> 38.844 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: BM / MM x0.90 (shared shot)).'
    ' Effect 1 ap_potency 38.844 -> 34.9596 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Hunter BM / MM shared shot x0.90 (Steady Shot, Arcane Shot, Serpent Sting), BM 1,732 and MM 1,682 -> ~1,520).'
    ' Effect 1 ap_potency 34.9596 -> 33.9108 (x0.97; the free echo 201933 follows) (2026-11-28, gear-scaling GS5 M3, user ruling: BM -2.5% / MM -2% DPS-neutral trim, Hunter BM / MM shared shot x0.97 (Steady Shot, Arcane Shot, Serpent Sting)). Effect 1 ap_potency 33.9108 -> 31.7405 (x0.936; the free echo 201933 follows) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Hunter shared x0.936 (BM and SV factor; MM compensated on its MM-only abilities)).',
    raw_overrides={'AttributesEx2': 131072, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'An instant shot that causes {pot1*mult} Arcane damage and restores ${$m2/10}.1% of your base mana.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_1': 2048, 'SpellClassSet': 9, 'SpellLevel': 6, 'SpellVisualID_1': 3299, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


rapid_fire_3045 = spell(
    id=3045,
    name='Rapid Fire',
    school=School.NORMAL,
    attributes=262160,
    category=55,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=300000,
    mana_cost=0,
    mana_cost_pct=3,
    range_yards=0.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=39, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
    ],
    spell_icon_id=537,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Haste increased by $s1%.', 'BaseLevel': 26, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your haste by $s1% for $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_1': 32, 'SpellClassSet': 9, 'SpellLevel': 26, 'SpellVisualID_1': 13245},
)


aspect_of_the_cheetah_5118 = spell(
    id=5118,
    name='Aspect of the Cheetah',
    school=School.NATURE,
    attributes=329728,
    category=47,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.MOD_INCREASE_SPEED),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=15571),
    ],
    spell_icon_id=1181,
    notes='pulled from existing data',
    raw_overrides={'ActiveIconID': 122, 'AttributesEx': 131072, 'AttributesEx3': 67108864, 'AttributesEx4': 524288, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': '$s1% increased movement speed.  Dazed if struck.', 'AuraInterruptFlags': 131072, 'BaseLevel': 16, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The hunter takes on the aspects of a cheetah, increasing movement speed by $s1%.  If the hunter is struck, $ghe:she; will be dazed for $15571d.  Only one Aspect can be active at a time.', 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 100, 'ProcTypeMask': 139944, 'RangeIndex': 1, 'SpellClassMask_1': 2097152, 'SpellClassSet': 9, 'SpellLevel': 16, 'SpellVisualID_1': 3719},
)


aspect_of_the_pack_13159 = spell(
    id=13159,
    name='Aspect of the Pack',
    school=School.NATURE,
    attributes=329728,
    category=47,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=65, base_points=29, implicit_target_a=1, apply_aura=AuraType.MOD_INCREASE_SPEED, radius_yards=40.0),
        Effect(type=65, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=15571, radius_yards=40.0),
    ],
    spell_icon_id=916,
    notes='pulled from existing data',
    raw_overrides={'ActiveIconID': 122, 'AttributesEx': 131072, 'AttributesEx3': 67108864, 'AttributesEx4': 524288, 'AttributesEx6': 67108864, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': '$s1% increased movement speed.  Dazed if struck.', 'AuraInterruptFlags': 131072, 'BaseLevel': 40, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The hunter and raid members within $a1 yards take on the aspects of a pack of cheetahs, increasing movement speed by $s1%.  If you are struck under the effect of this aspect, you will be dazed for $15571d.  Only one Aspect can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 100, 'ProcTypeMask': 139944, 'RangeIndex': 1, 'SpellClassMask_1': 2097152, 'SpellClassSet': 9, 'SpellLevel': 40, 'SpellVisualID_1': 3405},
)


aspect_of_the_beast_13161 = spell(
    id=13161,
    name='Aspect of the Beast',
    school=School.NATURE,
    attributes=327680,
    category=47,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=-1, implicit_target_a=1, trigger_spell=0),
    ],
    spell_icon_id=1510,
    notes='pulled from existing data. Description: internal cooldown 10 -> 20 sec (the spell_proc row in hunter_shared_spells.py) (2026-11-29, gear-scaling GS5 P2, user ruling: Proc Chance reach, Beast Mastery option B).',
    raw_overrides={'ActiveIconID': 122, 'AttributesEx': 131072, 'AttributesEx3': 268435456, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Ranged attacks may increase your pet\'s damage.', 'BaseLevel': 20, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The hunter takes on the aspects of a beast. Your ranged attacks have a $h% chance to send your pet into a rage, increasing the damage it deals by $201603s1% for $201603d. This effect cannot occur more than once every 20 sec. Only one Aspect can be active at a time.', 'EffectBasePoints_3': -1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_3': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 5, 'ProcTypeMask': 0x140, 'RangeIndex': 1, 'SpellClassMask_3': 16, 'SpellClassSet': 9, 'SpellDescriptionVariableID': 4294967295, 'SpellLevel': 20, 'SpellVisualID_1': 3139},
)


aspect_of_the_monkey_13163 = spell(
    id=13163,
    name='Aspect of the Monkey',
    school=School.NATURE,
    attributes=327680,
    category=47,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=-1, implicit_target_a=1, trigger_spell=0),
    ],
    spell_icon_id=1549,
    notes='pulled from existing data',
    raw_overrides={'ActiveIconID': 122, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Taking damage may increase Versatility.', 'BaseLevel': 4, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The hunter takes on the aspects of a monkey. When you or your pet take damage, you have a $h% chance to gain $201604s1% Versatility for $201604d. This effect cannot occur more than once every 20 sec. Only one Aspect can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 20, 'ProcTypeMask': 0x100000, 'RangeIndex': 1, 'SpellClassMask_1': 524288, 'SpellClassSet': 9, 'SpellLevel': 4, 'SpellVisualID_1': 3140},
)


aspect_of_the_hawk_13165 = spell(
    id=13165,
    name='Aspect of the Hawk',
    school=School.NATURE,
    attributes=327680,
    category=47,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=-1, implicit_target_a=1, trigger_spell=0),
    ],
    spell_icon_id=112,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 10); RealPointsPerLevel from rank1->covers-60 (anchor rank 7 @ level 60); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80',
    raw_overrides={'ActiveIconID': 122, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Ranged critical strikes may increase attack power.', 'BaseLevel': 10, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The hunter takes on the aspects of a hawk. Your ranged critical strikes have a $h% chance to increase your attack power by $6150s1% for $6150d. This effect cannot occur more than once every 10 sec. Only one Aspect can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 20, 'ProcTypeMask': 0x140, 'RangeIndex': 1, 'SpellClassMask_1': 1048576, 'SpellClassSet': 9, 'SpellLevel': 10, 'SpellVisualID_1': 3161},
)


immolation_trap_13795 = spell(
    id=13795,
    name='Immolation Trap',
    school=School.FIRE,
    attributes=65536,
    category=1250,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=30000,
    mana_cost=0,
    mana_cost_pct=9,
    range_yards=30.0,
    duration_ms=30000,
    effects=[
        Effect(type=105, die_sides=0, implicit_target_a=87, misc_value=164638, radius_yards=2.0),
    ],
    spell_icon_id=678,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 16); RealPointsPerLevel from rank1->covers-60 (anchor rank 5 @ level 60); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80 2026-10-03: the damage number now comes from pot_text(immolation_trap_13797), the trigger spell\'s own potency text, replacing a stock $RAP*<old coefficient>+$<id>m1 cross-reference that showed the converted BasePoints. Stock entry 121 is replaced by tooltip_vars 1001 for Glyph of Immolation Trap. hunter-rework S3a A15/A16: var immo (ticks x T.N.T. x Trap Mastery DOT %), TOOLTIP-RECONCILE (a) "at the target location".',
    tooltip_vars=immolation_trap_tooltip,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 16, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Throw a fire trap at the target location that will burn the first enemy to approach for ' + pot_text(immolation_trap_13797, var='immo') + ' Fire damage over $13797d.  Trap will exist for $d.  Only one trap can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 4, 'SpellClassMask_1': 128, 'SpellClassSet': 9, 'SpellLevel': 16, 'SpellVisualID_1': 3302, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'Targets': 0x40},
)


frost_trap_13809 = spell(
    id=13809,
    name='Frost Trap',
    school=School.FROST,
    attributes=65536,
    category=411,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=30000,
    mana_cost=0,
    mana_cost_pct=2,
    range_yards=30.0,
    duration_ms=30000,
    effects=[
        Effect(type=104, die_sides=0, implicit_target_a=87, misc_value=164639, radius_yards=2.0),
    ],
    spell_icon_id=56,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 28, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Throw a frost trap at the target location that creates an ice slick around itself for $13810d when the first enemy approaches it.  All enemies within $13810a1 yards will be slowed by $13810s1% while in the area of effect.  Trap will exist for $13809d.  Only one trap can be active at a time.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 4, 'SpellClassMask_1': 128, 'SpellClassSet': 9, 'SpellLevel': 28, 'SpellVisualID_1': 3302, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'Targets': 0x40},
)


explosive_trap_13813 = spell(
    id=13813,
    name='Explosive Trap',
    school=School.FIRE,
    attributes=65536,
    category=1250,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=30000,
    mana_cost=0,
    mana_cost_pct=19,
    range_yards=30.0,
    duration_ms=30000,
    effects=[
        Effect(type=105, die_sides=0, implicit_target_a=87, misc_value=164839, radius_yards=2.0),
    ],
    spell_icon_id=37,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 34); RealPointsPerLevel from rank1->covers-60 (anchor rank 3 @ level 60); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80 2026-10-03: the damage number now comes from pot_text(explosive_trap_effect_13812), the trigger spell\'s own potency text, replacing a stock $RAP*<old coefficient>+$<id>m1 cross-reference that showed the converted BasePoints. hunter-rework S3a A15/A16: tooltip_vars 1181 (the SURVIVAL 7.3 Explosive Trap variables, split out of 1180 by 0-dsl: 1180 rendered over the 1024-char limit); the blast reads etblast (T.N.T. x Volatile Payload), the ground fire etfire (T.N.T. DOT x Trap Mastery DOT); 13812 is stock data in S3a. TOOLTIP-RECONCILE (a) "at the target location". The ground fire reads pot_text(explosive_trap_effect_13812, effect=2, total) x etfire since 13812 effect 2 moved to potency (2026-11-28, gear-scaling GS5 step 2 P1); the old $13812m2*10 would show the raw converted BasePoints.',
    tooltip_vars=sv_trap_1181,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 34, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Throw a fire trap at the target location that explodes when an enemy approaches, causing ' + pot_text(explosive_trap_effect_13812, var='etblast') + ' Fire damage and burning all enemies for ' + pot_text(explosive_trap_effect_13812, effect=2, variant='total', var='etfire') + ' additional Fire damage over $13812d to all within $13812a1 yards.  Trap will exist for $13813d.  Only one trap can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 4, 'SpellClassMask_1': 128, 'SpellClassSet': 9, 'SpellLevel': 34, 'SpellVisualID_1': 3302, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'Targets': 0x40},
)


claw_16827 = spell(
    id=16827,
    name='Claw',
    school=School.NORMAL,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=4000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=kits.pet_trim(kits.basic_potency(25.5, 'Ferocity')), potency_kind='direct', implicit_target_a=6),
    ],
    pet_owner_scaling=(PET_AP_FROM_RAP_PCT["value"], PET_AP_FROM_SP_PCT["value"]),
    spell_icon_id=262,
    notes=(
        'pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 11 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. '
        'Potency system P7 (hunter pass): converted to sp_potency=21.2/ap_potency=12.4 (33.6 total, '
        'potency-report base-implied default), split 0.6316/0.3684 to match the identical-V60 Smack '
        '(49966) sibling\'s own live SP/AP coefficient ratio (0.120/0.070) - this also fixes PLAN F13\'s '
        'single-rank-migration bug that had zeroed this spell\'s SP coefficient to 0. '
        'User decision 2026-10-02: sp_potency 12 / ap_potency 22 (AP-led; was 21.2/12.4 from Smack\'s ratio).'
        ' H0-P1 (PET.md 4.3): 0 Focus, RecoveryTime 4000, pure AP ap_potency 25.5 (sp_potency removed, pet SP is 0), d2 b23 PET_BASIC_ATTACK added (SpellClassMask_3), pet_owner_scaling so the tooltip reads $RAP and $SP (4.3a).'
        ' Ruling 23 (user 2026-11-13, hunter-pet-families): ap_potency 25.5 -> x1.5 (kits.basic_potency, Ferocity/Tenacity basic scale).'
        ' Effect 1 ap_potency 38.25 -> 26.5455 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: BM x0.694).'
    ),
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Claw the enemy, causing {pot1} Physical damage. Its cooldown recovers faster with the hunter\'s haste.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': m.PET_ABILITY, 'SpellClassMask_3': m.PET_BASIC_ATTACK, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 6762, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


bite_17253 = spell(
    id=17253,
    name='Bite',
    school=School.NORMAL,
    attributes=327696,
    category=19,
    cast_time_ms=0,
    cooldown_ms=4000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=round(kits.pet_trim(kits.basic_potency(40.8, 'Ferocity')) * 0.9 * 0.936, 4), potency_kind='direct', implicit_target_a=6),   # TUNE1: was 25.5
    ],
    pet_owner_scaling=(PET_AP_FROM_RAP_PCT["value"], PET_AP_FROM_SP_PCT["value"]),
    spell_icon_id=1680,
    notes=(
        'pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 11 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. '
        'Potency system P7 (hunter pass): converted to sp_potency=21.2/ap_potency=12.4 (33.6 total, '
        'potency-report base-implied default), split 0.6316/0.3684 to match the identical-V60 Smack '
        '(49966) sibling\'s own live SP/AP coefficient ratio (0.120/0.070) - this also fixes PLAN F13\'s '
        'single-rank-migration bug that had zeroed this spell\'s SP coefficient to 0. '
        'User decision 2026-10-02: sp_potency 12 / ap_potency 22 (AP-led; was 21.2/12.4 from Smack\'s ratio).'
        ' H0-P1 (PET.md 4.3): 0 Focus, RecoveryTime 4000, pure AP ap_potency 25.5 (sp_potency removed, pet SP is 0), d2 b23 PET_BASIC_ATTACK added (SpellClassMask_3), pet_owner_scaling so the tooltip reads $RAP and $SP (4.3a).'
        ' Ruling 23 (user 2026-11-13, hunter-pet-families): ap_potency 40.8 -> x1.5 (kits.basic_potency, Ferocity/Tenacity basic scale).'
        ' Effect 1 ap_potency 61.2 -> 42.4728 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: BM x0.694).'
        ' Effect 1 ap_potency 42.4728 -> 38.2255 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: BM / MM / SV x0.90 (the pet basic attack, shared)). Effect 1 ap_potency 38.2255 -> 35.7791 (x0.936, the pet basic attack of all three specs) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Hunter shared x0.936 (BM and SV factor; MM compensated on its MM-only abilities)).'
    ),
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Bite the enemy, causing {pot1} Physical damage. Its cooldown recovers faster with the hunter\'s haste.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': m.PET_ABILITY, 'SpellClassMask_3': m.PET_BASIC_ATTACK, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 376, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


deterrence_19263 = spell(
    id=19263,
    name='Deterrence',
    school=School.NORMAL,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=90000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=5000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.MOD_DODGE_PERCENT),
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=287),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.MOD_PACIFY),
    ],
    spell_icon_id=83,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 16, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Dodge chance increased by $s1%, chance for ranged attacks to miss you increased by $s2%, $s2% chance to deflect spells, and unable to attack.', 'BaseLevel': 60, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When activated, increases your dodge chance by $s1%, reduces the chance ranged attacks will hit you by $s1% and grants a $s2% chance to deflect spells. While Deterrence is active, you cannot attack. Lasts $d.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'EquippedItemInvTypes': 0, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 2, 'SpellClassSet': 9, 'SpellLevel': 60, 'SpellVisualID_1': 14246},
)


tranquilizing_shot_19801 = spell(
    id=19801,
    name='Tranquilizing Shot',
    school=School.NATURE,
    attributes=65538,
    cooldown_ms=8000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=8,
    range_yards=35.0,
    effects=[
        Effect(type=EffectType.DISPEL, implicit_target_a=6, misc_value=9),
        Effect(type=EffectType.DISPEL, implicit_target_a=6, misc_value=1),
    ],
    spell_icon_id=155,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx6': 8388608, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 60, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Attempts to remove $s1 Enrage and $s2 Magic effect from an enemy target.', 'EffectBasePoints_3': -1, 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_3': 1, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_1': 65536, 'SpellClassMask_3': 256, 'SpellClassSet': 9, 'SpellLevel': 60, 'SpellVisualID_1': 560, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)
# Only on a stock TrainerId no NPC uses; 204 is the live Hunter trainer (docs/spell_learn_level.md).
trained_by(tranquilizing_shot_19801, trainer_id=204, req_level=60, money_cost=50000)


track_demons_19878 = spell(
    id=19878,
    name='Track Demons',
    school=School.NORMAL,
    attributes=151257104,
    category=1239,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1500,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=44, misc_value=3),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=168, misc_value=127),
    ],
    spell_icon_id=214,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 268566560, 'AttributesEx3': 1048576, 'AttributesEx4': 2097152, 'AttributesEx6': 4096, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Tracking Demons.', 'BaseLevel': 32, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Shows the location of all nearby demons on the minimap.  Only one form of tracking can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_3': 2, 'SpellClassSet': 9, 'SpellLevel': 32, 'SpellVisualID_1': 316, 'StartRecoveryCategory': 133},
)


track_dragonkin_19879 = spell(
    id=19879,
    name='Track Dragonkin',
    school=School.NORMAL,
    attributes=151257104,
    category=1239,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1500,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=44, misc_value=2),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=168, misc_value=127),
    ],
    spell_icon_id=1548,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 268566560, 'AttributesEx3': 1048576, 'AttributesEx4': 2097152, 'AttributesEx6': 4096, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Tracking Dragonkin.', 'BaseLevel': 50, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Shows the location of all nearby dragonkin on the minimap.  Only one form of tracking can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_3': 2, 'SpellClassSet': 9, 'SpellLevel': 50, 'SpellVisualID_1': 316, 'StartRecoveryCategory': 133},
)


track_elementals_19880 = spell(
    id=19880,
    name='Track Elementals',
    school=School.NORMAL,
    attributes=151257104,
    category=1239,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1500,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=44, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=168, misc_value=127),
    ],
    spell_icon_id=94,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 268566560, 'AttributesEx3': 1048576, 'AttributesEx4': 2097152, 'AttributesEx6': 4096, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Tracking Elementals.', 'BaseLevel': 26, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Shows the location of all nearby elementals on the minimap.  Only one form of tracking can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_3': 2, 'SpellClassSet': 9, 'SpellLevel': 26, 'SpellVisualID_1': 316, 'StartRecoveryCategory': 133},
)


track_giants_19882 = spell(
    id=19882,
    name='Track Giants',
    school=School.NORMAL,
    attributes=151257104,
    category=1239,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1500,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=44, misc_value=5),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=168, misc_value=127),
    ],
    spell_icon_id=84,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 268566560, 'AttributesEx3': 1048576, 'AttributesEx4': 2097152, 'AttributesEx6': 4096, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Tracking Giants.', 'BaseLevel': 40, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Shows the location of all nearby giants on the minimap.  Only one form of tracking can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_3': 2, 'SpellClassSet': 9, 'SpellLevel': 40, 'SpellVisualID_1': 316, 'StartRecoveryCategory': 133},
)


track_humanoids_19883 = spell(
    id=19883,
    name='Track Humanoids',
    school=School.NORMAL,
    attributes=151257104,
    category=1239,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1500,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=44, misc_value=7),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=168, misc_value=127),
    ],
    spell_icon_id=316,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 268566560, 'AttributesEx3': 1048576, 'AttributesEx4': 2097152, 'AttributesEx6': 4096, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Tracking Humanoids.', 'BaseLevel': 10, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Shows the location of all nearby humanoids on the minimap.  Only one form of tracking can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_3': 2, 'SpellClassSet': 9, 'SpellLevel': 10, 'SpellVisualID_1': 316, 'StartRecoveryCategory': 133},
)


track_undead_19884 = spell(
    id=19884,
    name='Track Undead',
    school=School.NORMAL,
    attributes=151257104,
    category=1239,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1500,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=44, misc_value=6),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=168, misc_value=127),
    ],
    spell_icon_id=170,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 268566560, 'AttributesEx3': 1048576, 'AttributesEx4': 2097152, 'AttributesEx6': 4096, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Tracking Undead.', 'BaseLevel': 18, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Shows the location of all nearby undead on the minimap.  Only one form of tracking can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_3': 2, 'SpellClassSet': 9, 'SpellLevel': 18, 'SpellVisualID_1': 316, 'StartRecoveryCategory': 133},
)


aspect_of_the_wild_20043 = spell(
    id=20043,
    name='Aspect of the Wild',
    school=School.NATURE,
    attributes=327680,
    category=47,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=65, base_points=44, points_per_level=2.5, implicit_target_a=1, apply_aura=143, misc_value=8, radius_yards=30.0),
    ],
    spell_icon_id=266,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 46); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 4 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80',
    raw_overrides={'ActiveIconID': 122, 'AttributesEx6': 67108864, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Nature resistance increased by $s1.', 'BaseLevel': 46, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The hunter, group and raid members within $a1 yards take on the aspect of the wild, increasing Nature resistance by $s1.  Only one Aspect can be active at a time.', 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 4194304, 'SpellClassSet': 9, 'SpellLevel': 46, 'SpellVisualID_1': 5522},
)


distracting_shot_20736 = spell(
    id=20736,
    name='Distracting Shot',
    school=School.ARCANE,
    mechanic=16,
    attributes=65538,
    category=911,
    cooldown_ms=0,
    category_cooldown_ms=8000,
    mana_cost=0,
    mana_cost_pct=7,
    range_yards=35.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.THREAT, base_points=109, points_per_level=1.5, implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=6, apply_aura=AuraType.MOD_TAUNT),
    ],
    spell_icon_id=1499,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 131072, 'AttributesEx2': 131072, 'AttributesEx4': 2048, 'AttributesEx6': 8388608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Distracted.', 'BaseLevel': 12, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Distracts the target to attack you, but has no effect if the target is already attacking you. Lasts $56559d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'MaxLevel': 19, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_1': 65536, 'SpellClassMask_2': 131072, 'SpellClassSet': 9, 'SpellLevel': 12, 'SpellVisualID_1': 5794, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


demoralizing_screech_24423 = spell(
    id=24423,
    name='Demoralizing Screech',
    school=School.NORMAL,
    attributes=67436560,
    category=36,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=10000,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=25.0, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, base_points=-36, points_per_level=-1.78, implicit_target_a=22, implicit_target_b=15, apply_aura=AuraType.MOD_ATTACK_POWER, radius_yards=5.0),
    ],
    spell_icon_id=1579,
    notes=(
        'H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0). '
        'pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. '
        'Potency system P7 (hunter pass): converted to sp_potency=15.6/ap_potency=9.1 (24.7 total, '
        'potency-report base-implied default), split 0.6316/0.3684 (the same family-wide SP/AP ratio '
        '0.120/0.070 shared by Gore/Smack/Swipe/etc.) - this also fixes PLAN F13\'s single-rank-migration '
        'bug that had zeroed this spell\'s SP coefficient to 0. '
        'User decision 2026-10-02: sp_potency 15 / ap_potency 10 (was 15.6/9.1).'
        ' e1 attack power points_per_level -6.8228 -> -1.78 (2026-11-25, raid buff sets, user ruling: baseline buffs at the stock level 60 value): -68 at 20, -104 at 40, -140 at 60 (stock -140 at 60). The old line gave -437 at 60.'
    ),
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Melee attack power reduced by $s2.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Blasts a single enemy for {pot1} damage and lowers the melee attack power of all enemies in melee range by $s2.  Effect lasts $d.', 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 7302, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


prowl_24450 = spell(
    id=24450,
    name='Prowl',
    school=School.NORMAL,
    dispel=DispelType.STEALTH,
    attributes=437583888,
    category=38,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=10000,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=149, points_per_level=2.542372881355932, implicit_target_a=1, apply_aura=16),
        Effect(type=EffectType.APPLY_AURA, base_points=-51, points_per_level=0.1694915254237288, implicit_target_a=1, apply_aura=AuraType.MOD_DECREASE_SPEED),
        Effect(type=EffectType.APPLY_AURA, base_points=19, points_per_level=0.5084745762711864, implicit_target_a=1, apply_aura=79, misc_value=65),
    ],
    spell_icon_id=495,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60 (anchor rank 3 @ level 60); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80',
    raw_overrides={'ActiveIconID': 252, 'AttributesEx': 16, 'AttributesEx2': 2097152, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Stealthed.\r\nMovement speed slowed by $s2%.', 'AuraInterruptFlags': 140291, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Puts your pet in stealth mode, but slows its movement speed by $s2%. The first attack from stealth receives a $s3% bonus to damage.  Lasts until cancelled.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'ExcludeCasterAuraState': 12, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'ProcCharges': 1, 'ProcTypeMask': 332116, 'RangeIndex': 1, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 184, 'StartRecoveryCategory': 1178},
)


furious_howl_24604 = spell(
    id=24604,
    name='Furious Howl',
    school=School.NORMAL,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=40000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=120000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, points_per_level=0.0, implicit_target_a=56, apply_aura=AuraType.MOD_WEAPON_CRIT_PERCENT, radius_yards=100.0),
        None,
    ],
    spell_icon_id=1573,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. H0-P1 (PET.md 4.4): rewritten as a flat +5% melee/ranged crit raid buff (aura 52 bp 4, points_per_level 0 so CalcValue adds nothing at level 60, raw MaxLevel 0), eff1 removed, 0 Focus, 2 min, TargetA 56; group 1025 and the unbind of -24604 are declared in hunter_pet.py. hunter-pet-families F0: SpellClassMask_2 d1 b28 + b29 (0x30000000, the pet utility group Mobility reads)',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Increased melee and ranged critical strike chance.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet lets out a furious howl, increasing the melee and ranged critical strike chance of all party and raid members by $s1%. Does not stack with Leader of the Pack or Rampage.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 0, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 805306368, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 7299},
)


scorpid_poison_24640 = spell(
    id=24640,
    name='Scorpid Poison',
    school=School.NATURE,
    dispel=DispelType.POISON,
    attributes=67436560,
    category=19,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.THREAT, base_points=4, points_per_level=-0.05063291139240506, implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, ap_potency=4.2, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=2000),
    ],
    spell_icon_id=163,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff2 to sp_potency=4.2 (potency-report base-implied default). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 2097664, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': '{pot2} Nature damage every $t2 sec.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Stings an enemy for {pot2.total} Nature damage over $d.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 19, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


lightning_breath_24844 = spell(
    id=24844,
    # LS5b ruling 4 (level60-stat-curve, 2026-11-20): base_potency 23.2 -> ap_potency 23.2: the pet's own attack power
    # (owner RAP + SP shares, spell_hunter_pet.cpp) scales it; the tooltip reads those owner shares.
    pet_owner_scaling=(PET_AP_FROM_RAP_PCT["value"], PET_AP_FROM_SP_PCT["value"]),
    name='Lightning Breath',
    school=School.NATURE,
    attributes=65536,
    category=2,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=20.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=23.2, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=62,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to base_potency=23.2 (potency-report base-implied default; this effect carried no live SP/AP coefficient, so base_potency keeps it scaling with neither stat rather than introducing new gear scaling).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'ChannelInterruptFlags': 2, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Breathes lightning, instantly dealing {pot1} Nature damage to a single target.', 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'InterruptFlags': 4, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'ProcCharges': 1, 'ProcTypeMask': 40, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 173, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


multi_shot_25294 = spell(
    id=25294,
    name='Multi-Shot',
    school=School.NORMAL,
    attributes=65538,
    category=85,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=10000,
    mana_cost=0,
    mana_cost_pct=9,
    range_yards=35.0,
    effects=[
        Effect(type=121, base_points=149, implicit_target_a=6, chain_targets=3),
    ],
    spell_icon_id=85,
    notes='pulled from existing data; step-7: superseded rank, kept (referenced by item_template spellid). S2-FIX F-2: CastingTimeIndex 18, like 2643 (no hidden 0.5 s cast)',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx5': 32768, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 60, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Fires several missiles, hitting $x1 targets for an additional $s1 damage.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'InterruptFlags': 9, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 30.0, 'SpellClassMask_1': 4096, 'SpellClassSet': 9, 'SpellLevel': 60, 'SpellPriority': 50, 'SpellVisualID_1': 567, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


serpent_sting_25295 = spell(
    id=25295,
    name='Serpent Sting',
    school=School.NATURE,
    dispel=DispelType.POISON,
    attributes=65538,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=9,
    range_yards=35.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=110, implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=3000, potency_excluded='legacy rank-capped: superseded rank (MaxLevel 66) kept only because an item_template row casts this exact id - potency forces MaxLevel=0, which would silently uncap it (potency system P7, same category as P4 warlock / P5 mage precedent).'),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=6, apply_aura=271, misc_value=127),
    ],
    spell_icon_id=536,
    notes='pulled from existing data; step-7: superseded rank, kept (referenced by item_template spellid). Potency system P7 (hunter pass): left excluded (legacy rank-capped), not converted.',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx6': 8388608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Causes $s1 Nature damage every $t1 seconds.', 'BaseLevel': 60, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Stings the target, causing ${$RAP*0.2+$m1*$d/3} Nature damage over $d.  Only one Sting per Hunter can be active on any one target.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': 162311, 'EffectSpellClassMaskB_2': 2290221313, 'EffectSpellClassMaskB_3': 246273, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'MaxLevel': 66, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 9', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_1': 16384, 'SpellClassSet': 9, 'SpellLevel': 60, 'SpellVisualID_1': 3179, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


aspect_of_the_hawk_25296 = spell(
    id=25296,
    name='Aspect of the Hawk',
    school=School.NATURE,
    attributes=327680,
    category=47,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=119, implicit_target_a=1, apply_aura=124),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=6150),
    ],
    spell_icon_id=112,
    notes='pulled from existing data; step-7: superseded rank, kept (referenced by item_template spellid)',
    raw_overrides={'ActiveIconID': 122, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Increases ranged attack power by $s1.', 'BaseLevel': 60, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The hunter takes on the aspects of a hawk, increasing ranged attack power by $s1.  Only one Aspect can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 7', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcTypeMask': 87376, 'RangeIndex': 1, 'SpellClassMask_1': 1048576, 'SpellClassSet': 9, 'SpellLevel': 60, 'SpellVisualID_1': 3161},
)


kill_command_34026 = spell(
    id=34026,
    name='Kill Command',
    school=School.NORMAL,
    attributes=327680,
    cast_time_ms=0,
    cooldown_ms=6000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=3,
    range_yards=40.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=42.7387, potency_kind='direct', implicit_target_a=6),  # GS5 S18 x1.15 (was 37.1641); GS5 S7 x0.90 (was 44.4016); GS5 P4 P2 undone; GS5 P2 x1.075 (was 44.4016); GS5 M3 x0.962 (was 46.1555); GS3 x0.80 (was 57.6944); R4 x0.95 (R3 x0.935 overshot); R1 x0.931; TUNE1: was 75; 2026-11-01 pass 1031: 86.0 -> 98.9 -> 108.79
        Effect(type=EffectType.DUMMY, implicit_target_a=6),
    ],
    spell_icon_id=2226,
    tooltip_vars=bm_kill_command_1160,
    notes=(
        'H0-P2 (PET.md 6.2): rewritten in place as a hunter-damage pet command. eff0 SCHOOL_DAMAGE ap_potency 75, '
        'eff1 DUMMY (script hook, spell_hun_kill_command_rework), no aura and no duration (inert by data, 6.1), '
        'Category 0, RecoveryTime 6000, GCD 1500/133, 40 yd, AttributesEx/Ex2 0, SpellLevel 10, d1 b11 unchanged.'
        ' Effect 1 ap_potency 86.0 -> 98.9 (2026-11-01, DPS balance pass 1031, user ruling: Kill Command +15%).'
        ' Effect 1 ap_potency 98.9 -> 108.79 (2026-11-01, DPS balance pass 1031 round B3, user ruling: Kill Command +10%).'
        ' Effect 1 ap_potency 108.79 -> 75.5 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: BM x0.694).'
        ' Effect 1 ap_potency 75.5 -> 67.95 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: BM x0.90).'
        ' Effect 1 ap_potency 67.95 -> 65.232 (2026-11-21, level60-stat-curve round S11: trims after S10, user ruling: BM x0.96 on Kill Command and the Wolf commands / Stomp).'
        ' Effect 1 ap_potency 65.232 -> 60.731 (2026-11-26, raid-buff-sets retune R1, user ruling: BM x0.931).'
        ' Effect 1 ap_potency 60.731 -> 56.7835 (2026-11-26, raid-buff-sets retune R3, user ruling: BM x0.935 on its BM-only abilities, BM 1,570 -> ~1,520).'
        ' Effect 1 ap_potency 56.7835 -> 57.6944 (2026-11-26, raid-buff-sets retune R4: x0.95 instead of x0.935, R3 measured 1,491).'
        ' Effect 1 ap_potency 57.6944 -> 46.1555 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: BM x0.80 on its BM-only abilities, BM 1,732 -> ~1,520).'
        ' Effect 1 ap_potency 46.1555 -> 44.4016 (x0.962) (2026-11-28, gear-scaling GS5 M3, user ruling: BM -2.5% DPS-neutral trim, x0.962 on its BM-only abilities).'
        ' Effect 1 ap_potency 44.4016 -> 47.7317 (x1.075) (2026-11-29, gear-scaling GS5 P2, user ruling: Proc Chance reach, Beast Mastery option B: the sim and bot build take Cobra Strikes 3/3 for Longevity 3/3, which costs more than Cobra Strikes and the Aspect of the Beast rework add; DPS-neutral x1.075 on its BM-only abilities).'
        ' Effect 1 ap_potency 47.7317 -> 44.4016 (x1/1.075, P2 x1.075 undone) (2026-11-29, gear-scaling GS5 P4, user ruling: BM A, Aspect of the Beast pet buff 10 -> 15 sec pays for it).'
        ' Effect 1 ap_potency 44.4016 -> 39.9614 (x0.90) (2026-12-01, gear-scaling GS5 S7, user ruling BM B: Kill Command joins the Cooldown Haste allow list (Player.cpp); the ilvl 66 kit carries 66 Cooldown Haste rating = 11%, so ~+11% casts). Effect 1 ap_potency 39.9614 -> 37.1641 (x0.93) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Beast Mastery x0.93 on its BM-only abilities (x0.936 uniform, landed for the untouched Auto Shot)).'
        ' Effect 1 ap_potency 37.1641 -> 42.7387 (x1.15) (2026-12-02, gear-scaling GS5 S18, user ruling: S17 measured BM 1,484 at ilvl 66 (gain x1.765); Lunge and Rip Throat back to their step 5 values and Kill Command +15% bring ilvl 66 back to ~1,520).'
    ),
    raw_overrides={
        'AuraDescription_Lang_Mask': 16712188,
        'BaseLevel': 10,
        'CastingTimeIndex': 1,
        'DefenseType': 3,
        # Index 0 = no duration: a falsy duration_ms mints the permanent (-1) row, and 34026 must never be an aura (PET 6.1).
        'DurationIndex': 0,
        'Description_Lang_Mask': 16712190,
        # Concatenation, not an f-string: the {pot1*kc} placeholder must keep its braces.
        'Description_Lang_enUS': (
            'Give the command to kill, causing your pet to instantly appear behind your target and strike it for '
            '{pot1*kc} Physical damage.$?s19574[ Reduces the remaining cooldown of your Bestial Wrath by '
            + str(int(KILL_COMMAND_BW_REDUCTION_MS['value']) // 1000) + ' sec.][] Requires a pet.'
        ),
        'EffectChainAmplitude_1': 1.0,
        'EffectChainAmplitude_2': 1.0,
        'EffectChainAmplitude_3': 1.0,
        'EquippedItemClass': -1,
        'NameSubtext_Lang_Mask': 16712190,
        'Name_Lang_Mask': 16712190,
        'PreventionType': 1,
        'ProcChance': 101,
        'SpellClassMask_2': 2048,
        'SpellClassSet': 9,
        'SpellLevel': 10,
        'StartRecoveryCategory': 133,
        'StartRecoveryTime': 1500,
    },
)
# Learned at 10 from the Hunter trainers 204 and 205 (PET.md 6.2); stock trainer 7 has no users.
trained_by(kill_command_34026, trainer_id=204, req_level=10)
trained_by(kill_command_34026, trainer_id=205, req_level=10)


aspect_of_the_viper_34074 = spell(
    id=34074,
    name='Aspect of the Viper',
    school=School.NATURE,
    attributes=327680,
    category=47,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=-1, implicit_target_a=1, trigger_spell=0),
    ],
    spell_icon_id=2227,
    notes='pulled from existing data',
    raw_overrides={'ActiveIconID': 122, 'AttributesEx': 1024, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Ranged attacks may poison the target, restoring mana.', 'BaseLevel': 20, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The hunter takes on the aspect of the viper. Your ranged attacks have a $h% chance to poison the target for $201602d, restoring ${$201602m1/100}.1% of your maximum mana every $201602t1 sec. Only one Aspect can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 20, 'ProcTypeMask': 0x140, 'RangeIndex': 1, 'SpellClassMask_2': 262144, 'SpellClassSet': 9, 'SpellLevel': 20, 'SpellVisualID_1': 3399},
)
# Only on a stock TrainerId no NPC uses; 204 is the live Hunter trainer (docs/spell_learn_level.md).
trained_by(aspect_of_the_viper_34074, trainer_id=204, req_level=20, money_cost=2200)


misdirection_34477 = spell(
    id=34477,
    name='Misdirection',
    school=School.NORMAL,
    attributes=33619984,
    cast_time_ms=0,
    cooldown_ms=30000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=9,
    range_yards=100.0,
    duration_ms=30000,
    effects=[
        Effect(type=130, base_points=99, implicit_target_a=57),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2231,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 67634176, 'AttributesEx2': 8, 'AttributesEx3': 67108865, 'AttributesEx6': 67108864, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Redirecting threat.', 'AuraInterruptFlags': 131072, 'BaseLevel': 20, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The current party or raid member targeted will receive the threat caused by your next damaging attack and all actions taken for $35079d afterwards.', 'EffectBasePoints_3': -1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_3': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 100, 'ProcTypeMask': 2167124, 'SpellClassMask_2': 1048576, 'SpellClassSet': 9, 'SpellLevel': 20, 'SpellVisualID_1': 8373, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


snake_trap_34600 = spell(
    id=34600,
    name='Snake Trap',
    school=School.FIRE,
    attributes=65536,
    category=1249,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=30000,
    mana_cost=0,
    mana_cost_pct=9,
    range_yards=30.0,
    duration_ms=30000,
    effects=[
        Effect(type=106, die_sides=0, implicit_target_a=87, misc_value=183957, radius_yards=2.0),
    ],
    spell_icon_id=2295,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 30, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Throw a trap at the target location that will release several venomous snakes to attack the first enemy to approach.  The snakes will die after $57879d.  Trap will exist for $d.  Only one trap can be active at a time.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 1, 'NameSubtext_Lang_Mask': 16712190, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 4, 'SpellClassMask_1': 128, 'SpellClassSet': 9, 'SpellLevel': 30, 'SpellVisualID_1': 3302, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'Targets': 0x40},
)


fire_breath_34889 = spell(
    id=34889,
    name='Fire Breath',
    school=School.FIRE,
    attributes=65536,
    category=2,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=20.0,
    duration_ms=2000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=12.3, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, ap_potency=9.5, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=1000),
    ],
    spell_icon_id=2128,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff1 to sp_potency=12.3, eff2 to sp_potency=9.5 (both potency-report base-implied defaults; base wins over the live 0.333/0.167 SP coefficients per the mismatch rule). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AttributesEx2': 536870912, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Fire damage every $t second.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'ChannelInterruptFlags': 2, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Breathes Fire on the target for {pot1} damage plus {pot2.total} damage over $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'InterruptFlags': 5, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'ProcTypeMask': 40, 'SpellClassMask_2': 268436480, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 8256, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


gore_35290 = spell(
    id=35290,
    name='Gore',
    school=School.NORMAL,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=35.1, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=1578,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=22.2/ap_potency=12.9 (35.1 total, potency-report base-implied default), split 0.6316/0.3684 to match the live SP/AP coefficient ratio (0.120/0.070), same family-sibling treatment P7 used for Claw/Smack. H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your boar gores the enemy for {pot1}.  Causes double damage if used within 6 sec of a Charge.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'ImplicitTargetA_2': 6, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 6762, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


poison_spit_35387 = spell(
    id=35387,
    name='Poison Spit',
    school=School.NATURE,
    dispel=DispelType.POISON,
    attributes=65536,
    category=18,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=10000,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=30.0,
    duration_ms=8000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, ap_potency=5.6, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=2000),
        Effect(type=EffectType.APPLY_AURA, base_points=-26, implicit_target_a=6, apply_aura=216),
    ],
    spell_icon_id=68,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff1 to sp_potency=5.6 (potency-report base-implied default). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AttributesEx5': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Nature damage inflicted every $t1 sec.\r\nCasting speed slowed by $s2%.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Spits poison at an enemy, dealing {pot1.total} Nature damage over $d and reduces the target's casting speed by $s2% for $d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'InterruptFlags': 9, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'Speed': 40.0, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 7910, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


smack_49966 = spell(
    id=49966,
    name='Smack',
    school=School.NORMAL,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=4000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=kits.pet_trim(kits.basic_potency(25.5, 'Ferocity')), potency_kind='direct', implicit_target_a=6),
    ],
    pet_owner_scaling=(PET_AP_FROM_RAP_PCT["value"], PET_AP_FROM_SP_PCT["value"]),
    spell_icon_id=473,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 11 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=21.2/ap_potency=12.4 (33.6 total, potency-report base-implied default), split 0.6316/0.3684 to match the live SP/AP coefficient ratio (0.120/0.070), same family-sibling treatment P7 used for Claw/Smack.. H0-P1 (PET.md 4.3): 0 Focus, RecoveryTime 4000, pure AP ap_potency 25.5 (sp_potency removed, pet SP is 0), d2 b23 PET_BASIC_ATTACK added (SpellClassMask_3), pet_owner_scaling so the tooltip reads $RAP and $SP (4.3a). Ruling 23 (user 2026-11-13, hunter-pet-families): ap_potency 25.5 -> x1.5 (kits.basic_potency, Ferocity/Tenacity basic scale).'
    ' Effect 1 ap_potency 38.25 -> 26.5455 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: BM x0.694).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Smack the enemy, causing {pot1} Physical damage. Its cooldown recovers faster with the hunter\'s haste.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': m.PET_ABILITY, 'SpellClassMask_3': m.PET_BASIC_ATTACK, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 6762, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


pin_50245 = spell(
    id=50245,
    # LS5b ruling 4 (level60-stat-curve, 2026-11-20): base_potency 12.3 -> ap_potency 12.3: the pet's own attack power
    # (owner RAP + SP shares, spell_hunter_pet.cpp) scales it; the tooltip reads those owner shares.
    pet_owner_scaling=(PET_AP_FROM_RAP_PCT["value"], PET_AP_FROM_SP_PCT["value"]),
    name='Pin',
    school=School.NORMAL,
    dispel=DispelType.MAGIC,
    mechanic=Mechanic.ROOT,
    attributes=1073741840,
    cast_time_ms=0,
    cooldown_ms=40000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=4000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=6, apply_aura=AuraType.MOD_ROOT),
        Effect(type=EffectType.APPLY_AURA, ap_potency=12.3, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=1000),
    ],
    spell_icon_id=2679,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff2 to base_potency=12.3 (potency-report base-implied default; this effect carried no live SP/AP coefficient, so base_potency keeps it scaling with neither stat rather than introducing new gear scaling).',
    raw_overrides={'AttributesEx': 516, 'AttributesEx5': 32, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Pinned in place.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Pins the target in place, and squeezes for {pot2.total} damage over $d.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 100, 'RangeIndex': 2, 'ShapeshiftExclude': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 5287},
)


swipe_50256 = spell(
    id=50256,
    name='Swipe',
    school=School.NORMAL,
    attributes=262160,
    category=85,
    cast_time_ms=0,
    cooldown_ms=5000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=25.8, potency_kind='direct', implicit_target_a=6, chain_targets=1000),
    ],
    spell_icon_id=1562,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=16.3/ap_potency=9.5 (25.8 total, potency-report base-implied default), split 0.6316/0.3684 to match the live SP/AP coefficient ratio (0.120/0.070), same family-sibling treatment P7 used for Claw/Smack. H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AttributesEx2': 4096, 'AttributesEx5': 32768, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Swipe nearby enemies, inflicting {pot1} damage.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 189, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


tendon_rip_50271 = spell(
    id=50271,
    name='Tendon Rip',
    school=School.NORMAL,
    mechanic=Mechanic.SNARE,
    attributes=263184,
    category=36,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=20000,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-51, implicit_target_a=6, apply_aura=AuraType.MOD_DECREASE_SPEED),
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=14.2, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=138,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff2 to sp_potency=14.2 (potency-report base-implied default).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Movement speed reduced by $s1%.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Tears at an enemy's legs for {pot2} damage and reduces movement speed by $s1% for $d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 842},
)
unbind_bonus_coefficients(tendon_rip_50271)  # stale spell_bonus_data row overrode the potency coefficient (D1)


spore_cloud_50274 = spell(
    id=50274,
    name='Spore Cloud',
    school=School.NATURE,
    attributes=16,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=6.0,
    duration_ms=9000,
    effects=[
        Effect(type=EffectType.PERSISTENT_AREA_AURA, ap_potency=15.0, potency_kind='periodic', implicit_target_a=53, implicit_target_b=16, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=3000, radius_yards=6.0),
        Effect(type=EffectType.PERSISTENT_AREA_AURA, base_points=-4, implicit_target_a=28, apply_aura=101, misc_value=1, radius_yards=6.0),
    ],
    spell_icon_id=2681,
    notes="pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. '\n          'Potency system (user decision 2026-10-02, P8 review item): sp_potency=15 periodic, about today\\'s real '\n          'damage at typical pet SP. Base-implied was 3.2 (gutted the 0.333 SP scaling), coefficient-implied 38.8. '\n          'The stock 0.333 spell_bonus_data row is unbound below so the generated coefficient applies. H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).",
    raw_overrides={'AttributesEx': 512, 'AttributesEx3': 262144, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Nature damage inflicted every $t1 sec.\r\nArmor reduced by $s2%.', 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Dusts nearby enemies with spores causing {pot1} Nature damage every $t1 sec for $d and reducing armor by $s2%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 31, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 10409, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


serenity_dust_50318 = spell(
    id=50318,
    # LS5b ruling 4 (level60-stat-curve, 2026-11-20): base_potency 5.9 -> ap_potency 5.9: the pet's own attack power
    # (owner RAP + SP shares, spell_hunter_pet.cpp) scales it; the tooltip reads those owner shares.
    pet_owner_scaling=(PET_AP_FROM_RAP_PCT["value"], PET_AP_FROM_SP_PCT["value"]),
    name='Serenity Dust',
    school=School.NATURE,
    dispel=DispelType.MAGIC,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=60000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, ap_potency=8.26, potency_kind='heal_periodic', implicit_target_a=1, apply_aura=AuraType.PERIODIC_HEAL, amplitude=3000),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=166),
    ],
    spell_icon_id=1714,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff1 to base_potency=5.9 (potency-report base-implied default; this effect carried no live SP/AP coefficient, so base_potency keeps it scaling with neither stat rather than introducing new gear scaling).'
          ' Effect 1 ap_potency 5.9 -> 8.26 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: attack-power heals and absorbs option A, restore x1.40).',
    raw_overrides={'AttributesEx2': 524288, 'AttributesEx3': 128, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Attack power increased by $s2%.\r\nHealing {pot1} damage every $t1 seconds.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "The moth's wings produce a cloud of dust that increases its attack power by $s2% and heals it for {pot1.total} over $d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 8, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftMask': 2147483648, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 8529},
)


bad_attitude_50433 = spell(
    id=50433,
    name='Bad Attitude',
    school=School.NORMAL,
    cast_time_ms=0,
    cooldown_ms=120000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=45000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=6, points_per_level=1.0379746835443038, die_sides=3, implicit_target_a=1, apply_aura=15),
    ],
    spell_icon_id=1581,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Snap back when struck.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Snap back for $s1 damage at any target that strikes you for the next $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 8, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 5287, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


nether_shock_50479 = spell(
    id=50479,
    name='Nether Shock',
    school=School.SHADOW,
    category=19,
    cast_time_ms=0,
    cooldown_ms=40000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=20.0,
    effects=[
        Effect(type=EffectType.TRIGGER_SPELL, die_sides=0, mechanic=26, implicit_target_a=6, trigger_spell=62347),
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=18.3, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=2027,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff2 to sp_potency=18.3 (potency-report base-implied default). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Instantly lashes an enemy for {pot2} Shadow damage.  Also interrupts spellcasting and prevents any spell in that school from being cast for $62347d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 4209},
)


savage_rend_50498 = spell(
    id=50498,
    # LS5b ruling 4 (level60-stat-curve, 2026-11-20): base_potency 1.7 -> ap_potency 1.7: the pet's own attack power
    # (owner RAP + SP shares, spell_hunter_pet.cpp) scales it; the tooltip reads those owner shares.
    pet_owner_scaling=(PET_AP_FROM_RAP_PCT["value"], PET_AP_FROM_SP_PCT["value"]),
    name='Savage Rend',
    school=School.NORMAL,
    mechanic=15,
    attributes=16,
    cast_time_ms=0,
    cooldown_ms=60000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=16.8, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, ap_potency=1.7, potency_kind='periodic', mechanic=15, implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=5000),
    ],
    spell_icon_id=245,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff1 to sp_potency=10.6/ap_potency=6.2 (16.8 total, split 0.6316/0.3684 matching the live 0.120/0.070 SP/AP coefficient ratio, same family-sibling treatment P7 used for Claw/Smack), eff2 to base_potency=1.7 (potency-report base-implied default; eff2 carried no live SP/AP coefficient, so base_potency keeps it scaling with neither stat). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Physical damage inflicted every $t2 sec.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Slashes the enemy with the raptor's talons for {pot1} damage, and causes the target to bleed for {pot2} damage every $t2 sec for $d.  Successful critical strikes with this ability temporarily boost the raptor's damage by $50872s1% for $50872d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 100, 'ProcTypeMask': 16, 'RangeIndex': 2, 'SpellClassMask_2': 1342177280, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 372},
)


ravage_50518 = spell(
    id=50518,
    name='Ravage',
    school=School.NORMAL,
    mechanic=Mechanic.STUN,
    attributes=16,
    category=65,
    cast_time_ms=0,
    cooldown_ms=40000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=2000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=19.4, ap_potency=11.3, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=6, apply_aura=AuraType.MOD_STUN),
    ],
    spell_icon_id=2253,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=19.4/ap_potency=11.3 (30.7 total, potency-report base-implied default), split 0.6316/0.3684 to match the live SP/AP coefficient ratio (0.120/0.070), same family-sibling treatment P7 used for Claw/Smack.',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Stunned.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Violently attacks an enemy for {pot1}, stunning it for $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 8102},
)


sonic_blast_50519 = spell(
    id=50519,
    name='Sonic Blast',
    school=School.NATURE,
    attributes=16,
    cast_time_ms=0,
    cooldown_ms=60000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=80,
    mana_cost_pct=0,
    range_yards=20.0,
    duration_ms=2000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=17.9, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, mechanic=Mechanic.STUN, implicit_target_a=6, apply_aura=AuraType.MOD_STUN),
    ],
    spell_icon_id=1577,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=17.9 (potency-report base-implied default). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Stunned.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Emits a piercing shriek, inflicting {pot1} Nature damage and stunning the target for $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'ImplicitTargetA_3': 25, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 7642},
)


snatch_50541 = spell(
    id=50541,
    name='Snatch',
    school=School.NORMAL,
    mechanic=3,
    attributes=16,
    category=109,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=60000,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=25.8, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=6, apply_aura=AuraType.MOD_DISARM),
    ],
    spell_icon_id=168,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=16.3/ap_potency=9.5 (25.8 total, potency-report base-implied default), split 0.6316/0.3684 to match the live SP/AP coefficient ratio (0.120/0.070), same family-sibling treatment P7 used for Claw/Smack. H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 134218240, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Disarmed!', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "The bird of prey grabs the enemy's weapon with its talons, causing {pot1} damage and disarming them for $d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 398},
)


master_s_call_53271 = spell(
    id=53271,
    name="Master's Call",
    school=School.NORMAL,
    attributes=16,
    cast_time_ms=0,
    cooldown_ms=60000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=7,
    range_yards=25.0,
    effects=[
        Effect(type=EffectType.DUMMY, base_points=54215, implicit_target_a=21),
        Effect(type=77, base_points=56650, implicit_target_a=5),
    ],
    spell_icon_id=3486,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 56, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet attempts to remove all root and movement impairing effects from itself and its target, and causes your pet and its target to be immune to all such effects for $54216d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 268435456, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'SpellClassMask_3': 4, 'SpellClassSet': 9, 'SpellLevel': 56, 'SpellVisualID_1': 11997},
)


kill_shot_53351 = spell(
    id=53351,
    name='Kill Shot',
    school=School.NORMAL,
    attributes=4259858,
    category=1226,
    cooldown_ms=0,
    category_cooldown_ms=15000,
    mana_cost=0,
    mana_cost_pct=7,
    range_yards=45.0,
    effects=[
        # Flat part on potency with no stat coefficient (a weapon effect never reads one); it is added before
        # effect 1's percent multiplies the hit, so it is paid out x4.
        Effect(type=17, base_potency=11.62, potency_kind='direct', implicit_target_a=6),
        Effect(type=31, weapon_potency=266, implicit_target_a=6),
    ],
    spell_icon_id=3676,
    notes=(
        'Flat part 205 (hand) -> base_potency 17.5 (46.8 at 60), weapon 200% (hand) -> weapon_potency 400, the '
        'SpellEffects.cpp 0.4 x RAP add gated off by SpellPotency::IsDeclared (2026-11-01, potency audit fix F14). '
        'Matched on the hunter sim bow (Ancient Bone Bow 78-145, 2.8 s, no ammo): old 2 x (weapon + 205) + 0.4 RAP = '
        '633 + 0.8 RAP, new 4 x (weapon + 46.8) = 633 + 0.8 RAP; level 60 at 1,000 RAP 1,433 -> 1,433 (average). '
        'Not in sims. '
        'pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 71); RealPointsPerLevel from rank1->top-rank-fallback (anchor rank 3 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80'
        ' Effect 1 base_potency 17.5 -> 11.62 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: MM x0.664).'
        ' Effect 2 weapon_potency 400 -> 266 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: MM x0.664).'
    ),
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx4': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 40, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'You attempt to finish the wounded target off, firing a long range attack dealing $s2% of (your weapon damage + {pot1.avg}). Kill Shot can only be used on enemies that have 20% or less health.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'InterruptFlags': 4, 'MaxLevel': 0, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 155, 'Speed': 40.0, 'SpellClassMask_2': 8388608, 'SpellClassSet': 9, 'SpellLevel': 40, 'SpellVisualID_1': 11780, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'TargetAuraState': 2},
)


froststorm_breath_54644 = spell(
    id=54644,
    name='Froststorm Breath',
    school=School.NATURE | School.FROST,
    category=1247,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=10000,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=30.0,
    duration_ms=5000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=37.4, potency_kind='direct', implicit_target_a=6, chain_targets=1),
        Effect(type=EffectType.TRIGGER_SPELL, die_sides=0, implicit_target_a=6, trigger_spell=54689),
        Effect(type=EffectType.APPLY_AURA, base_points=-51, mechanic=Mechanic.SNARE, implicit_target_a=6, apply_aura=AuraType.MOD_DECREASE_SPEED),
    ],
    spell_icon_id=62,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=37.4 (potency-report base-implied default). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Slowed for $d.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet simultaneously breathes frost and lightning at an enemy target, inflicting {pot1} Frost and Nature damage and slowing the target for $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'InterruptFlags': 8, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 4200},
)


monstrous_bite_54680 = spell(
    id=54680,
    name='Monstrous Bite',
    school=School.NORMAL,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=26.2, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.TRIGGER_SPELL, die_sides=0, trigger_spell=54681),
    ],
    spell_icon_id=599,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=16.5/ap_potency=9.7 (26.2 total, potency-report base-implied default), split 0.6316/0.3684 to match the live SP/AP coefficient ratio (0.120/0.070), same family-sibling treatment P7 used for Claw/Smack. H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your devilsaur ferociously bites the enemy, causing {pot1} damage, and boosts its own damage by 3% for 12 seconds.  This effect stacks 3 times.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 376, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


venom_web_spray_54706 = spell(
    id=54706,
    name='Venom Web Spray',
    school=School.NATURE,
    dispel=DispelType.MAGIC,
    mechanic=Mechanic.ROOT,
    attributes=1073807360,
    cast_time_ms=0,
    cooldown_ms=40000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=30.0,
    duration_ms=4000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=6, apply_aura=AuraType.MOD_ROOT),
        Effect(type=EffectType.APPLY_AURA, ap_potency=19.1, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=1000),
    ],
    spell_icon_id=272,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff2 to sp_potency=19.1 (potency-report base-implied default; base wins over the live 0.333 SP coefficient per the mismatch rule). No tooltip token existed for this effect value in either Description_Lang_enUS or AuraDescription_Lang_enUS, so none was added. H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Webbed and taking Nature damage over time.', 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Sprays toxic webs at the target, preventing movement for $d and causing Nature damage over time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 12013},
)


acid_spit_55749 = spell(
    id=55749,
    # LS5b ruling 4 (level60-stat-curve, 2026-11-20): base_potency 35.9 -> ap_potency 35.9: the pet's own attack power
    # (owner RAP + SP shares, spell_hunter_pet.cpp) scales it; the tooltip reads those owner shares.
    pet_owner_scaling=(PET_AP_FROM_RAP_PCT["value"], PET_AP_FROM_SP_PCT["value"]),
    name='Acid Spit',
    school=School.NATURE,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=30.0,
    duration_ms=30000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=35.9, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=6, apply_aura=101, misc_value=1),
    ],
    spell_icon_id=636,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to base_potency=35.9 (potency-report base-implied default; this effect carried no live SP/AP coefficient, so base_potency keeps it scaling with neither stat rather than introducing new gear scaling).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Armor reduced by $s2%.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'CumulativeAura': 2, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your worm spits acid at an enemy, causing {pot1} Nature damage and reducing its armor by $s2% per Acid Spit for $d.  Can be applied up to 2 times.', 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'InterruptFlags': 8, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'Speed': 24.0, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 854, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


sting_56626 = spell(
    id=56626,
    name='Sting',
    school=School.NATURE,
    dispel=DispelType.MAGIC,
    attributes=16,
    category=1133,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=6000,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=20000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=18.3, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, base_points=-6, implicit_target_a=6, apply_aura=101, misc_value=1),
    ],
    spell_icon_id=110,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=18.3 (potency-report base-implied default). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 98816, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Decreases armor by $s2%.  Cannot stealth or turn invisible.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your wasp stings for {pot1} Nature damage, and decreases the armor of the target by $s2% for $d.  While affected, the target cannot stealth or turn invisible.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'ImplicitTargetA_3': 6, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 192, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


steady_shot_56641 = spell(
    id=56641,
    name='Steady Shot',
    school=School.NORMAL,
    attributes=4259858,
    # PT-3: SpellInfo::CalcCastTime adds 500 ms to every ranged-slot shot before mods, so the base cast is the
    # stock 1000 ms (CastingTimeIndex 4) + 500 = 1.5 s live. The typed value and the raw twin move together.
    # Side effect: the tooltip shows "1 sec cast" while the real cast is 1.5 s.
    cast_time_ms=1000,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=5,
    range_yards=35.0,
    effects=[
        # The potency time basis stays at the live 1.5 s cast (DBC 1000 ms + the engine's 500 ms), not cast_time_ms.
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=27.0089, potency_kind='direct', time_basis_ms=1500,
               implicit_target_a=6),   # 2026-11-01 pass 1031: ap_potency 49.0 -> 44.1; 2026-11-15: 44.1 -> 52.92
    ],
    spell_icon_id=2228,
    tooltip_vars=bm_steady_shot_1150,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 50); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 4 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P7 (hunter pass): converted effect 1 (the flat + AP-scaling term) to ap_potency=42.6 (potency-report default, base/coef already agreed); the raw weapon+ammo damage added in SpellEffects.cpp\'s SPELLFAMILY_HUNTER case is real weapon itemization, not hard-coded AP math (no RAP term there), so it is untouched. Effect 1 ap_potency 49.0 -> 44.1 (2026-11-01, DPS balance pass 1031, user ruling: Steady Shot -10%). Effect 1 ap_potency 44.1 -> 52.92 (2026-11-15, balance on the Normal-tier kits, user ruling: Steady Shot +20%); the raw weapon+ammo damage added in C++ is not scaled.'
    ' Effect 1 ap_potency 52.92 -> 36.726 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: BM x0.694).'
    ' Effect 1 ap_potency 36.726 -> 33.0534 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: BM / MM x0.90 (shared shot)).'
    ' Effect 1 ap_potency 33.0534 -> 29.7481 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Hunter BM / MM shared shot x0.90 (Steady Shot, Arcane Shot, Serpent Sting), BM 1,732 and MM 1,682 -> ~1,520).'
    ' Effect 1 ap_potency 29.7481 -> 28.8557 (x0.97; Steady Shot (Nature) 201803 follows) (2026-11-28, gear-scaling GS5 M3, user ruling: BM -2.5% / MM -2% DPS-neutral trim, Hunter BM / MM shared shot x0.97 (Steady Shot, Arcane Shot, Serpent Sting)). Effect 1 ap_potency 28.8557 -> 27.0089 (x0.936; Steady Shot (Nature) 201803 follows) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Hunter shared x0.936 (BM and SV factor; MM compensated on its MM-only abilities)).',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx4': 134217728, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 4, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'A steady shot that causes {pot1*steady} Physical damage.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'InterruptFlags': 15, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_3': m.STEADY_SHOT, 'SpellClassSet': 9, 'SpellLevel': 8, 'SpellVisualID_1': 8155, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)
# 204 is the live Hunter trainer; Steady Shot is a baseline at 8 (hunter-rework SHARED B1).
trained_by(steady_shot_56641, trainer_id=204, req_level=8)


stampede_57386 = spell(
    id=57386,
    name='Stampede',
    school=School.NORMAL,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=60000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=60000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=52.7, potency_kind='direct', implicit_target_a=6),
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=6, apply_aura=255, misc_value=15),
    ],
    spell_icon_id=3066,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=52.7 (potency-report base-implied default; base wins over the live 0.333 SP coefficient per the mismatch rule). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'All bleed effects cause $s3% additional damage.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your rhino slams into a nearby enemy for {pot1} damage, causing it to take $s3% additional damage from bleed effects for $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMechanic_2': 6, 'EquippedItemClass': -1, 'ImplicitTargetA_2': 53, 'InterruptFlags': 15, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 9248},
)


lava_breath_58604 = spell(
    id=58604,
    name='Lava Breath',
    school=School.FIRE,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=30.0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=37.4, potency_kind='direct', implicit_target_a=6, chain_targets=1),
        Effect(type=EffectType.TRIGGER_SPELL, die_sides=0, implicit_target_a=6, trigger_spell=58605),
        Effect(type=EffectType.APPLY_AURA, base_points=-26, implicit_target_a=6, apply_aura=216),
    ],
    spell_icon_id=1197,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=37.4 (potency-report base-implied default). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Casting speed slowed by $s3%.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Your pet breathes a double gout of molten lava at the target for {pot1} Fire damage and reduces the target's casting speed by $s3% for $d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'InterruptFlags': 8, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 8489, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


rake_59881 = spell(
    id=59881,
    name='Rake',
    school=School.NORMAL,
    attributes=262160,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=9000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=8.4, ap_potency=5.1, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, sp_potency=1.6, ap_potency=1.0, mechanic=15, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=3000),
    ],
    spell_icon_id=494,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff1 to sp_potency=8.4/ap_potency=5.1 (13.5 total) and eff2 to sp_potency=1.6/ap_potency=1.0 (2.6 total, periodic), both split 0.625/0.375 to match the live 0.030/0.018 SP/AP coefficient ratio shared by both effects (potency-report base-implied defaults).',
    raw_overrides={'AttributesEx': 134218240, 'AttributesEx3': 8, 'AttributesEx4': 1048576, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Bleeding for {pot2} damage every $t2 seconds.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Rake the target for {pot1} bleed damage and an additional {pot2} damage every $t2 seconds.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'ImplicitTargetA_3': 6, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 750, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


freezing_arrow_60192 = spell(
    id=60192,
    name='Freezing Arrow',
    school=School.FROST,
    attributes=65536,
    category=411,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=30000,
    mana_cost=0,
    mana_cost_pct=3,
    range_yards=40.0,
    effects=[
        Effect(type=32, die_sides=0, implicit_target_a=87, trigger_spell=60202, radius_yards=2.0),
    ],
    spell_icon_id=189,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 131072, 'AttributesEx2': 134217728, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 46, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Fire a freezing arrow that places a Freezing Trap at the target location, freezing the first enemy that approaches, preventing all action for up to $14309d.  Any damage caused will break the ice.  Trap will exist for $60202d.  Only one trap can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'InterruptFlags': 1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'Speed': 45.0, 'SpellClassMask_1': 128, 'SpellClassSet': 9, 'SpellLevel': 46, 'SpellVisualID_1': 12409, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'Targets': 64},
)


spirit_strike_61193 = spell(
    id=61193,
    name='Spirit Strike',
    school=School.ARCANE,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=30.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, ap_potency=3.6, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=6000),
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=14.2, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=225,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P8 (hunter exotic-pet pass): converted eff1 (periodic, the delayed tick) to sp_potency=3.6 and eff2 (direct, the instant hit) to sp_potency=14.2 (both potency-report base-implied defaults; previously both effects shared identical BasePoints/RealPointsPerLevel so the stock tooltip reused one $s1 token for both - now disambiguated to {pot1} for the periodic tick and {pot2} for the direct hit since their potencies differ). H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': '{pot1} Arcane damage every $t1 seconds.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Burns the enemy for {pot2} Arcane damage and then an additional {pot1} after $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'InterruptFlags': 15, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 1263, 'StartRecoveryTime': 1500},
)


aspect_of_the_dragonhawk_61846 = spell(
    id=61846,
    name='Aspect of the Dragonhawk',
    school=School.NATURE,
    attributes=327680,
    category=47,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=1000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=-1, implicit_target_a=1, trigger_spell=0),
    ],
    spell_icon_id=2328,
    tooltip_vars=bm_dragonhawk_1155,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 74); RealPointsPerLevel from rank1->top-rank-fallback (anchor rank 2 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80',
    raw_overrides={'ActiveIconID': 122, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Ranged attacks may explode for Fire damage.', 'BaseLevel': 16, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'The hunter takes on the aspects of a dragonhawk. Your ranged attacks have a $h% chance to explode, dealing ' + pot_text(aspect_of_the_dragonhawk_explosion_201601, var='idh') + ' Fire damage to the target and all enemies within $201601a1 yards. This effect cannot occur more than once every 3 sec. Only one Aspect can be active at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_3': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 10, 'ProcTypeMask': 0x140, 'RangeIndex': 1, 'SpellClassMask_3': 4096, 'SpellClassSet': 9, 'SpellLevel': 16, 'SpellVisualID_1': 3161},
)


call_stabled_pet_62757 = spell(
    id=62757,
    name='Call Stabled Pet',
    school=School.NORMAL,
    attributes=268501008,
    cast_time_ms=0,
    cooldown_ms=300000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=120000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=292),
    ],
    spell_icon_id=1522,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 131072, 'AttributesEx4': 65536, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Choose one of your stabled pets to replace your current pet.', 'AuraInterruptFlags': 273158147, 'BaseLevel': 10, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Choose one of your stabled pets to replace your current pet.  The selected pet busts out of its stable to join you no matter where you are.  Cannot be used in combat.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'ExcludeCasterAuraSpell': 61431, 'InterruptFlags': 15, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_3': 1048576, 'SpellClassSet': 9, 'SpellLevel': 10, 'SpellPriority': 50, 'SpellVisualID_1': 3401, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


black_arrow_3674 = spell(
    id=3674,
    name='Black Arrow',
    school=School.SHADOW,
    dispel=DispelType.MAGIC,
    attributes=65538,
    category=1250,
    cooldown_ms=0,
    category_cooldown_ms=30000,
    mana_cost=0,
    mana_cost_pct=6,
    range_yards=35.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, ap_potency=37.206, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=3000),
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=6, apply_aura=271),
    ],
    spell_icon_id=1939,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 50); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P7 (hunter pass): converted to ap_potency=54.0 (potency-report default, base/coef already agreed). hunter-rework S3a A15 (SURVIVAL 0.17): retired carrier, nothing teaches it after talent 1322 became Tar Bomb; SpellClassMask_1 0x80 (d0 b7) and _2 0x8000000 (d1 b27, now Burning Tar 202050) zeroed, and the eff1 aura 271 reader masks (EffectSpellClassMaskB_1 0x37801, B_2 0x80800100, B_3 0x20000381) deleted (stale readers of SV bits, brief resolution 13).'
    ' Effect 1 ap_potency 54.0 -> 37.206 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: SV x0.689).',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx4': 2048, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'All damage taken increased by $s2%, and {pot1} Shadow damage every $t1 seconds.', 'BaseLevel': 50, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Fires a Black Arrow at the target, increasing all damage done by you to the target by $s2% and dealing {pot1.total} Shadow damage over $d. Black Arrow shares a cooldown with Trap spells.', 'EffectBasePoints_3': -1, 'EffectBonusMultiplier_2': 0.10000000149011612, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_3': 1, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassSet': 9, 'SpellLevel': 50, 'SpellVisualID_1': 3222, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


counterattack_19306 = spell(
    id=19306,
    name='Counterattack',
    school=School.NORMAL,
    attributes=2424848,
    category=1135,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=5000,
    mana_cost=0,
    mana_cost_pct=3,
    range_yards=5.0,
    duration_ms=5000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=57.669, potency_kind='direct', implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, mechanic=Mechanic.ROOT, implicit_target_a=6, apply_aura=AuraType.MOD_ROOT),
    ],
    spell_icon_id=278,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 30); RealPointsPerLevel from rank1->covers-60-overridden(undershoot-vs-top-rank) (anchor rank 6 @ level 80); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. Potency system P7 (hunter pass): converted to ap_potency=83.7 (potency-report default, base/coef already agreed). hunter-rework S3a A15 (SURVIVAL 0.17): retired carrier, nothing teaches it after talent 1312 became Mantis Strike; SpellClassMask_2 0x80000 (d1 b19, now Mantis Strike 202040) zeroed.'
    ' Effect 1 ap_potency 83.7 -> 57.669 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: SV x0.689).',
    raw_overrides={'AttributesEx': 512, 'AttributesEx4': 512, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Immobile.', 'BaseLevel': 30, 'CasterAuraState': 7, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "A strike that becomes active after parrying an opponent's attack.  This attack deals {pot1} damage and immobilizes the target for $d.  Counterattack cannot be blocked, dodged, or parried.", 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassSet': 9, 'SpellLevel': 30, 'SpellVisualID_1': 5287, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


wyvern_sting_19386 = spell(
    id=19386,
    name='Wyvern Sting',
    school=School.NATURE,
    dispel=DispelType.POISON,
    attributes=1114114,
    category=1111,
    cooldown_ms=0,
    category_cooldown_ms=60000,
    mana_cost=0,
    mana_cost_pct=8,
    range_yards=35.0,
    duration_ms=2000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-31, implicit_target_a=6, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, misc_value=127),
    ],
    spell_icon_id=1721,
    notes='pulled from existing data; single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 40); RealPointsPerLevel from rank1->covers-60 (anchor rank 3 @ level 60); coefficient/cast_time_ms/mana_cost_pct from max rank; MaxLevel set to 80. hunter-rework S3b A3 (B7, SURVIVAL 5.12): eff0 MOD_STUN/SLEEP -> MOD_DAMAGE_PERCENT_DONE misc 127 bp -31 (live -30%, static live-1), mechanic 0, 2 s, AuraInterruptFlags 0 and ProcTypeMask 0 (the stock 0x100000 and the damage-break are gone); spell_hun_wyvern_sting_rework casts the 30 s sleep 202059 on expiry. Kept: category 60 s, 8% mana, 35 yd, Poison, SpellClassMask_2 0x1000 (d1 b12 Wyvern DR key), CastingTimeIndex 18, EquippedItemClass 2 (player-cast ranged shot, N5).',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx4': 8388608, 'AttributesEx5': 32, 'AttributesEx6': 8388608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Damage dealt reduced.', 'BaseLevel': 40, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "A stinging shot that reduces the target's damage done by $s1% for $d, then puts it to sleep for $202059d. Any damage other than Serpent Sting wakes the target.", 'EffectBasePoints_2': -1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 100, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_2': 4096, 'SpellClassSet': 9, 'SpellLevel': 40, 'SpellVisualID_1': 7205, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


aimed_shot_19434 = spell(
    id=19434,
    name='Aimed Shot',
    school=School.NORMAL,
    attributes=0x410012,   # S2-FIX F-1: + TRACK_TARGET_IN_CAST_PLAYER_ONLY (0x400000), like Steady Shot 56641
    category=1301,   # S2a (MM 5.1, Q17): split from Multi-Shot's 85; spell_category(1301) is in hunter_mm_spells.py
    # Stale line 1 / M2: SpellInfo::CalcCastTime adds 500 ms to every ranged-slot shot, so 1500 ms (CastingTimeIndex 16)
    # is a 2.0 s live cast. The typed value and the raw twin move together. The tooltip shows "1.5 sec cast".
    cast_time_ms=1500,
    cooldown_ms=0,
    category_cooldown_ms=10000,   # the only cooldown (SHARED B14)
    mana_cost=0,
    mana_cost_pct=8,   # placeholder, M
    range_yards=35.0,
    effects=[
        # Q11: no flat part. The damage is pure weapon_potency, which takes no time basis (M3).
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, base_points=-1, implicit_target_a=6),
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=150, implicit_target_a=6),   # placeholder, M; 2026-11-01 pass 1031: 594 -> 416
    ],
    spell_icon_id=1629,
    notes='pulled from existing data. S2a (MARKSMANSHIP 5.1): 2.0 s live cast, category 1301 / 10 s, 220 weapon potency; the stock flat bp 4 + 6.72/level and the -50% healing debuff are dropped (Q11, MM 0.5). S2-FIX F-1: Attributes 0x410012 (+TRACK_TARGET_IN_CAST_PLAYER_ONLY) and AttributesEx4 0x18000000 (+FORCE_DISPLAY_CASTBAR 0x08000000: the client hides a ranged-slot shot\'s cast bar without it), like Steady Shot 56641. Effect 2 weapon_potency 594 -> 416 (2026-11-01, DPS balance pass 1031, user ruling: Aimed Shot -30%; 594 x 0.7 = 415.8, weapon_potency must be whole).'
    ' Effect 2 weapon_potency 416 -> 276 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: MM x0.664).'
    ' Effect 2 weapon_potency 276 -> 224 (276 x 0.81 = 223.56, weapon_potency must be whole, so x0.8116; the ricochet / bounce 201934 / 201935 follow at 50%: 138 -> 112) (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: MM-only x0.81).'
    ' Effect 2 weapon_potency 224 -> 190 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Marksmanship x0.85 on its MM-only abilities, MM 1,682 -> ~1,520).'
    ' Effect 2 weapon_potency 190 -> 180 (x0.947, multiple of 5; the ricochet / bounce 201934 / 201935 follow at 50%: 95 -> 90) (2026-11-28, gear-scaling GS5 M3, user ruling: Marksmanship -2% DPS-neutral trim). Effect 2 weapon_potency 180 -> 150 (x0.833, multiple of 10 so the ricochet / bounce 201934 / 201935 follow at 50%: 90 -> 75) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Marksmanship x0.82 on its MM-only potencies with the weapon percents to multiples of 5 (x0.895 uniform; the shared shots, Bite and pet white take x0.936)).',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx4': 0x18000000, 'AuraDescription_Lang_Mask': 16712190, 'CastingTimeIndex': 16, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "An aimed shot that deals $s2% weapon damage and consumes your marks on the target, triggering each mark's effect.", 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'InterruptFlags': 15, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_1': 131072, 'SpellClassSet': 9, 'SpellLevel': 20, 'SpellVisualID_1': 7955, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


explosive_shot_53301 = spell(
    id=53301,
    name='Explosive Shot',
    school=School.FIRE,
    attributes=67586,   # 0x10802: USES_RANGED_SLOT (0x2) + 0x800 + 0x10000, stock
    category=1173,
    cooldown_ms=0,
    category_cooldown_ms=6000,
    mana_cost=0,
    mana_cost_pct=7,
    range_yards=35.0,
    duration_ms=2000,
    effects=[
        # The hit (SURVIVAL 5.5, V2): the only 53301 potency.
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=17.8899, potency_kind='direct', implicit_target_a=6),   # 2026-11-01 pass 1031: 76.5 -> 53.55; 2026-11-16 ST1000: 53.55 -> 64.3
        # A bare 1 s timer (live 0, no potency, no potency_excluded): its d1 b31 hardcode (cast 53352 with BP0 =
        # m_amount, SpellAuraEffects.cpp) is prevented by spell_hun_explosive_shot_rework, which casts 53352 with no bp.
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=6, apply_aura=AuraType.PERIODIC_DUMMY,
               amplitude=1000),
    ],
    spell_icon_id=3407,
    tooltip_vars=sv_explosive_1180,
    notes='pulled from existing data. hunter-rework S3a A5 (SURVIVAL 5.5, S3a brief resolution 7): eff0 the hit '
          '(SCHOOL_DAMAGE ap_potency 150, direct), eff1 a bare PERIODIC_DUMMY 1000 ms (base_points -1, live 0); the '
          'blast potency lives on 53352 alone (ap_potency 50). AttributesEx5 0x200 (extra initial tick) cleared, so 2 '
          'blasts at +1 s / +2 s. SpellLevel 60 -> 30 (talent row (4,1), learn 30); raw BaseLevel 60 and MaxLevel 80 '
          'deleted. Kept: Attributes 0x10802, CastingTimeIndex 18 (instant ranged-slot shot, N1), EquippedItemClass 2 / '
          '262156 (a player-cast ranged shot, N5), Speed 40, category 1173 / 6 s, 7% mana, d1 b31. '
          'Tooltip SURVIVAL 5.5 with tooltip_vars 1180 (T.N.T. x Demolitions). '
          'User 2026-10-17: no minimum range, RangeIndex 114 (Hunter Range, ranged flag = melee-range minimum) -> 35 '
          '(Medium-Long Range, 0-35 yd, no flag). '
          'Effect 1 ap_potency 76.5 -> 53.55 (2026-11-01, DPS balance pass 1031, user ruling: Explosive Shot -30%). Effect 1 ap_potency 53.55 -> 64.3 (64.26 kept to one decimal, so +20.1%) (2026-11-16, single-target pass to 1,000 on the Normal-tier kits, user ruling: Explosive Shot +20%).'
          ' Effect 1 ap_potency 64.3 -> 44.303 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: SV x0.689).'
          ' Effect 1 ap_potency 44.303 -> 39.8727 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: SV x0.90).'
    ' Effect 1 ap_potency 39.8727 -> 41.4676 (2026-11-26, raid-buff-sets retune R1, user ruling: Survival x1.04).'
    ' Effect 1 ap_potency 41.4676 -> 35.2475 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Survival x0.85 on its Survival-only abilities, SV 1,708 -> ~1,520).'
    ' Effect 1 ap_potency 35.2475 -> 28.903 (x0.82) (2026-11-29, gear-scaling GS5 P2, user ruling: Survival Proc Chance levers (Shrapnel 25/50%, Lock and Load 5/10/15%), DPS-neutral trim x0.82 on Explosive Shot, Wildfire Bomb, Cluster Bombs and Explosive Trap).'
    ' Effect 1 ap_potency 28.903 -> 25.1456 (x0.87) (2026-11-29, gear-scaling GS5 C1, user ruling: Survival Cooldown Haste levers: Cluster Bombs x1.5 (+48 DPS at 120 s, gs5p3b 202052 76.9 + 202051 19.6) paid for by Explosive Shot x0.87 (53301 215.2 + 53352 144.1 = 359.3 x 0.13 = -47)).'
    ' Effect 1 ap_potency 25.1456 -> 19.2364 (x0.765) (2026-11-29, gear-scaling GS5 C3b, user ruling: Survival A, Cluster Bombs x1.5 again (2.25x pre-C1), paid for by Explosive Shot x0.765; C2 120 s: Cluster (202051 26.3 + 202052 117.6) x 0.5 = +72 against Explosive Shot (53301 186.4 + 53352 120.9 = 307.3) x 0.235 = -72). Effect 1 ap_potency 19.2364 -> 17.8899 (x0.93) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Survival x0.93 on its Survival-only abilities (x0.936 uniform, landed for the untouched Auto Shot and snakes)).',
    raw_overrides={'AttributesEx2': 131072, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Taking Fire damage every second.', 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'You fire an explosive charge into the enemy target, dealing {pot1*tntdemo} Fire damage. The charge blasts the target every second for an additional $d, dealing ' + pot_text(explosive_shot_53352, var='tntdemo') + ' Fire damage each time. Nearby enemies take $202054s2% of the damage.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 35, 'Speed': 40.0, 'SpellClassMask_2': 2147483648, 'SpellClassSet': 9, 'SpellLevel': 30, 'SpellVisualID_1': 11828, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


scatter_shot_19503 = spell(
    id=19503,
    name='Scatter Shot',
    school=School.NORMAL,
    attributes=1114114,
    cooldown_ms=30000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=8,
    range_yards=15.0,
    duration_ms=4000,
    effects=[
        Effect(type=31, base_points=49, implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, mechanic=Mechanic.DISORIENTED, implicit_target_a=6, apply_aura=AuraType.MOD_CONFUSE),
        Effect(type=EffectType.TRIGGER_SPELL, die_sides=0, implicit_target_a=6, trigger_spell=37506),
    ],
    spell_icon_id=132,
    notes='pulled from existing data. hunter-rework S3a A15 (SURVIVAL 5.12): text only, the user\'s SV WP7a wording (Serpent Sting does not break it, Q23).',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx4': 8388608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Disoriented.', 'AuraInterruptFlags': 4718594, 'BaseLevel': 15, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'A short-range shot that deals $s1% weapon damage and disorients the target for $d. Any damage other than Serpent Sting removes the effect.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'Speed': 60.0, 'SpellClassMask_1': 262144, 'SpellClassMask_3': 32768, 'SpellClassSet': 9, 'SpellLevel': 15, 'SpellVisualID_1': 8346, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


bestial_wrath_19574 = spell(
    id=19574,
    name='Bestial Wrath',
    school=School.NORMAL,
    attributes=536936448,
    cast_time_ms=0,
    cooldown_ms=120000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=10,
    range_yards=100.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=49, implicit_target_a=5, apply_aura=61),
        Effect(type=EffectType.APPLY_AURA, base_points=39, implicit_target_a=5, apply_aura=79, misc_value=127),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=5, apply_aura=AuraType.MECHANIC_IMMUNITY, misc_value=12),
    ],
    spell_icon_id=1680,
    notes='pulled from existing data; S1a A6 (BEAST-MASTERY 4.12): duration 10 s -> 15 s, eff1 (aura 79) bp 49 -> 39 (+40%).',
    raw_overrides={'AttributesEx': 33792, 'AttributesEx5': 393224, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Enraged.', 'BaseLevel': 40, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Send your pet into a rage, causing $s2% additional damage for $d. While enraged, the beast does not feel pity or remorse or fear and it cannot be stopped unless killed. Each Kill Command you cast reduces the remaining cooldown of Bestial Wrath by ' + str(int(KILL_COMMAND_BW_REDUCTION_MS['value']) // 1000) + ' sec.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'SpellClassMask_2': 33554432, 'SpellClassSet': 9, 'SpellLevel': 40, 'SpellVisualID_1': 7278, 'TargetCreatureType': 1},
)


intimidation_19577 = spell(
    id=19577,
    name='Intimidation',
    school=School.NATURE,
    attributes=329744,
    category=1132,
    cast_time_ms=0,
    cooldown_ms=60000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=8,
    range_yards=100.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=5, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=24394),
        Effect(type=77, die_sides=0, implicit_target_a=5),
    ],
    spell_icon_id=166,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 4, 'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Stuns the target for $24394d.', 'BaseLevel': 30, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Command your pet to intimidate the target, causing a high amount of threat and stunning the target for $24394d. Lasts $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 100, 'ProcCharges': 1, 'ProcTypeMask': 20, 'SpellClassMask_3': 8, 'SpellClassSet': 9, 'SpellLevel': 30, 'SpellVisualID_1': 9178, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'TargetCreatureType': 1},
)


dive_23145 = spell(
    id=23145,
    name='Dive',
    school=School.NORMAL,
    cast_time_ms=0,
    cooldown_ms=32000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=30,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=16000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=79, implicit_target_a=1, apply_aura=AuraType.MOD_INCREASE_SPEED),
    ],
    spell_icon_id=208,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Increases movement speed by $s1%.', 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Increases your pet's movement speed by $s1% for $d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 805306368, 'SpellClassSet': 9, 'SpellVisualID_1': 2276},
)


readiness_23989 = spell(
    id=23989,
    name='Readiness',
    school=School.NORMAL,
    attributes=262160,
    cast_time_ms=0,
    cooldown_ms=180000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.DUMMY, die_sides=0, implicit_target_a=1),
    ],
    spell_icon_id=2238,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 32, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When activated, this ability immediately finishes the cooldown on your other Hunter abilities except Bestial Wrath.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 9, 'SpellVisualID_1': 8345, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1000},
)


silencing_shot_34490 = spell(
    id=34490,
    name='Silencing Shot',
    school=School.NORMAL,
    dispel=DispelType.MAGIC,
    attributes=65538,
    cooldown_ms=20000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=6,
    range_yards=35.0,
    duration_ms=2000,
    effects=[
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=50, implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, mechanic=Mechanic.SILENCE, implicit_target_a=6, apply_aura=AuraType.MOD_SILENCE),
    ],
    spell_icon_id=127,
    notes='pulled from existing data'
    ' Effect 1 weapon_potency 75 -> 50 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: MM x0.664).',
    raw_overrides={'AttributesEx2': 131072, 'AttributesEx3': 0x10000, 'AttributesEx7': 2048, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Silenced.', 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'A shot that deals $s1% weapon damage and silences the target for $d. Non-player victim spellcasting is also interrupted for $32747d.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMechanic_3': 26, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 60.0, 'SpellClassMask_1': 262144, 'SpellClassSet': 9, 'SpellLevel': 14, 'SpellVisualID_1': 8344},
)


swoop_52825 = spell(
    id=52825,
    name='Swoop',
    school=School.NORMAL,
    attributes=537198608,
    cast_time_ms=0,
    cooldown_ms=25000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=35,
    mana_cost_pct=0,
    range_yards=25.0,
    duration_ms=4000,
    effects=[
        Effect(type=96, die_sides=0, implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=166),
        Effect(type=EffectType.TRIGGER_SPELL, die_sides=0, implicit_target_a=1, trigger_spell=53148),
    ],
    spell_icon_id=2328,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 1024, 'AttributesEx7': 262144, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Your pet swoops at an enemy, immobilizing the target for $53148d, and adds $52825s2% melee attack power to the pet's next attack.", 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'ExcludeTargetAuraSpell': 65219, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'ProcCharges': 1, 'ProcTypeMask': 20, 'RangeIndex': 95, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellVisualID_1': 1104, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


chimera_shot_53209 = spell(
    id=53209,
    name='Chimera Shot',
    school=School.NATURE,
    attributes=65538,
    cooldown_ms=10000,
    category_cooldown_ms=0,   # S2a (MM 5.6): the stock 6000 was inert (no category)
    mana_cost=0,
    mana_cost_pct=12,   # placeholder, M
    range_yards=35.0,
    effects=[
        Effect(type=77, die_sides=0, implicit_target_a=6),
        Effect(type=121, base_points=-1, implicit_target_a=6),
        Effect(type=31, weapon_potency=65, implicit_target_a=6),   # R2-15 (user 2026-10-13); placeholder, M; 2026-11-01 pass 1031: 135 -> 122; 2026-11-15: 122 -> 159; 2026-11-16 ST1000: 159 -> 183
    ],
    spell_icon_id=3412,
    notes='pulled from existing data. Effect 3 weapon_potency 135 -> 122 (2026-11-01, DPS balance pass 1031, user ruling: Chimera Shot -10%; 135 x 0.9 = 121.5, weapon_potency must be whole, rounded up). Effect 3 weapon_potency 122 -> 159 (2026-11-15, balance on the Normal-tier kits, user ruling: Chimera Shot +30%; 122 x 1.3 = 158.6, weapon_potency must be whole, rounded up). Effect 3 weapon_potency 159 -> 183 (2026-11-16, single-target pass to 1,000 on the Normal-tier kits, user ruling: Chimera Shot +15%; 159 x 1.15 = 182.85, weapon_potency must be whole, rounded up, so +15.1%).'
    ' Effect 3 weapon_potency 183 -> 122 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: MM x0.664).'
    ' Effect 3 weapon_potency 122 -> 99 (122 x 0.81 = 98.82, weapon_potency must be whole, so x0.8115; Chimera Shot - Serpent 53353 is 40% of the Serpent Sting total, so it follows Serpent Sting at x0.90) (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: MM-only x0.81).'
    ' Effect 3 weapon_potency 99 -> 85 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Marksmanship x0.85 on its MM-only abilities, MM 1,682 -> ~1,520).'
    ' Effect 3 weapon_potency 85 -> 80 (x0.941, multiple of 5) (2026-11-29, gear-scaling GS5 P2, user ruling: Marksmanship Proc Chance lever (Wild Quiver 15/30/45%), DPS-neutral trim on its MM-only abilities: x0.85 on Viper\'s Bite, Viper\'s Venom and Convergence; Chimera Shot, Sniper\'s Mark and Viper\'s Mark -5 / -10 weapon %). Effect 3 weapon_potency 80 -> 65 (x0.8125, multiple of 5) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Marksmanship x0.82 on its MM-only potencies with the weapon percents to multiples of 5 (x0.895 uniform; the shared shots, Bite and pet white take x0.936)).',
    raw_overrides={'AttributesEx2': 131072, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 18, 'DefenseType': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "You deal $s3% weapon damage, refreshing your Serpent Sting on the target and instantly dealing " + _c(CHIMERA_SERPENT_BURST_PCT) + "% of its total damage. Each of your marks on the target also triggers, without being consumed: Sniper's Mark makes this a critical strike with " + _c(CHIMERA_SNIPER_CRIT_DAMAGE) + "% more critical strike damage; Viper's Mark adds a stack and applies Viper's Venom; Falcon's Mark increases your attack power by $201947s1% for $201947d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'FacingCasterFlags': 1, 'ModalNextSpell': 75, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'RangeIndex': 114, 'Speed': 40.0, 'SpellClassMask_3': 1, 'SpellClassSet': 9, 'SpellLevel': 60, 'SpellVisualID_1': 11725, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


rabid_53401 = spell(
    id=53401,
    name='Rabid',
    school=School.NORMAL,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=45000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=20000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=53403),
    ],
    spell_icon_id=2852,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': "Hits can increase the pet's attack power.", 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet goes into a killing frenzy.  Successful attacks have a chance to increase attack power by $53403s1%.  This effect will stack up to $53403u times.  Lasts $53401d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'ImplicitTargetA_2': 1, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'ProcChance': 50, 'ProcTypeMask': 4, 'RangeIndex': 1, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellVisualID_1': 8338},
)


lick_your_wounds_53426 = spell(
    id=53426,
    name='Lick Your Wounds',
    school=School.NATURE,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=180000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=5000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=20, amplitude=1000),
    ],
    spell_icon_id=267,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 64, 'AttributesEx5': 8192, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Gain $s1% of total health every $t1 sec.', 'CastingTimeIndex': 1, 'ChannelInterruptFlags': 31756, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet heals itself for $o1% of its total health over $d while channeling.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 1, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellPriority': 50, 'SpellVisualID_1': 12983},
)


call_of_the_wild_53434 = spell(
    id=53434,
    name='Call of the Wild',
    school=School.NORMAL,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=300000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=20000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=20, apply_aura=166, radius_yards=100.0),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=20, apply_aura=167, radius_yards=100.0),
    ],
    spell_icon_id=2850,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 4, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Increases your melee and ranged attack power by $s1%.', 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Your pet roars, increasing your pet's and your melee and ranged attack power by $s1%.  Lasts $d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellPriority': 50, 'SpellVisualID_1': 246},
)


intervene_53476 = spell(
    id=53476,
    name='Intervene',
    school=School.NORMAL,
    attributes=536870928,
    cast_time_ms=0,
    cooldown_ms=30000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=25.0,
    duration_ms=10000,
    effects=[
        Effect(type=96, base_points=-1, implicit_target_a=57),
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=57, apply_aura=111, radius_yards=10.0),
    ],
    spell_icon_id=1588,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx5': 2048, 'AttributesEx7': 262144, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'The next melee or ranged attack made against you will be made against the intervening pet instead.', 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet runs at high speed towards a group member, intercepting the next melee or ranged attack made against them.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'ExcludeTargetAuraSpell': 65219, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 100, 'ProcCharges': 1, 'ProcTypeMask': 680, 'RangeIndex': 95, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellVisualID_1': 9107},
)


taunt_53477 = spell(
    id=53477,
    name='Taunt',
    school=School.NORMAL,
    mechanic=16,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=180000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=3000,
    effects=[
        Effect(type=114, die_sides=0, implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=6, apply_aura=AuraType.MOD_TAUNT),
    ],
    spell_icon_id=24,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 67108864, 'AttributesEx4': 2048, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Taunted.', 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet taunts the target to attack it for $d.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellVisualID_1': 34},
)


last_stand_53478 = spell(
    id=53478,
    name='Last Stand',
    school=School.NORMAL,
    attributes=262160,
    cast_time_ms=0,
    cooldown_ms=360000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.DUMMY, die_sides=0, implicit_target_a=1),
    ],
    spell_icon_id=2024,
    notes='pulled from existing data. H0-P1 (PET.md 4.4): SpellLevel 0 -> 1 (SpellMgr.cpp:2666: level-up spells need SpellLevel >= 1)',
    raw_overrides={'SpellLevel': 1, 'AttributesEx': 131072, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet temporarily gains 30% of its maximum health for $53479d.  After the effect expires, the health is lost.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellPriority': 50},
)


roar_of_sacrifice_53480 = spell(
    id=53480,
    name='Roar of Sacrifice',
    school=School.NATURE,
    attributes=16,
    cast_time_ms=0,
    cooldown_ms=60000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=40.0,
    duration_ms=12000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-10001, implicit_target_a=21, apply_aura=197, misc_value=127),
    ],
    spell_icon_id=960,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 524288, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': "Immune to critical strikes, but damage transferred to the hunter's pet.", 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Protects a friendly target from critical strikes, making attacks against that target unable to be critical strikes, but $s2% of all damage taken by that target is also taken by the pet.  Lasts $d.', 'EffectBasePoints_2': 19, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectMultipleValue_1': 1.0, 'EquippedItemClass': -1, 'ImplicitTargetA_2': 20, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 100, 'ProcTypeMask': 664232, 'SpellClassMask_1': 65536, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellPriority': 50, 'SpellVisualID_1': 246},
)


bullheaded_53490 = spell(
    id=53490,
    name='Bullheaded',
    school=School.NORMAL,
    cast_time_ms=0,
    cooldown_ms=180000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=100,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.MECHANIC_IMMUNITY, misc_value=1),
        Effect(type=EffectType.TRIGGER_SPELL, base_points=-1, trigger_spell=63896),
    ],
    spell_icon_id=2769,
    notes='pulled from existing data. H0-P1 (PET.md 4.4): SpellLevel 0 -> 1 (SpellMgr.cpp:2666: level-up spells need SpellLevel >= 1)',
    raw_overrides={'SpellLevel': 1, 'AttributesEx': 32768, 'AttributesEx5': 393224, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Removes all movement impairing effects and all effects which cause loss of control of your pet, and reduces damage done to your pet by $63896s1% for $63896d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellVisualID_1': 86, 'StartRecoveryTime': 1500},
)


wolverine_bite_53508 = spell(
    id=53508,
    # LS5b ruling 4 (level60-stat-curve, 2026-11-20): base_potency 78.546 -> ap_potency 78.546: the pet's own attack
    # power (owner RAP + SP shares, spell_hunter_pet.cpp) scales it; the tooltip reads those owner shares.
    pet_owner_scaling=(PET_AP_FROM_RAP_PCT["value"], PET_AP_FROM_SP_PCT["value"]),
    name='Wolverine Bite',
    school=School.NORMAL,
    attributes=2097168,
    category=65,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=5000,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=78.546, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=2246,
    notes='pulled from existing data. Potency system P8 (hunter exotic-pet pass): converted to base_potency=114.0 (potency-report base-implied default; this effect carried no live SP/AP coefficient, so base_potency keeps it scaling with neither stat rather than introducing new gear scaling); had no SpellLevel declared at all (unlike every sibling spell), so added SpellLevel=1 (BaseLevel/MaxLevel are then generated to match) - the generator requires an explicit SpellLevel on any potency effect.'
    ' Effect 1 base_potency 114.0 -> 78.546 (2026-11-17, weapon scaling WSH2 Normal trim, user ruling: SV x0.689).',
    raw_overrides={'AttributesEx': 135266816, 'AttributesEx4': 512, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'DefenseType': 2, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'A fierce attack causing {pot1} damage, modified by pet level, that your pet can use after it makes a critical attack.  Cannot be dodged, blocked or parried.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'FacingCasterFlags': 1, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 39, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


roar_of_recovery_53517 = spell(
    id=53517,
    name='Roar of Recovery',
    school=School.NATURE,
    dispel=DispelType.MAGIC,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=180000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=40.0,
    duration_ms=9000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=27, apply_aura=21, amplitude=3000),
    ],
    spell_icon_id=2851,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 524288, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Gain $s1% of total mana every $t1 sec.', 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Your pet's inspiring roar restores $o1% of your total mana over $d.", 'EffectBasePoints_2': -1, 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EquippedItemClass': -1, 'ImplicitTargetA_2': 27, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_2': 268439552, 'SpellClassSet': 9, 'SpellVisualID_1': 246},
)


carrion_feeder_54044 = spell(
    id=54044,
    name='Carrion Feeder',
    school=School.NORMAL,
    attributes=16,
    cast_time_ms=0,
    cooldown_ms=30000,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.DUMMY, die_sides=0, radius_yards=5.0),
    ],
    spell_icon_id=146,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 131072, 'AttributesEx2': 1, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your pet can generate health and happiness by eating a corpse.  Will not work on the remains of elemental or mechanical creatures.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'TargetCreatureType': 119},
)


heart_of_the_phoenix_55709 = spell(
    id=55709,
    name='Heart of the Phoenix',
    school=School.NATURE,
    attributes=8388608,
    category=1156,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=480000,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=77, die_sides=0, implicit_target_a=1),
    ],
    spell_icon_id=2787,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 131072, 'AttributesEx2': 1, 'AttributesEx3': 1048576, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When your pet dies, it will miraculously return to life with full health.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 9, 'StartRecoveryCategory': 1156},
)


dash_61684 = spell(
    id=61684,
    name='Dash',
    school=School.NORMAL,
    cast_time_ms=0,
    cooldown_ms=32000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=16000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=79, implicit_target_a=1, apply_aura=AuraType.MOD_INCREASE_SPEED),
    ],
    spell_icon_id=959,
    notes='pulled from existing data. H0-P1 (PET.md 4.4): 0 Focus; SpellLevel 0 -> 1 (SpellMgr.cpp:2666: level-up spells need SpellLevel >= 1)'
          ' hunter-pet-families F3: retired from every pet by dropping SLA 30560 (no stock source teaches it);'
          ' SpellClassMask_2 0x30000000 -> 0x10000000, d1 b29 (the pet utility bit Mobility reads) is now carried'
          ' by the kit utilities only.',
    raw_overrides={'SpellLevel': 1, 'AttributesEx': 32, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Increases movement speed by $s1%.', 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Increases your pet's movement speed by $s1% for $d.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellVisualID_1': 2276},
)


charge_61685 = spell(
    id=61685,
    name='Charge',
    school=School.NORMAL,
    attributes=537198608,
    cast_time_ms=0,
    cooldown_ms=25000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=35,
    mana_cost_pct=0,
    range_yards=25.0,
    duration_ms=4000,
    effects=[
        Effect(type=96, die_sides=0, implicit_target_a=6),
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=166),
        Effect(type=EffectType.TRIGGER_SPELL, die_sides=0, implicit_target_a=6, trigger_spell=53148),
    ],
    spell_icon_id=1559,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 1024, 'AttributesEx7': 262144, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Attack power increased by $61685s2%.', 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Your pet charges an enemy, immobilizing the target for $53148d, and increasing the pet's melee attack power by $61685s2% for its next attack.", 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712172, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'ProcChance': 101, 'ProcCharges': 1, 'ProcTypeMask': 20, 'RangeIndex': 95, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellVisualID_1': 519, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


thunderstomp_63900 = spell(
    id=63900,
    name='Thunderstomp',
    school=School.NATURE,
    attributes=327696,
    cast_time_ms=0,
    cooldown_ms=10000,
    category_cooldown_ms=0,
    power_type=PowerType.FOCUS,
    mana_cost=20,
    mana_cost_pct=0,
    range_yards=5.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=45.6, potency_kind='direct', implicit_target_a=53, implicit_target_b=16, radius_yards=8.0),
    ],
    spell_icon_id=148,
    notes='pulled from existing data. Potency system P8 (hunter exotic-pet pass): converted to sp_potency=28.8/ap_potency=16.8 (45.6 total, potency-report base-implied default), split 0.6316/0.3684 to match the live SP/AP coefficient ratio (0.120/0.070), same family-sibling treatment P7 used for Claw/Smack. H0-P1 (PET.md 4.8): sp_potency folded into ap_potency (sum-preserving; pet SP is 0).',
    raw_overrides={'AttributesEx': 640, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Shakes the ground with thundering force, doing {pot1} Nature damage to all enemies within $a1 yards.  This ability causes a moderate amount of additional threat.', 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'Name_Lang_Mask': 16712190, 'PreventionType': 2, 'RangeIndex': 2, 'SpellClassMask_2': 268435456, 'SpellClassSet': 9, 'SpellLevel': 1, 'SpellVisualID_1': 7429, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


auto_shot_75 = spell(
    id=75,
    name='Auto Shot',
    school=School.NORMAL,
    attributes=327698,
    cast_time_ms=-1000000,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=35.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.WEAPON_DAMAGE, base_points=-1, implicit_target_a=6),
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=33, implicit_target_a=6),
    ],
    spell_icon_id=83,
    notes='pulled for H0 (hunter rework WP-0)',
    raw_overrides={'AttributesEx2': 32, 'AttributesEx3': 32768, 'AttributesEx4': 16777217, 'FacingCasterFlags': 1, 'CastingTimeIndex': 18, 'InterruptFlags': 33, 'ProcChance': 101, 'SpellLevel': 1, 'RangeIndex': 114, 'Speed': 40.0, 'EquippedItemClass': 2, 'EquippedItemSubclass': 262156, 'ActiveIconID': 122, 'SpellPriority': 50, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_enUS': 'Automatically shoots the target for $s2% weapon damage until cancelled.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Firing at the target.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 9, 'SpellClassMask_1': 1, 'DefenseType': 3, 'PreventionType': 2, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0},
)
