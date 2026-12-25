"""
Classless enchants P1, Harbinger of Pestilence: the spells
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). Ids, numbers and definitions:
`lib/mystic_enchants_p1/harbinger.py`. Shared pieces: `lib/mystic_enchants_kit.py`.

- 226341 Plague (taught) and 226342 its Swarming Rot copy: Insect Swarm 5570 and its copy 200352 with the school Shadow
  and Nature. Same class set, mask, potency and duration. The four share spell_group 1320, exclusive per caster.
- 226343 the visible stack buff; 226344 the burst; 226345 the swarm it leaves.
- 226346-226348 are never cast. The core takes the better of a Shadow and a Nature reading of the percent damage
  modifiers, and reads each through a single-school spell with the same class set and mask.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell, spell_group, spell_group_rule
from lib.mystic_enchants_p1 import harbinger as P

TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_DEST = 87

PLAGUE_SCHOOL = School.SHADOW | School.NATURE
FAMILY_DRUID = 7
INSECT_SWARM_MASK = 0x200000        # SpellClassMask_1
RANGE_ANY = 50000.0                 # script-cast on a unit: a spell without a range gets almost none
SPELL_LEVEL_SWARM = 20              # Insect Swarm's
SPELL_LEVEL_HAUNT = 60

ICON_PLAGUE = 9                     # Spell_Shadow_BlackPlague
ICON_HARBINGER = 97                 # Spell_Shadow_PlagueCloud (P.TEXTURE)
ICON_BURST = 313                    # Spell_Shadow_AbominationExplosion
ICON_SWARM = 1494                   # Spell_Shadow_Contagion
VISUAL_INSECT_SWARM = 7333
VISUAL_BURST = 11172                # Pestilence 50842
VISUAL_SWARM = 11095                # Unholy Blight 50536: insects around the target


def _swarm_effect() -> Effect:
    return Effect(type=EffectType.APPLY_AURA, sp_potency=P.PLAGUE_TICK_POTENCY, potency_kind='periodic',
                  implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=2000)


_PLAGUE_AURA_TEXT = '{pot1} Shadow and Nature damage every $t1 sec.'

plague_226341 = spell(
    id=P.SPELL_PLAGUE, name='Plague', school=PLAGUE_SCHOOL, dispel=DispelType.MAGIC, attributes=65536,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=6, range_yards=30.0,
    duration_ms=14000, effects=[_swarm_effect()], spell_icon_id=ICON_PLAGUE,
    notes='Classless enchants P1, Harbinger of Pestilence: taught while the enchant is on. Insect Swarm 5570 with the '
          'school Shadow and Nature (40): same cost, range, class mask, potency, duration and look. Scripts: the relic '
          'bonus and the copy removal of Insect Swarm.',
    raw_overrides=kit_raw(
        'Infests the enemy target with plague, causing {pot1.total} Shadow and Nature damage over $d. Uses the better '
        'of your Shadow and Nature damage bonuses.\n\nCounts as Insect Swarm: an enemy holds only one of the two from '
        'you.', _PLAGUE_AURA_TEXT, instant=True, AttributesEx2=0x80000, AttributesEx6=0x800000, DefenseType=1,
        PreventionType=1, InterruptFlags=8, ProcChance=101, ShapeshiftMask=0x40000000, SpellClassSet=FAMILY_DRUID,
        SpellClassMask_1=INSECT_SWARM_MASK, SpellLevel=SPELL_LEVEL_SWARM, SpellVisualID_1=VISUAL_INSECT_SWARM,
        StartRecoveryCategory=133, StartRecoveryTime=1500),
)
scripted_by(plague_226341, 'spell_dru_insect_swarm', 'spell_dru_insect_swarm_cast')

plague_copy_226342 = spell(
    id=P.SPELL_PLAGUE_COPY, name='Plague', school=PLAGUE_SCHOOL, dispel=DispelType.MAGIC, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY, duration_ms=14000,
    effects=[_swarm_effect()], spell_icon_id=ICON_PLAGUE,
    notes='Classless enchants P1, Harbinger of Pestilence: what Swarming Rot rank 3 spreads from a Plague '
          '(spell_dru_swarming_rot), as 200352 is for Insect Swarm. No script: a copy never spreads.',
    raw_overrides=kit_raw(
        'Causes {pot1.total} Shadow and Nature damage over $d.', _PLAGUE_AURA_TEXT, instant=True, DefenseType=1,
        ProcChance=101, SpellClassSet=FAMILY_DRUID, SpellClassMask_1=INSECT_SWARM_MASK, SpellLevel=SPELL_LEVEL_SWARM,
        SpellVisualID_1=VISUAL_INSECT_SWARM),
)

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_DRUID_BALANCE)

spell_group(P.GROUP_SWARM, P.INSECT_SWARM, P.INSECT_SWARM_COPY, plague_226341, plague_copy_226342)
spell_group_rule(P.GROUP_SWARM, stack_rule=2,
                 description='Insect Swarm, Plague and their Swarming Rot copies: one per caster')

bile_burst_226344 = spell(
    id=P.SPELL_BILE_BURST, name='Harbinger of Pestilence', school=PLAGUE_SCHOOL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.BURST_POTENCY_PER_STACK, potency_kind='direct',
               implicit_target_a=TARGET_DEST_DEST, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=P.BURST_RADIUS),
        Effect(type=EffectType.DUMMY, base_points=1, die_sides=0, implicit_target_a=TARGET_DEST_DEST),
    ],
    spell_icon_id=ICON_BURST,
    notes='Classless enchants P1, Harbinger of Pestilence: the burst of bile, cast at the target\'s place by '
          'spell_enchant_harbinger_haunt when Haunt hits. EFFECT_0 is one stack\'s damage; EFFECT_1 carries the '
          'stacks held at the cast (a cast value), and spell_enchant_harbinger_burst multiplies by it and keeps the '
          'target and the 5 nearest enemies in combat with the caster. Class set 0: only school modifiers apply.',
    raw_overrides=kit_raw(
        f'Bile bursts from the target, dealing {{pot1}} Shadow and Nature damage for each stack of Harbinger of '
        f'Pestilence to it and up to {P.BURST_NEARBY} enemies near it.', instant=True, DefenseType=1, ProcChance=101,
        SpellLevel=SPELL_LEVEL_HAUNT, SpellVisualID_1=VISUAL_BURST),
)
scripted_by(bile_burst_226344, 'spell_enchant_harbinger_burst')

bile_swarm_226345 = spell(
    id=P.SPELL_BILE_SWARM, name='Swarm of Pestilence', school=PLAGUE_SCHOOL, dispel=DispelType.MAGIC, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    duration_ms=P.SWARM_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA,
                    sp_potency=P.SWARM_POTENCY / (P.SWARM_DURATION_S // P.SWARM_TICK_S), potency_kind='periodic',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.PERIODIC_DAMAGE,
                    amplitude=P.SWARM_TICK_S * 1000)],
    spell_icon_id=ICON_SWARM,
    notes='Classless enchants P1, Harbinger of Pestilence: the swarm the burst leaves on Haunt\'s target. Its potency '
          'is per tick: 3 ticks of 20 are the mapping\'s 60 over 6 sec. Class set 0; Haunt\'s bonus reaches it '
          'through custom_enchant_harbinger.cpp.',
    raw_overrides=kit_raw(
        'Causes {pot1.total} Shadow and Nature damage over $d.', _PLAGUE_AURA_TEXT, instant=True, DefenseType=1,
        ProcChance=101, SpellLevel=SPELL_LEVEL_HAUNT, SpellVisualID_1=VISUAL_SWARM),
)

_STACK_DAMAGE = pot_text(bile_burst_226344, effect=1, variant='avg')

harbinger_stack_226343 = spell(
    id=P.SPELL_HARBINGER_STACK, name='Harbinger of Pestilence', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.STACK_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=ICON_HARBINGER,
    notes='Classless enchants P1, Harbinger of Pestilence: the visible stacks, from Haunt and Wrath casts. Haunt reads '
          'them at its cast and never spends them. Not saved, and removed with the enchant aura.',
    raw_overrides=kit_raw(
        'Haunt sets off a burst of bile.',
        f'Haunt sets off a burst of bile for {_STACK_DAMAGE} Shadow and Nature damage per stack.', instant=True,
        CumulativeAura=P.MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(harbinger_stack_226343, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

harbinger_226340 = kit.enchant_aura(
    P.SPELL_HARBINGER_AURA, 'Harbinger of Pestilence',
    f'Teaches you Plague: Insect Swarm as Shadow and Nature damage. Haunt and Wrath grant Harbinger of Pestilence for '
    f'${P.SPELL_HARBINGER_STACK}d, stacking up to {P.MAX_STACKS} times. Haunt cast while you hold any stack sets off '
    f'a burst of bile for {_STACK_DAMAGE} Shadow and Nature damage per stack to the target and up to '
    f'{P.BURST_NEARBY} enemies near it, and leaves a swarm that deals {pot_text(bile_swarm_226345, variant="total")} '
    f'Shadow and Nature damage to the target over ${P.SPELL_BILE_SWARM}d. The stacks are not spent.',
    icon=ICON_HARBINGER,
    notes='Classless enchants P1, Harbinger of Pestilence: the slotted enchant aura (hidden, never saved). Its removal '
          'takes the stacks away (spell_enchant_harbinger_aura).',
)
scripted_by(harbinger_226340, 'spell_enchant_harbinger_aura')

scripted_by(P.WRATH, 'spell_enchant_harbinger_wrath')
scripted_by(P.HAUNT, 'spell_enchant_harbinger_haunt')


def _probe(spell_id: int, school: School, **raw):
    return spell(
        id=spell_id, name='Plague (modifier reading)', school=school, attributes=kit.ATTR0_DO_NOT_DISPLAY,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)], spell_icon_id=ICON_PLAGUE,
        notes='Classless enchants P1, Harbinger of Pestilence: never cast. One school\'s reading of the percent damage '
              'modifiers (MysticEnchants::Harbinger::BetterDonePct).',
        raw_overrides=kit_raw(instant=True, DefenseType=1, **raw),
    )


plague_shadow_probe_226346 = _probe(P.SPELL_PLAGUE_SHADOW_PROBE, School.SHADOW, SpellClassSet=FAMILY_DRUID,
                                    SpellClassMask_1=INSECT_SWARM_MASK)
bile_shadow_probe_226347 = _probe(P.SPELL_BILE_SHADOW_PROBE, School.SHADOW)
bile_nature_probe_226348 = _probe(P.SPELL_BILE_NATURE_PROBE, School.NATURE)
