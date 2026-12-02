"""
Uldaman build WP-D9: Archaedas (2748) and his walkers (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D9
and its kick and dispel table, s3.6, s3.8 (his chamber), s3.9 row 10, s3.10, s7 #10 A, #18 A, #22 A, #26 (i) (k) (l) A,
s10; build spec docs/dungeons/uldaman-rework.md "Archaedas", AR0-AR5, rulings 30, 31, 36, 37). WP-D9 owns this file
(its spells: kSpellsArchaedas 215070-215119 of modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h only;
ArchaedasLogic.h names the same ids and holds every number; his texts 4-6 and 11 and the Warder posts are the core SQL
rev rev_archaedas_uldaman.sql, which also drops the stock SmartAI of all five entries; lines 0-3 stay stock; 7-10 are
the hard mode's, D9H).

- 2748 Archaedas: boss_archaedas_rework (SmartAI off; the normal health of s3.6, 135,000 = HealthModifier 88.58 on the
  level 40 warrior base 1,524; the stun immunity set 1972 in place of his stock -93; INSTANCE_BIND with both assist
  flags; detection range 12; DamageModifier stock 2.7). Heroic 550,000 and the hard mode's 1,066,667 are WP-H's override
  and the script's (ArchaedasFight.h). His Stoned at reset is the script's (the stock row 0): the shared slice's copy
  214721 (instance.py), since stock 10255's FREEZE mechanic is in the 1972 set and AddAura refused it (R-2-S3).
- 7309 Earthen Custodian (32), 7077 Earthen Hallshaper (12), 7076 Earthen Guardian (6), 10120 Vault Warder (4):
  npc_uldaman_earthen_walker, a body Archaedas drives (SP "no earthen is attackable: they are hazards, not adds"; s7 #18
  A): SmartAI off, not selectable and not attackable (unit_flags 0x2 | 0x02000000, the kit helper's pair). Their addon
  aura Stoned 10255 stays (rule 41: the dormant look and immunity). These entries spawn only in his chamber (SELECT
  2026-11-27: map 70 only).
- 301255 the lane stalker (npc_uldaman_lane_stalker, NullCreatureAI): a passive helper (KIT_HELPER, the invisible
  stalker skin 11686) at each Shatterpoint (the burst's look) and under every second crack of a Warder (the crack's
  look). No heroic template (WP-H: do not list it in `extra=`).

Spells (every player hit ignores the caster's modifiers and is never reflected or redirected: rule 2; percents are of
the reference row, the tank row on the tank: rule 17). The kick table (s7 #9 A): Archaedas has no kickable cast;
Tremor's bar has InterruptFlags 0. The dispel table (s7 #10 A): Hardening is the Magic dispel expected; its petrify
cannot be dispelled (rule 27).

  215070  Wake the Hall            AR1 a woken statue's 3 s channel to him (look: SV 1843)
  215071  Marching Earthen         AR1 a lane's hit (resolve copy, Physical)
  215072  Shatterpoint             AR1b heroic: the burst (resolve copy, Nature)
  215073  Shatterpoint             AR1b the burst's look on the lane stalker (SV 1463)
  215074  Whirlwind                AR2 a Guardian's whirl look (a DUMMY aura, SV 8182: Whirlwind 17207's look)
  215075  Whirlwind                AR2 the whirl's tick (resolve copy, Physical)
  215076  Trample                  AR3 a Warder's trample (resolve copy, Physical)
  215077  Cracked Floor            AR3 the crack's tick (resolve copy, Nature)
  215078  Cracked Floor            AR3 the crack's look on the lane stalker (SV 14013, 8 s)
  215079  Tremor                   AR4 his 2.5 s bar (Nature, InterruptFlags 0; SV 858)
  215080  Tremor                   AR4 the 12 yd circle (resolve copy, Nature)
  215081  Hardening                AR5 the Magic slow (-15% a stack, 5 stacks; SV 68)
  215082  Hardened                 AR5 petrified 2 s (a stun; SV 2111)
  215083  Hardened                 AR5 the petrify's hit (script hit, Nature)
  215084-215119 spare.

Looks (V, s3.10, _visuals.py): never SV 13341 (Ground Fissure: draws nothing on a unit) or 861 (Crystal Gaze: a stun
pose on a player who must keep moving).
"""

