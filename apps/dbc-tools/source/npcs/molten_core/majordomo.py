"""
Molten Core build D9: Majordomo Executus's data (docs/dungeons/molten-core-majordomo-rework.md; HANDOFF s3.2, s3.7).
Spells 225560-225601 of the slice 225560-225679, creatures 302340 and 302341 of 302340-302354 (`._common`
SPELL_SLICES); none of the gameobjects 301665-301669: the Hot Coal stays stock's. The C++ twin is
modules/mod-dungeon-bosses src/MoltenCore/MajordomoLogic.h (the ids and the numbers) and boss_majordomo_rework.cpp;
lib/test_mcore_majordomo.py pins both sides. His new emotes, the household's stock summon rows and SmartAI, and the Hot
Coal's burn are the hand rev data/sql/updates/pending_db_world/rev_majordomo_molten_core.sql.

Bound here: Majordomo 12018 (boss_majordomo_rework), his Healers 11663 and Elites 11664 (npc_mcore_majordomo_guard) with
the two new kinds. The four kinds take the open immunity row 1981: everything (Polymorph too), but not the interrupt.
Health is the script's. The raid heroic templates and the spawn bits are WP H's.

Creatures (his summons; health by script; no loot of their own, no XP, no melee):
- 302340 Flamewaker Flame Caster, 302341 Flamewaker Shadow Weaver.

  225560  White Shield           white: half of the Physical damage comes back (the bots' filter reads it)
  225561  Purple Shield         purple: half of the spell damage comes back
  225562  White Shield           what the white shield returns (script amount)
  225563  Purple Shield         what the purple shield returns
  225564  Ward                   what a Ward returns
  225565  Into the Coals         look: the throw, on the thrown player
  225566  Hot Coal               10% a second on the coals, by the registry
  225567  Burning Coal           the coal in a player's hands, 15 s
  225568  Burning Coal           5% a second to its carrier
  225569  Burning Coal           its flight into the guard (look)
  225570  Burned                 on the guard: no shield, no Ward, no Renew, 15 s
  225571  Charge                 look: the rush
  225572  Thunder Clap           look: the clap
  225573  Thunder Clap           30% within 8 yd, attacks and casts 20% slower for 10 s
  225574  Flame Strike           the 2 s bar
  225575  Flame Strike           40% within 4 yd, by the registry
  225576  Flame Strike           the burning floor (look, on the shared stalker)
  225577  Flame Strike           20% a second on it, by the registry
  225578  Shadow Step            look: gone and there
  225579  Shadow Bolt Volley     the 3 s cast: kick it
  225580  Shadow Bolt Volley     30% within 30 yd
  225581  Ward                   the 2 s cast: kick it
  225582  Ward                   10 s: all damage comes back
  225583  Renew                  4% of the guard's health over 12 s (Magic: a purge takes it)
  225584  Fireball               the 2 s bar
  225585  Fireball               20% on a random player
  225586  Shadow Bolt            the 2 s bar
  225587  Shadow Bolt            25% on the guard's tank
  225588  Holy Fire              the 2 s cast: kick it
  225589  Holy Fire              20% on the guard's tank
  225590  Holy Fire              3% a second for 10 s (Magic: a healer dispels it)
  225591  Champion               the last guard: larger (look)
  225592  Encouragement          +8% damage a stack, 7 at most
  225593  Ignite                 heroic: 2% a second for 10 s on everyone
  225594  Shadow Crash           heroic: the orb leaves (look)
  225595  Shadow Crash           heroic: 50% within 6 yd, by the registry
  225596  Whirlwind              heroic: the spin, 4 s (look)
  225597  Whirlwind              heroic: 20% a second within 8 yd, by the registry
  225598  Holy Nova              heroic: the pulse (look)
  225599  Holy Nova              heroic: 25% within 10 yd, by the registry
  225600  Holy Nova              heroic: 2% of its health to every guard in it (script amount)
  225601  Shadow Crash           heroic: the orb lands (look, on the shared stalker)
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_HUMANOID,
    add_binding,
    aura_text,
    boss_binding,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    MAJ_CDI_CASTER,
    MAJ_CDI_WEAVER,
    MAJ_SV_BURNED_GUARD,
    MAJ_SV_CHARGE,
    MAJ_SV_COAL_CARRIED,
    MAJ_SV_ENCOURAGEMENT,
    MAJ_SV_ENLARGE,
    MAJ_SV_FIREBALL,
    MAJ_SV_FLAME_STRIKE,
    MAJ_SV_HOLY_FIRE,
    MAJ_SV_HOLY_NOVA,
    MAJ_SV_RENEW,
    MAJ_SV_SHADOW_BOLT_VOLLEY,
    MAJ_SV_SHADOW_CRASH,
    MAJ_SV_SHADOW_CRASH_CAST,
    MAJ_SV_SHADOW_STEP,
    MAJ_SV_SHIELD_PURPLE,
    MAJ_SV_SHIELD_WHITE,
    MAJ_SV_TELEPORT,
    MAJ_SV_THUNDER_CLAP,
    MAJ_SV_WARD,
    MAJ_SV_WHIRL,
)

_D9 = 'Molten Core WP D9'

MAJORDOMO = 12018
FLAMEWAKER_HEALER = 11663
FLAMEWAKER_ELITE = 11664

# --- ids (MajordomoLogic.h: the same names; the test pins them) -------------------------------------------------------

SPELL_SHIELD_WHITE = 225560
SPELL_SHIELD_PURPLE = 225561
SPELL_RETURN_WHITE = 225562
SPELL_RETURN_PURPLE = 225563
SPELL_RETURN_WARD = 225564
SPELL_INTO_THE_COALS = 225565
SPELL_COAL_BURN = 225566
SPELL_COAL_CARRIED = 225567
SPELL_COAL_CARRY_BURN = 225568
SPELL_COAL_FLIGHT = 225569
SPELL_BURNED_GUARD = 225570
SPELL_CHARGE = 225571
SPELL_THUNDER_CLAP = 225572
SPELL_THUNDER_CLAP_HIT = 225573
SPELL_FLAME_STRIKE = 225574
SPELL_FLAME_STRIKE_HIT = 225575
SPELL_FLAME_STRIKE_GROUND = 225576
SPELL_FLAME_STRIKE_BURN = 225577
SPELL_SHADOW_STEP = 225578
SPELL_VOLLEY = 225579
SPELL_VOLLEY_HIT = 225580
SPELL_WARD_CAST = 225581
SPELL_WARD = 225582
SPELL_RENEW = 225583
SPELL_FIREBALL = 225584
SPELL_FIREBALL_HIT = 225585
SPELL_SHADOW_BOLT = 225586
SPELL_SHADOW_BOLT_HIT = 225587
SPELL_HOLY_FIRE = 225588
SPELL_HOLY_FIRE_HIT = 225589
SPELL_HOLY_FIRE_BURN = 225590
SPELL_CHAMPION = 225591
SPELL_ENCOURAGEMENT = 225592
SPELL_IGNITE = 225593
SPELL_SHADOW_CRASH = 225594
SPELL_SHADOW_CRASH_HIT = 225595
SPELL_WHIRLWIND = 225596
SPELL_WHIRLWIND_HIT = 225597
SPELL_HOLY_NOVA = 225598
SPELL_HOLY_NOVA_HIT = 225599
SPELL_HOLY_NOVA_HEAL = 225600
SPELL_SHADOW_CRASH_LANDS = 225601

NPC_FLAME_CASTER = 302340
NPC_SHADOW_WEAVER = 302341

SCRIPT_GUARD = 'npc_mcore_majordomo_guard'

# --- numbers (MajordomoLogic.h Tune: the test pins each pair) ---------------------------------------------------------

CARRY_MS = 15000
FLIGHT_SPEED = 20.0                 # the kit's flight clock (StandardSpec.flightSpeed)
BURNED_MS = 15000
CLAP_SLOW_PCT = 20
CLAP_SLOW_MS = 10000
FLAME_STRIKE_CAST_MS = 2000
VOLLEY_CAST_MS = 3000
WARD_CAST_MS = 2000
WARD_MS = 10000
RENEW_MS = 12000
RENEW_TICK_MS = 3000
BOLT_CAST_MS = 2000
HOLY_BURN_MS = 10000
HOLY_BURN_TICK_MS = 1000
ENCOURAGE_PCT = 8                   # a stack
ENCOURAGE_MAX = 7
CHAMPION_SCALE_PCT = 30
IGNITE_MS = 10000
IGNITE_TICK_MS = 1000
WHIRL_MS = 4000
BOLT_SPEED = 24.0                   # look: the hit lands with its missile

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_DEFENSE_NONE = 0                   # its cast time ignores cast speed: a slowed guard keeps the clock
_DEFENSE_MAGIC = 1
_PREVENTION_SILENCE = 1
_INTERRUPT_KICK = 15                # movement, pushback, the interrupt, the auto attack
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_FLAGS_EXTRA_NO_XP = 0x40
_FLAGS_EXTRA_NO_ASSIST = 0x02000000 | 0x04000000    # neither calls for help nor answers a call
# creature_immunities 1981: every control effect, Polymorph with them; not the interrupt, not a silence.
_IMMUNITY_KICKABLE = 1981

# Stock icons (client Spell.dbc).
_ICON_SHIELD = 566
_ICON_SHADOW_SHIELD = 207
_ICON_COALS = 1499
_ICON_COAL = 12
_ICON_IGNITE = 11
_ICON_CHARGE = 457
_ICON_THUNDER_CLAP = 199
_ICON_FLAME_STRIKE = 37
_ICON_SHADOW_STEP = 2363
_ICON_SHADOW_BOLT = 213
_ICON_WARD = 87
_ICON_RENEW = 321
_ICON_FIREBALL = 185
_ICON_HOLY_FIRE = 156
_ICON_ENCOURAGEMENT = 169
_ICON_SHADOW_CRASH = 1939
_ICON_WHIRLWIND = 83
_ICON_HOLY_NOVA = 1874

_FIXED_PCT = f'{_D9}: a flat percent the design fixes, not a damage or healing value'
_SCRIPT_AMOUNT = f'{_D9}: boss_majordomo_rework.cpp sets the amount per target at the cast'

# A script-amount hit: exactly the script's number (no crit, no miss, no threat, nothing of the caster's).
_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
)


# --- the creatures ----------------------------------------------------------------------------------------------------

majordomo_12018 = creature_template_columns(MAJORDOMO, **boss_binding(MAJORDOMO))
flamewaker_healer_11663 = creature_template_columns(
    FLAMEWAKER_HEALER, **add_binding(SCRIPT_GUARD, CreatureImmunitiesId=_IMMUNITY_KICKABLE))
flamewaker_elite_11664 = creature_template_columns(
    FLAMEWAKER_ELITE, **add_binding(SCRIPT_GUARD, CreatureImmunitiesId=_IMMUNITY_KICKABLE))


def _guard(entry: int, name: str, display: int, heroic_entry: int) -> dict:
    """A caster of the household: it stands and casts, so it has no melee. `heroic_entry` is its raid heroic body
    (`difficulty_entry_2`, WP H: the id source/world/dungeons/molten_core.py `_HEROIC_ID` predicts; the CHECK
    reconciles both with heroic_ids.lock)."""
    row = creature_template(
        entry, name,
        **{**KIT_CREATURE, 'type': TYPE_HUMANOID, 'unit_flags': 0, 'minlevel': 62, 'maxlevel': 62, 'rank': 1,
           'unit_class': 2, 'HealthModifier': 10.0, 'DamageModifier': 0.0, 'lootid': 0, 'pickpocketloot': 0,
           'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'CreatureImmunitiesId': _IMMUNITY_KICKABLE,
           'flags_extra': _FLAGS_EXTRA_NO_XP | _FLAGS_EXTRA_NO_ASSIST, 'ScriptName': SCRIPT_GUARD,
           'difficulty_entry_2': heroic_entry},
    )
    creature_model(entry, display_id=display)
    return row


flame_caster_302340 = _guard(NPC_FLAME_CASTER, 'Flamewaker Flame Caster', MAJ_CDI_CASTER, 311011)
shadow_weaver_302341 = _guard(NPC_SHADOW_WEAVER, 'Flamewaker Shadow Weaver', MAJ_CDI_WEAVER, 311012)


# --- builders ---------------------------------------------------------------------------------------------------------

def _pct(aura: AuraType, amount: int, *, misc: int = 0, target: int = TARGET_UNIT_TARGET_ANY) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount, die_sides=0, misc_value=misc,
                  implicit_target_a=target, potency_excluded=_FIXED_PCT)


def _amount(effect_type: EffectType, **more) -> Effect:
    return Effect(type=effect_type, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                  potency_excluded=_SCRIPT_AMOUNT, **more)


_SELF_DUMMY = Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                     implicit_target_a=TARGET_UNIT_CASTER)


def _worn(spell_id: int, name: str, duration_ms: int, visual: int, effects: list, text: str, notes: str, *,
          icon: int, school: School, debuff: bool = False, stacks: int = 0):
    """An aura a guard (or a stalker) puts on itself; no dispel."""
    raw = kit_raw(text, aura_text(text), instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  SpellVisualID_1=visual, InterruptFlags=0)
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else 0), cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _hit(spell_id: int, name: str, school: School, visual: int, notes: str, *, icon: int, text: str = '',
         duration_ms: int = 0, more_effects: tuple = (), speed: float = 0.0):
    """One player, the script's amount (RefFlat, or what a shield sends back)."""
    raw = kit_raw(text, aura_text(text) if more_effects else '', instant=True, SpellVisualID_1=visual,
                  InterruptFlags=0, PreventionType=0, **_RAW_HIT)
    if speed:
        raw['Speed'] = speed
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF if more_effects else 0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=duration_ms,
        effects=[_amount(EffectType.SCHOOL_DAMAGE), *more_effects], spell_icon_id=icon, notes=notes,
        raw_overrides=raw,
    )


