"""
Classless enchants W6, Templar of Flame: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Templar of Flame). Ids, numbers
and definitions: `lib/mystic_enchants_w6/templar_of_flame.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_templar_of_flame.cpp`.

- 227350: the hidden aura of the slotted enchant.
- 227351-227358: the seventh seal type, Fervor (W6 WP1, decision 5 A; census-w6/CENSUS-W6-D.md section 1). The
  structure, bits, bindings and proc row are WP1's and are what Paladin::SealType::Fervor needs; names, numbers, text,
  icons and visuals are WP2's. Each is the Righteousness row's shape in Fire:
  - 227351 Seal of Fervor (21084's shape): family 10 with SoR's bits (d0 0x8000000, d1 0x20000000), so it is
    SPELL_SPECIFIC_SEAL (one seal at a time) and takes SoR's seal mods; eff0 triggers 227352; spell_pal_seal_aura;
    the six seals' spell_proc row; 30 s, in Player.cpp's Cooldown Haste deny list. Taught (counts as Seal of
    Righteousness, on the Retribution tab); spell_custom_templar_of_flame_seal checks clause 1. Seal of
    Righteousness has no talent script of its own (its talents read its class bits, which the twin carries), so the
    Blood Arrow ruling binds nothing more.
  - 227352 / 227353 the passives (201081 / 201087): family 10, P = d2 0x200 only, so a passive never fires the seal.
  - 227354 Primed: Fervor (201063): no family, spell_group 1211 (one Primed at a time), spell_pal_primed_aura.
  - 227355 / 227356 the unleashes (201069 / 201075): family 10, U = d0 0x800000, MAGIC, ALWAYS_HIT,
    spell_pal_seal_unleash.
  - 227357 the burn: a 3 s Fire DoT, U, cast by spell_pal_judgement_dispatch inside the unleash context right after
    each unleash; spell_custom_templar_of_flame_burn scales it by the context (stacks, Sanctified Seals, Deliverance's
    share) and replaces an older burn of the same caster. Clause 2 spreads it (EnchantTemplarOfFlame.cpp).
  - 227358 the Blade of Justice echo (201401): family 10, P, ALWAYS_HIT | SUPPRESS_CASTER_PROCS.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.registry import procs_on, scripted_by, spell, spell_group
from lib.mystic_enchants_w6 import templar_of_flame as P

templar_of_flame_227350 = kit.enchant_aura(
    P.SPELL_TEMPLAR_OF_FLAME_AURA, 'Templar of Flame',
    'Teaches you Seal of Fervor, which counts as Seal of Righteousness: a Fire seal whose Judgement deals Fire damage '
    f'and burns the target over {P.BURN_DURATION_MS // 1000} sec. The burn spreads to enemies standing in a '
    'Flamestrike when its target stands in yours.',
    icon=P.ICON_ENCHANT,
    notes='Classless enchants W6, Templar of Flame: the slotted enchant aura (hidden, never saved). Its removal takes '
          'Seal of Fervor and Primed: Fervor away.',
)
scripted_by(templar_of_flame_227350, 'spell_custom_templar_of_flame_enchant')

# --- the seventh seal type, Fervor (W6 WP1) -----------------------------------------------------------------------
# Values of source/classes/paladin/_masks.py and paladin_seal_spells.py, named here (another scope's module).
FAMILY_PALADIN = 10
SOR_D0, SOR_D1 = 0x8000000, 0x20000000      # Seal of Righteousness 21084's seal bits
UNLEASH_D0 = 0x800000                       # U
SEAL_PASSIVE_D2 = 0x200                     # P
SEAL_PROC_FLAGS = 0x10014                   # DONE_MELEE_AUTO_ATTACK | DONE_SPELL_MELEE | DONE_SPELL_MAGIC_NEG
PROC_SPELL_TYPE_DAMAGE, PROC_SPELL_PHASE_HIT = 1, 2
PALADIN_PRIMED_GROUP = 1211                 # paladin_seal_spells.py: one Primed at a time (rule 1)
SEAL_TOOLTIP_VARS = 1102                    # $<mult_seal>, the seals' tooltip variables
ATTR0_DO_NOT_SHEATH_NO_ACTIVE_DEFENSE = 0x240000
ATTR2_IGNORE_LINE_OF_SIGHT = 0x4
ATTR3_ALWAYS_HIT = 0x40000
DMG_MAGIC, DMG_MELEE = 1, 2
RANGE_ANY = 50000.0
TARGET_UNIT_CASTER, TARGET_UNIT_TARGET_ENEMY = 1, 6
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000  # a taught spell that is not an auto attack (W5 review L1)
FIRE = School.FIRE
NOTE = 'Classless enchants W6, Templar of Flame, the seventh seal type Fervor: '


def _text(description: str, aura: str = '') -> dict:
    return {'Description_Lang_Mask': 16712190 if description else 16712188, 'Description_Lang_enUS': description,
            'AuraDescription_Lang_Mask': 16712190 if aura else 16712188, 'AuraDescription_Lang_enUS': aura,
            'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712188}


def _chain(*slots: int) -> dict:
    return {f'EffectChainAmplitude_{n}': 1.0 for n in slots}


SEAL_DESCRIPTION = (
    'Fills you with holy fire for $d.  Each melee hit deals ${' + f'{P.PASSIVE_WEAPON_PCT:g}' + '*$<mult_seal>}% '
    'weapon damage as Fire damage.  Crusader Strike and other seal builders add a stack (max 10).  When the seal '
    'expires it becomes Primed for 20 sec; Judgement and Deliverance unleash it.  Only one seal can be active at a '
    'time.  Counts as Seal of Righteousness.\n\nUnleash: Deals Fire damage and burns the target for more Fire damage '
    f'over {P.BURN_DURATION_MS // 1000} sec, both increased by 10% per stack.  If you know Flamestrike and the '
    f'target stands in your Flamestrike, the burn spreads to every enemy within {P.SPREAD_RADIUS_YARDS} yards '
    'standing in any Flamestrike.'
)

seal_of_fervor_227351 = spell(
    id=P.SPELL_SEAL_OF_FERVOR, name='Seal of Fervor', school=FIRE, attributes=327696,
    cast_time_ms=0, cooldown_ms=P.SEAL_COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=1,
    range_yards=0.0, duration_ms=P.SEAL_DURATION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, base_points=-1, implicit_target_a=TARGET_UNIT_CASTER,
                    apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=P.SPELL_SEAL_OF_FERVOR_HIT)],
    spell_icon_id=P.ICON_SEAL,
    notes=NOTE + 'the seal, Seal of Righteousness 21084\'s shape in Fire (same bits, cost, GCD, 10 s, 10 stacks, '
          'own 30 s cooldown).',
    raw_overrides={
        **_text(SEAL_DESCRIPTION, 'Melee attacks deal Fire damage.'), **_chain(1, 2, 3),
        'AttributesEx2': ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        'AttributesEx3': 524288, 'BaseLevel': 1, 'CastingTimeIndex': 1, 'CumulativeAura': P.SEAL_STACKS,
        'DefenseType': DMG_MAGIC, 'EquippedItemClass': -1, 'PreventionType': 1, 'ProcChance': 100,
        'ProcTypeMask': 20, 'RangeIndex': 1, 'SpellClassSet': FAMILY_PALADIN, 'SpellClassMask_1': SOR_D0,
        'SpellClassMask_2': SOR_D1, 'SpellDescriptionVariableID': SEAL_TOOLTIP_VARS, 'SpellLevel': 1,
        'SpellVisualID_1': P.VISUAL_SEAL, 'StartRecoveryCategory': 133, 'StartRecoveryTime': 1500,
    },
)
scripted_by(seal_of_fervor_227351, 'spell_pal_seal_aura')
scripted_by(seal_of_fervor_227351, 'spell_custom_templar_of_flame_seal')
procs_on(seal_of_fervor_227351, proc_flags=SEAL_PROC_FLAGS, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100.0)


def _passive_raw() -> dict:
    return {**_text('Seal of Fervor weapon damage.'), 'AttributesEx3': ATTR3_ALWAYS_HIT, 'CastingTimeIndex': 1,
            'DefenseType': DMG_MELEE, 'EquippedItemClass': -1, 'ProcChance': 101, 'SpellClassSet': FAMILY_PALADIN,
            'SpellClassMask_3': SEAL_PASSIVE_D2, 'SpellLevel': 1}


def _weapon(percent: float) -> Effect:
    return Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=percent,
                  implicit_target_a=TARGET_UNIT_TARGET_ENEMY)


def _normalized() -> Effect:
    return Effect(type=EffectType.NORMALIZED_WEAPON_DMG, base_points=-1, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)


seal_of_fervor_hit_227352 = spell(
    id=P.SPELL_SEAL_OF_FERVOR_HIT, name='Seal of Fervor', school=FIRE,
    attributes=ATTR0_DO_NOT_SHEATH_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY, effects=[_weapon(P.PASSIVE_WEAPON_PCT)],
    spell_icon_id=P.ICON_SEAL,
    notes=NOTE + 'the passive, auto-attack form (201081\'s shape), P only.',
    raw_overrides={**_passive_raw(), **_chain(1)},
)

seal_of_fervor_hit_normalized_227353 = spell(
    id=P.SPELL_SEAL_OF_FERVOR_HIT_NORMALIZED, name='Seal of Fervor', school=FIRE,
    attributes=ATTR0_DO_NOT_SHEATH_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY, effects=[_normalized(), _weapon(P.PASSIVE_WEAPON_PCT)],
    spell_icon_id=P.ICON_SEAL,
    notes=NOTE + 'the passive, ability form (201087\'s shape), P only.',
    raw_overrides={**_passive_raw(), **_chain(1, 2)},
)

PRIMED_TEXT = 'Seal of Fervor is primed. Your next Judgement or Deliverance unleashes it, +10% per stack.'
primed_fervor_227354 = spell(
    id=P.SPELL_PRIMED_FERVOR, name='Primed: Fervor', school=FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=0.0, duration_ms=20000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=P.ICON_SEAL,
    notes=NOTE + 'Primed: Fervor (201063\'s shape): 20 s, display stacks only, no family bits.',
    raw_overrides={**_text(PRIMED_TEXT, PRIMED_TEXT), **_chain(1), 'CastingTimeIndex': 1, 'CumulativeAura': 10,
                   'EquippedItemClass': -1, 'ProcChance': 101},
)
scripted_by(primed_fervor_227354, 'spell_pal_primed_aura')
spell_group(PALADIN_PRIMED_GROUP, primed_fervor_227354)


def _unleash_raw(description: str, aura: str = '') -> dict:
    return {**_text(description, aura), **_chain(1), 'AttributesEx2': ATTR2_IGNORE_LINE_OF_SIGHT,
            'AttributesEx3': ATTR3_ALWAYS_HIT, 'CastingTimeIndex': 1, 'DefenseType': DMG_MAGIC,
            'EquippedItemClass': -1, 'ProcChance': 101, 'SpellClassSet': FAMILY_PALADIN,
            'SpellClassMask_1': UNLEASH_D0, 'SpellLevel': 1}


def _unleash_direct(potency: float) -> Effect:
    return Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=potency, ap_potency=potency, potency_kind='direct',
                  implicit_target_a=TARGET_UNIT_TARGET_ENEMY)


unleash_fervor_227355 = spell(
    id=P.SPELL_UNLEASH_FERVOR, name='Judgement of Fervor', school=FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[_unleash_direct(P.UNLEASH_POTENCY)], spell_icon_id=P.ICON_UNLEASH,
    notes=NOTE + 'the direct unleash (201069\'s shape): instant, Speed 0 (the unleash context needs a synchronous '
          'cast), U, MAGIC, ALWAYS_HIT.',
    raw_overrides=_unleash_raw('Deals {pot1} Fire damage.'),
)

unleash_fervor_aoe_227356 = spell(
    id=P.SPELL_UNLEASH_FERVOR_AOE, name='Deliverance of Fervor', school=FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[_unleash_direct(P.UNLEASH_AOE_POTENCY)], spell_icon_id=P.ICON_UNLEASH,
    notes=NOTE + 'the Deliverance unleash, per target (201075\'s shape), at the stock AoE ratio 30 / 81.2175.',
    raw_overrides=_unleash_raw('Deals {pot1} Fire damage.'),
)

for _unleash in (unleash_fervor_227355, unleash_fervor_aoe_227356):
    scripted_by(_unleash, 'spell_pal_seal_unleash')

fervor_burn_227357 = spell(
    id=P.SPELL_FERVOR_BURN, name='Judgement of Fervor', school=FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY, duration_ms=P.BURN_DURATION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=P.BURN_AMPLITUDE_MS,
                    sp_potency=P.BURN_POTENCY_PER_TICK, ap_potency=P.BURN_POTENCY_PER_TICK,
                    potency_kind='periodic', implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_BURN,
    notes=NOTE + 'the burn: 3 s, U, cast by spell_pal_judgement_dispatch inside the unleash context after each '
          'unleash; its script scales it by the context and replaces an older burn of the same caster.',
    raw_overrides={**_unleash_raw('Burns the target for {pot1.total} Fire damage over $d.',
                                  '{pot1} Fire damage every $t1 sec.'), 'SpellVisualID_1': P.VISUAL_BURN},
)
scripted_by(fervor_burn_227357, 'spell_custom_templar_of_flame_burn')

fervor_echo_227358 = spell(
    id=P.SPELL_FERVOR_ECHO, name='Fervor Echo', school=FIRE, attributes=2359296, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[_normalized(), _weapon(P.ECHO_WEAPON_PCT)], spell_icon_id=P.ICON_SEAL,
    notes=NOTE + 'Blade of Justice\'s echo while Seal of Fervor is up: Righteousness Echo 201401\'s shape in Fire '
          '(P, ALWAYS_HIT | SUPPRESS_CASTER_PROCS).',
    raw_overrides={**_text('Strikes the target with the power of your seal.'), **_chain(1, 2),
                   'EquippedItemClass': -1, 'SpellClassSet': FAMILY_PALADIN, 'SpellClassMask_3': SEAL_PASSIVE_D2,
                   'ProcChance': 101, 'DefenseType': DMG_MELEE, 'AttributesEx3': 327680, 'AttributesEx2': 4,
                   'SpellLevel': 30},
)

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, P.LINE_PALADIN_RETRIBUTION)
