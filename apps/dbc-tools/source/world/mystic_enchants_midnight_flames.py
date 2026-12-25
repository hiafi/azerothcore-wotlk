"""
Classless enchants W1, Midnight Flames: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Midnight Flames). Ids, numbers and
definitions: `lib/mystic_enchants_w1/midnight_flames.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_midnight_flames.cpp`.

- 226400: the hidden aura of the slotted enchant. Its `spell_proc` row is the periodic damage of Corruption, Immolate,
  Conflagrate's DoT and Shadowflame's DoT 47960; the script accepts them by exact id (through `OriginalOf`) and adds a
  Shadow Kindling to the target.
- 226401 Shadow Kindling: the stacks on the target, one debuff per caster, spent by the caster's Pyroblast hit.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w1 import midnight_flames as P

FAMILY_WARLOCK = 5
CORRUPTION_MASK = 0x2           # SpellClassMask_1
IMMOLATE_MASK = 0x4             # SpellClassMask_1
CONFLAGRATE_MASK = 0x800000     # SpellClassMask_2
SHADOWFLAME_DOT_MASK = 0x2      # SpellClassMask_3 (47960 and the old rank 61291)
ATTR3_DOT_STACKING_RULE = 0x80  # one debuff per caster (this fork's value)
PROC_FLAG_DONE_PERIODIC = 0x40000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0             # script-applied on a unit: a spell without a range gets almost none

midnight_flames_226400 = kit.enchant_aura(
    P.SPELL_MIDNIGHT_FLAMES_AURA, 'Midnight Flames', P.MIDNIGHT_FLAMES_TEXT, icon=P.ICON_MIDNIGHT_FLAMES,
    school=School.FIRE,
    notes='Classless enchants W1, Midnight Flames: the slotted enchant aura (hidden, never saved). It procs on the '
          'periodic damage of the four DoTs; spell_custom_midnight_flames_tick adds the stack.',
    ProcTypeMask=PROC_FLAG_DONE_PERIODIC, ProcChance=100,
)
# Periodic damage only (a direct hit of Immolate or Conflagrate adds nothing). Family 5 and the four bits; the mask also
# matches creature copies and old ranks of Corruption and Immolate (and Atrocity 47206), which the script refuses by id.
procs_on(midnight_flames_226400, PROC_FLAG_DONE_PERIODIC, family_name=FAMILY_WARLOCK,
         family_mask=(CORRUPTION_MASK | IMMOLATE_MASK, CONFLAGRATE_MASK, SHADOWFLAME_DOT_MASK),
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(midnight_flames_226400, 'spell_custom_midnight_flames_tick')

shadow_kindling_226401 = spell(
    id=P.SPELL_SHADOW_KINDLING, name='Shadow Kindling', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    duration_ms=P.STACK_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, base_points=P.DIRECT_PCT_PER_STACK - 1,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.DUMMY)],
    spell_icon_id=P.ICON_SHADOW_KINDLING,
    notes='Classless enchants W1, Midnight Flames: per-caster stacks on the target, added by the ticks of the four '
          'DoTs and spent by the caster\'s Pyroblast hit (spell_custom_midnight_flames_pyroblast). EFFECT_0 is the '
          'percent per stack, for the tooltip; the server reads EnchantMidnightFlames.h.',
    raw_overrides=kit_raw(
        'Kindles the enemy with shadow.',
        'The caster\'s next Pyroblast deals $s1% more direct damage per stack.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=ATTR3_DOT_STACKING_RULE, CumulativeAura=P.MAX_STACKS,
        DefenseType=1, ProcChance=101),
)
custom_attr(shadow_kindling_226401, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

scripted_by(P.PYROBLAST, 'spell_custom_midnight_flames_pyroblast')
