"""
Classless enchants W2, Endless Agony: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 5, Endless Agony). Ids, numbers and definitions: `lib/mystic_enchants_w2/endless_agony.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_endless_agony.cpp`.

- 226720: the hidden aura of the slotted enchant.
- 226721 Endless Agony: the stacks on the target, one debuff per caster, added by each of the caster's Mind Flay ticks
  (a second script on the tick 58381). Each stack is 5% more damage taken from the caster's Bane of Agony and Bane of
  Doom: one `// Custom:` line in `Unit::SpellDamageBonusTaken` (EnchantEndlessAgony.h), which every bane tick reads
  live.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w2 import endless_agony as P

ATTR3_DOT_STACKING_RULE = 0x80  # one debuff per caster (this fork's value)
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0             # script-applied on a unit: a spell without a range gets almost none

endless_agony_226720 = kit.enchant_aura(
    P.SPELL_ENDLESS_AGONY_AURA, 'Endless Agony', P.ENDLESS_AGONY_TEXT, icon=P.ICON_ENDLESS_AGONY,
    notes='Classless enchants W2, Endless Agony: the slotted enchant aura (hidden, never saved).',
)

endless_agony_stack_226721 = spell(
    id=P.SPELL_ENDLESS_AGONY_STACK, name='Endless Agony', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    duration_ms=P.STACK_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, base_points=P.BANE_TAKEN_PCT_PER_STACK - 1,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.DUMMY)],
    spell_icon_id=P.ICON_STACK,
    notes='Classless enchants W2, Endless Agony: per-caster stacks on the target, one per Mind Flay tick of the '
          'caster (spell_custom_endless_agony_builder on 58381). Each stack is 5% more damage taken from the '
          'caster\'s Bane of Agony and Bane of Doom (EndlessAgony::ApplyBaneTaken, one line in '
          'Unit::SpellDamageBonusTaken). EFFECT_0 is the percent per stack, for the tooltip; the server reads '
          'EnchantEndlessAgony.h.',
    raw_overrides=kit_raw(
        'Makes the enemy take more damage from your banes.',
        'Takes $s1% more damage from the caster\'s Bane of Agony and Bane of Doom per stack.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=ATTR3_DOT_STACKING_RULE, CumulativeAura=P.MAX_STACKS,
        DefenseType=1, ProcChance=101),
)
custom_attr(endless_agony_stack_226721, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

# Mind Flay's damage tick; a second binding (58381 has no script of its own, and Twilight Paragon adds another).
scripted_by(P.MIND_FLAY_TICK, 'spell_custom_endless_agony_builder')
