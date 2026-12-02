"""
Uldaman build WP-D4: the Obsidian Sentinel (7023) (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D4 and
its kick and dispel table, s3.6, s3.8, s3.9 row 5, s7 #5 A, #9 A, #10 A, #24 A, #26 (c) and (d) A; build spec
docs/dungeons/uldaman-rework.md "## Obsidian Sentinel", OS0-OS6, ruling 17). WP-D4 owns this file (its spells:
kSpellsSentinel 214870-214909 of modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h only; ObsidianSentinelLogic.h
names the same ids and holds every number; his texts and the dropped SmartAI are the core SQL rev
rev_obsidian_sentinel_uldaman.sql).

- 7023 the Obsidian Sentinel: a stock trash unit promoted to a boss (ruling 3; its one spawn is guid 29650, no other
  spawn of 7023 anywhere, SELECT 2026-11-27). Bound here (boss_obsidian_sentinel_rework, SmartAI off: the rev drops his
  three rows; the normal health of s3.6, 105,000 = HealthModifier 68.90 on the level 40 warrior base 1,524; stun
  immunity 1972; INSTANCE_BIND with both assist flags; detection range 12; the stock DamageModifier 2.4). Heroic
  346,667 is WP-H's override; encounter 1114 (kill credit 7023) is WP-H's row. His loot is WP-L-1's.
- 7209 Obsidian Shard: the stock shard, summoned only (by 7023's dropped Summon Obsidian Shard 10061; no spawn and no
  other summoner, SELECT 2026-11-27), so its template is the Sentinel's alone: level 40 (stock 35), HealthModifier
  2.6246 (4,000 on the level 40 base; the script sets the same and heroic's 16,000), its script
  npc_uldaman_obsidian_shard. Its template addon keeps Spell Reflection 9941 (20%; never edited, rule 40).
- 301225 Reforging Shard: a new combat add on the shard's display 3731 (no reflect, does not attack, rooted), 2,500
  (heroic 10,000, set by the script), faction 54 like the Sentinel, mechanical; its script channels Reforge.
  Heroic template: WP-H's `extra=`; its `difficulty_entry_1` is _common.heroic_entry (H's prediction; INT
  reconciles).
- 301226 Obsidian Scar (requested id, report): a passive helper on the invisible stalker skin for the looks (Rubble and
  the Pit, the Lance's far end). No script, no heroic template.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry sets each target's
number: a percent of the reference row, the tank row on a tank); every damage spell ignores the caster's modifiers
(rule 2). The kick table (s7 #9 A): Reconstitute is his one kickable cast and his only Arcane cast; the three bars
(Obsidian Slam, Splinter, Glass Lance) are Physical and cannot be interrupted; the hits and heals are triggered. The
Reforging Shard's Reforge (Nature) is its own unit's kick. Splintered is his own aura (not purgeable).

  214870  Directive: Destruction    OS1 the red glow on him (SV 6539)
  214871  Directive: Preservation   OS1 the blue glow (SV 6589)
  214872  Directive: Excavation     OS1 the amber glow (SV 6591)
  214873  Obsidian Slam             OS2 the 3 s bar (Physical, not interruptible; SV 8083)
  214874  Obsidian Slam             OS2 heroic: the 2.5 s bar
  214875  Obsidian Slam             OS2 the hit: resolve copy, Nature
  214876  Obsidian Slam             OS2b the stone shell's look on him (SV 13486)
  214877  Rubble                    OS2c the lasting tick: resolve copy, Nature
  214878  Pit                       OS3c the lasting tick: resolve copy, Nature
  214879  Trench                    OS4c the lasting tick: resolve copy, Nature
  214880  Rubble                    OS2c the sand pit look on a stalker (SV 90700)
  214881  Pit                       OS3c the smaller pit look (SV 90701)
  214882  Splinter                  OS3 the 2 s bar (Physical, not interruptible)
  214883  Splinter                  OS3a / OS3c the hurled shard (a missile look, SV 1783)
  214884  Splinter                  OS3a / OS3c the impact: resolve copy, Nature
  214885  Burrow                    OS3c the shard burrowing (SV 7473)
  214886  Splintered                OS5 on him: -5% damage done, -10% size a stack, 3 at most
  214887  Reforge                   OS3b the Reforging Shard's 15 s channel into him (Nature, kickable; SV 11399)
  214888  Reforge                   OS3b a second of it: the heal the script lands (HealBySpell)
  214889  Glass Lance               OS4 the 2.5 s bar (Physical, not interruptible)
  214890  Glass Lance               OS4a / OS4c the line: resolve copy, Arcane
  214891  Glass Lance               OS4 / OS6 the beam look (a 1.5 s channel; SV 9204)
  214892  Reconstitute              OS4b the 3 s Arcane cast (kickable)
  214893  Reconstitute              OS4b missed: the heal on him (the script's amount; SV 10040)
  214894  Obsidian Mirror           OS6 heroic: a relayed line, resolve copy, Arcane
  214895-214909 spare.

Looks (V, s3.10, s7 #27 A): SV 13341 (Ground Fissure) and 12851 (Repair) are never wired; Rubble and the Pit are the
shipped Zul'Farrak sand pits (OS_RUBBLE, OS_PIT), the Trench the BM line marker, Reforge Renewing Beam's SV 11399.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FACTION_SHADOWFORGE,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_MECHANICAL,
    boss_columns,
    heroic_entry,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_SHARD,
    OS_BURROW,
    OS_DONUT,
    OS_GLOW_AMBER,
    OS_GLOW_BLUE,
    OS_GLOW_RED,
    OS_LANCE,
    OS_PIT,
    OS_RECONSTITUTE,
    OS_REFORGE,
    OS_RUBBLE,
    OS_SLAM,
    OS_THROW,
)

_D4 = 'Uldaman build WP-D4 (the Obsidian Sentinel)'

# --- constants (ObsidianSentinelLogic.h; lib/test_uldaman_sentinel.py pins each against the header) ----------------

SENTINEL = 7023
OBSIDIAN_SHARD = 7209               # UldamanRework.h NPC_OBSIDIAN_SHARD
REFORGING_SHARD = 301225            # UldamanRework.h NPC_REFORGING_SHARD
SENTINEL_MARK = 301226              # ObsidianSentinelLogic.h NPC_SENTINEL_MARK (requested)
HEALTH_MODIFIER = 68.90             # UldamanRework.h HealthModifier::kObsidianSentinel
SHARD_LEVEL = 40
OBSIDIAN_SHARD_HEALTH_MODIFIER = 2.6246     # 4,000 on the level 40 warrior base 1,524 (Health::kObsidianShard)
REFORGING_SHARD_HEALTH_MODIFIER = 1.6404    # 2,500 (Health::kReforgingShard)
SLAM_CAST_MS = 3000                 # Tune::kSlamCastMs normal
SLAM_FAST_CAST_MS = 2500            # Tune::kSlamCastMs heroic
SPLINTER_CAST_MS = 2000             # Tune::kSplinterCastMs
LANCE_CAST_MS = 2500                # Tune::kLanceCastMs
RECONSTITUTE_CAST_MS = 3000         # Tune::kReconstituteCastMs
REFORGE_MS = 15000                  # Tune::kReforgeMs
LANCE_BEAM_MS = 1500                # Tune::kLanceBeamMs
SPLINTERED_STACKS = 3               # kSplinteredMaxStacks
SPLINTERED_DAMAGE_PCT = -5          # kSplinteredDamagePctPerStack
SPLINTERED_SCALE_PCT = -10          # kSplinteredScalePctPerStack
REFORGE_RANGE_YD = 40.0

_DEFENSE_MAGIC = 1
_PREVENTION_SILENCE = 1
_INTERRUPT_FLAGS_KICKABLE = 15                  # the whitemane.py / jergosh.py / revelosh.py recipe
_CHANNEL_INTERRUPT_KICK = 0x08                  # SpellDefines.h CHANNEL_INTERRUPT_FLAG_INTERRUPT (sneed.py)
_TARGET_DEST_DEST = 87                          # the zigris.py throw-at-a-point recipe
_TARGET_FLAG_DEST_LOCATION = 0x40
_ATTR1_IS_CHANNELED = 0x00000004                # SPELL_ATTR1_IS_CHANNELED
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # SharedDefines.h: a finished cast leaves his swing timer alone
_SCHOOL_MASK_ALL = 127
_FLAGS_EXTRA_NO_XP = 0x40
_SCRIPT_EXACT = 'the boss script sets the exact amount (a percent of the Sentinel\'s health)'

# Stock icons (Spell.dbc SpellIconID of the named spell, as the other dungeon files read them)
_ICON_GLOWY = 1479                  # Glowy (Green) 22577
_ICON_GROUND_SLAM = 2144            # Ground Slam 33525
_ICON_ROCK = 132                    # Cave In 36240 / Boulder Impact 46895
_ICON_THROW_ROCK = 2305             # Throw Rock 36645
_ICON_STONE = 93                    # Stoneform 20594
_ICON_ARCANE = 122                  # Arcane Explosion 1449
_ICON_BEAM = 3262                   # Beam Link 62881
_ICON_HEAL = 104                    # Heal 12039
_ICON_EARTH_SHOCK = 687             # Earth Shock 13728

_RAW_TRIGGERED_ATTRS = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

obsidian_sentinel_7023 = creature_template_columns(
    SENTINEL, **boss_columns('boss_obsidian_sentinel_rework', HEALTH_MODIFIER))

obsidian_shard_7209 = creature_template_columns(
    OBSIDIAN_SHARD, minlevel=SHARD_LEVEL, maxlevel=SHARD_LEVEL, HealthModifier=OBSIDIAN_SHARD_HEALTH_MODIFIER,
    ScriptName='npc_uldaman_obsidian_shard', AIName='')

reforging_shard_301225 = creature_template(
    REFORGING_SHARD, 'Reforging Shard', **{
        **KIT_CREATURE, 'faction': FACTION_SHADOWFORGE, 'type': TYPE_MECHANICAL, 'minlevel': SHARD_LEVEL,
        'maxlevel': SHARD_LEVEL, 'rank': 0, 'unit_class': 1, 'HealthModifier': REFORGING_SHARD_HEALTH_MODIFIER,
        'DamageModifier': 0.0, 'unit_flags': 0, 'flags_extra': _FLAGS_EXTRA_NO_XP, 'detection_range': 0.0,
        'RegenHealth': 0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
        'ScriptName': 'npc_uldaman_reforging_shard', 'difficulty_entry_1': heroic_entry(REFORGING_SHARD),
    },
)
creature_model(REFORGING_SHARD, display_id=DISPLAY_SHARD)

sentinel_mark_301226 = creature_template(
    SENTINEL_MARK, 'Obsidian Scar', **{**KIT_HELPER, 'minlevel': SHARD_LEVEL, 'maxlevel': SHARD_LEVEL, 'rank': 0,
                                       'unit_class': 1},
)
creature_model(SENTINEL_MARK, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _bar(spell_id: int, name: str, cast_ms: int, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A must-land bar (s7 #9 A): Physical, InterruptFlags 0 and PreventionType 0, so neither a kick nor a silence
    stops it and a kick of Reconstitute (Arcane) never locks it; no effect of its own (the registry shapes beside it are
    the hits); his swing timer is left alone."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _state(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look that lasts: a DUMMY state aura with no end of its own on its caster (the Sentinel's directive glow, a
    stalker's Rubble or Pit). Look only, not purgeable; the script removes it."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _heal(spell_id: int, name: str, school: School, desc: str, notes: str, *, target: int, visual: int = 0):
    """A heal whose exact amount the script sets (CastSpell base point 0, or HealBySpell with this SpellInfo):
    triggered, ignores the caster's modifiers, no threat."""
    raw = kit_raw(desc, instant=True, InterruptFlags=0, PreventionType=0, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=target,
                        potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=_ICON_HEAL, notes=notes, raw_overrides=raw,
    )


