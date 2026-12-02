"""
Uldaman build WP-D8: the Stone Keepers (4857 x4, The Inheritance) and their trial controller (301250)
(.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D8 and its kick and dispel table, s3.6, s3.8, s3.9 row 9,
s3.10, s7 #5 A, #10 A, #11 A, #17 A, #25 A, #26 (j) A, #29 A, s10; build spec docs/dungeons/uldaman-rework.md "The Stone
Keepers", SK0-SK6, rulings 27, 28, 29, 36). WP-D8 owns this file (its spells: kSpellsStoneKeepers 215030-215069 of
modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h only; StoneKeepersLogic.h names the same ids and holds every
number; the texts 0-5 of 4857, the four per-guid SmartAI blocks dropped and the chest's gameobject rows are the core
SQL rev rev_stone_keepers_uldaman.sql).

- 4857 Stone Keeper (four spawns: 27554 north, 27555 east, 27794 west, 28368 south): boss_stone_keeper_rework, SmartAI
  off (the rev drops the per-guid blocks; the entry has none), the normal health of s3.6, 30,008 = HealthModifier 19.69
  on the level 40 warrior base 1,524 (spec 20,000 x1.5), the stun immunity set 1972 in place of the stock 0 (s7 #10 A),
  INSTANCE_BIND with both assist flags, detection range 12, DamageModifier stock 2.4. Loot and gold stay (s7 #29 A: the
  stones and trash rows kept; the Keepers' list is the chest's). Heroic 125,000 is WP-H's override (roles 4857 boss).
- 301250 the trial controller (npc_uldaman_trial_controller): an invisible passive helper the instance summons at the
  altar at the first wake; the registry owner and the descriptor (rule 31). Level 40 (the normal reference row of the
  Keepers' level). No heroic template (a helper).
- 301251 the Keepers' pedestal stalker (npc_uldaman_keeper_pedestal): an invisible passive helper the controller
  summons as a corpse's Core Burst caster and, on heroic, a dead Keeper's echo at its pedestal (s7 #26 (j) A); it
  despawns itself when its controller is gone. Taken from the spare creatures after 301250 (STAGE-D8 shared-file
  request: the UldamanRework.h enum). No heroic template.

Spells (every player hit ignores the caster's modifiers and is never reflected or redirected: rule 2; percents are of
the reference row, the tank row on the tank: rule 17). The kick table (s7 #9 A): no Keeper has a kickable cast; the bars
have InterruptFlags 0 and PreventionType 0. The dispel table (s7 #10 A): nothing here is dispelled or purged (Granite
Shell is an absorb to break; Inherited Core cannot be purged).

  215030  Trial of the Keepers      encounter 1115 / 1123's credit: a server-side DUMMY never cast
  215031  spare: the sleepers' stone is the shared slice's Stoned copy 214721 (instance.py, F-2e; Archaedas wears it
          too): a copy of Stoned 10255 with mechanic 0 and NO_IMMUNITIES, bound to the stock AuraScript
          spell_uldaman_stoned_aura (10255's FREEZE mechanic is in the stun-immune set 1972: RB-5)
  215032  Trample                   SK1 the 2 s bar
  215033  Trample                   SK1 the hit (resolve copy, Nature)
  215034  Trample                   SK1 the stomp (look, SV 8083)
  215035  Fault Line                SK2 the 2.5 s bar at a player
  215036  Fault Line                SK2 the hit (resolve copy, Nature)
  215037  Fault Line                SK2 the dust burst (look, SV 10703)
  215038  Boulder                   SK3 the rock in flight to its spot (look, a dest missile, SV 90809)
  215039  Boulder                   SK3 each player's split share (script hit, Nature)
  215040  Granite Shell             SK4 the absorb (every school; the amount by script, Health::kGraniteShell)
  215041  Granite Shell             SK4 the shell held 8 s: everyone (script hit, Nature)
  215042  Core Burst                SK0 the hit on the corpse's circle (resolve copy, Fire)
  215043  Core Burst                SK0 the burst on the corpse (look, SV 1463)
  215044  Inheritance               SK0 the core flying to the heir (look, a dest missile, SV 90811)
  215045  Inherited Core            SK0 the heir's cores, normal (a counter, 3 at most)
  215046  Inherited Core            SK6 heroic: +15% damage done per core (3 at most)
  215047-215069 spare.

Looks (V, s3.10, _visuals.py): never SV 1506 (a 0.5 yd rock) or 11147 (a bladestorm whirl).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import (
    creature_model,
    creature_template,
    creature_template_columns,
    spell,
)

from ._common import (
    ATTR0_NO_IMMUNITIES,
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
    DISPLAY_INVISIBLE_STALKER,
    SK_BOULDER,
    SK_CORE_BURST,
    SK_CORE_FLIGHT,
    SK_FAULT,
    SK_SHELL,
    SK_TRAMPLE,
)

_D8 = 'Uldaman build WP-D8 (the Stone Keepers)'

# --- constants (StoneKeepersLogic.h; lib/test_uldaman_keepers.py pins each against the header) ------------------------

STONE_KEEPER = 4857
TRIAL_CONTROLLER = 301250           # UldamanRework.h NPC_TRIAL_CONTROLLER
KEEPER_PEDESTAL = 301251            # StoneKeepersLogic.h NPC_KEEPER_PEDESTAL
HEALTH_MODIFIER = 19.69             # UldamanRework.h HealthModifier::kStoneKeeper (30,008 on 1,524)
TRAMPLE_CAST_MS = 2000              # Tune::kTrampleCastMs
FAULT_CAST_MS = 2500                # Tune::kFaultCastMs
SHELL_HOLD_MS = 8000                # Tune::kShellHoldMs
SHELL_MS = 10000                    # longer than the hold: the script removes it at 8 s (burst) or it breaks
BOULDER_SPEED = 12.0                # Tune::kBoulderMissileYdPerSec
CORE_SPEED = 8.0                    # Tune::kCoreMissileYdPerSec
CORE_PCT_PER_STACK = 15             # Tune::kCorePctPerStack (heroic)
MAX_CORES = 3                       # Tune::kMaxCores
STONED_STOCK = 10255

_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_TARGET_DEST_DEST = 87
_TARGET_FLAG_DEST_LOCATION = 0x40
_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_TYPE_NOT_SPECIFIED = 10
_FLAGS_EXTRA_NO_XP_TRIGGER = 0x40 | 0x80     # no XP, trigger (the Zul'Farrak Pyramid stalker's)
_SCRIPT_BP = 'Uldaman D8: the amount is the script\'s base point (a percent of the reference row), not a potency value'
_SCRIPT_ABSORB = 'Uldaman D8: the absorb is the script\'s base point (Health::kGraniteShell), not a potency value'
_FLAT_DONE = 'Uldaman D8: a flat +15% damage done per core on the heir, not a damage or heal value'

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock DBC 2026-11-27)
_ICON_TRAMPLE = 168                 # Trample 5568
_ICON_SELF_DESTRUCT = 37            # Self Destruct 9874
_ICON_STONEFORM = 93                # Stoneform 20594
_ICON_BOULDER = 2305                # Boulder 9483
_ICON_SHOCKWAVE = 2777              # Shockwave 46968
_ICON_TITANIC_SURGE = 47            # Titanic Surge 50983
_ICON_ALTAR = 691                   # Uldaman Sub-Boss Agro 11568

_HIT_ATTRS = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

creature_template_columns(STONE_KEEPER, **boss_columns('boss_stone_keeper_rework', HEALTH_MODIFIER))

trial_controller_301250 = creature_template(
    TRIAL_CONTROLLER, "Keepers' Trial", **{
        **KIT_HELPER, 'minlevel': 40, 'maxlevel': 40, 'rank': 0, 'unit_class': 1, 'type': _TYPE_NOT_SPECIFIED,
        'flags_extra': _FLAGS_EXTRA_NO_XP_TRIGGER, 'ScriptName': 'npc_uldaman_trial_controller',
    },
)
creature_model(TRIAL_CONTROLLER, display_id=DISPLAY_INVISIBLE_STALKER)

keeper_pedestal_301251 = creature_template(
    KEEPER_PEDESTAL, "Keeper's Pedestal", **{
        **KIT_HELPER, 'minlevel': 40, 'maxlevel': 40, 'rank': 0, 'unit_class': 1, 'type': _TYPE_NOT_SPECIFIED,
        'flags_extra': _FLAGS_EXTRA_NO_XP_TRIGGER, 'ScriptName': 'npc_uldaman_keeper_pedestal',
    },
)
creature_model(KEEPER_PEDESTAL, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int):
    """A player hit whose amount the controller sets as the base point (CastCustomSpell bp0; DieSides 0, so the amount
    is exact): triggered, always hits, cannot crit, never reflected or redirected, ignores LoS and the caster's
    modifiers, DmgClass magic, no threat (the Ironaya recipe)."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_BP)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC,
                              **_HIT_ATTRS),
    )