from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    AR_CRACK_DUST,
    AR_HARDEN_SLOW,
    AR_HARDEN_STONE,
    AR_SHATTER,
    AR_TREMOR,
    AR_WAKE_BEAM,
    AR_WHIRL,
    DISPLAY_INVISIBLE_STALKER,
)

_D9 = 'Uldaman build WP-D9 (Archaedas)'

# --- constants (ArchaedasLogic.h; lib/test_uldaman_archaedas.py pins each against the header) ------------------------

ARCHAEDAS = 2748
EARTHEN_CUSTODIAN = 7309
EARTHEN_HALLSHAPER = 7077
EARTHEN_GUARDIAN = 7076
VAULT_WARDER = 10120
WALKERS = (EARTHEN_CUSTODIAN, EARTHEN_HALLSHAPER, EARTHEN_GUARDIAN, VAULT_WARDER)
LANE_STALKER = 301255               # UldamanRework.h NPC_LANE_STALKER
HEALTH_MODIFIER = 88.58             # UldamanRework.h HealthModifier::kArchaedas
LANE_WARN_MS = 3000                 # Tune::kLaneWarnMs (the statue's beam lasts the warning)
TREMOR_CAST_MS = 2500               # Tune::kTremorCastMs
CRACK_MS = 8000                     # Tune::kCrackMs
HARDENING_MS = 10000                # Tune::kHardeningMs (the script ends it; the aura's own 12 s is a backstop)
HARDENING_AURA_SLACK_MS = 1000      # Tune::kHardeningAuraSlackMs: the script sets 10 s left plus this (R-2-S3 M-2)
HARDENING_AURA_MS = 12000
HARDENING_MAX_STACKS = 5            # Tune::kHardeningMaxStacks
HARDENING_SLOW_PCT = 15             # Tune::kHardeningSlowPctPerStack
HARDENED_MS = 2000                  # Tune::kHardenedMs

_UNIT_FLAG_NON_ATTACKABLE = 0x00000002
_UNIT_FLAG_NOT_SELECTABLE = 0x02000000
_DEFENSE_MAGIC = 1
_DISPEL_MAGIC = 1
_MECHANIC_STUN = 12
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCRIPT_BP = 'Uldaman D9: the amount is the script\'s base point (a percent of the reference row), not a potency value'
_SLOW = 'Uldaman D9: a movement slow, not a damage or heal value'

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock DBC 2026-11-27)
_ICON_GROUND_TREMOR = 66            # Ground Tremor 6524 (also Awaken Earthen Dwarf 10259)
_ICON_WHIRLWIND = 83                # Whirlwind 17207
_ICON_PETRIFY = 148                 # Petrify 11020 (also Crystal Gaze 3635)
_ICON_SELF_DESTRUCT = 37            # Self Destruct 9874
_ICON_TRAMPLE = 168                 # Trample 5568

_HIT_ATTRS = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

creature_template_columns(ARCHAEDAS, **boss_columns('boss_archaedas_rework', HEALTH_MODIFIER))

for _walker in WALKERS:
    creature_template_columns(
        _walker, ScriptName='npc_uldaman_earthen_walker', AIName='',
        unit_flags=_UNIT_FLAG_NON_ATTACKABLE | _UNIT_FLAG_NOT_SELECTABLE,
    )

lane_stalker_301255 = creature_template(
    LANE_STALKER, 'Lane Stalker', **{
        **KIT_HELPER, 'minlevel': 40, 'maxlevel': 40, 'rank': 0, 'unit_class': 1,
        'ScriptName': 'npc_uldaman_lane_stalker',
    },
)
creature_model(LANE_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A player hit whose amount the script sets as the base point (CastCustomSpell bp0; DieSides 0, so the amount is
    exact): triggered, always hits, cannot crit, never reflected or redirected, ignores LoS and the caster's modifiers,
    DmgClass magic, no threat (D3's recipe, ironaya.py)."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_BP)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC,
                              **_HIT_ATTRS, **({'SpellVisualID_1': visual} if visual else {})),
    )


