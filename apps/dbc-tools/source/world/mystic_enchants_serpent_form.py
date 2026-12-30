"""
Classless enchants W11, Serpent Form: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Serpent Form (Cat x
Assassination)). Ids, numbers and definitions: `lib/mystic_enchants_w11/serpent_form.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_serpent_form.cpp`.

- 228260: the hidden aura of the slotted enchant.
- 228261: Serpent Form, taught: Cat Form with the look of a serpent (`kit.cat_form`).
- 228262 Poisonous Strikes: the Nature hit of a landed auto attack in the form. Counts as Instant Poison 8680.
- 228263 Serpent Strike, 228264 Puncture, 228265 Serpent Venom, 228266 Venomous Fury, taught (druid tab Feral): Shred
  5221, Rake 1822, Rip 1079 and Ferocious Bite 22568 as Nature. They keep the originals' potency, class bits, bleed
  mechanics, visuals and talent scripts, and need the aura of Serpent Form (CasterAuraSpell) in place of the cat stance.
  Puncture shares Rake's place on the target (spell_group 1392), Serpent Venom Rip's (1306).
- 228267: Venomous Fury on up to 5 others in front, half the hit.
- 228268: what the target's Deadly Poison 2818 had left, when Venomous Fury ends it.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, PowerType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell, spell_group, spell_group_rule
from lib.mystic_enchants_w11 import serpent_form as P

PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x4
PROC_HIT_LANDED = 0x1 | 0x2 | 0x40 | 0x400      # normal, critical, block, absorb: no miss, dodge, parry or immune
MECHANIC_BLEED = 15
DMG_CLASS_MELEE = 2
PREVENTION_PACIFY = 2
RANGE_INDEX_MELEE = 2
RANGE_POISON = 100.0                # Instant Poison's
GCD_CATEGORY, GCD_CAT_MS = 133, 1000
ATTR0_CAT_ABILITY = 262160          # the originals' Attributes
ATTR1_BUILDER, ATTR1_FINISHER = 134218240, 1049088      # Shred's and Rake's, Rip's and Ferocious Bite's
ATTR1_INSTANT_POISON = 136
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR2_SHRED = 0x100000
FAMILY_ROGUE = 8
ROGUE_D0_INSTANT_POISON, ROGUE_D1_POISONS = 0x2000, 0x80000     # Instant Poison 8680's class bits
VISUAL_POISON = 5100                # Instant and Deadly Poison's impact
VISUAL_FEROCIOUS_BITE = 6587        # SpellEffects.cpp finds the bite's extra energy by it
TOOLTIP_RIP_TICKS = 165             # SpellDescriptionVariables: dur (Rip's)
NEEDS_FORM = 'Requires Serpent Form.'

poisonous_strike_228262 = spell(
    id=P.SPELL_POISONOUS_STRIKE, name='Poisonous Strikes', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_POISON,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.STRIKE_AP_POTENCY,
                    sp_potency=P.STRIKE_AP_POTENCY * kit.STRIKE_HIT_SP_SHARE, potency_kind='direct',
                    time_basis_ms=1500, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_POISONOUS_STRIKES,
    notes='Classless enchants W11, Serpent Form: cast by the script of 228260 (triggered) on each landed auto attack '
          'in Serpent Form. 8% attack power and 2% spell power [start]. Counts as Instant Poison 8680 (OriginalOf, '
          'family 8, its class bits, so the poison talents take it), with its own crit roll. ALWAYS_HIT: the swing '
          'landed. A triggered cast rolls no poison (Rogue::PoisonRollAllowed).',
    raw_overrides=kit_raw(
        'Deals {pot1} Nature damage.\n\nCounts as Instant Poison.', instant=True, AttributesEx=ATTR1_INSTANT_POISON,
        AttributesEx3=kit.ATTR3_ALWAYS_HIT, DefenseType=kit.DEFENSE_MAGIC, ProcChance=101, SpellLevel=20,
        SpellClassSet=FAMILY_ROGUE, SpellClassMask_1=ROGUE_D0_INSTANT_POISON, SpellClassMask_2=ROGUE_D1_POISONS,
        SpellVisualID_1=VISUAL_POISON),
)

serpent_form_228260 = kit.enchant_aura(
    P.SPELL_SERPENT_FORM_AURA, 'Serpent Form',
    'Teaches you Serpent Form, and Serpent Strike, Puncture, Serpent Venom and Venomous Fury, which need it. They deal '
    'Nature damage and count as Shred, Rake, Rip and Ferocious Bite. In Serpent Form your auto attacks deal '
    f'{pot_text(poisonous_strike_228262, variant="avg")} extra Nature damage.',
    icon=P.ICON, school=School.NATURE, ProcTypeMask=PROC_FLAG_DONE_MELEE_AUTO_ATTACK, ProcChance=100,
    notes='Classless enchants W11, Serpent Form: the slotted enchant aura. Its proc row sees the landed melee auto '
          'attacks; the script checks the form and the clause.',
)
kit.form_gate(serpent_form_228260)
procs_on(serpent_form_228260, PROC_FLAG_DONE_MELEE_AUTO_ATTACK, hit_mask=PROC_HIT_LANDED, chance=100)
scripted_by(serpent_form_228260, 'spell_custom_serpent_form_enchant')

serpent_form_228261 = kit.cat_form(
    P.SPELL_SERPENT_FORM, 'Serpent Form', kit.NPC_SERPENT_LOOK, icon=P.ICON,
    text='Shapeshift into Serpent Form, increasing melee attack power by $3025s1 plus Agility. Also protects you from '
         'Polymorph effects and frees you from movement impairing effects. All Cat Form abilities can be used in it. '
         f'Your auto attacks deal {pot_text(poisonous_strike_228262, variant="avg")} extra Nature damage.'
         '\n\nCounts as Cat Form.',
    aura_text='Immune to Polymorph effects. Melee attack power increased by $3025s1 plus Agility.',
    notes='Classless enchants W11, Serpent Form: taught while the enchant is on, cast only while its clause is '
          'usable.',
)



def _ability(spell_id: int, name: str, energy: int, effects: list[Effect], *, icon: int, counts_as: str, text: str,
             notes: str, aura_text: str = '', mechanic: int = 0, duration_ms: int | None = None, **raw):
    """A twin of a cat ability, usable only while the aura of Serpent Form is on: Nature, its own energy cost, else the
    original's row (`raw` holds what differs between the four)."""
    ability = spell(
        id=spell_id, name=name, school=School.NATURE, mechanic=mechanic, attributes=ATTR0_CAT_ABILITY, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, power_type=PowerType.ENERGY, mana_cost=energy, mana_cost_pct=0,
        range_yards=5.0, duration_ms=duration_ms, effects=effects, spell_icon_id=icon,
        notes=f'Classless enchants W11, Serpent Form: {notes} No ShapeshiftMask: CasterAuraSpell 228261 grays the '
              'button outside Serpent Form, plain Cat Form too. DO_NOT_RESET_COMBAT_TIMERS.',
        raw_overrides=kit_raw(
            f'{text}\n\n{NEEDS_FORM} Counts as {counts_as}.', aura_text, instant=True, **{
                'AttributesEx2': ATTR2_DO_NOT_RESET_COMBAT_TIMERS, 'CasterAuraSpell': P.SPELL_SERPENT_FORM,
                'DefenseType': DMG_CLASS_MELEE, 'FacingCasterFlags': 1, 'PreventionType': PREVENTION_PACIFY,
                'ProcChance': 101, 'RangeIndex': RANGE_INDEX_MELEE, 'SpellClassSet': kit.FAMILY_DRUID,
                'StartRecoveryCategory': GCD_CATEGORY, 'StartRecoveryTime': GCD_CAT_MS, **raw}),
    )
    scripted_by(ability, 'spell_custom_serpent_form_ability')
    return ability


