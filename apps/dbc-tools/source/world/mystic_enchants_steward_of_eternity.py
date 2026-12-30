"""
Classless enchants W10, Steward of Eternity: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Steward of Eternity (Discipline x
Arcane Missiles)). Ids, numbers and definitions: `lib/mystic_enchants_w10/steward_of_eternity.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_steward_of_eternity.cpp`.

- 228240: the hidden aura of the slotted enchant. Its `spell_proc` row is Align's heal, which rolls the Missile Barrage
  talent (as Arugal's 226323): the talent's own row lists mage damage spells only.
- 228241 Align (taught, counts as Flash Heal 2061): its frame, family bit, potency and cost, with a 1.8 sec cast, bound
  to its four talent scripts. The mark is a spell of its own, so no duration modifier of Flash Heal's bit reaches it.
- 228242 Aligned: the mark, one per caster.
- 228243 Time-bind (taught, counts as Renew 139): a DUMMY with Renew's bit and the potency of the payout's healing
  power part, so Renew's talents reach that part, its cost and its cast. The bond and the heal over time are family 0:
  Glyph of Renew would halve them.
- 228244 Time-bound: the bond, one ally at a time (AttributesEx5 0x20). EFFECT_0 holds the damage taken.
- 228245 Time-bind: the payout over time (`kit.ally_hot`).
- 228246 Synchronize (taught, counts as Arcane Missiles 5143): a channel on the caster with its bit, so Missile
  Barrage, Clearcasting and its talents reach it. The ticks are a PERIODIC_DUMMY.
- 228247 Synchronize: the heal of one ally on one tick. Family 3 with Arcane Missile's bit (7268).
- 228248, 228249: its two charges and their recharge timer (`kit.charges`, `kit.recharge`).
- 228250 Temporal Distortion, 228251 Eternity, 228252 Eternity: the stacks, the buff, the heal of one ally in one wave.

Both heals (228247, 228252) can crit and are NOT_A_PROC as Penance's bolt, so Divine Aegis sees them though they are
triggered. Their second effect carries a percent the script reads. The same attribute would let them spend Borrowed
Time, whose row takes any positive magic cast: spell_custom_steward_borrowed_time refuses them there.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w10 import steward_of_eternity as P

FAMILY_MAGE, FAMILY_PRIEST = 3, 6
FLASH_HEAL_D0 = 0x00000800
RENEW_D0, RENEW_D2 = 0x00000040, 0x00000400
ARCANE_MISSILES_D0 = 0x00000800
ARCANE_MISSILE_D0 = 0x00200000
POWER_ENERGY = 3
GCD_CATEGORY, GCD_MS = 133, 1500

# Flash Heal's and Renew's frame: castable out of forms, never in Shadowform.
ATTR0_NOT_SHAPESHIFTED = 0x10000
ATTR2_ALLOW_WHILE_NOT_SHAPESHIFTED = 0x80000
SHAPESHIFT_NONE, SHAPESHIFT_SHADOW = 0x80000000, 0x8000000

ATTR1_CHANNELED = 0x40                  # Evocation's, a channel on the caster
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_DOT_STACKING_RULE = 0x80          # one per caster
ATTR3_NOT_A_PROC = 0x200
ATTR5_SINGLE_TARGET = 0x20
ATTR5_HASTE_AFFECTS_PERIODIC = 0x2000
CHANNEL_INTERRUPT_FLAGS = 31756         # Arcane Missiles'

ATTR0_CU_POSITIVE_EFF0 = 0x02000000

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x4000
PROC_SPELL_PHASE_HIT = 0x2

VISUAL_FLASH_HEAL = 3077
VISUAL_RENEW = 280
VISUAL_PRESENCE_OF_MIND = 4600          # an arcane flash on the unit
VISUAL_EVOCATION = 2756                 # arcane hands while channeling


def _ally_mark(spell_id: int, name: str, duration_s: int, text: str, aura_text: str, icon: int, notes: str, **raw):
    """A visible DUMMY aura on an ally, one per caster, that nothing modifies, dispels or saves."""
    mark = spell(
        id=spell_id, name=name, school=School.ARCANE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY, duration_ms=duration_s * 1000,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                              AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS | ATTR3_DOT_STACKING_RULE, **raw),
    )
    custom_attr(mark, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    kit.ally_mark(mark)
    return mark


def _shared_heal(spell_id: int, name: str, potency: float, text: str, icon: int, notes: str, **raw):
    """One ally's heal of a tick or a wave. EFFECT_1 is a carrier: the percent of the heal (0, not passed: 100)."""
    heal = spell(
        id=spell_id, name=name, school=School.ARCANE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
        effects=[
            Effect(type=EffectType.HEAL, sp_potency=potency, potency_kind='heal',
                   implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY),
            Effect(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY),
        ],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, instant=True, **{
            'AttributesEx2': kit.ATTR2_IGNORE_LINE_OF_SIGHT, 'AttributesEx3': ATTR3_NOT_A_PROC,
            'BaseLevel': P.SPELL_LEVEL, 'SpellLevel': P.SPELL_LEVEL, 'DefenseType': kit.DEFENSE_MAGIC,
            'PreventionType': 1, 'ProcChance': 101, 'SpellVisualID_1': VISUAL_RENEW, **raw}),
    )
    scripted_by(heal, 'spell_custom_steward_heal')
    return heal


