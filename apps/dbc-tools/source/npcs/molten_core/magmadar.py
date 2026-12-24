"""
Molten Core build D2: Magmadar's data (build spec: docs/dungeons/molten-core-magmadar-rework.md; HANDOFF s3.6, s3.7,
s10 #26 A). Spells 225000-225013 of the slice 225000-225079; the creature slice 302275-302279 is free (his pools stand
on the shared stalker 302254). The C++ twin is modules/mod-dungeon-bosses src/MoltenCore/MagmadarLogic.h (ids and
numbers); lib/test_mcore_magmadar.py pins both sides. His texts and his passive aura (creature_template_addon) are
D2's rev, data/sql/updates/pending_db_world/rev_magmadar_molten_core.sql.

  225000  Lava Bomb       N1 the 4 s mark on a player (Living Bomb's State)
  225001  Lava Bomb       N1 the pool, 25% a second (Fire)
  225002  Frenzy          N3 150% faster attacks for 8 s; an Enrage effect, so an enrage removal takes it off
  225003  Lava Breath     N4 the 2 s bar
  225004  Lava Breath     N4 60% in the cone (Fire)
  225005  Scorched        N5 Fire damage taken +50% for 25 s on the tank it hit
  225006  Detonation      N4, H1 4% to the whole raid a pool (Fire)
  225007  Detonation      N4, H1 the burst's look, cast by a stalker on itself
  225008  Panic           N6 the 3 s howl's bar
  225009  Panic           N6 the flight's fear, 3 s: Magic, ends on any damage
  225010  Panic           H4 the same for 4 s
  225011  Lit Fuse        H2 a runner lights a pool, look only
  225012  Magma Spit      N7 his passive: 20% on a melee hit taken
  225013  Magma Spit      N7 the burn on the attacker: 1% a second a stack, 3 stacks at most, 30 s
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import creature_template_columns, procs_on, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_THREAT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    aura_text,
    boss_binding,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    MAG_SV_BOMB_STATE,
    MAG_SV_BREATH,
    MAG_SV_FEAR,
    MAG_SV_FEAR_STATE,
    MAG_SV_FRENZY,
    MAG_SV_FUSE,
    MAG_SV_NOVA,
    MAG_SV_SCORCHED,
    MAG_SV_SPIT_STACKS,
)

_D2 = 'Molten Core build D2 (Magmadar)'

MAGMADAR = 11982

# --- ids (MagmadarLogic.h: the same names; the test pins them) --------------------------------------------------------

SPELL_BOMB_MARK = 225000
SPELL_POOL_BURN = 225001
SPELL_FRENZY = 225002
SPELL_BREATH_BAR = 225003
SPELL_BREATH_HIT = 225004
SPELL_SCORCHED = 225005
SPELL_BURST_HIT = 225006
SPELL_BURST_LOOK = 225007
SPELL_HOWL_BAR = 225008
SPELL_PANIC = 225009
SPELL_PANIC_HEROIC = 225010
SPELL_FUSE_LOOK = 225011
SPELL_MAGMA_SPIT = 225012
SPELL_MAGMA_SPIT_BURN = 225013

# --- numbers (MagmadarLogic.h Tune: the test pins each pair) ----------------------------------------------------------

BOMB_MARK_MS = 4000
FRENZY_MS = 8000
FRENZY_HASTE_PCT = 150
FRENZY_SCALE_PCT = 20               # stock Enrage 19451's growth
BREATH_CAST_MS = 2000
SCORCHED_MS = 25000
SCORCHED_PCT = 50
HOWL_CAST_MS = 3000
PANIC_MS = 3000
PANIC_HEROIC_MS = 4000
SPIT_CHANCE_PCT = 20
SPIT_HUNDREDTHS = 100               # hundredths of a percent of the reference row, a second and stack
SPIT_TICK_MS = 1000
SPIT_MS = 30000
SPIT_STACKS = 3

SCRIPT_FLIGHT = 'spell_dungeon_straight_flight'         # DungeonKitFlight.h kStraightFlightScript
SCRIPT_REFFLAT = 'spell_dungeon_refflat_periodic'

# --- engine values (SharedDefines.h, SpellAuraDefines.h, SpellMgr.h) --------------------------------------------------

_DISPEL_MAGIC = 1
_DISPEL_ENRAGE = 9
_MECHANIC_FEAR = 5
_SCHOOL_MASK_FIRE = 1 << 2
_AURA_INTERRUPT_TAKE_DAMAGE = 0x00000002
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Molten Core drops it
_PROC_TAKEN_MELEE = 0x00000008 | 0x00000020     # a white swing or a melee class ability taken (stock 19449)
_PROC_HIT_NORMAL_OR_CRIT = 0x3

# Stock icons (client Spell.dbc).
_ICON_LAVA_BOMB = 37                # Lava Bomb 19411
_ICON_FRENZY = 957                  # Enrage 19451
_ICON_BREATH = 1197                 # Lava Breath 19272
_ICON_BURST = 937                   # Conflagration 19428
_ICON_PANIC = 134                   # Panic 19408
_ICON_SPIT = 31                     # Magma Spit 19449
_ICON_SPIT_BURN = 45                # Magma Spit 19450

_FIXED_PCT = f'{_D2}: a flat percent the design fixes, not a damage or healing value'
_REFFLAT_EXCLUDED = f'{_D2}: a percent of the reference health a stack, in hundredths, set by {SCRIPT_REFFLAT}'


# --- the creature -----------------------------------------------------------------------------------------------------

magmadar_11982 = creature_template_columns(MAGMADAR, **boss_binding(MAGMADAR))


# --- N1 Lava Bomb -----------------------------------------------------------------------------------------------------

bomb_mark_225000 = spell(
    id=SPELL_BOMB_MARK, name='Lava Bomb', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=BOMB_MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_LAVA_BOMB,
    notes=f'{_D2}, N1: 1 per 5 players (heroic 1 per 4), never the tank holding him; 4 s later a 4 yd pool lands where '
          'they stand. Living Bomb\'s State (SV 11840); the registry draws the pool\'s green ring round them.',
    raw_overrides=kit_raw('Molten rock gathers under you.', aura_text('Lava pools where you stand when this ends.'),
                          instant=True, SpellVisualID_1=MAG_SV_BOMB_STATE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

pool_burn_225001 = resolve_copy(
    SPELL_POOL_BURN, 'Lava Bomb', School.FIRE, 'The ground burns.',
    f'{_D2}, N1: 25% of the reference row every second in a pool (one ZoneSet for all of them), and on heroic once to '
    'a runner who sets one off. A copy of the resolve spell (Fire).',
    icon=_ICON_LAVA_BOMB,
)

# --- N3 Frenzy --------------------------------------------------------------------------------------------------------

frenzy_225002 = spell(
    id=SPELL_FRENZY, name='Frenzy', school=School.NORMAL, dispel=_DISPEL_ENRAGE, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=FRENZY_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=FRENZY_HASTE_PCT - 1,
                    die_sides=1, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=FRENZY_SCALE_PCT - 1,
                    die_sides=1, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D2}, N3: at 12 s of every loop, attacks 150% faster for 8 s. Stock Enrage 19451 without its Lava Breath '
          'every 4 s (its look, SV 5301). Dispel type Enrage: an enrage removal ends it early.',
    raw_overrides=kit_raw('Increases melee attack speed by $s1%.', 'Melee attack speed increased by $s1%.',
                          instant=True, SpellVisualID_1=MAG_SV_FRENZY),
)

# --- N4 Lava Breath, N5 Scorched --------------------------------------------------------------------------------------

breath_bar_225003 = cast_bar(
    SPELL_BREATH_BAR, 'Lava Breath', BREATH_CAST_MS, 'Breathes fire in front of the caster. Every pool of lava it '
    'touches detonates.',
    f'{_D2}, N4: the 2 s bar at 18 s of every loop. The registry\'s cone owns the hit; stock Lava Breath\'s SV 4062.',
    icon=_ICON_BREATH, visual=MAG_SV_BREATH, school=School.FIRE,
)

breath_hit_225004 = resolve_copy(
    SPELL_BREATH_HIT, 'Lava Breath', School.FIRE, 'Lava Breath.',
    f'{_D2}, N4: 60% of the reference row (the tank\'s row on the tank) in a 54 degree, 35 yd cone. A copy of the '
    'resolve spell (Fire).',
    icon=_ICON_BREATH,
)

scorched_225005 = spell(
    id=SPELL_SCORCHED, name='Scorched', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=SCORCHED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=SCORCHED_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_FIRE,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_BREATH,
    notes=f'{_D2}, N5: the breath leaves it on his tank: Fire damage taken +50% for 25 s, so the other tank takes the '
          'next one (the bots: a taunt swap entry at 1 stack). No dispel. The Immolate State (SV 4500).',
    raw_overrides=kit_raw('Fire damage taken increased.', 'Fire damage taken increased by $s1%.', instant=True,
                          SpellVisualID_1=MAG_SV_SCORCHED, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

burst_hit_225006 = resolve_copy(
    SPELL_BURST_HIT, 'Detonation', School.FIRE, 'A pool of lava detonates.',
    f'{_D2}, N4 and H1: 4% of the reference row a pool to the whole raid; the pools of one moment are one hit. A copy '
    'of the resolve spell (Fire).',
    icon=_ICON_BURST,
)

burst_look_225007 = self_visual(
    SPELL_BURST_LOOK, 'Detonation', MAG_SV_NOVA,
    f'{_D2}, N4 and H1: a pool goes, cast by a stalker on itself (Fire Nova Visual 19823\'s SV 5442). Look only.',
    icon=_ICON_BURST, school=School.FIRE,
)

# --- N6 Panic, H2, H4 -------------------------------------------------------------------------------------------------

howl_bar_225008 = cast_bar(
    SPELL_HOWL_BAR, 'Panic', HOWL_CAST_MS, 'Howls. Everyone then flees straight away from the caster.',
    f'{_D2}, N6: the 3 s howl at 7 s of every second loop. The script starts the flights. Stock Panic\'s SV 5299.',
    icon=_ICON_PANIC, visual=MAG_SV_FEAR, school=School.SHADOW,
)


def _panic(spell_id: int, duration_ms: int, yards: int, notes: str):
    """The flight's fear. No NO_IMMUNITIES: Fear Ward, Tremor Totem and Berserker Rage are its answer (ruling 22)."""
    s = spell(
        id=spell_id, name='Panic', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_FEAR,
        attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_FEAR, mechanic=_MECHANIC_FEAR,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_PANIC,
        notes=f'{_D2}, {notes}: everyone, his tank too, runs {yards} yd straight away from him ({SCRIPT_FLIGHT}, the '
              'kit\'s spline). Magic; any damage ends it. The Fear State (SV 336).',
        raw_overrides=kit_raw('Flees in terror. Any damage ends it.', aura_text('Fleeing in terror. Damage ends it.'),
                              instant=True, SpellVisualID_1=MAG_SV_FEAR_STATE, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_TAKE_DAMAGE | _AURA_INTERRUPT_CHANGE_MAP),
    )
    scripted_by(s, SCRIPT_FLIGHT)
    return s


