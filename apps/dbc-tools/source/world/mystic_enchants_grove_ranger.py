"""
Classless enchants W8, Grove Ranger: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Grove Ranger (Hunter x
Restoration Druid)). Ids, numbers and definitions: `lib/mystic_enchants_w8/grove_ranger.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_grove_ranger.cpp`.

- 227840: the hidden aura of the slotted enchant. EFFECT_0 DUMMY = the percent of a Medicinal Sting tick each ally is
  healed for, EFFECT_1 = Grove Medicine's percent of the tick per second, EFFECT_2 = Blooming Shot's bonus percent. Its
  `spell_proc` row lets the periodic damage with Medicinal Sting's class bit through.
- 227841: clause 1's hidden aura, ranged attack power from Agility. Its script holds it at 0 while the clause is not
  usable.
- 227842: clause 2's hidden aura, healing power from Agility. On only with Spirit Focus; its script
  holds it at 0 without Healing Touch and Regrowth.
- 227843 Blooming Shot, taught: ground-targeted, EFFECT_0 the damage, EFFECT_1 a DUMMY at the spot whose script casts
  227844 there when the shot lands. A hunter shot (family 9, d1 0x10: HUNTER_SHOTS, Mortal Shots, Ranged Weapon
  Specialization, Sniper Training).
- 227844: its heal. Family 0, scales with spell power. EFFECT_1 carries the bonus percent.
- 227845 Medicinal Sting, taught: a Nature damage over time on one enemy (LIMIT_N). Family 9, d0 0x4000000, a bit
  only Point of No Escape's wide mask reads (harmless). Magic, not poison: a poison of family 9 would share Serpent
  Sting's place (SPELL_SPECIFIC_STING).
- 227846: the sting's heal in the combat log, never cast (`MysticEnchants::AllyHeal`).
- 227847 Grove Medicine: the heal over time, a new one replaces the running one (`HotMode::Replace`).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w8 import grove_ranger as P
from source.classes.hunter import _masks as m

FAMILY_HUNTER = 9
ATTR0_SHOT = 0x10002                        # USES_RANGED_SLOT | NOT_SHAPESHIFTED (the hunter shots' attributes)
ATTR1_GROUND = 0x88                         # NO_REDIRECTION | NO_REFLECTION (Volley's)
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
ATTR5_LIMIT_N = 0x00000020                  # one target per caster
ATTR6_SERPENT_STING = 0x00800000            # Serpent Sting's AttributesEx6
USES_RANGED_SLOT_INSTANT = 18               # CastingTimeIndex: instant despite the ranged slot's +500 ms
RANGE_INDEX_GROUND, RANGE_INDEX_SHOT = 35, 114      # Volley's and Serpent Sting's, 35 yards both
ITEM_CLASS_WEAPON = 2
RANGED_WEAPONS = 262156                     # bow, gun, crossbow
DEFENSE_MAGIC, DEFENSE_RANGED = 1, 3
PREVENTION_PACIFY = 2
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_UNIT_DEST_AREA_ALLY = 31
TARGET_DEST_DEST = 87
TARGETS_DEST_LOCATION = 64                  # the client's ground reticle
AUTO_SHOT = 75
GCD_CATEGORY, GCD_MS = 133, 1500
SPEED_SHOT = 40.0
VISUAL_BLOOM_ORB = 90023                    # our Bloom 200560's lobbed green orb
VISUAL_NATURE_HEAL = 8101
VISUAL_MEDICINAL_STING = 3179

PROC_FLAG_DONE_PERIODIC = 0x00040000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2

AURA_ID = P.SPELL_GROVE_RANGER_AURA

grove_ranger_227840 = kit.enchant_aura(
    AURA_ID, 'Grove Ranger',
    f'Increases your ranged attack power by {P.RANGED_POWER_PCT}% of your Agility and, with Spirit Focus, your healing '
    f'power by {P.HEALING_POWER_PCT}% of your Agility. Teaches you Blooming Shot, which damages enemies and heals '
    f'allies near a spot, {P.bonus_text("$s3")}, and Medicinal Sting, Nature damage over time on one enemy: '
    f'{P.sting_text("$s1", "$s2")}.',
    icon=P.ICON, school=School.NATURE,
    effects=[kit.self_aura(AuraType.DUMMY, P.STING_HEAL_PCT), kit.self_aura(AuraType.DUMMY, P.GROVE_MEDICINE_PCT),
             kit.self_aura(AuraType.DUMMY, P.BLOOMING_BONUS_PCT)],
    ProcTypeMask=PROC_FLAG_DONE_PERIODIC, ProcChance=100,
    notes='Classless enchants W8, Grove Ranger: the slotted enchant aura (hidden, never saved). EFFECT_0 to EFFECT_2 '
          'DUMMY = the percents of Medicinal Sting\'s heal, of Grove Medicine per second and of Blooming Shot\'s '
          'bonus, read by the scripts. Its removal takes Medicinal Sting off.',
)
procs_on(grove_ranger_227840, proc_flags=PROC_FLAG_DONE_PERIODIC, family_name=FAMILY_HUNTER,
         family_mask=m.MEDICINAL_STING_MASK, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(grove_ranger_227840, 'spell_custom_grove_ranger')

ranged_power_227841 = kit.enchant_aura(
    P.SPELL_RANGED_POWER, 'Grove Ranger',
    f'Ranged attack power increased by {P.RANGED_POWER_PCT}% of your Agility.', icon=P.ICON, school=School.NATURE,
    effects=[kit.ranged_ap_from_agility(P.RANGED_POWER_PCT)],
    notes='Classless enchants W8, Grove Ranger: clause 1\'s hidden aura. Its script holds it at 0 while the clause is '
          'not usable.',
)
scripted_by(ranged_power_227841, 'spell_custom_grove_ranger_power')

healing_power_227842 = kit.enchant_aura(
    P.SPELL_HEALING_POWER, 'Grove Ranger',
    f'Healing power increased by {P.HEALING_POWER_PCT}% of your Agility.', icon=P.ICON, school=School.NATURE,
    effects=[kit.healing_from_agility(P.HEALING_POWER_PCT)],
    notes='Classless enchants W8, Grove Ranger: clause 2\'s hidden aura, on only with Spirit Focus. Its script '
          'holds it at 0 without Healing Touch and Regrowth.',
)
scripted_by(healing_power_227842, 'spell_custom_grove_ranger_healing')

blooming_shot_heal_227844 = spell(
    id=P.SPELL_BLOOMING_SHOT_HEAL, name='Blooming Shot', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=P.BLOOMING_SP_POTENCY, potency_kind='heal',
               implicit_target_a=TARGET_DEST_DEST, implicit_target_b=TARGET_UNIT_DEST_AREA_ALLY,
               radius_yards=P.BLOOMING_RADIUS_YARDS),
        Effect(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=TARGET_DEST_DEST),
    ],
    spell_icon_id=P.ICON_BLOOMING_SHOT,
    notes='Classless enchants W8, Grove Ranger: Blooming Shot\'s heal, cast by spell_custom_blooming_shot at the spot '
          'when the shot lands. Family 0, MAGIC so it takes spell power and can crit. EFFECT_1 DUMMY carries the bonus '
          'percent. No line of sight to the caster, who may have moved.',
    raw_overrides=kit_raw(
        'Heals allies within $a1 yards for {pot1}.', instant=True, AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT,
        DefenseType=DEFENSE_MAGIC, ProcChance=101, SpellLevel=P.BLOOMING_SPELL_LEVEL,
        SpellVisualID_1=VISUAL_NATURE_HEAL),
)
scripted_by(blooming_shot_heal_227844, 'spell_custom_blooming_shot_heal')

blooming_shot_227843 = spell(
    id=P.SPELL_BLOOMING_SHOT, name='Blooming Shot', school=School.ARCANE | School.NATURE, attributes=ATTR0_SHOT,
    cast_time_ms=0, cooldown_ms=P.BLOOMING_COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=P.BLOOMING_MANA_PCT, range_yards=float(P.SHOT_RANGE_YARDS),
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.BLOOMING_AP_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_DEST_DEST, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=P.BLOOMING_RADIUS_YARDS),
        Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_DEST_DEST),
    ],
    spell_icon_id=P.ICON_BLOOMING_SHOT,
    notes='Classless enchants W8, Grove Ranger: taught while the enchant is on, cast only while its clause is usable. '
          'Ground target 35 yd, 8 yd radius, instant, so it can be cast while moving. EFFECT_0 30% ranged attack power '
          'as Arcane and Nature [start]; EFFECT_1 marks the spot where its script casts the heal 227844. Family 9 with '
          'd1 0x10, a hunter shot. Its look is Bloom\'s orb.',
    raw_overrides=kit_raw(
        f'Shoots at the target location, dealing {{pot1}} Arcane and Nature damage to enemies and healing allies for '
        f'{pot_text(blooming_shot_heal_227844)} within $a1 yards; {P.bonus_text(f"${AURA_ID}s3")}. Can be cast while '
        f'moving. Needs {P.WEAPONS}.',
        AttributesEx=ATTR1_GROUND, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        CastingTimeIndex=USES_RANGED_SLOT_INSTANT, DefenseType=DEFENSE_RANGED, EquippedItemClass=ITEM_CLASS_WEAPON,
        EquippedItemSubclass=RANGED_WEAPONS, PreventionType=PREVENTION_PACIFY, ProcChance=101,
        RangeIndex=RANGE_INDEX_GROUND, Speed=SPEED_SHOT, SpellClassSet=FAMILY_HUNTER, SpellClassMask_2=m.BLOOMING_SHOT,
        SpellLevel=P.BLOOMING_SPELL_LEVEL, SpellVisualID_1=VISUAL_BLOOM_ORB, StartRecoveryCategory=GCD_CATEGORY,
        StartRecoveryTime=GCD_MS, Targets=TARGETS_DEST_LOCATION),
)
scripted_by(blooming_shot_227843, 'spell_custom_blooming_shot')

medicinal_sting_227845 = spell(
    id=P.SPELL_MEDICINAL_STING, name='Medicinal Sting', school=School.NATURE, dispel=DispelType.MAGIC,
    attributes=ATTR0_SHOT, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=P.STING_MANA_PCT, range_yards=float(P.SHOT_RANGE_YARDS), duration_ms=P.STING_DURATION_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, ap_potency=P.STING_AP_POTENCY, potency_kind='periodic',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.PERIODIC_DAMAGE,
               amplitude=P.STING_TICK_MS),
    ],
    spell_icon_id=P.ICON_MEDICINAL_STING,
    notes='Classless enchants W8, Grove Ranger: taught while the enchant is on, cast only while its clause is usable. '
          'Serpent Sting 1978\'s row with 10% ranged attack power per tick [start], one target (LIMIT_N), dispelled as '
          'magic so it is no SPELL_SPECIFIC_STING: it runs beside Serpent Sting. Family 9 with d0 0x4000000, a bit '
          'only Point of No Escape 202058 reads. The enchant aura\'s proc heals from its ticks.',
    raw_overrides=kit_raw(
        f'Stings the target, causing {{pot1.total}} Nature damage over $d; '
        f'{P.sting_text(f"${AURA_ID}s1", f"${AURA_ID}s2")}. Only one enemy at a time can have your Medicinal Sting. '
        f'Needs {P.WEAPONS}.',
        '{pot1} Nature damage every $t1 seconds. Heals the attacker\'s allies nearby.',
        AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx5=ATTR5_LIMIT_N,
        AttributesEx6=ATTR6_SERPENT_STING, CastingTimeIndex=USES_RANGED_SLOT_INSTANT, DefenseType=DEFENSE_RANGED,
        EquippedItemClass=ITEM_CLASS_WEAPON, EquippedItemSubclass=RANGED_WEAPONS, FacingCasterFlags=1,
        ModalNextSpell=AUTO_SHOT, PreventionType=PREVENTION_PACIFY, ProcChance=101, RangeIndex=RANGE_INDEX_SHOT,
        Speed=SPEED_SHOT, SpellClassSet=FAMILY_HUNTER, SpellClassMask_1=m.MEDICINAL_STING,
        SpellLevel=P.STING_SPELL_LEVEL, SpellVisualID_1=VISUAL_MEDICINAL_STING, StartRecoveryCategory=GCD_CATEGORY,
        StartRecoveryTime=GCD_MS),
)
custom_attr(medicinal_sting_227845, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
scripted_by(medicinal_sting_227845, 'spell_custom_medicinal_sting')

medicinal_sting_heal_227846 = kit.ally_heal(
    P.SPELL_MEDICINAL_STING_HEAL, 'Medicinal Sting', 'Healed by Medicinal Sting.', school=School.NATURE,
    icon=P.ICON_MEDICINAL_STING,
    notes='Classless enchants W8, Grove Ranger: Medicinal Sting\'s heal in the combat log. Never cast (AllyHeal).',
)

grove_medicine_227847 = kit.ally_hot(
    P.SPELL_GROVE_MEDICINE, 'Grove Medicine', 'Heals every second.', aura_text='Healed for $s1 every second.',
    duration_ms=P.GROVE_MEDICINE_DURATION_MS, school=School.NATURE, icon=P.ICON_GROVE_MEDICINE,
    visual=VISUAL_NATURE_HEAL,
    notes='Classless enchants W8, Grove Ranger: the heal over time a Medicinal Sting tick gives, 10% of the tick each '
          'second [start]. A new one replaces the running one (AllyHeal HotMode::Replace).',
)

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, P.LINE_HUNTER_MARKSMANSHIP)
