"""
Classless enchants W1, Controlled Burn: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). Ids, numbers and definitions:
`lib/mystic_enchants_w1/controlled_burn.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_controlled_burn.cpp`.

- 226520: the hidden aura of the slotted enchant.
- 226521: clause 1's hidden aura, a flat duration modifier on Immolate's class bit (the shape of Kindling 200963).
- 226522: clause 2's hidden aura. Its `spell_proc` row is any Fire hit; the script accepts Chaos Bolt, Incinerate,
  Searing Pain and Scorch by exact id (through `OriginalOf`) and adds a Controlled Burn stack to the target.
- 226523 Controlled Burn: the stacks on the target, one debuff per caster. The caster's Fire damage taken modifier is
  one `// Custom:` line in `Unit::SpellDamageBonusTaken` (EnchantControlledBurn.h).
- 226524 Controlled Immolate: the marker of a saved Immolate on the target, per caster; the caster's next Conflagrate
  that would consume that Immolate keeps it and removes the marker instead.
- 226525: clause 4's hidden aura. Its `spell_proc` row is Conflagrate's direct hit; the script counts it toward Hot
  Streak (MysticEnchants::HotStreak::CountHit).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w1 import controlled_burn as P

FAMILY_WARLOCK = 5
IMMOLATE_MASK = 0x4             # SpellClassMask_1 (Immolate 348, its old ranks and creature copies)
CONFLAGRATE_MASK = 0x800000     # SpellClassMask_2 (Conflagrate 17962 only)
SCHOOL_MASK_FIRE = 4
ATTR3_DOT_STACKING_RULE = 0x80  # one debuff per caster (this fork's value)
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0             # script-applied on a unit: a spell without a range gets almost none

controlled_burn_226520 = kit.enchant_aura(
    P.SPELL_CONTROLLED_BURN_AURA, 'Controlled Burn', P.CONTROLLED_BURN_TEXT, icon=P.ICON_CONTROLLED_BURN,
    school=School.FIRE,
    notes='Classless enchants W1, Controlled Burn: the slotted enchant aura (hidden, never saved).',
)

controlled_burn_duration_226521 = kit.enchant_aura(
    P.SPELL_CONTROLLED_BURN_DURATION_AURA, 'Controlled Burn', P.DURATION_TEXT, icon=P.ICON_CONTROLLED_BURN,
    school=School.FIRE,
    effects=[kit.self_aura(AuraType.ADD_FLAT_MODIFIER, P.IMMOLATE_EXTRA_MS, misc_value=SpellModOp.DURATION)],
    notes='Classless enchants W1, Controlled Burn: clause 1\'s hidden aura. ADD_FLAT_MODIFIER DURATION +3000 ms on '
          'Immolate\'s class bit 0x4, as Kindling 200963-200965. Spell modifiers reach only the player\'s own casts.',
    SpellClassSet=FAMILY_WARLOCK, EffectSpellClassMaskA_1=IMMOLATE_MASK,
)

controlled_burn_stack_aura_226522 = kit.enchant_aura(
    P.SPELL_CONTROLLED_BURN_STACK_AURA, 'Controlled Burn', P.STACK_TEXT, icon=P.ICON_CONTROLLED_BURN,
    school=School.FIRE,
    notes='Classless enchants W1, Controlled Burn: clause 2\'s hidden aura. Procs on the direct Fire hits of every '
          'class; spell_custom_controlled_burn_builder accepts the four builders by id and adds the stack.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0: Scorch is a Mage spell, the other three are Warlock spells. Fire school (Chaos Bolt is Fire and Shadow).
# Triggered casts (the Havoc and Soulburn copies are other ids anyway) never proc it.
procs_on(controlled_burn_stack_aura_226522, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_FIRE,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(controlled_burn_stack_aura_226522, 'spell_custom_controlled_burn_builder')

controlled_burn_stack_226523 = spell(
    id=P.SPELL_CONTROLLED_BURN_STACK, name='Controlled Burn', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    duration_ms=P.STACK_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, base_points=P.FIRE_TAKEN_PCT_PER_STACK - 1,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.DUMMY)],
    spell_icon_id=P.ICON_STACK,
    notes='Classless enchants W1, Controlled Burn: per-caster stacks on the target. Each stack is 2% more Fire damage '
          'taken from the caster, spells and their DoTs (ControlledBurn::ApplyFireTaken, one line in '
          'Unit::SpellDamageBonusTaken). EFFECT_0 is the percent per stack, for the tooltip; the server reads '
          'EnchantControlledBurn.h.',
    raw_overrides=kit_raw(
        'Makes the enemy take more Fire damage from you.',
        'Takes $s1% more Fire damage from the caster per stack.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=ATTR3_DOT_STACKING_RULE, CumulativeAura=P.MAX_STACKS,
        DefenseType=1, ProcChance=101),
)
custom_attr(controlled_burn_stack_226523, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

controlled_burn_save_226524 = spell(
    id=P.SPELL_CONTROLLED_BURN_SAVE, name='Controlled Immolate', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY, duration_ms=P.SAVE_MAX_DURATION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, base_points=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    apply_aura=AuraType.DUMMY)],
    spell_icon_id=P.ICON_SAVE,
    notes='Classless enchants W1, Controlled Burn: per-caster marker on the target, put there by the caster\'s Chaos '
          'Bolt hit when it refreshes the caster\'s Immolate. The script sets its duration to the Immolate\'s. The '
          'caster\'s next Conflagrate that would consume that Immolate keeps it and removes the marker.',
    raw_overrides=kit_raw(
        'Saves your Immolate from your next Conflagrate.',
        'The caster\'s next Conflagrate does not consume the caster\'s Immolate.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=ATTR3_DOT_STACKING_RULE, DefenseType=1, ProcChance=101),
)
custom_attr(controlled_burn_save_226524, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

controlled_burn_hot_streak_226525 = kit.enchant_aura(
    P.SPELL_CONTROLLED_BURN_HOT_STREAK_AURA, 'Controlled Burn', P.HOT_STREAK_TEXT, icon=P.ICON_CONTROLLED_BURN,
    school=School.FIRE,
    notes='Classless enchants W1, Controlled Burn: clause 4\'s hidden aura. Procs on Conflagrate\'s direct hit, crit '
          'or not (its DoT ticks are periodic and stay out); spell_custom_controlled_burn_hot_streak counts it.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
procs_on(controlled_burn_hot_streak_226525, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=FAMILY_WARLOCK,
         family_mask=(0, CONFLAGRATE_MASK, 0), spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(controlled_burn_hot_streak_226525, 'spell_custom_controlled_burn_hot_streak')

scripted_by(P.CHAOS_BOLT, 'spell_custom_controlled_burn_chaos_bolt')
