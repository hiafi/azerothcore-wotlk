"""
Priest - spells that are never directly cast - proc/periodic-tick effects, trigger_spell targets, hidden talent-rank buffs, etc..

Split from a single source/classes/priest.py via split_class_file.py (.agents/plans/spell-source-dsl/spell-source-dsl.PLAN.md) - see source/classes/README.md for the multi-file layout and lib/dsl/registry.py's load_class_package for how cross-file references (`from .priest_...` below) resolve.
"""

from lib.dsl import RANGE_SELF, ApplyAura, AuraType, DispelType, Effect, EffectType, Mechanic, School, SpellModOp
from lib.dsl.registry import (
    bonus_coefficients, linked_spell, procs_on, remove_spell_proc, scripted_by, spell, unbind_bonus_coefficients,
    unbind_script,
)
from . import _masks

# Mind Flay's per-tick potency, ONE number for the whole spell (user ruling 2026-11-01: "make
# everything based on potency so we have no surprises later"). 15407's effect 3 (the
# PERIODIC_TRIGGER_SPELL_WITH_VALUE tick effect, priest_spells.py) reads it for the tick's base
# points, and mind_flay_58381 (the helper that effect fires each tick) reads it for the
# spell-power coefficient, so the two can never drift apart. 98.21 -> 88.39 is the 2026-11-01
# DPS balance pass 1031 Mind Flay -10%; 88.39 -> 83.97 is a further -5% once the whole spell ran
# on this potency (2026-11-01, DPS balance pass 1031, user ruling: Mind Flay -5% more).
# MIND_FLAY_TICK_POTENCY 83.97 -> 62.978 (2026-11-16, single-target pass to 1,000 on the Normal-tier kits,
# user ruling: Mind Flay -25%; real ratio 0.75002). 62.978 -> 75.573 (2026-11-16, single-target pass to 1,000
# follow-up, user ruling: soften the Mind Flay cut to -10% overall, 83.97 x 0.90; Shadow fell to 966 at -25%).
# MIND_FLAY_TICK_POTENCY 75.573 -> 56.906 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Shadow Priest x0.753).
# MIND_FLAY_TICK_POTENCY 56.906 -> 53.2091 (2026-11-26, raid-buff-sets retune R1, user ruling: Shadow Priest x0.935).
# MIND_FLAY_TICK_POTENCY 53.2091 -> 47.356 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Shadow-only spells x0.89).
# MIND_FLAY_TICK_POTENCY 47.356 -> 46.70995 (x0.986) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling:
# Shadow Priest x0.907 uniform; Shadowform 15% -> 5% carries x0.913, the Shadow-only spells take the rest).
MIND_FLAY_TICK_POTENCY = 46.70995

# Proc flags/phases used by the procs_on() calls below - src/server/game/Spells/SpellMgr.h's
# ProcFlags / ProcFlagsSpellPhase / ProcAttributes enums. Named here rather than as bare ints so a
# reader doesn't have to decode a hex literal to see what a talent procs off.
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
PROC_FLAG_TAKEN_DAMAGE = 0x00100000
PROC_SPELL_PHASE_CAST = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2
# Priest Holy rework (priest-rework.HOLY.md) additions - same source, SpellMgr.h.
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
PROC_FLAG_TAKEN_SPELL_MAGIC_DMG_CLASS_NEG = 0x00020000
PROC_FLAG_DONE_PERIODIC = 0x00040000
PROC_FLAG_TAKEN_PERIODIC = 0x00080000
PROC_SPELL_TYPE_DAMAGE = 0x0000001
PROC_SPELL_TYPE_HEAL = 0x0000002
PROC_HIT_CRITICAL = 0x0000002


lightwell_renew_7001 = spell(
    id=7001,
    name='Lightwell Renew',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=262144,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=5.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=266, points_per_level=13.3, implicit_target_a=21, apply_aura=AuraType.PERIODIC_HEAL, amplitude=2000),
    ],
    spell_icon_id=1878,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 40); RealPointsPerLevel from rank1→level-60 slope (anchor rank 27874, rank 3); coefficient/cast_time_ms/mana_cost_pct from max rank (48085, rank 6); MaxLevel set to 80',
    raw_overrides={'AttributesEx': 1024, 'AttributesEx3': 128, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Restore $s1 health every $t1 sec.', 'BaseLevel': 40, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Restore $s1 health every $t1 sec.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcCharges': 1, 'ProcTypeMask': 1188520, 'SpellClassMask_3': 16384, 'SpellClassSet': 6, 'SpellLevel': 40, 'SpellVisualID_1': 7551},
)


focused_casting_14743 = spell(
    id=14743,
    name='Focused Casting',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=108, misc_value=9),
        Effect(type=EffectType.APPLY_AURA, base_points=-11, points_per_level=-0.1667, implicit_target_a=1, apply_aura=232, misc_value=26),
    ],
    spell_icon_id=1499,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 0); RealPointsPerLevel from rank1→level-60 slope (anchor rank 27828, rank 2); coefficient/cast_time_ms/mana_cost_pct from max rank (27828, rank 2); MaxLevel set to 80',
    raw_overrides={'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Cannot lose casting time from taking damage while casting Priest spells and decreases the duration of Interrupt effects by $s2%.', 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When cast, you no longer lose casting time due to taking damage.  Lasts $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 1144405648, 'EffectSpellClassMaskA_2': 1156, 'EffectSpellClassMaskA_3': 64, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'SpellClassSet': 6, 'SpellVisualID_1': 7645},
)


inspiration_14893 = spell(
    id=14893,
    name='Inspiration',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=100.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-4, points_per_level=-0.1167, implicit_target_a=21, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=1),
    ],
    spell_icon_id=1463,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 0); RealPointsPerLevel from rank1→level-60 slope (anchor rank 15359, rank 3); coefficient/cast_time_ms/mana_cost_pct from max rank (15359, rank 3); MaxLevel set to 80',
    raw_overrides={'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Reduces physical damage taken by $s1%.', 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Reduces your target's physical damage taken by $s1% for $14893d after getting a critical effect from your Flash Heal, Heal, Greater Heal, Binding Heal, Penance, Prayer of Mending, Prayer of Healing, or Circle of Healing spell.", 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'SpellClassMask_2': 4096, 'SpellClassSet': 6},
)


holy_nova_23455 = spell(
    id=23455,
    name='Holy Nova',
    school=School.HOLY,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=25.143, potency_kind='heal', implicit_target_a=20, radius_yards=10.0),
    ],
    spell_icon_id=1874,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 20); RealPointsPerLevel from rank1→level-60 slope (anchor rank 27805, rank 6); coefficient/cast_time_ms/mana_cost_pct from max rank (48076, rank 9); MaxLevel set to 80. '
          "Potency system P5-Priest: converted to sp_potency=28.9 (user-reviewed, mismatched row). The damage half (15237, priest_spells.py) is a separate spell, converted independently - cross-spell tokens stay native, only each spell's own self-reference becomes {pot1}."
          ' sp_potency 28.9 -> 25.143 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Holy Nova heal x0.87 (Disc/Holy shared)).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 20, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Causes an explosion of holy light around the caster, causing $15237s1 Holy damage to all enemy targets within $15237a1 yards and healing all party members within $23455a1 yards for {pot1}.  These effects cause no threat.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassMask_1': 134217728, 'SpellClassSet': 6, 'SpellLevel': 20, 'SpellVisualID_1': 6882},
)


blessed_recovery_27813 = spell(
    id=27813,
    name='Blessed Recovery',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=16842752,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.PERIODIC_HEAL, amplitude=2000,
            potency_excluded="dead/unused: this spell's own notes say it's the old instant-heal-over-"
                              "time payout aura, superseded by 200177/200178 - no script casts it "
                              "anymore (HOLY.md 1,1) - P5-Priest."),
    ],
    spell_icon_id=1875,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 0); RealPointsPerLevel from rank1→level-60 slope (anchor rank 27818, rank 3); coefficient/cast_time_ms/mana_cost_pct from max rank (27818, rank 3); MaxLevel set to 80',
    raw_overrides={'AttributesEx4': 524416, 'AttributesEx5': 8, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Heals $27811s1% of damage from a recent crit over $d.', 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Heals the target over $d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 1073741824, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'SpellClassSet': 6, 'SpellVisualID_1': 7548, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


misery_33196 = spell(
    id=33196,
    name='Misery',
    school=School.SHADOW,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=100.0,
    duration_ms=24000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, points_per_level=0.0333, implicit_target_a=6, apply_aura=186, misc_value=127),
    ],
    spell_icon_id=2211,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 0); RealPointsPerLevel from rank1→level-60 slope (anchor rank 33198, rank 3); coefficient/cast_time_ms/mana_cost_pct from max rank (33198, rank 3); MaxLevel set to 80',
    raw_overrides={'AttributesEx2': 4, 'AttributesEx3': 196608, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Chance to hit with spells on the target increased by $s1%.', 'AuraInterruptFlags': 524288, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow Word: Pain, Mind Flay and Vampiric Touch spells also increase the chance for harmful spells to hit by $33196s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 32, 'EffectSpellClassMaskB_1': 32, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'SpellClassSet': 6},
)


prayer_of_mending_41635 = spell(
    id=41635,
    name='Prayer of Mending',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=30000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=57, apply_aura=225, radius_yards=20.0),
    ],
    spell_icon_id=2219,
    notes="single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 68); RealPointsPerLevel from rank1→top rank's own top level (83, chain has a gap at 60) slope (anchor rank 48111, rank 3); coefficient/cast_time_ms/mana_cost_pct from max rank (48111, rank 3); MaxLevel set to 80",
    raw_overrides={'AttributesEx': 1024, 'AttributesEx2': 524292, 'AttributesEx3': 1140850688, 'AttributesEx4': 524288, 'AttributesEx5': 32, 'AttributesEx6': 67108864, 'AttributesEx7': 1073741824, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Heals for $33076s1 the next time you take damage.', 'AuraInterruptFlags': 524288, 'BaseLevel': 68, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Places a spell on the target that heals them the next time they take damage.  When the heal occurs, Prayer of Mending jumps to a party or raid member within $a1 yards.  Jumps up to $n times and lasts $d after each jump.  This spell can only be placed on one target at a time.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 100, 'ProcCharges': 5, 'ProcTypeMask': 697000, 'ShapeshiftExclude': 134217728, 'ShapeshiftMask': 2147483648, 'SpellClassMask_2': 32, 'SpellClassMask_3': 1024, 'SpellClassSet': 6, 'SpellLevel': 68, 'SpellVisualID_1': 8070, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)


focused_will_45237 = spell(
    id=45237,
    name='Focused Will',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=16777216,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=8000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-3, points_per_level=-0.0333, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=127),
        Effect(type=EffectType.APPLY_AURA, base_points=2, points_per_level=0.0333, implicit_target_a=1, apply_aura=AuraType.MOD_HEALING_PCT, misc_value=127),
    ],
    spell_icon_id=2215,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 0); RealPointsPerLevel from rank1→level-60 slope (anchor rank 45242, rank 3); coefficient/cast_time_ms/mana_cost_pct from max rank (45242, rank 3); MaxLevel set to 80',
    raw_overrides={'AttributesEx4': 524416, 'AttributesEx5': 8, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'All damage reduced by $s1%.  Healing effects increased by $s2%.', 'CastingTimeIndex': 1, 'CumulativeAura': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'After taking a critical hit you gain the Focused Will effect, reducing all damage taken by $s1% and increasing healing effects on you by $s2%.  Stacks up to $u times.  Lasts $d.', 'EffectBasePoints_3': -1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_3': 1, 'EffectSpellClassMaskA_1': 1152794256, 'EffectSpellClassMaskA_2': 1156, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'SpellClassSet': 6, 'SpellVisualID_1': 7645},
)


penance_47666 = spell(
    id=47666,
    name='Penance',
    school=School.HOLY,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=30.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=159.2, potency_kind='direct', implicit_target_a=77),
    ],
    spell_icon_id=2818,
    notes="single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 60); RealPointsPerLevel from rank1→top rank's own top level (84, chain has a gap at 60) slope (anchor rank 53000, rank 4); coefficient/cast_time_ms/mana_cost_pct from max rank (53000, rank 4); MaxLevel set to 80. "
          "Potency system P5-Priest: converted to sp_potency=89.7 (user-reviewed, mismatched row)."
          ' sp_potency 89.7 -> 152.49 (2026-11-15, balance on the Normal-tier kits, user ruling: Penance damage 47666 +70%). sp_potency 152.49 -> 182.988 (2026-11-15, balance round 2 on the Normal-tier kits, user ruling: Disc option C, Penance +20%).'
          ' sp_potency 182.988 -> 159.2 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Penance damage x0.87 (Disc/Holy shared)).',
    raw_overrides={'AttributesEx2': 4, 'AttributesEx3': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 60, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Launches a volley of holy light at the target, causing {pot1} Holy damage to an enemy, or $47750s1 healing to an ally instantly and every $47758t2 sec for $47758d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'Speed': 40.0, 'SpellClassMask_2': 32768, 'SpellClassSet': 6, 'SpellLevel': 60, 'SpellPriority': 50, 'SpellVisualID_1': 10982},
)


penance_47750 = spell(
    id=47750,
    name='Penance',
    school=School.HOLY,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=40.0,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=124.112, potency_kind='heal', implicit_target_a=77),
    ],
    spell_icon_id=2818,
    notes="single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 60); RealPointsPerLevel from rank1→top rank's own top level (84, chain has a gap at 60) slope (anchor rank 52985, rank 4); coefficient/cast_time_ms/mana_cost_pct from max rank (52985, rank 4); MaxLevel set to 80. "
          "Potency system P5-Priest: converted to sp_potency=67.3 (potency-report default, base/coef already agreed)."
          ' sp_potency 67.3 -> 114.41 (2026-11-15, balance on the Normal-tier kits, user ruling: Penance heal 47750 +70%). sp_potency 114.41 -> 137.292 (2026-11-15, balance round 2 on the Normal-tier kits, user ruling: Disc option C, Penance +20%).'
          ' sp_potency 137.292 -> 124.112 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Discipline x0.904).',
    raw_overrides={'AttributesEx2': 4194308, 'AttributesEx3': 512, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 60, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Launches a volley of holy light at the target, causing $47666s1 Holy damage to an enemy, or {pot1} healing to an ally instantly and every $47758t2 sec for $47758d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'Speed': 40.0, 'SpellClassMask_2': 65536, 'SpellClassSet': 6, 'SpellLevel': 60, 'SpellPriority': 50, 'SpellVisualID_1': 10981},
)


penance_47757 = spell(
    id=47757,
    name='Penance',
    school=School.HOLY,
    attributes=536936704,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=40.0,
    duration_ms=2000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=21, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, points_per_level=-0.0169, die_sides=0, implicit_target_a=1, apply_aura=AuraType.PERIODIC_TRIGGER_SPELL, amplitude=1000, trigger_spell=penance_47750.id),
    ],
    spell_icon_id=2818,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1→level-60 slope (anchor rank 52988, rank 4); coefficient/cast_time_ms/mana_cost_pct from max rank (52988, rank 4); MaxLevel set to 80',
    raw_overrides={'AttributesEx': 335561924, 'AttributesEx4': 134217728, 'AttributesEx5': 8704, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'ChannelInterruptFlags': 31756, 'Description_Lang_Mask': 16712190, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 15, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_2': 65536, 'SpellClassMask_3': 128, 'SpellClassSet': 6, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 10980},
)


penance_47758 = spell(
    id=47758,
    name='Penance',
    school=School.HOLY,
    attributes=536936704,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=30.0,
    duration_ms=2000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=6, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.PERIODIC_TRIGGER_SPELL, amplitude=1000, trigger_spell=penance_47666.id),
    ],
    spell_icon_id=2818,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 1); RealPointsPerLevel from rank1→level-60 slope (anchor rank 53003, rank 4); coefficient/cast_time_ms/mana_cost_pct from max rank (53003, rank 4); MaxLevel set to 80',
    raw_overrides={'AttributesEx': 335561860, 'AttributesEx4': 134217728, 'AttributesEx5': 8704, 'AuraDescription_Lang_Mask': 16712188, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'ChannelInterruptFlags': 31756, 'Description_Lang_Mask': 16712190, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 15, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_3': 128, 'SpellClassSet': 6, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 10980},
)


improved_spirit_tap_49694 = spell(
    id=49694,
    name='Improved Spirit Tap',
    school=School.SHADOW,
    dispel=DispelType.MAGIC,
    attributes=134283264,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=8000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, points_per_level=0.0833, implicit_target_a=1, apply_aura=137, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=16, points_per_level=0.2667, implicit_target_a=1, apply_aura=134),
    ],
    spell_icon_id=152,
    notes='single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 0); RealPointsPerLevel from rank1→level-60 slope (anchor rank 59000, rank 2); coefficient/cast_time_ms/mana_cost_pct from max rank (59000, rank 2); MaxLevel set to 80',
    raw_overrides={'AttributesEx2': 524288, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spirit increased $s1% and allows $s2% mana regeneration while casting.', 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Mind Blast and Shadow Word: Death critical strikes increase your total Spirit by $s1%. For the duration, your mana will regenerate at a $s2% rate while casting. Lasts $49694d.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'MaxLevel': 80, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftMask': 134217728, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'SpellClassSet': 6},
)


mind_sear_49821 = spell(
    id=49821,
    name='Mind Sear',
    school=School.SHADOW,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=53.463, potency_kind='direct', implicit_target_a=76, implicit_target_b=16, radius_yards=10.0),
    ],
    spell_icon_id=2895,
    notes="single-rank bootstrap: BasePoints/BaseLevel/SpellLevel kept from rank 1 (learn level 75); RealPointsPerLevel from rank1→top rank's own top level (84, chain has a gap at 60) slope (anchor rank 53022, rank 2); coefficient/cast_time_ms/mana_cost_pct from max rank (53022, rank 2); MaxLevel set to 80. "
          "Potency system P5-Priest: converted to sp_potency=71.0 (potency-report default, base/coef already agreed) - kept potency_kind='direct' (T=1.5s default) matching the report's own classification, since 48045's PERIODIC_TRIGGER_SPELL wrapper re-casts this spell fresh every 1s tick (AuraEffect::HandlePeriodicTriggerSpellAuraTick), so each tick is an independent roll, not one DoT amount held for a duration."
          ' sp_potency 71.0 -> 53.463 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Shadow Priest x0.753).',
    raw_overrides={'AttributesEx': 136, 'AttributesEx2': 4194304, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Causing shadow damage to all targets within $a1 yards.', 'BaseLevel': 75, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Causes an explosion of shadow magic around the enemy target, causing {pot1} Shadow damage every 1 sec for $48045d to all enemies within $a1 yards around the target.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 524288, 'SpellClassSet': 6, 'SpellLevel': 75, 'SpellVisualID_1': 12122},
)


mental_agility_14520 = spell(
    id=14520,
    name='Mental Agility',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-5, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=157,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your instant cast spells by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 2470560111, 'EffectSpellClassMaskA_2': 371, 'EffectSpellClassMaskA_3': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


silent_resolve_14523 = spell(
    id=14523,
    name='Silent Resolve',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-8, implicit_target_a=1, apply_aura=AuraType.MOD_THREAT, misc_value=66),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=107, misc_value=28),
        Effect(type=EffectType.APPLY_AURA, base_points=-8, implicit_target_a=1, apply_aura=108, misc_value=2),
    ],
    spell_icon_id=338,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the threat generated by your Holy and Discipline spells by $s1% and reduces the chance your helpful spells and damage over time effects will be dispelled by $s2%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_3': 1024, 'EffectSpellClassMaskC_1': 16, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_inner_fire_14747 = spell(
    id=14747,
    name='Improved Inner Fire',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=108, misc_value=8),
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=107, misc_value=4),
    ],
    spell_icon_id=51,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effect of your Inner Fire spell by $s1%, and increases the total number of charges by $s3.', 'EffectBasePoints_2': -1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectSpellClassMaskA_1': 2, 'EffectSpellClassMaskB_1': 2, 'EffectSpellClassMaskC_1': 2, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (2,2)): amounts are unchanged
# (+5/10/15%, stored live-minus-1); rank 3 gains a second effect, a SPELL_AURA_DUMMY that marks the
# Mastery capstone for spell_pri_power_word_shield_aura::CalculateAmount and
# Priest::TryConvertHealToSpiritShell. WP-B keys that off HasAura(14769) rather than the
# marker-aura-by-icon idiom, because icon 566 (Spell_Holy_PowerWordShield) is NOT unique inside the
# priest family - Power Word: Shield 17, Reflective Shield 33201/33202 and the new Greater Power
# Word: Shield rows all use it too.
_IMPROVED_PWS_NOTE = (
    'Discipline rework (2,2): amounts unchanged; rank 3 gains a DUMMY effect marking the Mastery '
    'capstone (read by HasAura(14769), not by icon - icon 566 is shared).'
)


improved_power_word_shield_14748 = spell(
    id=14748,
    name='Improved Power Word: Shield',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=32, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.ALL_EFFECTS),
    ],
    spell_icon_id=566,
    notes=_IMPROVED_PWS_NOTE + (
        ' Eff1 SPELLMOD_ALL_EFFECTS on Power Word: Shield 5% -> 33% (base_points 4 -> 32) '
        '(2026-11-01, DPS balance pass 1031 round R4, user ruling: Disc Priest output, "maybe adjust Power Word: '
        'Shield mana and healing"; R4 revision, user ruling: "buff Improved Power Word: Shield further on top" '
        'of the baseline +50%); ranks 33/67/100% (first R4 draft 20/40/60%). Disc-only by construction (Holy '
        'builds never reach (2,2)); '
        'spell_pri_power_word_shield_aura applies it to both the base and the spell power part.'
    ),
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage absorbed by your Power Word: Shield by $s1%.\n\n|cFF9D9D9DCapstone Bonus: Your Power Word: Shield and Spirit Shell absorption is additionally increased by your Mastery. This bonus is multiplicative and applies after all other modifiers.|r', 'EffectChainAmplitude_1': 1.0, 'EffectItemType_1': 1, 'EffectSpellClassMaskA_1': _masks.PWS, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_power_word_fortitude_14749 = spell(
    id=14749,
    name='Improved Power Word: Fortitude',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=108, misc_value=8),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=137, misc_value=2),
    ],
    spell_icon_id=685,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effect of your Power Word: Fortitude and Prayer of Fortitude spells by $s1%, and increases your total Stamina by $s2%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 8, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_mana_burn_14750 = spell(
    id=14750,
    name='Improved Mana Burn',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-501, implicit_target_a=1, apply_aura=107, misc_value=10),
    ],
    spell_icon_id=212,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the casting time of your Mana Burn spell by $/1000;S1 sec.', 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 16, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_power_word_fortitude_14767 = spell(
    id=14767,
    name='Improved Power Word: Fortitude',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=108, misc_value=8),
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=137, misc_value=2),
    ],
    spell_icon_id=685,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effect of your Power Word: Fortitude and Prayer of Fortitude spells by $s1%, and increases your total Stamina by $s2%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 8, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_power_word_shield_14768 = spell(
    id=14768,
    name='Improved Power Word: Shield',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=66, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.ALL_EFFECTS),
    ],
    spell_icon_id=566,
    notes=_IMPROVED_PWS_NOTE + (
        ' Eff1 SPELLMOD_ALL_EFFECTS on Power Word: Shield 10% -> 67% (base_points 9 -> 66) '
        '(2026-11-01, DPS balance pass 1031 round R4, user ruling: Disc Priest output, "maybe adjust Power Word: '
        'Shield mana and healing"; R4 revision, user ruling: "buff Improved Power Word: Shield further on top" '
        'of the baseline +50%); ranks 33/67/100% (first R4 draft 20/40/60%). Disc-only by construction (Holy '
        'builds never reach (2,2)); '
        'spell_pri_power_word_shield_aura applies it to both the base and the spell power part.'
    ),
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage absorbed by your Power Word: Shield by $s1%.\n\n|cFF9D9D9DCapstone Bonus: Your Power Word: Shield and Spirit Shell absorption is additionally increased by your Mastery. This bonus is multiplicative and applies after all other modifiers.|r', 'EffectChainAmplitude_1': 1.0, 'EffectItemType_1': 1, 'EffectSpellClassMaskA_1': _masks.PWS, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_power_word_shield_14769 = spell(
    id=14769,
    name='Improved Power Word: Shield',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.ALL_EFFECTS),
        ApplyAura(AuraType.DUMMY, base_points=0, implicit_target_a=1),
    ],
    spell_icon_id=566,
    notes=_IMPROVED_PWS_NOTE + (
        ' Eff1 SPELLMOD_ALL_EFFECTS on Power Word: Shield 15% -> 100% (base_points 14 -> 99) '
        '(2026-11-01, DPS balance pass 1031 round R4, user ruling: Disc Priest output, "maybe adjust Power Word: '
        'Shield mana and healing"; R4 revision, user ruling: "buff Improved Power Word: Shield further on top" '
        'of the baseline +50%); ranks 33/67/100% (first R4 draft 20/40/60%). Disc-only by construction (Holy '
        'builds never reach (2,2)); '
        'spell_pri_power_word_shield_aura applies it to both the base and the spell power part.'
    ),
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage absorbed by your Power Word: Shield by $s1%.\n\nCapstone Bonus: Your Power Word: Shield and Spirit Shell absorption is additionally increased by your Mastery. This bonus is multiplicative and applies after all other modifiers.', 'EffectChainAmplitude_1': 1.0, 'EffectItemType_1': 1, 'EffectSpellClassMaskA_1': _masks.PWS, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_inner_fire_14770 = spell(
    id=14770,
    name='Improved Inner Fire',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=108, misc_value=8),
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=107, misc_value=4),
    ],
    spell_icon_id=51,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effect of your Inner Fire spell by $s1%, and increases the total number of charges by $s3.', 'EffectBasePoints_2': -1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectSpellClassMaskA_1': 2, 'EffectSpellClassMaskB_1': 2, 'EffectSpellClassMaskC_1': 2, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_inner_fire_14771 = spell(
    id=14771,
    name='Improved Inner Fire',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=44, implicit_target_a=1, apply_aura=108, misc_value=8),
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=11, implicit_target_a=1, apply_aura=107, misc_value=4),
    ],
    spell_icon_id=51,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effect of your Inner Fire spell by $s1%, and increases the total number of charges by $s3.', 'EffectBasePoints_2': -1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectSpellClassMaskA_1': 2, 'EffectSpellClassMaskB_1': 2, 'EffectSpellClassMaskC_1': 2, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 3', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_mana_burn_14772 = spell(
    id=14772,
    name='Improved Mana Burn',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1001, implicit_target_a=1, apply_aura=107, misc_value=10),
    ],
    spell_icon_id=212,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the casting time of your Mana Burn spell by $/1000;S1 sec.', 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 16, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


mental_agility_14780 = spell(
    id=14780,
    name='Mental Agility',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-8, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=157,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your instant cast spells by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 2470560111, 'EffectSpellClassMaskA_2': 371, 'EffectSpellClassMaskA_3': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


mental_agility_14781 = spell(
    id=14781,
    name='Mental Agility',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=157,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your instant cast spells by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 2470560111, 'EffectSpellClassMaskA_2': 371, 'EffectSpellClassMaskA_3': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 3', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


silent_resolve_14784 = spell(
    id=14784,
    name='Silent Resolve',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-15, implicit_target_a=1, apply_aura=AuraType.MOD_THREAT, misc_value=66),
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=107, misc_value=28),
        Effect(type=EffectType.APPLY_AURA, base_points=-15, implicit_target_a=1, apply_aura=108, misc_value=2),
    ],
    spell_icon_id=338,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the threat generated by your Holy and Discipline spells by $s1% and reduces the chance your helpful spells and damage over time effects will be dispelled by $s2%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_3': 1024, 'EffectSpellClassMaskC_1': 16, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


silent_resolve_14785 = spell(
    id=14785,
    name='Silent Resolve',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-21, implicit_target_a=1, apply_aura=AuraType.MOD_THREAT, misc_value=66),
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=107, misc_value=28),
        Effect(type=EffectType.APPLY_AURA, base_points=-21, implicit_target_a=1, apply_aura=108, misc_value=2),
    ],
    spell_icon_id=338,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the threat generated by your Holy and Discipline spells by $s1% and reduces the chance your helpful spells and damage over time effects will be dispelled by $s2%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_3': 1024, 'EffectSpellClassMaskC_1': 16, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 3', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


holy_specialization_14889 = spell(
    id=14889,
    name='Holy Specialization',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=71, misc_value=2),
    ],
    spell_icon_id=305,
    notes='Priest Holy rework (HOLY.md 0,2): 1..5% (5 ranks) -> 2/4/6% (3 ranks, rank 1: base_points 0->1). 15010/15011 orphaned.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical effect chance of your Holy spells by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 424943232, 'EffectSpellClassMaskA_2': 36, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


inspiration_14892 = spell(
    id=14892,
    name='Inspiration',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=21, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=inspiration_14893.id),
    ],
    spell_icon_id=79,
    notes="Holy rework (HOLY.md 2,3): unchanged mechanically ('none (stock 3/6/10)') - "
          "NameSubtext stripped per PLAN sec 3.1 (talent-tooltip-audit fix, WP-C).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Reduces your target's physical damage taken by $14893s1% for $14893d after getting a critical effect from your Flash Heal, Heal, Greater Heal, Binding Heal, Penance, Prayer of Mending, Prayer of Healing, or Circle of Healing spell.", 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 87376, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


spiritual_healing_14898 = spell(
    id=14898,
    name='Spiritual Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=108, misc_value=22),
    ],
    spell_icon_id=46,
    notes="Holy rework (HOLY.md 5,2): 2/4/6/8/10% -> 3/6/10%, orphaning 15355/15356 "
          "(talent-tooltip-audit fix, WP-C).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by your healing spells by $s1%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 419700288, 'EffectSpellClassMaskA_2': 134283268, 'EffectSpellClassMaskA_3': 4, 'EffectSpellClassMaskB_1': 419700288, 'EffectSpellClassMaskB_2': 134283268, 'EffectSpellClassMaskB_3': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


spiritual_guidance_14901 = spell(
    id=14901,
    name='Spiritual Guidance',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=1873,
    notes="Holy rework (HOLY.md 4,2): 5/10/15/20/25% -> 8/16/25%, orphaning 15030/15031. WP-A's "
          "first pass left this row's base_points/NameSubtext untouched despite its own comment "
          "claiming the trim was done (talent-tooltip-audit finding, fixed in WP-C).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases spell power by $s1% of your total Spirit.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_renew_14908 = spell(
    id=14908,
    name='Improved Renew',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=6, implicit_target_a=1, apply_aura=108, misc_value=22),
    ],
    spell_icon_id=321,
    notes='Priest Holy rework (HOLY.md 0,1): 5/10/15% -> 7/14/20% (rank 1: base_points 4->6).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by your Renew spell by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 64, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


searing_light_14909 = spell(
    id=14909,
    name='Searing Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-9, implicit_target_a=1, apply_aura=108, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=1868,
    notes="Priest Holy rework (HOLY.md 3,2): rank 1 - eff1/eff2 (damage +5%, unchanged from stock) "
          "mask also gains Penance's dmg-bolt bit (dw3=128) per HOLY.md's target mask ("
          "Smite|HF|Holy Nova dmg|Penance dmg bolt). New eff3 SPELLMOD_COST -8% (base_points=-9) "
          "scoped Holy Nova damage only."
          ' Tooltip $s2 -> $s3 for the Holy Nova cost: effect 3 holds it (2026-11-24, docs audit).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage of your Smite, Holy Fire, Holy Nova and Penance spells by $s1%, and reduces the mana cost of your Holy Nova by $s3%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 5243008, 'EffectSpellClassMaskA_2': 32768, 'EffectSpellClassMaskA_3': _masks.PENANCE_BOLT, 'EffectSpellClassMaskB_1': 1048576, 'EffectSpellClassMaskC_1': _masks.HOLY_NOVA_DMG, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


mind_melt_14910 = spell(
    id=14910,
    name='Mind Melt',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=107, misc_value=7),
        Effect(type=EffectType.APPLY_AURA, base_points=2, apply_aura=107, misc_value=7),
    ],
    spell_icon_id=3139,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical strike chance of your Mind Blast, Mind Flay and Mind Sear spells by $s1%, and increases the periodic critical strike chance of your Vampiric Touch, Devouring Plague and Shadow Word: Pain spells by $s2%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 8396800, 'EffectSpellClassMaskA_2': 524288, 'EffectSpellClassMaskB_1': 33587200, 'EffectSpellClassMaskB_2': 1024, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


healing_prayers_14911 = spell(
    id=14911,
    name='Healing Prayers',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=108, misc_value=14),
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
    ],
    spell_icon_id=540,
    notes='Priest Holy rework (HOLY.md 4,0): eff1 mask gains Halo (dw3) so the cost reduction also '
          'covers it; new eff2 SPELLMOD_CRITICAL_CHANCE +5% (base_points=4) scoped Prayer of '
          'Healing (dw1) + Halo (dw3).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Prayer of Healing, Prayer of Mending and Halo spells by $s1%, and increases the critical strike chance of your Prayer of Healing and Halo spells by $s2%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 512, 'EffectSpellClassMaskA_2': 32, 'EffectSpellClassMaskA_3': _masks.HALO, 'EffectSpellClassMaskB_1': _masks.POH, 'EffectSpellClassMaskB_3': _masks.HALO, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


improved_healing_14912 = spell(
    id=14912,
    name='Improved Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-6, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=684,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Greater Heal, Divine Hymn and Penance spells by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 267264, 'EffectSpellClassMaskA_2': 12582912, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


healing_focus_14913 = spell(
    id=14913,
    name='Healing Focus',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=49, implicit_target_a=1, apply_aura=108, misc_value=9),
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
    ],
    spell_icon_id=1871,
    notes='Priest Holy rework (HOLY.md 0,0): pushback reduction 35% -> 50% (rank 1: base_points 34->49, '
          'keeps its existing SpellMod classmask). New eff2: generalized spell/melee/ranged haste (193, '
          'HASTE_ALL - PLAN §1) +1% (base_points=0), no classmask needed (a plain passive stat buff, '
          'not a SpellMod). Tooltip capstone line previews the (2,0/eff... ) Greater Heal/Prayer of '
          'Healing/Divine Hymn haste-stack capstone in grey on this non-final rank.\n\n'
          '|cFF9D9D9DCapstone Bonus: Completing a cast of Greater Heal, Prayer of Healing or Divine '
          'Hymn grants 2% spell haste for 10 sec, stacking up to 3 times.|r',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases spell, ranged and melee haste by $s2%, and reduces the pushback suffered from damaging attacks while casting any healing spell by $s1%.\n\n|cFF9D9D9DCapstone Bonus: Completing a cast of Greater Heal, Prayer of Healing or Divine Hymn grants 2% spell haste for 10 sec, stacking up to 3 times.|r', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 269824, 'EffectSpellClassMaskA_2': 12681220, 'EffectSpellClassMaskA_3': 128, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


holy_specialization_15008 = spell(
    id=15008,
    name='Holy Specialization',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=71, misc_value=2),
    ],
    spell_icon_id=305,
    notes='Priest Holy rework (HOLY.md 0,2): 1..5% (5 ranks) -> 2/4/6% (3 ranks, rank 2: base_points 1->3).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical effect chance of your Holy spells by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 424943232, 'EffectSpellClassMaskA_2': 36, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


holy_specialization_15009 = spell(
    id=15009,
    name='Holy Specialization',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=71, misc_value=2),
    ],
    spell_icon_id=305,
    notes='Priest Holy rework (HOLY.md 0,2): 1..5% (5 ranks) -> 2/4/6% (3 ranks, rank 3: base_points 2->5).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical effect chance of your Holy spells by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 424943232, 'EffectSpellClassMaskA_2': 36, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


holy_specialization_15010 = spell(
    id=15010,
    name='Holy Specialization',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=71, misc_value=2),
    ],
    spell_icon_id=305,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical effect chance of your Holy spells by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 424943232, 'EffectSpellClassMaskA_2': 36, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


holy_specialization_15011 = spell(
    id=15011,
    name='Holy Specialization',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=71, misc_value=2),
    ],
    spell_icon_id=305,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical effect chance of your Holy spells by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 424943232, 'EffectSpellClassMaskA_2': 36, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


healing_focus_15012 = spell(
    id=15012,
    name='Healing Focus',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=108, misc_value=9),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
    ],
    spell_icon_id=1871,
    notes='Priest Holy rework (HOLY.md 0,0): pushback reduction 35% -> 100% (rank 2: base_points 69->99). '
          'New eff2: generalized haste (193, HASTE_ALL) +2% (base_points=1). Final-rank capstone clause '
          'in plain color (PLAN §3.1).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases spell, ranged and melee haste by $s2%, and reduces the pushback suffered from damaging attacks while casting any healing spell by $s1%.\n\nCapstone Bonus: Completing a cast of Greater Heal, Prayer of Healing or Divine Hymn grants 2% spell haste for 10 sec, stacking up to 3 times.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 269824, 'EffectSpellClassMaskA_2': 12681220, 'EffectSpellClassMaskA_3': 128, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)
procs_on(healing_focus_15012, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         family_name=6, family_mask=(_masks.GREATER_HEAL | _masks.POH, _masks.DIVINE_HYMN, 0), chance=100)
scripted_by(healing_focus_15012, 'spell_pri_healing_focus_capstone')


improved_healing_15013 = spell(
    id=15013,
    name='Improved Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=684,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Greater Heal, Divine Hymn and Penance spells by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 267264, 'EffectSpellClassMaskA_2': 12582912, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


improved_healing_15014 = spell(
    id=15014,
    name='Improved Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-16, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=684,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Greater Heal, Divine Hymn and Penance spells by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 267264, 'EffectSpellClassMaskA_2': 12582912, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


searing_light_15017 = spell(
    id=15017,
    name='Searing Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-17, implicit_target_a=1, apply_aura=108, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=1868,
    notes="Priest Holy rework (HOLY.md 3,2): rank 2 - mask gains Penance dmg-bolt bit (dw3=128). New "
          "eff3 SPELLMOD_COST -16% (base_points=-17) scoped Holy Nova damage."
          ' Tooltip $s2 -> $s3 for the Holy Nova cost: effect 3 holds it (2026-11-24, docs audit).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage of your Smite, Holy Fire, Holy Nova and Penance spells by $s1%, and reduces the mana cost of your Holy Nova by $s3%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 5243008, 'EffectSpellClassMaskA_2': 32768, 'EffectSpellClassMaskA_3': _masks.PENANCE_BOLT, 'EffectSpellClassMaskB_1': 1048576, 'EffectSpellClassMaskC_1': _masks.HOLY_NOVA_DMG, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


healing_prayers_15018 = spell(
    id=15018,
    name='Healing Prayers',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-21, implicit_target_a=1, apply_aura=108, misc_value=14),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
    ],
    spell_icon_id=540,
    notes='Priest Holy rework (HOLY.md 4,0): rank 2, cost -20% (mask += Halo dw3), new eff2 crit +10% '
          '(base_points=9) scoped PoH (dw1) + Halo (dw3).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Prayer of Healing, Prayer of Mending and Halo spells by $s1%, and increases the critical strike chance of your Prayer of Healing and Halo spells by $s2%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 512, 'EffectSpellClassMaskA_2': 32, 'EffectSpellClassMaskA_3': _masks.HALO, 'EffectSpellClassMaskB_1': _masks.POH, 'EffectSpellClassMaskB_3': _masks.HALO, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


improved_renew_15020 = spell(
    id=15020,
    name='Improved Renew',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=13, implicit_target_a=1, apply_aura=108, misc_value=22),
    ],
    spell_icon_id=321,
    notes='Priest Holy rework (HOLY.md 0,1): 5/10/15% -> 7/14/20% (rank 2: base_points 9->13).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by your Renew spell by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 64, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


spiritual_guidance_15028 = spell(
    id=15028,
    name='Spiritual Guidance',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=1873,
    notes="Holy rework (HOLY.md 4,2): 5/10/15/20/25% -> 8/16/25% (talent-tooltip-audit fix, WP-C).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases spell power by $s1% of your total Spirit.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


spiritual_guidance_15029 = spell(
    id=15029,
    name='Spiritual Guidance',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=1873,
    notes="Holy rework (HOLY.md 4,2): 5/10/15/20/25% -> 8/16/25% (talent-tooltip-audit fix, WP-C).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases spell power by $s1% of your total Spirit.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


spiritual_guidance_15030 = spell(
    id=15030,
    name='Spiritual Guidance',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=1873,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases spell power by $s1% of your total Spirit.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


spiritual_guidance_15031 = spell(
    id=15031,
    name='Spiritual Guidance',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=1873,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases spell power by $s1% of your total Spirit.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


shadow_weaving_15257 = spell(
    id=15257,
    name='Shadow Weaving',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=32, implicit_target_a=6, apply_aura=109, trigger_spell=15258),
    ],
    spell_icon_id=9,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow damage spells have a $s1% chance to increase the Shadow damage you deal by $15258s1% for $15258d.  Stacks up to $15258u times.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 42508304, 'EffectSpellClassMaskA_2': 525314, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Shadow rework (SHADOW.md (0,2) / design doc §7): full retune. eff1 was ADD_PCT_MODIFIER
# SPELLMOD_DAMAGE scoped to a Shadow-spell classmask - now a plain MOD_DAMAGE_PERCENT_DONE (79)
# misc_value=127 (all-school "all damage done", matching the design doc's "Increases all damage
# done by 1/2/3%" - was Shadow-only). eff2 keeps ADD_PCT_MODIFIER (108) but its SpellModOp moves
# from DOT (22) to DAMAGE (0, the default) and its classmask (letter B = effect index 2) narrows to
# Mind Blast only. eff3 is a DUMMY marker holding the proc-chance display value (2/4/6%) - the real
# proc chance is the procs_on() call below; spell_pri_darkness (WP-B) reads presence, not amount.
darkness_15259 = spell(
    id=15259,
    name='Darkness',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, misc_value=127),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=164,
    notes='Priest Shadow rework (SHADOW.md (0,2)): eff1 all-damage% (was Shadow-only ADD_PCT_MODIFIER); '
          'eff2 Mind Blast-scoped SPELLMOD_DAMAGE; eff3 DUMMY marker = proc-chance display value.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases all damage done by $s1%. Increases your Mind Blast damage by $s2%. When your Shadow Word: Pain, Mind Flay or Mind Sear deal damage you have a $s3% chance to reset the cooldown of Mind Blast and cause your next Mind Blast to have no cooldown and cost no mana.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(darkness_15259, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_PERIODIC,
         family_name=6, family_mask=(_masks.SWP | _masks.MIND_FLAY_TICK, _masks.MIND_SEAR_TICK, _masks.MIND_FLAY),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=2)
scripted_by(darkness_15259, 'spell_pri_darkness')


shadow_focus_15260 = spell(
    id=15260,
    name='Shadow Focus',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=107, misc_value=16),
        Effect(type=EffectType.APPLY_AURA, base_points=-3, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=208,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your chance to hit with your Shadow spells by $s1%, and reduces the mana cost of your Shadow spells by $s2%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 109814020, 'EffectSpellClassMaskA_2': 3933258, 'EffectSpellClassMaskA_3': 8520, 'EffectSpellClassMaskB_1': 42197252, 'EffectSpellClassMaskB_2': 2150894914, 'EffectSpellClassMaskB_3': 8256, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


shadow_affinity_15272 = spell(
    id=15272,
    name='Shadow Affinity',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-5, implicit_target_a=1, apply_aura=AuraType.MOD_POWER_COST_SCHOOL_PCT, misc_value=32),
        Effect(type=EffectType.APPLY_AURA, base_points=1999, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.DURATION),
    ],
    spell_icon_id=178,
    notes='Priest Shadow rework (SHADOW.md (1,0)): see shadow_affinity_15318 (rank 1) for the full '
          'retune rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Shadow spells by $s1%. Increases the duration of your Shadow Word: Pain, Vampiric Touch and Devouring Plague by $/1000;s2 sec.\n\n|cFF9D9D9DCapstone Bonus: All threat generated is reduced by 30%. Does not stack with similar capstone effects.|r', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskB_1': _masks.SWP | _masks.DEVOURING_PLAGUE, 'EffectSpellClassMaskB_2': _masks.VT, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Shadow rework (SHADOW.md (2,1) / design doc §7): full retune, now 3 ranks (15314/15316
# orphaned). eff1 cooldown reduction grows -0.5/1/1.5s -> -1/2/3s. eff2 was a plain DUMMY (the stock
# "20% healing reduction" proc, read by a core hardcode script) - REMOVED per design doc §8 and
# replaced with a real ADD_PCT_MODIFIER SPELLMOD_DAMAGE scoped to Mind Blast only. ProcTypeMask=0
# disables the stock DBC-level auto-proc now that there's no proc effect left on this row.
improved_mind_blast_15273 = spell(
    id=15273,
    name='Improved Mind Blast',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1001, implicit_target_a=1, apply_aura=107, misc_value=11),
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=95,
    notes='Priest Shadow rework (SHADOW.md (2,1)): see the block comment above for the full retune.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Mind Blast spell by $/1000;s1 sec. Your Mind Blast deals $s2% additional damage.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': _masks.MIND_BLAST, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'ProcTypeMask': 0, 'RangeIndex': 1, 'SpellClassSet': 6},
)


veiled_shadows_15274 = spell(
    id=15274,
    name='Veiled Shadows',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-3001, implicit_target_a=1, apply_aura=107, misc_value=11),
        Effect(type=EffectType.APPLY_AURA, base_points=-60001, implicit_target_a=1, apply_aura=107, misc_value=11),
    ],
    spell_icon_id=331,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Decreases the cooldown of your Fade ability by $/1000;s1 sec, and reduces the cooldown of your Shadowfiend ability by 1 minute.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 16384, 'EffectSpellClassMaskB_2': 256, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_shadow_word_pain_15275 = spell(
    id=15275,
    name='Improved Shadow Word: Pain',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=234,
    notes='Priest Shadow rework (SHADOW.md (1,1)): eff1 retuned 3/6%->5/10% live (stored 4/9); new '
          'eff2 SPELLMOD_COST -10/-20%, scoped to SW:P only (same dword1 SWP bit eff1 already uses).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage of your Shadow Word: Pain spell by $s1% and reduces its mana cost by $s2%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': _masks.SWP, 'EffectSpellClassMaskB_1': _masks.SWP, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


vampiric_embrace_15286 = spell(
    id=15286,
    name='Vampiric Embrace',
    school=School.SHADOW,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=1800000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=150,
    notes='Priest Shadow rework (SHADOW.md "Baseline spell edits" / design doc §7 (2,3)): self-heal '
          '15%->10% (stored 14->9, die_sides=1 convention). Party share stays the $/5;15286s1% '
          'client-computed fraction (10/5 = 2%, matching design doc\'s "2%"). Tooltip adds the '
          '5%-of-caster-max-health cap (enforced in spell_pri_vampiric_embrace, WP-B) and the '
          '"Usable while shapeshifted" clause.',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': '$15286s1% of single-target Priest Shadow spell damage caused by casting priest heals the priest and $/5;15286s1% heals the group.', 'BaseLevel': 1, 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Fills you with the embrace of Shadow energy, causing you to be healed for $15286s1% and other party members to be healed for $/5;15286s1% of any single-target Priest Shadow spell damage you deal for $15286d. Either heal cannot exceed 5% of the maximum health of the caster. Usable while shapeshifted.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 100, 'ProcTypeMask': 327680, 'RangeIndex': 1, 'SpellClassMask_1': 4, 'SpellClassSet': 6, 'SpellLevel': 1, 'SpellVisualID_1': 3582, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500},
)
scripted_by(vampiric_embrace_15286, 'spell_pri_vampiric_embrace')


darkness_15307 = spell(
    id=15307,
    name='Darkness',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, misc_value=127),
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=164,
    notes='Priest Shadow rework (SHADOW.md (0,2)): see darkness_15259 (rank 1) for the full retune '
          'rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases all damage done by $s1%. Increases your Mind Blast damage by $s2%. When your Shadow Word: Pain, Mind Flay or Mind Sear deal damage you have a $s3% chance to reset the cooldown of Mind Blast and cause your next Mind Blast to have no cooldown and cost no mana.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(darkness_15307, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_PERIODIC,
         family_name=6, family_mask=(_masks.SWP | _masks.MIND_FLAY_TICK, _masks.MIND_SEAR_TICK, _masks.MIND_FLAY),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=4)
scripted_by(darkness_15307, 'spell_pri_darkness')


darkness_15308 = spell(
    id=15308,
    name='Darkness',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, misc_value=127),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=164,
    notes='Priest Shadow rework (SHADOW.md (0,2)): see darkness_15259 (rank 1) for the full retune '
          'rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases all damage done by $s1%. Increases your Mind Blast damage by $s2%. When your Shadow Word: Pain, Mind Flay or Mind Sear deal damage you have a $s3% chance to reset the cooldown of Mind Blast and cause your next Mind Blast to have no cooldown and cost no mana.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(darkness_15308, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_PERIODIC,
         family_name=6, family_mask=(_masks.SWP | _masks.MIND_FLAY_TICK, _masks.MIND_SEAR_TICK, _masks.MIND_FLAY),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=6)
scripted_by(darkness_15308, 'spell_pri_darkness')
# darkness_15309/15310 (old ranks 4/5) are now orphaned - Darkness is a 3-rank talent in this tree
# (SHADOW.md (0,2)). Left declared, unreferenced, per repo convention (don't delete pulled data).


darkness_15309 = spell(
    id=15309,
    name='Darkness',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=108),
    ],
    spell_icon_id=164,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your Shadow spell damage by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 41951232, 'EffectSpellClassMaskA_2': 524290, 'EffectSpellClassMaskB_1': 33587200, 'EffectSpellClassMaskB_2': 1024, 'EffectSpellClassMaskC_1': 524288, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


darkness_15310 = spell(
    id=15310,
    name='Darkness',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108),
    ],
    spell_icon_id=164,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your Shadow spell damage by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 41951232, 'EffectSpellClassMaskA_2': 524290, 'EffectSpellClassMaskB_1': 33587200, 'EffectSpellClassMaskB_2': 1024, 'EffectSpellClassMaskC_1': 524288, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


veiled_shadows_15311 = spell(
    id=15311,
    name='Veiled Shadows',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-6001, implicit_target_a=1, apply_aura=107, misc_value=11),
        Effect(type=EffectType.APPLY_AURA, base_points=-120001, implicit_target_a=1, apply_aura=107, misc_value=11),
    ],
    spell_icon_id=331,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Decreases the cooldown of your Fade ability by $/1000;s1 sec, and reduces the cooldown of your Shadowfiend ability by 2 minutes.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 16384, 'EffectSpellClassMaskB_2': 256, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_mind_blast_15312 = spell(
    id=15312,
    name='Improved Mind Blast',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-2001, implicit_target_a=1, apply_aura=107, misc_value=11),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=95,
    notes='Priest Shadow rework (SHADOW.md (2,1)): see improved_mind_blast_15273 (rank 1) for the '
          'full retune rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Mind Blast spell by $/1000;s1 sec. Your Mind Blast deals $s2% additional damage.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': _masks.MIND_BLAST, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'ProcTypeMask': 0, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_mind_blast_15313 = spell(
    id=15313,
    name='Improved Mind Blast',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-3001, implicit_target_a=1, apply_aura=107, misc_value=11),
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=95,
    notes='Priest Shadow rework (SHADOW.md (2,1)): see improved_mind_blast_15273 (rank 1) for the '
          'full retune rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Mind Blast spell by $/1000;s1 sec. Your Mind Blast deals $s2% additional damage.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': _masks.MIND_BLAST, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'ProcTypeMask': 0, 'RangeIndex': 1, 'SpellClassSet': 6},
)
# improved_mind_blast_15314/15316 (old ranks 4/5) are now orphaned - Improved Mind Blast is a
# 3-rank talent in this tree (SHADOW.md (2,1)). Left declared, unreferenced.


improved_mind_blast_15314 = spell(
    id=15314,
    name='Improved Mind Blast',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-2001, implicit_target_a=1, apply_aura=107, misc_value=11),
        Effect(type=EffectType.DUMMY, base_points=79, implicit_target_a=1),
    ],
    spell_icon_id=95,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Mind Blast spell by $/1000;S1 sec., and while in Shadowform your Mind Blast also has a $s2% chance to reduce all healing done to the target by $48301s1% for $48301d.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_mind_blast_15316 = spell(
    id=15316,
    name='Improved Mind Blast',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-2501, implicit_target_a=1, apply_aura=107, misc_value=11),
        Effect(type=EffectType.DUMMY, base_points=99, implicit_target_a=1),
    ],
    spell_icon_id=95,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Mind Blast spell by $/1000;S1 sec., and while in Shadowform your Mind Blast also has a $s2% chance to reduce all healing done to the target by $48301s1% for $48301d.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_shadow_word_pain_15317 = spell(
    id=15317,
    name='Improved Shadow Word: Pain',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-21, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=234,
    notes='Priest Shadow rework (SHADOW.md (1,1)): see improved_shadow_word_pain_15275 (rank 1) for '
          'the full retune rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage of your Shadow Word: Pain spell by $s1% and reduces its mana cost by $s2%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': _masks.SWP, 'EffectSpellClassMaskB_1': _masks.SWP, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Shadow rework (SHADOW.md (1,0) / design doc §7): full retune. eff1 was ADD_PCT_MODIFIER
# SPELLMOD_THREAT (dropped) - now MOD_POWER_COST_SCHOOL_PCT (72) misc=32 (Shadow), a real mana-cost
# reduction. eff2 was a DUMMY dispel-mana-return marker (dropped, per design doc §8 "clauses
# removed") - now ADD_FLAT_MODIFIER SPELLMOD_DURATION (misc=1) scoped to SW:P|Devouring Plague
# (dword 1) and VT (dword 2), extending their duration by a flat 1/2/3 sec. r3 only: capstone eff3
# MOD_THREAT (10) misc=127 (all-school) -30% flat threat reduction (PLAN §3.1 tooltip convention).
shadow_affinity_15318 = spell(
    id=15318,
    name='Shadow Affinity',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-3, implicit_target_a=1, apply_aura=AuraType.MOD_POWER_COST_SCHOOL_PCT, misc_value=32),
        Effect(type=EffectType.APPLY_AURA, base_points=999, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.DURATION),
    ],
    spell_icon_id=178,
    notes='Priest Shadow rework (SHADOW.md (1,0)): see the block comment above for the full retune.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Shadow spells by $s1%. Increases the duration of your Shadow Word: Pain, Vampiric Touch and Devouring Plague by $/1000;s2 sec.\n\n|cFF9D9D9DCapstone Bonus: All threat generated is reduced by 30%. Does not stack with similar capstone effects.|r', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskB_1': _masks.SWP | _masks.DEVOURING_PLAGUE, 'EffectSpellClassMaskB_2': _masks.VT, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


shadow_affinity_15320 = spell(
    id=15320,
    name='Shadow Affinity',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-7, implicit_target_a=1, apply_aura=AuraType.MOD_POWER_COST_SCHOOL_PCT, misc_value=32),
        Effect(type=EffectType.APPLY_AURA, base_points=2999, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.DURATION),
        Effect(type=EffectType.APPLY_AURA, base_points=-31, implicit_target_a=1, apply_aura=AuraType.MOD_THREAT, misc_value=127),
    ],
    spell_icon_id=178,
    notes='Priest Shadow rework (SHADOW.md (1,0)): see shadow_affinity_15318 (rank 1) for the full '
          'retune rationale. Final rank only: capstone eff3 (MOD_THREAT, all-school -30%) - the '
          "tooltip's capstone clause is plain/full-color on this rank (PLAN §3.1).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Shadow spells by $s1%. Increases the duration of your Shadow Word: Pain, Vampiric Touch and Devouring Plague by $/1000;s2 sec.\n\nCapstone Bonus: All threat generated is reduced by 30%. Does not stack with similar capstone effects.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': _masks.SWP | _masks.DEVOURING_PLAGUE, 'EffectSpellClassMaskB_2': _masks.VT, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


shadow_focus_15327 = spell(
    id=15327,
    name='Shadow Focus',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=107, misc_value=16),
        Effect(type=EffectType.APPLY_AURA, base_points=-5, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=208,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your chance to hit with your Shadow spells by $s1%, and reduces the mana cost of your Shadow spells by $s2%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 109814020, 'EffectSpellClassMaskA_2': 3933258, 'EffectSpellClassMaskA_3': 8520, 'EffectSpellClassMaskB_1': 42197252, 'EffectSpellClassMaskB_2': 2150894914, 'EffectSpellClassMaskB_3': 8256, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


shadow_focus_15328 = spell(
    id=15328,
    name='Shadow Focus',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=107, misc_value=16),
        Effect(type=EffectType.APPLY_AURA, base_points=-7, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=208,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your chance to hit with your Shadow spells by $s1%, and reduces the mana cost of your Shadow spells by $s2%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 109814020, 'EffectSpellClassMaskA_2': 3933258, 'EffectSpellClassMaskA_3': 8520, 'EffectSpellClassMaskB_1': 42197252, 'EffectSpellClassMaskB_2': 2150894914, 'EffectSpellClassMaskB_3': 8256, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 3', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


shadow_weaving_15331 = spell(
    id=15331,
    name='Shadow Weaving',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=65, implicit_target_a=6, apply_aura=109, trigger_spell=15258),
    ],
    spell_icon_id=9,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow damage spells have a $s1% chance to increase the Shadow damage you deal by $15258s1% for $15258d.  Stacks up to $15258u times.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 42508304, 'EffectSpellClassMaskA_2': 525314, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


shadow_weaving_15332 = spell(
    id=15332,
    name='Shadow Weaving',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=6, apply_aura=109, trigger_spell=15258),
    ],
    spell_icon_id=9,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow damage spells have a $s1% chance to increase the Shadow damage you deal by $15258s1% for $15258d.  Stacks up to $15258u times.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 42508304, 'EffectSpellClassMaskA_2': 525314, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 3', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Shadow rework (SHADOW.md (0,0)/(5,2)): orphaned - talent 2027 (old Improved Spirit Tap)
# is fully repurposed into Insatiable Thirst at (5,2); its mechanism was folded into the merged
# Spirit Tap (0,0) instead (spirit_tap_15270/15335/15336 above). Left declared, unreferenced, per
# repo convention. Their own trigger_spell targets (improved_spirit_tap_49694, bare-int 59000
# referenced by 15338 below) become orphaned transitively - not touched.
improved_spirit_tap_15337 = spell(
    id=15337,
    name='Improved Spirit Tap',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=improved_spirit_tap_49694.id),
    ],
    spell_icon_id=152,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Mind Blast and Shadow Word: Death critical strikes have a 100% chance and your Mind Flay critical strikes have a 50% chance to increase your total Spirit by $49694s1%. For the duration, your mana will regenerate at a $49694s2% rate while casting. Lasts $49694d.', 'EffectBasePoints_2': 99, 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 65536, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_spirit_tap_15338 = spell(
    id=15338,
    name='Improved Spirit Tap',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=59000),
    ],
    spell_icon_id=152,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Mind Blast and Shadow Word: Death critical strikes have a 100% chance and your Mind Flay critical strikes have a 50% chance to increase your total Spirit by $59000s1%. For the duration, your mana will regenerate at a $59000s2% rate while casting. Lasts $49694d.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 65536, 'RangeIndex': 1, 'SpellClassSet': 6},
)


spiritual_healing_15349 = spell(
    id=15349,
    name='Spiritual Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=108, misc_value=22),
    ],
    spell_icon_id=46,
    notes="Holy rework (HOLY.md 5,2): 2/4/6/8/10% -> 3/6/10% (talent-tooltip-audit fix, WP-C).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by your healing spells by $s1%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 419700288, 'EffectSpellClassMaskA_2': 134283268, 'EffectSpellClassMaskA_3': 4, 'EffectSpellClassMaskB_1': 419700288, 'EffectSpellClassMaskB_2': 134283268, 'EffectSpellClassMaskB_3': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


spiritual_healing_15354 = spell(
    id=15354,
    name='Spiritual Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108, misc_value=22),
    ],
    spell_icon_id=46,
    notes="Holy rework (HOLY.md 5,2): 2/4/6/8/10% -> 3/6/10% (talent-tooltip-audit fix, WP-C).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by your healing spells by $s1%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 419700288, 'EffectSpellClassMaskA_2': 134283268, 'EffectSpellClassMaskA_3': 4, 'EffectSpellClassMaskB_1': 419700288, 'EffectSpellClassMaskB_2': 134283268, 'EffectSpellClassMaskB_3': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


spiritual_healing_15355 = spell(
    id=15355,
    name='Spiritual Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=108, misc_value=22),
    ],
    spell_icon_id=46,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by your healing spells by $s1%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 419700288, 'EffectSpellClassMaskA_2': 134283268, 'EffectSpellClassMaskA_3': 4, 'EffectSpellClassMaskB_1': 419700288, 'EffectSpellClassMaskB_2': 134283268, 'EffectSpellClassMaskB_3': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


spiritual_healing_15356 = spell(
    id=15356,
    name='Spiritual Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108, misc_value=22),
    ],
    spell_icon_id=46,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by your healing spells by $s1%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 419700288, 'EffectSpellClassMaskA_2': 134283268, 'EffectSpellClassMaskA_3': 4, 'EffectSpellClassMaskB_1': 419700288, 'EffectSpellClassMaskB_2': 134283268, 'EffectSpellClassMaskB_3': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


inspiration_15362 = spell(
    id=15362,
    name='Inspiration',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=21, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=15357),
    ],
    spell_icon_id=79,
    notes="Holy rework (HOLY.md 2,3): unchanged mechanically - NameSubtext stripped per PLAN "
          "sec 3.1 (talent-tooltip-audit fix, WP-C).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Reduces your target's physical damage taken by $15357s1% for $15357d after getting a critical effect from your Flash Heal, Heal, Greater Heal, Binding Heal, Penance, Prayer of Mending, Prayer of Healing, or Circle of Healing spell.", 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 87376, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


inspiration_15363 = spell(
    id=15363,
    name='Inspiration',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=21, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=15359),
    ],
    spell_icon_id=79,
    notes="Holy rework (HOLY.md 2,3): unchanged mechanically - NameSubtext stripped per PLAN "
          "sec 3.1 (talent-tooltip-audit fix, WP-C).",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Reduces your target's physical damage taken by $15359s1% for $15359d after getting a critical effect from your Flash Heal, Heal, Greater Heal, Binding Heal, Penance, Prayer of Mending, Prayer of Healing, or Circle of Healing spell.", 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 87376, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


improved_psychic_scream_15392 = spell(
    id=15392,
    name='Improved Psychic Scream',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-2001, implicit_target_a=1, apply_aura=107, misc_value=11),
    ],
    spell_icon_id=1488,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Psychic Scream spell by $/1000;s1 sec.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectItemType_1': 65536, 'EffectSpellClassMaskA_1': 65536, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_psychic_scream_15448 = spell(
    id=15448,
    name='Improved Psychic Scream',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-4001, implicit_target_a=1, apply_aura=107, misc_value=11),
    ],
    spell_icon_id=1488,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Psychic Scream spell by $/1000;s1 sec.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectItemType_1': 65536, 'EffectSpellClassMaskA_1': 65536, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_renew_17191 = spell(
    id=17191,
    name='Improved Renew',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=108, misc_value=22),
    ],
    spell_icon_id=321,
    notes='Priest Holy rework (HOLY.md 0,1): 5/10/15% -> 7/14/20% (rank 3: base_points 14->19).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by your Renew spell by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectSpellClassMaskA_1': 64, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


# Priest Shadow rework (SHADOW.md (3,2) / design doc §7): eff1 moves from a %-range modifier to a
# flat-yard ADD_FLAT_MODIFIER SPELLMOD_RANGE (same classmask, unchanged).
#
# The Corrupted Soul (200247) proc is a **Capstone Bonus**: max rank only, at a flat 10% (it was
# briefly a both-ranks 5/10% proc - user correction 2026-09-23). So only rank 2 (17323) carries
# procs_on/scripted_by, exactly like the 2-rank Holy Reach capstone (27789/27790). Both ranks
# still *describe* the capstone, with rank 1 greying it out via |cFF9D9D9D...|r, and its flat 10%
# is written into the tooltip text rather than driven by a $s2 effect - both per that precedent,
# which is why the old eff2 DUMMY proc-chance display marker is gone.
shadow_reach_17322 = spell(
    id=17322,
    name='Shadow Reach',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.RANGE),
    ],
    spell_icon_id=55,
    notes='Priest Shadow rework (SHADOW.md (3,2)): see the block comment above for the full retune.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the range of your damaging spells with a channeling or cast time by $s1 yards.\n\n|cFF9D9D9DCapstone Bonus: This does not stack with other similar effects. Dealing direct magic damage to a target further than 20 yards away from you has a 10% chance to corrupt their soul, dealing Shadow damage over 3 seconds. This effect can only occur once every 5 seconds.|r', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 109223940, 'EffectSpellClassMaskA_2': 3147010, 'EffectSpellClassMaskA_3': 8256, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


shadow_reach_17323 = spell(
    id=17323,
    name='Shadow Reach',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.RANGE),
    ],
    spell_icon_id=55,
    notes='Priest Shadow rework (SHADOW.md (3,2)): see shadow_reach_17322 (rank 1) for the full '
          'retune rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the range of your damaging spells with a channeling or cast time by $s1 yards.\n\nCapstone Bonus: This does not stack with other similar effects. Dealing direct magic damage to a target further than 20 yards away from you has a 10% chance to corrupt their soul, dealing Shadow damage over 3 seconds. This effect can only occur once every 5 seconds.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 109223940, 'EffectSpellClassMaskA_2': 3147010, 'EffectSpellClassMaskA_3': 8256, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(shadow_reach_17323, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=10, cooldown_ms=5000)
scripted_by(shadow_reach_17323, 'spell_pri_shadow_reach_capstone')


divine_fury_18530 = spell(
    id=18530,
    name='Divine Fury',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=307,
    notes='Priest Holy rework (HOLY.md 1,2): rebuilt from a cast-time SpellMod into eff1'
          'ADD_FLAT_MODIFIER SPELLMOD_CRITICAL_CHANCE +2% scoped to Holy Fire (dw1) - rank 1 '
          '(base_points=1) - and eff2 DUMMY +3% (base_points=2, marker read by '
          'Priest::ApplyDoneDamagePctMods for "direct Holy damage vs your Holy Fire DoT target").',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical strike chance of your Holy Fire spell by $s1%, and increases direct Holy damage done to targets afflicted by your Holy Fire by $s2%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': _masks.HOLY_FIRE, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_fury_18531 = spell(
    id=18531,
    name='Divine Fury',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=307,
    notes='Priest Holy rework (HOLY.md 1,2): rank 2 - crit +4% (base_points=3), damage +6% (base_points=5).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical strike chance of your Holy Fire spell by $s1%, and increases direct Holy damage done to targets afflicted by your Holy Fire by $s2%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': _masks.HOLY_FIRE, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_fury_18533 = spell(
    id=18533,
    name='Divine Fury',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
        Effect(type=EffectType.APPLY_AURA, base_points=8, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=307,
    notes='Priest Holy rework (HOLY.md 1,2): rank 3 - crit +6% (base_points=5), damage +9% (base_points=8).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical strike chance of your Holy Fire spell by $s1%, and increases direct Holy damage done to targets afflicted by your Holy Fire by $s2%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': _masks.HOLY_FIRE, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_fury_18534 = spell(
    id=18534,
    name='Divine Fury',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-401, implicit_target_a=1, apply_aura=107, misc_value=10),
    ],
    spell_icon_id=307,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the casting time of your Smite, Holy Fire, Heal and Greater Heal spells by $/1000;S1 sec.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectItemType_1': 1053824, 'EffectSpellClassMaskA_1': 1053824, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_fury_18535 = spell(
    id=18535,
    name='Divine Fury',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-501, implicit_target_a=1, apply_aura=107, misc_value=10),
    ],
    spell_icon_id=307,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the casting time of your Smite, Holy Fire, Heal and Greater Heal spells by $/1000;S1 sec.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectItemType_1': 1053824, 'EffectSpellClassMaskA_1': 1053824, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


spirit_of_redemption_20711 = spell(
    id=20711,
    name='Spirit of Redemption',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=137, misc_value=4),
    ],
    spell_icon_id=1654,
    notes='Priest Holy rework (HOLY.md 4,1): now 3 ranks - this row is rank 1 (Spirit +3%, '
          'base_points=2). The stock DUMMY effect is REMOVED (not just left inert): '
          "Unit::Kill's on-death hardcode (Unit.cpp:13787-13830, deleted by this pass per PLAN "
          '§6.8) keys on GetAuraEffectDummy(20711), so dropping the DUMMY here retires the old '
          'on-death form with zero core changes - the new capstone form (200191-200194/200226) '
          'is entirely script-driven instead (spell_pri_spirit_of_redemption on 200192). Capstone '
          'preview text added per PLAN sec 3.1 (talent-tooltip-audit fix, WP-C: was missing on '
          'this non-final rank entirely).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712190, 'BaseLevel': 30, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases total Spirit by $s1%.\n\n|cFF9D9D9DCapstone Bonus: Absorb otherwise lethal damage up to 300% of Spirit. If it prevents death, become a Spirit of Redemption for 5 sec: cannot move or attack, 50% reduced damage taken, Holy Priest heals cost no mana. Shares a 2 min cooldown with Ardent Defender and Cheat Death.|r', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_3': 512, 'SpellClassSet': 6, 'SpellLevel': 30},
)


holy_reach_27789 = spell(
    id=27789,
    name='Holy Reach',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.RANGE),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108, misc_value=SpellModOp.RADIUS),
    ],
    spell_icon_id=300,
    notes="Priest Holy rework (HOLY.md 3,0/design doc row 3,0): rank 1 - eff1 changed from the "
          "stock ADD_PCT_MODIFIER (+10% range) to ADD_FLAT_MODIFIER +3 yd (base_points=2) per the "
          "design doc's own '+3/6 yd' wording (a flat distance, not a percentage) - this is a real "
          "aura-type change, not just a value tweak. Mask replaced with Shadow Reach's own live "
          "mask (17322: dw1=109223940, "
          "dw2=3147010, dw3=8256 - Mind Blast/Mind Sear/Vampiric Touch/Mind Flay) PLUS Smite|Holy "
          "Fire on dw1, per HOLY.md's literal instruction. eff2 (SPELLMOD_RADIUS) mask gains Holy "
          "Word: Sanctify (dw3) alongside the existing Divine Hymn pulse tag (dw3=4, confirmed via "
          "divine_hymn_64844's own SpellClassMask_3=4 elsewhere in this file) - dw1 (406848000 = "
          "Prayer of Healing|Circle of Healing|Holy Nova heal, unchanged) is left untouched.",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the range of your damaging spells with a cast or channel by $s1 yds, and the radius of your Prayer of Healing, Holy Nova, Divine Hymn, Circle of Healing and Holy Word: Sanctify spells by $s2%.\n\n|cFF9D9D9DCapstone Bonus: Directly healing or damaging a target beyond 20 yds has a 20% chance to restore 2% of missing mana over 4 sec, once per 15 sec.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 110272644, 'EffectSpellClassMaskA_2': 3147010, 'EffectSpellClassMaskA_3': 8256, 'EffectSpellClassMaskB_1': 406848000, 'EffectSpellClassMaskB_3': 16777220, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


holy_reach_27790 = spell(
    id=27790,
    name='Holy Reach',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.RANGE),
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=108, misc_value=SpellModOp.RADIUS),
    ],
    spell_icon_id=300,
    notes="Priest Holy rework (HOLY.md 3,0): rank 2 - eff1 +6 yd (base_points=5, ADD_FLAT_MODIFIER, "
          "same aura-type change as rank 1). eff2 radius +20% unchanged, mask gains Holy Word: "
          "Sanctify (dw3) same as rank 1. This rank's own top-level 'SpellClassMask_2': 4194304 "
          "(Divine Hymn CHANNEL's own dw2 tag, 64843) is left as-is - a spell-wide field, not tied "
          "to either per-effect classmask - since HOLY.md never asked for it to change.",
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the range of your damaging spells with a cast or channel by $s1 yds, and the radius of your Prayer of Healing, Holy Nova, Divine Hymn, Circle of Healing and Holy Word: Sanctify spells by $s2%.\n\nCapstone Bonus: Directly healing or damaging a target beyond 20 yds has a 20% chance to restore 2% of missing mana over 4 sec, once per 15 sec.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 110272644, 'EffectSpellClassMaskA_2': 3147010, 'EffectSpellClassMaskA_3': 8256, 'EffectSpellClassMaskB_1': 406848000, 'EffectSpellClassMaskB_3': 16777220, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 4194304, 'SpellClassSet': 6},
)
procs_on(holy_reach_27790, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=20, cooldown_ms=15000)
scripted_by(holy_reach_27790, 'spell_pri_holy_reach_capstone')


blessed_recovery_27811 = spell(
    id=27811,
    name='Blessed Recovery',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=1875,
    notes='Priest Holy rework (HOLY.md 1,1): rebuilt from the old "heal % of a melee/ranged crit taken" '
          'proc into a flat "Priest healing effectiveness +3/6/9%" SpellMod (ADD_PCT_MODIFIER '
          'SPELLMOD_DAMAGE, scoped PRIEST_HEAL_MASK on all three dwords) - rank 1 (base_points=2). '
          'ProcTypeMask/ProcChance dropped: this rank no longer procs on anything itself (the capstone '
          'proc lives on rank 3, 27816, below). 27813 (the old instant-heal-over-time payout aura) is '
          'now unused - 200177/200178 replace it. Capstone preview text added per PLAN sec 3.1 '
          '(talent-tooltip-audit fix, WP-C: was missing on this non-final rank entirely).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effectiveness of your healing spells by $s1%.\n\n|cFF9D9D9DCapstone Bonus: When your Renew heals a target at or below 35% health, immediately heal them for an additional 2 ticks worth without consuming duration. Occurs once per 20 sec per target.|r', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': _masks.PRIEST_HEAL_MASK[0], 'EffectSpellClassMaskA_2': _masks.PRIEST_HEAL_MASK[1], 'EffectSpellClassMaskA_3': _masks.PRIEST_HEAL_MASK[2], 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


blessed_recovery_27815 = spell(
    id=27815,
    name='Blessed Recovery',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=1875,
    notes='Priest Holy rework (HOLY.md 1,1): rank 2, +6% (base_points=5). Capstone preview text '
          'added per PLAN sec 3.1 (talent-tooltip-audit fix, WP-C).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effectiveness of your healing spells by $s1%.\n\n|cFF9D9D9DCapstone Bonus: When your Renew heals a target at or below 35% health, immediately heal them for an additional 2 ticks worth without consuming duration. Occurs once per 20 sec per target.|r', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': _masks.PRIEST_HEAL_MASK[0], 'EffectSpellClassMaskA_2': _masks.PRIEST_HEAL_MASK[1], 'EffectSpellClassMaskA_3': _masks.PRIEST_HEAL_MASK[2], 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


blessed_recovery_27816 = spell(
    id=27816,
    name='Blessed Recovery',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=8, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=1875,
    notes='Priest Holy rework (HOLY.md 1,1): rank 3, +9% (base_points=8) plus the capstone: your Renew '
          'healing a target at or below 35% health immediately heals them for 2 more ticks worth, once '
          'per 20 sec per target (spell_pri_blessed_recovery, rewritten). procs_on gates the AuraScript '
          'to Renew/Empowered Renew-chunk periodic or direct-heal events only, per HOLY.md/design doc §5.5. '
          'Non-final ranks show the identical clause in grey as a preview (PLAN §3.1).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effectiveness of your healing spells by $s1%.\n\nCapstone Bonus: When your Renew heals a target at or below 35% health, immediately heal them for an additional 2 ticks worth without consuming duration. Occurs once per 20 sec per target.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': _masks.PRIEST_HEAL_MASK[0], 'EffectSpellClassMaskA_2': _masks.PRIEST_HEAL_MASK[1], 'EffectSpellClassMaskA_3': _masks.PRIEST_HEAL_MASK[2], 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
# Family mask: Renew (dw1 0x40) plus Empowered Renew's instant chunk 63544 (dw3 0x1000, the only spell with
# that bit), which the design doc's event table says "may in turn trigger Blessed Recovery". 63544 is a
# triggered cast (spell_pri_renew), hence PROC_ATTR_TRIGGERED_CAN_PROC. No loop: the payout heal is filtered
# out by the mask and by spell_pri_blessed_recovery's CheckProc (Renew / Empowered Renew ids only).
procs_on(blessed_recovery_27816, PROC_FLAG_DONE_PERIODIC | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS,
         family_name=6, family_mask=(_masks.RENEW, 0, 0x1000), spell_type_mask=PROC_SPELL_TYPE_HEAL,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
# The stock whole-chain row -27811 (old melee/ranged-crit-taken shape) loads before the per-rank row
# above and claims every rank, so 27816 was dropped at boot as a duplicate and the talent never
# procced; ranks 1-2 have no proc of their own (ProcTypeMask 0), so the chain row simply goes.
# The stock whole-chain script row -27811 goes too: with it AND the 27816 binding above, rank 3 gets
# two spell_pri_blessed_recovery instances (spell_script_names is a multimap) and the capstone heal
# would fire twice per proc.
remove_spell_proc(-27811)
unbind_script(-27811, 'spell_pri_blessed_recovery')
scripted_by(blessed_recovery_27816, 'spell_pri_blessed_recovery')


improved_vampiric_embrace_27839 = spell(
    id=27839,
    name='Improved Vampiric Embrace',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=32, implicit_target_a=1, apply_aura=108, misc_value=8),
    ],
    spell_icon_id=1876,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the healing received from Vampiric Embrace by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_vampiric_embrace_27840 = spell(
    id=27840,
    name='Improved Vampiric Embrace',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=66, implicit_target_a=1, apply_aura=108, misc_value=8),
    ],
    spell_icon_id=1876,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the healing received from Vampiric Embrace by $s1%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


spell_warding_27900 = spell(
    id=27900,
    name='Spell Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-3, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
    ],
    spell_icon_id=1880,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces all spell damage taken by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


spell_warding_27901 = spell(
    id=27901,
    name='Spell Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-5, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
    ],
    spell_icon_id=1880,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces all spell damage taken by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


spell_warding_27902 = spell(
    id=27902,
    name='Spell Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-7, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
    ],
    spell_icon_id=1880,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces all spell damage taken by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 3', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


spell_warding_27903 = spell(
    id=27903,
    name='Spell Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-9, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
    ],
    spell_icon_id=1880,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces all spell damage taken by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


spell_warding_27904 = spell(
    id=27904,
    name='Spell Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
    ],
    spell_icon_id=1880,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces all spell damage taken by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


blessed_resilience_33142 = spell(
    id=33142,
    name='Blessed Resilience',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=33143),
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=136, misc_value=127),
    ],
    spell_icon_id=2177,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effectiveness of your healing spells by $s2%, and critical hits made against you have a $h% chance to prevent you from being critically hit again for $33143d.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 20, 'ProcTypeMask': 664232, 'RangeIndex': 1, 'SpellClassSet': 6},
)


blessed_resilience_33145 = spell(
    id=33145,
    name='Blessed Resilience',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=33143),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=136, misc_value=127),
    ],
    spell_icon_id=2177,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effectiveness of your healing spells by $s2%, and critical hits made against you have a $h% chance to prevent you from being critically hit again for $33143d.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 40, 'ProcTypeMask': 664232, 'RangeIndex': 1, 'SpellClassSet': 6},
)


blessed_resilience_33146 = spell(
    id=33146,
    name='Blessed Resilience',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=33143),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=136, misc_value=127),
    ],
    spell_icon_id=2177,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the effectiveness of your healing spells by $s2%, and critical hits made against you have a $h% chance to prevent you from being critically hit again for $33143d.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 3', 'Name_Lang_Mask': 16712190, 'ProcChance': 60, 'ProcTypeMask': 664232, 'RangeIndex': 1, 'SpellClassSet': 6},
)


surge_of_light_33150 = spell(
    id=33150,
    name='Surge of Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=33151),
    ],
    spell_icon_id=2176,
    notes='Priest Holy rework (HOLY.md 5,0): rank 1, 10% (procs_on chance below replaces the stock '
          'ProcChance/ProcTypeMask row - direct-crit only, no periodic flags).',
    raw_overrides={'AttributesEx3': 67633152, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your direct damage and healing criticals have a 10% chance to cause your next Smite or Flash Heal spell to be instant cast and cost no mana. Stacks up to 2 times.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(surge_of_light_33150, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, hit_mask=PROC_HIT_CRITICAL, chance=10)
# Systems.md section 5 "a cast rolls once; triggered hits roll nothing": CAST phase + HitMask CRITICAL.
# The CAST proc (Spell.cpp, after HandleLaunchPhase) fires once per non-triggered cast and carries
# PROC_HIT_CRITICAL when any target's pre-rolled crit (DoAllEffectOnLaunchTarget, only for crit-capable
# direct damage / heal spells) is set - so one roll per cast that crits, never per AoE target, and never for
# triggered spells (Penance bolts, PoM bounces, Divine Hymn ticks, item procs). Same shape as druid Nature's
# Grace (-16880). No family filter: the text is "direct damage and healing criticals", any spell. No
# cooldown: the design doc rules "no runaway guard needed".
# The stock whole-chain row -33150 shadowed both per-rank rows (duplicate entry at boot) - see -27811.
remove_spell_proc(-33150)


surge_of_light_33154 = spell(
    id=33154,
    name='Surge of Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=33151),
    ],
    spell_icon_id=2176,
    notes='Priest Holy rework (HOLY.md 5,0): rank 2, 20%.',
    raw_overrides={'AttributesEx3': 67633152, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your direct damage and healing criticals have a 20% chance to cause your next Smite or Flash Heal spell to be instant cast and cost no mana. Stacks up to 2 times.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(surge_of_light_33154, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, hit_mask=PROC_HIT_CRITICAL, chance=20)
# spell_pri_surge_of_light_consume binds on Smite (585) and Flash Heal (2061) themselves (HOLY.md
# 5,0's Script column), not on these talent ranks - see the scripted_by() calls next to those two
# spells in priest_spells.py.


empowered_healing_33158 = spell(
    id=33158,
    name='Empowered Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=107, misc_value=24),
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=107, misc_value=24),
    ],
    spell_icon_id=241,
    notes="Priest Holy rework (HOLY.md 7,1): 7/15/23% (5 ranks) -> 8/16/25% (3 ranks - stored 7/15/24 "
          "per die_sides=1 convention). Rank 1's target (8%) matches the stock value already "
          '(base_points=7 unchanged); eff2 mask gains Halo (dw3).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Greater Heal, Flash Heal, Binding Heal and Halo gain an additional $s1% of your bonus healing effects.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 4096, 'EffectSpellClassMaskB_1': 2048, 'EffectSpellClassMaskB_2': 4, 'EffectSpellClassMaskB_3': _masks.HALO, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


empowered_healing_33159 = spell(
    id=33159,
    name='Empowered Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=107, misc_value=24),
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=107, misc_value=24),
    ],
    spell_icon_id=241,
    notes='Priest Holy rework (HOLY.md 7,1): rank 2, target 16% matches the stock value already '
          '(base_points=15 unchanged); eff2 mask gains Halo (dw3).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Greater Heal, Flash Heal, Binding Heal and Halo gain an additional $s1% of your bonus healing effects.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 4096, 'EffectSpellClassMaskB_1': 2048, 'EffectSpellClassMaskB_2': 4, 'EffectSpellClassMaskB_3': _masks.HALO, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


empowered_healing_33160 = spell(
    id=33160,
    name='Empowered Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=107, misc_value=24),
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=107, misc_value=24),
    ],
    spell_icon_id=241,
    notes='Priest Holy rework (HOLY.md 7,1): rank 3 (now the final kept rank), 23% -> 25% '
          '(base_points 23->24); eff2 bumped to match (was 11/12%, now the same 24 as eff1) and its '
          'mask gains Halo (dw3).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Greater Heal, Flash Heal, Binding Heal and Halo gain an additional $s1% of your bonus healing effects.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 4096, 'EffectSpellClassMaskB_1': 2048, 'EffectSpellClassMaskB_2': 4, 'EffectSpellClassMaskB_3': _masks.HALO, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


empowered_healing_33161 = spell(
    id=33161,
    name='Empowered Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=31, implicit_target_a=1, apply_aura=107, misc_value=24),
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=107, misc_value=24),
    ],
    spell_icon_id=241,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Greater Heal spell gains an additional $s1% and your Flash Heal and Binding Heal gain an additional $s2% of your bonus healing effects.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 4096, 'EffectSpellClassMaskB_1': 2048, 'EffectSpellClassMaskB_2': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


empowered_healing_33162 = spell(
    id=33162,
    name='Empowered Healing',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=39, implicit_target_a=1, apply_aura=107, misc_value=24),
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=107, misc_value=24),
    ],
    spell_icon_id=241,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Greater Heal spell gains an additional $s1% and your Flash Heal and Binding Heal gain an additional $s2% of your bonus healing effects.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 4096, 'EffectSpellClassMaskB_1': 2048, 'EffectSpellClassMaskB_2': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (3,0)): Absolution's old "reduces the
# mana cost of your dispel spells" SpellMod is cut entirely (its dispel-cost niche was rolled into
# the baseline Dispel Magic change) and replaced by a single SPELL_AURA_DUMMY carrying the tuned
# crit percentage. spell_pri_absolution (registered on Dispel Magic 527, and on Mass Dispel's two
# effects 32375/32592 - the friendly and hostile purge halves) reads it through the marker-aura-by-
# icon idiom - GetDummyAuraEffect(SPELLFAMILY_PRIEST, 2212, EFFECT_0),
# icon 2212 (Spell_Holy_Absolution) being unique to these three rows inside the priest family - and
# casts absolution_buff_200153 with the amount as BP0, on its own 30 s cooldown.
_ABSOLUTION_NOTE = (
    'Discipline rework (3,0): dispel-cost SpellMod replaced by a DUMMY marker (8/16/25) read by '
    'spell_pri_absolution, which grants absolution_buff_200153 on a successful magic dispel.'
)


absolution_33167 = spell(
    id=33167,
    name='Absolution',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=7, implicit_target_a=1),
    ],
    spell_icon_id=2212,
    notes=_ABSOLUTION_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Dispelling or purging a magic effect grants Absolution, increasing your spell critical strike chance by 8% for 10 sec.  Cannot occur more than once every 30 sec.', 'EffectChainAmplitude_1': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


absolution_33171 = spell(
    id=33171,
    name='Absolution',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=15, implicit_target_a=1),
    ],
    spell_icon_id=2212,
    notes=_ABSOLUTION_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Dispelling or purging a magic effect grants Absolution, increasing your spell critical strike chance by 16% for 10 sec.  Cannot occur more than once every 30 sec.', 'EffectChainAmplitude_1': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


absolution_33172 = spell(
    id=33172,
    name='Absolution',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=-1,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=24, implicit_target_a=1),
    ],
    spell_icon_id=2212,
    notes=_ABSOLUTION_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Dispelling or purging a magic effect grants Absolution, increasing your spell critical strike chance by 25% for 10 sec.  Cannot occur more than once every 30 sec.', 'EffectChainAmplitude_1': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (5,0)): the stock Mass Dispel
# cast-time SpellMod (eff1, SPELLMOD_CASTING_TIME scoped to the Mass Dispel bit) is cut - the spec
# drops that clause - so eff1 is empty on rank 1 and becomes the capstone DUMMY marker on rank 2.
# eff2/eff3 (SPELL_AURA_MOD_DAMAGE_PERCENT_DONE misc 126, SPELL_AURA_MOD_HEALING_DONE_PERCENT misc
# 127) deliberately keep their exact stock slots and amounts (+2/4%); their leftover stock
# EffectSpellClassMaskB_*/C_* bytes are kept untouched too - AC reads neither aura through a
# classmask (both are school-mask-only paths in Unit::SpellPctDamageModsDone /
# Unit::SpellHealingPctDone), so they are inert. Only eff1's own EffectSpellClassMaskA_2 (the Mass
# Dispel bit) is cleared, along with the effect it scoped. The rank-2 marker is read by icon 2210
# (unique to Focused Power inside the priest family) from Priest::ApplySpellTakenCritChanceMods.
_FOCUSED_POWER_NOTE = (
    'Discipline rework (5,0): Mass Dispel cast-time clause removed (eff1 + its classmask cleared); '
    '+2/4% damage and healing kept in their stock slots; rank 2 eff1 is now the Prayer of Healing '
    'crit capstone marker.'
)


focused_power_33186 = spell(
    id=33186,
    name='Focused Power',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT, misc_value=127),
    ],
    spell_icon_id=2210,
    notes=_FOCUSED_POWER_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases damage and healing done by your spells by 2%.\n\n|cFF9D9D9DCapstone Bonus: Your Prayer of Healing has a 25% increased critical strike chance on targets affected by your Power Word: Shield, Greater Power Word: Shield, or Weakened Soul.|r', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': 8320, 'EffectSpellClassMaskB_2': 128, 'EffectSpellClassMaskC_2': 128, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


focused_power_33190 = spell(
    id=33190,
    name='Focused Power',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=0, implicit_target_a=1),
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT, misc_value=127),
    ],
    spell_icon_id=2210,
    notes=_FOCUSED_POWER_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases damage and healing done by your spells by 4%.\n\nCapstone Bonus: Your Prayer of Healing has a 25% increased critical strike chance on targets affected by your Power Word: Shield, Greater Power Word: Shield, or Weakened Soul.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': 8320, 'EffectSpellClassMaskB_2': 128, 'EffectSpellClassMaskC_2': 128, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Shadow rework (SHADOW.md (9,1), MOVED from (7,2) / design doc §7): eff1 (PROC_TRIGGER_SPELL
# -> the stock 33196-33198 spell-hit-chance debuff) removed - ProcTypeMask=0 disables the stock
# auto-proc entirely. eff3 (letter C, unchanged slot) retuned 5/10/15% -> 8/16/25% (stored 7/15/24).
misery_33191 = spell(
    id=33191,
    name='Misery',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=108, misc_value=24),
    ],
    spell_icon_id=2211,
    notes='Priest Shadow rework (SHADOW.md (9,1)): see the block comment above for the full retune.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the spell damage scaling of your Mind Blast, Mind Flay and Vampiric Touch spells by $s3%.', 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskC_1': 8396800, 'EffectSpellClassMaskC_2': 524288, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 0, 'RangeIndex': 1, 'SpellClassSet': 6},
)


misery_33192 = spell(
    id=33192,
    name='Misery',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=108, misc_value=24),
    ],
    spell_icon_id=2211,
    notes='Priest Shadow rework (SHADOW.md (9,1)): see misery_33191 (rank 1) for the full retune '
          'rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the spell damage scaling of your Mind Blast, Mind Flay and Vampiric Touch spells by $s3%.', 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskC_1': 8396800, 'EffectSpellClassMaskC_2': 524288, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 0, 'RangeIndex': 1, 'SpellClassSet': 6},
)


misery_33193 = spell(
    id=33193,
    name='Misery',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=108, misc_value=24),
    ],
    spell_icon_id=2211,
    notes='Priest Shadow rework (SHADOW.md (9,1)): see misery_33191 (rank 1) for the full retune '
          'rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the spell damage scaling of your Mind Blast, Mind Flay and Vampiric Touch spells by $s3%.', 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskC_1': 8396800, 'EffectSpellClassMaskC_2': 524288, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 0, 'RangeIndex': 1, 'SpellClassSet': 6},
)
# misery_33196/33197/33198 (the old PROC_TRIGGER_SPELL targets) are now orphaned. Left declared,
# unreferenced, per repo convention (don't delete pulled data).
# Stock spell_gen_proc_on_victim (-33191) cast eff1's PROC_TRIGGER_SPELL trigger on the victim. With
# eff1 removed its handler has no effect to bind to and only logged a boot warning per rank.
unbind_script(-misery_33191.id, 'spell_gen_proc_on_victim')


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (4,0)): reflected fraction retuned
# 22/45% -> 25/50% (stored 24/49, live-minus-1 per PLAN §3.5). The shape is unchanged - still the
# stock DUMMY/OVERRIDE_CLASS_SCRIPTS-style marker spell_pri_power_word_shield_aura's ReflectDamage
# path reads - which is also what makes it cover Greater Power Word: Shield (200155) for free, since
# that spell is bound to the same aura script. 33619 (the reflected-damage spell) already carries
# SPELL_ATTR1_NO_THREAT, so "causes no threat" needs no data change.
_REFLECTIVE_SHIELD_NOTE = 'Discipline rework (4,0): reflected fraction 22/45% -> 25/50%.'


reflective_shield_33201 = spell(
    id=33201,
    name='Reflective Shield',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=5065),
    ],
    spell_icon_id=566,
    notes=_REFLECTIVE_SHIELD_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Causes 25% of the damage you absorb with Power Word: Shield to reflect back at the attacker.  Calculated on the post-Mastery absorb value.  This damage causes no threat.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


reflective_shield_33202 = spell(
    id=33202,
    name='Reflective Shield',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=49, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=5064),
    ],
    spell_icon_id=566,
    notes=_REFLECTIVE_SHIELD_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Causes 50% of the damage you absorb with Power Word: Shield to reflect back at the attacker.  Calculated on the post-Mastery absorb value.  This damage causes no threat.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


focused_mind_33213 = spell(
    id=33213,
    name='Focused Mind',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-6, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=2014,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Mind Blast, Mind Control, Mind Flay and Mind Sear spells by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 139264, 'EffectSpellClassMaskA_2': 1048576, 'EffectSpellClassMaskA_3': 64, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


focused_mind_33214 = spell(
    id=33214,
    name='Focused Mind',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=2014,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Mind Blast, Mind Control, Mind Flay and Mind Sear spells by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 139264, 'EffectSpellClassMaskA_2': 1048576, 'EffectSpellClassMaskA_3': 64, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


focused_mind_33215 = spell(
    id=33215,
    name='Focused Mind',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-16, implicit_target_a=1, apply_aura=108, misc_value=14),
    ],
    spell_icon_id=2014,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Mind Blast, Mind Control, Mind Flay and Mind Sear spells by $s1%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 139264, 'EffectSpellClassMaskA_2': 1048576, 'EffectSpellClassMaskA_3': 64, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 3', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Shadow rework (SHADOW.md (6,2) / design doc §7): now 3 ranks (33224/33225 orphaned).
# eff2 (letter B, unchanged slot) retuned 20/40/60% -> 30/60/100% crit-damage bonus.
shadow_power_33221 = spell(
    id=33221,
    name='Shadow Power',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2179,
    notes='Priest Shadow rework (SHADOW.md (6,2)): see the block comment above for the full retune. warlock-rework AFFLICTION §4.8 (A1/A2, server-wide): crit-damage SpellMod (eff2/letter B) zeroed, mask cleared; linked to hidden passive 200689 (165%). Tooltip fixed: the old $s2% substitution was the raw SpellMod value, not the true 165/180/200%.',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your spell critical strikes now deal 165% damage. This does not stack with other similar effects.\n\n|cFF9D9D9DCapstone Bonus: Your Shadow and Holy periodic damage effects have a 30% chance to make the target vulnerable to your power, increasing their Magic damage taken from you by 8% for 4 seconds.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
linked_spell(shadow_power_33221.id, 200689, type=2)


shadow_power_33222 = spell(
    id=33222,
    name='Shadow Power',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2179,
    notes='Priest Shadow rework (SHADOW.md (6,2)): see shadow_power_33221 (rank 1) for the full '
          'retune rationale. warlock-rework AFFLICTION §4.8 (A1/A2): linked to hidden passive 200690 (180%).',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your spell critical strikes now deal 180% damage. This does not stack with other similar effects.\n\n|cFF9D9D9DCapstone Bonus: Your Shadow and Holy periodic damage effects have a 30% chance to make the target vulnerable to your power, increasing their Magic damage taken from you by 8% for 4 seconds.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
linked_spell(shadow_power_33222.id, 200690, type=2)


shadow_power_33223 = spell(
    id=33223,
    name='Shadow Power',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200259),
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2179,
    notes='Priest Shadow rework (SHADOW.md (6,2)): final rank only - new eff1 PROC_TRIGGER_SPELL '
          '(letter A) -> Vulnerability (200259, declared later in this file), driven by the '
          'procs_on() call below (chance=30, PROC_FLAG_DONE_PERIODIC, school_mask=Holy|Shadow). '
          'The +8% itself is applied in Priest::ApplyDoneDamagePctMods (WP-B), caster-specific. '
          'warlock-rework AFFLICTION §4.8 (A1/A2): eff2/letter B crit-damage SpellMod zeroed, linked to hidden passive 200691 (199.5%).',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your spell critical strikes now deal 200% damage. This does not stack with other similar effects.\n\nCapstone Bonus: Your Shadow and Holy periodic damage effects have a 30% chance to make the target vulnerable to your power, increasing their Magic damage taken from you by 8% for 4 seconds.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
linked_spell(shadow_power_33223.id, 200691, type=2)
procs_on(shadow_power_33223, PROC_FLAG_DONE_PERIODIC, school_mask=School.HOLY | School.SHADOW,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=30)
# shadow_power_33224/33225 (old ranks 4/5) are now orphaned - Shadow Power is a 3-rank talent in
# this tree (SHADOW.md (6,2)). Left declared, unreferenced.


shadow_power_33224 = spell(
    id=33224,
    name='Shadow Power',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=79, implicit_target_a=1, apply_aura=108, misc_value=15),
    ],
    spell_icon_id=2179,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical strike damage bonus of your Mind Blast, Mind Flay, and Shadow Word: Death spells by $s2%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 8192, 'EffectSpellClassMaskA_2': 2, 'EffectSpellClassMaskB_1': 8396800, 'EffectSpellClassMaskB_2': 2, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


shadow_power_33225 = spell(
    id=33225,
    name='Shadow Power',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=108, misc_value=15),
    ],
    spell_icon_id=2179,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical strike damage bonus of your Mind Blast, Mind Flay, and Shadow Word: Death spells by $s2%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 8192, 'EffectSpellClassMaskA_2': 2, 'EffectSpellClassMaskB_1': 8396800, 'EffectSpellClassMaskB_2': 2, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


mind_melt_33371 = spell(
    id=33371,
    name='Mind Melt',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=107, misc_value=7),
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=107, misc_value=7),
    ],
    spell_icon_id=3139,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical strike chance of your Mind Blast, Mind Flay and Mind Sear spells by $s1%, and increases the periodic critical strike chance of your Vampiric Touch, Devouring Plague and Shadow Word: Pain spells by $s2%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 8396800, 'EffectSpellClassMaskA_2': 524288, 'EffectSpellClassMaskB_1': 33587200, 'EffectSpellClassMaskB_2': 1024, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


holy_concentration_34753 = spell(
    id=34753,
    name='Holy Concentration',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200199),
        Effect(type=EffectType.APPLY_AURA, base_points=32, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=-16, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=2169,
    notes='Priest Holy rework (HOLY.md 6,0): reworked - eff1 now triggers the new 200199 Spirit buff '
          '(replacing the old mana-regen buff 34754); procs_on below adds Holy Fire/Smite crits to '
          'the trigger list (stock only covered heal crits). New eff2 DUMMY 33% (base_points=32) - '
          'the Renew-extension chance read by spell_pri_holy_concentration_extend. '
          'New eff3: -15% mana cost of the Holy Words (Serenity, Sanctify, Chastise; SPELLMOD_COST, '
          'base_points=-16, mask C_3 = HW_SERENITY | HW_SANCTIFY | HW_CHASTISE) (2026-11-01, DPS '
          'balance pass 1031 round R4 revision, user ruling: "Holy Concentration instead reduces the '
          'mana cost of the Holy Words by 15/30/45%"). Replaces the first R4 draft\'s all-heals cut; '
          'the heal cost cut moved to baseline Prayer of Healing (priest_spells.py).',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Spirit is increased by $200199s1% for $200199d after a critical heal with Flash Heal, Greater Heal or Binding Heal, or a critical hit with Holy Fire or Smite. Greater Heal, Flash Heal, Binding Heal and Circle of Healing have a $s2% chance to extend your Renew on all nearby party and raid members by 3 sec, to a maximum of 6 additional sec. Reduces the mana cost of your Holy Words by $s3%.\n\n|cFF9D9D9DCapstone Bonus: Casting a Holy Word allows $200227s1% of your mana regeneration to continue while casting for $200227d.|r', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskC_3': _masks.HW_SERENITY | _masks.HW_SANCTIFY | _masks.HW_CHASTISE, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6, 'SpellLevel': 1, 'SpellPriority': 50},
)
procs_on(holy_concentration_34753, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, hit_mask=PROC_HIT_CRITICAL, family_name=6,
         family_mask=(_masks.FLASH_HEAL | _masks.GREATER_HEAL | _masks.SMITE | _masks.HOLY_FIRE, _masks.BINDING_HEAL, 0),
         chance=100)
# CAST phase + HitMask CRITICAL, no triggered procs: once per cast that crits (a Binding Heal critting both
# targets rolls once), per Systems.md section 5 - see the Surge of Light rows for how the CAST crit works.
# The stock whole-chain row -34753 shadowed all three per-rank rows (duplicate entry at boot) - see -27811.
remove_spell_proc(-34753)
# spell_pri_holy_concentration_extend binds on Greater Heal (2060), Flash Heal (2061), Binding
# Heal (32546) and Circle of Healing (34861) themselves (HOLY.md 6,0's Script column: AfterCast on
# each), not on this talent rank - see the scripted_by() calls next to those four spells in
# priest_spells.py.


holy_concentration_34859 = spell(
    id=34859,
    name='Holy Concentration',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200200),
        Effect(type=EffectType.APPLY_AURA, base_points=65, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=-31, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=2169,
    notes='Priest Holy rework (HOLY.md 6,0): rank 2 - triggers 200200 (20% Spirit); Renew-extension '
          'chance 66% (base_points=65). '
          'New eff3: -30% mana cost of the Holy Words (Serenity, Sanctify, Chastise; SPELLMOD_COST, '
          'base_points=-31, mask C_3 = HW_SERENITY | HW_SANCTIFY | HW_CHASTISE) (2026-11-01, DPS '
          'balance pass 1031 round R4 revision, user ruling: "Holy Concentration instead reduces the '
          'mana cost of the Holy Words by 15/30/45%"). Replaces the first R4 draft\'s all-heals cut; '
          'the heal cost cut moved to baseline Prayer of Healing (priest_spells.py).',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Spirit is increased by $200200s1% for $200200d after a critical heal with Flash Heal, Greater Heal or Binding Heal, or a critical hit with Holy Fire or Smite. Greater Heal, Flash Heal, Binding Heal and Circle of Healing have a $s2% chance to extend your Renew on all nearby party and raid members by 3 sec, to a maximum of 6 additional sec. Reduces the mana cost of your Holy Words by $s3%.\n\n|cFF9D9D9DCapstone Bonus: Casting a Holy Word allows $200227s1% of your mana regeneration to continue while casting for $200227d.|r', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskC_3': _masks.HW_SERENITY | _masks.HW_SANCTIFY | _masks.HW_CHASTISE, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 131072, 'SpellClassSet': 6, 'SpellLevel': 1, 'SpellPriority': 50},
)
procs_on(holy_concentration_34859, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, hit_mask=PROC_HIT_CRITICAL, family_name=6,
         family_mask=(_masks.FLASH_HEAL | _masks.GREATER_HEAL | _masks.SMITE | _masks.HOLY_FIRE, _masks.BINDING_HEAL, 0),
         chance=100)


holy_concentration_34860 = spell(
    id=34860,
    name='Holy Concentration',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200201),
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=-46, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=2169,
    notes='Priest Holy rework (HOLY.md 6,0): rank 3 - triggers 200201 (30% Spirit); Renew-extension '
          'chance 100% (base_points=99). '
          'New eff3: -45% mana cost of the Holy Words (Serenity, Sanctify, Chastise; SPELLMOD_COST, '
          'base_points=-46, mask C_3 = HW_SERENITY | HW_SANCTIFY | HW_CHASTISE) (2026-11-01, DPS '
          'balance pass 1031 round R4 revision, user ruling: "Holy Concentration instead reduces the '
          'mana cost of the Holy Words by 15/30/45%"). Replaces the first R4 draft\'s all-heals cut; '
          'the heal cost cut moved to baseline Prayer of Healing (priest_spells.py).',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Spirit is increased by $200201s1% for $200201d after a critical heal with Flash Heal, Greater Heal or Binding Heal, or a critical hit with Holy Fire or Smite. Greater Heal, Flash Heal, Binding Heal and Circle of Healing have a $s2% chance to extend your Renew on all nearby party and raid members by 3 sec, to a maximum of 6 additional sec. Reduces the mana cost of your Holy Words by $s3%.\n\nCapstone Bonus: Casting a Holy Word allows $200227s1% of your mana regeneration to continue while casting for $200227d.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskC_3': _masks.HW_SERENITY | _masks.HW_SANCTIFY | _masks.HW_CHASTISE, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_2': 131072, 'SpellClassSet': 6, 'SpellLevel': 1, 'SpellPriority': 50},
)
procs_on(holy_concentration_34860, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, hit_mask=PROC_HIT_CRITICAL, family_name=6,
         family_mask=(_masks.FLASH_HEAL | _masks.GREATER_HEAL | _masks.SMITE | _masks.HOLY_FIRE, _masks.BINDING_HEAL, 0),
         chance=100)


# Holy Concentration capstone (DPS balance pass 1031, user ruling 2026-11-01): "Casting a Holy Word
# allows 100% of your mana regeneration to continue while casting for 10 sec." (20 sec since round R4.)
# Rank 3's own spell_proc row is taken by the crit-heal Spirit proc above, so the Holy Word proc lives on a hidden
# passive carrier (200228) that rank 3 grants through a type-2 (aura) spell_linked_spell row - the
# shadow_power_33221 -> 200689 pattern. The carrier procs on the CAST phase of Serenity (200197),
# Sanctify (200198) and Chastise (200223): Spell::_cast fires PROC_SPELL_PHASE_CAST for every
# non-triggered spell with no action target and flags from DmgClass alone (all three are
# DefenseType 1 = MAGIC), so the ground-targeted Sanctify procs it like the other two - no script.
holy_concentration_capstone_200228 = spell(
    id=200228,
    name='Holy Concentration',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200227),
    ],
    spell_icon_id=2169,
    notes='Holy Concentration capstone carrier (2026-11-01): hidden passive, linked (type=2) from rank '
          '3 (34860); procs 200227 on casting any Holy Word.',
    raw_overrides={'EquippedItemClass': -1, 'SpellClassSet': 6, 'EffectChainAmplitude_1': 1.0, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_Mask': 16712190, 'ProcChance': 101},
)
linked_spell(holy_concentration_34860.id, holy_concentration_capstone_200228.id, type=2,
             comment='Holy Concentration rank 3 -> capstone carrier 200228 (Holy Word mana regen)')
procs_on(holy_concentration_capstone_200228, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, family_name=6,
         family_mask=(0, 0, _masks.HW_SERENITY | _masks.HW_SANCTIFY | _masks.HW_CHASTISE), chance=100)


# The capstone buff: SPELL_AURA_MOD_MANA_REGEN_INTERRUPT (134) at 100% (flat percent, base_points 99,
# no potency) for 20 sec (10 sec until round R4). Player::UpdateManaRegen (StatSystem.cpp) sums every aura
# 134 and caps the total at 100, so it never double-dips with Meditation or Spirit Tap. Visible, number-free
# aura text.
holy_concentration_regen_200227 = spell(
    id=200227,
    name='Holy Concentration',
    school=School.HOLY,
    duration_ms=20000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.MOD_MANA_REGEN_INTERRUPT),
    ],
    spell_icon_id=2169,
    notes='Holy Concentration capstone buff (2026-11-01): 100% mana regen while casting, 10 sec, '
          'triggered by 200228 on a Holy Word cast. duration_ms 10000 -> 20000 (2026-11-01, DPS balance '
          'pass 1031 round R4, user ruling: "increase the duration of their mana regen talent from Holy '
          'Words to probably 20 seconds"); the talent tooltips read $200227d and follow.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Allows $s1% of your mana regeneration to continue while casting.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Mana regeneration continues while casting.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (5,2)): Enlightenment now grants all
# three of the spec's stats at 1/2/3% - Spirit (eff1, MOD_TOTAL_STAT_PERCENTAGE misc 4), generalized
# haste (eff2, SPELL_AURA_MELEE_SLOW 193 = cast + ranged + melee in one effect, replacing the stock
# cast-only aura 65, per PLAN §1), and Intellect (eff3, MOD_TOTAL_STAT_PERCENTAGE misc 3, filling
# the previously-empty slot). NOTE the stock rows stored 1/3/5, i.e. live 2/4/6% (base_points is
# live-minus-1, PLAN §3.5) - DISC.md's table describes them as "1/2/3", which is the DESIGN DOC's
# number, not the stored one, so this is a real retune of Spirit/haste from 2/4/6% down to the
# spec's 1/2/3%, not a no-op. The stock EffectSpellClassMask* bytes are dropped: none of these
# three auras is a SpellMod, so AC never consults a classmask for them. The stock
# EffectBasePoints_3/EffectDieSides_3 raw_overrides are dropped too - raw_overrides is applied AFTER
# the effects list, so leaving them would clobber the new eff3.
_ENLIGHTENMENT_NOTE = (
    'Discipline rework (5,2): Spirit + generalized haste (aura 193) + Intellect, all 1/2/3% per '
    'the design doc (stock was 2/4/6% Spirit and cast-only haste).'
)


enlightenment_34908 = spell(
    id=34908,
    name='Enlightenment',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=3),
    ],
    spell_icon_id=2121,
    notes=_ENLIGHTENMENT_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your total Spirit, Intellect and spell, ranged and melee haste by 1%.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


enlightenment_34909 = spell(
    id=34909,
    name='Enlightenment',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=3),
    ],
    spell_icon_id=2121,
    notes=_ENLIGHTENMENT_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your total Spirit, Intellect and spell, ranged and melee haste by 2%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


enlightenment_34910 = spell(
    id=34910,
    name='Enlightenment',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=3),
    ],
    spell_icon_id=2121,
    notes=_ENLIGHTENMENT_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your total Spirit, Intellect and spell, ranged and melee haste by 3%.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (7,2)): the single SPELLMOD_COOLDOWN
# effect keeps its stock dword-2 scope (EffectSpellClassMaskA_2 = 1887436800 = Inner Focus | Power
# Infusion | Pain Suppression | Penance) and gains a dword-3 one for the three custom spells the
# spec adds to the list - Leap of Faith (200137), Power Word: Barrier (200132) and Spirit Shell
# (200166), whose family bits are named in _masks.py per PLAN §4.4. The stock
# EffectSpellClassMaskB_1 = 576 is dropped: it scoped an effect 2 this spell does not have.
# Rank 2 also carries the capstone text; the capstone itself is pure C++
# (spell_pri_aspiration_power_infusion on 10060 - no new spell, PLAN §1).
_ASPIRATION_NOTE = (
    'Discipline rework (7,2): cooldown SpellMod extended with the Leap of Faith / Power Word: '
    'Barrier / Spirit Shell dword-3 bits; stray effect-2 classmask dropped; rank 2 carries the '
    'Power Infusion capstone line.'
)
_ASPIRATION_MASK_3 = _masks.LEAP_OF_FAITH | _masks.PW_BARRIER | _masks.SPIRIT_SHELL


aspiration_47507 = spell(
    id=47507,
    name='Aspiration',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
    ],
    spell_icon_id=2821,
    notes=_ASPIRATION_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Inner Focus, Power Infusion, Pain Suppression, Leap of Faith, Power Word: Barrier, Spirit Shell and Penance spells by 10%.\n\n|cFF9D9D9DCapstone Bonus: Casting Power Infusion on an ally also applies Power Infusion to you.|r', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_2': 1887436800, 'EffectSpellClassMaskA_3': _ASPIRATION_MASK_3, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


aspiration_47508 = spell(
    id=47508,
    name='Aspiration',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-21, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
    ],
    spell_icon_id=2821,
    notes=_ASPIRATION_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Inner Focus, Power Infusion, Pain Suppression, Leap of Faith, Power Word: Barrier, Spirit Shell and Penance spells by 20%.\n\nCapstone Bonus: Casting Power Infusion on an ally also applies Power Infusion to you.', 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_2': 1887436800, 'EffectSpellClassMaskA_3': _ASPIRATION_MASK_3, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (8,0)): trimmed to 2 ranks (47515 is
# orphaned by priest_talents.py and left as untouched pulled data) and retuned 10/20/30% -> 15/30%.
# Rank 2 gains a second DUMMY as the Mastery capstone marker; spell_pri_divine_aegis reads the
# rank amount from EFFECT_0 and the capstone from rank 2's own aura. The absorb spell 47753's
# duration drops 12 s -> 6 s (see its own row below), which is what the tooltips quote.
_DIVINE_AEGIS_NOTE = (
    'Discipline rework (8,0): 2 ranks at 15/30% (47515 orphaned); rank 2 eff2 is the Mastery '
    'capstone marker. Overheal/single-target/cap math lives in spell_pri_divine_aegis.'
)


divine_aegis_47509 = spell(
    id=47509,
    name='Divine Aegis',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=14, implicit_target_a=1),
    ],
    spell_icon_id=2820,
    notes=_DIVINE_AEGIS_NOTE,
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Your critical Holy healing spells create a protective barrier absorbing damage up to 15% of the healed amount for $47753d.  Divine Aegis is doubled for single target heals.  Overhealing generates 75% less shielding, and the absorb is limited to 30% of the target's maximum health.\n\n|cFF9D9D9DCapstone Bonus: Your Divine Aegis absorption is additionally increased by your Mastery. This bonus is multiplicative and applies after all other modifiers.|r", 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_aegis_47511 = spell(
    id=47511,
    name='Divine Aegis',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=29, implicit_target_a=1),
        ApplyAura(AuraType.DUMMY, base_points=0, implicit_target_a=1),
    ],
    spell_icon_id=2820,
    notes=_DIVINE_AEGIS_NOTE,
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Your critical Holy healing spells create a protective barrier absorbing damage up to 30% of the healed amount for $47753d.  Divine Aegis is doubled for single target heals.  Overhealing generates 75% less shielding, and the absorb is limited to 30% of the target's maximum health.\n\nCapstone Bonus: Your Divine Aegis absorption is additionally increased by your Mastery. This bonus is multiplicative and applies after all other modifiers.", 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_aegis_47515 = spell(
    id=47515,
    name='Divine Aegis',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2820,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Critical heals create a protective shield on the target, absorbing $s1% of the amount healed. Lasts $47753d.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 3', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 17408, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (8,2)): Grace becomes 3 ranks at
# 33/66/100% chance for a 1/2/3%-per-stack buff, and Power Word: Shield joins Flash Heal / Greater
# Heal / Penance as a trigger. Because each rank now grants a DIFFERENT buff strength, each rank
# triggers its own buff spell: r1 -> grace_buff_200164 (1%), r2 -> grace_buff_200165 (2%), r3
# (grace_200163, below) -> the stock 47930 (3%). The per-rank chance is carried by each row's own
# DBC ProcChance and read back through the spell_proc row's Chance=0 fallback in
# SpellMgr::LoadSpellProcs - see the -14531 comment for why the r1/r2 proc row has to be the
# negative whole-chain form. Forward references to 200164/200165 are written as bare ints because
# those rows are declared further down this same file (the "declared earlier in this file" rule
# only applies within a file - see source/classes/README.md).
_GRACE_RANK_NOTE = (
    'Discipline rework (8,2): 3 ranks at 33/66/100% chance, Power Word: Shield added to the '
    'trigger mask, and each rank now triggers its own 1/2/3%-per-stack buff spell. Capstone clause added to every '
    'rank text (2026-11-15, balance round 3 on the Normal-tier kits, user ruling: "Your Penance heals also shield the '
    'target for 30% of the amount healed, stacking"): only rank 3 (grace_200163) has the effect, spell_pri_grace_capstone '
    '(spell_priest_disc.cpp) reads it off that rank spell id and the shield is penance_shield_200169.'
)
_GRACE_TRIGGER_MASK = (_masks.PWS | _masks.FLASH_HEAL | _masks.GREATER_HEAL, _masks.PENANCE_HEAL_BOLT, 0)


grace_47516 = spell(
    id=47516,
    name='Grace',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=21, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200164),
    ],
    spell_icon_id=2819,
    notes=_GRACE_RANK_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'CumulativeAura': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Flash Heal, Greater Heal, Penance and Power Word: Shield have a 33% chance to bless the target with Grace, increasing all healing received from you by 1%.  Stacks up to 3 times.  Lasts 12 sec.\n\n|cFF9D9D9DCapstone Bonus: Your Penance heals also shield the target for 30% of the amount healed, stacking.|r', 'EffectBasePoints_2': -1, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectSpellClassMaskA_1': _GRACE_TRIGGER_MASK[0], 'EffectSpellClassMaskA_2': _GRACE_TRIGGER_MASK[1], 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 33, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)


grace_47517 = spell(
    id=47517,
    name='Grace',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=21, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200165),
    ],
    spell_icon_id=2819,
    notes=_GRACE_RANK_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'CumulativeAura': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Flash Heal, Greater Heal, Penance and Power Word: Shield have a 66% chance to bless the target with Grace, increasing all healing received from you by 2%.  Stacks up to 3 times.  Lasts 12 sec.\n\n|cFF9D9D9DCapstone Bonus: Your Penance heals also shield the target for 30% of the amount healed, stacking.|r', 'EffectBasePoints_2': -1, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectSpellClassMaskA_1': _GRACE_TRIGGER_MASK[0], 'EffectSpellClassMaskA_2': _GRACE_TRIGGER_MASK[1], 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 66, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)
# Ranks 1-2 share one whole-chain spell_proc row (see the -14531 comment): Chance is left at 0 so
# LoadSpellProcs falls back to each rank's own DBC ProcChance (33 / 66). AttributesMask 2 =
# PROC_ATTR_TRIGGERED_CAN_PROC, kept from the stock row - Penance's heal bolts are triggered casts
# and would otherwise never proc Grace. Rank 3 (200163) is in this chain too: the talent rank chain
# (Talent.dbc, SpellMgr::LoadSpellTalentRanks) links 47516 -> 47517 -> 200163, so this row covers
# it as well and its DBC ProcChance 100 applies. A positive 200163 row would be dropped at boot as
# a duplicate, so it has none.
procs_on(-47516, proc_flags=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=6,
         family_mask=_GRACE_TRIGGER_MASK, spell_phase_mask=PROC_SPELL_PHASE_HIT,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=0)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (7,1)). eff2 is the "chance to
# energize your shielded target" roll - the spec makes that clause unconditional, so every rank
# stores 100%. eff1 carries the self-mana share in TENTHS of a percent (script tier 2, PLAN "Script
# numbers"): spell_pri_power_word_shield::HandleRapture (spell_priest.cpp) reads the rank aura's
# EFFECT_0 amount / 10 as the percent of max mana returned - tenths because 3.5% is not an integer.
# 2026-11-01 (DPS balance pass 1031, user ruling "double Rapture's mana return"): 1/1.75/2.5% ->
# 2/3.5/5% (amount 20/35/50; was hardcoded in C++ as GetRaptureSelfManaPct, eff1 was a stock
# leftover marker). Round R4 revision (same day, user ruling): halved back to 1/1.8/2.5% (amount
# 10/18/25). Rank 2 was 1.75% before the doubling; 17.5 tenths is not an integer, so it rounds to
# 1.8% rather than changing the C++ divisor (a data deploy without a rebuild would then pay 10x).
# The target's 1% mana / 8 rage / 16 energy and the 5 s ICD stay engine-side.
_RAPTURE_NOTE = (
    'Discipline rework (7,1): target-energize chance raised to 100% on every rank (the spec drops '
    'the roll). eff1 = self-mana in tenths of a percent, read by HandleRapture (spell_priest.cpp): '
    '2026-11-01 doubled 1/1.75/2.5% -> 2/3.5/5% (amount 20/35/50, DPS balance pass 1031, user '
    'ruling), then halved back to 1/1.8/2.5% (amount 10/18/25; 1.75% rounds to 1.8% in tenths) '
    '(2026-11-01, DPS balance pass 1031 round R4 revision, user ruling: revert the Rapture '
    'doubling, keep it data-driven). The 1% / 8 rage / 16 energy target values and the 5 s ICD '
    'are engine-side.'
)


rapture_47535 = spell(
    id=47535,
    name='Rapture',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2894,
    notes=_RAPTURE_NOTE,
    raw_overrides={'AttributesEx3': 67108864, 'AttributesEx4': 524288, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When your Power Word: Shield is completely absorbed you are instantly energized with 1% of your total mana.  You also energize your shielded target with 1% total mana, 8 rage and 16 energy.  This effect can only occur once every 5 sec.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 64, 'EffectSpellClassMaskB_1': 1, 'EffectSpellClassMaskB_2': 16777216, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


rapture_47536 = spell(
    id=47536,
    name='Rapture',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=17, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2894,
    notes=_RAPTURE_NOTE,
    raw_overrides={'AttributesEx3': 67108864, 'AttributesEx4': 524288, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When your Power Word: Shield is completely absorbed you are instantly energized with 1.8% of your total mana.  You also energize your shielded target with 1% total mana, 8 rage and 16 energy.  This effect can only occur once every 5 sec.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 64, 'EffectSpellClassMaskB_1': 1, 'EffectSpellClassMaskB_2': 16777216, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_1': 6144, 'SpellClassMask_2': 65536, 'SpellClassSet': 6},
)


rapture_47537 = spell(
    id=47537,
    name='Rapture',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2894,
    notes=_RAPTURE_NOTE,
    raw_overrides={'AttributesEx3': 67108864, 'AttributesEx4': 524288, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When your Power Word: Shield is completely absorbed you are instantly energized with 2.5% of your total mana.  You also energize your shielded target with 1% total mana, 8 rage and 16 energy.  This effect can only occur once every 5 sec.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 64, 'EffectSpellClassMaskB_1': 1, 'EffectSpellClassMaskB_2': 16777216, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


test_of_faith_47558 = spell(
    id=47558,
    name='Test of Faith',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=112, misc_value=21),
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2844,
    notes='Priest Holy rework (HOLY.md 8,2): eff1 (healing ≤50% target, engine misc 21) unchanged - '
          "4% stays 4% (base_points=3). eff2 REPURPOSED from the old '1 extra Aegis/other-consumer "
          "marker' DUMMY into the new '+4% Smite/Holy Fire damage vs ≤50% targets' marker "
          '(base_points=3), read by Priest::ApplyDoneDamagePctMods.',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your healing by $s1% and your Smite and Holy Fire damage by $s2% on friendly or enemy targets at or below 50% health.\n\n|cFF9D9D9DCapstone Bonus: You take 10% less magic damage while casting Smite, Holy Fire, or any Priest healing spell.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': 419700288, 'EffectSpellClassMaskA_2': 134283300, 'EffectSpellClassMaskA_3': 4100, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


test_of_faith_47559 = spell(
    id=47559,
    name='Test of Faith',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=112, misc_value=6935),
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2844,
    notes='Priest Holy rework (HOLY.md 8,2): rank 2, healing 8% unchanged; damage marker +8% '
          '(base_points=7).',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your healing by $s1% and your Smite and Holy Fire damage by $s2% on friendly or enemy targets at or below 50% health.\n\n|cFF9D9D9DCapstone Bonus: You take 10% less magic damage while casting Smite, Holy Fire, or any Priest healing spell.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': 419700288, 'EffectSpellClassMaskA_2': 134283300, 'EffectSpellClassMaskA_3': 4100, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


test_of_faith_47560 = spell(
    id=47560,
    name='Test of Faith',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=11, implicit_target_a=1, apply_aura=112, misc_value=6918),
        Effect(type=EffectType.APPLY_AURA, base_points=11, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2844,
    notes='Priest Holy rework (HOLY.md 8,2): rank 3 (final kept rank), healing 12% unchanged; damage '
          'marker +12% (base_points=11); new eff3 capstone marker (base_points=0, i.e. present/1 - '
          'read by Priest::ApplySpellDamageTakenPctMods, not a %-scaled value itself, the -10% is a '
          'fixed multiplier gated on this marker existing). Tooltip capstone line, final rank plain color.',
    raw_overrides={'AttributesEx3': 67108864, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your healing by $s1% and your Smite and Holy Fire damage by $s2% on friendly or enemy targets at or below 50% health.\n\nCapstone Bonus: You take 10% less magic damage while casting Smite, Holy Fire, or any Priest healing spell.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectSpellClassMaskA_1': 419700288, 'EffectSpellClassMaskA_2': 134283300, 'EffectSpellClassMaskA_3': 4100, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


divine_providence_47562 = spell(
    id=47562,
    name='Divine Providence',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=108, misc_value=11),
    ],
    spell_icon_id=2845,
    notes="Priest Holy rework (HOLY.md 9,0): now 3 ranks (47566/47567 orphaned), moved from (9,1). "
          'eff1 (heal%, unchanged 3%) mask gains Greater Heal (dw1) and Penance heal bolt (dw2) - '
          "Divine Hymn's own dw3=4 bit was already present. eff2 (the periodic/DoT-style variant, "
          "dw3-only in the pulled data) mask gains the same new custom-spell bits. eff3 REPURPOSED "
          'from a Prayer of Mending cooldown reduction (dw2=32) into a Halo cooldown reduction '
          '(dw3=HALO) - the exact SpellMod op (COOLDOWN) is unchanged, only its scope moves; -10% '
          '(base_points=-11).'
          ' Healing 2/4/9 -> 3/6/9% (user ruling 34); the tooltip now names Prayer of Mending (script) and Divine Hymn (mask) (2026-11-24, docs audit).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by Holy Word: Serenity, Holy Word: Sanctify, Circle of Healing, Binding Heal, Holy Nova, Halo, Prayer of Healing, Prayer of Mending, Greater Heal, Penance, Divine Hymn and Divine Star by $s1%, and reduces the cooldown of your Halo by $s3%.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 402657792, 'EffectSpellClassMaskA_2': 65540, 'EffectSpellClassMaskA_3': 25362436, 'EffectSpellClassMaskB_3': 25362436, 'EffectSpellClassMaskC_3': _masks.HALO, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_providence_47564 = spell(
    id=47564,
    name='Divine Providence',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-21, implicit_target_a=1, apply_aura=108, misc_value=11),
    ],
    spell_icon_id=2845,
    notes='Priest Holy rework (HOLY.md 9,0): rank 2 - heal 6% unchanged; Halo cooldown -20% '
          '(base_points=-21); same mask changes as rank 1.'
          ' Healing 2/4/9 -> 3/6/9% (user ruling 34); the tooltip now names Prayer of Mending (script) and Divine Hymn (mask) (2026-11-24, docs audit).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by Holy Word: Serenity, Holy Word: Sanctify, Circle of Healing, Binding Heal, Holy Nova, Halo, Prayer of Healing, Prayer of Mending, Greater Heal, Penance, Divine Hymn and Divine Star by $s1%, and reduces the cooldown of your Halo by $s3%.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 402657792, 'EffectSpellClassMaskA_2': 65540, 'EffectSpellClassMaskA_3': 25362436, 'EffectSpellClassMaskB_3': 25362436, 'EffectSpellClassMaskC_3': _masks.HALO, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_providence_47565 = spell(
    id=47565,
    name='Divine Providence',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=8, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=8, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-31, implicit_target_a=1, apply_aura=108, misc_value=11),
    ],
    spell_icon_id=2845,
    notes='Priest Holy rework (HOLY.md 9,0): rank 3 (now the final kept rank), heal 6%->9% '
          '(base_points 5->8); Halo cooldown -30% (base_points=-31); same mask changes as rank 1.'
          ' Healing 2/4/9 -> 3/6/9% (user ruling 34); the tooltip now names Prayer of Mending (script) and Divine Hymn (mask) (2026-11-24, docs audit).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by Holy Word: Serenity, Holy Word: Sanctify, Circle of Healing, Binding Heal, Holy Nova, Halo, Prayer of Healing, Prayer of Mending, Greater Heal, Penance, Divine Hymn and Divine Star by $s1%, and reduces the cooldown of your Halo by $s3%.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 402657792, 'EffectSpellClassMaskA_2': 65540, 'EffectSpellClassMaskA_3': 25362436, 'EffectSpellClassMaskB_3': 25362436, 'EffectSpellClassMaskC_3': _masks.HALO, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_providence_47566 = spell(
    id=47566,
    name='Divine Providence',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-25, implicit_target_a=1, apply_aura=108, misc_value=11),
    ],
    spell_icon_id=2845,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by Circle of Healing, Binding Heal, Holy Nova, Prayer of Healing, Divine Hymn and Prayer of Mending by $s1%, and reduces the cooldown of your Prayer of Mending by $s3%.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 402653696, 'EffectSpellClassMaskA_2': 4, 'EffectSpellClassMaskA_3': 4, 'EffectSpellClassMaskB_3': 4, 'EffectSpellClassMaskC_2': 32, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


divine_providence_47567 = spell(
    id=47567,
    name='Divine Providence',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-31, implicit_target_a=1, apply_aura=108, misc_value=11),
    ],
    spell_icon_id=2845,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the amount healed by Circle of Healing, Binding Heal, Holy Nova, Prayer of Healing, Divine Hymn and Prayer of Mending by $s1%, and reduces the cooldown of your Prayer of Mending by $s3%.', 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 402653696, 'EffectSpellClassMaskA_2': 4, 'EffectSpellClassMaskA_3': 4, 'EffectSpellClassMaskB_3': 4, 'EffectSpellClassMaskC_2': 32, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftExclude': 134217728, 'SpellClassSet': 6},
)


improved_shadowform_47569 = spell(
    id=47569,
    name='Improved Shadowform',
    school=School.NORMAL,
    attributes=65984,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=49, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=8),
        Effect(type=EffectType.APPLY_AURA, base_points=34, implicit_target_a=1, apply_aura=149, misc_value=32),
    ],
    spell_icon_id=217,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Fade ability now has a $s1% chance to remove all movement impairing effects when used while in Shadowform, and reduces casting or channeling time lost when damaged by $s2% when casting any Shadow spell while in Shadowform.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftMask': 134217728, 'SpellClassSet': 6},
)


improved_shadowform_47570 = spell(
    id=47570,
    name='Improved Shadowform',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=8),
        Effect(type=EffectType.APPLY_AURA, base_points=69, implicit_target_a=1, apply_aura=149, misc_value=32),
    ],
    spell_icon_id=217,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Fade ability now has a $s1% chance to remove all movement impairing effects when used while in Shadowform, and reduces casting or channeling time lost when damaged by $s2% when casting any Shadow spell while in Shadowform.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 4, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 2', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'ShapeshiftMask': 134217728, 'SpellClassSet': 6},
)


# Improved Shadowform (S22 2026-11-22, user ruling 6 / ICD report B5): stock bound two classes, each rolling eff0 with
# no Proc Chance (rank 1's 50% netted 25%). Both go; spell_pri_improved_shadowform_rework is the one roll, with it.
unbind_script(-47569, 'spell_pri_imp_shadowform')
unbind_script(47569, 'spell_pri_improved_shadowform')
unbind_script(47570, 'spell_pri_improved_shadowform')
scripted_by(-47569, 'spell_pri_improved_shadowform_rework')


# Priest Shadow rework (SHADOW.md (9,2) / design doc §7): now 3 ranks (51166/51167 orphaned).
# eff1 (aura 174, Spirit->SP, unchanged slot) retuned 4/8/12% -> 8/16/25% (stored 7/15/24). eff2
# (OVERRIDE_CLASS_SCRIPTS misc 7377, the Mind Flay/Mind Blast-vs-SWP-target damage bonus the core
# reads for both) retuned 2/4/6% -> 3/6/10% (stored 2/5/9). eff3 (aura 175, Spirit->healing,
# unchanged slot) kept mirroring eff1's value for symmetry with the stock row's own shape.
twisted_faith_47573 = spell(
    id=47573,
    name='Twisted Faith',
    school=School.NORMAL,
    attributes=192,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=112, misc_value=7377),
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=2848,
    notes='Priest Shadow rework (SHADOW.md (9,2)): see the block comment above for the full retune.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your spell power by $s1% of your total Spirit, and your damage done by Mind Flay and Mind Blast is increased by $s2% if your target is afflicted by your Shadow Word: Pain.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EffectMiscValueB_3': 4, 'EffectSpellClassMaskA_1': 1026, 'EffectSpellClassMaskA_2': 1, 'EffectSpellClassMaskB_1': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'RangeIndex': 1, 'SpellClassSet': 6},
)


twisted_faith_47577 = spell(
    id=47577,
    name='Twisted Faith',
    school=School.NORMAL,
    attributes=192,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=112, misc_value=7377),
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=2848,
    notes='Priest Shadow rework (SHADOW.md (9,2)): see twisted_faith_47573 (rank 1) for the full '
          'retune rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your spell power by $s1% of your total Spirit, and your damage done by Mind Flay and Mind Blast is increased by $s2% if your target is afflicted by your Shadow Word: Pain.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EffectSpellClassMaskA_1': 1026, 'EffectSpellClassMaskA_2': 1, 'EffectSpellClassMaskB_1': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'RangeIndex': 1, 'SpellClassSet': 6},
)


twisted_faith_47578 = spell(
    id=47578,
    name='Twisted Faith',
    school=School.NORMAL,
    attributes=192,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=112, misc_value=7377),
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=2848,
    notes='Priest Shadow rework (SHADOW.md (9,2)): see twisted_faith_47573 (rank 1) for the full '
          'retune rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your spell power by $s1% of your total Spirit, and your damage done by Mind Flay and Mind Blast is increased by $s2% if your target is afflicted by your Shadow Word: Pain.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EffectSpellClassMaskA_1': 1026, 'EffectSpellClassMaskA_2': 1, 'EffectSpellClassMaskB_1': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'RangeIndex': 1, 'SpellClassSet': 6},
)
# twisted_faith_51166/51167 (old ranks 4/5) are now orphaned - Twisted Faith is a 3-rank talent in
# this tree (SHADOW.md (9,2)). Left declared, unreferenced.


pain_and_suffering_47580 = spell(
    id=47580,
    name='Pain and Suffering',
    school=School.NORMAL,
    attributes=192,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=47948),
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2874,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Mind Flay, Mind Sear and Mind Blast casts have a $h% chance to refresh the duration of your Shadow Word: Pain on the target. Reduces the damage you take from your own Shadow Word: Death by $s2%.\n\n|cFF9D9D9DCapstone Bonus: Each tick of your Mind Sear spreads your Devouring Plague from an afflicted enemy to one nearby enemy that does not have it, for the time remaining on the original.|r', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': 2, 'EffectSpellClassMaskB_2': 32785, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 33, 'ProcTypeMask': 65536, 'RangeIndex': 1, 'SpellClassSet': 6},
)
# Priest Shadow rework (SHADOW.md (8,1)): rebuilt as a cast-phase proc (was damage-phase via the
# stock DBC ProcTypeMask alone) so it fires once per Mind Flay/Mind Sear/Mind Blast cast rather than
# per tick - matches design doc §7's "casts have a % chance". Keep the SW:D reduction effect as-is.
procs_on(pain_and_suffering_47580, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         family_name=6, family_mask=(_masks.MIND_BLAST, _masks.MIND_SEAR, _masks.MIND_FLAY), chance=33)


pain_and_suffering_47581 = spell(
    id=47581,
    name='Pain and Suffering',
    school=School.NORMAL,
    attributes=192,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=47948),
        Effect(type=EffectType.APPLY_AURA, base_points=-21, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2874,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Mind Flay, Mind Sear and Mind Blast casts have a $h% chance to refresh the duration of your Shadow Word: Pain on the target. Reduces the damage you take from your own Shadow Word: Death by $s2%.\n\n|cFF9D9D9DCapstone Bonus: Each tick of your Mind Sear spreads your Devouring Plague from an afflicted enemy to one nearby enemy that does not have it, for the time remaining on the original.|r', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': 2, 'EffectSpellClassMaskB_2': 32785, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 66, 'ProcTypeMask': 65536, 'RangeIndex': 1, 'SpellClassMask_1': 8388608, 'SpellClassSet': 6},
)
procs_on(pain_and_suffering_47581, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         family_name=6, family_mask=(_masks.MIND_BLAST, _masks.MIND_SEAR, _masks.MIND_FLAY), chance=66)


pain_and_suffering_47582 = spell(
    id=47582,
    name='Pain and Suffering',
    school=School.NORMAL,
    attributes=192,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=47948),
        Effect(type=EffectType.APPLY_AURA, base_points=-31, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2874,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Mind Flay, Mind Sear and Mind Blast casts have a $h% chance to refresh the duration of your Shadow Word: Pain on the target. Reduces the damage you take from your own Shadow Word: Death by $s2%.\n\nCapstone Bonus: Each tick of your Mind Sear spreads your Devouring Plague from an afflicted enemy to one nearby enemy that does not have it, for the time remaining on the original.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskB_1': 2, 'EffectSpellClassMaskB_2': 32785, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 65536, 'RangeIndex': 1, 'SpellClassSet': 6},
)
# Capstone (2026-11-15, AoE round 1 on the Normal-tier kits, user ruling: Devouring Plague spreads one target at a time
# with Mind Sear): no data effect; spell_pri_mind_sear_plague_spread (bound to Mind Sear 48045) checks for this rank's
# aura on the caster. Hosted here (not Improved Devouring Plague, whose capstone slot is taken and which the guide
# build skips): this is the talent about Mind Sear keeping the priest's DoTs going, and the guide build has it 3/3.
procs_on(pain_and_suffering_47582, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         family_name=6, family_mask=(_masks.MIND_BLAST, _masks.MIND_SEAR, _masks.MIND_FLAY), chance=100)
# Verify (WP-C): spell_pri_pain_and_suffering_proc (47948) still refreshes SW:P on the proc target
# for a cast-phase proc - the stock binding fired on damage-phase ticks, this rebuild fires once per
# cast instead, so the AuraScript's target-selection logic (which target's SW:P to refresh on a
# multi-target cast like Mind Sear) needs a WP-B re-check.


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (0,2), .agents/plans/priest-rework/
# priest-rework.DISC.md): the stock talent's two SpellMod effects (eff1 SPELLMOD_DAMAGE, eff2
# SPELLMOD_DOT, both scoped to the instant-Holy/Shadow classmask Blizzard authored) are kept exactly
# as they are; a third effect is added - SPELL_AURA_MOD_SPELL_CRIT_CHANCE_SCHOOL (71) with
# EffectMiscValue = SPELL_SCHOOL_MASK_HOLY|SHADOW (34), 1/2/3/4/5% - for the spec's new "and their
# critical strike chance by 1/2/3/4/5%" clause. School-scoped (not a SpellMod), so it needs no
# EffectSpellClassMask of its own and deliberately covers every Holy/Shadow spell, per PLAN §1's
# generalized-stats row. Stored base_points are live-minus-1 (die_sides defaults to 1, PLAN §3.5).
_TWIN_DISCIPLINES_NOTE = (
    'Discipline rework (0,2): stock eff1/eff2 SpellMods untouched; eff3 added as a Holy|Shadow '
    'school crit-chance aura (71, misc 34) for the spec\'s new crit clause. "Rank N" NameSubtext '
    'stripped (PLAN §3.1/§3.2).'
)


twin_disciplines_47586 = spell(
    id=47586,
    name='Twin Disciplines',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.MOD_SPELL_CRIT_CHANCE_SCHOOL, misc_value=School.HOLY | School.SHADOW),
    ],
    spell_icon_id=2292,
    notes=_TWIN_DISCIPLINES_NOTE,
    raw_overrides={'AttributesEx3': 67633152, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage and healing done by your Shadow and Holy spells and abilities by 1% and their critical strike chance by 1%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 2581594112, 'EffectSpellClassMaskA_2': 622610, 'EffectSpellClassMaskB_1': 35684416, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_1': 4194304, 'SpellClassSet': 6},
)


twin_disciplines_47587 = spell(
    id=47587,
    name='Twin Disciplines',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.MOD_SPELL_CRIT_CHANCE_SCHOOL, misc_value=School.HOLY | School.SHADOW),
    ],
    spell_icon_id=2292,
    notes=_TWIN_DISCIPLINES_NOTE,
    raw_overrides={'AttributesEx3': 67633152, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage and healing done by your Shadow and Holy spells and abilities by 2% and their critical strike chance by 2%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 2581594112, 'EffectSpellClassMaskA_2': 622610, 'EffectSpellClassMaskB_1': 35684416, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_1': 4194304, 'SpellClassSet': 6},
)


twin_disciplines_47588 = spell(
    id=47588,
    name='Twin Disciplines',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.MOD_SPELL_CRIT_CHANCE_SCHOOL, misc_value=School.HOLY | School.SHADOW),
    ],
    spell_icon_id=2292,
    notes=_TWIN_DISCIPLINES_NOTE,
    raw_overrides={'AttributesEx3': 67633152, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage and healing done by your Shadow and Holy spells and abilities by 3% and their critical strike chance by 3%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 2581594112, 'EffectSpellClassMaskA_2': 622610, 'EffectSpellClassMaskB_1': 35684416, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_1': 4194304, 'SpellClassSet': 6},
)


twisted_faith_51166 = spell(
    id=51166,
    name='Twisted Faith',
    school=School.NORMAL,
    attributes=192,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=112, misc_value=7377),
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=2848,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your spell power by $s1% of your total Spirit, and your damage done by your Mind Flay and Mind Blast is increased by $s2% if your target is afflicted by your Shadow Word: Pain.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EffectSpellClassMaskA_1': 1026, 'EffectSpellClassMaskA_2': 1, 'EffectSpellClassMaskB_1': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'RangeIndex': 1, 'SpellClassSet': 6},
)


twisted_faith_51167 = spell(
    id=51167,
    name='Twisted Faith',
    school=School.NORMAL,
    attributes=192,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=174, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=112, misc_value=7377),
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=175, misc_value=4),
    ],
    spell_icon_id=2848,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your spell power by $s1% of your total Spirit, and your damage done by your Mind Flay and Mind Blast is increased by $s2% if your target is afflicted by your Shadow Word: Pain.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectMiscValueB_1': 4, 'EffectSpellClassMaskA_1': 1026, 'EffectSpellClassMaskA_2': 1, 'EffectSpellClassMaskB_1': 8192, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (9,1)): trimmed to 3 ranks (52799/
# 52800 orphaned by priest_talents.py) and retuned - eff1's displayed haste follows the buff rows'
# new 7/14/20%, eff2's PW:S healing-power scaling (a DUMMY read by spell_pri_power_word_shield_aura)
# goes 8/16/24% -> 13/26/40%. Stored base_points are live-minus-1 (PLAN §3.5).
_BORROWED_TIME_RANK_NOTE = (
    'Discipline rework (9,1): 3 ranks (52799/52800 orphaned); haste 7/14/20%, PW:S spell-power '
    'scaling 13/26/40%.'
)


borrowed_time_52795 = spell(
    id=52795,
    name='Borrowed Time',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=6, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, misc_value=21, trigger_spell=59887),
        Effect(type=EffectType.APPLY_AURA, base_points=12, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=24),
    ],
    spell_icon_id=2899,
    notes=_BORROWED_TIME_RANK_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Grants 7% spell haste for 6 sec after casting Power Word: Shield.  Consumed by your next non-instant spell.  Increases the healing power scaling of your Power Word: Shield by 13%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 1, 'EffectSpellClassMaskB_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)


borrowed_time_52797 = spell(
    id=52797,
    name='Borrowed Time',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=13, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, misc_value=21, trigger_spell=59888),
        Effect(type=EffectType.APPLY_AURA, base_points=25, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=24),
    ],
    spell_icon_id=2899,
    notes=_BORROWED_TIME_RANK_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Grants 14% spell haste for 6 sec after casting Power Word: Shield.  Consumed by your next non-instant spell.  Increases the healing power scaling of your Power Word: Shield by 26%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 1, 'EffectSpellClassMaskB_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)


borrowed_time_52798 = spell(
    id=52798,
    name='Borrowed Time',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, misc_value=21, trigger_spell=59889),
        Effect(type=EffectType.APPLY_AURA, base_points=39, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=24),
    ],
    spell_icon_id=2899,
    notes=_BORROWED_TIME_RANK_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Grants 20% spell haste for 6 sec after casting Power Word: Shield.  Consumed by your next non-instant spell.  Increases the healing power scaling of your Power Word: Shield by 40%.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 1, 'EffectSpellClassMaskB_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)


borrowed_time_52799 = spell(
    id=52799,
    name='Borrowed Time',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, misc_value=21, trigger_spell=59890),
        Effect(type=EffectType.APPLY_AURA, base_points=31, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=24),
    ],
    spell_icon_id=2899,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Grants $s1% spell haste for your next spell after casting Power Word: Shield, and increases the amount absorbed by your Power Word: Shield equal to $s2% of your spell power.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 1, 'EffectSpellClassMaskB_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 4', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)


borrowed_time_52800 = spell(
    id=52800,
    name='Borrowed Time',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, misc_value=21, trigger_spell=59891),
        Effect(type=EffectType.APPLY_AURA, base_points=39, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=24),
    ],
    spell_icon_id=2899,
    notes='pulled from existing data',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Grants $s1% spell haste for your next spell after casting Power Word: Shield, and increases the amount absorbed by your Power Word: Shield equal to $s2% of your spell power.', 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 1, 'EffectSpellClassMaskB_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 5', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)


twin_disciplines_52802 = spell(
    id=52802,
    name='Twin Disciplines',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=AuraType.MOD_SPELL_CRIT_CHANCE_SCHOOL, misc_value=School.HOLY | School.SHADOW),
    ],
    spell_icon_id=2292,
    notes=_TWIN_DISCIPLINES_NOTE,
    raw_overrides={'AttributesEx3': 67633152, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage and healing done by your Shadow and Holy spells and abilities by 4% and their critical strike chance by 4%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 2581594112, 'EffectSpellClassMaskA_2': 622610, 'EffectSpellClassMaskB_1': 35684416, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_1': 4194304, 'SpellClassSet': 6},
)


twin_disciplines_52803 = spell(
    id=52803,
    name='Twin Disciplines',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.MOD_SPELL_CRIT_CHANCE_SCHOOL, misc_value=School.HOLY | School.SHADOW),
    ],
    spell_icon_id=2292,
    notes=_TWIN_DISCIPLINES_NOTE,
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage and healing done by your Shadow and Holy spells and abilities by 5% and their critical strike chance by 5%.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 2581594112, 'EffectSpellClassMaskA_2': 1146898, 'EffectSpellClassMaskB_1': 35684416, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassMask_1': 4194304, 'SpellClassSet': 6},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (7,0)): mechanically unchanged - eff1
# stays the stock OVERRIDE_CLASS_SCRIPTS 7997/7998 crit-on-Weakened-Soul clause (engine-side,
# moving into Priest::ApplySpellTakenCritChanceMods in WP-B) and eff2 stays the PW:S-cast proc that
# applies 63944. Only the per-rank ProcChance is raised 50 -> 100 (the spec has no chance clause on
# the damage-reduction half) and the tooltips are rewritten, with rank 2 carrying the Greater Power
# Word: Shield capstone. NOTE: the spec asks for "1/2% reduced damage for 30 sec", which a single
# shared buff spell (63944, one row for both ranks, -3% for 60 s) cannot express per rank; DISC.md
# says to keep the stock row, so the tooltip quotes 63944's own values via $63944s1/$63944d rather
# than inventing a second buff spell.
_RENEWED_HOPE_NOTE = (
    'Discipline rework (7,0): ProcChance 50 -> 100 on rank 1, tooltips rewritten, rank 2 carries '
    'the Greater Power Word: Shield capstone. Effects unchanged (63944 stays one shared buff).'
)


renewed_hope_57470 = spell(
    id=57470,
    name='Renewed Hope',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=112, misc_value=7997),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=63944),
    ],
    spell_icon_id=329,
    notes=_RENEWED_HOPE_NOTE + (
        ' Post-audit fixes (talent-tooltip-audit, 2026-09-21): EffectSpellClassMaskA_1 was 4096 '
        '(Greater Heal only) - missing Flash Heal (2048) despite the tooltip and PriestMechanics.cpp'
        "'s IsAffectedOnSpell() check both naming it; corrected to 6144. Dropped the "
        '"$57470s3 sec cooldown" clause - Effect_3 on this spell has a stored amount but no real '
        'EffectType (ghost data from the pulled retail row, never backed by any cooldown '
        'mechanism); it rendered a fabricated 15-second cooldown that does not exist.'
    ),
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical effect chance of your Flash Heal, Greater Heal and Penance (Heal) spells by 2% on targets afflicted by Weakened Soul.  Your Power Word: Shield target takes $63944s1% reduced damage for $63944d.\n\n|cFF9D9D9DCapstone Bonus: Your Penance bolts have a 5% chance to transform your next Power Word: Shield into Greater Power Word: Shield. Lasts 30 sec, does not stack, consumed on use.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 6144, 'EffectSpellClassMaskA_2': 65536, 'EffectSpellClassMaskB_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)


renewed_hope_57472 = spell(
    id=57472,
    name='Renewed Hope',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=112, misc_value=7998),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200168),
    ],
    spell_icon_id=329,
    notes=_RENEWED_HOPE_NOTE + (
        ' Post-audit fixes (talent-tooltip-audit, 2026-09-21): same EffectSpellClassMaskA_1 fix and '
        'ghost-cooldown removal as 57470 (see its own notes). Also: 63944 is one shared row that '
        "can't express two different percentages, so rank 2's trigger_spell now points at a new "
        'renewed_hope_target_debuff_200168 (a clone of 63944 at -2%/30s vs. 63944 retuned to '
        '-1%/30s) instead of both ranks sharing 63944 - see that row and 63944 for the full fix.'
    ),
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical effect chance of your Flash Heal, Greater Heal and Penance (Heal) spells by 4% on targets afflicted by Weakened Soul.  Your Power Word: Shield target takes $200168s1% reduced damage for $200168d.\n\nCapstone Bonus: Your Penance bolts have a 5% chance to transform your next Power Word: Shield into Greater Power Word: Shield. Lasts 30 sec, does not stack, consumed on use.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 6144, 'EffectSpellClassMaskA_2': 65536, 'EffectSpellClassMaskB_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (6,2)): eff1's stock
# SPELL_AURA_DUMMY with EffectMiscValue 7997 (the "+3/7/11% crit on friendly targets at or below
# 50% health" clause) is replaced by a plain SPELLMOD_CRITICAL_CHANCE modifier at +5/10/15%,
# unconditional. That clause was almost certainly dead code already: Unit.cpp's only 7997 handler
# is the OVERRIDE_CLASS_SCRIPTS path Renewed Hope uses (Unit.cpp:9075), which never sees a *dummy*
# 7997. eff1's classmask is re-scoped from the stock leftovers (4096 Greater Heal | 65536 Penance
# heal bolt, inherited from whatever row this was copied from) to just FLASH_HEAL on its own letter
# (A); eff2's cost modifier keeps its own correct EffectSpellClassMaskB_1 = FLASH_HEAL. Rank 3
# carries the Inner Focus cooldown capstone (spell_pri_improved_flash_heal_capstone, on 2061).
_IMPROVED_FLASH_HEAL_NOTE = (
    'Discipline rework (6,2): eff1 dummy-7997 clause replaced by an unconditional +5/10/15% '
    'SPELLMOD_CRITICAL_CHANCE scoped to Flash Heal; rank 3 gains the Inner Focus cooldown capstone.'
)


improved_flash_heal_63504 = spell(
    id=63504,
    name='Improved Flash Heal',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
        Effect(type=EffectType.APPLY_AURA, base_points=-6, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=2542,
    notes=_IMPROVED_FLASH_HEAL_NOTE + (
        ' New eff3: SPELLMOD_DAMAGE +10% on Flash Heal (base_points 9) (2026-11-01, DPS balance pass 1031 round R4, '
        'user ruling: Disc Priest output, "increase Flash Heal\'s healing"); '
        'ranks 10/20/30%. Disc-only by construction (Holy builds never reach (6,2)), so Holy\'s Flash '
        'Heal is unchanged. SpellHealingBonusDone applies SPELLMOD_DAMAGE to direct heals.'
    ),
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Flash Heal by $s2%, increases its critical effect chance by $s1%, and increases its healing by $s3%.\n\n|cFF9D9D9DCapstone Bonus: Flash Heal casts reduce the cooldown of Inner Focus by 1 sec.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': _masks.FLASH_HEAL, 'EffectSpellClassMaskB_1': _masks.FLASH_HEAL, 'EffectSpellClassMaskC_1': _masks.FLASH_HEAL, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_flash_heal_63505 = spell(
    id=63505,
    name='Improved Flash Heal',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=2542,
    notes=_IMPROVED_FLASH_HEAL_NOTE + (
        ' New eff3: SPELLMOD_DAMAGE +20% on Flash Heal (base_points 19) (2026-11-01, DPS balance pass 1031 round R4, '
        'user ruling: Disc Priest output, "increase Flash Heal\'s healing"); '
        'ranks 10/20/30%. Disc-only by construction (Holy builds never reach (6,2)), so Holy\'s Flash '
        'Heal is unchanged. SpellHealingBonusDone applies SPELLMOD_DAMAGE to direct heals.'
    ),
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Flash Heal by $s2%, increases its critical effect chance by $s1%, and increases its healing by $s3%.\n\n|cFF9D9D9DCapstone Bonus: Flash Heal casts reduce the cooldown of Inner Focus by 1 sec.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': _masks.FLASH_HEAL, 'EffectSpellClassMaskB_1': _masks.FLASH_HEAL, 'EffectSpellClassMaskC_1': _masks.FLASH_HEAL, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_flash_heal_63506 = spell(
    id=63506,
    name='Improved Flash Heal',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
        Effect(type=EffectType.APPLY_AURA, base_points=-16, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=2542,
    notes=_IMPROVED_FLASH_HEAL_NOTE + (
        ' New eff3: SPELLMOD_DAMAGE +30% on Flash Heal (base_points 29) (2026-11-01, DPS balance pass 1031 round R4, '
        'user ruling: Disc Priest output, "increase Flash Heal\'s healing"); '
        'ranks 10/20/30%. Disc-only by construction (Holy builds never reach (6,2)), so Holy\'s Flash '
        'Heal is unchanged. SpellHealingBonusDone applies SPELLMOD_DAMAGE to direct heals.'
    ),
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the mana cost of your Flash Heal by $s2%, increases its critical effect chance by $s1%, and increases its healing by $s3%.\n\nCapstone Bonus: Flash Heal casts reduce the cooldown of Inner Focus by 1 sec.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': _masks.FLASH_HEAL, 'EffectSpellClassMaskB_1': _masks.FLASH_HEAL, 'EffectSpellClassMaskC_1': _masks.FLASH_HEAL, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


empowered_renew_63534 = spell(
    id=63534,
    name='Empowered Renew',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=7, implicit_target_a=1, apply_aura=108, misc_value=24),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=7997),
    ],
    spell_icon_id=3021,
    notes='Priest Holy rework (HOLY.md 8,0): 5/10/15% -> 8/16/25% (rank 1: base_points 4->7). Instant'
          "chunk is rank-3-only now (design doc row 8,0's capstone): eff2's amount zeroed here "
          '(base_points=-1, i.e. 0% - the marker is still present so the spell keeps its effect '
          'count/shape, but rank 1/2 grant no instant chunk).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Renew spell gains an additional $s1% of your bonus healing effects.\n\n|cFF9D9D9DCapstone Bonus: Renew instantly heals for 25% of its total periodic effect on application. Each Renew critical tick extends its duration 1 sec, drawing on the shared extension pool.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 64, 'EffectSpellClassMaskB_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


empowered_renew_63542 = spell(
    id=63542,
    name='Empowered Renew',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=108, misc_value=24),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=7997),
    ],
    spell_icon_id=3021,
    notes='Priest Holy rework (HOLY.md 8,0): rank 2, 16% (base_points=15). No instant chunk (see rank 1).',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Renew spell gains an additional $s1% of your bonus healing effects.\n\n|cFF9D9D9DCapstone Bonus: Renew instantly heals for 25% of its total periodic effect on application. Each Renew critical tick extends its duration 1 sec, drawing on the shared extension pool.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 64, 'EffectSpellClassMaskB_1': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


empowered_renew_63543 = spell(
    id=63543,
    name='Empowered Renew',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=108, misc_value=24),
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=7997),
    ],
    spell_icon_id=3021,
    notes='Priest Holy rework (HOLY.md 8,0): rank 3 (final kept rank), 25% (base_points=24) plus the '
          'capstone: Renew instantly heals for 25% of its total periodic effect on application '
          '(eff2 DUMMY, base_points=24, read by the stock spell_pri_renew::HandleApplyEffect - only '
          'this rank carries a nonzero eff2, so the instant-chunk-on-apply behavior is rank-3-only '
          'by construction) plus a critical-tick duration-extend (procs_on + '
          'spell_pri_empowered_renew_capstone below). Tooltip capstone line, final rank plain color.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Renew spell gains an additional $s1% of your bonus healing effects.\n\nCapstone Bonus: Renew instantly heals for 25% of its total periodic effect on application. Each Renew critical tick extends its duration 1 sec, drawing on the shared extension pool.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 64, 'EffectSpellClassMaskB_1': 64, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(empowered_renew_63543, PROC_FLAG_DONE_PERIODIC, hit_mask=PROC_HIT_CRITICAL,
         family_name=6, family_mask=(_masks.RENEW, 0, 0),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(empowered_renew_63543, 'spell_pri_empowered_renew_capstone')


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (4,2)): Soul Warding becomes a
# 2-rank talent. This stock row is now RANK 1 (-2 sec / -7%, down from the stock single rank's
# -4 sec / -15%); rank 2 is the new soul_warding_200154 below, which carries the old values. Both
# effects keep their own correctly-lettered classmask (A for effect 1, B for effect 2) scoped to
# Power Word: Shield. The Power Word: Shield base cooldown is 4 sec (priest_spells.py's
# power_word_shield_17), so 2/2 takes it to 0.
_SOUL_WARDING_NOTE = (
    'Discipline rework (4,2): now 2 ranks - this row is rank 1 at -2 sec / -7% mana; rank 2 '
    '(200154) keeps the old -4 sec / -15%.'
)


soul_warding_63574 = spell(
    id=63574,
    name='Soul Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-2001, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
        Effect(type=EffectType.APPLY_AURA, base_points=-8, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=2142,
    notes=_SOUL_WARDING_NOTE + (
        ' Tooltip reads $s2 instead of a literal. The round R4 draft\'s -30/60% cost was reverted to -7/15% '
        '(2026-11-01, DPS balance pass 1031 round R4 revision, user ruling: Power Word: Shield\'s base '
        'cost carries the cut now).'
    ),
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces the cooldown of your Power Word: Shield by 2 sec, and reduces its mana cost by $s2%.', 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': _masks.PWS, 'EffectSpellClassMaskB_1': _masks.PWS, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


# Priest Shadow rework (SHADOW.md (0,1), MOVED from (5,2) / design doc §7): eff1 (dot%) unchanged
# 5/10/15%. eff2 (instant-chunk %, read by the 63675 hardcode-migration path) now stored 29 (30%)
# on ALL THREE ranks (was 10/20/30% scaling) - "Devouring Plague now instantly deals 30% of its
# total periodic effect when cast" is a flat number, not rank-scaled, per design doc §7 (0,1). Final
# rank only: new eff3 DUMMY capstone marker (5) - Priest::ApplyDoneDamagePctMods reads presence of
# 63627 on the caster, not this value, to grant +5% Priest-spell damage to DP-afflicted targets.
improved_devouring_plague_63625 = spell(
    id=63625,
    name='Improved Devouring Plague',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=27),
    ],
    spell_icon_id=3790,
    notes='Priest Shadow rework (SHADOW.md (0,1)): see the block comment above for the full retune.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the periodic damage done by your Devouring Plague by $s1%. Devouring Plague now instantly deals 30% of its total periodic effect when cast.\n\n|cFF9D9D9DCapstone Bonus: All your Priest spells deal 5% increased damage to a target afflicted by your Devouring Plague.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 33554432, 'EffectSpellClassMaskB_1': 33554432, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_devouring_plague_63626 = spell(
    id=63626,
    name='Improved Devouring Plague',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=27),
    ],
    spell_icon_id=3790,
    notes='Priest Shadow rework (SHADOW.md (0,1)): see improved_devouring_plague_63625 (rank 1) for '
          'the full retune rationale.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the periodic damage done by your Devouring Plague by $s1%. Devouring Plague now instantly deals 30% of its total periodic effect when cast.\n\n|cFF9D9D9DCapstone Bonus: All your Priest spells deal 5% increased damage to a target afflicted by your Devouring Plague.|r', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 33554432, 'EffectSpellClassMaskB_1': 33554432, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


improved_devouring_plague_63627 = spell(
    id=63627,
    name='Improved Devouring Plague',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.DUMMY, misc_value=27),
        Effect(type=EffectType.APPLY_AURA, base_points=5, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=3790,
    notes='Priest Shadow rework (SHADOW.md (0,1)): see improved_devouring_plague_63625 (rank 1) for '
          'the full retune rationale. Final rank only: capstone eff3 marker.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the periodic damage done by your Devouring Plague by $s1%. Devouring Plague now instantly deals 30% of its total periodic effect when cast.\n\nCapstone Bonus: All your Priest spells deal 5% increased damage to a target afflicted by your Devouring Plague.', 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskA_1': 33554432, 'EffectSpellClassMaskB_1': 33554432, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)


serendipity_63730 = spell(
    id=63730,
    name='Serendipity',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, misc_value=8152, trigger_spell=63731),
    ],
    spell_icon_id=2900,
    notes='Priest Holy rework (HOLY.md 7,2): rank 1 - procs_on below replaces the stock ProcTypeMask '
          'with NO family restriction (Classless: Paladin heals must also be able to charge this), '
          'the actual gating (Priest BH/FH/Renew/Smite vs Paladin Holy Light/Flash of Light) is '
          'done in spell_pri_serendipity\'s own CheckProc. Non-final-rank grey capstone preview '
          '(PLAN §3.1).',
    raw_overrides={'AttributesEx3': 67633152, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When you heal with Binding Heal or Flash Heal, casting Renew, or damaging with Smite, the cast time and mana cost of your next Greater Heal or Prayer of Healing spell is reduced by $63731s1%. Stacks up to 3 times. Lasts $63731d.\n\n|cFF9D9D9DCapstone Bonus: Casting Greater Heal, Flash Heal, Binding Heal, Prayer of Healing, Circle of Healing, Renew, Smite or Holy Fire reduces the cooldown of your Holy Words.|r', 'EffectBasePoints_2': -1, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectSpellClassMaskA_1': 6144, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(serendipity_63730, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, chance=100)
scripted_by(serendipity_63730, 'spell_pri_serendipity')
# CAST phase only (all three ranks): CAST + HIT gave one stack at CAST and one more per hit target, so
# one Flash Heal granted 2 stacks and one Binding Heal 3. The design doc grants "one Serendipity base
# stack" per cast; the CAST event is also skipped for triggered spells, matching "Answered Prayers'
# spread Renews do not grant a stack".
# The stock whole-chain row -63730 shadowed all three per-rank rows (duplicate entry at boot) - see -27811.
remove_spell_proc(-63730)


serendipity_63733 = spell(
    id=63733,
    name='Serendipity',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, misc_value=8152, trigger_spell=63735),
    ],
    spell_icon_id=2900,
    notes='Priest Holy rework (HOLY.md 7,2): rank 2. Non-final-rank grey capstone preview (PLAN §3.1).',
    raw_overrides={'AttributesEx3': 67633152, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When you heal with Binding Heal or Flash Heal, casting Renew, or damaging with Smite, the cast time and mana cost of your next Greater Heal or Prayer of Healing spell is reduced by $63735s1%. Stacks up to 3 times. Lasts $63735d.\n\n|cFF9D9D9DCapstone Bonus: Casting Greater Heal, Flash Heal, Binding Heal, Prayer of Healing, Circle of Healing, Renew, Smite or Holy Fire reduces the cooldown of your Holy Words.|r', 'EffectBasePoints_2': -1, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectSpellClassMaskA_1': 6144, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(serendipity_63733, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, chance=100)
scripted_by(serendipity_63733, 'spell_pri_serendipity')


serendipity_63737 = spell(
    id=63737,
    name='Serendipity',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, misc_value=8152, trigger_spell=63734),
    ],
    spell_icon_id=2900,
    notes='Priest Holy rework (HOLY.md 7,2): rank 3 - carries the capstone Holy Word engine '
          '(spell_pri_holy_word_engine, see the scripted_by() calls next to greater_heal_2060/'
          'flash_heal_2061/binding_heal_32546/prayer_of_healing_596/circle_of_healing_34861/'
          'renew_139/smite_585/holy_fire_14914 in priest_spells.py). Tooltip capstone line - final '
          'rank, plain color (PLAN §3.1).',
    raw_overrides={'AttributesEx3': 67633152, 'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When you heal with Binding Heal or Flash Heal, casting Renew, or damaging with Smite, the cast time and mana cost of your next Greater Heal or Prayer of Healing spell is reduced by $63734s1%. Stacks up to 3 times. Lasts $63734d.\n\nCapstone Bonus: Casting Greater Heal, Flash Heal, Binding Heal, Prayer of Healing, Circle of Healing, Renew, Smite or Holy Fire reduces the cooldown of your Holy Words.', 'EffectBasePoints_2': -1, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectSpellClassMaskA_1': 6144, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(serendipity_63737, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, chance=100)
scripted_by(serendipity_63737, 'spell_pri_serendipity')


body_and_soul_64127 = spell(
    id=64127,
    name='Body and Soul',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=64128),
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2218,
    notes='Priest Holy rework (HOLY.md 7,0): full mechanic replacement - eff1 now procs on casting '
          'Renew or Leap of Faith (procs_on below, family_mask RENEW dw1 + LEAP_OF_FAITH dw3) '
          'instead of Power Word: Shield; speed bonus unchanged (30% - PLAN §2 default, base_points '
          'stays 29). eff2 (the old "chance to also cleanse a poison" DUMMY) neutered to an inert '
          '0%-chance marker per the design doc\'s "drop the poison-cure clause" (D + script trim) - '
          'kept present, not removed, so the stock spell_pri_body_and_soul script\'s hook '
          'registration on this effect index does not break; the script body itself (WP-B) simply '
          'stops acting on it.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Casting Renew or Leap of Faith increases the target's movement speed by $s1% for $64128d.", 'EffectBasePoints_3': -1, 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectDieSides_3': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(body_and_soul_64127, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         family_name=6, family_mask=(_masks.RENEW, 0, _masks.LEAP_OF_FAITH), chance=100)
# The stock whole-chain row -64127 shadowed both per-rank rows (duplicate entry at boot) - see -27811.
# Its stock script row -64127 also doubled the 64129 binding below; bind each rank explicitly instead.
remove_spell_proc(-64127)
unbind_script(-64127, 'spell_pri_body_and_soul')
scripted_by(body_and_soul_64127, 'spell_pri_body_and_soul')


body_and_soul_64129 = spell(
    id=64129,
    name='Body and Soul',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=59, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=65081),
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2218,
    notes='Priest Holy rework (HOLY.md 7,0): rank 2, 60% speed (base_points=59, unchanged). '
          "trigger_spell 65081 is now declared (talent-tooltip-audit fix, WP-C - was undeclared, "
          "which left this rank's own tooltip borrowing rank 1's $64128d token instead of its own "
          '$65081d); duration token corrected to match.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Casting Renew or Leap of Faith increases the target's movement speed by $s1% for $65081d.", 'EffectBasePoints_3': -1, 'EffectBonusMultiplier_1': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectDieSides_3': 1, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'RangeIndex': 1, 'SpellClassSet': 6},
)
procs_on(body_and_soul_64129, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         family_name=6, family_mask=(_masks.RENEW, 0, _masks.LEAP_OF_FAITH), chance=100)
scripted_by(body_and_soul_64129, 'spell_pri_body_and_soul')


# Priest baseline rework (docs/reworks/priest-disc-rework.md) - Phase 1 shared spells. See
# priest_spells.py's own header comment for the 6 player-cast button spells this file's rows below
# are triggered by. Style/field-shape precedent throughout: Frost Mage's Frozen Orb Pulse
# (mage_trigger_spells.py's frozen_orb_pulse_200008 + spell_mage.cpp's spell_mage_frozen_orb) - the
# closest in-repo analog for a "summon a trigger NPC/aura that casts an owner-attributed pulse
# spell" mechanic.

angelic_feather_place_200141 = spell(
    id=200141,
    name='Angelic Feather',
    school=School.HOLY,
    attributes=65536,
    cast_time_ms=0,
    range_yards=40.0,
    effects=[
        Effect(type=104, implicit_target_a=87, misc_value=300101, radius_yards=2.0),
    ],
    spell_icon_id=90100,
    notes='Angelic Feather\'s actual GO-placement half, split out of angelic_feather_200130 (priest_spells.py - see that row\'s own notes for the full ring-investigation writeup and why this split exists). Never player-cast or spellbook-visible (no scripted_by/skill_line_ability/trained_by - same "hidden implementation spell" shape as this file\'s other trigger-only rows) - triggered once per cast of 200130 via that spell\'s own effect 2 (SPELL_EFFECT_TRIGGER_SPELL, Spell::EffectTriggerSpell in SpellEffects.cpp). This is the entirety of what the ORIGINAL single-spell 200130 used to carry as its own second effect before the split: SUMMON_OBJECT_SLOT1 (type 104, same effect type this project\'s pulled Hunter trap data already uses, e.g. Freezing Trap/1499), TARGET_DEST_DEST (implicit_target_a=87, same reticle mechanism Death and Decay uses), summoning gameobject_template entry 300101 (Angelic Feather trap GO). Targets=64 (raw_overrides below) is what makes SpellInfo::GetExplicitTargetMask() include TARGET_FLAG_DEST_LOCATION for this spell specifically (also already implied by effect 0\'s own ImplicitTargetA=87, independent of this override, but kept explicit to match the original single-spell row\'s own convention) - EffectTriggerSpell\'s SPELL_EFFECT_HANDLE_LAUNCH branch reads exactly that flag (`spellInfo->GetExplicitTargetMask() & TARGET_FLAG_DEST_LOCATION`) on *this* (triggered) spell to decide whether to copy the outer cast\'s ground-click destination down via `targets.SetDst(m_targets)` before casting this spell - without it, the feather would summon at the caster\'s own position instead of the clicked location. No mana_cost/cooldown_ms/duration_ms here: the outer spell (200130) already pays the real mana cost and owns the real 30-sec cooldown, and this spell is always triggered with TRIGGERED_FULL_MASK (ignores power/reagent cost and spell/category cooldowns regardless), and has no aura effect that would need a duration. spell_pri_angelic_feather\'s "only 3 feathers at once" BeforeCast hook (spell_priest_new.cpp) stays registered on 200130, not this spell - it is cast-level (not keyed to a SpellEffIndex) and 200130\'s BeforeCast still fires before 200130\'s own effect-handling (where the TRIGGER_SPELL effect that summons this spell\'s cast lives), so despawn-oldest-if-at-cap still correctly runs before the new feather is placed. No C++ changes needed for the split.',
    raw_overrides={'Targets': 64, 'CastingTimeIndex': 1, 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellClassSet': 6, 'SpellPriority': 50, 'SpellClassMask_3': _masks.ANGELIC_FEATHER},
)


angelic_feather_buff_200131 = spell(
    id=200131,
    name='Angelic Feather',
    school=School.HOLY,
    cast_time_ms=0,
    duration_ms=5000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=39, implicit_target_a=21, apply_aura=AuraType.MOD_INCREASE_SPEED),
    ],
    spell_icon_id=90100,
    notes='Angelic Feather\'s triggered speed buff (docs/reworks/priest-disc-rework.md, "grants 40% increased movement speed for 5 sec"). Cast by the Angelic Feather trap GameObject directly on whichever player triggers it - GameObject::CastSpell(target, trap.spellId) (GameObject.cpp:799) passes the found player as the explicit unit target, so implicit_target_a=21 (TARGET_UNIT_TARGET_ALLY) is what actually restricts the speed boost to allies: the trap itself fires on any nearby player, ally or enemy (native GAMEOBJECT_TYPE_TRAP "environmental trap" branch, GameObject.cpp:717-726 - trap.autoCloseTime=-1 takes AnyPlayerInObjectRangeCheck rather than the hostile-only hunter-trap NearestAttackableNoTotemUnitInObjectRangeCheck branch), so an enemy can trigger/consume a feather but this effect simply fails its own ally check against them. base_points=39 (this repo\'s stored-value-is-live-minus-1 convention, die_sides defaults to 1) for the tooltip\'s +40%. spell_icon_id 505 (Spell_Magic_FeatherFall) is a stock placeholder pending the icon-mining pass (see apps/dbc-tools/build_patch_i.py) which reuses this same value for the parent cast spell (angelic_feather_200130, priest_spells.py).',
    raw_overrides={'SpellClassSet': 0, 'Name_Lang_Mask': 16712190, 'Description_Lang_Mask': 0, 'AuraDescription_Lang_Mask': 16712188, 'AuraDescription_Lang_enUS': 'Movement speed increased by 40%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50},
)


divine_star_pulse_200134 = spell(
    id=200134,
    name='Divine Star',
    school=School.HOLY,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=25.493, potency_kind='heal', implicit_target_a=21),
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=32.538, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=90101,
    coeff_weight=0.4,
    notes='Potency system P5-Priest: eff0 (heal) converted to sp_potency=9.4, eff1 (damage) to '
          'sp_potency=37.4 (both user-reviewed, mismatched rows) - replaces the bonus_coefficients(direct=0.4) '
          'call below (removed; this is a brand-new custom id with no stock-dump row to retire, unlike '
          'Circle of Healing). '
          'Divine Star\'s heal/damage pulse (docs/reworks/priest-disc-rework.md: "100 (0.4 spellpower coeff) healing/damage"). Cast by the owning priest directly at whichever specific unit npc_pri_divine_star (spell_priest_new.cpp) finds newly within its own small pulse radius as it travels out and back - an explicit single-unit target per cast (owner->CastSpell(unit, 200134, true)), not a native AoE dest-area query. TARGET_UNIT_TARGET_ALLY (21) on the heal effect and TARGET_UNIT_TARGET_ENEMY (6) on the damage effect do NOT independently no-op against an explicit single-unit target server-side - Spell::SelectImplicitTargetObjectTargets (the TARGET_REFERENCE_TYPE_TARGET/TARGET_SELECT_CATEGORY_DEFAULT path these two target types take) never consults SpellImplicitTargetInfo::GetCheckType() the way the AoE/nearby/chain/trajectory search paths do, so both effects were applying to literally every unit hit - a priest healing themselves also silently self-damaged for the same amount, and any enemy hit also got healed. Playtest bugfix (2026-09-20, "not sure if Divine Star is healing, is it being attributed correctly"): spell_pri_divine_star_pulse (spell_priest_new.cpp) now hooks OnObjectTargetSelect per effect (EFFECT_0/ally, EFFECT_1/enemy) and nulls the target WorldObject*& when the caster\'s actual IsValidAssistTarget/IsValidAttackTarget disagrees with that effect\'s intended reaction - same idiom as spell_mage_arcane_blast::ClearSelfTarget (spell_mage.cpp) for nulling a single effect\'s target without touching the other effect\'s own resolution. This also gives full manual control over per-leg hit-dedup (tracked in the creature AI, not this row) rather than fighting native AoE re-hit semantics. base_points=99 (stored -1 convention) for the tooltip\'s 100; coeff_weight=0.4 matches the design doc\'s spellpower coefficient but is passthrough metadata only (lib/build.py\'s own docstring) - it never turns into a spell_bonus_data row or an EffectBonusMultiplier by itself. Confirmed live: spell_bonus_data had zero rows for 200134 and EffectBonusMultiplier_1/_2 were both 0 in spell_dbc, so every cast landed for a flat, non-scaling 100 regardless of the caster\'s spellpower. Fixed below via bonus_coefficients(), the actual mechanism (see halo_pulse_200136\'s own identical fix just above, and mage_trigger_spells.py/mage_spells.py for the established precedent - e.g. meteor_impact_200096, burnout_explosion_200116) that emits the spell_bonus_data row SpellMgr::GetSpellBonusData reads (both SpellDamageBonusDone and SpellHealingBonusDone key off the same direct_bonus column, so one row covers both effects). "Healing reduced beyond 6 targets": npc_pri_divine_star tracks a cast-wide (both legs) count of distinct allies healed and, once that count exceeds 6, casts the heal via CastCustomSpell/SPELLVALUE_BASE_POINT0 with a reduced amount instead of this row\'s own base_points - default falloff 10% per target beyond 6, compounding (retail\'s own value; docs/reworks/priest-disc-rework.md doesn\'t specify a curve, flagged as playtest-tunable). No RangeIndex/range concern: the owner casts this triggered (bypasses range checks) at the missile\'s live position, which may be well outside the caster\'s own melee range. SpellVisualID_1=90013 is the yellow burst impact kit patch_priest_vfx_models.py mints (ChestEffect -> Priest_DivineStar_Impact_Yellow, mined from Ascension\'s client) - the missile\'s own travelling orb model is wired separately, on the creature_template row, not here. DefenseType 0 -> 1 (2026-11-01, potency audit fix F8): DmgClass NONE made SpellDamageBonusDone / SpellHealingBonusDone return the bare base, so the generated spell power coefficient never applied; MAGIC lets it through (and allows spell crit).'
          ' Effect 0 (heal) sp_potency 9.4 -> 28.2 (2026-11-15, balance round 2 on the Normal-tier kits, user ruling: Divine Star +200%; the heal only - the damage half eff1 is unchanged, healer balance).'
          ' Effect 0 sp_potency 28.2 -> 25.493 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Discipline x0.904).'
          ' Effect 1 sp_potency 37.4 -> 32.538 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Divine Star damage x0.87 (Disc/Holy shared)).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'Description_Lang_Mask': 0, 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellLevel': 32, 'SpellPriority': 50, 'SpellVisualID_1': 90013, 'SpellClassMask_3': _masks.DIVINE_STAR, 'DefenseType': 1},
)
scripted_by(divine_star_pulse_200134, 'spell_pri_divine_star_pulse')


halo_pulse_200136 = spell(
    id=200136,
    name='Halo',
    school=School.HOLY,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=47.855, potency_kind='heal', implicit_target_a=21),
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=65.076, potency_kind='direct', implicit_target_a=6),
    ],
    spell_icon_id=90102,
    coeff_weight=0.526,
    notes='Potency system P5-Priest: eff0 (heal) converted to sp_potency=18.9, eff1 (damage) to '
          'sp_potency=74.8 (both user-reviewed, mismatched rows) - replaces the bonus_coefficients(direct=0.526) '
          'call below (removed; brand-new custom id, no stock-dump row to retire). '
          'Halo\'s heal/damage pulse (docs/reworks/priest-disc-rework.md: "200 (0.526 spellpower coeff) healing/damage"). Cast by the owning priest directly at whichever specific unit spell_pri_halo (AuraScript on 200135, spell_priest_new.cpp) finds newly crossed by the expanding ring on each periodic tick - same explicit-single-unit-target "ally heals / enemy damages" idiom as Divine Star\'s pulse (200134, priest_trigger_spells.py); see that spell\'s own notes for why this sidesteps native-AoE re-hit dedup problems entirely. base_points=199 (stored -1 convention) for the tooltip\'s 200; coeff_weight=0.526 matches the design doc. Playtest bugfix (2026-09-20, "Halo is also not healing either or its not being attributed correctly") - two independent bugs, same shape as Divine Star\'s own pulse (200134, see its notes just above for the full mechanism writeup): (1) TARGET_UNIT_TARGET_ALLY (21, EFFECT_0/HEAL) and TARGET_UNIT_TARGET_ENEMY (6, EFFECT_1/SCHOOL_DAMAGE) do NOT independently gate against an explicit single-unit target - Spell::SelectImplicitTargetObjectTargets never consults each effect\'s own check type for this target-reference path, so both effects landed on every unit the ring touched regardless of reaction (an ally took damage alongside the heal; an enemy got healed alongside the damage) - fixed by spell_pri_halo_pulse (spell_priest_new.cpp), same OnObjectTargetSelect-nulling idiom as spell_pri_divine_star_pulse. (2) coeff_weight alone is passthrough metadata only (lib/build.py\'s own docstring) - it never turns into a spell_bonus_data row or an EffectBonusMultiplier by itself, unlike what its name suggests. Confirmed live: spell_bonus_data had zero rows for 200136 and EffectBonusMultiplier_1/_2 were both 0 in spell_dbc, so every cast landed for a flat, non-scaling ~200 regardless of the caster\'s spellpower. Fixed by calling bonus_coefficients() below, the actual mechanism (see mage_trigger_spells.py/mage_spells.py for the established precedent - e.g. meteor_impact_200096, burnout_explosion_200116) that emits the spell_bonus_data row SpellMgr::GetSpellBonusData reads. DefenseType 0 -> 1 (2026-11-01, potency audit fix F8): DmgClass NONE made SpellDamageBonusDone / SpellHealingBonusDone return the bare base, so the generated spell power coefficient never applied; MAGIC lets it through (and allows spell crit).'
          ' Effect 0 (heal) sp_potency 18.9 -> 56.7 (2026-11-15, balance round 2 on the Normal-tier kits, user ruling: Halo +200%; the heal only - the damage half eff1 is unchanged, healer balance).'
          ' Effect 0 sp_potency 56.7 -> 47.855 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Holy Priest x0.844).'
          ' Effect 1 sp_potency 74.8 -> 65.076 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Halo damage x0.87 (Disc/Holy shared)).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'Description_Lang_Mask': 0, 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellLevel': 52, 'SpellPriority': 50, 'SpellClassMask_3': _masks.HALO, 'DefenseType': 1},
)
scripted_by(halo_pulse_200136, 'spell_pri_halo_pulse')


leap_of_faith_jump_200138 = spell(
    id=200138,
    name='Leap of Faith',
    school=School.HOLY,
    cast_time_ms=0,
    effects=[
        Effect(type=42, implicit_target_a=87),
    ],
    spell_icon_id=90103,
    notes='Leap of Faith\'s landing effect - SPELL_EFFECT_JUMP_DEST (type 42), TARGET_DEST_DEST (87, "the explicit dest this cast was given"). Mirrors DK Death Grip\'s own jump spell (57604, source/spells/npc.csv, pulled-from-client data) field-for-field, a known-working spline-jump in this exact engine build: base_points left unset (stored -1 convention -> live 0, matching 57604\'s own -1), Speed=50000.0 and EffectMiscValueB_1=150 copied verbatim from 57604\'s raw_overrides rather than guessed. spell_pri_leap_of_faith (spell_priest_new.cpp) casts this on the pulled ally at a point near the caster - target->CastSpell(destX, destY, destZ, 200138, true), same call shape as spell_dk_death_grip::HandleDummy\'s target->CastSpell(gripPos..., 57604, true) - direction reversed from Death Grip (the destination is near the *caster*, pulling the ally to the priest, not the other way around), so they land offset rather than stacked exactly on top of the caster.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'Description_Lang_Mask': 0, 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'Speed': 50000.0, 'EffectMiscValueB_1': 150, 'Targets': 64, 'SpellClassMask_3': _masks.LEAP_OF_FAITH},
)


void_eruption_buff_200140 = spell(
    id=200140,
    name='Voidform',
    school=School.SHADOW,
    cast_time_ms=0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=90104,
    notes='Void Eruption\'s self-buff (docs/reworks/priest-shadow-rework.md: "increases your periodic Shadow damage by 10% for 10 sec, with the duration increased by 0.5 sec for each enemy hit... the 0.5 sec per enemy hit extends the buff duration, not the percentage"). No native WotLK AuraType computes "+X% periodic damage done" - SPELL_AURA_DUMMY (marker-aura-by-icon idiom, .claude/skills/class-rework Phase 3) read by Priest::ApplyDoneDamagePctMods (PriestMechanics.cpp) via caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_PRIEST, <this spell\'s own SpellIconID>, EFFECT_0). base_points=9 (stored -1 convention) for +10%. Reuses retail\'s own name for this buff ("Voidform") since the design doc doesn\'t name it, matching the mined icon (spell_priest_voidform.blp - no exact "voideruption" icon exists in the Ascension source archive; retail shares this icon between the spell and its buff anyway, see docs/ascension-asset-mining.md). Duration extension (+0.5s per enemy hit) is applied by spell_pri_void_eruption (spell_priest_new.cpp) via CastCustomSpell/SPELLVALUE_AURA_DURATION after counting hits, not expressible in this row\'s own static duration_ms (10000 here is the base/minimum, 0 enemies hit).',
    raw_overrides={'SpellClassSet': 0, 'Name_Lang_Mask': 16712190, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Periodic Shadow damage increased by $s1%.', 'AuraDescription_Lang_Mask': 16712188, 'AuraDescription_Lang_enUS': 'Periodic Shadow damage increased by $s1%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50},
)


divine_hymn_64844 = spell(
    id=64844,
    name='Divine Hymn',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    range_yards=40.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=15.952, potency_kind='heal', implicit_target_a=22, implicit_target_b=30, radius_yards=40.0),
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=22, implicit_target_b=30, apply_aura=AuraType.MOD_HEALING_PCT, misc_value=127, radius_yards=40.0),
    ],
    spell_icon_id=2845,
    coeff_weight=0.2,
    notes='Priest baseline rework (docs/reworks/priest-disc-rework.md): migrated out of the legacy source/spells/npc.csv (a pulled-from-client row; that row is deleted in the same change - generate.py would otherwise see this ID declared twice) into this DSL package so it can take coeff_weight/raw_overrides cleanly like every other spell here. implicit_target_a=22/implicit_target_b=30 (TARGET_UNIT_SRC_AREA_ALLY/TARGET_UNIT_PARTY, unchanged from the pulled data) - triggered every tick by 64843\'s own PERIODIC_TRIGGER_SPELL aura (priest_spells.py\'s divine_hymn_64843), cast by the priest each tick, landing on everyone within 40 yds. Old design capped this at the 3 lowest-health targets in spell_pri_divine_hymn::FilterTargets (spell_priest.cpp) - that resize(3) is deleted in the same change (its RaidCheck filter is kept); new design heals everyone in range. Healing-taken buff, on this row\'s own APPLY_AURA effect: duration_ms 8000->15000 (this row\'s own duration governs the aura, independent of 64843\'s trigger cadence), 10%->4% per application (base_points 9->3, stored -1 convention), and CumulativeAura=5 added to raw_overrides so it stacks (the pulled data had none, meaning the old buff just refreshed at a flat 10% - default stack cap of 5 is a first-pass tunable, one full channel\'s worth of ticks, not specified in the design doc). '
          'Potency system P5-Priest: eff0 (heal) converted to sp_potency=18.9 (user-reviewed, mismatched row) - replaces the hand-set EffectBonusMultiplier_1=0.2/coeff_weight=0.2 tuning; eff1 (healing-taken buff) is a flat percent, untouched. SpellLevel/BaseLevel set to 60 (matching parent cast spell 64843\'s own level) since potency requires one and this trigger-only spell never had one before.'
          ' sp_potency 18.9 -> 15.952 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Holy Priest x0.844).',
    raw_overrides={'AttributesEx': 136, 'AttributesEx2': 1073741828, 'AttributesEx4': 128, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Healing received increased by $s2%.', 'CastingTimeIndex': 1, 'Description_Lang_Mask': 0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712188, 'Name_Lang_Mask': 16712190, 'ProcChance': 101, 'SpellClassMask_3': 4, 'SpellClassSet': 6, 'SpellLevel': 60, 'SpellVisualID_1': 13751, 'CumulativeAura': 5},
)
unbind_bonus_coefficients(divine_hymn_64844)  # stale spell_bonus_data row overrode the potency coefficient (D1)


# --- Pulled from stock data via pull_dsl.py for the Disc pass (priest-rework.DISC.md WP-0
# step 1) - none of these are player-castable, all edited in place by WP-A. ---

# Priest Discipline rework (docs/reworks/priest-disc-rework.md (1,2), DISC.md's talent table):
# Martyrdom is rebuilt from "chance to gain Focused Casting after a melee/ranged crit" into "when
# you fall below 75% health, gain +5/10% healing done for 10 sec, at most once per 30 sec". The
# rank rows keep only a SPELL_AURA_DUMMY carrying the tuned percentage (read by
# spell_pri_martyrdom's OnProc, which casts martyrdom_buff_200145 with it as BP0); the old
# PROC_TRIGGER_SPELL -> 14743/27828 effect and the stock melee/ranged-crit ProcTypeMask (680) are
# gone - the trigger condition is now the spell_proc row below (PROC_FLAG_TAKEN_DAMAGE, 30 s ICD)
# plus the script's own "crossed the 75% threshold on this hit" CheckProc. Stored base_points are
# live-minus-1 (die_sides 1, PLAN §3.5).
_MARTYRDOM_NOTE = (
    'Discipline rework (1,2): reworked from Focused Casting to a below-75%-health healing buff. '
    'eff1 is now a DUMMY carrying the rank percentage; ProcTypeMask cleared, trigger moved to the '
    'spell_proc row (PROC_FLAG_TAKEN_DAMAGE, chance 100, 30 s cooldown) + spell_pri_martyrdom.'
)


martyrdom_14531 = spell(
    id=14531,
    name='Martyrdom',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=4, implicit_target_a=1),
    ],
    spell_icon_id=100,
    notes=_MARTYRDOM_NOTE,
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 0, 'ProcChance': 100, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When you fall below 75% health, you gain Martyrdom, increasing your healing done by 5% for 10 sec.  Triggers on crossing the threshold and cannot occur more than once every 30 sec.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0},
)


martyrdom_14774 = spell(
    id=14774,
    name='Martyrdom',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=9, implicit_target_a=1),
    ],
    spell_icon_id=100,
    notes=_MARTYRDOM_NOTE,
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 0, 'ProcChance': 100, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'When you fall below 75% health, you gain Martyrdom, increasing your healing done by 10% for 10 sec.  Triggers on crossing the threshold and cannot occur more than once every 30 sec.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0},
)
scripted_by(martyrdom_14531, 'spell_pri_martyrdom')
scripted_by(martyrdom_14774, 'spell_pri_martyrdom')
# One spell_proc row for the whole rank chain, declared on the NEGATIVE first-rank id (-14531 =
# "this spell and every rank in its spell_ranks chain" - the same form the live stock row already
# uses, and the same form mage_trigger_spells.py's `procs_on(-44445, ...)` uses). This is load-
# bearing, not cosmetic: SpellMgr::LoadSpellProcs (SpellMgr.cpp) expands a negative row across the
# chain first (InnoDB returns the table in signed-PK order, so negatives are read before
# positives) and then rejects any later row for a spell already in the map with
# "has duplicate entry in the table". A pair of positive 14531/14774 rows would therefore be
# silently discarded while the stock -14531 row kept winning. Chance is given explicitly here, so
# the per-rank DBC ProcChance is not consulted.
procs_on(-14531, proc_flags=PROC_FLAG_TAKEN_DAMAGE, chance=100, cooldown_ms=30000)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (2,0)): the mana-regen-while-casting
# effect (SPELL_AURA_MOD_MANA_REGEN_INTERRUPT, 134) keeps its stock slot but is retuned to the
# spec's exact 16/33/50% - the stock rows stored 16/32/49, i.e. live 17/33/50 (base_points is
# live-minus-1 with die_sides 1, PLAN §3.5), so only rank 1 actually moves. Rank 3 additionally
# carries the capstone: SPELL_AURA_MOD_RATING_FROM_STAT (220) with EffectMiscValue = 1792
# (1<<CR_CRIT_MELEE | 1<<CR_CRIT_RANGED | 1<<CR_CRIT_SPELL - the generalized crit-rating mask from
# PLAN §1) and EffectMiscValueB_2 = 4 (STAT_SPIRIT), granting 15% of Spirit as crit rating.
_MEDITATION_NOTE = (
    'Discipline rework (2,0): retuned to the spec\'s 16/33/50% (stock stored values were live '
    '17/33/50); rank 3 gains the capstone MOD_RATING_FROM_STAT (220, misc 1792 = all three '
    'CR_CRIT_* bits, EffectMiscValueB_2 = STAT_SPIRIT) at 15% of Spirit.'
)


meditation_14521 = spell(
    id=14521,
    name='Meditation',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=15, implicit_target_a=1, apply_aura=AuraType.MOD_MANA_REGEN_INTERRUPT),
    ],
    spell_icon_id=44,
    notes=_MEDITATION_NOTE,
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Allows 16% of your mana regeneration to continue while casting.  Does not stack with other mana regeneration talents.\n\n|cFF9D9D9DCapstone Bonus: Your spell critical strike rating is increased by 15% of your Spirit.|r', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


meditation_14776 = spell(
    id=14776,
    name='Meditation',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=32, implicit_target_a=1, apply_aura=AuraType.MOD_MANA_REGEN_INTERRUPT),
    ],
    spell_icon_id=44,
    notes=_MEDITATION_NOTE,
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Allows 33% of your mana regeneration to continue while casting.  Does not stack with other mana regeneration talents.\n\n|cFF9D9D9DCapstone Bonus: Your spell critical strike rating is increased by 15% of your Spirit.|r', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


meditation_14777 = spell(
    id=14777,
    name='Meditation',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=49, implicit_target_a=1, apply_aura=AuraType.MOD_MANA_REGEN_INTERRUPT),
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.MOD_RATING_FROM_STAT, misc_value=1792),
    ],
    spell_icon_id=44,
    notes=_MEDITATION_NOTE,
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectMiscValueB_2': 4, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Allows 50% of your mana regeneration to continue while casting.  Does not stack with other mana regeneration talents.\n\nCapstone Bonus: Your spell critical strike rating is increased by 15% of your Spirit.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (4,1)): Mental Strength goes from a
# 5-rank pure-Intellect talent to a 3-rank one with three effects - +3/6/10% Intellect
# (MOD_TOTAL_STAT_PERCENTAGE, misc 3 = STAT_INTELLECT), +2/4/6% of Intellect as crit rating
# (MOD_RATING_FROM_STAT 220, misc 1792 = the three CR_CRIT_* bits per PLAN §1, EffectMiscValueB_2 =
# 3 = STAT_INTELLECT), and -1/2/3% magic damage taken (MOD_DAMAGE_PERCENT_TAKEN 87, misc 126 = every
# school except Physical). Ranks 4-5 (18554/18555) are orphaned by priest_talents.py's 3-rank
# ranks=[...] and are deliberately left undeclared. Stored base_points are live-minus-1 (PLAN §3.5),
# which for the negative effect means live -1% -> stored -2.
_MENTAL_STRENGTH_NOTE = (
    'Discipline rework (4,1): trimmed to 3 ranks and rebuilt as Intellect % + crit-rating-from-'
    'Intellect + magic damage taken reduction. Ranks 18554/18555 orphaned.'
)


mental_strength_18551 = spell(
    id=18551,
    name='Mental Strength',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=3),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.MOD_RATING_FROM_STAT, misc_value=1792),
        Effect(type=EffectType.APPLY_AURA, base_points=-2, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
    ],
    spell_icon_id=139,
    notes=_MENTAL_STRENGTH_NOTE,
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectMiscValueB_2': 3, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your total Intellect by 3% and your critical strike rating by 2% of your Intellect.  Reduces all magic damage taken by 1%.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)


mental_strength_18552 = spell(
    id=18552,
    name='Mental Strength',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=3),
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=AuraType.MOD_RATING_FROM_STAT, misc_value=1792),
        Effect(type=EffectType.APPLY_AURA, base_points=-3, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
    ],
    spell_icon_id=139,
    notes=_MENTAL_STRENGTH_NOTE,
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectMiscValueB_2': 3, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your total Intellect by 6% and your critical strike rating by 4% of your Intellect.  Reduces all magic damage taken by 2%.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)


mental_strength_18553 = spell(
    id=18553,
    name='Mental Strength',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=3),
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.MOD_RATING_FROM_STAT, misc_value=1792),
        Effect(type=EffectType.APPLY_AURA, base_points=-4, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
    ],
    spell_icon_id=139,
    notes=_MENTAL_STRENGTH_NOTE,
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectMiscValueB_2': 3, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your total Intellect by 10% and your critical strike rating by 6% of your Intellect.  Reduces all magic damage taken by 3%.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (6,0)): the stock "after taking a
# critical hit you gain Focused Will" proc (eff1 PROC_TRIGGER_SPELL -> 45237/45241/45242) is cut
# entirely; the flat crit stays but moves from SPELL_AURA_MOD_SPELL_CRIT_CHANCE (57) to
# SPELL_AURA_MOD_CRIT_PCT (290, all crit - PLAN §1's generalized-stats row) at the same 1/2/3%.
# Rank 3 alone gains the capstone marker (eff1 DUMMY, amount 5 = the % chance) that
# spell_pri_focused_will's OnProc hangs off. Stock ProcTypeMask 139944 (the melee/ranged/spell
# taken-crit mask) is cleared - the trigger is now the spell_proc row below.
_FOCUSED_WILL_NOTE = (
    'Discipline rework (6,0): taken-crit proc removed, crit effect generalized to MOD_CRIT_PCT '
    '(290) at 1/2/3%, rank 3 gains the Empowered Penance capstone (DUMMY marker + spell_proc on '
    'Flash Heal/Greater Heal casts at 5%).'
)


focused_will_45234 = spell(
    id=45234,
    name='Focused Will',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        ApplyAura(AuraType.MOD_CRIT_PCT, base_points=0, implicit_target_a=1),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
    ],
    spell_icon_id=2215,
    notes=_FOCUSED_WILL_NOTE + (
        ' New eff3: SPELLMOD_CRITICAL_CHANCE +10% on Prayer of Healing (base_points 9) '
        '(2026-11-01, DPS balance pass 1031 round R4, user ruling: Disc Priest output, "increase Prayer of Healing '
        'crit rate"); ranks 10/20/30%. Disc-only by construction (Holy builds never reach (6,0)), so '
        'Holy\'s Prayer of Healing is unchanged. A spellmod effect does nothing on proc '
        '(AuraEffect::HandleProc default case), so the -45234 spell_proc row is unaffected. '
        'SpellClassSet 0 -> 6 so the new SpellMod stays on priest spells (lint '
        'check_family_zero_spellmods).'
    ),
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 0, 'ProcChance': 100, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your spell critical effect chance by 1%, and the critical effect chance of your Prayer of Healing by an additional $s3%.\n\n|cFF9D9D9DCapstone Bonus: Your Flash Heal and Greater Heal have a 5% chance to empower your next Penance. Empowered Penance fires additional bolts at allies near your target, applying Divine Aegis to each. Lasts 30 sec, does not stack, consumed on use.|r', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskC_1': _masks.POH, 'SpellClassSet': 6, 'EffectBonusMultiplier_1': 1.0},
)


focused_will_45243 = spell(
    id=45243,
    name='Focused Will',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        None,
        ApplyAura(AuraType.MOD_CRIT_PCT, base_points=1, implicit_target_a=1),
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
    ],
    spell_icon_id=2215,
    notes=_FOCUSED_WILL_NOTE + (
        ' New eff3: SPELLMOD_CRITICAL_CHANCE +20% on Prayer of Healing (base_points 19) '
        '(2026-11-01, DPS balance pass 1031 round R4, user ruling: Disc Priest output, "increase Prayer of Healing '
        'crit rate"); ranks 10/20/30%. Disc-only by construction (Holy builds never reach (6,0)), so '
        'Holy\'s Prayer of Healing is unchanged. A spellmod effect does nothing on proc '
        '(AuraEffect::HandleProc default case), so the -45234 spell_proc row is unaffected. '
        'SpellClassSet 0 -> 6 so the new SpellMod stays on priest spells (lint '
        'check_family_zero_spellmods).'
    ),
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 0, 'ProcChance': 100, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your spell critical effect chance by 2%, and the critical effect chance of your Prayer of Healing by an additional $s3%.\n\n|cFF9D9D9DCapstone Bonus: Your Flash Heal and Greater Heal have a 5% chance to empower your next Penance. Empowered Penance fires additional bolts at allies near your target, applying Divine Aegis to each. Lasts 30 sec, does not stack, consumed on use.|r', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskC_1': _masks.POH, 'SpellClassSet': 6, 'EffectBonusMultiplier_1': 1.0},
)


focused_will_45244 = spell(
    id=45244,
    name='Focused Will',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=4, implicit_target_a=1),
        ApplyAura(AuraType.MOD_CRIT_PCT, base_points=2, implicit_target_a=1),
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
    ],
    spell_icon_id=2215,
    notes=_FOCUSED_WILL_NOTE + (
        ' New eff3: SPELLMOD_CRITICAL_CHANCE +30% on Prayer of Healing (base_points 29) '
        '(2026-11-01, DPS balance pass 1031 round R4, user ruling: Disc Priest output, "increase Prayer of Healing '
        'crit rate"); ranks 10/20/30%. Disc-only by construction (Holy builds never reach (6,0)), so '
        'Holy\'s Prayer of Healing is unchanged. A spellmod effect does nothing on proc '
        '(AuraEffect::HandleProc default case), so the -45234 spell_proc row is unaffected. '
        'SpellClassSet 0 -> 6 so the new SpellMod stays on priest spells (lint '
        'check_family_zero_spellmods).'
    ),
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 0, 'ProcChance': 100, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases your spell critical effect chance by 3%, and the critical effect chance of your Prayer of Healing by an additional $s3%.\n\nCapstone Bonus: Your Flash Heal and Greater Heal have a 5% chance to empower your next Penance. Empowered Penance fires additional bolts at allies near your target, applying Divine Aegis to each. Lasts 30 sec, does not stack, consumed on use.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectSpellClassMaskC_1': _masks.POH, 'SpellClassSet': 6, 'EffectBonusMultiplier_1': 1.0},
)
scripted_by(focused_will_45244, 'spell_pri_focused_will')
# Negative (whole-rank-chain) spell_proc row - see the -14531 comment above for why a positive
# per-rank row would be silently dropped in favour of the live stock -45234 row. Ranks 1-2 do get
# the same proc entry as a side effect, but they carry no DUMMY effect and no script, so nothing
# happens for them. Phase CAST (not HIT): the capstone keys off casting Flash Heal/Greater Heal.
procs_on(-45234, proc_flags=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=6,
         family_mask=(_masks.FLASH_HEAL | _masks.GREATER_HEAL, 0, 0),
         spell_phase_mask=PROC_SPELL_PHASE_CAST, chance=5)


# Priest Discipline rework (docs/reworks/priest-disc-rework.md (9,1)): the three Borrowed Time
# haste buffs go from SPELL_AURA_MOD_CASTING_SPEED_NOT_STACK (65, cast haste only) to
# SPELL_AURA_MELEE_SLOW (193 - misnamed in the C++ enum; it is the generalized cast+melee+ranged
# haste aura Bloodlust itself uses, HandleModCombatSpeedPct above SpellAuraEffects.cpp:4762), per
# PLAN §1's generalized-stats row, and are retuned 5/10/15% -> 7/14/20% (stored 6/13/19, PLAN
# §3.5). EffectMiscValue is unused by that handler, so the stock 14 is dropped.
_BORROWED_TIME_BUFF_NOTE = (
    'Discipline rework (9,1): haste aura generalized 65 -> 193 (cast + melee + ranged) and '
    'retuned to 7/14/20%.'
)


borrowed_time_59887 = spell(
    id=59887,
    name='Borrowed Time',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=100.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=6, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
    ],
    spell_icon_id=2899,
    notes=_BORROWED_TIME_BUFF_NOTE,
    raw_overrides={'AttributesEx2': 4, 'AttributesEx4': 64, 'CastingTimeIndex': 1, 'ProcTypeMask': 81920, 'ProcChance': 100, 'ProcCharges': 1, 'BaseLevel': 10, 'SpellLevel': 10, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': 6144, 'EffectSpellClassMaskA_2': 4, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'Description_Lang_enUS': 'Grants spell haste for your next spell after casting Power Word: Shield.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': '7% spell haste until next spell cast.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_3': 1056, 'DefenseType': 1, 'PreventionType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


borrowed_time_59888 = spell(
    id=59888,
    name='Borrowed Time',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=100.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=13, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
    ],
    spell_icon_id=2899,
    notes=_BORROWED_TIME_BUFF_NOTE,
    raw_overrides={'AttributesEx2': 4, 'AttributesEx4': 64, 'CastingTimeIndex': 1, 'ProcTypeMask': 81920, 'ProcChance': 100, 'ProcCharges': 1, 'BaseLevel': 10, 'SpellLevel': 10, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': 6144, 'EffectSpellClassMaskA_2': 4, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'Description_Lang_enUS': 'Grants spell haste for your next spell after casting Power Word: Shield.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': '14% spell haste until next spell cast.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_3': 1056, 'DefenseType': 1, 'PreventionType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


borrowed_time_59889 = spell(
    id=59889,
    name='Borrowed Time',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=100.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
    ],
    spell_icon_id=2899,
    notes=_BORROWED_TIME_BUFF_NOTE,
    raw_overrides={'AttributesEx2': 4, 'AttributesEx4': 64, 'CastingTimeIndex': 1, 'ProcTypeMask': 81920, 'ProcChance': 100, 'ProcCharges': 1, 'BaseLevel': 10, 'SpellLevel': 10, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': 6144, 'EffectSpellClassMaskA_2': 4, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'Description_Lang_enUS': 'Grants spell haste for your next spell after casting Power Word: Shield.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': '20% spell haste until next spell cast.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_3': 1056, 'DefenseType': 1, 'PreventionType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


grace_47930 = spell(
    id=47930,
    name='Grace',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=12000,
    effects=[
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=21, apply_aura=AuraType.MOD_HEALING_RECEIVED),
    ],
    spell_icon_id=2819,
    notes='Discipline rework baseline edit (DISC.md "Baseline spell edits"): duration 15 s -> 12 s. Stays the 3%-per-stack, 3-stack buff and is now triggered only by Grace rank 3 (grace_200163); ranks 1-2 trigger the 1%/2% clones 200164/200165. The EffectSpellClassMaskB_* bytes are load-bearing and untouched: SPELL_AURA_MOD_HEALING_RECEIVED (283) is filtered through AuraEffect::IsAffectedOnSpell in Unit::SpellHealingBonusTaken, so those dwords are what restricts the bonus to the priest\'s own healing spells.',
    raw_overrides={'AttributesEx3': 262272, 'AttributesEx5': 32, 'AttributesEx7': 268435456, 'CastingTimeIndex': 1, 'ProcChance': 101, 'RangeIndex': 1, 'CumulativeAura': 3, 'EquippedItemClass': -1, 'EffectDieSides_1': 1, 'EffectBasePoints_1': -1, 'EffectSpellClassMaskA_1': 64, 'EffectSpellClassMaskB_1': 423894593, 'EffectSpellClassMaskB_2': 65572, 'EffectSpellClassMaskB_3': 2147500036, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_enUS': 'Increases all healing received from the Priest by 3%.  Stacks up to 3 times.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Increases all healing received by the Priest by $s2%.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_3': 1.0},
)


renewed_hope_63944 = spell(
    id=63944,
    name='Renewed Hope',
    school=School.HOLY,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=30000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-2, implicit_target_a=21, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN),
    ],
    spell_icon_id=329,
    notes=(
        'Renewed Hope (7,0) rank 1\'s PW:S-target debuff. Post-audit fix (talent-tooltip-audit, '
        '2026-09-21): this row was pulled from existing data with apply_aura=DUMMY (4) and '
        'misc_value=8063 - grepping the whole engine for "8063" finds no handler anywhere, so the '
        '"reduced damage" this spell\'s own tooltip claimed never actually reduced anything; it was '
        'a cosmetic-only buff. Switched to MOD_DAMAGE_PERCENT_TAKEN (87, the same native aura Power '
        'Word: Barrier already uses for its own -20%) so the reduction is real with no C++ needed. '
        'Retuned to the design doc\'s 1% (stored -2, die_sides=1 default) / 30 sec (was a pulled-data '
        '-3%/60s that matched neither the doc\'s 1/2% nor 30 sec). Rank 2 gets its own row, '
        'renewed_hope_target_debuff_200168, since one shared buff spell cannot express two '
        'different percentages - see 57472 (rank 2) for why its trigger_spell points there instead '
        'of here. Review fix (disc-review-fixes, 2026-09-21): implicit_target_a was 56 '
        '(TARGET_UNIT_CASTER_AREA_RAID, radius 100) - a leftover from the pulled-data row - which '
        'buffed the whole raid on every Power Word: Shield cast regardless of Renewed Hope, making '
        'both this spell and the hand-applied cast on Greater PW:S extra targets '
        '(spell_pri_power_word_shield::HandleGreaterShield) pointless. 21 (TARGET_UNIT_TARGET_ALLY) '
        'matches the design doc ("Your Power Word: Shield target takes...reduced damage") and lets '
        '57470/57472\'s own PROC_TRIGGER_SPELL apply it to just the shield target.'
    ),
    raw_overrides={'AttributesEx2': 4, 'AttributesEx6': 67108864, 'CastingTimeIndex': 1, 'ProcChance': 101, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': 6144, 'EffectSpellClassMaskA_2': 65536, 'EffectSpellClassMaskB_1': 1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'Description_Lang_enUS': 'Increases the critical effect chance of your Flash Heal, Greater Heal and Penance (Heal) spells on targets afflicted by the Weakened Soul effect, and you have a chance to reduce damage taken by your Power Word: Shield target.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Reduces damage taken by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)
# Stock spell_gen_damage_reduction_aura cast 68066 (a flat -3%, shared with Blessing of Sanctuary/
# Vigilance) from 63944's stock DUMMY eff1. The reduction is now 63944's own MOD_DAMAGE_PERCENT_TAKEN
# (1%, 200168 2%), so that handler is retired; 20911/25899 keep their stock binding.
unbind_script(renewed_hope_63944, 'spell_gen_damage_reduction_aura')


renewed_hope_target_debuff_200168 = spell(
    id=200168,
    name='Renewed Hope',
    school=School.HOLY,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=30000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-3, implicit_target_a=21, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN),
    ],
    spell_icon_id=329,
    notes=(
        'Renewed Hope (7,0) rank 2\'s own PW:S-target debuff - a clone of 63944 (rank 1\'s row, see '
        'its notes) at 2% (stored -3) instead of 1%, minted from DISC.md\'s spare 200168-200171 '
        "block since a single shared buff spell can't hold two different percentages. Bound as "
        "57472's (rank 2) PROC_TRIGGER_SPELL trigger_spell in place of 63944. Review fix "
        "(disc-review-fixes, 2026-09-21): same implicit_target_a fix as 63944 (56/raid -> "
        "21/TARGET_UNIT_TARGET_ALLY) - see that row's notes for why."
    ),
    raw_overrides={'AttributesEx2': 4, 'AttributesEx6': 67108864, 'CastingTimeIndex': 1, 'ProcChance': 101, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': 6144, 'EffectSpellClassMaskA_2': 65536, 'EffectSpellClassMaskB_1': 1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'Description_Lang_enUS': 'Increases the critical effect chance of your Flash Heal, Greater Heal and Penance (Heal) spells on targets afflicted by the Weakened Soul effect, and you have a chance to reduce damage taken by your Power Word: Shield target.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Reduces damage taken by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


divine_aegis_47753 = spell(
    id=47753,
    name='Divine Aegis',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=100.0,
    duration_ms=6000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=21, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=127,
            potency_excluded="this row's own notes already document it: the amount is always "
                              "supplied by spell_pri_divine_aegis via CastCustomSpell (Mastery/crit "
                              "heal math), never by this row's own base_points (D2/F8) - P5-Priest."),
    ],
    spell_icon_id=2820,
    notes='Discipline rework baseline edit (DISC.md "Baseline spell edits"): absorb duration 12 s -> 6 s. Nothing else changes - the amount is always supplied by spell_pri_divine_aegis via CastCustomSpell, never by this row\'s own base_points.',
    raw_overrides={'AttributesEx2': 2621440, 'AttributesEx3': 67108864, 'AttributesEx4': 1048576, 'CastingTimeIndex': 1, 'InterruptFlags': 8, 'ProcChance': 101, 'BaseLevel': 1, 'SpellLevel': 1, 'EquippedItemClass': -1, 'SpellVisualID_1': 10895, 'SpellPriority': 50, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Critical heals create a protective shield on the target, absorbing a percentage of the amount healed.  Lasts $d.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Absorbs damage.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_2': 16781312, 'SpellClassMask_3': 1024, 'DefenseType': 1, 'PreventionType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0},
)


rapture_47755 = spell(
    id=47755,
    name='Rapture',
    school=School.HOLY,
    attributes=671350784,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=100.0,
    effects=[
        Effect(type=EffectType.ENERGIZE, implicit_target_a=1),
    ],
    spell_icon_id=2894,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 536870912, 'CastingTimeIndex': 1, 'BaseLevel': 1, 'SpellLevel': 1, 'DurationIndex': 0, 'EquippedItemClass': -1, 'SpellVisualID_1': 12495, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_enUS': 'When your Power Word: Shield is completely absorbed or dispelled you are instantly energized with 2.5% of your total mana, and you have a chance to energize your shielded target with $47537s1% total mana, $/10;63653s1 rage, $63655s1 energy or $/10;63652s1 runic power. This effect can only occur once every $63853d.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)


rapture_63654 = spell(
    id=63654,
    name='Rapture',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=134217728,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    effects=[
        Effect(type=EffectType.ENERGIZE, base_points=-1, implicit_target_a=21),
    ],
    spell_icon_id=2894,
    notes='pulled from existing data',
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'BaseLevel': 60, 'SpellLevel': 60, 'DurationIndex': 0, 'EquippedItemClass': -1, 'SpellVisualID_1': 12489, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_enUS': 'When your Power Word: Shield is completely absorbed or dispelled you are instantly energized with 2.5% of your total mana, and you have a chance to energize your shielded target with $47537s1% total mana, $/10;63653s1 rage, $63655s1 energy or $/10;63652s1 runic power. This effect can only occur once every $63853d.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)


weakened_soul_6788 = spell(
    id=6788,
    name='Weakened Soul',
    school=2,
    mechanic=19,
    attributes=603979776,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=15000,
    effects=[
        Effect(type=6, die_sides=0, implicit_target_a=25, apply_aura=77, misc_value=19),
    ],
    spell_icon_id=177,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 196744, 'AttributesEx2': 4, 'CastingTimeIndex': 1, 'ProcChance': 101, 'EquippedItemClass': -1, 'SpellPriority': 50, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_enUS': "The target's soul is weakened by the force of Power Word: Shield, and cannot be shielded again for $d.", 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Cannot be affected by Power Word: Shield.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_1': 536870912, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


reflective_shield_33619 = spell(
    id=33619,
    name='Reflective Shield',
    school=2,
    attributes=134217728,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=-1,
    effects=[
        Effect(type=2, implicit_target_a=6,
            potency_excluded="percent-of-other-damage: spell_pri_power_word_shield_aura::ReflectDamage "
                              "(spell_priest.cpp) computes bp as a percent of the absorbed amount via "
                              "CastCustomSpell, never read from this row's own base_points - P5-Priest."),
    ],
    spell_icon_id=237,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx': 1160, 'AttributesEx2': 4, 'AttributesEx4': 16384, 'ShapeshiftExclude': 134217728, 'CastingTimeIndex': 1, 'ProcChance': 101, 'SpellLevel': 1, 'EquippedItemClass': -1, 'SpellVisualID_1': 8383, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_enUS': 'Causes a percentage of the damage absorbed by your Power Word: Shield to reflect back at the attacker. This damage causes no threat.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'SpellClassSet': 6, 'SpellClassMask_2': 16384, 'DefenseType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# =====================================================================================
# Priest Discipline rework - new hidden/trigger-only spells (spell block 200142-200167,
# pre-assigned in .agents/plans/priest-rework/priest-rework.DISC.md's "ID map").
#
# None of these is ever cast from a Spellbook - they are talent-rank passives, SpellMod
# buffs, absorb shells and "your next X is empowered" markers. The one player-castable
# new spell of this pass, Spirit Shell 200166, lives in priest_spells.py.
#
# Conventions used throughout (PLAN §3.5 / §3.1):
#   * base_points is the LIVE value minus 1 whenever die_sides is 1 (the default).
#     Rows whose amount is supplied at cast time by a script (CastCustomSpell with
#     SPELLVALUE_BASE_POINT0) instead set die_sides=0, so the engine does not silently
#     add 1 to the script's own number.
#   * every ADD_FLAT_MODIFIER/ADD_PCT_MODIFIER effect carries an
#     EffectSpellClassMask<letter>_<dword> on its OWN letter (A = effect 1, B = effect 2,
#     C = effect 3); an all-zero one would mean "every spell in the family".
#   * NameSubtext ("Rank N") is empty everywhere - ranks do not exist on this server.
# =====================================================================================

_DISC_PASSIVE_RAW = {
    'CastingTimeIndex': 1,
    'ProcChance': 101,
    'RangeIndex': 1,
    'EquippedItemClass': -1,
    'Name_Lang_Mask': 16712190,
    'NameSubtext_Lang_Mask': 16712190,
    'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190,
    'AuraDescription_Lang_Mask': 16712188,
    'SpellClassSet': 6,
    'EffectChainAmplitude_1': 1.0,
    'EffectChainAmplitude_2': 1.0,
    'EffectChainAmplitude_3': 1.0,
}


def _passive_raw(**extra) -> dict:
    """Shared raw_overrides for a new Discipline talent-rank passive - the same column
    shape every stock priest talent rank row carries, so the generated rows look like
    their neighbours instead of like a half-filled template."""
    row = dict(_DISC_PASSIVE_RAW)
    row.update(extra)
    return row


# --- (1,0) Reprieve, talent 352 (was Silent Resolve) ---------------------------------
# Shortens Weakened Soul by 1/2/3 sec via a SPELLMOD_DURATION flat modifier scoped to
# Weakened Soul's own family bit. A flat-ms SpellMod stores live-minus-1 exactly like a
# percentage does (cf. Soul Warding's -2001 for -2000 ms). Rank 3 adds the capstone
# marker effect that spell_pri_reprieve's OnProc hangs off; the trigger itself is the
# spell_proc row below, on rank 3's id only.
_REPRIEVE_NOTE = (
    'Discipline rework (1,0) NEW, talent id 352 repurposed from Silent Resolve. '
    'SPELLMOD_DURATION -1/-2/-3 sec on Weakened Soul; rank 3 carries the '
    'Flash Heal / Greater Heal / Penance-bolt capstone (spell_pri_reprieve).'
)

reprieve_200142 = spell(
    id=200142,
    name='Reprieve',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1001, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.DURATION),
    ],
    spell_icon_id=177,
    notes=_REPRIEVE_NOTE,
    raw_overrides=_passive_raw(
        EffectSpellClassMaskA_1=_masks.WEAKENED_SOUL,
        Description_Lang_enUS='Reduces the duration of your Weakened Soul effect by 1 sec.\n\n|cFF9D9D9DCapstone Bonus: Flash Heal and each bolt of Penance reduce the remaining duration of Weakened Soul on the healed target by 0.5 sec. Greater Heal reduces it by 2 sec. Affects only the target you healed.|r',
    ),
)


reprieve_200143 = spell(
    id=200143,
    name='Reprieve',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-2001, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.DURATION),
    ],
    spell_icon_id=177,
    notes=_REPRIEVE_NOTE,
    raw_overrides=_passive_raw(
        EffectSpellClassMaskA_1=_masks.WEAKENED_SOUL,
        Description_Lang_enUS='Reduces the duration of your Weakened Soul effect by 2 sec.\n\n|cFF9D9D9DCapstone Bonus: Flash Heal and each bolt of Penance reduce the remaining duration of Weakened Soul on the healed target by 0.5 sec. Greater Heal reduces it by 2 sec. Affects only the target you healed.|r',
    ),
)


reprieve_200144 = spell(
    id=200144,
    name='Reprieve',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-3001, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.DURATION),
        ApplyAura(AuraType.DUMMY, base_points=0, implicit_target_a=1),
    ],
    spell_icon_id=177,
    notes=_REPRIEVE_NOTE,
    raw_overrides=_passive_raw(
        EffectSpellClassMaskA_1=_masks.WEAKENED_SOUL,
        ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS,
        Description_Lang_enUS='Reduces the duration of your Weakened Soul effect by 3 sec.\n\nCapstone Bonus: Flash Heal and each bolt of Penance reduce the remaining duration of Weakened Soul on the healed target by 0.5 sec. Greater Heal reduces it by 2 sec. Affects only the target you healed.',
    ),
)
scripted_by(reprieve_200144, 'spell_pri_reprieve')
# AttributesMask 2 (PROC_ATTR_TRIGGERED_CAN_PROC) so Penance's triggered heal bolts count,
# same as Grace's own row. Phase HIT so eventInfo.GetProcTarget() is the healed unit.
procs_on(reprieve_200144, proc_flags=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=6,
         family_mask=(_masks.FLASH_HEAL | _masks.GREATER_HEAL, _masks.PENANCE_HEAL_BOLT, 0),
         spell_phase_mask=PROC_SPELL_PHASE_HIT,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)


# --- (1,2) Martyrdom buff ------------------------------------------------------------
martyrdom_buff_200145 = spell(
    id=200145,
    name='Martyrdom',
    school=School.HOLY,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT, misc_value=127),
    ],
    spell_icon_id=100,
    notes='Discipline rework (1,2): the buff spell_pri_martyrdom casts on the priest when they '
          'drop below 75% health. die_sides=0 because the amount always arrives as BP0 from '
          'CastCustomSpell (the talent rank\'s own DUMMY amount, 5 or 10) - with the default '
          'die_sides=1 the engine would silently add 1 to it.',
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Healing done is increased.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Healing done is increased.', 'SpellClassSet': 6, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# --- (2,1) Inner Focus: Mind Blast slow ----------------------------------------------
inner_focus_mind_blast_slow_200146 = spell(
    id=200146,
    name='Inner Focus',
    school=School.SHADOW,
    dispel=DispelType.MAGIC,
    mechanic=Mechanic.SNARE,
    duration_ms=5000,
    range_yards=30.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-71, mechanic=Mechanic.SNARE, implicit_target_a=6, apply_aura=AuraType.MOD_DECREASE_SPEED),
    ],
    spell_icon_id=101,
    notes='Discipline rework (2,1): the -70% movement-speed snare an Inner Focus-empowered Mind '
          'Blast applies to its target (spell_pri_inner_focus_mind_blast, a SpellScript on 8092, '
          'casts it AfterHit). base_points -71 = live -70% (PLAN §3.5). Mechanic SNARE on both the '
          'spell and the effect so it obeys the normal snare immunity/dispel rules.',
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Movement speed slowed by 70%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Movement speed slowed by 70%.', 'SpellClassSet': 6, 'DefenseType': 1, 'PreventionType': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# --- (2,3) Copious Power, talent 350 (was Improved Mana Burn) ------------------------
# Passive ranks proc off a Power Word: Shield cast and grant a 1-charge SpellMod buff that
# makes the next cast-time heal 5/10/15% stronger. The spell_proc rows mirror Borrowed
# Time's live row (same trigger spell, same phase): family 6, PW:S bit, phase HIT.
_COPIOUS_POWER_NOTE = (
    'Discipline rework (2,3) NEW, talent id 350 repurposed from Improved Mana Burn. '
    'PROC_TRIGGER_SPELL on Power Word: Shield -> a 1-charge SPELLMOD_DAMAGE buff '
    '(200150-200152) worth 5/10/15% on the next Flash Heal / Greater Heal / Prayer of '
    'Healing / Binding Heal.'
)
# Which heals the buff applies to. SPELLMOD_DAMAGE is the op AC runs healing through as
# well as damage (Unit::SpellHealingBonusDone, Unit.cpp:9511).
_COPIOUS_POWER_HEALS = (_masks.FLASH_HEAL | _masks.GREATER_HEAL | _masks.POH, _masks.BINDING_HEAL, 0)

copious_power_200147 = spell(
    id=200147,
    name='Copious Power',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200150),
    ],
    spell_icon_id=2170,
    notes=_COPIOUS_POWER_NOTE,
    raw_overrides=_passive_raw(
        ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS,
        ProcChance=100,
        EffectSpellClassMaskA_1=_masks.PWS,
        Description_Lang_enUS='After casting Power Word: Shield your next healing spell with a cast time is 5% more effective.',
    ),
)
procs_on(copious_power_200147, proc_flags=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=6,
         family_mask=(_masks.PWS, 0, 0), spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)


copious_power_200148 = spell(
    id=200148,
    name='Copious Power',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200151),
    ],
    spell_icon_id=2170,
    notes=_COPIOUS_POWER_NOTE,
    raw_overrides=_passive_raw(
        ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS,
        ProcChance=100,
        EffectSpellClassMaskA_1=_masks.PWS,
        Description_Lang_enUS='After casting Power Word: Shield your next healing spell with a cast time is 10% more effective.',
    ),
)
procs_on(copious_power_200148, proc_flags=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=6,
         family_mask=(_masks.PWS, 0, 0), spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)


copious_power_200149 = spell(
    id=200149,
    name='Copious Power',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200152),
    ],
    spell_icon_id=2170,
    notes=_COPIOUS_POWER_NOTE,
    raw_overrides=_passive_raw(
        ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS,
        ProcChance=100,
        EffectSpellClassMaskA_1=_masks.PWS,
        Description_Lang_enUS='After casting Power Word: Shield your next healing spell with a cast time is 15% more effective.',
    ),
)
procs_on(copious_power_200149, proc_flags=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=6,
         family_mask=(_masks.PWS, 0, 0), spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)


_COPIOUS_POWER_BUFF_NOTE = (
    'Discipline rework (2,3): the 1-charge SpellMod buff Copious Power grants. ProcCharges=1 with '
    'no ProcTypeMask - a SpellMod aura drops its charge through Player::ApplySpellMod when the '
    'modified spell is actually cast, not through the proc system.'
)

copious_power_buff_200150 = spell(
    id=200150,
    name='Copious Power',
    school=School.HOLY,
    attributes=327680,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=2170,
    notes=_COPIOUS_POWER_BUFF_NOTE,
    raw_overrides={'AttributesEx2': 4, 'CastingTimeIndex': 1, 'ProcChance': 101, 'ProcCharges': 1, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': _COPIOUS_POWER_HEALS[0], 'EffectSpellClassMaskA_2': _COPIOUS_POWER_HEALS[1], 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next healing spell with a cast time is 5% more effective.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Next healing spell with a cast time is 5% more effective.', 'SpellClassSet': 6, 'DefenseType': 1, 'PreventionType': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


copious_power_buff_200151 = spell(
    id=200151,
    name='Copious Power',
    school=School.HOLY,
    attributes=327680,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=2170,
    notes=_COPIOUS_POWER_BUFF_NOTE,
    raw_overrides={'AttributesEx2': 4, 'CastingTimeIndex': 1, 'ProcChance': 101, 'ProcCharges': 1, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': _COPIOUS_POWER_HEALS[0], 'EffectSpellClassMaskA_2': _COPIOUS_POWER_HEALS[1], 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next healing spell with a cast time is 10% more effective.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Next healing spell with a cast time is 10% more effective.', 'SpellClassSet': 6, 'DefenseType': 1, 'PreventionType': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


copious_power_buff_200152 = spell(
    id=200152,
    name='Copious Power',
    school=School.HOLY,
    attributes=327680,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=2170,
    notes=_COPIOUS_POWER_BUFF_NOTE,
    raw_overrides={'AttributesEx2': 4, 'CastingTimeIndex': 1, 'ProcChance': 101, 'ProcCharges': 1, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': _COPIOUS_POWER_HEALS[0], 'EffectSpellClassMaskA_2': _COPIOUS_POWER_HEALS[1], 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next healing spell with a cast time is 15% more effective.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Next healing spell with a cast time is 15% more effective.', 'SpellClassSet': 6, 'DefenseType': 1, 'PreventionType': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# --- (3,0) Absolution buff ------------------------------------------------------------
absolution_buff_200153 = spell(
    id=200153,
    name='Absolution',
    school=School.HOLY,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.MOD_CRIT_PCT),
    ],
    spell_icon_id=2212,
    notes='Discipline rework (3,0): the crit buff spell_pri_absolution grants after a successful '
          'magic dispel/purge. MOD_CRIT_PCT (290) is the generalized all-crit aura per PLAN §1. '
          'die_sides=0 - the amount is always BP0 from CastCustomSpell (8/16/25 from the talent '
          'rank\'s DUMMY).',
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Critical strike chance is increased.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Critical strike chance is increased.', 'SpellClassSet': 6, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# --- (4,2) Soul Warding rank 2 --------------------------------------------------------
soul_warding_200154 = spell(
    id=200154,
    name='Soul Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-4001, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
        Effect(type=EffectType.APPLY_AURA, base_points=-16, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=2142,
    notes='Discipline rework (4,2) NEW rank 2 of Soul Warding - the stock row 63574 becomes rank 1 '
          '(-2 sec / -7%) and this carries the old -4 sec / -15%, taking Power Word: Shield\'s '
          '4 sec base cooldown to 0 at full rank. Tooltip reads $s2 instead of a literal; the round R4 '
          'draft\'s -60% cost was reverted to -15% (2026-11-01, DPS balance pass 1031 round R4 revision, '
          'user ruling: Power Word: Shield\'s base cost carries the cut now).',
    raw_overrides=_passive_raw(
        EffectSpellClassMaskA_1=_masks.PWS,
        EffectSpellClassMaskB_1=_masks.PWS,
        Description_Lang_enUS='Reduces the cooldown of your Power Word: Shield by 4 sec, and reduces its mana cost by $s2%.',
    ),
)


# --- (7,0) Greater Power Word: Shield -------------------------------------------------
# A clone of Power Word: Shield 17's absorb effect only: no Weakened Soul trigger, no mana
# cost, no cooldown, no SkillLineAbility row (never learned or cast from a Spellbook - it
# is cast for the caster by spell_pri_power_word_shield's AfterCast on the two extra
# targets). It carries ONLY dword-3 bit 22 (_masks.GREATER_PWS), deliberately NOT Power
# Word: Shield's own dword-1 bit, so Soul Warding / Borrowed Time / Copious Power / Grace
# do not see it as a second Power Word: Shield cast. Everything the spec DOES want on it
# - the shared CalculateAmount path, Reflective Shield, Focused Power's crit check, Grace
# and Renewed Hope on the extra targets - comes from the shared aura script instead.
greater_power_word_shield_200155 = spell(
    id=200155,
    name='Greater Power Word: Shield',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    mechanic=19,
    attributes=329728,
    range_yards=40.0,
    duration_ms=30000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, sp_potency=131.261, potency_kind='absorb', implicit_target_a=21, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=127),
    ],
    spell_icon_id=453,
    notes='Discipline rework: the secondary shield the Renewed Hope capstone puts on the 2 nearest '
          'injured allies (docs/reworks/priest-disc-rework.md, "Greater Power Word: Shield"). '
          'Effect/BasePoints/RealPointsPerLevel/AttributesEx2 copied verbatim from Power Word: '
          'Shield 17 so the base absorb matches; ExcludeTargetAuraSpell (Weakened Soul) is '
          'deliberately NOT copied - the extra shields do not apply or respect Weakened Soul. '
          'Icon 453 (Spell_Holy_BlessingOfProtection, stock) gives it a distinct icon from Power '
          'Word: Shield (566) rather than the shared/reused one it had before. '
          'Potency system P5-Priest: converted to sp_potency=96.8 (potency-report default, base/coef '
          'already agreed) - shares spell_pri_power_word_shield_aura (spell_priest.cpp) with Power '
          'Word: Shield (17), so the CalculateSpellAmount fix made for 17 applies here for free. '
          'sp_potency 96.8 -> 145.2 (+50%, matching Power Word: Shield\'s baseline +50%) (2026-11-01, DPS balance '
          'pass 1031 round R4 revision, user ruling: '
          '"raise Power Word: Shield\'s baseline absorb"; the Renewed Hope proc shield must not fall '
          'behind the shield it replaces).'
          ' sp_potency 145.2 -> 131.261 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Discipline x0.904).',
    raw_overrides={'AttributesEx2': 2621440, 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Absorbs damage.', 'CastingTimeIndex': 1, 'DefenseType': 1, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Draws on the soul of the friendly target to shield them, absorbing damage.  While the shield holds, spellcasting will not be interrupted by damage.', 'EffectBonusMultiplier_2': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'InterruptFlags': 8, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassMask_3': _masks.GREATER_PWS, 'SpellClassSet': 6, 'SpellLevel': 1, 'SpellPriority': 50, 'SpellVisualID_1': 784},
)
scripted_by(greater_power_word_shield_200155, 'spell_pri_power_word_shield_aura')


# --- (5,3) Guiding Star, talent 342 (was Unbreakable Will) ----------------------------
# eff1 cuts Divine Star's cooldown, eff2 raises ONLY the pulse's heal half, eff3 is the
# absorb percentage spell_pri_divine_star_pulse reads.
#
# eff2 is SPELLMOD_EFFECT1, not SPELLMOD_DAMAGE, on purpose: divine_star_pulse_200134's
# Effect_1 is the HEAL and its Effect_2 is the SCHOOL_DAMAGE, so SPELLMOD_DAMAGE would
# buff the damage half too. Both SpellMods are scoped on dword 3 (_masks.DIVINE_STAR),
# each on its own letter - A for effect 1, B for effect 2.
_GUIDING_STAR_NOTE = (
    'Discipline rework (5,3) NEW, talent id 342 repurposed from Unbreakable Will. '
    '-15/30% Divine Star cooldown, +10/20% to its HEAL effect only (SPELLMOD_EFFECT1, since '
    'the pulse 200134 puts the heal on Effect_1 and the damage on Effect_2), and a DUMMY '
    'carrying the 15/30% absorb percentage spell_pri_divine_star_pulse applies via 200158.'
)

guiding_star_200156 = spell(
    id=200156,
    name='Guiding Star',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-16, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.EFFECT1),
        ApplyAura(AuraType.DUMMY, base_points=14, implicit_target_a=1),
    ],
    spell_icon_id=2139,
    notes=_GUIDING_STAR_NOTE,
    raw_overrides=_passive_raw(
        EffectSpellClassMaskA_3=_masks.DIVINE_STAR,
        EffectSpellClassMaskB_3=_masks.DIVINE_STAR,
        Description_Lang_enUS='Increases the healing done by your Divine Star by 10%, reduces its cooldown by 15%, and causes its healing to apply an absorb shield equal to 15% of the amount healed.  Applies once per pass, so a full out-and-back cast shields twice.',
    ),
)


guiding_star_200157 = spell(
    id=200157,
    name='Guiding Star',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-31, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.EFFECT1),
        ApplyAura(AuraType.DUMMY, base_points=29, implicit_target_a=1),
    ],
    spell_icon_id=2139,
    notes=_GUIDING_STAR_NOTE,
    raw_overrides=_passive_raw(
        EffectSpellClassMaskA_3=_masks.DIVINE_STAR,
        EffectSpellClassMaskB_3=_masks.DIVINE_STAR,
        Description_Lang_enUS='Increases the healing done by your Divine Star by 20%, reduces its cooldown by 30%, and causes its healing to apply an absorb shield equal to 30% of the amount healed.  Applies once per pass, so a full out-and-back cast shields twice.',
    ),
)


guiding_star_absorb_200158 = spell(
    id=200158,
    name='Guiding Star',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    range_yards=100.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=21, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=127,
            potency_excluded="this row's own notes already document it: die_sides=0 because the "
                              "amount always arrives as BP0 from CastCustomSpell "
                              "(spell_pri_guiding_star_pulse, spell_priest_new.cpp, % of a heal) - "
                              "D2/F8, found during P5-Priest's audit (not previously flagged, not in "
                              "the auto-report)."),
    ],
    spell_icon_id=2139,
    notes='Discipline rework (5,3): the absorb shield Guiding Star puts on each ally Divine Star '
          'heals. Self-contained - it does NOT need the Divine Aegis talent and stacks with it '
          '(PLAN §2). Attribute set copied from Divine Aegis\' own absorb spell 47753 so it '
          'behaves identically as a shield; die_sides=0 because the amount always arrives as BP0 '
          'from CastCustomSpell.',
    raw_overrides={'AttributesEx2': 2621440, 'AttributesEx3': 67108864, 'AttributesEx4': 1048576, 'CastingTimeIndex': 1, 'InterruptFlags': 8, 'ProcChance': 101, 'BaseLevel': 1, 'SpellLevel': 1, 'EquippedItemClass': -1, 'SpellPriority': 50, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Absorbs damage.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Absorbs damage.', 'SpellClassSet': 6, 'DefenseType': 1, 'PreventionType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# --- (6,0) Empowered Penance -----------------------------------------------------------
empowered_penance_ready_200159 = spell(
    id=200159,
    name='Empowered Penance',
    school=School.HOLY,
    duration_ms=30000,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=0, implicit_target_a=1),
    ],
    spell_icon_id=2215,
    notes='Discipline rework (6,0): the "your next Penance is empowered" marker the Focused Will '
          'capstone grants (spell_pri_focused_will). Does not stack; spell_pri_penance consumes it '
          'when the channel starts.',
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next Penance fires additional bolts at allies near your target.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your next Penance fires additional bolts at allies near your target.', 'SpellClassSet': 6, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


penance_empowered_200160 = spell(
    id=200160,
    name='Penance',
    school=School.HOLY,
    attributes=65536,
    range_yards=40.0,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=124.112, potency_kind='heal', implicit_target_a=21),
    ],
    spell_icon_id=2818,
    notes='Discipline rework (6,0): the extra ally heal bolt Empowered Penance fires. A copy of the '
          'normal Penance heal bolt 47750\'s amount and 0.537 spell-power coefficient, single '
          'target. Deliberately carries NO SpellFamilyFlags bits: it must not itself proc Grace / '
          'Reprieve / Renewed Hope a second time on top of the real bolt that spawned it. '
          'Potency system P5-Priest: converted to sp_potency=256.2 (user-reviewed, mismatched row) - '
          'replaces the bonus_coefficients(direct=0.537) call below (removed; brand-new custom id, no '
          'stock-dump row to retire). sp_potency 256.2 -> 114.41 (2026-11-15, balance round 2 on the Normal-tier kits, user ruling: the Empowered Penance bolt is a copy of the Penance heal bolt 47750, now 114.41; it had drifted to 2.2x the bolt). sp_potency 114.41 -> 137.292 (2026-11-15, balance round 2 on the Normal-tier kits, user ruling: Disc option C, Penance +20%; the Empowered Penance bolt stays a copy of 47750).'
          ' sp_potency 137.292 -> 124.112 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Discipline x0.904).',
    raw_overrides={'AttributesEx2': 4194308, 'AttributesEx3': 512, 'CastingTimeIndex': 1, 'DefenseType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EquippedItemClass': -1, 'SpellLevel': 1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Heals an ally near your Penance target.', 'AuraDescription_Lang_Mask': 16712188, 'PreventionType': 1, 'ProcChance': 101, 'SpellClassSet': 6, 'SpellPriority': 50, 'SpellVisualID_1': 10981},
)


# --- (7,0) Greater Power Word: Shield ready marker -------------------------------------
greater_power_word_shield_ready_200161 = spell(
    id=200161,
    name='Greater Power Word: Shield',
    school=School.HOLY,
    duration_ms=30000,
    effects=[
        ApplyAura(AuraType.DUMMY, base_points=0, implicit_target_a=1),
    ],
    spell_icon_id=566,
    notes='Discipline rework (7,0): the "your next Power Word: Shield becomes Greater Power Word: '
          'Shield" marker the Renewed Hope capstone grants from a Penance bolt. Does not stack; '
          'spell_pri_power_word_shield consumes it AfterCast.',
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next Power Word: Shield also shields the 2 nearest injured allies.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your next Power Word: Shield also shields the 2 nearest injured allies.', 'SpellClassSet': 6, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# 200162 is deliberately left unused: it was reserved for a reduced Power Infusion for the
# Aspiration capstone, which the resolved design (PLAN §1) replaced with a plain re-cast of
# stock 10060 on the caster.


# --- (8,2) Grace rank 3 and the rank 1/2 buff clones -----------------------------------
grace_200163 = spell(
    id=200163,
    name='Grace',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=21, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=47930),
    ],
    spell_icon_id=2819,
    notes='Discipline rework (8,2) NEW rank 3 of Grace - 100% chance, triggering the stock 3%-per-'
          'stack buff 47930. Ranks 1-2 (47516/47517) keep their stock ids and trigger the 1%/2% '
          'clones 200164/200165 instead. Capstone clause added to the rank text (2026-11-15, balance round 3 on the '
          'Normal-tier kits, user ruling: "Your Penance heals also shield the target for 30% of the amount healed, '
          'stacking"): this rank is the one that has the effect, spell_pri_grace_capstone (spell_priest_disc.cpp, '
          'bound to the Penance bolts 47750 / 200160) keys on it; the shield is penance_shield_200169.',
    raw_overrides={'AuraDescription_Lang_Mask': 16712188, 'CastingTimeIndex': 1, 'CumulativeAura': 3, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Flash Heal, Greater Heal, Penance and Power Word: Shield have a 100% chance to bless the target with Grace, increasing all healing received from you by 3%.  Stacks up to 3 times.  Lasts 12 sec.\n\nCapstone Bonus: Your Penance heals also shield the target for 30% of the amount healed, stacking.', 'EffectBasePoints_2': -1, 'EffectBonusMultiplier_3': 1.0, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectDieSides_2': 1, 'EffectSpellClassMaskA_1': _GRACE_TRIGGER_MASK[0], 'EffectSpellClassMaskA_2': _GRACE_TRIGGER_MASK[1], 'EquippedItemClass': -1, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Name_Lang_Mask': 16712190, 'ProcChance': 100, 'ProcTypeMask': 16384, 'RangeIndex': 1, 'SpellClassSet': 6},
)
# No spell_proc row of its own: the -47516 whole-chain row (above) covers rank 3 through the talent
# rank chain, and a positive 200163 row would be dropped at boot as a duplicate.


# The 1%/2% Grace buffs - byte-for-byte clones of 47930 apart from the amount and the name-
# subtext. The EffectSpellClassMaskB_* dwords are copied verbatim and are load-bearing:
# SPELL_AURA_MOD_HEALING_RECEIVED (283) is filtered through AuraEffect::IsAffectedOnSpell in
# Unit::SpellHealingBonusTaken, so those bits are what restricts the bonus to the priest's
# own healing spells rather than to everything the target receives.
_GRACE_BUFF_RAW = {
    'AttributesEx3': 262272, 'AttributesEx5': 32, 'AttributesEx7': 268435456, 'CastingTimeIndex': 1,
    'ProcChance': 101, 'RangeIndex': 1, 'CumulativeAura': 3, 'EquippedItemClass': -1,
    'EffectDieSides_1': 1, 'EffectBasePoints_1': -1, 'EffectSpellClassMaskA_1': 64,
    'EffectSpellClassMaskB_1': 423894593, 'EffectSpellClassMaskB_2': 65572,
    'EffectSpellClassMaskB_3': 2147500036, 'Name_Lang_Mask': 16712190,
    'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190,
    'AuraDescription_Lang_enUS': 'Increases all healing received by the Priest by $s2%.',
    'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_2': 4096,
    'SpellClassMask_3': 1024, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0,
    'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_3': 1.0,
}

grace_buff_200164 = spell(
    id=200164,
    name='Grace',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    duration_ms=12000,
    effects=[
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=21, apply_aura=AuraType.MOD_HEALING_RECEIVED),
    ],
    spell_icon_id=2819,
    notes='Discipline rework (8,2): Grace rank 1\'s 1%-per-stack buff, a clone of 47930.',
    raw_overrides=dict(_GRACE_BUFF_RAW, Description_Lang_enUS='Increases all healing received from the Priest by 1%.  Stacks up to 3 times.'),
)


grace_buff_200165 = spell(
    id=200165,
    name='Grace',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    duration_ms=12000,
    effects=[
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=21, apply_aura=AuraType.MOD_HEALING_RECEIVED),
    ],
    spell_icon_id=2819,
    notes='Discipline rework (8,2): Grace rank 2\'s 2%-per-stack buff, a clone of 47930.',
    raw_overrides=dict(_GRACE_BUFF_RAW, Description_Lang_enUS='Increases all healing received from the Priest by 2%.  Stacks up to 3 times.'),
)


# --- (10,1) Spirit Shell absorb ---------------------------------------------------------
spirit_shell_absorb_200167 = spell(
    id=200167,
    name='Spirit Shell',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    range_yards=100.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=21, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=127),
    ],
    spell_icon_id=1804,
    notes='Discipline rework (10,1): the absorb shell Priest::TryConvertHealToSpiritShell puts on '
          'the target in place of a direct heal. Tracked separately from Divine Aegis (47753) and '
          'capped at 60% of the target\'s maximum health in C++. Attribute set copied from 47753; '
          'die_sides=0 because the amount always arrives as BP0 from CastCustomSpell. Icon shared '
          'with spirit_shell_200166 - see that spell\'s notes.',
    raw_overrides={'AttributesEx2': 2621440, 'AttributesEx3': 67108864, 'AttributesEx4': 1048576, 'CastingTimeIndex': 1, 'InterruptFlags': 8, 'ProcChance': 101, 'BaseLevel': 1, 'SpellLevel': 1, 'EquippedItemClass': -1, 'SpellPriority': 50, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Absorbs damage.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Absorbs damage.', 'SpellClassSet': 6, 'SpellClassMask_3': _masks.SPIRIT_SHELL, 'DefenseType': 1, 'PreventionType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# --- (8,2) Grace capstone: the Penance shield ------------------------------------------
# id 200169 is one of Disc's spare 200168-200171 block (the Renewed Hope note above); checked free in every checkout,
# the dbc-tools source and the data/sql tree on 2026-11-15. The priest has no `reservations:` slice in ids.yaml.
penance_shield_200169 = spell(
    id=200169,
    name='Penance Shield',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=327680,
    range_yards=100.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=21, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=127,
            potency_excluded="percent of a heal, user ruling: the amount always arrives as BP0 from "
                              "CastCustomSpell (spell_pri_grace_capstone, spell_priest_disc.cpp), 30% of the "
                              "Penance bolt's effective heal, so it is already scaled by the heal's own "
                              "potency - the same exclusion as Divine Aegis 47753 / Guiding Star 200158 / "
                              "Spirit Shell 200167."),
    ],
    spell_icon_id=2818,
    notes='Discipline Grace capstone (8,2) rank 3 (2026-11-15, balance round 3 on the Normal-tier kits, user ruling: '
          '"Your Penance heals also shield the target for 30% of the amount healed, stacking"): the visible stacking '
          'absorb spell_pri_grace_capstone puts on the target of every Penance heal bolt (47750 and the Empowered '
          'Penance bolt 200160). Each bolt adds 30% of its effective heal (plus 30% of a quarter of the overheal, '
          'Divine Aegis\'s weight) to the running amount, recast with the new total so the 15 s duration refreshes on '
          'every add, capped at 30% of the target\'s maximum health in C++, same shape as Divine Aegis (47753) and '
          'Spirit Shell (200167), and tracked separately from both so it stacks with them. Attribute set copied from '
          'Guiding Star\'s absorb 200158; die_sides=0 because the amount always arrives as BP0 from CastCustomSpell. '
          'No family flags: nothing else keys on it.',
    raw_overrides={'AttributesEx2': 2621440, 'AttributesEx3': 67108864, 'AttributesEx4': 1048576, 'CastingTimeIndex': 1, 'InterruptFlags': 8, 'ProcChance': 101, 'BaseLevel': 1, 'SpellLevel': 1, 'EquippedItemClass': -1, 'SpellPriority': 50, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Absorbs damage.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Absorbs damage.', 'SpellClassSet': 6, 'DefenseType': 1, 'PreventionType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# The two Penance heal bolts carry the capstone's shield: 47750 (the bolt every Penance channel fires, three per cast)
# and 200160 (the Empowered Penance bolt). The script reads the bolt's effective heal in AfterHit, and does nothing
# without Grace rank 3 (200163), so ranks 1-2 carry the tooltip text only.
scripted_by(penance_47750, 'spell_pri_grace_capstone')
scripted_by(penance_empowered_200160, 'spell_pri_grace_capstone')


# ============================================================================================
# Priest Holy rework (docs/reworks/priest-holy-rework.md, .agents/plans/priest-rework/
# priest-rework.HOLY.md) - WP-0 prep. Rows below were bare stock data (npc.csv, now deleted from
# there) that the Holy pass needs to edit; pulled verbatim via
# `pull_dsl.py 33151 63731 63734 63735 63544 64128 33110 27827 --constants` (PLAN sec 3.4 - editing
# an undeclared ID is a silent no-op) and pasted unmodified here. WP-A edits these in place for its
# own talents; this pass leaves them as pulled.
# ============================================================================================

surge_of_light_33151 = spell(
    id=33151,
    name='Surge of Light',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-101, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=14),
        Effect(type=EffectType.APPLY_AURA, base_points=-101, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=10),
        Effect(type=EffectType.APPLY_AURA, base_points=59, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=2176,
    notes='Priest Holy rework (HOLY.md 5,0): design doc §5.7 - "the free cast can now crit and '
          're-roll this proc" - so the old eff3 (crit-block, misc=7/SPELLMOD_CRITICAL_CHANCE '
          '-100%) is REPURPOSED (only 3 effect slots exist) into SPELLMOD_DAMAGE +60% '
          '(base_points=59) scoped to Smite only (EffectSpellClassMaskC_1 below), matching '
          'PLAN §2\'s "applied unconditionally" (no PvP-only clause) call. CumulativeAura=2, '
          'ProcCharges=0 (stack consumption handled in C++ by spell_pri_surge_of_light_consume, '
          'not the native charge system, so a second stack survives a partial consume).',
    raw_overrides={'ShapeshiftExclude': 1073741824, 'CastingTimeIndex': 1, 'ProcTypeMask': 81920, 'ProcChance': 100, 'ProcCharges': 0, 'CumulativeAura': 2, 'RangeIndex': 1, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': 2176, 'EffectSpellClassMaskB_1': 2176, 'EffectSpellClassMaskC_1': _masks.SMITE, 'SpellVisualID_1': 12989, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next Smite or Flash Heal spell is instant cast and costs no mana. If it is Smite, its damage is increased by 60%.  This effect lasts $33151d, stacking up to 2 times.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your next Smite or Flash Heal spell is instant cast and costs no mana.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


serendipity_63731 = spell(
    id=63731,
    name='Serendipity',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=20000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-6, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.CASTING_TIME),
        Effect(type=EffectType.APPLY_AURA, base_points=-6, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=2900,
    notes='Priest Holy rework (HOLY.md 7,2): this is the rank-1 (63730) buff (confirmed via the live '
          'trigger_spell wiring on the talent ranks below, NOT ascending spell-ID order - see the '
          "note on 63734/63735 for why HOLY.md's own listing order doesn't match). -5% (base_points "
          '-6, hand-authored convention now that this row is edited rather than left pulled) on both '
          'cast time and a new SPELLMOD_COST effect. Mask corrected to Greater Heal|Prayer of '
          'Healing (4608) - the pulled stock value (6144 = Greater Heal|Flash Heal) did not actually '
          'match either this row\'s own tooltip text or HOLY.md\'s target mask.',
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 17408, 'ProcChance': 100, 'ProcCharges': 1, 'RangeIndex': 1, 'CumulativeAura': 3, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': 4608, 'EffectSpellClassMaskB_1': 4608, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'NameSubtext_Lang_enUS': '', 'Description_Lang_enUS': 'When you heal with Binding Heal or Flash Heal, casting Renew, or damaging with Smite, the cast time and mana cost of your next Greater Heal or Prayer of Healing spell is reduced by $63731s1%. Stacks up to 3 times. Lasts $63731d.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Reduces the cast time and mana cost of your next Greater Heal or Prayer of Healing by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'DefenseType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


serendipity_63734 = spell(
    id=63734,
    name='Serendipity',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=20000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-16, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.CASTING_TIME),
        Effect(type=EffectType.APPLY_AURA, base_points=-16, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=2900,
    notes='Priest Holy rework (HOLY.md 7,2): this is the rank-3 (63737) buff, per the live '
          'trigger_spell wiring (serendipity_63737.trigger_spell == 63734) - HOLY.md\'s own listing '
          'reads 63731/63734/63735 in ascending ID order and assumes that is rank order, but the '
          "live data does not wire the ranks to their buffs in ascending-ID order (rank 2's own "
          'talent, 63733, triggers 63735, not 63734) - flagged as HOLY.md getting the ID-to-rank '
          'mapping wrong; values below follow the ACTUAL wiring (rank -> its own trigger_spell), not '
          "HOLY.md's listing order. -15% (base_points -16) on both cast time and a new SPELLMOD_COST "
          'effect. Mask corrected to Greater Heal|Prayer of Healing (4608), same fix as 63731.',
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 17408, 'ProcChance': 100, 'ProcCharges': 1, 'RangeIndex': 1, 'CumulativeAura': 3, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': 4608, 'EffectSpellClassMaskB_1': 4608, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'NameSubtext_Lang_enUS': '', 'Description_Lang_enUS': 'When you heal with Binding Heal or Flash Heal, casting Renew, or damaging with Smite, the cast time and mana cost of your next Greater Heal or Prayer of Healing spell is reduced by $63734s1%. Stacks up to 3 times. Lasts $63734d.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Reduces the cast time and mana cost of your next Greater Heal or Prayer of Healing by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'DefenseType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


serendipity_63735 = spell(
    id=63735,
    name='Serendipity',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=20000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.CASTING_TIME),
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=2900,
    notes='Priest Holy rework (HOLY.md 7,2): this is the rank-2 (63733) buff, per the live '
          'trigger_spell wiring (serendipity_63733.trigger_spell == 63735) - see 63734\'s own notes '
          'for the ID-order mismatch this uncovered. -10% (base_points -11) on both cast time and a '
          'new SPELLMOD_COST effect. Mask corrected to Greater Heal|Prayer of Healing (4608).',
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 17408, 'ProcChance': 100, 'ProcCharges': 1, 'RangeIndex': 1, 'CumulativeAura': 3, 'EquippedItemClass': -1, 'EffectSpellClassMaskA_1': 4608, 'EffectSpellClassMaskB_1': 4608, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'NameSubtext_Lang_enUS': '', 'Description_Lang_enUS': 'When you heal with Binding Heal or Flash Heal, casting Renew, or damaging with Smite, the cast time and mana cost of your next Greater Heal or Prayer of Healing spell is reduced by $63735s1%. Stacks up to 3 times. Lasts $63735d.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Reduces the cast time and mana cost of your next Greater Heal or Prayer of Healing by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'DefenseType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


empowered_renew_63544 = spell(
    id=63544,
    name='Empowered Renew',
    school=School.HOLY,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.HEAL, base_points=-1, implicit_target_a=21,
            potency_excluded="base_points=-1 is this codebase's 'must be script-supplied' convention "
                              "- spell_pri_renew::HandleApplyEffect (spell_priest.cpp) CastCustomSpell"
                              "s this with a computed chunk of Renew's total periodic effect (D2/F8) - "
                              "P5-Priest."),
    ],
    spell_icon_id=3021,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 524288, 'AttributesEx3': 1073741824, 'ShapeshiftMask': 2147483648, 'ShapeshiftExclude': 134217728, 'CastingTimeIndex': 1, 'ProcChance': 101, 'BaseLevel': 1, 'SpellLevel': 1, 'EquippedItemClass': -1, 'SpellPriority': 50, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_enUS': 'Your Renew spell gains an additional portion of your bonus healing effects, and your Renew will instantly heal the target for a portion of the total periodic effect.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'SpellClassSet': 6, 'SpellClassMask_3': 4096, 'DefenseType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


body_and_soul_64128 = spell(
    id=64128,
    name='Body and Soul',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=3000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=21, apply_aura=AuraType.MOD_INCREASE_SPEED),
    ],
    spell_icon_id=3106,
    notes='HOLY.md 7,0: rank 1 speed buff (30%, base_points=29 unchanged). duration_ms 4000 -> 3000 '
          '(design doc row 7,0 / HOLY.md "64128 speed 30/60, 3 s"; talent-tooltip-audit fix, WP-C). '
          'Description rewritten for the Renew/Leap of Faith retarget (was stale Power Word: Shield/ '
          'Abolish Disease text).',
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'EquippedItemClass': -1, 'EffectDieSides_2': 1, 'EffectDieSides_3': 1, 'EffectBasePoints_2': -1, 'EffectBasePoints_3': -1, 'EffectSpellClassMaskA_1': 402653696, 'EffectSpellClassMaskA_2': 4, 'EffectSpellClassMaskB_3': 4, 'EffectSpellClassMaskC_2': 32, 'SpellVisualID_1': 13827, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': "Casting Renew or Leap of Faith increases the target's movement speed by $s1% for $d.", 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Movement speed increased by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0},
)


body_and_soul_65081 = spell(
    id=65081,
    name='Body and Soul',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=3000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=59, implicit_target_a=21, apply_aura=AuraType.MOD_INCREASE_SPEED),
    ],
    spell_icon_id=3106,
    notes="HOLY.md 7,0: rank 2's own speed buff (60%, base_points=59) - never pulled into the DSL "
          "before now (talent-tooltip-audit fix, WP-C: body_and_soul_64129's own PROC_TRIGGER_SPELL "
          "points at this id, but it was undeclared, so 64129's tooltip borrowed 64128's $d token "
          "instead of its own). duration_ms 4000 -> 3000 and description rewritten to match 64128's "
          "same fix (both ranks share the same 3 sec duration and Renew/Leap of Faith retarget).",
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'EquippedItemClass': -1, 'EffectDieSides_2': 1, 'EffectDieSides_3': 1, 'EffectBasePoints_2': -1, 'EffectBasePoints_3': -1, 'EffectSpellClassMaskA_1': 402653696, 'EffectSpellClassMaskA_2': 4, 'EffectSpellClassMaskB_3': 4, 'EffectSpellClassMaskC_2': 32, 'SpellVisualID_1': 13827, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': "Casting Renew or Leap of Faith increases the target's movement speed by $s1% for $d.", 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Movement speed increased by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0},
)


prayer_of_mending_33110 = spell(
    id=33110,
    name='Prayer of Mending',
    school=School.HOLY,
    attributes=134479872,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=90.4, potency_kind='heal', implicit_target_a=1),
    ],
    spell_icon_id=2219,
    notes='pulled from existing data. '
          'Potency system P5-Priest: converted to sp_potency=0.1 (user-reviewed, mismatched row) - '
          'confirmed live-reachable: spell_pri_prayer_of_mending_heal::HandleHeal (spell_priest.cpp) '
          'reads GetEffectValue() (this spell\'s own CalcValue()-computed, potency-scaled amount) and '
          'only multiplies it by percent buffs (T9 2pc, Twin Discipline, Spiritual Healing, Divine '
          'Providence) before SetEffectValue() - it never overrides the base with a CastCustomSpell '
          'value, so this is not a D2/F8 exclusion despite initially looking like one (33110 itself is '
          'plain-cast via 33076/41635\'s native proc-trigger chain, not CastCustomSpell). '
          'Open-decision review 2026-10-02 (user, option B): sp_potency 0.1 -> 100. At 0.1 the heal '
          'only worked through a stale spell_bonus_data row (direct 0.8057); 100 keeps that SP '
          'coefficient and adds a real base heal (about 1059 per bounce at 60, stock 3.3.5 is 800), '
          'and the stale row is unbound below.'
          ' sp_potency 100.0 -> 90.4 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Discipline x0.904).',
    raw_overrides={'AttributesEx': 1024, 'AttributesEx2': 4, 'AttributesEx3': 1073741824, 'TargetCreatureType': 767, 'CastingTimeIndex': 1, 'ProcChance': 101, 'BaseLevel': 1, 'SpellLevel': 1, 'EquippedItemClass': -1, 'SpellVisualID_1': 1714, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_enUS': 'Places a spell on the target that heals them the next time they take damage.  When the heal occurs, Prayer of Mending jumps to a party or raid member within $41635a1 yards. Jumps up to $48113n times and lasts $48111d after each jump. This spell can only be placed on one target at a time.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'SpellClassSet': 6, 'SpellClassMask_2': 32, 'DefenseType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)
unbind_bonus_coefficients(prayer_of_mending_33110)


# spirit_of_redemption_27827 is the stock on-death "FORM_SPIRITOFREDEMPTION" spell
# Unit::Kill(Unit.cpp:13787-13830)'s hardcode currently casts when it finds 20711's DUMMY - that
# whole block is deleted by this pass (PLAN sec 6.8, HOLY.md "Core hardcode migration owed by this
# pass"), so 27827 goes unreferenced once WP-B lands. Declared anyway per PLAN sec 3.4 (an
# undeclared id can't be edited later without being a silent no-op) and left otherwise untouched.
spirit_of_redemption_27827 = spell(
    id=27827,
    name='Spirit of Redemption',
    school=School.HOLY,
    attributes=8454144,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.HEAL, implicit_target_a=1,
            potency_excluded="dead/unreferenced: this spell's own usage note (just above its "
                              "declaration) says it goes unreferenced once WP-B lands (Unit::Kill's "
                              "hardcoded cast of 20711's DUMMY is deleted by this rework) - P5-Priest."),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=82),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=36, misc_value=32),
    ],
    spell_icon_id=241,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 1, 'AttributesEx3': 1048576, 'ShapeshiftExclude': 134217728, 'CastingTimeIndex': 1, 'AuraInterruptFlags': 527360, 'ProcChance': 101, 'RangeIndex': 1, 'EquippedItemClass': -1, 'SpellPriority': 50, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'Description_Lang_enUS': 'Increases total Spirit by $20711s2% and upon death, the priest becomes the Spirit of Redemption for $27827d.  The Spirit of Redemption cannot move, attack, be attacked or targeted by any spells or effects.  While in this form the priest can cast any healing spell free of cost.  When the effect ends, the priest dies.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'You have become more powerful than anyone can possibly imagine.', 'AuraDescription_Lang_Mask': 16712190, 'StartRecoveryCategory': 133, 'SpellClassSet': 6, 'SpellClassMask_3': 512, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_3': 1.0},
)


# =====================================================================================
# Priest Holy rework (docs/reworks/priest-holy-rework.md,
# .agents/plans/priest-rework/priest-rework.HOLY.md) - all brand-new hidden trigger/buff spells
# and new talent-rank spells (200172-200226, per HOLY.md's "ID map"). Player-castable new spells
# (Holy Word: Serenity/Sanctify/Chastise, Apotheosis) live in priest_spells.py instead - see that
# file's own "Priest Holy rework" section.
# =====================================================================================

# --- 0,0 Healing Focus capstone -------------------------------------------------------
healing_focus_capstone_200172 = spell(
    id=200172,
    name='Healing Focus',
    school=School.HOLY,
    cast_time_ms=0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL),
    ],
    spell_icon_id=1871,
    notes='HOLY.md 0,0: Healing Focus capstone buff. +2% generalized haste (base_points=1), '
          'CumulativeAura=3, 10 s. spell_pri_healing_focus_capstone (AuraScript on 15012) casts this '
          'on self, stacking, after a Greater Heal/Prayer of Healing/Divine Hymn cast completes.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases spell haste by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spell haste increased by $s1%.', 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'CumulativeAura': 3, 'SpellVisualID_1': 1155, 'EffectChainAmplitude_1': 1.0},
)


# --- 1,0 Divine Touch (NEW talent 60011) -----------------------------------------------
divine_touch_200174 = spell(
    id=200174,
    name='Divine Touch',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200176),
    ],
    spell_icon_id=237,
    notes='HOLY.md 1,0/design doc §5.6: rank 1, 2% chance (procs_on below) on Renew periodic '
          "healing only (Empowered Renew's instant chunk and Blessed Recovery's payout are "
          'non-periodic and cannot roll it, by construction of the proc flag). 5 s per-caster '
          'lockout is the spell_proc row\'s own Cooldown, not a spell cooldown (design doc §1: no '
          'Cooldown Haste on internal cooldowns).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Your Renew's periodic healing has a 2% chance to grant Divine Touch: your next Greater Heal is instant and free. Lasts 15 sec. Once per 5 sec.", 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your Renew has a chance to grant Divine Touch.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
procs_on(divine_touch_200174, PROC_FLAG_DONE_PERIODIC, family_name=6, family_mask=(_masks.RENEW, 0, 0),
         spell_type_mask=PROC_SPELL_TYPE_HEAL, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=2, cooldown_ms=5000)


divine_touch_200175 = spell(
    id=200175,
    name='Divine Touch',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200176),
    ],
    spell_icon_id=237,
    notes='HOLY.md 1,0: rank 2, 4% chance.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Your Renew's periodic healing has a 4% chance to grant Divine Touch: your next Greater Heal is instant and free. Lasts 15 sec. Once per 5 sec.", 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your Renew has a chance to grant Divine Touch.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
procs_on(divine_touch_200175, PROC_FLAG_DONE_PERIODIC, family_name=6, family_mask=(_masks.RENEW, 0, 0),
         spell_type_mask=PROC_SPELL_TYPE_HEAL, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=4, cooldown_ms=5000)


divine_touch_buff_200176 = spell(
    id=200176,
    name='Divine Touch',
    school=School.HOLY,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-101, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.CASTING_TIME),
        Effect(type=EffectType.APPLY_AURA, base_points=-101, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=237,
    notes='HOLY.md 1,0: the Divine Touch buff - next Greater Heal instant (-100% cast time) and free '
          '(-100% cost), scoped to Greater Heal only (both effects), 1 charge, 15 s, no stack.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next Greater Heal is instant and free.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your next Greater Heal is instant and free.', 'EquippedItemClass': -1, 'ProcChance': 101, 'ProcCharges': 1, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.GREATER_HEAL, 'EffectSpellClassMaskB_1': _masks.GREATER_HEAL, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


# --- 1,1 Blessed Recovery capstone payout ----------------------------------------------
blessed_recovery_heal_200177 = spell(
    id=200177,
    name='Blessed Recovery',
    school=School.HOLY,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.HEAL, base_points=0, implicit_target_a=1,
            potency_excluded="this row's own notes already document it: script-set BasePoints via "
                              "CastCustomSpell (2 Renew ticks worth) - D2/F8 - P5-Priest."),
    ],
    spell_icon_id=1875,
    notes='HOLY.md 1,1/design doc §5.5: the capstone instant-heal payout - script-set BasePoints via '
          'CastCustomSpell (2 Renew ticks worth), crit rolls normally.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Heals the target.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


blessed_recovery_lockout_200178 = spell(
    id=200178,
    name='Blessed Recovery',
    school=School.HOLY,
    duration_ms=20000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=1875,
    notes='HOLY.md 1,1: hidden 20 s per-target-per-caster lockout marker (design doc §5.5) - not a '
          'spell cooldown, so no Cooldown Haste.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Blessed Recovery cannot trigger again on this target yet.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Blessed Recovery is on cooldown for this target.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'AttributesEx': 1024, 'EffectChainAmplitude_1': 1.0},
)


# --- 2,1 Answered Prayers (NEW talent 60012) --------------------------------------------
answered_prayers_200179 = spell(
    id=200179,
    name='Answered Prayers',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200182),
    ],
    spell_icon_id=2819,
    notes='HOLY.md 2,1/design doc §5.4: rank 1, 5% chance (procs_on below) on a Greater Heal cast.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Greater Heal cast has a 5% chance to restore 2% of your maximum mana and cause your next Renew to also apply to 2 additional allies within 30 yds. Lasts 15 sec, no stack.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your Greater Heal has a chance to grant Answered Prayers.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
procs_on(answered_prayers_200179, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         family_name=6, family_mask=(_masks.GREATER_HEAL, 0, 0), chance=5)


answered_prayers_200180 = spell(
    id=200180,
    name='Answered Prayers',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200182),
    ],
    spell_icon_id=2819,
    notes='HOLY.md 2,1: rank 2, 10% chance.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Greater Heal cast has a 10% chance to restore 2% of your maximum mana and cause your next Renew to also apply to 2 additional allies within 30 yds. Lasts 15 sec, no stack.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your Greater Heal has a chance to grant Answered Prayers.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
procs_on(answered_prayers_200180, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         family_name=6, family_mask=(_masks.GREATER_HEAL, 0, 0), chance=10)


answered_prayers_200181 = spell(
    id=200181,
    name='Answered Prayers',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200182),
    ],
    spell_icon_id=2819,
    notes='HOLY.md 2,1: rank 3, 15% chance.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Greater Heal cast has a 15% chance to restore 2% of your maximum mana and cause your next Renew to also apply to 2 additional allies within 30 yds. Lasts 15 sec, no stack.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your Greater Heal has a chance to grant Answered Prayers.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
procs_on(answered_prayers_200181, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         family_name=6, family_mask=(_masks.GREATER_HEAL, 0, 0), chance=15)


answered_prayers_buff_200182 = spell(
    id=200182,
    name='Answered Prayers',
    school=School.HOLY,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.ENERGIZE_PCT, base_points=2, implicit_target_a=1),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2819,
    notes='HOLY.md 2,1: the Answered Prayers buff - eff1 ENERGIZE_PCT (137, a direct SPELL_EFFECT, '
          'not an APPLY_AURA) restores 2% mana immediately on application; eff2 is the hidden '
          'DUMMY marker spell_pri_renew_cast reads (HasAura check) to know the next Renew cast '
          'should spread. 15 s, no stack.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next Renew also applies to 2 additional allies within 30 yds.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your next Renew also applies to 2 additional allies within 30 yds.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


# --- 2,2 Improved Holy Nova (NEW talent 60013) ------------------------------------------
improved_holy_nova_200183 = spell(
    id=200183,
    name='Improved Holy Nova',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=1874,
    notes='HOLY.md 2,2: rank 1, +10% (base_points=9), scoped to BOTH Holy Nova bits - damage '
          '(15237) and heal (23455) - EffectSpellClassMaskA_1 below, since HOLY.md flags they use '
          'different family bits and both need covering on this one effect slot.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage and healing of your Holy Nova spell by $s1%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.HOLY_NOVA_DMG | _masks.HOLY_NOVA_HEAL, 'EffectChainAmplitude_1': 1.0},
)


improved_holy_nova_200184 = spell(
    id=200184,
    name='Improved Holy Nova',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=1874,
    notes='HOLY.md 2,2: rank 2, +20% (base_points=19).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage and healing of your Holy Nova spell by $s1%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.HOLY_NOVA_DMG | _masks.HOLY_NOVA_HEAL, 'EffectChainAmplitude_1': 1.0},
)


# --- 3,0 Holy Reach capstone mana restore -----------------------------------------------
holy_reach_mana_200185 = spell(
    id=200185,
    name='Holy Reach',
    school=School.HOLY,
    duration_ms=4000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.PERIODIC_ENERGIZE, amplitude=1000),
    ],
    spell_icon_id=300,
    notes='HOLY.md 3,0/design doc §5.7: capstone mana-restore-over-time - BasePoints set by script '
          '(CastCustomSpell, missing mana x 2% / 4 ticks), PERIODIC_ENERGIZE over 4 sec.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Restores mana over 4 sec.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Restoring mana.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


# --- 3,2 Searing Light rank 3 ------------------------------------------------------------
searing_light_200186 = spell(
    id=200186,
    name='Searing Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=108),
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=108, misc_value=22),
        Effect(type=EffectType.APPLY_AURA, base_points=-26, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=1868,
    notes='HOLY.md 3,2: rank 3 (14909/15017 are ranks 1/2, unchanged trims). Mirrors ranks 1/2\'s own '
          'two-effect shape exactly (eff1 misc=0 + eff2 misc=22, both damage +15%/base_points=14) '
          'rather than collapsing to one, since some of the covered spells (Holy Fire\'s DoT '
          'portion) read the misc=22 variant - same masks as 14909/15017 (Smite|HF|Holy Nova dmg|'
          'Penance dmg bolt on eff1, Holy Fire only on eff2). New eff3 SPELLMOD_COST -25% '
          '(base_points=-26) scoped Holy Nova damage only.'
          ' Tooltip $s2 -> $s3 for the Holy Nova cost: effect 3 holds it (2026-11-24, docs audit).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage of your Smite, Holy Fire, Holy Nova and Penance spells by $s1%, and reduces the mana cost of your Holy Nova by $s3%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': 5243008, 'EffectSpellClassMaskA_2': 32768, 'EffectSpellClassMaskA_3': _masks.PENANCE_BOLT, 'EffectSpellClassMaskB_1': 1048576, 'EffectSpellClassMaskC_1': _masks.HOLY_NOVA_DMG, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# --- 3,3 Kindled Faith (NEW talent 60014) -----------------------------------------------
kindled_faith_200187 = spell(
    id=200187,
    name='Kindled Faith',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=156,
    notes='HOLY.md 3,3: rank 1, 8% chance (procs_on below) on Smite damage. Icon reuses Holy '
          "Fire's own (156, talent-tooltip-audit fix, WP-C: originally 1868, an unintentional "
          'collision with Searing Light).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Smite has an 8% chance to reset the cooldown of Holy Fire and make your next Holy Fire instant. Lasts 10 sec, no stack.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
procs_on(kindled_faith_200187, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=6,
         family_mask=(_masks.SMITE, 0, 0), spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=8)
scripted_by(kindled_faith_200187, 'spell_pri_kindled_faith')


kindled_faith_200188 = spell(
    id=200188,
    name='Kindled Faith',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=156,
    notes='HOLY.md 3,3: rank 2, 16% chance. Icon reuses Holy Fire\'s own (156, talent-tooltip-audit '
          'fix, WP-C).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Smite has a 16% chance to reset the cooldown of Holy Fire and make your next Holy Fire instant. Lasts 10 sec, no stack.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
procs_on(kindled_faith_200188, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=6,
         family_mask=(_masks.SMITE, 0, 0), spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=16)
scripted_by(kindled_faith_200188, 'spell_pri_kindled_faith')


kindled_faith_200189 = spell(
    id=200189,
    name='Kindled Faith',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=156,
    notes='HOLY.md 3,3: rank 3, 25% chance. Icon reuses Holy Fire\'s own (156, talent-tooltip-audit '
          'fix, WP-C).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Smite has a 25% chance to reset the cooldown of Holy Fire and make your next Holy Fire instant. Lasts 10 sec, no stack.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
procs_on(kindled_faith_200189, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=6,
         family_mask=(_masks.SMITE, 0, 0), spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=25)
scripted_by(kindled_faith_200189, 'spell_pri_kindled_faith')


kindled_faith_buff_200190 = spell(
    id=200190,
    name='Kindled Faith',
    school=School.HOLY,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-101, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.CASTING_TIME),
    ],
    spell_icon_id=156,
    notes='HOLY.md 3,3: the Kindled Faith buff - next Holy Fire instant (-100% cast time), scoped to '
          "Holy Fire only, 1 charge, 10 s, no stack. Icon reuses Holy Fire's own (156, "
          'talent-tooltip-audit fix, WP-C).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next Holy Fire is instant.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Your next Holy Fire is instant.', 'EquippedItemClass': -1, 'ProcChance': 101, 'ProcCharges': 1, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.HOLY_FIRE, 'EffectChainAmplitude_1': 1.0},
)


# --- 4,1 Spirit of Redemption capstone (ranks 2/3, marker, form, free heals) ------------
spirit_of_redemption_200191 = spell(
    id=200191,
    name='Spirit of Redemption',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=137, misc_value=4),
    ],
    spell_icon_id=1654,
    notes='HOLY.md 4,1: rank 2, Spirit +6% (base_points=5). No DUMMY - the on-death hardcode this '
          "talent used to key off is deleted by this pass (see 20711's own notes). Capstone "
          'preview text added per PLAN sec 3.1 (talent-tooltip-audit fix, WP-C).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases total Spirit by $s1%.\n\n|cFF9D9D9DCapstone Bonus: Absorb otherwise lethal damage up to 300% of Spirit. If it prevents death, become a Spirit of Redemption for 5 sec: cannot move or attack, 50% reduced damage taken, Holy Priest heals cost no mana. Shares a 2 min cooldown with Ardent Defender and Cheat Death.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


spirit_of_redemption_200192 = spell(
    id=200192,
    name='Spirit of Redemption',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=8, implicit_target_a=1, apply_aura=137, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=127,
            potency_excluded="this row's own notes already document it: base_points=-1/script-driven "
                              "- spell_pri_spirit_of_redemption computes the absorb as min(damage, "
                              "3xSpirit), not from this row's own base_points (D2/F8) - P5-Priest."),
    ],
    spell_icon_id=1654,
    notes='HOLY.md 4,1: rank 3 (final kept rank), Spirit +9% (base_points=8) plus the capstone '
          'absorb (eff2 SCHOOL_ABSORB, misc 127 = all schools, base_points=-1/script-driven - '
          'spell_pri_spirit_of_redemption computes the actual absorb amount as '
          'min(damage, 3xSpirit) on OnEffectAbsorb and, if it prevents death and no 200193 is up, '
          'casts 200193+200194+200226 on self). Tooltip capstone line, final rank plain color.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases total Spirit by $s1%.\n\nCapstone Bonus: Absorb otherwise lethal damage up to 300% of Spirit. If it prevents death, become a Spirit of Redemption for 5 sec: cannot move or attack, 50% reduced damage taken, Holy Priest heals cost no mana. Shares a 2 min cooldown with Ardent Defender and Cheat Death.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
scripted_by(spirit_of_redemption_200192, 'spell_pri_spirit_of_redemption')


cheated_death_200193 = spell(
    id=200193,
    name='Cheated Death',
    school=School.NORMAL,
    duration_ms=120000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=1654,
    notes='PLAN §1/§4.4: shared 2-min marker between Spirit of Redemption, Cheat Death (Rogue) and '
          'Ardent Defender (Paladin) - HasAura(200193) on any of the three blocks the others. '
          'Hidden, no visible aura icon needed but not attribute-hidden either (PLAN gives no '
          "explicit hide instruction and Discipline's own shared markers stay visible - kept "
          'consistent). Attributes 0x80000000 (SPELL_ATTR0_NO_AURA_CANCEL, rogue-rework S2a L7): '
          'right-clicking the marker off would reset the shared lockout.',
    raw_overrides={'Attributes': 0x80000000, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'You cannot be saved from death by Spirit of Redemption, Cheat Death or Ardent Defender.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Cannot be saved from death again.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


spirit_of_redemption_form_200194 = spell(
    id=200194,
    name='Spirit of Redemption',
    school=School.HOLY,
    duration_ms=5000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.MOD_PACIFY),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.MOD_ROOT),
        Effect(type=EffectType.APPLY_AURA, base_points=-51, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=127),
    ],
    spell_icon_id=1654,
    notes='HOLY.md 4,1: the on-death form - pacify + root + -50% damage taken (base_points=-51), 5 s.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'You have become a Spirit of Redemption. You cannot move or attack, and take 50% reduced damage.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spirit of Redemption.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# 200226's -100% cost: PRIEST_HEAL_MASK plus the heals it lacks that carry their own mana cost - the Holy Nova button
# (its cost sits on the damage id 15237's HOLY_NOVA_DMG bit; the heal 23455 is already in) and the Penance button
# 47540 (PENANCE; the bolts cost nothing). fix-D 2026-10-31. Heal / Lesser Heal are retired for players (druid A10),
# so their bits are not in the mask.
_SOR_FREE_HEALS_MASK = (
    _masks.PRIEST_HEAL_MASK[0] | _masks.HOLY_NOVA_DMG,
    _masks.PRIEST_HEAL_MASK[1] | _masks.PENANCE,
    _masks.PRIEST_HEAL_MASK[2],
)

spirit_of_redemption_free_heals_200226 = spell(
    id=200226,
    name='Spirit of Redemption',
    school=School.HOLY,
    duration_ms=5000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-101, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=1654,
    notes='HOLY.md 4,1 ID map: "4th effect of the form" - a separate spell (not a 4th Effect slot, '
          'which does not exist) cast alongside 200193/200194 by spell_pri_spirit_of_redemption. '
          '-100% cost (base_points=-101) scoped to PRIEST_HEAL_MASK on all three dwords, 5 s. S1c (user ruling 2026-10-16): Lightwell\'s '
          'dword-1 bit (0x40000000) stays, so Lightwell is free in the form; Resurrection, Mass Resurrection, '
          'Shackle Undead, Shadowfiend and Guardian Spirit share the bit and are free too (harmless in a 5 s form). '
          'fix-D 2026-10-31: _SOR_FREE_HEALS_MASK adds the Holy Nova button (dw1 HOLY_NOVA_DMG; '
          'Twin Disciplines passives share the bit, no cost to touch) and the Penance button (dw2 PENANCE).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Holy Priest heals cost no mana.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Heals cost no mana.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _SOR_FREE_HEALS_MASK[0], 'EffectSpellClassMaskA_2': _SOR_FREE_HEALS_MASK[1], 'EffectSpellClassMaskA_3': _SOR_FREE_HEALS_MASK[2], 'EffectChainAmplitude_1': 1.0},
)


# --- 4,3 Improved Prayer of Mending (NEW talent 60015) ----------------------------------
improved_prayer_of_mending_200195 = spell(
    id=200195,
    name='Improved Prayer of Mending',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=-2000, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
    ],
    spell_icon_id=2219,
    notes='HOLY.md 4,3: rank 1, healing +10% (base_points=9) and cooldown -2000 ms, both scoped to '
          "Prayer of Mending's dw2 bit 32 (also covers the 33110 heal jump, same bit).",
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the healing of your Prayer of Mending by $s1%, and reduces its cooldown by $/1000;s2 sec.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_2': _masks.POM, 'EffectSpellClassMaskB_2': _masks.POM, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


improved_prayer_of_mending_200196 = spell(
    id=200196,
    name='Improved Prayer of Mending',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=-4000, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
    ],
    spell_icon_id=2219,
    notes='HOLY.md 4,3: rank 2, healing +20% (base_points=19), cooldown -4000 ms.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the healing of your Prayer of Mending by $s1%, and reduces its cooldown by $/1000;s2 sec.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_2': _masks.POM, 'EffectSpellClassMaskB_2': _masks.POM, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


# --- 6,0 Holy Concentration Spirit buffs -------------------------------------------------
holy_concentration_buff_200199 = spell(
    id=200199,
    name='Holy Concentration',
    school=School.HOLY,
    duration_ms=12000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=137, misc_value=4),
    ],
    spell_icon_id=2169,
    notes='HOLY.md 6,0: rank 1 buff, Spirit +10% (base_points=9), 12 s.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases total Spirit by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spirit increased by $s1%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


holy_concentration_buff_200200 = spell(
    id=200200,
    name='Holy Concentration',
    school=School.HOLY,
    duration_ms=12000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=137, misc_value=4),
    ],
    spell_icon_id=2169,
    notes='HOLY.md 6,0: rank 2 buff, Spirit +20% (base_points=19).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases total Spirit by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spirit increased by $s1%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


holy_concentration_buff_200201 = spell(
    id=200201,
    name='Holy Concentration',
    school=School.HOLY,
    duration_ms=12000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=137, misc_value=4),
    ],
    spell_icon_id=2169,
    notes='HOLY.md 6,0: rank 3 buff, Spirit +30% (base_points=29).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases total Spirit by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spirit increased by $s1%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


# --- 6,1 Lightwell auto-heal --------------------------------------------------------------
# Potency system P8: migrated off the legacy bonus_coefficients() mechanism (base_points=289 flat
# + direct=0.4 bonus_coefficients, never level-scaled) to sp_potency=. Base-implied sp_potency=27.4
# from the flat V60 average of 290 (289 base + die_sides=1's +1), matching the already-computed
# mage/priest-potency-report.md row for 200202 exactly (base-implied 27.4 / coefficient-implied
# 49.6, flagged YES mismatch - base wins by default per docs/potency-system.md). This drops the SP
# coefficient from 0.4 to ~0.221 (sp_potency/100 * (1.5/3.5) * 1.88) while keeping the level-60
# base heal at ~290, same tradeoff every other project-wide base-vs-coefficient mismatch resolved
# this way. T=1.5s (cast_time_ms=0 floors to the GCD/off-trigger basis - this is an AI-ticked
# instant heal, not a periodic aura, so kind='heal' not 'heal_periodic'). SpellLevel=0 matches the
# live row (never had a real BaseLevel/SpellLevel set).
lightwell_heal_200202 = spell(
    id=200202,
    name='Lightwell',
    school=School.HOLY,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=23.126, potency_kind='heal', implicit_target_a=1),
    ],
    spell_icon_id=1878,
    notes='HOLY.md 6,1/baseline edits: the Lightwell object\'s own auto-heal, cast by '
          'npc_pet_pri_lightwell (WP-B, pet_priest.cpp) once per sec at the party/raid member most '
          "in need within 20 yds. Potency system P8: migrated from base_points=289 flat + "
          "bonus_coefficients(direct=0.4) to sp_potency=27.4 (base-implied, preserving the ~290 "
          "level-60 heal; see comment above) - no stock-dump conflict at this custom id, so the "
          "prune pass retires the old spell_bonus_data row without needing unbind_bonus_coefficients(). DefenseType 0 -> 1 (2026-11-01, potency audit fix F8): DmgClass NONE made SpellDamageBonusDone / SpellHealingBonusDone return the bare base, so the generated spell power coefficient never applied; MAGIC lets it through (and allows spell crit)."
          ' sp_potency 27.4 -> 23.126 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Holy Priest x0.844).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Heals the target for {pot1}.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'SpellLevel': 0, 'DefenseType': 1},
)


# --- 6,2 Blessed Warding (REPURPOSED talent 411, was Spell Warding) ---------------------
blessed_warding_200203 = spell(
    id=200203,
    name='Blessed Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-3, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=1880,
    notes='HOLY.md 6,2: rank 1 - eff1 spell damage taken -2% (base_points=-3, misc 126 = magic '
          "schools). eff2 hidden marker holding the healing-done-%-per-stack tuning (1%), read by "
          'spell_pri_blessed_warding to size the 200206 buff cast.'
          ' eff2 die_sides 0 -> 1: the healing marker read 0, not 1% (2026-11-24, docs audit).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces spell damage taken by $s1%. Taking area or periodic damage increases your healing done by $s2% for 10 sec, stacking up to 3 times.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(blessed_warding_200203, PROC_FLAG_TAKEN_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_TAKEN_PERIODIC, chance=100)
scripted_by(blessed_warding_200203, 'spell_pri_blessed_warding')


blessed_warding_200204 = spell(
    id=200204,
    name='Blessed Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-5, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=1, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=1880,
    notes='HOLY.md 6,2: rank 2 - damage taken -4% (base_points=-5); healing-done marker 2% (base_points=1).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces spell damage taken by $s1%. Taking area or periodic damage increases your healing done by $s2% for 10 sec, stacking up to 3 times.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(blessed_warding_200204, PROC_FLAG_TAKEN_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_TAKEN_PERIODIC, chance=100)
scripted_by(blessed_warding_200204, 'spell_pri_blessed_warding')


blessed_warding_200205 = spell(
    id=200205,
    name='Blessed Warding',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-7, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, misc_value=126),
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=1880,
    notes='HOLY.md 6,2: rank 3 - damage taken -6% (base_points=-7); healing-done marker 3% (base_points=2).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Reduces spell damage taken by $s1%. Taking area or periodic damage increases your healing done by $s2% for 10 sec, stacking up to 3 times.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(blessed_warding_200205, PROC_FLAG_TAKEN_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_TAKEN_PERIODIC, chance=100)
scripted_by(blessed_warding_200205, 'spell_pri_blessed_warding')


blessed_warding_buff_200206 = spell(
    id=200206,
    name='Blessed Warding',
    school=School.HOLY,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=1, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT),
    ],
    spell_icon_id=1880,
    notes='HOLY.md 6,2: the Blessed Warding buff - healing done % (BasePoints set by script per rank, '
          'CastCustomSpell), CumulativeAura=3, 10 s.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases healing done by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Healing done increased by $s1%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'CumulativeAura': 3, 'EffectChainAmplitude_1': 1.0},
)


# --- 6,3 Radiant Fury (REPURPOSED talent 1765, was Blessed Resilience) -------------------
radiant_fury_200207 = spell(
    id=200207,
    name='Radiant Fury',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=6, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.BONUS_MULTIPLIER),
        Effect(type=EffectType.APPLY_AREA_AURA_RAID, base_points=0, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL, radius_yards=50.0),
    ],
    spell_icon_id=2177,
    notes='HOLY.md 6,3: rank 1 - eff1 SPELLMOD_BONUS_MULTIPLIER (24, the same aura/op Empowered '
          'Healing uses for "additional % of bonus") +7% (base_points=6) scoped Smite|HF|Holy Nova '
          'dmg. eff2 APPLY_AREA_AURA_RAID (65, precedent: Improved Icy Talons 55610) generalized '
          'haste (193) +1% (base_points=0) to raid within 50 yds.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the bonus spell damage of your Smite, Holy Fire and Holy Nova by $s1%, and increases the spell haste of party and raid members within 50 yds by $s2%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.SMITE | _masks.HOLY_FIRE | _masks.HOLY_NOVA_DMG, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


radiant_fury_200208 = spell(
    id=200208,
    name='Radiant Fury',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=13, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.BONUS_MULTIPLIER),
        Effect(type=EffectType.APPLY_AREA_AURA_RAID, base_points=1, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL, radius_yards=50.0),
    ],
    spell_icon_id=2177,
    notes='HOLY.md 6,3: rank 2, +14% (base_points=13) / +2% raid haste (base_points=1).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the bonus spell damage of your Smite, Holy Fire and Holy Nova by $s1%, and increases the spell haste of party and raid members within 50 yds by $s2%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.SMITE | _masks.HOLY_FIRE | _masks.HOLY_NOVA_DMG, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
radiant_fury_200209 = spell(
    id=200209,
    name='Radiant Fury',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.BONUS_MULTIPLIER),
        Effect(type=EffectType.APPLY_AREA_AURA_RAID, base_points=2, implicit_target_a=1, apply_aura=AuraType.HASTE_ALL, radius_yards=50.0),
    ],
    spell_icon_id=2177,
    notes='HOLY.md 6,3: rank 3, +20% (base_points=19) / +3% raid haste (base_points=2). PLAN §8 '
          'accepted risk #5 - this may collide with Improved Moonkin Form.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the bonus spell damage of your Smite, Holy Fire and Holy Nova by $s1%, and increases the spell haste of party and raid members within 50 yds by $s2%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.SMITE | _masks.HOLY_FIRE | _masks.HOLY_NOVA_DMG, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
# --- end Radiant Fury ---


# --- 7,3 Holy Wrath (NEW talent 60018) ---------------------------------------------------
_HOLY_WRATH_DMG_MASK = (_masks.SMITE | _masks.HOLY_FIRE | _masks.HOLY_NOVA_DMG,
                        0,
                        _masks.PENANCE_BOLT | _masks.HW_CHASTISE | _masks.HALO | _masks.DIVINE_STAR)

holy_wrath_200210 = spell(
    id=200210,
    name='Holy Wrath',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2168,
    notes='HOLY.md 7,3: rank 1 - spell criticals deal 165% damage, scoped to Smite|HF|Holy Nova dmg|Penance dmg bolt|Chastise|Halo|Divine Star. '
          'warlock-rework AFFLICTION §4.8 (A1/A2, server-wide): crit-damage SpellMod zeroed, mask cleared; linked to hidden passive 200692 (165%, unchanged - already in sync).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your spell critical strikes now deal 165% damage. This does not stack with other similar effects.\n\n|cFF9D9D9DCapstone Bonus: Direct damaging criticals increase the crit chance of your next Holy spell by 4%, stacking up to 5 times, once per sec. Damaging Holy criticals have a chance to increase magic damage done by 5% for 8 sec.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
linked_spell(holy_wrath_200210.id, 200692, type=2)


holy_wrath_200211 = spell(
    id=200211,
    name='Holy Wrath',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2168,
    notes='HOLY.md 7,3: rank 2, criticals deal 180%. warlock-rework AFFLICTION §4.8: linked to hidden passive 200693.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your spell critical strikes now deal 180% damage. This does not stack with other similar effects.\n\n|cFF9D9D9DCapstone Bonus: Direct damaging criticals increase the crit chance of your next Holy spell by 4%, stacking up to 5 times, once per sec. Damaging Holy criticals have a chance to increase magic damage done by 5% for 8 sec.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
linked_spell(holy_wrath_200211.id, 200693, type=2)


holy_wrath_200212 = spell(
    id=200212,
    name='Holy Wrath',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2168,
    notes='HOLY.md 7,3: rank 3 (final kept rank), criticals deal 200%, plus the '
          'capstone (eff2 hidden DUMMY marker, read by spell_pri_holy_wrath_capstone). procs_on '
          'below has no spell_proc Cooldown - the 1 s crit-stack gate and the separate magic-damage '
          'roll are both script-side so they gate independently. Tooltip capstone line, final rank '
          'plain color. warlock-rework AFFLICTION §4.8: eff1 crit-damage SpellMod zeroed, linked to hidden passive 200694; eff2 (capstone marker) untouched.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your spell critical strikes now deal 200% damage. This does not stack with other similar effects.\n\nCapstone Bonus: Direct damaging criticals increase the crit chance of your next Holy spell by 4%, stacking up to 5 times, once per sec. Damaging Holy criticals have a chance to increase magic damage done by 5% for 8 sec.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
linked_spell(holy_wrath_200212.id, 200694, type=2)
procs_on(holy_wrath_200212, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, hit_mask=PROC_HIT_CRITICAL,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(holy_wrath_200212, 'spell_pri_holy_wrath_capstone')


# 200213's crit mask: every priest Holy heal and nuke. Was the literal (420748992, 134283268, 4) - Renew, Smite, PoH,
# Heal, Flash Heal, Greater Heal, Lesser Heal, Holy Fire, Desperate Prayer, Holy Nova heal, CoH | Binding Heal, Penance
# heal bolt, Guardian Spirit heal | Divine Hymn heal; fix-D 2026-10-31 adds Holy Nova damage, PoM (33110's dw2 bit),
# the Penance damage bolt, the three Holy Words, Divine Star and Halo, and drops Heal / Lesser Heal (retired for
# players, no spell carries those bits).
_HOLY_WRATH_CRIT_MASK = (
    _masks.RENEW | _masks.SMITE | _masks.POH | _masks.FLASH_HEAL | _masks.GREATER_HEAL | _masks.HOLY_FIRE
    | _masks.HOLY_NOVA_DMG | _masks.DESPERATE_PRAYER | _masks.HOLY_NOVA_HEAL | _masks.COH,
    _masks.BINDING_HEAL | _masks.POM | _masks.PENANCE_DMG_BOLT | _masks.PENANCE_HEAL_BOLT | _masks.GUARDIAN_SPIRIT_HEAL,
    _masks.DIVINE_HYMN_HEAL | _masks.DIVINE_STAR | _masks.HALO | _masks.HW_SERENITY | _masks.HW_SANCTIFY
    | _masks.HW_CHASTISE,
)

holy_wrath_crit_200213 = spell(
    id=200213,
    name='Holy Wrath',
    school=School.HOLY,
    duration_ms=5000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=3, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.CRITICAL_CHANCE),
    ],
    spell_icon_id=2168,
    notes='HOLY.md 7,3: capstone clause 1 buff - +4% crit chance to Holy-school priest spells '
          '(base_points=3), CumulativeAura=5, ProcCharges=1 (each stack consumes one charge of the '
          'next Holy spell that crits/casts - WP-B decides the exact consume point), 5 s. Mask is '
          "the standard priest-heal family bits (Flash Heal/Heal/Greater Heal/Binding Heal/Penance/"
          'Prayer of Mending/Prayer of Healing/Circle of Healing, same as Inspiration/Test of '
          "Faith's own scoping) PLUS Smite|Holy Fire (dw1), since \"next Holy spell\" in a damage "
          "capstone's own tooltip most plausibly includes the caster's direct Holy nukes, not only heals. "
          'fix-D 2026-10-31: _HOLY_WRATH_CRIT_MASK adds Holy Nova damage, PoM, the Penance damage bolt, the Holy '
          'Words, Divine Star and Halo (Twin Disciplines passives share the Holy Nova bit, they never crit).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the critical strike chance of your next Holy spell by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Next Holy spell crit chance increased.', 'EquippedItemClass': -1, 'ProcChance': 101, 'ProcCharges': 1, 'CumulativeAura': 5, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _HOLY_WRATH_CRIT_MASK[0], 'EffectSpellClassMaskA_2': _HOLY_WRATH_CRIT_MASK[1], 'EffectSpellClassMaskA_3': _HOLY_WRATH_CRIT_MASK[2], 'EffectChainAmplitude_1': 1.0},
)


holy_wrath_magic_dmg_200214 = spell(
    id=200214,
    name='Holy Wrath',
    school=School.HOLY,
    duration_ms=8000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, misc_value=126),
    ],
    spell_icon_id=2168,
    notes='HOLY.md 7,3: capstone clause 2 buff - +5% magic damage done (base_points=4, misc 126 = '
          'magic schools), 8 s.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases magic damage done by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Magic damage done increased by $s1%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


# --- 8,3 Echo of Light (NEW talent 60019) ------------------------------------------------
_ECHO_HOLY_WORD_MASK = (0, 0, _masks.HW_SERENITY | _masks.HW_SANCTIFY | _masks.HW_CHASTISE)

echo_of_light_200215 = spell(
    id=200215,
    name='Echo of Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=59, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2382,
    notes='HOLY.md 8,3/design doc §5.1: rank 1 - eff1 Holy Words +10% effective (base_points=9), '
          'scoped HW_SERENITY|HW_SANCTIFY|HW_CHASTISE (dw3). eff2 hidden marker holding the Echo '
          "base (60% of the Holy Word's amount, base_points=59; was 25%, raised 2026-11-11 with the 12 s Echo) that spell_pri_echo_of_light_heal/"
          '_damage read via GetEchoOfLightBasePct and then AddPct by Mastery. Was 250/300/350% '
          '"of Mastery" (a pure multiplier, so 0 Mastery meant no Echo at all) - changed 2026-09-22 '
          'per the user: Mastery increases the Echo, it is not a prerequisite for it.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Holy Words are $s1% more effective. Holy Word: Serenity and Holy Word: Sanctify apply a healing Echo, and Holy Word: Chastise applies a damage Echo, for $s2% of the amount over 12 sec, increased by 3 times your Mastery.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_3': _ECHO_HOLY_WORD_MASK[2], 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


echo_of_light_200216 = spell(
    id=200216,
    name='Echo of Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=79, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2382,
    notes='HOLY.md 8,3: rank 2, +20% (base_points=19), Echo base 80% (base_points=79; was 30%, 2026-11-11).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Holy Words are $s1% more effective. Holy Word: Serenity and Holy Word: Sanctify apply a healing Echo, and Holy Word: Chastise applies a damage Echo, for $s2% of the amount over 12 sec, increased by 3 times your Mastery.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_3': _ECHO_HOLY_WORD_MASK[2], 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


echo_of_light_200217 = spell(
    id=200217,
    name='Echo of Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2382,
    notes='HOLY.md 8,3: rank 3, +30% (base_points=29), Echo base 100% (base_points=99; was 35%, 2026-11-11). The '
          'only Mastery consumer in this tree (design doc §1).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Holy Words are $s1% more effective. Holy Word: Serenity and Holy Word: Sanctify apply a healing Echo, and Holy Word: Chastise applies a damage Echo, for $s2% of the amount over 12 sec, increased by 3 times your Mastery.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_3': _ECHO_HOLY_WORD_MASK[2], 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


echo_of_light_heal_200218 = spell(
    id=200218,
    name='Echo of Light',
    school=School.HOLY,
    range_yards=100.0,
    duration_ms=12000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=21, apply_aura=AuraType.PERIODIC_HEAL, amplitude=2000,
            potency_excluded="this row's own notes already document it: per-tick amount script-set "
                              "(reservoir math in spell_pri_echo_of_light_heal/ApplyEchoOfLight, "
                              "spell_priest_holy.cpp, via CastCustomSpell) - D2/F8 - P5-Priest."),
    ],
    spell_icon_id=2382,
    notes='HOLY.md 8,3/design doc §5.1: healing Echo - 12 s, 6 ticks at a fixed 2 s interval (was 6 s / 3 ticks; user 2026-11-11), per-tick '
          'amount script-set (reservoir math in spell_pri_echo_of_light_heal). '
          'range_yards=100 because a spell with no range_yards gets RangeIndex 0, which the '
          'engine reads as a NULL RangeEntry -> GetMaxRange() 0.0 -> the cast only ever '
          'reaches a unit at distance 0, i.e. the caster. Spell::CheckRange runs on triggered '
          'casts too ("Triggered spells also have range check") and only exempts RangeIndex 1, '
          'so index 0 is not exempt - the Echo silently applied to the priest alone (playtest '
          '2026-09-22). These auras are never cast directly, only by the script onto a unit the '
          'parent Holy Word already hit and validated, so any range check is redundant - 100 yd '
          'makes it a non-issue rather than coupling this row to each parent spell range. '
          'implicit_target_a=21 (TARGET_UNIT_TARGET_ALLY), NOT 1/TARGET_UNIT_CASTER: the script '
          'casts this at the healed ally, but an effect whose implicit target is CASTER resolves '
          'back to the priest no matter what unit CastCustomSpell was handed - so the Echo landed '
          'on the caster (playtest 2026-09-22). 21 matches stock Renew (139) and Divine Aegis '
          "(47753), and this pass's own already-working Guiding Star (200158)/Spirit Shell (200167). "
          'AttributesEx2|=SPELL_ATTR2_CANT_CRIT (0x20000000) and '
          'AttributesEx3|=SPELL_ATTR3_SUPPRESS_CASTER_PROCS|SPELL_ATTR3_SUPPRESS_TARGET_PROCS|'
          'SPELL_ATTR3_IGNORE_CASTER_MODIFIERS (0x10000|0x20000|0x20000000) implement the design '
          "doc's exemptions (cannot crit, cannot proc, snapshotted done-mods). No family bits, by "
          'design (PLAN §2: "no talent can accidentally SpellMod" the Echo).',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Heals the target every $t1 sec.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Healing every $t1 sec.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'AttributesEx2': 536870912, 'AttributesEx3': 536936448, 'EffectChainAmplitude_1': 1.0},
)


echo_of_light_damage_200219 = spell(
    id=200219,
    name='Echo of Light',
    school=School.HOLY,
    range_yards=100.0,
    duration_ms=12000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=2000,
            potency_excluded="same reason as 200218 (its sibling): per-tick amount script-set via "
                              "CastCustomSpell (ApplyEchoOfLight, spell_priest_holy.cpp) - D2/F8 - "
                              "P5-Priest."),
    ],
    spell_icon_id=2382,
    notes='HOLY.md 8,3: damage Echo, same shape as 200218 - 12 s, 6 ticks, fixed 2 s interval, '
          'implicit_target_a=6 (TARGET_UNIT_TARGET_ENEMY) for the same reason 200218 uses 21 - '
          'see its note, as is range_yards=100 (RangeIndex 0 = max range 0 = self only). '
          'see its note; 6 matches stock Shadow Word: Pain/Vampiric Touch and Chastise (200223). '
          'same CANT_CRIT/SUPPRESS_PROCS/IGNORE_CASTER_MODIFIERS attributes, no family bits.',
    raw_overrides={'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Deals damage to the target every $t1 sec.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Damage every $t1 sec.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'AttributesEx2': 536870912, 'AttributesEx3': 536936448, 'EffectChainAmplitude_1': 1.0},
)


# --- 9,2 Epiphany of Light (NEW talent 60020) --------------------------------------------
epiphany_of_light_200220 = spell(
    id=200220,
    name='Epiphany of Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DOT),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=33151),
    ],
    spell_icon_id=1876,
    notes='HOLY.md 9,2: rank 1 - eff1 SPELLMOD_DOT +20% (base_points=19) scoped Holy Fire. eff2 '
          'procs Surge of Light (33151) at 2% chance (procs_on below), 5 s internal lockout.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the periodic damage of your Holy Fire by $s1%, and gives it a 2% chance to trigger Surge of Light. Once per 5 sec.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.HOLY_FIRE, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(epiphany_of_light_200220, PROC_FLAG_DONE_PERIODIC, family_name=6, family_mask=(_masks.HOLY_FIRE, 0, 0),
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=2, cooldown_ms=5000)


epiphany_of_light_200221 = spell(
    id=200221,
    name='Epiphany of Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=39, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DOT),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=33151),
    ],
    spell_icon_id=1876,
    notes='HOLY.md 9,2: rank 2, +40% (base_points=39), 4% chance.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the periodic damage of your Holy Fire by $s1%, and gives it a 4% chance to trigger Surge of Light. Once per 5 sec.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.HOLY_FIRE, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(epiphany_of_light_200221, PROC_FLAG_DONE_PERIODIC, family_name=6, family_mask=(_masks.HOLY_FIRE, 0, 0),
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=4, cooldown_ms=5000)


epiphany_of_light_200222 = spell(
    id=200222,
    name='Epiphany of Light',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=59, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DOT),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=33151),
    ],
    spell_icon_id=1876,
    notes='HOLY.md 9,2: rank 3, +60% (base_points=59), 6% chance.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the periodic damage of your Holy Fire by $s1%, and gives it a 6% chance to trigger Surge of Light. Once per 5 sec.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.HOLY_FIRE, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(epiphany_of_light_200222, PROC_FLAG_DONE_PERIODIC, family_name=6, family_mask=(_masks.HOLY_FIRE, 0, 0),
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=6, cooldown_ms=5000)


# --- 9,3 Holy Word: Chastise buff --------------------------------------------------------
chastise_buff_200224 = spell(
    id=200224,
    name='Chastise',
    school=School.HOLY,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
    ],
    spell_icon_id=90104,
    notes='HOLY.md 9,3/§2 "Chastise follow-up": +30% Smite/Holy Fire damage (base_points=29), 10 s, '
          'applied by Holy Word: Chastise\'s own effect_2 TRIGGER_SPELL (self).',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage of your next Smite or Holy Fire by $s1%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Smite and Holy Fire damage increased by $s1%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectSpellClassMaskA_1': _masks.SMITE | _masks.HOLY_FIRE, 'EffectChainAmplitude_1': 1.0},
)


# --- Halo healing-taken buff (baseline edit, HOLY.md "Halo healing-taken") --------------
halo_healing_taken_200173 = spell(
    id=200173,
    name='Halo',
    school=School.HOLY,
    dispel=DispelType.MAGIC,
    range_yards=50000.0,  # script-cast on an ally: RangeIndex 0 = 0yd, fails CheckRange
    duration_ms=10000,
    effects=[
        None,
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=21, apply_aura=AuraType.MOD_HEALING_RECEIVED),
    ],
    spell_icon_id=90102,
    notes='HOLY.md "Halo healing-taken"/design doc §3: +10% Holy healing received from the caster '
          '(base_points=9), 10 s - mirrors stock Grace\'s (47930) exact shape: MOD_HEALING_RECEIVED '
          '(283) lives on effect_2 (letter B) with effect_1 empty, and the caster-scoping ("from '
          'that caster only") is native to the aura (Unit.cpp:9607-9613 checks '
          'caster->GetGUID()==aurEff->GetCasterGUID(), confirmed by reading '
          'Unit::SpellHealingBonusTaken before writing this row, per the plan\'s instruction) - no '
          'script needed for that part. Classmask (letter B = effect index 2) reuses Grace\'s own '
          '"all priest healing spells" mask verbatim: 283 has no school-restriction knob of its '
          'own (confirmed by reading HandleAuraModHealingReceived/SpellHealingBonusTaken - it '
          'checks caster GUID and classmask only, never SpellSchoolMask), so "Holy healing" is '
          'realized via the priest-heal family bits rather than an actual school filter, same '
          'approach the codebase already uses for Grace. Cast by spell_pri_halo_pulse (WP-B, '
          'spell_priest_new.cpp) on each target Halo heals.',
    raw_overrides={'AttributesEx3': 262272, 'AttributesEx5': 32, 'AttributesEx7': 268435456, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases Holy healing received from the caster by $s2%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Healing received from the caster increased by $s2%.', 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectDieSides_1': 1, 'EffectBasePoints_1': -1, 'EffectSpellClassMaskB_1': 423894593, 'EffectSpellClassMaskB_2': 65572, 'EffectSpellClassMaskB_3': 2147500036, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


# --- Priest Shadow rework (docs/reworks/priest-shadow-rework.md, priest-rework.SHADOW.md) -------
# WP-0 prep: rows pulled in via `pull_dsl.py 15270 15335 15336 15271 47948 63675 --constants`
# (priest-rework.SHADOW.md "WP-0 prep" step 1) - previously bare-int `ranks=[...]` entries in
# priest_talents.py (Spirit Tap) or npc.csv legacy rows (Spirit Tap's 15271 buff, Pain and
# Suffering's 47948 proc target, Improved Devouring Plague's 63675 instant-chunk spell); the
# matching npc.csv rows were deleted per pull_dsl.py's own printed note (an ID declared in both is
# a generate.py hard error). Pasted verbatim from pull_dsl.py's output - WP-A retunes these in
# place for the rework (Spirit Tap merge with Improved Spirit Tap, etc; see SHADOW.md's talent
# table 0,0).
# Priest Shadow rework (SHADOW.md (0,0)): Spirit Tap MERGED with Improved Spirit Tap. eff1's
# PROC_TRIGGER_SPELL target moves from the old on-kill buff (15271) to a new rank-scaled buff
# (200240/241/242, declared later in this file) that also carries the old Improved Spirit Tap
# mechanism (crit rating from Spirit). ProcTypeMask=0 disables the stock "on kill" DBC-level
# auto-proc entirely - procs_on() below is what the engine actually uses now (crit direct-Shadow-
# damage or Mind Flay damage, chance=100 on every rank; only the buff's own magnitude scales by rank).
spirit_tap_15270 = spell(
    id=15270,
    name='Spirit Tap',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200240),
    ],
    spell_icon_id=152,
    notes='Priest Shadow rework (SHADOW.md (0,0)): see the block comment above for the merge. 2026-10-08: spell_proc row gains PROC_ATTR_TRIGGERED_CAN_PROC (AttributesMask 0 -> 2) (bug fix: triggered Mind Flay ticks never procd).',
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 0, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your critical strikes with direct damage Shadow spells and Mind Flay grant Spirit Tap, increasing your Spirit by $200240s1% and your mana regeneration while casting by $200240s2% for $200240d. While Spirit Tap is active you gain $200240s3% of your Spirit as spell critical strike rating. This does not stack with similar effects.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)
# PROC_ATTR_TRIGGERED_CAN_PROC on all three ranks: Mind Flay's ticks (58381) are triggered casts of the channel,
# and the core drops procs from triggered spells without it (SpellAuras.cpp), so Mind Flay crits never proc'd.
procs_on(spirit_tap_15270, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_PERIODIC,
         school_mask=School.SHADOW, hit_mask=PROC_HIT_CRITICAL, family_name=6,
         family_mask=(_masks.MIND_BLAST | _masks.MIND_FLAY_TICK, _masks.SWD, _masks.MIND_FLAY),
         spell_phase_mask=PROC_SPELL_PHASE_HIT,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)


spirit_tap_15335 = spell(
    id=15335,
    name='Spirit Tap',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200241),
    ],
    spell_icon_id=152,
    notes='Priest Shadow rework (SHADOW.md (0,0)): see spirit_tap_15270 (rank 1) for the merge. 2026-10-08: spell_proc row gains PROC_ATTR_TRIGGERED_CAN_PROC (AttributesMask 0 -> 2) (bug fix: triggered Mind Flay ticks never procd).',
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 0, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your critical strikes with direct damage Shadow spells and Mind Flay grant Spirit Tap, increasing your Spirit by $200241s1% and your mana regeneration while casting by $200241s2% for $200241d. While Spirit Tap is active you gain $200241s3% of your Spirit as spell critical strike rating. This does not stack with similar effects.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)
procs_on(spirit_tap_15335, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_PERIODIC,
         school_mask=School.SHADOW, hit_mask=PROC_HIT_CRITICAL, family_name=6,
         family_mask=(_masks.MIND_BLAST | _masks.MIND_FLAY_TICK, _masks.SWD, _masks.MIND_FLAY),
         spell_phase_mask=PROC_SPELL_PHASE_HIT,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)


spirit_tap_15336 = spell(
    id=15336,
    name='Spirit Tap',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=1, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=200242),
    ],
    spell_icon_id=152,
    notes='Priest Shadow rework (SHADOW.md (0,0)): see spirit_tap_15270 (rank 1) for the merge. 2026-10-08: spell_proc row gains PROC_ATTR_TRIGGERED_CAN_PROC (AttributesMask 0 -> 2) (bug fix: triggered Mind Flay ticks never procd).',
    raw_overrides={'CastingTimeIndex': 1, 'ProcTypeMask': 0, 'DurationIndex': 0, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your critical strikes with direct damage Shadow spells and Mind Flay grant Spirit Tap, increasing your Spirit by $200242s1% and your mana regeneration while casting by $200242s2% for $200242d. While Spirit Tap is active you gain $200242s3% of your Spirit as spell critical strike rating. This does not stack with similar effects.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_1': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)
procs_on(spirit_tap_15336, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_PERIODIC,
         school_mask=School.SHADOW, hit_mask=PROC_HIT_CRITICAL, family_name=6,
         family_mask=(_masks.MIND_BLAST | _masks.MIND_FLAY_TICK, _masks.SWD, _masks.MIND_FLAY),
         spell_phase_mask=PROC_SPELL_PHASE_HIT,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)


# Priest Shadow rework (SHADOW.md (0,0)/(5,2)): orphaned by the Spirit Tap merge above - no
# granted_by_talent references this id anymore (talent 2027, old Improved Spirit Tap, is fully
# repurposed into Insatiable Thirst at (5,2)). Left declared, unreferenced, per repo convention.
spirit_tap_15271 = spell(
    id=15271,
    name='Spirit Tap',
    school=School.SHADOW,
    dispel=DispelType.MAGIC,
    attributes=134217728,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=0.0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=82, implicit_target_a=1, apply_aura=AuraType.MOD_MANA_REGEN_INTERRUPT),
    ],
    spell_icon_id=152,
    notes='pulled from existing data',
    raw_overrides={'CastingTimeIndex': 1, 'ProcChance': 101, 'RangeIndex': 1, 'EquippedItemClass': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 1', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Spirit increased by $s1% and allows $s2% of mana regeneration while casting.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spirit increased by $s1% and allows $s2% of mana regeneration while casting.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_2': 4096, 'SpellClassMask_3': 1024, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_2': 1.0, 'EffectBonusMultiplier_3': 1.0},
)


pain_and_suffering_47948 = spell(
    id=47948,
    name='Pain and Suffering',
    school=School.NORMAL,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=-1,
    effects=[
        Effect(type=77, implicit_target_a=6),
    ],
    spell_icon_id=2874,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 4, 'AttributesEx3': 131072, 'CastingTimeIndex': 1, 'ProcChance': 101, 'EquippedItemClass': -1, 'EffectDieSides_2': 1, 'EffectBasePoints_2': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712172, 'Description_Lang_Mask': 16712188, 'AuraDescription_Lang_Mask': 16712188, 'SpellClassSet': 6, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


improved_devouring_plague_63675 = spell(
    id=63675,
    name='Improved Devouring Plague',
    school=School.SHADOW,
    dispel=DispelType.MAGIC,
    attributes=65536,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, implicit_target_a=6,
            potency_excluded="percent-of-other-damage, script-driven: spell_pri_devouring_plague::"
                              "HandleApplyEffect (spell_priest.cpp) CastCustomSpells "
                              "SPELL_PRIEST_DEVOURING_PLAGUE_INSTANT_CHUNK (this id) with a portion of "
                              "Devouring Plague's own total periodic effect, never read from this "
                              "row's own base_points - P5-Priest."),
    ],
    spell_icon_id=3790,
    notes='pulled from existing data',
    raw_overrides={'AttributesEx2': 524288, 'ShapeshiftMask': 134217728, 'CastingTimeIndex': 1, 'ProcChance': 101, 'BaseLevel': 20, 'SpellLevel': 20, 'EquippedItemClass': -1, 'EffectDieSides_2': 1, 'EffectBasePoints_2': -1, 'EffectMultipleValue_1': 1.0, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_enUS': 'Increases the periodic damage done by your Devouring Plague, and when you cast Devouring Plague you instantly deal damage equal to a portion of its total periodic effect.', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712188, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500, 'SpellClassSet': 6, 'SpellClassMask_3': 8, 'DefenseType': 1, 'PreventionType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


# --- Priest Shadow rework: new spells, ID block 200240-200272 (SHADOW.md's "ID map") -------------
# Trigger-only half of the block (never directly cast by the player) - Call of the Void (200248)
# and Surrender to Madness (200269) are player_castable=True and live in priest_spells.py instead,
# per source/classes/README.md's player-castable heuristic.

spirit_tap_buff_200240 = spell(
    id=200240,
    name='Spirit Tap',
    school=School.SHADOW,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=24, implicit_target_a=1, apply_aura=AuraType.MOD_MANA_REGEN_INTERRUPT),
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.MOD_RATING_FROM_STAT, misc_value=1792),
    ],
    spell_icon_id=152,
    notes='Priest Shadow rework (SHADOW.md (0,0)): Spirit Tap buff rank 1 - +10% Spirit (misc 4), '
          '+25% mana regen while casting, +5% of Spirit as all-crit rating (misc 1792 - PLAN §1\'s '
          'generalized-crit convention; EffectMiscValueB_3=4 selects the Spirit stat for effect 3, '
          'same "EffectMiscValueB_N selects the stat MOD_RATING_FROM_STAT reads" pattern meditation_'
          '14777/mental_strength_18551 already use in this file). 15 s, refreshed on each proc.',
    raw_overrides={'EffectMiscValueB_3': 4, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Spirit increased by $s1%. Mana regeneration while casting allowed at $s2%. Spell critical strike rating increased by $s3% of Spirit.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spirit and crit rating increased, mana regenerates while casting.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


spirit_tap_buff_200241 = spell(
    id=200241,
    name='Spirit Tap',
    school=School.SHADOW,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=49, implicit_target_a=1, apply_aura=AuraType.MOD_MANA_REGEN_INTERRUPT),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.MOD_RATING_FROM_STAT, misc_value=1792),
    ],
    spell_icon_id=152,
    notes='Priest Shadow rework (SHADOW.md (0,0)): Spirit Tap buff rank 2 - see spirit_tap_buff_200240.',
    raw_overrides={'EffectMiscValueB_3': 4, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Spirit increased by $s1%. Mana regeneration while casting allowed at $s2%. Spell critical strike rating increased by $s3% of Spirit.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spirit and crit rating increased, mana regenerates while casting.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


spirit_tap_buff_200242 = spell(
    id=200242,
    name='Spirit Tap',
    school=School.SHADOW,
    dispel=DispelType.MAGIC,
    cast_time_ms=0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE, misc_value=4),
        Effect(type=EffectType.APPLY_AURA, base_points=74, implicit_target_a=1, apply_aura=AuraType.MOD_MANA_REGEN_INTERRUPT),
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.MOD_RATING_FROM_STAT, misc_value=1792),
    ],
    spell_icon_id=152,
    notes='Priest Shadow rework (SHADOW.md (0,0)): Spirit Tap buff rank 3 - see spirit_tap_buff_200240.',
    raw_overrides={'EffectMiscValueB_3': 4, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Spirit increased by $s1%. Mana regeneration while casting allowed at $s2%. Spell critical strike rating increased by $s3% of Spirit.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Spirit and crit rating increased, mana regenerates while casting.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


darkness_buff_200243 = spell(
    id=200243,
    name='Darkness',
    school=School.SHADOW,
    cast_time_ms=0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-101, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
        Effect(type=EffectType.APPLY_AURA, base_points=-101, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
    ],
    spell_icon_id=164,
    notes="Priest Shadow rework (SHADOW.md (0,2)): Darkness's own proc buff - next Mind Blast costs "
          'no mana (SPELLMOD_COST -100%) and has no cooldown (SPELLMOD_COOLDOWN -100%), both scoped '
          'to Mind Blast only. ProcCharges=1 - consumed on the next matching cast (stock SpellMod '
          'charge-consumption mechanic). Cast by spell_pri_darkness (WP-B) on Darkness\'s own proc.',
    raw_overrides={'ProcCharges': 1, 'SpellClassSet': 6, 'EffectSpellClassMaskA_1': _masks.MIND_BLAST, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your next Mind Blast costs no mana and has no cooldown.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Next Mind Blast free and off cooldown.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


tentacles_of_madness_200244 = spell(
    id=200244,
    name='Tentacles of Madness',
    school=School.NORMAL,
    attributes=448,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=15, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2296,
    notes='Priest Shadow rework (SHADOW.md (3,0)): passive marker for the new talent (repurposes 463, '
          'was Shadow Focus at 1,2). base_points=15 (literal, die_sides=0) mirrors the 15% Mind Blast '
          'spawn chance WP-B hardcodes in spell_pri_mind_blast_shadow - not read by the script, just a '
          "documentation echo of the tooltip's own number.",
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Teaches Tentacle of Madness. Your Mind Blast has a 15% chance to summon one, and always summons one if none has been summoned this way in the last 25 sec.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


summon_tentacle_of_madness_200245 = spell(
    id=200245,
    name='Summon Tentacle of Madness',
    school=School.SHADOW,
    cast_time_ms=0,
    duration_ms=10000,
    effects=[
        Effect(type=EffectType.SUMMON, implicit_target_a=1, misc_value=300102),
    ],
    spell_icon_id=2296,
    notes='Priest Shadow rework (SHADOW.md (3,0) / ID map): guardian summon, cast by TrySummonTentacle '
          '(PriestMechanics, WP-B). EffectMiscValue_1=300102 (creature entry, WP-0\'s hand-written '
          'pending_db_world migration). EffectMiscValueB_1=1021 (SummonPropertiesEntry - Mirror '
          "Image/Summon Gargoyle's own owner-linked-guardian-no-pet-bar id, pre-verified during "
          'planning per PLAN/SHADOW.md - not independently verifiable through this pipeline, used '
          'verbatim). 10 s duration; npc_pri_tentacle_of_madness (WP-B) manages targeting/despawn.',
    raw_overrides={'EffectMiscValueB_1': 1021, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Summons a Tentacle of Madness.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


mind_flay_58381 = spell(
    id=58381,
    name='Mind Flay',
    school=School.SHADOW,
    cast_time_ms=0,
    cooldown_ms=0,
    category_cooldown_ms=0,
    mana_cost=0,
    mana_cost_pct=0,
    range_yards=50000.0,
    duration_ms=-1,
    effects=[
        # base_potency=0.0: this effect carries NO base damage of its own - the amount comes from
        # 15407's effect 3 (PERIODIC_TRIGGER_SPELL_WITH_VALUE passes it as BASE_POINT0), already
        # level-scaled there from MIND_FLAY_TICK_POTENCY. A generated base would be added on top of
        # it (RealPointsPerLevel is applied to a passed value too; only the potency correction is
        # skipped for a caller-supplied value), so base_potency=0.0 keeps this row at the stock
        # BasePoints -1 / DieSides 1 / RealPointsPerLevel 0 (a net 0 base) and sp_potency only
        # generates the spell-power coefficient: 62.978 / 100 * (1.0 s tick / 3.5) = 0.1799 in
        # EffectBonusMultiplier_1. time_basis_ms=1000 is the channel's tick interval, since this
        # row is a direct hit on its own (cast_time_ms 0 would otherwise default T to 1.5 s).
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=MIND_FLAY_TICK_POTENCY, base_potency=0.0, potency_kind='direct', time_basis_ms=1000, implicit_target_a=77),
    ],
    spell_icon_id=548,
    notes="Mind Flay's per-tick damage helper (stock rank 9 row), brought under the DSL 2026-11-01 "
          "(DPS balance pass 1031, user ruling: Mind Flay fully potency-based; row moved out of npc.csv). Its spell-power "
          "coefficient was the stock spell_bonus_data row (58381, direct_bonus 0.257), which beats "
          "the DBC EffectBonusMultiplier; that row is retired by unbind_bonus_coefficients() below "
          "and the coefficient now comes from sp_potency=MIND_FLAY_TICK_POTENCY (83.97, 1 s tick): "
          "EffectBonusMultiplier_1 0.257 -> 0.2399. MIND_FLAY_TICK_POTENCY 83.97 -> 62.978 (2026-11-16, single-target pass to 1,000 on the "
          "Normal-tier kits, user ruling: Mind Flay -25%), so EffectBonusMultiplier_1 0.2399 -> 0.1799."
          ' MIND_FLAY_TICK_POTENCY 75.573 -> 56.906 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Shadow Priest x0.753); sp_potency follows the constant.'
          ' MIND_FLAY_TICK_POTENCY 56.906 -> 53.2091 (2026-11-26, raid-buff-sets retune R1, user ruling: Shadow Priest x0.935); sp_potency follows the constant.'
          ' MIND_FLAY_TICK_POTENCY 53.2091 -> 47.356 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Shadow-only spells x0.89); sp_potency follows the constant.'
          ' MIND_FLAY_TICK_POTENCY 47.356 -> 46.70995 (x0.986) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Shadow Priest x0.907 uniform; Shadowform 15% -> 5% carries x0.913 of it on every Shadow spell, Shadow-only spells take the rest to land 1,520 (x0.901 overall)); sp_potency follows the constant.',
    raw_overrides={'AttributesEx2': 4, 'AttributesEx3': 1073741824, 'CastingTimeIndex': 1, 'InterruptFlags': 15, 'ChannelInterruptFlags': 31788, 'ProcChance': 101, 'EquippedItemClass': -1, 'EffectDieSides_2': 1, 'EffectBasePoints_2': -1, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': 'Rank 9', 'NameSubtext_Lang_Mask': 16712190, 'Description_Lang_enUS': "Assault the target's mind with Shadow energy, causing Shadow damage over $48156d and slowing the target to $15407s2% of their movement speed.", 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Movement speed slowed to $15407s2% of normal.', 'AuraDescription_Lang_Mask': 16712190, 'SpellClassSet': 6, 'SpellClassMask_1': 8388608, 'SpellLevel': 0, 'DefenseType': 1, 'PreventionType': 1, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0, 'EffectBonusMultiplier_3': 1.0},
)
unbind_bonus_coefficients(mind_flay_58381)  # retires the stock spell_bonus_data row (58381, direct_bonus 0.257) that beat the generated potency coefficient (D1)


tentacle_mind_flay_200246 = spell(
    id=200246,
    name='Mind Flay',
    school=School.SHADOW,
    attributes=65536,
    cast_time_ms=0,
    range_yards=40.0,
    duration_ms=3000,
    mana_cost=0,
    mana_cost_pct=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, sp_potency=26.81227, base_potency=0.0, potency_kind='periodic', implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=1000),
    ],
    spell_icon_id=548,
    notes="Priest Shadow rework (SHADOW.md (3,0) / ID map): the tentacle's own channeled Mind Flay "
          "clone. Deliberately NOT a copy of stock Mind Flay 15407's exact effect shape (which ticks "
          'via a PERIODIC_TRIGGER_SPELL_WITH_VALUE-type effect that calls a shared, family-less '
          'helper spell, 58381) - that would prevent Lash of Insanity\'s SPELLMOD_DAMAGE from ever '
          'matching on the dword3 MIND_FLAY bit, since 58381 carries its Mind Flay bit in dword1 '
          '(0x800000) instead. (Lash is now scoped to BOTH dwords so it reaches the priest\'s own '
          'Mind Flay too - see lash_of_insanity_200253 - but this row keeping a real PERIODIC_DAMAGE '
          'effect of its own is still what lets the tentacle be modified independently.) '
          'range_yards=40 rather than the RangeIndex 1 the other new rows here carry: those are all '
          'self-cast or triggered, whereas npc_pri_tentacle_of_madness DoCasts this non-triggered at '
          'up to its own 40 yd target-search radius. (Spell::CheckRange short-circuits on '
          'RangeEntry ID 1, so RangeIndex 1 would not actually break the cast today - but a 40 yd '
          'channel should not be leaning on that engine special case.) '
          'Instead this row carries its own real PERIODIC_DAMAGE effect with '
          'SpellClassSet=6 and SpellClassMask_3=MIND_FLAY (the real Mind Flay bit, deliberately '
          'shared - PLAN §4.4), so modOwner->ApplySpellMod(200246, ...) resolves against the owner\'s '
          'Mind-Flay-scoped talents via GetSpellModOwner(). base_points=0 (die_sides=0, fully '
          'coefficient-driven) + bonus_coefficients(dot=0.257) below, matching stock Mind Flay\'s own '
          'live per-tick coefficient (58381\'s spell_bonus_data row, data/sql/base/db_world/'
          'spell_bonus_data.sql: "(58381,0.257,0,0,0,\'Priest - Mind Flay\')" - LEAST CONFIDENT part '
          'of this row: stock Mind Flay 15407 also carries its own EffectBonusMultiplier_3=0.271 on '
          'its DBC row, a different number through a different mechanism (SpellInfo::Effects[i]. '
          'BonusMultiplier, Unit.cpp:8661/9450) that this row does NOT replicate - flagged for review. '
          'No snare effect (design doc §4.1: the tentacle only channels damage, no slow). No mana '
          'cost. AttributesEx |= SPELL_ATTR1_NO_THREAT (0x400) on top of stock Mind Flay\'s own '
          'AttributesEx (67125252 - confirmed SPELL_ATTR1_IS_CHANNELED (0x4) already set) so the '
          "tentacle's channel generates no threat, matching the design doc's \"Generates no threat "
          'for the priest.\" spell_pri_tentacle_mind_flay (WP-B, AuraScript) hooks OnEffectPeriodic '
          'for the 1-Madness-per-tick generation. dot bonus coefficient 0.257 -> 0.2313 (2026-10-08, DPS balance pass, user ruling: Shadow damage). dot bonus coefficient 0.2313 -> 0.2429 (2026-10-08, DPS balance pass, user ruling: Tentacle Mind Flay x1.05, round 10). dot bonus coefficient 0.2429 -> 0.2186 (2026-11-01, DPS balance pass 1031, user ruling: Mind Flay -10%). Converted 2026-11-01 (user ruling: Mind Flay fully potency-based) from the hand-set bonus_coefficients(dot=0.2186) to sp_potency=76.51 (periodic, 1 s tick: 76.51 / 100 / 3.5 = 0.2186, damage unchanged) with base_potency=0.0 so the base stays 0 and the damage stays fully coefficient-driven. sp_potency 76.51 -> 68.859 (2026-11-01, DPS balance pass 1031 round B3, user ruling: Mind Flay Tentacle -10%).'
          ' sp_potency 68.859 -> 51.851 (2026-11-17, weapon scaling WS2 Normal trim, user ruling: Shadow Priest x0.753).'
          ' sp_potency 51.851 -> 25.9255 (2026-11-21, level60-stat-curve round S9: targeted trims after S8, user ruling: Shadow, Tentacle of Madness Mind Flay x0.50).'
          ' sp_potency 25.9255 -> 31.1106 (2026-11-21, level60-stat-curve round S11: trims after S10, user ruling: Shadow, Tentacle of Madness Mind Flay x0.60 of the S8 value instead of x0.50).'
          ' Effect 1 sp_potency 31.1106 -> 29.0884 (2026-11-26, raid-buff-sets retune R1, user ruling: Shadow Priest x0.935).'
          ' sp_potency 29.0884 -> 25.88868 (2026-11-27, gear-scaling GS3 ilvl 66 retune, user ruling: Shadow-only spells x0.89).'
          ' sp_potency 25.88868 -> 29.77198 (2026-11-30, gear-scaling GS5 S5d, user ruling Shadow D: the tentacle no longer copies the'
          " owner's haste, so this ticks once per second at any haste; x1.15 keeps the ilvl 66 kit's 14.6% haste neutral)."
          " sp_potency 29.77198 -> 26.81227 (base_potency stays 0) (x0.901) (2026-12-02, gear-scaling GS5 step 5 ilvl 66 retune, user ruling: Shadow Priest x0.907 uniform; the tentacle does not get Shadowform 15% -> 5% (guardians skip the owner's damage-done auras), so it takes the Shadow-only x0.901 here).",
    raw_overrides={'AttributesEx': 67126276, 'AttributesEx2': 524288, 'AttributesEx5': 134225920, 'AttributesEx6': 8388608, 'SpellVisualID_1': 12637, 'ChannelInterruptFlags': 31756, 'DefenseType': 1, 'FacingCasterFlags': 1, 'InterruptFlags': 15, 'CastingTimeIndex': 1, 'SpellClassSet': 6, 'SpellLevel': 0, 'SpellClassMask_3': _masks.MIND_FLAY, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Assaults the target's mind with Shadow energy, causing Shadow damage over 3 sec.", 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
# SpellVisualID_1 12637 is stock Mind Flay's own channel visual (shared by 15407/17313/17314).
# Without it the tentacle's channel is invisible - damage ticks and the debuff land, but no beam
# is drawn (playtest 2026-09-23). A pulled clone doesn't inherit it: 200246 was authored from
# scratch rather than copied from 15407's row.
# bonus_coefficients(tentacle_mind_flay_200246, dot=0.2186) retired 2026-11-01 for sp_potency=76.51 on the effect above (76.51 / 100 * (1.0 s / 3.5) = 0.2186, the same coefficient); history: 0.2429 -> 0.2186 (2026-11-01, DPS balance pass 1031, user ruling: Mind Flay -10%); 0.257 -> 0.2313 (2026-10-08, DPS balance pass, user ruling: Shadow damage); 0.2313 -> 0.2429 (2026-10-08, round 10, x1.05)
scripted_by(tentacle_mind_flay_200246, 'spell_pri_tentacle_mind_flay')


corrupted_soul_200247 = spell(
    id=200247,
    name='Corrupted Soul',
    school=School.SHADOW,
    dispel=DispelType.NONE,
    cast_time_ms=0,
    duration_ms=3000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=6, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=1000,
            potency_excluded="this row's own notes already document it: base_points=0, script-set via "
                              "CastCustomSpell/SPELLVALUE_BASE_POINT0 (triggering damage x 0.2/3) - "
                              "percent-of-other-damage plus D2/F8 - P5-Priest."),
    ],
    spell_icon_id=55,
    notes='Priest Shadow rework (SHADOW.md (3,2) / ID map): Shadow Reach\'s DoT. base_points=0 - '
          'spell_pri_shadow_reach_capstone (WP-B) casts this via CastCustomSpell/SPELLVALUE_BASE_POINT0 '
          '(BP0 = triggering damage x 0.2 / 3, PLAN §2 default), so the DBC row carries no static '
          'amount of its own. 3 ticks over 3 s (amplitude 1000). implicit_target_a=6 '
          '(TARGET_UNIT_TARGET_ENEMY), not 1 (TARGET_UNIT_CASTER) as this row originally shipped - '
          "with caster targeting the engine ignores the explicit target spell_pri_shadow_reach_capstone "
          'passes to CastCustomSpell and the DoT lands on the priest instead of the enemy.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Corrupts the soul, dealing Shadow damage over time.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


call_of_the_void_buff_200249 = spell(
    id=200249,
    name='Call of the Void',
    school=School.SHADOW,
    cast_time_ms=0,
    duration_ms=15000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=90104,
    notes='Priest Shadow rework (SHADOW.md (4,0) / ID map): Call of the Void\'s own marker buff. '
          'base_points=0 - spell_pri_call_of_the_void (WP-B) sets the amount via CastCustomSpell/'
          'SPELLVALUE_BASE_POINT0 (consumed Madness / 2, 0.5% per Madness). The tentacle damage path '
          "reads this buff's live amount directly off the owner (Priest::ApplyDoneDamagePctMods), so "
          'tentacles summoned during the 15 s window pick it up automatically.',
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': "Increases your Tentacles of Madness' damage.", 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': "Tentacle of Madness damage increased.", 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


deathspeaker_200250 = spell(
    id=200250,
    name='Deathspeaker',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=32, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=1980,
    notes='Priest Shadow rework (SHADOW.md (4,1) / ID map): NEW talent, repurposes 1777 (was Focused '
          'Mind at 4,3). eff1 SPELLMOD_DAMAGE scoped to Shadow Word: Death (dword2 SWD) +10/20/30% '
          '(letter A, dword 2). eff2 DUMMY = backlash-tentacle roll chance 15/30/45% (subject to the '
          'shared ICD). eff3 DUMMY = kill-tentacle roll chance 33/66/100% (no ICD). Both rolls live in '
          'spell_pri_shadow_word_death/Priest::OnKill (WP-B); mutually exclusive per cast by '
          "construction (a kill produces no backlash).",
    raw_overrides={'EffectSpellClassMaskA_2': _masks.SWD, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow Word: Death deals $s1% additional damage. When you take damage from your own Shadow Word: Death, you have a $s2% chance to summon a Tentacle of Madness. When your Shadow Word: Death kills an enemy, you have a $s3% chance to summon a Tentacle of Madness.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


deathspeaker_200251 = spell(
    id=200251,
    name='Deathspeaker',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=65, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=1980,
    notes='Priest Shadow rework (SHADOW.md (4,1)): Deathspeaker rank 2 - see deathspeaker_200250.',
    raw_overrides={'EffectSpellClassMaskA_2': _masks.SWD, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow Word: Death deals $s1% additional damage. When you take damage from your own Shadow Word: Death, you have a $s2% chance to summon a Tentacle of Madness. When your Shadow Word: Death kills an enemy, you have a $s3% chance to summon a Tentacle of Madness.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


deathspeaker_200252 = spell(
    id=200252,
    name='Deathspeaker',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=29, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=44, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=1980,
    notes='Priest Shadow rework (SHADOW.md (4,1)): Deathspeaker rank 3 - see deathspeaker_200250.',
    raw_overrides={'EffectSpellClassMaskA_2': _masks.SWD, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow Word: Death deals $s1% additional damage. When you take damage from your own Shadow Word: Death, you have a $s2% chance to summon a Tentacle of Madness. When your Shadow Word: Death kills an enemy, you have a $s3% chance to summon a Tentacle of Madness.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


lash_of_insanity_200253 = spell(
    id=200253,
    name='Lash of Insanity',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=548,
    notes='Priest Shadow rework (SHADOW.md (5,0) / ID map): NEW talent, repurposes 1908 (was Psychic '
          'Horror at 8,0). eff1 SPELLMOD_DAMAGE +5/10/15% and the procs_on() below are both scoped '
          '(MIND_FLAY_TICK, 0, MIND_FLAY) - BOTH dwords are load-bearing, do not trim either. '
          'dword3 MIND_FLAY covers the channel row 15407 and the tentacle\'s own clone 200246, which '
          'the SpellMod is meant to reach via GetSpellModOwner (deliberate, PLAN §4.4). dword1 '
          'MIND_FLAY_TICK covers 58381 - the helper this server\'s 15407 fires from its '
          'PERIODIC_TRIGGER_SPELL_WITH_VALUE effect, which is the SpellInfo that actually carries '
          'the player\'s own Mind Flay damage and carries dword1 only. Scoped to dword3 alone (as '
          'this row originally shipped) neither half of the talent did anything to the priest\'s own '
          'Mind Flay: the SpellMod\'s IsAffectedOnSpell(58381) failed and the proc never matched. '
          'For the same reason procs_on() needs DONE_SPELL_MAGIC_DMG_CLASS_NEG as well as '
          'DONE_PERIODIC - 58381 is cast per tick as an ordinary triggered spell, so Spell.cpp gives '
          'it the magic-damage proc flag, not the periodic one; DONE_PERIODIC is kept because the '
          'tentacle clone 200246 IS a real periodic-damage aura. eff2 DUMMY = tentacle spawn roll '
          'chance 5/10/15%. Tooltip capstone line (final rank only): Mastery bonus to personal Mind '
          'Flay only - Priest::ApplyDoneDamagePctMods applies it inside the dword1 Mind Flay branch, '
          'which a tentacle never enters, so it cannot double-dip.',
    raw_overrides={'EffectSpellClassMaskA_1': _masks.MIND_FLAY_TICK, 'EffectSpellClassMaskA_3': _masks.MIND_FLAY, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Mind Flay deals $s1% additional damage. Your Mind Flay damage has a $s2% chance to summon a Tentacle of Madness.\n\n|cFF9D9D9DCapstone Bonus: Your Mind Flay damage is increased by $200255s3% of your Mastery. This does not affect Tentacles of Madness.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(lash_of_insanity_200253, PROC_FLAG_DONE_PERIODIC | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         family_name=6, family_mask=(_masks.MIND_FLAY_TICK, 0, _masks.MIND_FLAY),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=5)
scripted_by(lash_of_insanity_200253, 'spell_pri_lash_of_insanity')


lash_of_insanity_200254 = spell(
    id=200254,
    name='Lash of Insanity',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=548,
    notes='Priest Shadow rework (SHADOW.md (5,0)): Lash of Insanity rank 2 - see lash_of_insanity_200253.',
    raw_overrides={'EffectSpellClassMaskA_1': _masks.MIND_FLAY_TICK, 'EffectSpellClassMaskA_3': _masks.MIND_FLAY, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Mind Flay deals $s1% additional damage. Your Mind Flay damage has a $s2% chance to summon a Tentacle of Madness.\n\n|cFF9D9D9DCapstone Bonus: Your Mind Flay damage is increased by $200255s3% of your Mastery. This does not affect Tentacles of Madness.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(lash_of_insanity_200254, PROC_FLAG_DONE_PERIODIC | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         family_name=6, family_mask=(_masks.MIND_FLAY_TICK, 0, _masks.MIND_FLAY),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=10)
scripted_by(lash_of_insanity_200254, 'spell_pri_lash_of_insanity')


lash_of_insanity_200255 = spell(
    id=200255,
    name='Lash of Insanity',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=99, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=548,
    notes='Priest Shadow rework (SHADOW.md (5,0)): Lash of Insanity rank 3 - see lash_of_insanity_200253. '
          'Final rank only: eff3 capstone DUMMY = the Mastery factor in percent - Priest::ApplyDoneDamagePctMods '
          'reads GetAuraEffect(200255, EFFECT_2) on the caster (Player only) and grants eff3% of Mastery to '
          'personal Mind Flay (matched on the dword1 MIND_FLAY_TICK bit, i.e. the 58381 tick - see '
          'lash_of_insanity_200253\'s notes). GS5 M1 (2026-11-28, strength group x3): was a literal-1 marker '
          '(1.0x Mastery), now 300 (bp 299 + die 1); every rank\'s clause shows it as $200255s3. GS5 S5a '
          '(2026-11-30, user ruling Shadow A): 300 -> 100 (bp 99).',
    raw_overrides={'EffectSpellClassMaskA_1': _masks.MIND_FLAY_TICK, 'EffectSpellClassMaskA_3': _masks.MIND_FLAY, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Mind Flay deals $s1% additional damage. Your Mind Flay damage has a $s2% chance to summon a Tentacle of Madness.\n\nCapstone Bonus: Your Mind Flay damage is increased by $200255s3% of your Mastery. This does not affect Tentacles of Madness.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)
procs_on(lash_of_insanity_200255, PROC_FLAG_DONE_PERIODIC | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         family_name=6, family_mask=(_masks.MIND_FLAY_TICK, 0, _masks.MIND_FLAY),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=15)
scripted_by(lash_of_insanity_200255, 'spell_pri_lash_of_insanity')


insatiable_thirst_200256 = spell(
    id=200256,
    name='Insatiable Thirst',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2213,
    notes='Priest Shadow rework (SHADOW.md (5,2) / ID map): NEW talent, repurposes 2027 (was Improved '
          'Spirit Tap at 0,1). eff1 SPELLMOD_DAMAGE scoped to Vampiric Touch (dword2 VT) +6/12/20%. '
          "eff2 DUMMY = the tentacle's extra VT-target damage bonus 5/10/15% (read in the tentacle "
          "damage path, Priest::ApplyDoneDamagePctMods, stacking additively with the tentacle's own "
          'base 10% VT bonus per design doc §7).',
    raw_overrides={'EffectSpellClassMaskA_2': _masks.VT, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Vampiric Touch deals $s1% additional damage. Your Tentacles of Madness deal an additional $s2% damage to targets afflicted by your Vampiric Touch.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


insatiable_thirst_200257 = spell(
    id=200257,
    name='Insatiable Thirst',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=11, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2213,
    notes='Priest Shadow rework (SHADOW.md (5,2)): Insatiable Thirst rank 2 - see insatiable_thirst_200256.',
    raw_overrides={'EffectSpellClassMaskA_2': _masks.VT, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Vampiric Touch deals $s1% additional damage. Your Tentacles of Madness deal an additional $s2% damage to targets afflicted by your Vampiric Touch.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


insatiable_thirst_200258 = spell(
    id=200258,
    name='Insatiable Thirst',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2213,
    notes='Priest Shadow rework (SHADOW.md (5,2)): Insatiable Thirst rank 3 - see insatiable_thirst_200256.',
    raw_overrides={'EffectSpellClassMaskA_2': _masks.VT, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Vampiric Touch deals $s1% additional damage. Your Tentacles of Madness deal an additional $s2% damage to targets afflicted by your Vampiric Touch.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


vulnerability_200259 = spell(
    id=200259,
    name='Vulnerability',
    school=School.SHADOW,
    dispel=DispelType.NONE,
    cast_time_ms=0,
    duration_ms=4000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=6, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2179,
    notes='Priest Shadow rework (SHADOW.md (6,2) / ID map): Shadow Power capstone debuff, a marker '
          'only - the +8% Magic-damage-taken bonus is applied in Priest::ApplyDoneDamagePctMods '
          '(WP-B, caster-specific: victim has 200259 from THIS caster or the tentacle\'s owner), so '
          "this row carries no real aura effect value. Reuses Shadow Power's own icon (2179).",
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Magic damage taken from the caster increased by 8%.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Magic damage taken from the caster increased.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)


void_touched_mind_200260 = spell(
    id=200260,
    name='Void-touched Mind',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=2, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=-6, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=211,
    notes='Priest Shadow rework (SHADOW.md (7,2) / ID map): NEW talent, repurposes 541 (was Silence at '
          '4,0 - Silence itself moves to the base kit, see priest_spells.py). eff1 SPELLMOD_DAMAGE and '
          'eff2 SPELLMOD_COST, both scoped to Mind Blast|Mind Sear|Mind Flay (all three dwords). '
          'The two are deliberately NOT scoped identically: Mind Flay and Mind Sear each deal '
          'their damage from a SEPARATE row that the cast row triggers per tick (15407 -> 58381, '
          '48045 -> 49821), and those tick rows carry their own family bits (MIND_FLAY_TICK in '
          'dword1, MIND_SEAR_TICK in dword2), so the DAMAGE half (letter A) has to list the tick '
          'bits too or it silently matches nothing for either spell. The COST half (letter B) '
          'stays on the cast bits alone - mana is paid on 15407/48045, and neither tick row is '
          'ever cast by the player. Same split as lash_of_insanity_200253. '
          "Reuses Silence's own icon (211) since this talent inherited its slot. Tooltip capstone "
          "line (final rank only): Mind Blast extends Voidform's (200140) duration by 1 sec - the 1 "
          'second value is load-bearing per design doc §7 (3 sec would make Void Eruption permanent).',
    raw_overrides={'EffectSpellClassMaskA_1': _masks.MIND_BLAST | _masks.MIND_FLAY_TICK, 'EffectSpellClassMaskA_2': _masks.MIND_SEAR | _masks.MIND_SEAR_TICK, 'EffectSpellClassMaskA_3': _masks.MIND_FLAY, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'EffectSpellClassMaskB_2': _masks.MIND_SEAR, 'EffectSpellClassMaskB_3': _masks.MIND_FLAY, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Mind Blast, Mind Flay and Mind Sear spells deal $s1% more damage and cost $s2% less mana.\n\n|cFF9D9D9DCapstone Bonus: Your Mind Blast extends the duration of Void Eruption by 1 second.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


void_touched_mind_200261 = spell(
    id=200261,
    name='Void-touched Mind',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=-11, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
    ],
    spell_icon_id=211,
    notes='Priest Shadow rework (SHADOW.md (7,2)): Void-touched Mind rank 2 - see void_touched_mind_200260.',
    raw_overrides={'EffectSpellClassMaskA_1': _masks.MIND_BLAST | _masks.MIND_FLAY_TICK, 'EffectSpellClassMaskA_2': _masks.MIND_SEAR | _masks.MIND_SEAR_TICK, 'EffectSpellClassMaskA_3': _masks.MIND_FLAY, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'EffectSpellClassMaskB_2': _masks.MIND_SEAR, 'EffectSpellClassMaskB_3': _masks.MIND_FLAY, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Mind Blast, Mind Flay and Mind Sear spells deal $s1% more damage and cost $s2% less mana.\n\n|cFF9D9D9DCapstone Bonus: Your Mind Blast extends the duration of Void Eruption by 1 second.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


void_touched_mind_200262 = spell(
    id=200262,
    name='Void-touched Mind',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=8, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=-16, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.COST),
        Effect(type=EffectType.APPLY_AURA, base_points=1, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=211,
    notes='Priest Shadow rework (SHADOW.md (7,2)): Void-touched Mind rank 3 - see void_touched_mind_200260. '
          'Final rank only: eff3 capstone marker (literal 1) - spell_pri_mind_blast_shadow (WP-B) '
          'checks HasAura(200262) to extend Voidform by 1 sec on Mind Blast cast.',
    raw_overrides={'EffectSpellClassMaskA_1': _masks.MIND_BLAST | _masks.MIND_FLAY_TICK, 'EffectSpellClassMaskA_2': _masks.MIND_SEAR | _masks.MIND_SEAR_TICK, 'EffectSpellClassMaskA_3': _masks.MIND_FLAY, 'EffectSpellClassMaskB_1': _masks.MIND_BLAST, 'EffectSpellClassMaskB_2': _masks.MIND_SEAR, 'EffectSpellClassMaskB_3': _masks.MIND_FLAY, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Mind Blast, Mind Flay and Mind Sear spells deal $s1% more damage and cost $s2% less mana.\n\nCapstone Bonus: Your Mind Blast extends the duration of Void Eruption by 1 second.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


writhing_agony_200263 = spell(
    id=200263,
    name='Writhing Agony',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=5, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=4, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=234,
    notes='Priest Shadow rework (SHADOW.md (8,0) / ID map): NEW talent, minted id 60023. eff1 '
          'SPELLMOD_DAMAGE scoped to Shadow Word: Pain (dword1 SWP) +6/12/20%. eff2 DUMMY = tentacle '
          'spawn roll chance 5/10/15% (procs_on below). Tooltip capstone line (final rank only): '
          "450% of Mastery ($200265s3, GS5 M1; was 150%) to the tentacle's damage only (rank 3's eff3 "
          'read in the tentacle damage path, Priest::ApplyDoneDamagePctMods).',
    raw_overrides={'EffectSpellClassMaskA_1': _masks.SWP, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow Word: Pain deals $s1% additional damage. Your Shadow Word: Pain damage has a $s2% chance to summon a Tentacle of Madness.\n\n|cFF9D9D9DCapstone Bonus: Your Tentacles of Madness deal damage increased by $200265s3% of your Mastery.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(writhing_agony_200263, PROC_FLAG_DONE_PERIODIC, family_name=6, family_mask=(_masks.SWP, 0, 0),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=5)
scripted_by(writhing_agony_200263, 'spell_pri_writhing_agony')


writhing_agony_200264 = spell(
    id=200264,
    name='Writhing Agony',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=11, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=9, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=234,
    notes='Priest Shadow rework (SHADOW.md (8,0)): Writhing Agony rank 2 - see writhing_agony_200263.',
    raw_overrides={'EffectSpellClassMaskA_1': _masks.SWP, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow Word: Pain deals $s1% additional damage. Your Shadow Word: Pain damage has a $s2% chance to summon a Tentacle of Madness.\n\n|cFF9D9D9DCapstone Bonus: Your Tentacles of Madness deal damage increased by $200265s3% of your Mastery.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
procs_on(writhing_agony_200264, PROC_FLAG_DONE_PERIODIC, family_name=6, family_mask=(_masks.SWP, 0, 0),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=10)
scripted_by(writhing_agony_200264, 'spell_pri_writhing_agony')


writhing_agony_200265 = spell(
    id=200265,
    name='Writhing Agony',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=19, implicit_target_a=1, apply_aura=AuraType.ADD_PCT_MODIFIER, misc_value=SpellModOp.DAMAGE),
        Effect(type=EffectType.APPLY_AURA, base_points=14, implicit_target_a=1, apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, base_points=149, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=234,
    notes='Priest Shadow rework (SHADOW.md (8,0)): Writhing Agony rank 3 - see writhing_agony_200263. '
          'Final rank only: eff3 capstone DUMMY = the Mastery factor in percent - read in the tentacle damage '
          'path (Priest::ApplyDoneDamagePctMods, GetAuraEffect(200265, EFFECT_2) on the owner). GS5 M1 '
          '(2026-11-28, strength group x3): was a literal-1 marker with a 1.5 C++ literal, now 450 (bp 449 + '
          'die 1); every rank\'s clause shows it as $200265s3. GS5 S5a (2026-11-30, user ruling Shadow A): '
          '450 -> 150 (bp 149) to bring the ilvl 66 -> 96 gain back into the band.',
    raw_overrides={'EffectSpellClassMaskA_1': _masks.SWP, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Your Shadow Word: Pain deals $s1% additional damage. Your Shadow Word: Pain damage has a $s2% chance to summon a Tentacle of Madness.\n\nCapstone Bonus: Your Tentacles of Madness deal damage increased by $200265s3% of your Mastery.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)
procs_on(writhing_agony_200265, PROC_FLAG_DONE_PERIODIC, family_name=6, family_mask=(_masks.SWP, 0, 0),
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=15)
scripted_by(writhing_agony_200265, 'spell_pri_writhing_agony')


dissolving_shadows_200266 = spell(
    id=200266,
    name='Dissolving Shadows',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-3, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.EFFECT1),
        Effect(type=EffectType.APPLY_AURA, base_points=-20001, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
    ],
    spell_icon_id=2875,
    notes='Priest Shadow rework (SHADOW.md (8,3) / ID map): NEW talent, minted id 60024. eff1 '
          "SPELLMOD_EFFECT1 (misc=3) flat -2/-4/-6, scoped to Dispersion (dword2, letter A) - adds "
          "directly to Dispersion's own Effect_1 (the -90% MOD_DAMAGE_PERCENT_TAKEN, confirmed by "
          'reading dispersion_47585 in priest_spells.py: its damage-taken aura sits on effect index '
          '1/letter A) for -92/-94/-96% total. eff2 SPELLMOD_COOLDOWN flat -20000/-40000/-60000 ms, '
          "same scope (letter B). Reuses Dispersion's own icon (2875). Tooltip capstone line (final "
          'rank only): +25% periodic spell damage while in Dispersion (spell_pri_dissolving_shadows '
          'marker via Priest::ApplyDoneDamagePctMods, damagetype==DOT and caster HasAura(47585) and '
          'HasAura(200268)).',
    raw_overrides={'EffectSpellClassMaskA_2': _masks.DISPERSION, 'EffectSpellClassMaskB_2': _masks.DISPERSION, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage reduction of Dispersion by an additional $s1%. Reduces the cooldown of Dispersion by $/1000;s2 seconds.\n\n|cFF9D9D9DCapstone Bonus: Your periodic spell damage is increased by 25% while you are in Dispersion.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


dissolving_shadows_200267 = spell(
    id=200267,
    name='Dissolving Shadows',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-5, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.EFFECT1),
        Effect(type=EffectType.APPLY_AURA, base_points=-40001, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
    ],
    spell_icon_id=2875,
    notes='Priest Shadow rework (SHADOW.md (8,3)): Dissolving Shadows rank 2 - see dissolving_shadows_200266.',
    raw_overrides={'EffectSpellClassMaskA_2': _masks.DISPERSION, 'EffectSpellClassMaskB_2': _masks.DISPERSION, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage reduction of Dispersion by an additional $s1%. Reduces the cooldown of Dispersion by $/1000;s2 seconds.\n\n|cFF9D9D9DCapstone Bonus: Your periodic spell damage is increased by 25% while you are in Dispersion.|r', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)


dissolving_shadows_200268 = spell(
    id=200268,
    name='Dissolving Shadows',
    school=School.NORMAL,
    attributes=464,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-7, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.EFFECT1),
        Effect(type=EffectType.APPLY_AURA, base_points=-60001, implicit_target_a=1, apply_aura=AuraType.ADD_FLAT_MODIFIER, misc_value=SpellModOp.COOLDOWN),
        Effect(type=EffectType.APPLY_AURA, base_points=1, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=2875,
    notes='Priest Shadow rework (SHADOW.md (8,3)): Dissolving Shadows rank 3 - see dissolving_shadows_200266. '
          'Final rank only: eff3 capstone marker (literal 1) - Priest::ApplyDoneDamagePctMods checks '
          'HasAura(200268) on the caster for the +25% periodic-damage-in-Dispersion bonus.',
    raw_overrides={'EffectSpellClassMaskA_2': _masks.DISPERSION, 'EffectSpellClassMaskB_2': _masks.DISPERSION, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Increases the damage reduction of Dispersion by an additional $s1%. Reduces the cooldown of Dispersion by $/1000;s2 seconds.\n\nCapstone Bonus: Your periodic spell damage is increased by 25% while you are in Dispersion.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0, 'EffectChainAmplitude_3': 1.0},
)


sundered_mind_200270 = spell(
    id=200270,
    name='Sundered Mind',
    school=School.SHADOW,
    dispel=DispelType.NONE,
    cast_time_ms=0,
    duration_ms=8000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.PERIODIC_DUMMY, amplitude=1000),
    ],
    spell_icon_id=1980,
    notes='Priest Shadow rework (SHADOW.md (10,1) / ID map): Surrender to Madness\'s aftermath debuff. '
          'PERIODIC_DUMMY (226), 8 ticks over 8 s - the raw 20%-max-health-per-tick damage is dealt '
          'in spell_pri_sundered_mind (WP-B, OnEffectPeriodic -> Unit::DealDamage directly, bypassing '
          'CalcAbsorbResist/SpellDamageBonusTaken entirely so PW:S/Shadowform/Dispersion/Versatility '
          'cannot reduce it - design doc §4.6), not a DBC damage effect. Attributes |= '
          'SPELL_ATTR0_NO_AURA_CANCEL (0x80000000, confirmed against SharedDefines.h\'s SpellAttr0 '
          'enum - this is the base Attributes field, NOT AttributesEx) so the priest cannot right-'
          'click-cancel it. ALSO sets SPELL_ATTR0_AURA_IS_DEBUFF (0x04000000, same field) - verified '
          'via SpellInfo::_IsPositiveEffect (SpellInfo.cpp:3069): a self-targeted PERIODIC_DUMMY aura '
          'has no automatic negative signal in that function (PERIODIC_DUMMY is not one of the aura '
          'types the switch special-cases, unlike PERIODIC_DAMAGE which is auto-negative-on-self) - '
          'without this explicit flag the engine could misclassify Sundered Mind as a *positive* '
          'aura, which would be wrong for a "cannot cancel, deals lethal damage" debuff. This is the '
          "task's flagged verify-rather-than-assume item, resolved with evidence rather than left "
          'to the default.',
    raw_overrides={'Attributes': 2214592512, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Taking damage equal to 20% of your maximum health every 1 sec. This damage cannot be reduced, absorbed or prevented by any effect, including Dispersion.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Taking massive periodic Shadow damage.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
scripted_by(sundered_mind_200270, 'spell_pri_sundered_mind')


madness_200271 = spell(
    id=200271,
    name='Madness',
    school=School.SHADOW,
    cast_time_ms=0,
    duration_ms=30000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.DUMMY),
    ],
    spell_icon_id=234,
    notes='Priest Shadow rework (SHADOW.md "4.3 Madness" / ID map): the visible Madness resource '
          'display - a stacking aura, CumulativeAura=250 (visible cap, = floor(internal 500/2) per PLAN '
          "§1's display transform). Priest::AddMadness (WP-B) sets the live stack count directly "
          '(Aura::SetStackAmount, not this row\'s base_points) and refreshes the duration on every '
          'gain - "one stacking aura, 30 sec duration, refreshing on every stack gained" per design '
          'doc §4.3, not per-stack independent expiry. AttributesEx4=4 '
          '(SPELL_ATTR4_AURA_EXPIRES_OFFLINE): Player::_LoadAuras only deducts offline time from '
          'auras that are negative or carry this attribute, and this one is a positive self-buff - '
          'without it a saved Madness aura returns at its full remaining duration however long the '
          'character was logged off, while its backing internal value (PriestMechanics.cpp) is '
          'cleared on logout, leaving a phantom stack display. With it the 30 s ticks down offline, '
          'so any logout longer than the duration comes back clean and a shorter one self-heals.',
    raw_overrides={'AttributesEx4': 4, 'CumulativeAura': 250, 'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Madness accumulated from Shadow damage.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Madness.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0},
)
scripted_by(madness_200271, 'spell_pri_madness')


tentacle_scaling_200272 = spell(
    id=200272,
    name='Tentacle of Madness: Scaling',
    school=School.SHADOW,
    cast_time_ms=0,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.MOD_DAMAGE_DONE, misc_value=int(School.SHADOW)),
        Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=1, apply_aura=AuraType.MOD_CRIT_PCT),
    ],
    spell_icon_id=2296,
    notes="Priest Shadow rework (SHADOW.md (3,0) / ID map): the tentacle's own owner-stat snapshot "
          'aura, cast on itself at summon by npc_pri_tentacle_of_madness (WP-B). WP-C reconciliation '
          "(2026-09-22): WP-B's spell_pri_tentacle_scaling (spell_priest_shadow.cpp) registers "
          'DoEffectCalcAmount handlers filtered on real AuraTypes (MOD_DAMAGE_DONE/MOD_CRIT_PCT/'
          'HASTE_ALL - same shape spell_pri_shadowfiend_scaling in spell_priest.cpp already uses '
          'against a stock spell whose DBC data already carries those types), matching the design '
          "doc sec 4.1's \"reads spell power, haste, crit\" via the engine's own damage/crit/haste "
          'pipeline rather than a manual multiplier in ApplyDoneDamagePctMods. The original WP-A '
          'pass declared all three effects as plain DUMMY (a reasonable guess absent visibility '
          "into WP-B's concurrent C++, flagged explicitly in both agents' handoff reports as a "
          "coordination risk to check here) - those calc-amount handlers would never have fired "
          'against a DUMMY effect, silently leaving the tentacle at its guardian-default (near-zero) '
          'spell power. base_points=0/die_sides=0 on all three since DoEffectCalcAmount overrides '
          'the amount unconditionally at runtime; misc_value=32 (School.SHADOW) on effect 1 scopes '
          "the spell-power grant to Shadow damage, matching CalculateSpellPower's own "
          'SPELL_SCHOOL_MASK_SHADOW read. Mastery/Versatility have no native per-Unit field on this '
          "server (PLAN sec 3.8/6's custom stats) and are captured separately into "
          "Priest::TentacleSnapshot's manual backing map by the same AuraScript's OnEffectApply "
          '(EFFECT_0/SPELL_AURA_ANY, unaffected by this fix either way), read later from the '
          "tentacle's own damage path in Priest::ApplyDoneDamagePctMods. "
          "Third effect (HASTE_ALL, the owner's haste copied by CalculateHaste) removed 2026-11-30 "
          "(gear-scaling GS5 S5d, user ruling Shadow D): the tentacle's Mind Flay no longer scales "
          "with haste; 200246's sp_potency rose x1.15 to compensate.",
    raw_overrides={'SpellClassSet': 6, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'Description_Lang_enUS': 'Snapshot of the owning priest\'s spell power and critical strike.', 'AuraDescription_Lang_Mask': 16712190, 'AuraDescription_Lang_enUS': 'Inherited caster stats.', 'EquippedItemClass': -1, 'ProcChance': 101, 'RangeIndex': 1, 'SpellPriority': 50, 'EffectChainAmplitude_1': 1.0, 'EffectChainAmplitude_2': 1.0},
)
scripted_by(tentacle_scaling_200272, 'spell_pri_tentacle_scaling')


# ---------------------------------------------------------------------------
# warlock-rework AFFLICTION pass - server-wide A1/A2 crit-damage exclusivity
# group (PLAN A1/A2, SHARED §1.1, AFFLICTION §4.8): priest's 6 of 27 hidden
# passives (Shadow Power, Holy Wrath). Group 1201 itself and its rule are
# declared once, in the warlock DSL (warlock_trigger_spells.py).
# ---------------------------------------------------------------------------

def _crit_damage_passive_200689(spell_id, name, stored_bp):
    return spell(
        id=spell_id, name=name, school=School.SHADOW, attributes=464,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, base_points=stored_bp, implicit_target_a=1, apply_aura=AuraType.MOD_CRIT_DAMAGE_BONUS, misc_value=126)],
        spell_icon_id=2179,
        notes='warlock-rework AFFLICTION §4.8 (A1/A2, SHARED §1.1): hidden crit-damage passive, no visible icon/tooltip; joins spell_group 1201 (rule 3, highest only, declared in the warlock DSL); linked (type=2) from its talent rank.',
        raw_overrides={'EquippedItemClass': -1, 'SpellClassSet': 6, 'EffectChainAmplitude_1': 1.0, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188, 'Description_Lang_Mask': 16712190, 'ProcChance': 101},
    )


shadow_power_crit_200689 = _crit_damage_passive_200689(200689, 'Shadow Power', 9)
shadow_power_crit_200690 = _crit_damage_passive_200689(200690, 'Shadow Power', 19)
shadow_power_crit_200691 = _crit_damage_passive_200689(200691, 'Shadow Power', 32)
holy_wrath_crit_200692 = _crit_damage_passive_200689(200692, 'Holy Wrath', 9)
holy_wrath_crit_200693 = _crit_damage_passive_200689(200693, 'Holy Wrath', 19)
holy_wrath_crit_200694 = _crit_damage_passive_200689(200694, 'Holy Wrath', 32)