# --- OS1 the directives ----------------------------------------------------------------------------------------------

directive_destruction_214870 = _state(
    214870, 'Directive: Destruction', OS_GLOW_RED,
    f'{_D4}, OS1: the red glow on him while Destruction is in force (everything reaches further), with emote line 1. '
    'Glowy (Red) 22518\'s SV 6539 (V: the tint reads weakly on the obsidian skin, the flares carry it).',
    icon=_ICON_GLOWY)
directive_preservation_214871 = _state(
    214871, 'Directive: Preservation', OS_GLOW_BLUE,
    f'{_D4}, OS1: the blue glow while Preservation is in force (everything protects or repairs him), emote line 2. '
    'Glowy (Blue) 22576\'s SV 6589.',
    icon=_ICON_GLOWY)
directive_excavation_214872 = _state(
    214872, 'Directive: Excavation', OS_GLOW_AMBER,
    f'{_D4}, OS1: the amber glow while Excavation is in force (everything leaves a mark), emote line 3. Glowy '
    '(Orange) 22579\'s SV 6591.',
    icon=_ICON_GLOWY)

# --- OS2 Obsidian Slam -----------------------------------------------------------------------------------------------

obsidian_slam_214873 = _bar(
    214873, 'Obsidian Slam', SLAM_CAST_MS, 'The Sentinel brings its fists down.',
    f'{_D4}, OS2: the 3 s bar on himself, in a directive\'s slot. Its kind registers at the start for the directive in '
    'force: Destruction a 15 yd circle on him (everyone out), Preservation a donut 6 to 20 yd (in under it, or beyond '
    '20 yd), Excavation a 6 yd circle (Weakened) and then Rubble. Physical, not interruptible (s7 #9 A). Ground Slam '
    '33525\'s SV 8083 (precast anim 118, the ring; the BM disc carries the radius).',
    icon=_ICON_GROUND_SLAM, visual=OS_SLAM)
