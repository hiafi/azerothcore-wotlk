"""
Classless enchants W2, Twilight Paragon: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Twilight Paragon). Ids, numbers and
definitions: `lib/mystic_enchants_w2/twilight_paragon.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_twilight_paragon.cpp`.

- 226680: the hidden aura of the slotted enchant. Its removal takes 226682 and 226683 away.
- 226681: clause 1's hidden aura. Its `spell_proc` row is every direct Holy hit (family 0: Smite, Holy Fire and the
  Penance bolt are Priest spells, Exorcism a Paladin one); the script keeps the builders and Exorcism by id
  (through `MysticEnchants::OriginalOf`).
- 226682 Paragon of Light: the visible stacks, up to 10 for 20 sec. Exorcism takes them all.
- 226683 Paragon of Darkness: the visible window, 1 sec per stack Exorcism spent (clause 2).
- 226684 Twilight Exorcism: Exorcism's extra hit, Shadow + Holy (school mask 34, so both schools' bonuses count), 15%
  of Exorcism's potency; the script multiplies it by the stacks spent (passed in effect 2's value).
- 226685 Twilight Flay and 226686 Twilight Sear: the extra Shadow + Holy hit of a Mind Flay or Mind Sear tick during
  Paragon of Darkness, 30% of the tick's potency.

The three extra hits are family 0 (no Priest or Paladin modifier reaches them) and suppress the caster's procs: they
are a part of another spell's damage and set nothing off on their own.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w2 import twilight_paragon as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000     # direct hits only; DoT ticks are 0x40000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
SCHOOL_MASK_HOLY = 2
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0             # script-cast on a unit: a spell without a range gets almost none
ATTR2_IGNORE_LINE_OF_SIGHT = 0x4    # the tick that casts it already picked its targets
TWILIGHT = School.SHADOW | School.HOLY

VISUAL_TWILIGHT_EXORCISM = 8069     # Shadow Word: Death 32379: a shadow burst on the target

twilight_exorcism_226684 = spell(
    id=P.SPELL_TWILIGHT_EXORCISM, name='Twilight Exorcism', school=TWILIGHT, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.EXORCISM_SP_POTENCY * P.SPEND_PCT_PER_STACK / 100,
               ap_potency=P.EXORCISM_AP_POTENCY * P.SPEND_PCT_PER_STACK / 100, potency_kind='direct',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        # The stacks spent: EnchantTwilightParagon.cpp passes them as this effect's value (DieSides 0, so the value
        # arrives as passed), and spell_custom_twilight_paragon_exorcism multiplies the hit by it.
        Effect(type=EffectType.DUMMY, base_points=1, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_EXORCISM,
    notes='Classless enchants W2, Twilight Paragon: Exorcism\'s extra hit when it spends Paragon of Light. 15% of '
          'Exorcism\'s potency per stack (its spell and attack power split), Shadow + Holy: both schools\' bonuses '
          'count, crit reads Holy\'s. Family 0 and category 0, so it never inherits Exorcism\'s sure crit on Demons '
          'and Undead. Suppresses the caster\'s procs.',
    raw_overrides=kit_raw(
        'Deals {pot1} Shadow and Holy damage for each Paragon of Light spent.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1,
        ProcChance=101, SpellLevel=P.SPELL_LEVEL_EXORCISM, SpellVisualID_1=VISUAL_TWILIGHT_EXORCISM),
)
scripted_by(twilight_exorcism_226684, 'spell_custom_twilight_paragon_exorcism')

twilight_flay_226685 = spell(
    id=P.SPELL_TWILIGHT_FLAY, name='Twilight Flay', school=TWILIGHT, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.MIND_FLAY_TICK_POTENCY * P.DARKNESS_BONUS_PCT / 100,
                    potency_kind='direct', time_basis_ms=1000, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_MIND_FLAY,
    notes='Classless enchants W2, Twilight Paragon: a Mind Flay tick\'s extra hit during Paragon of Darkness, 30% of '
          'the tick\'s potency (time basis 1 sec, the tick\'s), Shadow + Holy. Family 0; suppresses the caster\'s '
          'procs.',
    raw_overrides=kit_raw(
        'Deals {pot1} Shadow and Holy damage.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1,
        ProcChance=101, SpellLevel=P.SPELL_LEVEL_MIND_FLAY),
)

twilight_sear_226686 = spell(
    id=P.SPELL_TWILIGHT_SEAR, name='Twilight Sear', school=TWILIGHT, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.MIND_SEAR_TICK_POTENCY * P.DARKNESS_BONUS_PCT / 100,
                    potency_kind='direct', implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_MIND_SEAR,
    notes='Classless enchants W2, Twilight Paragon: a Mind Sear tick\'s extra hit during Paragon of Darkness, 30% of '
          'the tick\'s potency (default time basis, as 49821), Shadow + Holy. Mind Sear never hits its channel '
          'target, so only the enemy a tick hits nearest the channel target gets it, one per tick. Family 0; '
          'suppresses the caster\'s procs.',
    raw_overrides=kit_raw(
        'Deals {pot1} Shadow and Holy damage.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1,
        ProcChance=101, SpellLevel=P.SPELL_LEVEL_MIND_SEAR),
)

paragon_of_light_226682 = spell(
    id=P.SPELL_PARAGON_OF_LIGHT, name='Paragon of Light', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.LIGHT_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=P.ICON_LIGHT,
    notes='Classless enchants W2, Twilight Paragon: the stacks Smite, Holy Fire and Penance hits build (each adds one '
          'and refreshes the duration), up to 10. The next Exorcism hit takes them all. Not saved, and removed with '
          'the enchant aura.',
    raw_overrides=kit_raw(
        'Your next Exorcism deals extra Shadow and Holy damage.',
        f'Your next Exorcism deals an extra {P.SPEND_PCT_PER_STACK}% of its damage as Shadow and Holy damage for '
        'each stack.', instant=True, CumulativeAura=P.LIGHT_MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(paragon_of_light_226682, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

paragon_of_darkness_226683 = spell(
    id=P.SPELL_PARAGON_OF_DARKNESS, name='Paragon of Darkness', school=School.SHADOW, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.DARKNESS_MAX_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.DARKNESS_BONUS_PCT)],
    spell_icon_id=P.ICON_TWILIGHT,
    notes='Classless enchants W2, Twilight Paragon: the window an Exorcism opens, 1 sec per Paragon of Light it '
          'spent (the script sets the duration; 10 sec is the most). EFFECT_0 is the bonus percent, for the '
          'tooltip; the server reads EnchantTwilightParagon.h. Not saved, and removed with the enchant aura.',
    raw_overrides=kit_raw(
        'Your Mind Flay and Mind Sear ticks deal extra Shadow and Holy damage.',
        'Your Mind Flay and Mind Sear ticks deal $s1% more damage, as extra Shadow and Holy damage.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(paragon_of_darkness_226683, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

twilight_paragon_226680 = kit.enchant_aura(
    P.SPELL_TWILIGHT_PARAGON_AURA, 'Twilight Paragon', P.TWILIGHT_PARAGON_TEXT, icon=P.ICON_TWILIGHT,
    notes='Classless enchants W2, Twilight Paragon: the slotted enchant aura (hidden, never saved). Its removal takes '
          'Paragon of Light and Paragon of Darkness away (spell_custom_twilight_paragon_aura).',
)
scripted_by(twilight_paragon_226680, 'spell_custom_twilight_paragon_aura')

paragon_engine_226681 = kit.enchant_aura(
    P.SPELL_PARAGON_ENGINE_AURA, 'Twilight Paragon', P.LIGHT_TEXT, icon=P.ICON_TWILIGHT, school=School.HOLY,
    notes='Classless enchants W2, Twilight Paragon: clause 1\'s hidden aura. Its proc row is every direct Holy hit, '
          'family 0; spell_custom_twilight_paragon_engine keeps Smite, Holy Fire and the Penance bolt (a stack '
          'each) and Exorcism (the spend).',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 school Holy, phase HIT (a miss builds and spends nothing). Holy Fire's DoT ticks are periodic and never
# reach it. Penance's bolt 47666 is triggered but carries SPELL_ATTR3_NOT_A_PROC, which lets it through
# (AttributesMask stays 0, so no other triggered spell does). The extra hits suppress the caster's procs.
procs_on(paragon_engine_226681, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_HOLY,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(paragon_engine_226681, 'spell_custom_twilight_paragon_engine')

# Mind Flay's and Mind Sear's damage ticks; second bindings beside the stock ones (spell_pri_mind_sear stays).
scripted_by(P.MIND_FLAY_TICK, 'spell_custom_twilight_paragon_darkness')
scripted_by(P.MIND_SEAR_TICK, 'spell_custom_twilight_paragon_darkness')