def _burn(spell_id: int, name: str, school: School, visual: int, duration_ms: int, tick_ms: int, text: str,
          notes: str, *, icon: int, dispel: int = 0):
    """A periodic burn on a player, the script's amount a tick."""
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0,
        duration_ms=duration_ms,
        effects=[_amount(EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=tick_ms)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text(text), instant=True, SpellVisualID_1=visual, InterruptFlags=0,
                              PreventionType=0, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, **_RAW_HIT),
    )


def _cast(spell_id: int, name: str, school: School, cast_ms: int, visual: int, desc: str, notes: str, *, icon: int,
          kick: bool = False):
    """A guard's cast: a DUMMY on its target; the script lands the hit when it ends. `kick`: an interrupt stops it."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=cast_ms, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, SpellVisualID_1=visual, InterruptFlags=_INTERRUPT_KICK if kick else 0,
                              PreventionType=_PREVENTION_SILENCE if kick else 0,
                              DefenseType=_DEFENSE_MAGIC if kick else _DEFENSE_NONE,
                              AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT),
    )


def _look_at(spell_id: int, name: str, school: School, visual: int, notes: str, *, icon: int, speed: float = 0.0):
    """Look only, on somebody else: an instant DUMMY with no handler."""
    raw = kit_raw(instant=True, SpellVisualID_1=visual,
                  AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if speed:
        raw['Speed'] = speed
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- N1: the wing shields ---------------------------------------------------------------------------------------------

shield_white_225560 = _worn(
    SPELL_SHIELD_WHITE, 'White Shield', -1, MAJ_SV_SHIELD_WHITE, [_SELF_DUMMY],
    'Returns half of all Physical damage to the attacker.',
    f'{_D9}, N1: the white shield. The script computes who wears it (every 0.5 s: Mixed ranks) and sends the damage '
    'back with 225562; the bots\' lists read this aura.',
    icon=_ICON_SHIELD, school=School.HOLY,
)
shield_purple_225561 = _worn(
    SPELL_SHIELD_PURPLE, 'Purple Shield', -1, MAJ_SV_SHIELD_PURPLE, [_SELF_DUMMY],
    'Returns half of all spell damage to the attacker.',
    f'{_D9}, N1: the purple shield; 225563 sends it back.', icon=_ICON_SHADOW_SHIELD, school=School.SHADOW,
)
return_white_225562 = _hit(
    SPELL_RETURN_WHITE, 'White Shield', School.HOLY, 0,
    f'{_D9}, N1: half of the Physical damage of an attacker who is not the guard\'s target. Holy, never Fire: a Fire '
    'hit would burn off the curse of Mohn\'s brand.',
    icon=_ICON_SHIELD,
)
return_purple_225563 = _hit(
    SPELL_RETURN_PURPLE, 'Purple Shield', School.SHADOW, 0, f'{_D9}, N1: half of the spell damage.',
    icon=_ICON_SHADOW_SHIELD,
)
return_ward_225564 = _hit(
    SPELL_RETURN_WARD, 'Ward', School.HOLY, 0, f'{_D9}, N6: all of the damage dealt to a Warded guard.',
    icon=_ICON_WARD,
)

# --- N2: into the coals -----------------------------------------------------------------------------------------------

into_the_coals_225565 = _look_at(
    SPELL_INTO_THE_COALS, 'Into the Coals', School.FIRE, MAJ_SV_TELEPORT,
    f'{_D9}, N2: on the thrown player (stock Teleport 20534\'s look); the script moves them.', icon=_ICON_COALS,
)
coal_burn_225566 = resolve_copy(
    SPELL_COAL_BURN, 'Hot Coal', School.FIRE, 'The coals burn.',
    f'{_D9}, N2: 10% of the reference row a second to whoever stands within 5 yd of the Hot Coal\'s middle. It '
    'takes over from the gameobject\'s stock trap (20533), which the rev empties.',
    icon=_ICON_COAL,
)
coal_carried_225567 = spell(
    id=SPELL_COAL_CARRIED, name='Burning Coal', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=CARRY_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_COAL,
    notes=f'{_D9}, N2: the coal in a player\'s hands, off the Hot Coal. The script burns the carrier (225568), lands '
          'the coal on their guard within 5 yd. A brand skips its bearer.',
    raw_overrides=kit_raw('Bring the coal to a guard: it loses its shield.',
                          aura_text('Bring the coal to a guard: it loses its shield.'), instant=True,
                          SpellVisualID_1=MAJ_SV_COAL_CARRIED, InterruptFlags=0,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
coal_carry_burn_225568 = _hit(
    SPELL_COAL_CARRY_BURN, 'Burning Coal', School.FIRE, 0,
    f'{_D9}, N2: 5% of the reference row a second to the carrier.', icon=_ICON_COAL,
)
coal_flight_225569 = _look_at(
    SPELL_COAL_FLIGHT, 'Burning Coal', School.FIRE, MAJ_SV_FIREBALL,
    f'{_D9}, N2: the coal in flight (Fireball\'s missile) at the speed of the kit\'s clock.', icon=_ICON_COAL,
    speed=FLIGHT_SPEED,
)
burned_guard_225570 = _worn(
    SPELL_BURNED_GUARD, 'Burned', BURNED_MS, MAJ_SV_BURNED_GUARD, [_SELF_DUMMY],
    'The shield is gone. No Ward and no Renew.',
    f'{_D9}, N2: 15 s open to the whole raid; the bots\' kill order puts it first.', icon=_ICON_IGNITE,
    school=School.FIRE, debuff=True,
)

# --- N3: Charge, then Thunder Clap ------------------------------------------------------------------------------------

charge_225571 = _look_at(
    SPELL_CHARGE, 'Charge', School.NORMAL, MAJ_SV_CHARGE,
    f'{_D9}, N3: the rush at the farthest player. Look only: the script runs the guard there.', icon=_ICON_CHARGE,
)
thunder_clap_225572 = self_visual(
    SPELL_THUNDER_CLAP, 'Thunder Clap', MAJ_SV_THUNDER_CLAP, f'{_D9}, N3: the clap on arrival. Look only.',
    icon=_ICON_THUNDER_CLAP,
)
thunder_clap_hit_225573 = _hit(
    SPELL_THUNDER_CLAP_HIT, 'Thunder Clap', School.NORMAL, 0,
    f'{_D9}, N3: 30% of the reference row on everyone within 8 yd, attacks and casts 20% slower for 10 s.',
    icon=_ICON_THUNDER_CLAP, text='Attacks and casts slowed.', duration_ms=CLAP_SLOW_MS,
    more_effects=(_pct(AuraType.HASTE_ALL, -CLAP_SLOW_PCT),),
)

# --- N4: Flame Strike -------------------------------------------------------------------------------------------------

flame_strike_225574 = _cast(
    SPELL_FLAME_STRIKE, 'Flame Strike', School.FIRE, FLAME_STRIKE_CAST_MS, 0,
    'Fire strikes the ground, which burns on.',
    f'{_D9}, N4: the 2 s bar beside the registry\'s circles. Not interruptible: the ground owns the hit.',
    icon=_ICON_FLAME_STRIKE,
)
flame_strike_hit_225575 = resolve_copy(
    SPELL_FLAME_STRIKE_HIT, 'Flame Strike', School.FIRE, 'Fire strikes the ground.',
    f'{_D9}, N4: 40% of the reference row within 4 yd. A copy of the resolve spell (Fire).', icon=_ICON_FLAME_STRIKE,
)
flame_strike_ground_225576 = _worn(
    SPELL_FLAME_STRIKE_GROUND, 'Flame Strike', -1, MAJ_SV_FLAME_STRIKE, [_SELF_DUMMY], 'The ground burns.',
    f'{_D9}, N4: the burning floor, worn by the shared stalker 302254 for its life. Look only.',
    icon=_ICON_FLAME_STRIKE, school=School.FIRE,
)
flame_strike_burn_225577 = resolve_copy(
    SPELL_FLAME_STRIKE_BURN, 'Flame Strike', School.FIRE, 'The ground burns.',
    f'{_D9}, N4: 20% of the reference row a second on the burning floor, for 30 s. A copy of the resolve spell (Fire).',
    icon=_ICON_FLAME_STRIKE,
)

# --- N5: Shadow Step, then Shadow Bolt Volley -------------------------------------------------------------------------

shadow_step_225578 = self_visual(
    SPELL_SHADOW_STEP, 'Shadow Step', MAJ_SV_SHADOW_STEP, f'{_D9}, N5: it stands beside its prey. Look only.',
    icon=_ICON_SHADOW_STEP, school=School.SHADOW,
)
volley_225579 = _cast(
    SPELL_VOLLEY, 'Shadow Bolt Volley', School.SHADOW, VOLLEY_CAST_MS, MAJ_SV_SHADOW_BOLT_VOLLEY,
    'Shadow bolts at everyone near.',
    f'{_D9}, N5: the 3 s cast after the step, on itself; an interrupt stops it. 225580 is the hit.',
    icon=_ICON_SHADOW_BOLT, kick=True,
)
volley_hit_225580 = _hit(
    SPELL_VOLLEY_HIT, 'Shadow Bolt Volley', School.SHADOW, MAJ_SV_SHADOW_BOLT_VOLLEY,
    f'{_D9}, N5: 30% of the reference row on everyone within 30 yd.', icon=_ICON_SHADOW_BOLT, speed=BOLT_SPEED,
)

# --- N6: Ward; N7: Renew ----------------------------------------------------------------------------------------------

ward_cast_225581 = _cast(
    SPELL_WARD_CAST, 'Ward', School.HOLY, WARD_CAST_MS, 0, 'Wards a guard: all damage comes back.',
    f'{_D9}, N6: the 2 s cast for a guard under 30%; an interrupt stops it.', icon=_ICON_WARD, kick=True,
)
ward_225582 = _worn(
    SPELL_WARD, 'Ward', WARD_MS, MAJ_SV_WARD, [_SELF_DUMMY], 'Returns all damage to the attacker.',
    f'{_D9}, N6: 10 s on the guard (the gold bubble); 225564 sends the damage back. A coal burns it off.',
    icon=_ICON_WARD, school=School.HOLY,
)
renew_225583 = spell(
    id=SPELL_RENEW, name='Renew', school=School.HOLY, dispel=_DISPEL_MAGIC, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=RENEW_MS,
    effects=[_amount(EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, amplitude=RENEW_TICK_MS)],
    spell_icon_id=_ICON_RENEW,
    notes=f'{_D9}, N7: on the most wounded guard, 1% of its health every 3 s for 12 s (the script sets the amount); a '
          'purge takes it, a coal too.',
    raw_overrides=kit_raw('Heals over time.', 'Healed over time.', instant=True, SpellVisualID_1=MAJ_SV_RENEW,
                          InterruptFlags=0, PreventionType=0, **_RAW_HIT),
)

# --- NF, NB: the baselines --------------------------------------------------------------------------------------------

fireball_225584 = _cast(
    SPELL_FIREBALL, 'Fireball', School.FIRE, BOLT_CAST_MS, MAJ_SV_FIREBALL, 'Hurls fire at a player.',
    f'{_D9}, NF: the Flame Caster\'s 2 s bar, at a random player and never its tank. No interrupt.',
    icon=_ICON_FIREBALL,
)
fireball_hit_225585 = _hit(
    SPELL_FIREBALL_HIT, 'Fireball', School.FIRE, MAJ_SV_FIREBALL, f'{_D9}, NF: 20% of the reference row.',
    icon=_ICON_FIREBALL, speed=BOLT_SPEED,
)
shadow_bolt_225586 = _cast(
    SPELL_SHADOW_BOLT, 'Shadow Bolt', School.SHADOW, BOLT_CAST_MS, MAJ_SV_SHADOW_BOLT_VOLLEY,
    'Hurls shadow at its target.', f'{_D9}, NB: the Shadow Weaver\'s 2 s bar on its tank. No interrupt.',
    icon=_ICON_SHADOW_BOLT,
)
shadow_bolt_hit_225587 = _hit(
    SPELL_SHADOW_BOLT_HIT, 'Shadow Bolt', School.SHADOW, MAJ_SV_SHADOW_BOLT_VOLLEY,
    f'{_D9}, NB: 25% of the tank\'s reference row.', icon=_ICON_SHADOW_BOLT, speed=BOLT_SPEED,
)
holy_fire_225588 = _cast(
    SPELL_HOLY_FIRE, 'Holy Fire', School.HOLY, BOLT_CAST_MS, MAJ_SV_HOLY_FIRE, 'Burns its target with holy fire.',
    f'{_D9}, NB: the Healer\'s 2 s cast on its tank; an interrupt stops it.', icon=_ICON_HOLY_FIRE, kick=True,
)
holy_fire_hit_225589 = _hit(
    SPELL_HOLY_FIRE_HIT, 'Holy Fire', School.HOLY, MAJ_SV_HOLY_FIRE, f'{_D9}, NB: 20% of the tank\'s reference row.',
    icon=_ICON_HOLY_FIRE,
)
holy_fire_burn_225590 = _burn(
    SPELL_HOLY_FIRE_BURN, 'Holy Fire', School.HOLY, 0, HOLY_BURN_MS, HOLY_BURN_TICK_MS, 'Burned by holy fire.',
    f'{_D9}, NB: 3% of the reference row a second for 10 s; Magic, the healers\' dispel.', icon=_ICON_HOLY_FIRE,
    dispel=_DISPEL_MAGIC,
)

# --- N8: the Champion; NE: Encouragement ------------------------------------------------------------------------------

champion_225591 = _worn(
    SPELL_CHAMPION, 'Champion', -1, MAJ_SV_ENLARGE, [_pct(AuraType.MOD_SCALE, CHAMPION_SCALE_PCT,
                                                          target=TARGET_UNIT_CASTER)],
    'The last of the household stands for all of it.',
    f'{_D9}, N8: the last guard grows; the script heals it to full. The scale is the look.', icon=_ICON_ENCOURAGEMENT,
    school=School.FIRE,
)
encouragement_225592 = _worn(
    SPELL_ENCOURAGEMENT, 'Encouragement', -1, MAJ_SV_ENCOURAGEMENT,
    [_pct(AuraType.MOD_DAMAGE_PERCENT_DONE, ENCOURAGE_PCT, misc=_SCHOOL_MASK_ALL, target=TARGET_UNIT_CASTER)],
    'Damage dealt increased.',
    f'{_D9}, NE: +8% damage for every dead guard, 7 stacks at most. Its melee takes the aura; the abilities ignore '
    'caster modifiers, so the script raises their percent instead.',
    icon=_ICON_ENCOURAGEMENT, school=School.FIRE, stacks=ENCOURAGE_MAX,
)

# --- H10 to H13 -------------------------------------------------------------------------------------------------------

ignite_225593 = _burn(
    SPELL_IGNITE, 'Ignite', School.FIRE, MAJ_SV_BURNED_GUARD, IGNITE_MS, IGNITE_TICK_MS, 'Burning.',
    f'{_D9}, H10 (heroic): 2% of the reference row a second for 10 s on everyone. No dispel: it is the healers\'.',
    icon=_ICON_IGNITE,
)
shadow_crash_225594 = self_visual(
    SPELL_SHADOW_CRASH, 'Shadow Crash', MAJ_SV_SHADOW_CRASH_CAST, f'{_D9}, H11: the orb leaves its hands. Look only.',
    icon=_ICON_SHADOW_CRASH, school=School.SHADOW,
)
shadow_crash_hit_225595 = resolve_copy(
    SPELL_SHADOW_CRASH_HIT, 'Shadow Crash', School.SHADOW, 'The orb lands.',
    f'{_D9}, H11: 50% of the reference row within 6 yd. A copy of the resolve spell (Shadow).',
    icon=_ICON_SHADOW_CRASH,
)
whirlwind_225596 = _worn(
    SPELL_WHIRLWIND, 'Whirlwind', WHIRL_MS, MAJ_SV_WHIRL, [_SELF_DUMMY], 'Spinning.',
    f'{_D9}, H12: the spin, after its 1.5 s of warning. Look only.', icon=_ICON_WHIRLWIND, school=School.NORMAL,
)
whirlwind_hit_225597 = resolve_copy(
    SPELL_WHIRLWIND_HIT, 'Whirlwind', School.NORMAL, 'The spin cuts everyone near.',
    f'{_D9}, H12: 20% of the reference row a second within 8 yd, for 4 s. A copy of the resolve spell.',
    icon=_ICON_WHIRLWIND,
)
holy_nova_225598 = self_visual(
    SPELL_HOLY_NOVA, 'Holy Nova', MAJ_SV_HOLY_NOVA, f'{_D9}, H13: the pulse. Look only.', icon=_ICON_HOLY_NOVA,
    school=School.HOLY,
)
holy_nova_hit_225599 = resolve_copy(
    SPELL_HOLY_NOVA_HIT, 'Holy Nova', School.HOLY, 'Holy light bursts out.',
    f'{_D9}, H13: 25% of the reference row within 10 yd. A copy of the resolve spell (Holy).', icon=_ICON_HOLY_NOVA,
)
holy_nova_heal_225600 = spell(
    id=SPELL_HOLY_NOVA_HEAL, name='Holy Nova', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
    effects=[_amount(EffectType.HEAL)], spell_icon_id=_ICON_HOLY_NOVA,
    notes=f'{_D9}, H13: 2% of its health to every guard within the pulse.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=0, InterruptFlags=0, PreventionType=0, **_RAW_HIT),
)
shadow_crash_lands_225601 = self_visual(
    SPELL_SHADOW_CRASH_LANDS, 'Shadow Crash', MAJ_SV_SHADOW_CRASH,
    f'{_D9}, H11: the orb lands, cast by the shared stalker 302254 on the spot. Look only.', icon=_ICON_SHADOW_CRASH,
    school=School.SHADOW,
)