_ENEMY = dict(implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)

serpent_strike_228263 = _ability(
    P.SPELL_SERPENT_STRIKE, 'Serpent Strike', P.SERPENT_STRIKE_ENERGY, [
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=52.89709, potency_kind='direct', **_ENEMY),
        Effect(type=EffectType.ADD_COMBO_POINTS, **_ENEMY),
    ], icon=P.ICON_SERPENT_STRIKE, counts_as='Shred',
    text='Strike the target with venom, causing {pot1} Nature damage.  Awards $s2 combo $lpoint:points;.  Effects '
         'which increase Bleed damage also increase Serpent Strike damage.',
    notes='Shred 5221 as Nature, with its class bit, visual and scripts.',
    AttributesEx=ATTR1_BUILDER, AttributesEx2=ATTR2_SHRED | ATTR2_DO_NOT_RESET_COMBAT_TIMERS, BaseLevel=20, MaxLevel=80,
    SpellLevel=20, SpellClassMask_1=0x8000, SpellVisualID_1=3950,
)
scripted_by(serpent_strike_228263, 'spell_dru_berserk_combo_points', 'spell_dru_shredding_attacks')

puncture_228264 = _ability(
    P.SPELL_PUNCTURE, 'Puncture', P.PUNCTURE_ENERGY, [
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=12.89836, potency_kind='direct', mechanic=MECHANIC_BLEED,
               **_ENEMY),
        Effect(type=EffectType.APPLY_AURA, ap_potency=4.17107, potency_kind='periodic', mechanic=MECHANIC_BLEED,
               apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=3000, **_ENEMY),
        Effect(type=EffectType.ADD_COMBO_POINTS, **_ENEMY),
    ], icon=P.ICON_PUNCTURE, counts_as='Rake', duration_ms=9000,
    text='Puncture the target, causing {pot1} Nature damage and an additional {pot2.total} Nature damage over $d.  '
         'Awards $s3 combo $lpoint:points;.  A Bleed effect.',
    aura_text='{pot2} Nature damage every $t2 seconds.',
    notes='Rake 1822 as Nature, still a bleed, with its class bit, visual and scripts.',
    AttributesEx=ATTR1_BUILDER, AttributesEx3=8, AttributesEx4=1048576, BaseLevel=24, MaxLevel=80, SpellLevel=24,
    SpellClassMask_1=0x1000, SpellVisualID_1=750,
)
scripted_by(puncture_228264, 'spell_dru_berserk_combo_points', 'spell_dru_rake')

