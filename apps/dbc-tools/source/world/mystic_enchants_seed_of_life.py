"""
Classless enchants W9, Seed of Life: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Seed of Life (Restoration
Druid); binding: WP5 of `classless-fusions.STAGE-W9-HANDOFF.md`). Ids, numbers and definitions:
`lib/mystic_enchants_w9/seed_of_life.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_seed_of_life.cpp`.

- 227960: the hidden aura of the slotted enchant. EFFECT_0 is Bloom's extra percent per seed, EFFECT_1 the seconds a
  seed takes off Bloom's cooldown. Its `spell_proc` row is every tick of Rejuvenation, Germination and Regrowth.
- 227961 Seed of Life: the heal over time on the ally, up to 8 stacks.
- Bloom 200560 and its jump 200561: a second script raises the heal and spends the seeds.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w9 import seed_of_life as P

FAMILY_DRUID = 7
REJUVENATION_MASK = 0x10            # SpellClassMask_1 (dword 0): Rejuvenation and Germination
REGROWTH_MASK = 0x40                # SpellClassMask_1: Regrowth; its direct heal is no periodic event
PROC_FLAG_DONE_PERIODIC = 0x40000
PROC_SPELL_PHASE_HIT = 2            # the loader wants a phase for this flag
RANGE_SCRIPT_YARDS = 100.0          # Cultivation's: put on allies by a script

seed_of_life_227961 = spell(
    id=P.SPELL_SEED_OF_LIFE_HOT, name='Seed of Life', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SCRIPT_YARDS,
    duration_ms=P.SEED_DURATION_S * 1000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, sp_potency=P.SEED_POTENCY,
               potency_kind='heal_periodic', amplitude=P.SEED_TICK_S * 1000,
               implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY),
    ],
    spell_icon_id=P.ICON,
    notes='Classless enchants W9, Seed of Life: the seed. An ordinary Nature heal over time that crits and raises heal '
          'tick events. Family 7, so that it is a class heal over time and not an item\'s '
          '(Heal::IsNaturePeriodicHeal), with an empty class mask on purpose: no druid talent and no proc row of '
          'Rejuvenation or Regrowth reaches it, so a seed never plants a seed. One stack count per druid.',
    raw_overrides=kit_raw(
        'Heals {pot1.total} over $d. Stacks up to $u times.', 'Heals {pot1} per seed every $t1 sec.', instant=True,
        CumulativeAura=P.SEED_STACKS, DefenseType=kit.DEFENSE_MAGIC, PreventionType=1, ProcChance=101,
        SpellClassSet=FAMILY_DRUID, SpellLevel=P.SEED_SPELL_LEVEL),
)
custom_attr(seed_of_life_227961, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

seed_of_life_227960 = kit.enchant_aura(
    P.SPELL_SEED_OF_LIFE_AURA, 'Seed of Life',
    f'{P.plant_text(pot_text(seed_of_life_227961) + " ")} {P.bloom_text("$s1", "$s2")}',
    effects=[kit.self_aura(AuraType.DUMMY, P.BLOOM_PCT_PER_SEED),
             kit.self_aura(AuraType.DUMMY, P.BLOOM_CUT_S_PER_SEED)],
    icon=P.ICON, school=School.NATURE, ProcTypeMask=PROC_FLAG_DONE_PERIODIC, ProcChance=100,
    notes='Classless enchants W9, Seed of Life: the slotted enchant aura (hidden, never saved). EFFECT_0 is the '
          'percent per seed Bloom heals for more [start], EFFECT_1 the seconds each spent seed takes off its cooldown.',
)
procs_on(seed_of_life_227960, PROC_FLAG_DONE_PERIODIC, family_name=FAMILY_DRUID,
         family_mask=(REJUVENATION_MASK | REGROWTH_MASK, 0, 0), spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(seed_of_life_227960, 'spell_custom_seed_of_life')
scripted_by(P.BLOOM, 'spell_custom_seed_of_life_bloom')
scripted_by(P.BLOOM_JUMP, 'spell_custom_seed_of_life_bloom')