obsidian_slam_fast_214874 = _bar(
    214874, 'Obsidian Slam', SLAM_FAST_CAST_MS, 'The Sentinel brings its fists down.',
    f'{_D4}, OS2 heroic: the same bar in 2.5 s (SP Heroic: faster casts).',
    icon=_ICON_GROUND_SLAM, visual=OS_SLAM)
slam_hit_214875 = resolve_copy(
    214875, 'Obsidian Slam', School.NATURE, 'Stone crashes down around the Sentinel.',
    f'{_D4}, OS2: the Slam\'s hit at the bar\'s end, the tank included: Destruction and Preservation 40% (heroic 60%) '
    'of the reference row, no Weakened; Excavation 30% (heroic 45%) and Weakened; the tank row on the tank; times '
    'Splintered\'s factor (registry tag 62, Excavation 60). A copy of the resolve spell (Nature).',
    icon=_ICON_GROUND_SLAM)
slam_shockwave_look_214876 = self_visual(
    214876, 'Obsidian Slam', OS_DONUT,
    f'{_D4}, OS2b: the stone shell flung outward as the Preservation Slam lands, cast on himself (triggered). '
    'Kologarn\'s Shockwave 63783\'s SV 13486 (look unconfirmed, gap 10; alternate OS_DONUT_ALT). Look only.',
    icon=_ICON_GROUND_SLAM)

