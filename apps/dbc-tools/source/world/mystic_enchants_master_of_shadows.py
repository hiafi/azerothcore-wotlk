"""
Classless enchants W4, Master of Shadows: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Master of Shadows). Ids,
numbers and definitions: `lib/mystic_enchants_w4/master_of_shadows.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_master_of_shadows.cpp`.

- 227030: the hidden aura of the slotted enchant. Its removal takes 227032 and 227033 away.
- 227031 Shadow Strike: clause 1's Shadow hit, 25% attack power plus 6.25% spell power (decision 2) [start]. A third
  binding on Sinister Strike 1752 and Eviscerate 2098 (AfterHit, a landed hit on an enemy) and an AuraScript on Garrote
  703 and Rupture 1943 (a new application only, never a refresh or a tick) cast it. Effect 2's value is the Sinister
  Strike damage modifiers as a percent (read in C++ through `Player::ApplySpellMod(1752, SPELLMOD_DAMAGE)`, never with
  Sinister Strike's class bit d0 0x2, which would also spend Blindside 203831 and the Glyph), effect 3's whether the
  trigger crit; its script sets its crit to that and multiplies the hit. Family 0 and no class bit: no rogue or warlock
  talent, Blade Flurry or Executioner reads it. Always hits; suppresses the caster's procs.
- 227032 Apprentice of Shadows: clause 2's visible stacks, 5, 20 sec, one per Sinister Strike crit.
- 227033 Master of Shadows: clause 2's buff, 12 sec, +10% Shadow damage done and +5% Shadow spell crit. A non-triggered
  Eviscerate or Rupture that lands at 5 Apprentice stacks spends them for it (fresh).

Twins: a spell that counts as Sinister Strike or Eviscerate (`MysticEnchants::OriginalOf`) is bound to
spell_custom_master_of_shadows_hit too; the script tells the two apart by OriginalOf.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w4 import master_of_shadows as P

SCHOOL_MASK_SHADOW = 0x20
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0             # script-cast on the unit the trigger hit: a spell without a range gets none
ATTR3_ALWAYS_HIT = 0x00040000   # the trigger already landed
DEFENSE_MAGIC = 1

VISUAL_MIND_BLAST = 3057        # Mind Blast 8092's: a Shadow strike on the target, no missile

shadow_strike_227031 = spell(
    id=P.SPELL_SHADOW_STRIKE, name='Shadow Strike', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.SHADOW_STRIKE_AP_POTENCY,
               sp_potency=P.SHADOW_STRIKE_SP_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        # The Sinister Strike damage modifiers, a percent (100: none; 0, not passed, also counts as 100).
        Effect(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        # 1 when the trigger crit, else 0.
        Effect(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_SHADOW_STRIKE,
    notes='Classless enchants W4, Master of Shadows: the Shadow hit a Sinister Strike or Eviscerate hit, or a new '
          'Garrote or Rupture, adds. 25% attack power plus 6.25% spell power [start]. Its script sets its crit to the '
          'trigger\'s (effect 3\'s value) and multiplies it by the Sinister Strike damage modifiers (effect 2\'s '
          'value, a percent). Family 0, no class bit; always hits; suppresses the caster\'s procs.',
    raw_overrides=kit_raw(
        'Deals {pot1} Shadow damage.', instant=True, AttributesEx3=ATTR3_ALWAYS_HIT | kit.ATTR3_SUPPRESS_CASTER_PROCS,
        DefenseType=DEFENSE_MAGIC, ProcChance=101, SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_MIND_BLAST),
)
scripted_by(shadow_strike_227031, 'spell_custom_shadow_strike')

apprentice_of_shadows_227032 = spell(
    id=P.SPELL_APPRENTICE_OF_SHADOWS, name='Apprentice of Shadows', school=School.SHADOW, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.APPRENTICE_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)],
    spell_icon_id=P.ICON_APPRENTICE,
    notes='Classless enchants W4, Master of Shadows: one stack per Sinister Strike crit (clause 2), up to 5, 20 sec. '
          'A non-triggered Eviscerate or Rupture that lands at 5 spends them for 227033. A dummy; never saved, gone on '
          'death and with the enchant aura.',
    raw_overrides=kit_raw(
        f'At {P.APPRENTICE_MAX_STACKS} stacks, your next Eviscerate or Rupture grants Master of Shadows.',
        f'At {P.APPRENTICE_MAX_STACKS} stacks, your next Eviscerate or Rupture grants Master of Shadows.',
        instant=True, CumulativeAura=P.APPRENTICE_MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(apprentice_of_shadows_227032, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

master_of_shadows_227033 = spell(
    id=P.SPELL_MASTER_OF_SHADOWS_BUFF, name='Master of Shadows', school=School.SHADOW, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.MASTER_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, P.MASTER_DAMAGE_PCT, misc_value=SCHOOL_MASK_SHADOW),
             kit.self_aura(AuraType.MOD_SPELL_CRIT_CHANCE_SCHOOL, P.MASTER_CRIT_PCT, misc_value=SCHOOL_MASK_SHADOW)],
    spell_icon_id=P.ICON_MASTER,
    notes='Classless enchants W4, Master of Shadows: the buff 5 Apprentice of Shadows stacks are spent for. +10% '
          'Shadow damage done, +5% Shadow spell critical strike chance, 12 sec [start]. Granted fresh (the old one '
          'removed first); never saved, gone on death and with the enchant aura.',
    raw_overrides=kit_raw(
        'Shadow damage increased by $s1% and the critical strike chance of Shadow spells by $s2%.',
        'Shadow damage increased by $s1% and the critical strike chance of Shadow spells by $s2%.',
        instant=True, AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(master_of_shadows_227033, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

master_of_shadows_227030 = kit.enchant_aura(
    P.SPELL_MASTER_OF_SHADOWS_AURA, 'Master of Shadows',
    'Your Sinister Strike and Eviscerate hits, and each new Garrote or Rupture, also deal '
    f'{pot_text(shadow_strike_227031, variant="avg")} Shadow damage, a critical strike when the hit was one. '
    f'Sinister Strike critical strikes grant Apprentice of Shadows, up to {P.APPRENTICE_MAX_STACKS} times; an '
    f'Eviscerate or Rupture at {P.APPRENTICE_MAX_STACKS} spends them for Master of Shadows: '
    f'${P.SPELL_MASTER_OF_SHADOWS_BUFF}s1% more Shadow damage and ${P.SPELL_MASTER_OF_SHADOWS_BUFF}s2% Shadow spell '
    f'critical strike chance for {P.MASTER_DURATION_S} sec.',
    icon=P.ICON_ENCHANT,
    notes='Classless enchants W4, Master of Shadows: the slotted enchant aura (hidden, never saved). Its removal takes '
          'Apprentice of Shadows and Master of Shadows away.',
)
scripted_by(master_of_shadows_227030, 'spell_custom_master_of_shadows_enchant')

# Third bindings beside the stock scripts (spell_rog_sinister_strike_blindside, spell_rog_sinister_strike_combat,
# spell_rog_eviscerate_combat, spell_rog_eviscerate_subtlety, spell_rog_garrote_cut_throat, spell_rog_rupture,
# spell_rog_rupture_carnage, spell_rog_rupture_finality stay).
scripted_by(P.SINISTER_STRIKE, 'spell_custom_master_of_shadows_hit')
scripted_by(P.EVISCERATE, 'spell_custom_master_of_shadows_hit')
scripted_by(P.RUPTURE, 'spell_custom_master_of_shadows_rupture')
scripted_by(P.GARROTE, 'spell_custom_master_of_shadows_bleed')
scripted_by(P.RUPTURE, 'spell_custom_master_of_shadows_bleed')
