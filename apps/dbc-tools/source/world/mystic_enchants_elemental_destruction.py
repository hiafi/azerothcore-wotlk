"""
Classless enchants W3, Elemental Destruction: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Elemental Destruction). Ids, numbers
and definitions: `lib/mystic_enchants_w3/elemental_destruction.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_elemental_destruction.cpp`.

- 226780: the hidden aura of the slotted enchant.
- 226781 Energy Bolt (taught, shaman tab Elemental): Lightning Bolt 403's cast, cost, range, flags, missile and
  family with its class bit (SpellClassMask_1 0x1), so the Lightning Overload row -30675 and every Lightning Bolt
  talent reach it. Its damage is its first SCHOOL_DAMAGE effect (Lightning Overload's copy scales to it); its second
  effect awards 1 combo point on the target (ADD_COMBO_POINTS, class-blind in the core). Bound to
  spell_sha_ele_spell_hooks (Unrelenting Storm, Shamanism, the Astral Shift window, as for Lightning Bolt) and to
  spell_custom_energy_bolt (cast only while clause 1 is usable).
- 226782 Elemental Immolation (taught, warlock tab Destruction): an instant finishing move (AttributesEx
  FINISHING_MOVE_DAMAGE) as Fire and Nature. Immolate 348's family and class bit (SpellClassMask_1 0x4), cost, range,
  15 sec and 3 sec ticks, its DoT first (Conflagrate and the eruption read EFFECT_0), its Fire and Brimstone aura
  third. Potency is one combo point's worth: spell_custom_elemental_immolation multiplies the hit and the DoT by the
  points spent. In Immolate's stock spell group 1099, so it replaces the caster's Immolate (and Unstable Affliction)
  on the target and they replace it.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import scripted_by, spell, spell_group
from lib.mystic_enchants_w3 import elemental_destruction as P

FAMILY_SHAMAN = 11
FAMILY_WARLOCK = 5
LIGHTNING_BOLT_MASK = 0x1           # SpellClassMask_1: Lightning Bolt 403 (and its Overload copy 202591)
IMMOLATE_MASK = 0x4                 # SpellClassMask_1: Immolate 348
FNB_IMMOLATE_BONUS = (0x100, 0x200C0)   # Immolate's aura-271 scope (source/classes/warlock/_masks.py)
ATTR0_NOT_SHAPESHIFTED = 0x10000    # Lightning Bolt's and Immolate's
ATTR1_FINISHING_MOVE_DAMAGE = 0x00100000
ATTR4_IMMOLATE = 0x100000           # Immolate's AttributesEx4
TARGET_UNIT_TARGET_ENEMY = 6
GCD_CATEGORY = 133
GCD_MS = 1500
VISUAL_LIGHTNING_BOLT = 173
SPEED_LIGHTNING_BOLT = 20.0
VISUAL_IMMOLATE = 46
SPELL_LEVEL = 1
MAX_LEVEL = 80

energy_bolt_226781 = spell(
    id=P.SPELL_ENERGY_BOLT, name='Energy Bolt', school=School.NATURE, attributes=ATTR0_NOT_SHAPESHIFTED,
    cast_time_ms=2000, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=7, range_yards=30.0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.ENERGY_BOLT_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.ADD_COMBO_POINTS, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_ENERGY_BOLT,
    notes='Classless enchants W3, Elemental Destruction: taught while the enchant is on; cast only while clause 1 is '
          'usable (spell_custom_energy_bolt). Lightning Bolt 403\'s cast, cost, range, flags, missile, family and '
          'class bit, so it counts as Lightning Bolt for Lightning Overload (copy 202591 scaled to this hit) and every '
          'Lightning Bolt talent; 60% Nature and 1 combo point (ADD_COMBO_POINTS) on the target. Its look is '
          'Lightning Bolt\'s, its icon its own.',
    raw_overrides=kit_raw(
        'Casts a bolt of energy at the target for {pot1} Nature damage. Awards 1 combo point.\n\n'
        'Counts as Lightning Bolt.',
        BaseLevel=SPELL_LEVEL, SpellLevel=SPELL_LEVEL, MaxLevel=MAX_LEVEL, DefenseType=1, FacingCasterFlags=1,
        InterruptFlags=15, PreventionType=1, ProcChance=101, Speed=SPEED_LIGHTNING_BOLT, SpellClassSet=FAMILY_SHAMAN,
        SpellClassMask_1=LIGHTNING_BOLT_MASK, SpellVisualID_1=VISUAL_LIGHTNING_BOLT,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(energy_bolt_226781, 'spell_sha_ele_spell_hooks')
scripted_by(energy_bolt_226781, 'spell_custom_energy_bolt')

elemental_immolation_226782 = spell(
    id=P.SPELL_ELEMENTAL_IMMOLATION, name='Elemental Immolation', school=School.FIRE | School.NATURE,
    dispel=DispelType.MAGIC, attributes=ATTR0_NOT_SHAPESHIFTED, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=17, range_yards=30.0, duration_ms=P.IMMOLATION_DURATION_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, sp_potency=P.IMMOLATION_TICK_PER_POINT, potency_kind='periodic',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.PERIODIC_DAMAGE,
               amplitude=P.IMMOLATION_TICK_MS),
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.IMMOLATION_DIRECT_PER_POINT, potency_kind='direct',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
               apply_aura=AuraType.MOD_DAMAGE_FROM_CASTER),
    ],
    spell_icon_id=P.ICON_ELEMENTAL_IMMOLATION,
    notes='Classless enchants W3, Elemental Destruction: taught while the enchant is on; cast only while clause 2 is '
          'usable (spell_custom_elemental_immolation). An instant finishing move: Immolate 348 as Fire and Nature, '
          'same family and class bit, cost, range, duration and ticks, its DoT EFFECT_0 (Conflagrate eats it through '
          'MysticEnchants::Twins::FindDot), EFFECT_2 its Fire and Brimstone aura. Potency is one combo point\'s worth '
          '(20% now, 20% over 15 sec); the script multiplies both by the points spent. Shares Immolate\'s place '
          '(spell group 1099). Its look is Immolate\'s, its icon its own.',
    raw_overrides=kit_raw(
        'Finishing move that burns the enemy for {pot2} Fire and Nature damage and an additional {pot1.total} Fire and '
        'Nature damage over $d for each combo point.\n\nCounts as Immolate.',
        '{pot1} Fire and Nature damage every $t1 seconds for each combo point spent.',
        instant=True, AttributesEx=ATTR1_FINISHING_MOVE_DAMAGE, AttributesEx4=ATTR4_IMMOLATE, BaseLevel=SPELL_LEVEL,
        SpellLevel=SPELL_LEVEL, MaxLevel=MAX_LEVEL, DefenseType=1, FacingCasterFlags=1, PreventionType=1,
        ProcChance=101, EffectSpellClassMaskC_1=FNB_IMMOLATE_BONUS[0], EffectSpellClassMaskC_2=FNB_IMMOLATE_BONUS[1],
        SpellClassSet=FAMILY_WARLOCK, SpellClassMask_1=IMMOLATE_MASK, SpellVisualID_1=VISUAL_IMMOLATE,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(elemental_immolation_226782, 'spell_custom_elemental_immolation')

# Immolate's place: stock group 1099 (Immolate 348 and Unstable Affliction 30108) already has its rule 2 row
# (EXCLUSIVE_FROM_SAME_CASTER), so only the new member is declared.
spell_group(P.GROUP_IMMOLATE, elemental_immolation_226782)

kit.taught_spell_rows(P.ADDED_SPELLS[0], kit.LINE_SHAMAN_ELEMENTAL)
kit.taught_spell_rows(P.ADDED_SPELLS[1], kit.LINE_WARLOCK_DESTRUCTION)

elemental_destruction_226780 = kit.enchant_aura(
    P.SPELL_ELEMENTAL_DESTRUCTION_AURA, 'Elemental Destruction',
    'Teaches you Energy Bolt, which counts as Lightning Bolt and awards 1 combo point, and Elemental Immolation, an '
    'instant finishing move that counts as Immolate and deals Fire and Nature damage for each combo point.',
    icon=P.ICON_ENCHANT, school=School.NATURE,
    notes='Classless enchants W3, Elemental Destruction: the slotted enchant aura (hidden, never saved).',
)