# --- Excavation's marks ----------------------------------------------------------------------------------------------

rubble_hit_214877 = resolve_copy(
    214877, 'Rubble', School.NATURE, 'Broken stone grinds underfoot.',
    f'{_D4}, OS2c: the 6 yd Rubble where he stood for the Excavation Slam, every 1 s while stood in: 5% (heroic 8%) of '
    'the reference row, the tank row on the tank, no Weakened; it crumbles at the switch to Destruction (registry tag '
    '61). A copy of the resolve spell (Nature).',
    icon=_ICON_ROCK)
pit_hit_214878 = resolve_copy(
    214878, 'Pit', School.NATURE, 'The ground gives way into a pit.',
    f'{_D4}, OS3c: the 5 yd Pit an Excavation shard leaves where it burrowed, as Rubble (tag 61). A copy of the '
    'resolve spell (Nature).',
    icon=_ICON_ROCK)
trench_hit_214879 = resolve_copy(
    214879, 'Trench', School.NATURE, 'A trench of broken glass and stone.',
    f'{_D4}, OS4c: the 4 yd Trench an Excavation Glass Lance (and on heroic each relay) cuts along its line, as Rubble '
    '(tag 61). The BM line marker is its look (SV 13341 is WRONG). A copy of the resolve spell (Nature).',
    icon=_ICON_EARTH_SHOCK)
rubble_look_214880 = _state(
    214880, 'Rubble', OS_RUBBLE,
    f'{_D4}, OS2c: Rubble\'s look on an Obsidian Scar 301226 stalker at the spot until the switch to Destruction. The '
    'shipped Zul\'Farrak sand pit (SV 90700, 12 yd across), beside the BM persistent marker (SV 13341 draws nothing: '
    'WRONG, never wired).',
    icon=_ICON_ROCK)
pit_look_214881 = _state(
    214881, 'Pit', OS_PIT,
    f'{_D4}, OS3c: the Pit\'s look on a stalker, as Rubble\'s: the smaller shipped sand pit (SV 90701, 8 yd across).',
    icon=_ICON_ROCK)

# --- OS3 Splinter ----------------------------------------------------------------------------------------------------