def _dest_look(spell_id: int, name: str, visual: int, speed: float, notes: str, *, icon: int):
    """A look flying from its caster to a spot (a dest missile, the Lost Dwarves' Arrow Volley shape with a Speed):
    DUMMY at the destination, no handler, triggered, never logged."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, Targets=_TARGET_FLAG_DEST_LOCATION, Speed=speed,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _core_aura(spell_id: int, heroic: bool):
    """SK0 / SK6: an Inherited Core per Keeper dead before the heir (the controller sets the stacks with
    DungeonKit::AddStacks and reasserts them every second: rule 25). Normal: a counter only; heroic: +15% damage done
    per core (ruling 29; every school: its melee; the controller's percent hits ignore caster modifiers and take the
    heir's multiplier from the script). Lasts the fight, not dispellable or purgeable, cannot be stolen."""
    if heroic:
        effect = Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                        base_points=CORE_PCT_PER_STACK, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                        implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FLAT_DONE)
        desc = ('The cores of the fallen Keepers burn within it.', 'Damage dealt increased by $s1% per core.')
        what = '+15% damage done per core (SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, every school)'
    else:
        effect = Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)
        desc = ('The cores of the fallen Keepers burn within it.', 'Carries the powers of the fallen Keepers.')
        what = 'a counter (the powers ride on it; no effect of its own)'
    return spell(
        id=spell_id, name='Inherited Core', school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[effect], spell_icon_id=_ICON_TITANIC_SURGE,
        notes=f'{_D8}, SK0 / SK6 ({"heroic" if heroic else "normal"}): one stack per Inherited Core on the heir, 3 at '
              f'most (the fourth Keeper): {what}. Put on by the controller at the wake, reasserted every second; gone '
              'at its death, evade or the trial\'s reset.',
        raw_overrides=kit_raw(*desc, instant=True, CumulativeAura=MAX_CORES, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- the credit ------------------------------------------------------------------------------------------------------

trial_credit_215030 = spell(
    id=215030, name='Trial of the Keepers', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ALTAR,
    notes=f'{_D8}: the encounter\'s credit (1115 normal, 1123 heroic; creditType 1, s7 #5 A: the four Keepers share '
          'entry 4857, so a kill credit would land on the first death). Never cast: at the fourth death the controller '
          'sends TRIAL_DONE and the instance credits it (DungeonKit::CreditEncounterBySpell, spell 215030) with slot 8 '
          'DONE, the east Temple Door and the chest. WP-H names it on the rows (credit_spell). '
          'ObjectMgr::LoadInstanceEncounters only needs the spell to exist. No effect.',
    raw_overrides=kit_raw('', instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- SK1 Trample -----------------------------------------------------------------------------------------------------

trample_bar_215032 = cast_bar(
    215032, 'Trample', TRAMPLE_CAST_MS,
    'Rears up to stamp the ground around it.',
    f'{_D8}, SK1: the 2 s bar (the south Keeper\'s power, and every heir\'s after it; first 4 s, every 10 s), the '
    'registry\'s 8 yd circle on the Keeper beside it (tag 100). Not interruptible (InterruptFlags 0, the kick table).',
    icon=_ICON_TRAMPLE,
)
trample_hit_215033 = resolve_copy(
    215033, 'Trample', School.NATURE, 'The ground heaves.',
    f'{_D8}, SK1 (and its heroic pedestal echo, SK5): everyone in the 8 yd circle: 40% (heroic 60%, +15% per Inherited '
    'Core on the heir\'s own) of the reference row, the tank row on the tank (rule 17). No Weakened (SP Penalty none). '
    'Copy of the resolve spell 205001 (Nature: armor never halves a percent hit).',
    icon=_ICON_TRAMPLE,
)
trample_look_215034 = self_visual(
    215034, 'Trample', SK_TRAMPLE,
    f'{_D8}, SK1: the stomp as the circle resolves, cast by its caster (the Keeper, a sleeper or a dead Keeper\'s '
    'pedestal stalker) on itself. Ground Slam\'s SV 8083 (a ring and a shake; SV 672 is a 1.1 yd crescent).',
    icon=_ICON_TRAMPLE,
)

# --- SK2 Fault Line --------------------------------------------------------------------------------------------------

fault_line_bar_215035 = spell(
    id=215035, name='Fault Line', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=FAULT_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SHOCKWAVE,
    notes=f'{_D8}, SK2: the 2.5 s bar at a random player, tank included (the east Keeper\'s power; first 6 s, every '
          '12 s; emote 2), the registry\'s 4 yd wide, 30 yd line from the Keeper through that player beside it, fixed '
          'at the bar\'s start (tag 101). Not interruptible (InterruptFlags 0, PreventionType 0); ignores LoS.',
    raw_overrides=kit_raw('Splits the floor toward an intruder.', InterruptFlags=0, PreventionType=0,
                          DefenseType=_DEFENSE_MAGIC, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
fault_line_hit_215036 = resolve_copy(
    215036, 'Fault Line', School.NATURE, 'The floor splits.',
    f'{_D8}, SK2 (and its heroic pedestal echo, SK5): everyone on the 4 x 30 yd line: 40% (heroic 60%, +15% per '
    'Inherited Core on the heir\'s own) of the reference row, the tank row on the tank. No Weakened. Copy of the '
    'resolve spell 205001 (Nature).',
    icon=_ICON_SHOCKWAVE,
)
fault_line_look_215037 = self_visual(
    215037, 'Fault Line', SK_FAULT,
    f'{_D8}, SK2: the dust burst as the line resolves, cast by its caster on itself. Shockwave 46968\'s SV 10703 '
    '(warrior_shockwave_area; the BM line marker shows the line itself).',
    icon=_ICON_SHOCKWAVE,
)

# --- SK3 Boulder -----------------------------------------------------------------------------------------------------

boulder_throw_215038 = _dest_look(
    215038, 'Boulder', SK_BOULDER, BOULDER_SPEED,
    f'{_D8}, SK3: the rock flying to the Stack\'s spot, launched by its caster (the Keeper, a sleeper or a pedestal '
    'stalker) so it lands as the 3 s Stack resolves (StoneKeepersLogic.h BoulderLaunchDelayMs, 12 yd/s). V\'s SV 90809 '
    '(SV 10996\'s 2 yd Boulder_Missile with the golem\'s cast anim 53; SV 1506 is a 0.5 yd rock). Look only.',
    icon=_ICON_BOULDER,
)
boulder_share_215039 = _script_hit(
    215039, 'Boulder', School.NATURE, 'The boulder lands.',
    f'{_D8}, SK3 (and its heroic pedestal echo): each player inside the 8 yd circle when it lands: 100% (heroic 140%) '
    'of the reference row split evenly, the tank row on the tank; one alone 75% on normal (the ceiling) and 140% on '
    'heroic; nobody inside: its target takes the share of one alone wherever it stands (STAGE-D8 designer '
    'question). No Weakened (a soak).',
    icon=_ICON_BOULDER,
)

# --- SK4 Granite Shell -----------------------------------------------------------------------------------------------

granite_shell_215040 = spell(
    id=215040, name='Granite Shell', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=SHELL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, base_points=0, die_sides=0,
                    misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_ABSORB)],
    spell_icon_id=_ICON_STONEFORM,
    notes=f'{_D8}, SK4: the north Keeper\'s power (and every heir\'s after it; first 10 s, every 20 s; emote 4), and '
          'on heroic the north pedestal\'s ward on the awake Keeper (SK5): cast by the Keeper on itself (triggered) '
          'with the absorb as its custom value: 6,000 (heroic 25,000; s3.6, the spec x1.5 / x4/3), every school; it '
          'takes no health damage while it holds. Broken: gone. Held 8 s: the controller removes it and 215041 bursts '
          'on everyone (the aura lasts 10 s so the 8 s check sees it). Not dispellable, purgeable or stealable '
          '(Dispel 0). Stoneform\'s SV 5787 (a tinted State; SV 8024 the bubble alternate).',
    raw_overrides=kit_raw('Encases itself in granite.', 'Absorbs damage. Break it, or it bursts.', instant=True,
                          SpellVisualID_1=SK_SHELL, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)
shell_burst_215041 = _script_hit(
    215041, 'Granite Shell', School.NATURE, 'The granite shell bursts.',
    f'{_D8}, SK4: a shell held its 8 s: 25% (heroic 35%) of the reference row on every player in the hall, the tank '
    'row on the tank (the group failure, once per shell). No Weakened.',
    icon=_ICON_STONEFORM,
)

# --- SK0 the Inheritance ---------------------------------------------------------------------------------------------

core_burst_hit_215042 = resolve_copy(
    215042, 'Core Burst', School.FIRE, 'The fallen Keeper\'s core bursts.',
    f'{_D8}, SK0: everyone in the 8 yd circle on a dying Keeper\'s corpse (every death but the last), 3 s after the '
    'crack (emote 1): 40% (heroic 60%) of the reference row, the tank row on the tank. No Weakened. Copy of the '
    'resolve spell 205001 (Fire, the stock Self Destruct\'s school; 9874 is never cast).',
    icon=_ICON_SELF_DESTRUCT,
)
core_burst_look_215043 = self_visual(
    215043, 'Core Burst', SK_CORE_BURST,
    f'{_D8}, SK0: the burst on the corpse, cast by the pedestal stalker summoned there. Self Destruct 9874\'s SV 1463 '
    '(a fire nova ring and an explosion).',
    icon=_ICON_SELF_DESTRUCT, school=School.FIRE,
)
core_flight_215044 = _dest_look(
    215044, 'Inheritance', SK_CORE_FLIGHT, CORE_SPEED,
    f'{_D8}, SK0: the core flying from the corpse to its heir, cast at the heir\'s spot by the corpse\'s stalker as '
    'the Core Burst goes off (a dest missile: a sleeper is immune to all, so a unit-targeted look would be refused); '
    'the heir wakes 3 s later. V\'s SV 90811 (SV 67\'s missile and impact without the hand kits; SV 11147 is a '
    'bladestorm whirl).',
    icon=_ICON_TITANIC_SURGE,
)
inherited_core_215045 = _core_aura(215045, heroic=False)
inherited_core_heroic_215046 = _core_aura(215046, heroic=True)