# Rip's own tooltip terms (druid_spells.py): the client has no placeholder for a value per combo point. A lib test keeps
# them equal to Rip's.
_VENOM_LINES = ''.join(
    f'\r\n   {points} point{"s" if points > 1 else ""}: ${{($m1+$b1*{points}+{ap}*$AP)*$<dur>}} damage over $d.'
    for points, ap in enumerate(('0.0135', '0.0222', '0.0309', '0.0396', '0.0483'), start=1))

serpent_venom_228265 = _ability(
    P.SPELL_SERPENT_VENOM, 'Serpent Venom', P.SERPENT_VENOM_ENERGY, [
        Effect(type=EffectType.APPLY_AURA, ap_potency=0.71528, cp_ap_potency=1.3176, potency_kind='periodic',
               mechanic=MECHANIC_BLEED, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=2000, **_ENEMY),
    ], icon=P.ICON_SERPENT_VENOM, counts_as='Rip', mechanic=MECHANIC_BLEED, duration_ms=12000,
    text='Finishing move that causes Nature damage over time.  A Bleed effect.  Damage increases per combo point and '
         f'by your attack power:{_VENOM_LINES}',
    aura_text='Nature damage every $t1 seconds.',
    notes='Rip 1079 as Nature, still a bleed, with its class bits, visual, tooltip variables and scripts.',
    AttributesEx=ATTR1_FINISHER, AttributesEx6=8388608, SpellLevel=20, SpellClassMask_1=0x800000,
    SpellClassMask_3=0x200000, SpellDescriptionVariableID=TOOLTIP_RIP_TICKS, SpellVisualID_1=3941,
)
scripted_by(serpent_venom_228265, 'spell_dru_rip', 'spell_dru_primal_precision')