splinter_214882 = _bar(
    214882, 'Splinter', SPLINTER_CAST_MS, 'The Sentinel breaks a piece of itself away.',
    f'{_D4}, OS3: the 2 s bar on himself; a Splintered stack at its end. Destruction: hurled at the farthest player '
    '(s7 #24 A); Preservation: a Reforging Shard beside him (emote line 4 at the start); Excavation: hurled at a '
    'random player, tank included. Physical, not interruptible (s7 #9 A).',
    icon=_ICON_THROW_ROCK)
splinter_throw_214883 = spell(
    id=214883, name='Splinter', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_DO_NOT_DISPLAY,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
    spell_icon_id=_ICON_THROW_ROCK,
    notes=f'{_D4}, OS3a / OS3c: the hurled shard, a missile he casts (triggered) at the landing point as the bar ends '
          '(a dest cast, the zigris.py recipe). The stock Summon Obsidian Shard 10061\'s SV 1783 (its own look; '
          'unchecked whether a dest-only missile plays it). Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=OS_THROW, Speed=20.0, Targets=_TARGET_FLAG_DEST_LOCATION,
                          **_RAW_TRIGGERED_ATTRS),
)
splinter_hit_214884 = resolve_copy(
    214884, 'Splinter', School.NATURE, 'A shard of obsidian crashes down.',
    f'{_D4}, OS3a / OS3c: the 6 yd impact at the target\'s spot 2.5 s after the bar: Destruction 40% (heroic 55%), no '
    'Weakened, then an Obsidian Shard 7209 stands up there; Excavation 30% (heroic 45%) and Weakened, then a 5 yd Pit. '
    'The tank row on the tank; times Splintered\'s factor (registry tag 63, Excavation 60). A copy of the resolve '
    'spell (Nature).',
    icon=_ICON_THROW_ROCK)
burrow_look_214885 = self_visual(
    214885, 'Burrow', OS_BURROW,
    f'{_D4}, OS3c: the Excavation shard burrowing, cast by the Pit\'s stalker on itself as the Pit opens. Burrow '
    '26381\'s SV 7473 (dirt and rock spray). Look only.',
    icon=_ICON_ROCK)

# --- OS5 Splintered --------------------------------------------------------------------------------------------------