# --------------------------------------------------------------------------- Align

aligned_228242 = _ally_mark(
    P.SPELL_ALIGNED, 'Aligned', P.ALIGNED_DURATION_S, 'Aligned with the caster.',
    'Healed by the caster\'s Synchronize.', P.ICON_ALIGN,
    'Classless enchants W10, Steward of Eternity: the mark of Align 228241, 8 sec, one per caster. Synchronize 228246 '
    'heals it and holds its time. Goes with the enchant aura.',
)

align_228241 = spell(
    id=P.SPELL_ALIGN, name='Align', school=School.ARCANE, attributes=ATTR0_NOT_SHAPESHIFTED,
    cast_time_ms=P.ALIGN_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=P.ALIGN_MANA_PCT, range_yards=float(P.RANGE_YARDS),
    effects=[Effect(type=EffectType.HEAL, sp_potency=P.ALIGN_POTENCY, potency_kind='heal',
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=P.ICON_ALIGN,
    notes='Classless enchants W10, Steward of Eternity: taught while the enchant is on. Flash Heal 2061 (counts as it: '
          'OriginalOf) with the same family, class bit, cost, potency and forms; a lib test keeps them equal. The '
          'potency is per 1.5 sec, so the 1.8 sec cast heals for 20% more. Bound to Flash Heal\'s four talent scripts '
          '(Surge of Light, Improved Flash Heal, Holy Concentration, Holy Word).',
    raw_overrides=kit_raw(
        f'Heals a friendly target for {{pot1}} and leaves it Aligned for ${P.SPELL_ALIGNED}d.\n\nDrains '
        f'{P.ALIGN_ENERGY} energy, or what is left if you have less, and adds a stack of Temporal Distortion, or 2 if '
        'the target is your Time-bound ally. Can trigger Missile Barrage.\n\nCounts as Flash Heal.',
        AttributesEx2=ATTR2_ALLOW_WHILE_NOT_SHAPESHIFTED | ATTR2_DO_NOT_RESET_COMBAT_TIMERS, BaseLevel=P.SPELL_LEVEL,
        SpellLevel=P.SPELL_LEVEL, DefenseType=kit.DEFENSE_MAGIC, InterruptFlags=15, PreventionType=1, ProcChance=101,
        ShapeshiftMask=SHAPESHIFT_NONE, ShapeshiftExclude=SHAPESHIFT_SHADOW, SpellClassSet=FAMILY_PRIEST,
        SpellClassMask_1=FLASH_HEAL_D0, SpellPriority=50, SpellVisualID_1=VISUAL_FLASH_HEAL,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(align_228241, 'spell_custom_steward_align', 'spell_pri_surge_of_light_consume',
            'spell_pri_improved_flash_heal_capstone', 'spell_pri_holy_concentration_extend',
            'spell_pri_holy_word_engine')

# --------------------------------------------------------------------------- Time-bind

time_bound_228244 = _ally_mark(
    P.SPELL_TIME_BOUND, 'Time-bound', P.TIME_BIND_DURATION_S, 'Bound to the caster.',
    'Damage taken is recorded. When the bond ends, part of it is healed.', P.ICON_TIME_BIND,
    'Classless enchants W10, Steward of Eternity: the bond of Time-bind 228243, 6 sec, one ally at a time. EFFECT_0 '
    'holds the damage taken after absorbs. Its end by time, or by a new Time-bind, pays 228245; death pays nothing.',
    AttributesEx5=ATTR5_SINGLE_TARGET, SpellVisualID_1=VISUAL_PRESENCE_OF_MIND,
)

scripted_by(time_bound_228244, 'spell_custom_steward_time_bound')

time_bind_hot_228245 = kit.ally_hot(
    P.SPELL_TIME_BIND_HOT, 'Time-bind', f'Heals an ally over {P.TIME_BIND_HOT_S} sec.',
    duration_ms=P.TIME_BIND_HOT_S * 1000, tick_ms=P.TIME_BIND_HOT_TICK_S * 1000, aura_text='Healed every $t1 sec.',
    school=School.ARCANE, icon=P.ICON_TIME_BIND, visual=VISUAL_RENEW,
    notes='Classless enchants W10, Steward of Eternity: what a Time-bind bond pays, 30% of the damage taken and the '
          'healing power part of 228243. A mark, so that the enchant\'s end finds it.',
)
kit.ally_mark(time_bind_hot_228245)

time_bind_228243 = spell(
    id=P.SPELL_TIME_BIND, name='Time-bind', school=School.ARCANE, attributes=ATTR0_NOT_SHAPESHIFTED, cast_time_ms=0,
    cooldown_ms=P.TIME_BIND_COOLDOWN_S * 1000, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.TIME_BIND_MANA_PCT,
    range_yards=float(P.RANGE_YARDS),
    effects=[Effect(type=EffectType.DUMMY, sp_potency=P.TIME_BIND_POTENCY, potency_kind='heal',
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=P.ICON_TIME_BIND,
    notes='Classless enchants W10, Steward of Eternity: taught while the enchant is on. Counts as Renew 139 '
          '(OriginalOf), with its family and class bits for its talents. EFFECT_0 heals nothing: it holds the potency '
          'the payout reads through this spell\'s modifiers. The script casts the bond.',
    raw_overrides=kit_raw(
        f'Binds a friendly target to you for ${P.SPELL_TIME_BOUND}d. When the bond ends, the target is healed over '
        f'${P.SPELL_TIME_BIND_HOT}d for {{pot1}} plus {P.TIME_BIND_STORE_PCT}% of the damage it took. Only one ally '
        'can be Time-bound; a new Time-bind ends the old bond and pays it.\n\nDrains '
        f'{P.TIME_BIND_ENERGY} energy, or what is left if you have less, and adds a stack of Temporal Distortion.\n\n'
        'Counts as Renew.',
        instant=True, AttributesEx2=ATTR2_ALLOW_WHILE_NOT_SHAPESHIFTED | ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        BaseLevel=P.SPELL_LEVEL, SpellLevel=P.SPELL_LEVEL, DefenseType=kit.DEFENSE_MAGIC, InterruptFlags=8,
        PreventionType=1, ProcChance=101, ShapeshiftMask=SHAPESHIFT_NONE, ShapeshiftExclude=SHAPESHIFT_SHADOW,
        SpellClassSet=FAMILY_PRIEST, SpellClassMask_1=RENEW_D0, SpellClassMask_3=RENEW_D2, SpellPriority=50,
        SpellVisualID_1=VISUAL_PRESENCE_OF_MIND, StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(time_bind_228243, 'spell_custom_steward_time_bind', 'spell_pri_renew_cast', 'spell_pri_holy_word_engine',
            'spell_custom_atonement_grace')

# --------------------------------------------------------------------------- Synchronize

synchronize_heal_228247 = _shared_heal(
    P.SPELL_SYNCHRONIZE_HEAL, 'Synchronize', P.SYNC_POTENCY, 'Heals an ally for {pot1}.', P.ICON_SYNCHRONIZE,
    'Classless enchants W10, Steward of Eternity: the heal of one marked ally on one tick of Synchronize 228246, 40% '
    'spell power [start]. Family 3 with Arcane Missile\'s bit, so its talents reach it.',
    SpellClassSet=FAMILY_MAGE, SpellClassMask_1=ARCANE_MISSILE_D0,
)

synchronize_charges_228248 = kit.charges(
    P.SPELL_SYNCHRONIZE_CHARGES, 'Synchronize', 'Synchronize can be used.', maximum=P.SYNC_CHARGES,
    icon=P.ICON_SYNCHRONIZE,
    notes='Classless enchants W10, Steward of Eternity: the charges of Synchronize 228246 (its CasterAuraSpell).',
)
synchronize_recharge_228249 = kit.recharge(
    P.SPELL_SYNCHRONIZE_RECHARGE, 'Synchronize Recharge', 'Synchronize regains a charge when this ends.',
    charges_spell=P.SPELL_SYNCHRONIZE_CHARGES, duration_ms=P.SYNC_RECHARGE_S * 1000, icon=P.ICON_SYNCHRONIZE,
    notes='Classless enchants W10, Steward of Eternity: the recharge timer of 228248.',
)

synchronize_228246 = spell(
    id=P.SPELL_SYNCHRONIZE, name='Synchronize', school=School.ARCANE, attributes=ATTR0_NOT_SHAPESHIFTED,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.SYNC_MANA_PCT,
    range_yards=RANGE_SELF, duration_ms=P.SYNC_CHANNEL_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=kit.TARGET_UNIT_CASTER,
                    apply_aura=AuraType.PERIODIC_DUMMY, amplitude=P.SYNC_TICK_S * 1000)],
    spell_icon_id=P.ICON_SYNCHRONIZE,
    notes='Classless enchants W10, Steward of Eternity: taught while the enchant is on. Counts as Arcane Missiles 5143 '
          '(OriginalOf) with its family and class bit, a channel on the caster (Evocation\'s shape) that haste '
          'shortens. Needs a charge (CasterAuraSpell). Its script spends the charge, Missile Barrage and Arcane '
          'Potency: their own rows never see a heal. spell_custom_arcane_thunder_seer_channel spends Thunder Seer, '
          'which cuts every channel that counts as Arcane Missiles.',
    raw_overrides=kit_raw(
        f'Every $t1 sec for $d, heals each of your Aligned and Time-bound allies within {P.SYNC_RANGE_YARDS} yds for '
        f'{pot_text(synchronize_heal_228247)}. More than {P.SYNC_FULL_ALLIES} allies share the total. Aligned does '
        f'not run down while you channel.\n\nDrains {P.SYNC_ENERGY} energy, or what is left if you have less, and '
        f'adds a stack of Temporal Distortion. {P.SYNC_CHARGES} charges, {P.SYNC_RECHARGE_S} sec recharge.\n\nCounts '
        'as Arcane Missiles.',
        instant=True, AttributesEx=ATTR1_CHANNELED, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx5=ATTR5_HASTE_AFFECTS_PERIODIC, BaseLevel=P.SPELL_LEVEL, SpellLevel=P.SPELL_LEVEL, MaxLevel=80,
        CasterAuraSpell=P.SPELL_SYNCHRONIZE_CHARGES, ChannelInterruptFlags=CHANNEL_INTERRUPT_FLAGS, InterruptFlags=15,
        PreventionType=1, ProcChance=101, SpellClassSet=FAMILY_MAGE, SpellClassMask_1=ARCANE_MISSILES_D0,
        SpellPriority=50, SpellVisualID_1=VISUAL_EVOCATION, StartRecoveryCategory=GCD_CATEGORY,
        StartRecoveryTime=GCD_MS),
)
scripted_by(synchronize_228246, 'spell_custom_steward_synchronize', 'spell_custom_arcane_thunder_seer_channel')

# --------------------------------------------------------------------------- Temporal Distortion and Eternity

temporal_distortion_228250 = spell(
    id=P.SPELL_TEMPORAL_DISTORTION, name='Temporal Distortion', school=School.ARCANE,
    attributes=kit.ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.DISTORTION_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.MOD_POWER_REGEN_PERCENT, -P.DISTORTION_REGEN_PCT, misc_value=POWER_ENERGY)],
    spell_icon_id=P.ICON_DISTORTION,
    notes='Classless enchants W10, Steward of Eternity: -20% energy regeneration per stack, up to 20, 30 sec. The '
          'stacks add, so the regeneration is 0 at 5 and negative above (ruling 15 B). At 0 energy the player update '
          'spends it for Eternity 228251; its own end gives nothing. A buff, not a debuff: an immunity must not take '
          'it. No cancel: it would drop the brake.',
    raw_overrides=kit_raw(
        f'Lowers energy regeneration by {P.DISTORTION_REGEN_PCT}% per stack.',
        f'Each stack lowers your energy regeneration by {P.DISTORTION_REGEN_PCT}%: at 5 stacks it stops, and from 6 '
        'your energy drains by itself.\n\nReaching 0 energy spends all stacks and releases Eternity.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
        CumulativeAura=P.DISTORTION_MAX),
)
custom_attr(temporal_distortion_228250, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED | ATTR0_CU_POSITIVE_EFF0)

eternity_wave_228252 = _shared_heal(
    P.SPELL_ETERNITY_WAVE, 'Eternity', P.ETERNITY_POTENCY, 'Heals an ally for {pot1}.', P.ICON_ETERNITY,
    'Classless enchants W10, Steward of Eternity: the heal of one ally in one wave of Eternity 228251, 40% spell power '
    '[start], 25% more per stack spent. More than 5 allies share the total (user ruling 2026-12-29).',
)

eternity_228251 = spell(
    id=P.SPELL_ETERNITY, name='Eternity', school=School.ARCANE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.ETERNITY_BASE_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=0, die_sides=0,
               amplitude=P.ETERNITY_WAVE_MS, implicit_target_a=kit.TARGET_UNIT_CASTER),
        kit.self_aura(AuraType.MOD_POWER_REGEN_PERCENT, P.ETERNITY_REGEN_PCT, misc_value=POWER_ENERGY),
        kit.self_aura(AuraType.MOD_CASTING_SPEED_NOT_STACK, P.ETERNITY_HASTE_PCT),
    ],
    spell_icon_id=P.ICON_ETERNITY,
    notes='Classless enchants W10, Steward of Eternity: cast when the energy reaches 0 with Temporal Distortion up. The '
          'script passes the length (2 sec plus 0.6 per stack) and, as EFFECT_0, the percent its waves heal more.',
    raw_overrides=kit_raw(
        'A wave of healing from beyond time.',
        f'Every $t1 sec, a wave heals injured allies within {P.ETERNITY_RANGE_YARDS} yds and restores '
        f'{P.ETERNITY_MANA_PCT}% of your missing mana. More than {P.SYNC_FULL_ALLIES} allies share the total. '
        'Your heals add no Temporal Distortion.\n\n'
        'Energy regeneration increased by $s2%. Casting speed '
        'increased by $s3%.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellVisualID_1=VISUAL_PRESENCE_OF_MIND),
)
custom_attr(eternity_228251, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
scripted_by(eternity_228251, 'spell_custom_steward_eternity')

# --------------------------------------------------------------------------- the enchant

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_MAGE_ARCANE if _added.class_id == kit.MAGE else kit.LINE_PRIEST_DISCIPLINE)

steward_of_eternity_228240 = kit.enchant_aura(
    P.SPELL_STEWARD_OF_ETERNITY_AURA, 'Steward of Eternity',
    'Teaches you Align, Time-bind and Synchronize, Arcane heals that also drain energy, grant Borrowed Time and add '
    f'stacks of Temporal Distortion. Each stack lowers your energy regeneration by {P.DISTORTION_REGEN_PCT}%; from 6 '
    'stacks your energy drains by itself. Reaching 0 energy spends all stacks and releases Eternity, which heals '
    'injured allies around you and restores your mana.',
    icon=P.ICON, school=School.ARCANE, ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, ProcChance=100,
    notes='Classless enchants W10, Steward of Eternity: the slotted enchant aura (hidden, never saved). Its proc is '
          'Align\'s heal, for Missile Barrage. While it is on, haste speeds up energy (Rogue::IsEnergyUser).',
)
# No type mask: a heal that lands for nothing still rolls.
procs_on(steward_of_eternity_228240, proc_flags=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=FAMILY_PRIEST,
         family_mask=(FLASH_HEAL_D0, 0, 0), spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(steward_of_eternity_228240, 'spell_custom_steward_of_eternity')

for _buff in P.BORROWED_TIME_BUFFS:
    scripted_by(_buff, 'spell_custom_steward_borrowed_time')