venomous_fury_228266 = _ability(
    P.SPELL_VENOMOUS_FURY, 'Venomous Fury', P.VENOMOUS_FURY_ENERGY, [
        Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=36.71754, cp_ap_potency=19.34808, cp_base_potency=15.9397,
               potency_kind='direct', **_ENEMY),
    ], icon=P.ICON_VENOMOUS_FURY, counts_as='Ferocious Bite',
    text='Finishing move that causes Nature damage per combo point and consumes up to $s2 extra energy, increasing its '
         'damage by 3% for each extra point of energy consumed.  Damage is increased by your attack power.\r\n   Base '
         'damage: {pot1}\r\n   Plus ${$max(0,30.273+0.0960*$AP)} per combo point\r\n'
         f'Hits up to {P.SPLASH_TARGETS} other enemies in front of you for {P.SPLASH_PCT}% of the damage.  Ends your '
         f'Deadly Poison on the target to deal {P.BURST_PCT}% of its remaining damage at once.',
    notes='Ferocious Bite 22568 as Nature, with its class bit, scripts and visual (the extra energy is keyed on it). '
          'spell_custom_serpent_form_fury adds the hits in front (228267) and the Deadly Poison burst (228268).',
    AttributesEx=ATTR1_FINISHER, BaseLevel=32, MaxLevel=80, SpellLevel=32, SpellClassMask_1=0x800000,
    EffectBasePoints_2=29, EffectDieSides_2=1, EffectBonusMultiplier_1=0.0, EffectChainAmplitude_1=3.0,
    SpellVisualID_1=VISUAL_FEROCIOUS_BITE,
)
scripted_by(venomous_fury_228266, 'spell_dru_ferocious_bite', 'spell_dru_primal_precision',
            'spell_custom_serpent_form_fury')


def _fury_hit(spell_id: int, name: str, icon: int, excluded: str, text: str, notes: str, **raw):
    """A hit Venomous Fury's script casts with its damage in effect 1's value."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0, potency_excluded=excluded,
                        **_ENEMY)],
        spell_icon_id=icon, notes=f'Classless enchants W11, Serpent Form: {notes}',
        raw_overrides=kit_raw(text, instant=True, ProcChance=101, SpellVisualID_1=VISUAL_POISON, **raw),
    )


venomous_fury_splash_228267 = _fury_hit(
    P.SPELL_VENOMOUS_FURY_SPLASH, 'Venomous Fury', P.ICON_VENOMOUS_FURY,
    'percent-of-other-damage: the script sets the hit to a share of the Venomous Fury hit that sent it.',
    'Deals Nature damage equal to half of the Venomous Fury that sent it.',
    'half of a landed Venomous Fury (after the caster\'s bonuses, before the crit, without the main target\'s taken '
    'modifiers) on up to 5 others in front. Melee class: each target rolls its own hit and crit, and '
    'spell_custom_serpent_form_splash applies its taken modifiers. Family 0, no class bit, suppresses the caster\'s '
    'procs, spends no combo points.',
    AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
    DefenseType=DMG_CLASS_MELEE,
)
scripted_by(venomous_fury_splash_228267, 'spell_custom_serpent_form_splash')

venomous_fury_burst_228268 = _fury_hit(
    P.SPELL_VENOMOUS_FURY_BURST, 'Deadly Poison', P.ICON_POISONOUS_STRIKES,
    'percent-of-other-damage: the script sets the hit to what the Deadly Poison had left to deal.',
    'Deals the remaining damage of your Deadly Poison at once.',
    'the ticks the player\'s own Deadly Poison 2818 still had on the target of a landed Venomous Fury, which ends it. '
    'The passed amount holds the caster\'s bonuses already; spell_custom_serpent_form_burst applies the '
    'target\'s taken modifiers and the rogue\'s health clause (Executioner) once, as a tick. '
    'Always hits, never crits, family 0, suppresses the caster\'s procs: no poison roll.',
    AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT | kit.ATTR2_CANT_CRIT,
    AttributesEx3=kit.ATTR3_ALWAYS_HIT | kit.ATTR3_SUPPRESS_CASTER_PROCS | kit.ATTR3_IGNORE_CASTER_MODIFIERS,
    DefenseType=kit.DEFENSE_MAGIC,
)
scripted_by(venomous_fury_burst_228268, 'spell_custom_serpent_form_burst')

# One place on the target from the same caster, the newest wins. Rip's group and its rule are the druid's
# (druid_talents.py).
spell_group(P.GROUP_RIP, serpent_venom_228265)
spell_group(P.GROUP_RAKE, P.RAKE, puncture_228264)
spell_group_rule(P.GROUP_RAKE, stack_rule=2, description='Rake and its twins (Puncture): one per caster')

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_DRUID_FERAL)