panic_225009 = _panic(SPELL_PANIC, PANIC_MS, 21, 'N6')
panic_heroic_225010 = _panic(SPELL_PANIC_HEROIC, PANIC_HEROIC_MS, 28, 'H4 (heroic)')

fuse_look_225011 = self_visual(
    SPELL_FUSE_LOOK, 'Lit Fuse', MAG_SV_FUSE,
    f'{_D2}, H2 (heroic): a runner enters a pool and sets it off (Fire Blossom 19637\'s SV 5360 on the runner). Look '
    'only.',
    icon=_ICON_BURST, school=School.FIRE,
)

# --- N7 Magma Spit ----------------------------------------------------------------------------------------------------

magma_spit_burn_225013 = spell(
    id=SPELL_MAGMA_SPIT_BURN, name='Magma Spit', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=SPIT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=SPIT_HUNDREDTHS - 1,
                    die_sides=1, amplitude=SPIT_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_REFFLAT_EXCLUDED)],
    spell_icon_id=_ICON_SPIT_BURN,
    notes=f'{_D2}, N7 (s10 #26 A: 1% a second a stack): stock Magma Spit 19450 with its 30 s and its 3 stacks, the 75 '
          'Fire every 3 s turned into 1% of the reference row every second (100 hundredths, heroic the same). A stack '
          'puts the 30 s back. No dispel, as stock. The Immolate State (SV 4500).',
    raw_overrides=kit_raw('Burns the target.', 'Taking Fire damage every $t1 sec for each stack.', instant=True,
                          CumulativeAura=SPIT_STACKS, EffectMiscValueB_1=SPIT_HUNDREDTHS,
                          SpellVisualID_1=MAG_SV_SPIT_STACKS, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(magma_spit_burn_225013, SCRIPT_REFFLAT)

magma_spit_225012 = spell(
    id=SPELL_MAGMA_SPIT, name='Magma Spit', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=SPELL_MAGMA_SPIT_BURN, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SPIT,
    notes=f'{_D2}, N7: his passive (the script puts it on at the pull; D2\'s rev names it in '
          'creature_template_addon, where 19449 stood): 20% on a melee swing or '
          'ability that hits him to burn the attacker (225013). Its spell_proc row is the source of truth '
          '(ProcTypeMask and ProcChance match it). No look.',
    raw_overrides=kit_raw('Melee attackers may be burned by magma.', 'Melee attackers may be burned by magma.',
                          instant=True, ProcTypeMask=_PROC_TAKEN_MELEE, ProcChance=SPIT_CHANCE_PCT,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)
procs_on(magma_spit_225012, proc_flags=_PROC_TAKEN_MELEE, hit_mask=_PROC_HIT_NORMAL_OR_CRIT,
         chance=float(SPIT_CHANCE_PCT))
