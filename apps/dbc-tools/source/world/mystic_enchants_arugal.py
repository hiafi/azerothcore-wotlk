"""
Classless enchants P1, Disciple of Arugal: the spells
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). Ids, numbers and definitions:
`lib/mystic_enchants_p1/arugal.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_arugal.cpp`.

- 226320: the hidden aura of the slotted enchant. EFFECT_0 is the bonus percent of a tick that spends a Taint.
- 226321 Shadow Missiles, 226322 Shadow Missile: Arcane Missiles 5143 and its missile 7268 as Shadow, with their class
  bits, so Missile Barrage, Clearcasting and every talent keyed on Arcane Missiles reach them.
- 226323: the hidden aura of the Missile Barrage clause (its proc row is Shadow Bolt).
- 226324 Taint: the stacks on the target, one debuff per caster.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_p1 import arugal as P

FAMILY_MAGE, FAMILY_WARLOCK = 3, 5
ARCANE_MISSILES_MASK = 0x800        # SpellClassMask_1
ARCANE_MISSILE_MASK = 0x200000      # SpellClassMask_1
SHADOW_BOLT_MASK = 0x1              # SpellClassMask_1
ATTR3_SUPPRESS_TARGET_PROCS = 0x20000   # 5143 gets it by id in SpellInfoCorrections.cpp
ATTR3_DOT_STACKING_RULE = 0x80      # one debuff per caster
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_CHANNEL_TARGET = 77
RANGE_ANY = 50000.0                 # script-cast on a unit: a spell without a range gets almost none

VISUAL_SHADOW_CHANNEL = 1124        # shadow hands while channeling
VISUAL_SHADOW_MISSILE = 64          # the stock NPC Shadow Missiles (32675, 32677)
ICON_TAINT = 1468                   # Spell_Shadow_CreepingPlague

shadow_missile_226322 = spell(
    id=P.SPELL_SHADOW_MISSILE, name='Shadow Missile', school=School.SHADOW, attributes=65536, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=30.0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.MISSILE_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_CHANNEL_TARGET)],
    spell_icon_id=P.ICON,
    notes='Classless enchants P1, Disciple of Arugal: one missile of Shadow Missiles 226321. Arcane Missile 7268 as '
          'Shadow, 37% per missile [start]. Its hit adds a Taint (spell_custom_arugal_taint).',
    raw_overrides=kit_raw(
        'Launches a Shadow Missile at the enemy, causing {pot1} Shadow damage.', instant=True, AttributesEx2=4,
        AttributesEx3=512, BaseLevel=8, SpellLevel=8, DefenseType=1, PreventionType=1, InterruptFlags=8, Speed=20.0,
        FacingCasterFlags=1, ProcChance=101, SpellClassSet=FAMILY_MAGE, SpellClassMask_1=ARCANE_MISSILE_MASK,
        SpellPriority=50, SpellVisualID_1=VISUAL_SHADOW_MISSILE),
)

shadow_missiles_226321 = spell(
    id=P.SPELL_SHADOW_MISSILES, name='Shadow Missiles', school=School.SHADOW, attributes=536936704, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=31, range_yards=30.0, duration_ms=5000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
               apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
               apply_aura=AuraType.PERIODIC_TRIGGER_SPELL, amplitude=1000, trigger_spell=shadow_missile_226322.id),
    ],
    spell_icon_id=P.ICON,
    notes='Classless enchants P1, Disciple of Arugal: taught while the enchant is on. Arcane Missiles 5143 as Shadow: '
          'same cost, range, channel, flags and class bit. AttributesEx3 is the flag 5143 gets by id in '
          'SpellInfoCorrections.cpp.',
    raw_overrides=kit_raw(
        f'Launches Shadow Missiles at the enemy, causing {pot_text(shadow_missile_226322)} Shadow damage every $t2 '
        'sec for $d.\n\nCounts as Arcane Missiles.', instant=True, AttributesEx=335561860,
        AttributesEx3=ATTR3_SUPPRESS_TARGET_PROCS, AttributesEx4=134217728, AttributesEx5=8192, BaseLevel=8,
        SpellLevel=8, MaxLevel=80, ChannelInterruptFlags=31756, InterruptFlags=15, FacingCasterFlags=1,
        PreventionType=1, ProcChance=101, SpellClassSet=FAMILY_MAGE, SpellClassMask_1=ARCANE_MISSILES_MASK,
        SpellPriority=50, SpellVisualID_1=VISUAL_SHADOW_CHANNEL, StartRecoveryCategory=133, StartRecoveryTime=1500),
)
scripted_by(shadow_missiles_226321, 'spell_mage_arcane_missiles')

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_MAGE_ARCANE)

arugal_226320 = kit.enchant_aura(
    P.SPELL_ARUGAL_AURA, 'Disciple of Arugal',
    'Teaches you Shadow Missiles: Arcane Missiles that deal Shadow damage. Shadow Bolt can trigger Missile Barrage at '
    'the full chance your talent gives Arcane Blast. Each Shadow Bolt and Shadow Missile hit adds a Taint to the '
    f'target, stacking up to {P.TAINT_MAX_STACKS} times. Each tick of your Unstable Affliction, Bane of Agony or Bane '
    'of Doom spends a Taint and deals $s1% more damage.',
    effects=[kit.self_aura(AuraType.DUMMY, P.TAINT_TICK_PCT)], icon=P.ICON,
    notes='Classless enchants P1, Disciple of Arugal: the slotted enchant aura (hidden, never saved). EFFECT_0 is the '
          'percent more damage of a tick that spends a Taint.',
)

arugal_barrage_226323 = kit.enchant_aura(
    P.SPELL_ARUGAL_BARRAGE_AURA, 'Disciple of Arugal', 'Shadow Bolt can trigger Missile Barrage.', icon=P.ICON,
    notes='Classless enchants P1, Disciple of Arugal: clause 2\'s hidden aura. Every hard-cast Shadow Bolt that deals '
          'damage reaches spell_custom_arugal_barrage, which rolls the Missile Barrage talent\'s own chance.',
)
procs_on(arugal_barrage_226323, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=FAMILY_WARLOCK,
         family_mask=(SHADOW_BOLT_MASK, 0, 0), spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(arugal_barrage_226323, 'spell_custom_arugal_barrage')

taint_226324 = spell(
    id=P.SPELL_TAINT, name='Taint', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY, duration_ms=P.TAINT_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    apply_aura=AuraType.DUMMY)],
    spell_icon_id=ICON_TAINT,
    notes='Classless enchants P1, Disciple of Arugal: per-caster stacks on the target (as Tainted Soul 200721), added '
          'by Shadow Bolt and Shadow Missile hits and spent by the ticks of Unstable Affliction, Bane of Agony and '
          'Bane of Doom (ArugalTaintUnitScript).',
    raw_overrides=kit_raw(
        'Taints the enemy.',
        'Each tick of Unstable Affliction, Bane of Agony or Bane of Doom from the caster spends a Taint and deals '
        f'${P.SPELL_ARUGAL_AURA}s1% more damage.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=ATTR3_DOT_STACKING_RULE, CumulativeAura=P.TAINT_MAX_STACKS, DefenseType=1, ProcChance=101),
)

for _source in (P.SHADOW_BOLT, shadow_missile_226322):
    scripted_by(_source, 'spell_custom_arugal_taint')