splintered_214886 = spell(
    id=214886, name='Splintered', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=SPLINTERED_DAMAGE_PCT, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded='Splintered: a flat -5% damage done per stack, not a damage or heal value'),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=SPLINTERED_SCALE_PCT,
                    die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded='Splintered: a size change, not a damage or heal value')],
    spell_icon_id=_ICON_STONE,
    notes=f'{_D4}, OS5: each Splinter (any directive) adds a stack (3 at most, DungeonKit::AddStacks): -5% damage done '
          'and 10% smaller a stack (the stock Splintered Obsidian 10072\'s look, its -60 physical gone). His melee by '
          'this aura; his registry hits ignore it, so the script scales their percents by the same factor. A finished '
          'Reconstitute clears it. His own aura (rule 8: no control effect), not purgeable, NO_IMMUNITIES.',
    raw_overrides=kit_raw('Pieces of the Sentinel break away.', 'Damage done reduced by $s1%. Smaller.', instant=True,
                          CumulativeAura=SPLINTERED_STACKS, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- OS3b Reforge (the Reforging Shard) ------------------------------------------------------------------------------

reforge_214887 = spell(
    id=214887, name='Reforge', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=REFORGE_RANGE_YD, duration_ms=REFORGE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BEAM,
    notes=f'{_D4}, OS3b: the Reforging Shard 301225 channels this into the Sentinel for up to 15 s (not triggered, so '
          'its own lockout or a silence refuses it); every second the script heals him 1% (heroic 1.5%) of his health '
          '(214888). Kickable: ChannelInterruptFlags 0x08 and PreventionType 1 (the sneed.py recipe), on the '
          'descriptor\'s interrupt list (caster 0, priority 2). Interrupted: normal the shard crumbles, heroic it '
          'stays as a mirror until killed. Nature: the shard\'s own unit, its own lockout. Renewing Beam 52011\'s SV '
          '11399 (the HealBeam chain from the shard to him; SV 12851 is WRONG).',
    raw_overrides=kit_raw('Mends the Obsidian Sentinel. Interrupt it, or break the shard.', 'Being reforged.',
                          CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=_CHANNEL_INTERRUPT_KICK,
                          PreventionType=_PREVENTION_SILENCE, SpellVisualID_1=OS_REFORGE,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)
reforge_heal_214888 = _heal(
    214888, 'Reforge', School.NATURE, 'The shard pours itself back into the Sentinel.',
    f'{_D4}, OS3b: one second of Reforge, 1% (heroic 1.5%) of the Sentinel\'s health from the Reforging Shard, the '
    'script\'s exact amount (HealBySpell with this SpellInfo: the shard is channelling). Up to N 15%, H 22.5% in all '
    '(a lasting setback).',
    target=TARGET_UNIT_TARGET_ANY)

# --- OS4 Glass Lance and Reconstitute --------------------------------------------------------------------------------

glass_lance_214889 = _bar(
    214889, 'Glass Lance', LANCE_CAST_MS, 'The Sentinel focuses a lance of light through its glassy body.',
    f'{_D4}, OS4 under Destruction and Excavation: the 2.5 s bar at a random player (tank included). Destruction: a 5 '
    'yd line from him through the target to the cavern wall (s7 #26 (c): a target with under 10 yd of floor behind it '
    'is swapped); Excavation: a 4 yd line to the target (Weakened), then a Trench. Heroic: each living shard relays it '
    '(OS6). Physical, not interruptible (s7 #9 A). The line and its relays register at the start (L44).',
    icon=_ICON_ARCANE)
lance_hit_214890 = resolve_copy(
    214890, 'Glass Lance', School.ARCANE, 'A lance of refracted light.',
    f'{_D4}, OS4a / OS4c: the line at the bar\'s end, the tank included: Destruction 40% (heroic 60%), no Weakened; '
    'Excavation 30% (heroic 45%) and Weakened; the tank row on the tank; times Splintered\'s factor (registry tag 64, '
    'Excavation 60). '
    'A copy of the resolve spell (Arcane).',
    icon=_ICON_ARCANE)
lance_beam_214891 = spell(
    id=214891, name='Glass Lance', school=School.ARCANE, dispel=0, mechanic=0, attributes=ATTR0_DO_NOT_DISPLAY,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=LANCE_BEAM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ARCANE,
    notes=f'{_D4}, OS4 / OS6: the lance\'s beam as it lands, cast (triggered) by an Obsidian Scar stalker at the '
          'line\'s far end at him, or at the shard that relays it (heroic), so the chain draws along the line (1.5 s). '
          'Arcane Beam 40639\'s SV 9204 (the WhiteBeam chain and the blue arcs State). Look only.',
    raw_overrides=kit_raw(CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=OS_LANCE, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)
reconstitute_214892 = spell(
    id=214892, name='Reconstitute', school=School.ARCANE, dispel=0, mechanic=0, cast_time_ms=RECONSTITUTE_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ARCANE,
    notes=f'{_D4}, OS4b: the Glass Lance under Preservation, turned on himself: a 3 s cast with emote line 5. Kickable '
          '(InterruptFlags 15, silence) and on the descriptor\'s interrupt list (priority 2). Arcane: no other cast of '
          'his is Arcane, so the kick\'s lockout locks nothing else (s7 #9 A). Finished: 214893 heals 8% (heroic 12%) '
          'of his health and Splintered is cleared. No effect of its own.',
    raw_overrides=kit_raw('The Sentinel turns its glass lance upon itself.', InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=_DEFENSE_MAGIC, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)
reconstitute_heal_214893 = _heal(
    214893, 'Reconstitute', School.ARCANE, 'The Sentinel knits itself back together.',
    f'{_D4}, OS4b missed: 8% (heroic 12%) of his health on himself (the script\'s base point, triggered) as '
    'Reconstitute finishes; the script also clears Splintered. Self Repair 44994\'s SV 10040 (a heal glow at the '
    'base).',
    target=TARGET_UNIT_CASTER, visual=OS_RECONSTITUTE)

# --- OS6 Obsidian Mirrors (heroic) -----------------------------------------------------------------------------------

mirror_hit_214894 = resolve_copy(
    214894, 'Obsidian Mirror', School.ARCANE, 'The shard throws the lance back at you.',
    f'{_D4}, OS6 heroic: a line Glass Lance relayed by a living shard (Obsidian or Reforging) to the player nearest '
    'it, the same kind and damage as the Lance (Destruction 60% to the wall, Excavation 45% and Weakened with a '
    'Trench), registered at the Lance\'s start, anchored on the shard (registry tag 65). A copy of the resolve spell '
    '(Arcane).',
    icon=_ICON_ARCANE)
