"""
Classless enchants W3, Hydromancer: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Hydromancer). Ids, numbers and definitions: `lib/mystic_enchants_w3/hydromancer.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_hydromancer.cpp`.

- 226760: the hidden aura of the slotted enchant. Its spell_proc row is every direct Nature hit (family 0, phase
  HIT, not triggered); spell_custom_hydromancer_electrocute keeps Lightning Bolt and Chain Lightning (OriginalOf, so a
  taught twin counts) on an enemy with the owner's Douse, spends it and casts Electrocute.
- 226761 Water Bolt (taught, Mage Frost tab, original 116): Frostbolt as a bolt of water. Same school, cast, cost,
  range, potency, slow, flags, mage family and class bit (SpellClassMask_1 0x20), so every Frost talent, proc row and
  spell modifier keyed on Frostbolt reaches it. Bound to Frostbolt's id-bound scripts (Icicles and Enduring Winter,
  Frost Bomb's wave) and to spell_custom_hydromancer_water_bolt (the gate and the Douse).
- 226762 Water Nova (taught, Mage Frost tab): instant, 20 sec cooldown. EFFECT_0 Frost damage at the target and every
  enemy within 8 yards of it; EFFECT_1 the pool (a dynamic object, 6 sec, as Earthquake 202280's); EFFECT_2 a 1 sec
  periodic dummy on the caster (no icon) that Douses every enemy inside the pool. Mage family with no class bit, as
  Frost Bomb 226541: no Mage spell modifier reaches it.
- 226763 Douse: the debuff, 10 sec, one per caster.
- 226764 Electrocute: the Nature hit, cast triggered and suppressing the caster's procs: no Lightning Overload, Echo,
  Clearcasting or enchant proc from it.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, DispelType, Effect, EffectType, Mechanic, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w3 import hydromancer as P

TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_DYNOBJ_ENEMY = 28
TARGET_DEST_TARGET_ENEMY = 53
RANGE_ANY = 50000.0                 # script-cast on a unit: a spell without a range gets almost none

FAMILY_MAGE = 3
FROSTBOLT_MASK = 0x20               # SpellClassMask_1: Frostbolt 116
ATTR0_NOT_SHAPESHIFTED = 0x10000    # Frostbolt's
ATTR3_DOT_STACKING_RULE = 0x80      # one Douse per caster (this fork's value)
ATTR5_NO_CASTER_AURA_ICON = 0x08000000  # Water Nova's pulse on the caster shows no icon (Earthquake's)
ATTR6_FROSTBOLT = 0x200000          # Frostbolt's AttributesEx6
GCD_CATEGORY = 133
GCD_MS = 1500
SPELL_LEVEL_FROSTBOLT = 4           # the potency of the water spells scales from there
SPELL_LEVEL_LIGHTNING_BOLT = 1      # Electrocute's
MAX_LEVEL = 80

VISUAL_WATER_BOLT = 7774            # stock Water Bolt 31012: a bolt of water, Frostbolt's speed
SPEED_FROSTBOLT = 28.0
VISUAL_WATER_NOVA = 10404           # stock Water Nova 38237 (Frost, damage + persistent area)
VISUAL_ELECTROCUTE = 11180          # stock Lightning Shock 50900: a lightning strike on the target

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
SCHOOL_MASK_NATURE = 8

douse_226763 = spell(
    id=P.SPELL_DOUSE, name='Douse', school=School.FROST, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY, duration_ms=P.DOUSE_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    apply_aura=AuraType.DUMMY)],
    spell_icon_id=P.ICON_DOUSE,
    notes='Classless enchants W3, Hydromancer: the debuff, one per caster, cast triggered by Water Bolt and Water Nova '
          'hits and each pulse of the pool (clause 3). The caster\'s next Lightning Bolt or Chain Lightning hit spends '
          'it (spell_custom_hydromancer_electrocute).',
    raw_overrides=kit_raw(
        'Douses the enemy.',
        'Doused. Lightning Bolt or Chain Lightning from the caster uses it up and Electrocutes you.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=ATTR3_DOT_STACKING_RULE, DefenseType=1, ProcChance=101),
)
custom_attr(douse_226763, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

electrocute_226764 = spell(
    id=P.SPELL_ELECTROCUTE, name='Electrocute', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.ELECTROCUTE_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_ELECTROCUTE,
    notes='Classless enchants W3, Hydromancer: the Nature hit of a Lightning Bolt or Chain Lightning that spends a '
          'Douse (clause 3). Triggered, family 0, SUPPRESS_CASTER_PROCS: it overloads nothing, grants no Echo and '
          'reaches no proc row. Class set 0: only school modifiers apply.',
    raw_overrides=kit_raw(
        'Electrocutes the enemy for {pot1} Nature damage.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1, ProcChance=101,
        SpellLevel=SPELL_LEVEL_LIGHTNING_BOLT, SpellVisualID_1=VISUAL_ELECTROCUTE),
)

_ELECTROCUTE = ('your next Lightning Bolt or Chain Lightning on a Doused enemy Electrocutes it for '
                f'{pot_text(electrocute_226764)} Nature damage.')

water_bolt_226761 = spell(
    id=P.SPELL_WATER_BOLT, name='Water Bolt', school=School.FROST, dispel=DispelType.MAGIC,
    attributes=ATTR0_NOT_SHAPESHIFTED, cast_time_ms=P.FROSTBOLT_CAST_MS, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=P.FROSTBOLT_MANA_PCT, range_yards=30.0, duration_ms=P.FROSTBOLT_DURATION_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, base_points=-41, mechanic=Mechanic.SNARE,
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.MOD_DECREASE_SPEED),
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.FROSTBOLT_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
               apply_aura=AuraType.MOD_HEALING_PCT, misc_value=127),
    ],
    spell_icon_id=P.ICON_WATER_BOLT,
    notes='Classless enchants W3, Hydromancer: taught while the enchant is on; cast only while clause 1 is usable '
          '(spell_custom_hydromancer_water_bolt). Frostbolt 116 as a bolt of water: same school, cast, cost, range, '
          'potency, effects, flags, family and class bit, so it counts as Frostbolt for every Frost talent, proc row '
          'and enchant. Its look is stock Water Bolt 31012\'s, its icon that spell\'s.',
    raw_overrides=kit_raw(
        'Launches a bolt of water at the enemy, causing {pot2} Frost damage and slowing movement speed by $s1% for '
        f'$d. If you know Lightning Bolt or Chain Lightning, it also Douses the enemy for {P.DOUSE_DURATION_S} sec: '
        + _ELECTROCUTE + '\n\nCounts as Frostbolt.',
        'Movement slowed by $s1%.',
        AttributesEx6=ATTR6_FROSTBOLT, BaseLevel=SPELL_LEVEL_FROSTBOLT, SpellLevel=SPELL_LEVEL_FROSTBOLT,
        MaxLevel=MAX_LEVEL, DefenseType=1, FacingCasterFlags=1, InterruptFlags=15, PreventionType=1, ProcChance=101,
        Speed=SPEED_FROSTBOLT, SpellClassSet=FAMILY_MAGE, SpellClassMask_1=FROSTBOLT_MASK, SpellPriority=50,
        SpellVisualID_1=VISUAL_WATER_BOLT, StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
# Frostbolt's id-bound scripts: Icicles (with Glacial Spike) and the Enduring Winter capstone, Frost Bomb's wave.
scripted_by(water_bolt_226761, 'spell_mage_frostbolt_icicles')
scripted_by(water_bolt_226761, 'spell_enchant_frost_bomb_wave')
scripted_by(water_bolt_226761, 'spell_custom_hydromancer_water_bolt')

water_nova_226762 = spell(
    id=P.SPELL_WATER_NOVA, name='Water Nova', school=School.FROST, attributes=ATTR0_NOT_SHAPESHIFTED, cast_time_ms=0,
    cooldown_ms=P.NOVA_COOLDOWN_S * 1000, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.NOVA_MANA_PCT,
    range_yards=P.NOVA_RANGE_YARDS, duration_ms=P.POOL_DURATION_S * 1000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.NOVA_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_DEST_TARGET_ENEMY, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=P.NOVA_RADIUS),
        Effect(type=EffectType.PERSISTENT_AREA_AURA, apply_aura=AuraType.DUMMY,
               implicit_target_a=TARGET_DEST_DYNOBJ_ENEMY, radius_yards=P.NOVA_RADIUS),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, amplitude=P.POOL_PULSE_MS,
               implicit_target_a=TARGET_UNIT_CASTER),
    ],
    spell_icon_id=P.ICON_WATER_NOVA,
    notes='Classless enchants W3, Hydromancer: taught while the enchant is on (Mage Frost tab); clause 2, always '
          'usable while the enchant is on. A new spell that counts as no other. Mage class set with no class bit, as '
          'Frost Bomb 226541: Cold Snap resets it, no Mage spell modifier reaches it. EFFECT_0 hits the target and '
          'every enemy within 8 yards of it; EFFECT_1 is the pool at the target\'s place (TARGET_DEST_DYNOBJ_ENEMY '
          'takes EFFECT_0\'s destination); EFFECT_2 pulses on the caster each second (no icon) and '
          'spell_custom_hydromancer_water_nova_pool Douses every enemy inside the pool (clause 3), as '
          'spell_sha_earthquake does with its tick. The look is stock Water Nova 38237\'s.',
    raw_overrides=kit_raw(
        f'Blasts the target with water, dealing {{pot1}} Frost damage to it and every enemy within '
        f'{P.NOVA_RADIUS:g} yards, and leaves a pool of water there for $d. If you know Lightning Bolt or Chain '
        f'Lightning, the blast Douses the enemies it hits for {P.DOUSE_DURATION_S} sec, and the pool Douses the '
        'enemies inside it again each second: ' + _ELECTROCUTE,
        'Standing in a pool of water.', instant=True,
        AttributesEx5=ATTR5_NO_CASTER_AURA_ICON, BaseLevel=SPELL_LEVEL_FROSTBOLT, SpellLevel=SPELL_LEVEL_FROSTBOLT,
        MaxLevel=MAX_LEVEL, DefenseType=1, FacingCasterFlags=1, InterruptFlags=8, PreventionType=1, ProcChance=101,
        SpellClassSet=FAMILY_MAGE, SpellPriority=50, SpellVisualID_1=VISUAL_WATER_NOVA,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(water_nova_226762, 'spell_custom_hydromancer_water_nova', 'spell_custom_hydromancer_water_nova_pool')

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_MAGE_FROST)

hydromancer_226760 = kit.enchant_aura(
    P.SPELL_HYDROMANCER_AURA, 'Hydromancer',
    'Teaches you Water Bolt, a Frostbolt of water that counts as Frostbolt, and Water Nova, an instant blast of water '
    'that leaves a pool. If you know Lightning Bolt or Chain Lightning, both Douse the enemies they hit, the pool '
    'Douses again each second, and your Lightning Bolt or Chain Lightning on a Doused enemy uses up the Douse and '
    'Electrocutes it for Nature damage.',
    icon=P.ICON_ENCHANT, school=School.FROST,
    notes='Classless enchants W3, Hydromancer: the slotted enchant aura (hidden, never saved), also clause 3\'s '
          'lightning hit. Its proc row is every direct Nature hit of the holder, family 0, not triggered '
          '(AttributesMask 0): Lightning Overload\'s copies and the Forked Bolt copy never reach it. '
          'spell_custom_hydromancer_electrocute keeps OriginalOf in {403, 421} on an enemy with the holder\'s Douse.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
procs_on(hydromancer_226760, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_NATURE,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(hydromancer_226760, 'spell_custom_hydromancer_electrocute')
