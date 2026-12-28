"""
Classless enchants W5, Dark Ranger: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 5, Dark Ranger). Ids, numbers and definitions: `lib/mystic_enchants_w5/dark_ranger.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_dark_ranger.cpp`.

- 227250: the hidden aura of the slotted enchant. Its removal takes Shadow Shells away.
- 227251 Shadow Arrow (taught, warlock tab Affliction): Corruption 172's family, class bit (d0 0x2), cost, range,
  18 sec and 2 sec ticks, its DoT EFFECT_0 with Corruption's potency (spell power: a tuning watch for a hunter), then
  60% ranged weapon damage as Shadow [start]. DmgClass RANGED with USES_RANGED_SLOT and a bow, gun, crossbow or wand,
  so the hit is the ranged slot's and a warlock with a wand shoots the wand (CENSUS-W5-D item 8). Family 5 with d0 0x2
  is SPELL_SPECIFIC_WARLOCK_CORRUPTION: it replaces the caster's Corruption (and Seed) on the target and they replace
  it. Bound to spell_warl_corruption_affliction (Contagion), whose two exact-id lines read the aura's own id.
- 227252 Blood Arrow (taught, warlock tab Affliction): Drain Life 689's family and class bit (d0 0x8), cost, range;
  instant, 8 sec [start]; its DoT EFFECT_0 is a PERIODIC_LEECH over 6 sec at 1 sec ticks with its own potency that
  heals the caster for 10% of the damage (EffectMultipleValue 0.1), then 80% ranged weapon damage as Shadow [start].
  Bound to spell_warl_drain_life_affliction (user ruling 2026-12-27: it scales with Drain Life's talents): its EFFECT_0
  leech takes Soul Siphon's per-DoT bonus and consumes and reads Inevitable Demise, as Drain Life does. Shares Drain
  Life's place:
  spell_group 1321, rule 2 (one per caster), with every Drain Life rank.
- 227253 Shadow Artillery (taught, warlock tab Affliction): ground-targeted, 30 yd, 80% ranged attack power as Shadow
  [start] to enemies within 8 yd plus a 6 sec DoT (40% ranged attack power in all, a default). Family 0, DmgClass
  RANGED, needs a bow, gun, crossbow or wand (its subclass mask makes it a ranged weapon spell, so its attack power is
  the ranged one). Its script needs 3 Shadow Shells, spends them, divides every target's hit and DoT by
  1 + 25% per enemy past the first, and restores 35% of base mana.
- 227254 Shadow Shells: clause 3's visible stacks, up to 3, 30 sec (default). Hunter shots (family 9 with a
  HUNTER_SHOTS bit) and both arrows grant one (custom_enchant_dark_ranger.cpp, on cast, never a triggered one).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell, spell_group, spell_group_rule
from lib.mystic_enchants_w5 import dark_ranger as P

FAMILY_WARLOCK = 5
CORRUPTION_MASK = 0x2               # SpellClassMask_1: Corruption 172 (and Seed of Corruption's d1 0x10)
DRAIN_LIFE_MASK = 0x8               # SpellClassMask_1: Drain Life 689
ATTR0_SHOT = 0x10002                # USES_RANGED_SLOT | NOT_SHAPESHIFTED (the hunter shots' attributes)
ATTR1_GROUND = 0x88                 # NO_REDIRECTION | NO_REFLECTION (Rain of Fire 5740's)
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR6_CORRUPTION = 0x800000         # Corruption's and Drain Life's AttributesEx6 (TAPS_IMMEDIATELY)
USES_RANGED_SLOT_INSTANT = 18       # CastingTimeIndex: instant despite the ranged slot's +500 ms
ITEM_CLASS_WEAPON = 2
RANGED_AND_WAND = 262156 | 0x80000  # bow, gun, crossbow and wand (786444)
DEFENSE_RANGED = 3
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_DEST_DEST = 87
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGETS_DEST_LOCATION = 64          # the client's ground reticle
GCD_CATEGORY = 133
GCD_MS = 1500
SPEED_ARROW = 40.0
VISUAL_BLACK_ARROW = 3222           # Black Arrow 3674's arrow (retired spell, stock visual)
VISUAL_DEATH_COIL = 9152            # Death Coil 6789's missile
VISUAL_SHADOWFURY = 7732            # Shadowfury 30283's ground burst

shadow_arrow_227251 = spell(
    id=P.SPELL_SHADOW_ARROW, name='Shadow Arrow', school=School.SHADOW, dispel=DispelType.MAGIC,
    attributes=ATTR0_SHOT,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.SHADOW_ARROW_MANA_PCT,
    range_yards=P.ARROW_RANGE_YARDS, duration_ms=P.SHADOW_ARROW_DURATION_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, sp_potency=P.SHADOW_ARROW_DOT_POTENCY, potency_kind='periodic',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.PERIODIC_DAMAGE,
               amplitude=P.SHADOW_ARROW_TICK_MS),
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, base_points=-1, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=P.SHADOW_ARROW_WEAPON_PCT,
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_SHADOW_ARROW,
    notes='Classless enchants W5, Dark Ranger: taught while the enchant is on; cast only while clause 1 is usable and '
          'a bow, gun, crossbow or wand is equipped (spell_custom_dark_ranger_taught). Corruption 172\'s family, class '
          'bit, cost, range, duration and ticks, its DoT EFFECT_0 at Corruption\'s potency (spell power: a tuning '
          'watch); EFFECT_1 and EFFECT_2 60% ranged weapon damage as Shadow [start]. DmgClass RANGED with '
          'USES_RANGED_SLOT: the ranged slot\'s weapon, a wand too (CENSUS-W5-D item 8). Shares Corruption\'s place '
          '(SPELL_SPECIFIC_WARLOCK_CORRUPTION). Bound to spell_warl_corruption_affliction (Contagion). Grants a '
          'Shadow Shell (clause 3). Its look is Black Arrow\'s.',
    raw_overrides=kit_raw(
        'Shoots a shadow arrow that deals $s3% weapon damage as Shadow damage and corrupts the target, causing '
        '{pot1.total} Shadow damage over $d. Needs ' + P.WEAPONS + '.\n\nCounts as Corruption.',
        '{pot1} Shadow damage every $t1 seconds.',
        AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx6=ATTR6_CORRUPTION,
        CastingTimeIndex=USES_RANGED_SLOT_INSTANT, DefenseType=DEFENSE_RANGED, EquippedItemClass=ITEM_CLASS_WEAPON,
        EquippedItemSubclass=RANGED_AND_WAND, FacingCasterFlags=1, InterruptFlags=15, PreventionType=1,
        ProcChance=101, Speed=SPEED_ARROW, SpellClassSet=FAMILY_WARLOCK, SpellClassMask_1=CORRUPTION_MASK,
        SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_BLACK_ARROW, StartRecoveryCategory=GCD_CATEGORY,
        StartRecoveryTime=GCD_MS),
)
scripted_by(shadow_arrow_227251, 'spell_warl_corruption_affliction')
scripted_by(shadow_arrow_227251, 'spell_custom_dark_ranger_taught')

blood_arrow_227252 = spell(
    id=P.SPELL_BLOOD_ARROW, name='Blood Arrow', school=School.SHADOW, dispel=DispelType.MAGIC,
    attributes=ATTR0_SHOT,
    cast_time_ms=0, cooldown_ms=P.BLOOD_ARROW_COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=P.BLOOD_ARROW_MANA_PCT, range_yards=P.ARROW_RANGE_YARDS, duration_ms=P.BLOOD_ARROW_DURATION_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, sp_potency=P.BLOOD_ARROW_DOT_POTENCY, potency_kind='periodic',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.PERIODIC_LEECH,
               amplitude=P.BLOOD_ARROW_TICK_MS),
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, base_points=-1, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=P.BLOOD_ARROW_WEAPON_PCT,
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_BLOOD_ARROW,
    notes='Classless enchants W5, Dark Ranger: taught while the enchant is on; cast only while clause 2 is usable and '
          'a bow, gun, crossbow or wand is equipped (spell_custom_dark_ranger_taught). Drain Life 689\'s family, class '
          'bit, cost and range; instant, 8 sec [start]. EFFECT_0 a 6 sec PERIODIC_LEECH at 1 sec ticks with its own '
          'potency (Drain Life\'s number is hand-set; 12.5 is a default) healing the caster for 10% of the damage '
          '(EffectMultipleValue 0.1); EFFECT_1 and EFFECT_2 80% ranged weapon damage as Shadow [start]. DmgClass '
          'RANGED with USES_RANGED_SLOT, as Shadow Arrow. Shares Drain Life\'s place (spell_group 1321, rule '
          '2). Grants a Shadow Shell (clause 3). Its look is Death Coil\'s missile.',
    raw_overrides=kit_raw(
        'Shoots a blood arrow that deals $s3% weapon damage as Shadow damage and drains the target for '
        f'{{pot1.total}} Shadow damage over $d, healing you for {P.BLOOD_ARROW_HEAL_PCT}% of the damage drained. '
        'Needs ' + P.WEAPONS + '.\n\nCounts as Drain Life: your Drain Life talents affect it.',
        '{pot1} Shadow damage every $t1 sec.',
        AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx6=ATTR6_CORRUPTION,
        CastingTimeIndex=USES_RANGED_SLOT_INSTANT, DefenseType=DEFENSE_RANGED, EffectMultipleValue_1=0.1,
        EquippedItemClass=ITEM_CLASS_WEAPON, EquippedItemSubclass=RANGED_AND_WAND, FacingCasterFlags=1,
        InterruptFlags=15, PreventionType=1, ProcChance=101, Speed=SPEED_ARROW, SpellClassSet=FAMILY_WARLOCK,
        SpellClassMask_1=DRAIN_LIFE_MASK, SpellLevel=P.SPELL_LEVEL_BLOOD_ARROW, SpellVisualID_1=VISUAL_DEATH_COIL,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(blood_arrow_227252, 'spell_warl_drain_life_affliction')
scripted_by(blood_arrow_227252, 'spell_custom_dark_ranger_taught')

# Drain Life's place: Blood Arrow's leech and Drain Life (every rank) are one per caster on the target; the newer one
# replaces the older (rule 2, as Harbinger's group 1320).
spell_group(P.GROUP_DRAIN_LIFE, *P.DRAIN_LIFE_RANKS, blood_arrow_227252)
spell_group_rule(P.GROUP_DRAIN_LIFE, stack_rule=2,
                 description='Drain Life and its twins (Blood Arrow): one per caster')

shadow_artillery_227253 = spell(
    id=P.SPELL_SHADOW_ARTILLERY, name='Shadow Artillery', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=P.ARTILLERY_RANGE_YARDS,
    duration_ms=P.ARTILLERY_DURATION_MS,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.ARTILLERY_AP_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_DEST_DEST, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=P.ARTILLERY_RADIUS_YARDS),
        Effect(type=EffectType.APPLY_AURA, ap_potency=P.ARTILLERY_DOT_AP_POTENCY, potency_kind='periodic',
               implicit_target_a=TARGET_DEST_DEST, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=P.ARTILLERY_RADIUS_YARDS, apply_aura=AuraType.PERIODIC_DAMAGE,
               amplitude=P.ARTILLERY_TICK_MS),
    ],
    spell_icon_id=P.ICON_SHADOW_ARTILLERY,
    notes='Classless enchants W5, Dark Ranger: taught while the enchant is on; cast only while clause 3 is usable, a '
          'bow, gun, crossbow or wand is equipped and 3 Shadow Shells are up (spell_custom_shadow_artillery). Ground '
          'target 30 yd, 8 yd radius. EFFECT_0 80% ranged attack power as Shadow [start], EFFECT_1 a 6 sec DoT of '
          '40% ranged attack power in all (a default). Family 0, DmgClass RANGED; its subclass mask makes it a ranged '
          'weapon spell, so its attack power is the ranged one (decision 2). Each target rolls its own hit. The '
          'script divides each target\'s hit and DoT by 1 + 25% per enemy past the first, spends the Shells and '
          'restores 35% of base mana. Its look is Shadowfury\'s.',
    raw_overrides=kit_raw(
        'Launches Shadow Artillery at the target location, dealing {pot1} Shadow damage to enemies within $a1 yards '
        'and {pot2.total} Shadow damage over $d. Each enemy past the first lowers the damage to all of them '
        f'({P.FALLOFF_TEXT}). Restores {P.ARTILLERY_MANA_PCT}% of your base mana. Needs {P.SHELLS_NEEDED} Shadow '
        'Shells and ' + P.WEAPONS + '.',
        '{pot2} Shadow damage every $t2 seconds.',
        instant=True, AttributesEx=ATTR1_GROUND, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        DefenseType=DEFENSE_RANGED, EquippedItemClass=ITEM_CLASS_WEAPON,
        EquippedItemSubclass=RANGED_AND_WAND, InterruptFlags=15, PreventionType=1, ProcChance=101,
        SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_SHADOWFURY, StartRecoveryCategory=GCD_CATEGORY,
        StartRecoveryTime=GCD_MS, Targets=TARGETS_DEST_LOCATION),
)
scripted_by(shadow_artillery_227253, 'spell_custom_shadow_artillery')

shadow_shells_227254 = spell(
    id=P.SPELL_SHADOW_SHELLS, name='Shadow Shells', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.SHELLS_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)],
    spell_icon_id=P.ICON_SHADOW_SHELLS,
    notes='Classless enchants W5, Dark Ranger: clause 3\'s stacks, one per hunter shot, Explosive Shot, Serpent Sting, '
          'Shadow Arrow or Blood Arrow cast (not triggered), up to 3, 30 sec (default). Shadow Artillery needs and '
          'spends 3. A dummy; never saved, gone on death and with the enchant aura.',
    raw_overrides=kit_raw(
        f'At {P.SHELLS_NEEDED} stacks, you can launch Shadow Artillery.',
        f'At {P.SHELLS_NEEDED} stacks, you can launch Shadow Artillery.',
        instant=True, CumulativeAura=P.SHELLS_MAX, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(shadow_shells_227254, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_WARLOCK_AFFLICTION)

dark_ranger_227250 = kit.enchant_aura(
    P.SPELL_DARK_RANGER_AURA, 'Dark Ranger',
    f'Teaches you Shadow Arrow, which counts as Corruption, and Blood Arrow, which counts as Drain Life: warlock '
    f'spells shot from {P.WEAPONS}. Your hunter shots, Explosive Shot, Serpent Sting and both arrows grant Shadow '
    f'Shells; at {P.SHELLS_NEEDED}, '
    f'Shadow Artillery spends them to strike enemies near a spot with Shadow damage based on your ranged attack power '
    f'and restores {P.ARTILLERY_MANA_PCT}% of your base mana.',
    icon=P.ICON_ENCHANT,
    notes='Classless enchants W5, Dark Ranger: the slotted enchant aura (hidden, never saved). Its removal takes '
          'Shadow Shells away.',
)
scripted_by(dark_ranger_227250, 'spell_custom_dark_ranger_enchant')