def _look_aura(spell_id: int, name: str, visual: int, duration_ms: int, notes: str, *, icon: int,
               school: School = School.NORMAL):
    """A lasting look: a DUMMY aura the script puts on a unit with AddAura (a walker, a stalker); the visual's state
    plays while it lasts. No effect, not dispellable, gone on a map change."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw('', '', instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- AR1 Wake the Hall -----------------------------------------------------------------------------------------------

wake_beam_215070 = spell(
    id=215070, name='Wake the Hall', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=LANE_WARN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_GROUND_TREMOR,
    notes=f'{_D9}, AR1: each statue he wakes channels this to him for the lane\'s 3 s warning (cast by the statue, '
          'triggered; D3\'s rune-stalker chain recipe), with emote 4 once a wake. Awaken Earthen Dwarf 10259\'s SV '
          '1843 (a SoulFunnel hand and a purple chain; V\'s alternate is the gold chain 10165). Look only.',
    raw_overrides=kit_raw('', '', instant=True, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=AR_WAKE_BEAM, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

marcher_hit_215071 = resolve_copy(
    215071, 'Marching Earthen', School.NORMAL, 'The stone marches over you.',
    f'{_D9}, AR1: a marcher\'s lane, a registry projectile line 3 yd wide tracking the walker at 4 yd/s: 40% (heroic '
    'and the hard mode 60%) of the reference row, the tank row on the tank, on each player it passes, and a knockback '
    'away from the lane that never leaves the floor (the script, s7 #26 (k) A). No Weakened (SP Penalty None). '
    'Registry tag 110. Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_TRAMPLE,
)

# --- AR1b Shatterpoints (heroic) -------------------------------------------------------------------------------------

shatterpoint_hit_215072 = resolve_copy(
    215072, 'Shatterpoint', School.NATURE, 'Two marching earthen collide and burst.',
    f'{_D9}, AR1b (heroic and the hard mode): where two lanes cross, when the second walker gets there and before '
    'either reaches its end (s7 #26 (l) A): a 10 yd circle drawn with the lanes and timed to the meeting, 70% of the '
    'reference row (the tank row on the tank); both walkers are gone. Registry tag 111. Copy of the resolve spell '
    '205001 (Nature).',
    icon=_ICON_SELF_DESTRUCT,
)
shatterpoint_look_215073 = self_visual(
    215073, 'Shatterpoint', AR_SHATTER,
    f'{_D9}, AR1b: the burst, cast by the lane stalker 301255 on itself at the crossing. Self Destruct 9874\'s SV '
    '1463.',
    icon=_ICON_SELF_DESTRUCT, school=School.NATURE,
)

# --- AR2 the Guardians' Patrol ---------------------------------------------------------------------------------------

whirl_look_215074 = _look_aura(
    215074, 'Whirlwind', AR_WHIRL, -1,
    f'{_D9}, AR2: a Guardian\'s whirl from 70% to the end of the fight (AddAura on the Guardian; the encounter\'s end '
    'removes it). Whirlwind 17207\'s SV 8182 (Whirlwind_State_Base, the spin anim 126: the Guardians are player-model '
    'dwarves); the stock spell is never cast (its weapon hits are not the spec\'s).',
    icon=_ICON_WHIRLWIND,
)
whirl_hit_215075 = resolve_copy(
    215075, 'Whirlwind', School.NORMAL, 'The Guardian\'s whirl cuts you.',
    f'{_D9}, AR2: the whirl, a lasting registry circle of 5 yd (heroic 6 yd) on each Guardian, a tick a second: 15% '
    '(heroic 25%) of the reference row, the tank row on the tank. No Weakened (lingering). Registry tag 112. Copy of '
    'the resolve spell 205001 (Physical).',
    icon=_ICON_WHIRLWIND,
)

# --- AR3 the Vault Warders -------------------------------------------------------------------------------------------

warder_hit_215076 = resolve_copy(
    215076, 'Trample', School.NORMAL, 'The Vault Warder tramples you.',
    f'{_D9}, AR3: a Warder\'s leg, a registry projectile band 12 yd wide (its 6 yd circle) tracking the Warder at 2 '
    'yd/s: 50% (heroic 75%) of the reference row, the tank row on the tank, and the lane\'s knockback. Registry tag '
    '113. Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_TRAMPLE,
)
crack_hit_215077 = resolve_copy(
    215077, 'Cracked Floor', School.NATURE, 'The floor cracks under the Warder\'s weight.',
    f'{_D9}, AR3: a crack every 2 yd behind each Warder, a lasting 3 yd registry circle for 8 s, a tick a second: 8% '
    '(heroic 12%) of the reference row. No slow, no Weakened. Registry tag 114. Copy of the resolve spell 205001 '
    '(Nature).',
    icon=_ICON_GROUND_TREMOR,
)
crack_look_215078 = _look_aura(
    215078, 'Cracked Floor', AR_CRACK_DUST, CRACK_MS,
    f'{_D9}, AR3: the crack\'s look under every second crack (AddAura on a lane stalker 301255 that lives 8 s). V\'s '
    'AR_CRACK_DUST (SV 14013; the alternate is the fire crack 90651, a 10.3 yd quad: too wide for a 3 yd crack). SV '
    '13341 (Ground Fissure) draws nothing on a unit: never wired.',
    icon=_ICON_GROUND_TREMOR,
)

# --- AR4 Tremor ------------------------------------------------------------------------------------------------------

tremor_bar_215079 = cast_bar(
    215079, 'Tremor', TREMOR_CAST_MS, 'Stamps, and the floor heaves around the caster.',
    f'{_D9}, AR4: his 2.5 s bar (every 15 s from 12 s; emote 5) beside the registry\'s 12 yd circle on him. Nature and '
    'not interruptible (InterruptFlags 0: he has no kickable cast). Ground Tremor 6524\'s SV 858 (his cast anim 32, '
    'the shake); the stock spell and its stun are never cast.',
    icon=_ICON_GROUND_TREMOR, visual=AR_TREMOR, school=School.NATURE,
)
tremor_hit_215080 = resolve_copy(
    215080, 'Tremor', School.NATURE, 'The floor heaves.',
    f'{_D9}, AR4: the 12 yd circle on him at the bar\'s end: 40% (heroic 60%) of the reference row, the tank row on '
    'the tank. No stun (stock flag 3), no Weakened. Registry tag 115. Copy of the resolve spell 205001 (Nature).',
    icon=_ICON_GROUND_TREMOR,
)

# --- AR5 Hardening ---------------------------------------------------------------------------------------------------

hardening_215081 = spell(
    id=215081, name='Hardening', school=School.NATURE, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=HARDENING_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                    base_points=-(HARDENING_SLOW_PCT + 1), die_sides=1,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SLOW)],
    spell_icon_id=_ICON_PETRIFY,
    notes=f'{_D9}, AR5: every 15 s (first at 6 s) on a random player, tank included: Magic, the expected dispel (the '
          'descriptor\'s dispel list, priority 2). -15% movement speed a stack (BasePoints -16, DieSides 1), one stack '
          'at the apply and one more every 2 s (the script, up to 5); at 10 s the script ends it with Hardened '
          '(215082) and its hit (215083); the aura\'s own 12 s is a backstop (the script sets the 10 s left plus 1 s '
          'at the apply and again at each stack: players update before creatures, so an aura of exactly the time left '
          'expired first and read as a dispel, R-2-S3 M-2). Dispelled: gone. Slow_Impact_Base\'s SV 68 (gray dust at '
          'the feet); SV 861 (Crystal Gaze) is a stun pose and is never wired.',
    raw_overrides=kit_raw('Turns an intruder slowly to stone.',
                          'Movement slowed, more every 2 sec. Turned to stone when it runs out.', CastingTimeIndex=1,
                          CumulativeAura=HARDENING_MAX_STACKS, SpellVisualID_1=AR_HARDEN_SLOW,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

hardened_215082 = spell(
    id=215082, name='Hardened', school=School.NATURE, dispel=0, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=HARDENED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, mechanic=_MECHANIC_STUN,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_PETRIFY,
    notes=f'{_D9}, AR5: Hardening ran out (not dispelled): petrified for 2 s (the shared loss-of-control rule; '
          'mechanic stun, so a stun break or an immunity answers it) with 215083. Not dispellable (s7 #10 A). '
          'Petrify 11020\'s SV 2111 (the gray tint).',
    raw_overrides=kit_raw('Turned to stone.', 'Turned to stone.', CastingTimeIndex=1, SpellVisualID_1=AR_HARDEN_STONE,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
hardened_hit_215083 = _script_hit(
    215083, 'Hardened', School.NATURE, 'The stone cracks you.',
    f'{_D9}, AR5: the petrify\'s hit: 20% (heroic and the hard mode 30%) of the reference row, the tank row on the '
    'tank. No Weakened (SP Penalty: the speed is the setback).',
    icon=_ICON_PETRIFY,
)
