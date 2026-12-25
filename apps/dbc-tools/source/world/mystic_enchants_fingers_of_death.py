"""
Classless enchants W1, Fingers of Death: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Fingers of Death). Ids, numbers and
definitions: `lib/mystic_enchants_w1/fingers_of_death.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_fingers_of_death.cpp`.

- 226480: the hidden aura of the slotted enchant. Its removal takes 226481 and 226483 away.
- 226481 Fingers of Death: the visible charges (stacks, 2, 15 sec). Set to 2 whenever Fingers of Frost 74396 is gained
  or refreshed, and when the talent's 44544 refreshes 74396 by hand (spell_custom_fingers_of_death_grant on both).
- 226482 Shadow Lance: 50% Shadow at Ice Lance's target, one per charge spent. Family 0.
- 226483 Hungering Touch: the visible Vampiric Touch bonus, 25% per stack up to 2 (SPELLMOD_DOT on Vampiric Touch's
  own class bit); the next Vampiric Touch takes it whole and removes it.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w1 import fingers_of_death as P

FAMILY_PRIEST = 6
VAMPIRIC_TOUCH_MASK = 0x400         # SpellClassMask_2 (dword 1): only Vampiric Touch 34914 holds it
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0                 # script-cast on a unit: a spell without a range gets almost none
SPELL_LEVEL_ICE_LANCE = 15          # Ice Lance's

VISUAL_SHADOW_LANCE = 15182         # Shadow Lance 71405: a shadow bolt missile with no ribbon
SHADOW_LANCE_SPEED = 24.0           # 71405's

shadow_lance_226482 = spell(
    id=P.SPELL_SHADOW_LANCE, name='Shadow Lance', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.SHADOW_LANCE_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_SHADOW_LANCE,
    notes='Classless enchants W1, Fingers of Death: launched at Ice Lance\'s target for each charge an Ice Lance '
          'spends (spell_custom_fingers_of_death_ice_lance). Class set 0: no Mage modifier, Fingers of Frost charge '
          'or Ice Lance bonus reaches it. Never icon 186 (Ice Lance\'s triple damage is keyed on it).',
    raw_overrides=kit_raw(
        'Launches a Shadow Lance at the enemy, dealing {pot1} Shadow damage.', instant=True, DefenseType=1,
        ProcChance=101, Speed=SHADOW_LANCE_SPEED, SpellLevel=SPELL_LEVEL_ICE_LANCE,
        SpellVisualID_1=VISUAL_SHADOW_LANCE),
)

fingers_of_death_charges_226481 = spell(
    id=P.SPELL_FINGERS_OF_DEATH_CHARGES, name='Fingers of Death', school=School.SHADOW, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.CHARGE_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=P.ICON_CHARGES,
    notes='Classless enchants W1, Fingers of Death: the charges (stacks). The script sets them to 2 and refreshes the '
          'duration whenever Fingers of Frost is gained; each Ice Lance takes one. Not saved, and removed with the '
          'enchant aura.',
    raw_overrides=kit_raw(
        'Ice Lance also launches a Shadow Lance.',
        f'Your Ice Lance spends a charge to launch a Shadow Lance for {pot_text(shadow_lance_226482)} Shadow damage.',
        instant=True, CumulativeAura=P.GRANTED_CHARGES, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(fingers_of_death_charges_226481, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

hungering_touch_226483 = spell(
    id=P.SPELL_HUNGERING_TOUCH, name='Hungering Touch', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.TOUCH_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, P.TOUCH_BONUS_PCT, misc_value=int(SpellModOp.DOT))],
    spell_icon_id=P.ICON_TOUCH,
    notes='Classless enchants W1, Fingers of Death: each Shadow Lance adds a stack, up to 2. SPELLMOD_DOT +25% per '
          'stack on Vampiric Touch (family 6, EffectSpellClassMaskB_1 0x400, held by 34914 alone). The modifier is '
          'read when the damage over time is applied, so the whole Vampiric Touch keeps it; '
          'spell_custom_fingers_of_death_vampiric_touch removes the buff after that cast. Not saved.',
    raw_overrides=kit_raw(
        'Your next Vampiric Touch deals more damage.',
        'Your next Vampiric Touch deals $s1% more damage for each stack.', instant=True,
        CumulativeAura=P.TOUCH_MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellClassSet=FAMILY_PRIEST,
        EffectSpellClassMaskB_1=VAMPIRIC_TOUCH_MASK),
)
custom_attr(hungering_touch_226483, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

fingers_of_death_226480 = kit.enchant_aura(
    P.SPELL_FINGERS_OF_DEATH_AURA, 'Fingers of Death',
    f'Gaining Fingers of Frost also grants {P.GRANTED_CHARGES} charges of Fingers of Death for '
    f'${P.SPELL_FINGERS_OF_DEATH_CHARGES}d. Each Ice Lance spends one to launch a Shadow Lance at its target for '
    f'{pot_text(shadow_lance_226482)} Shadow damage, and makes your next Vampiric Touch deal {P.TOUCH_BONUS_PCT}% more '
    f'damage, stacking up to {P.TOUCH_MAX_STACKS} times. Your Fingers of Frost charges are not changed by it.',
    icon=P.ICON_CHARGES,
    notes='Classless enchants W1, Fingers of Death: the slotted enchant aura (hidden, never saved). Its removal takes '
          'the charges and Hungering Touch away (spell_custom_fingers_of_death_aura).',
)
scripted_by(fingers_of_death_226480, 'spell_custom_fingers_of_death_aura')

# Fingers of Frost keeps its own script (spell_mage_fingers_of_frost on 74396); these are second bindings.
scripted_by(P.FINGERS_OF_FROST_CHARGES, 'spell_custom_fingers_of_death_grant')
scripted_by(P.FINGERS_OF_FROST_AURASTATE, 'spell_custom_fingers_of_death_grant_talent')
scripted_by(P.ICE_LANCE, 'spell_custom_fingers_of_death_ice_lance')
scripted_by(P.VAMPIRIC_TOUCH, 'spell_custom_fingers_of_death_vampiric_touch')
