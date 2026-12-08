"""
Dire Maul build WP-D3: Lethtendris (14327) with Pimgib (14349), East, normal and heroic
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D3 digest, s3.6; build spec
docs/dungeons/dire-maul-1-east.md "Lethtendris with Pimgib", LT1-LT11). WP-D3 owns this file: its spells sit in
kSpellsLethtendris 217370-217429 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h); LethtendrisLogic.h names
the same ids. The fight is boss_lethtendris_rework.cpp; the rev data/sql/updates/pending_db_world/
rev_lethtendris_dire_maul.sql drops both stock SmartAI scripts, her patrol and his follower row, moves Pimgib to the
Web, places the Web (GO 301499) and its Flow stalker (301640), and writes her lines.

- 14327 Lethtendris: boss_lethtendris_rework (boss_columns: SmartAI off, INSTANCE_BIND with both assist flags,
  detection 12); HealthModifier 186.35 = 415,001 on the level 57 paladin base 2,227 (s3.6, ruling 27; heroic 700,000 is
  WP-H's); her stock immunity set -251 kept (the build spec: stun immune, interrupts work).
- 14349 Pimgib: npc_pimgib_rework (SmartAI off); HealthModifier 2.316 = 5,001 on the level 56 base 2,159 (R1 B;
  heroic 8,000 is WP-H's); his stock immunity set -158 kept. He channels at the Web and never moves or melees.
- 301640 Web Flow: a kit helper on the Web (its DB spawn 3016400): channels the Flow's beam into Pimgib and wears the
  floor patch.

Spells. Her hits are a percent of the reference row (the tank row on the tank) through registry hits (resolve copies):
the script multiplies her three casts by Gorged (1 + 0.15 a stack), since a resolve copy ignores caster modifiers
(rule 2). The kick table (s3.5): her three bars are kickable (InterruptFlags 0x08, PreventionType 1) and cast
triggered past the school lockout (the Azuregos pattern): a kick never locks her Shadow school, she starts the next at
once. Come Back and Pimgib's Blast Wave are not kickable.

  217370  Void Bolt               LT2 the 3 s bar on the tank (kickable, Shadow), SV 758
  217371  Void Bolt               LT2 the hit: 40% / 50% x Gorged (resolve copy, Shadow)
  217372  Void Arc                LT3 the 2.5 s bar on a random player (kickable, Shadow)
  217373  Void Arc                LT3 the first hit: 25% / 30% x Gorged (resolve copy, Shadow), SV 8990
  217374  Void Arc                LT3 a jump's hit (resolve copy, Shadow; the look is 217375)
  217375  Void Arc                LT3 the jump's arc, player to player (SV 8990)
  217376  Shadow Bolt Volley      LT4 the 3 s bar (kickable, Shadow)
  217377  Shadow Bolt Volley      LT4 the hit on everyone: 15% / 20% x Gorged (resolve copy, Shadow), SV 2318
  217378  Gorged                  LT1 +15% damage done a stack, no cap (SV 4056)
  217379  The Flow                LT1 Pimgib's channel on her (SV 12657)
  217380  The Flow                LT1 the Web stalker's channel on Pimgib (SV 12657)
  217381  Withdrawal              LT7 +50% damage taken a stack spent, 20 s (script amount)
  217382  Arcane Missiles         LT8 one leak a second: 8% / 12% (resolve copy, Arcane), SV 271
  217383  Come Back, Pimgib       LT9 the 3 s summon bar (not kickable)
  217384  Blast Wave              LT6 Pimgib's 2 s bar (Fire, not kickable)
  217385  Blast Wave              LT6 the 10 yd circle's hit: 50% / 70% (resolve copy, Fire)
  217386  Blast Wave              LT6 the rider: -50% speed for 6 s
  217387  Blast Wave              LT6 the burst on Pimgib as it lands (SV 11220)
  217388  Starved                 LT10 heroic: the enrage's look on her (SV 870)
  217389  Starved                 LT10 heroic: the drain, 50% to everyone a second (resolve copy, Shadow)
  217390  The Web                 the Web's floor patch on the stalker (SV 90659, a State)
  217391-217429 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game). Void Arc uses LT_VOID_ARC (SV 8990;
SV 36 is WRONG) and the Missiles LT_MISSILES (SV 271; SV 262 is WRONG), as s3.10 rules.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT, ATTR3_ALWAYS_HIT, TARGET_UNIT_TARGET_ENEMY
from lib.dsl.dungeon_kit import self_visual
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    LT_BLAST_ALT,
    LT_FLOW,
    LT_GORGED,
    LT_MISSILES,
    LT_STARVED,
    LT_VOID_ARC,
    LT_VOID_BOLT,
    LT_VOLLEY,
    LT_WEB_FLOOR,
    LT_WITHDRAWAL,
)

LETHTENDRIS = 14327
PIMGIB = 14349
NPC_WEB_FLOW = 301640

# s3.6 (ruling 27): 415,000 on the class 2 level 57 base 2,227; Pimgib 5,000 (R1 B, was 20,000) on the level 56
# base 2,159. Heroic (700,000 and Pimgib 8,000 at level 60) is WP-H's override.
HEALTH_MODIFIER_LETHTENDRIS = 186.35
HEALTH_MODIFIER_PIMGIB = 2.316
# Her stock immunity set (-251: charm, fear, root, silence, sleep, stun, ... not interrupt), kept by the build spec.
IMMUNITY_LETHTENDRIS = -251

lethtendris_14327 = creature_template_columns(
    LETHTENDRIS, **boss_columns('boss_lethtendris_rework', HEALTH_MODIFIER_LETHTENDRIS,
                                CreatureImmunitiesId=IMMUNITY_LETHTENDRIS))

pimgib_14349 = creature_template_columns(
    PIMGIB, ScriptName='npc_pimgib_rework', AIName='', HealthModifier=HEALTH_MODIFIER_PIMGIB)

web_flow_301640 = creature_template(
    NPC_WEB_FLOW, 'Web Flow', **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_WEB_FLOW, display_id=DISPLAY_INVISIBLE_STALKER)

_D3 = 'Dire Maul build WP-D3 (Lethtendris with Pimgib)'

# The spell ids (LethtendrisLogic.h LethtendrisSpells: kSpellsLethtendris.first + n).
VOID_BOLT = 217370
VOID_BOLT_HIT = 217371
VOID_ARC = 217372
VOID_ARC_HIT = 217373
VOID_ARC_JUMP_HIT = 217374
VOID_ARC_LOOK = 217375
VOLLEY = 217376
VOLLEY_HIT = 217377
GORGED = 217378
FLOW = 217379
FLOW_WEB = 217380
WITHDRAWAL = 217381
MISSILES_HIT = 217382
COME_BACK = 217383
BLAST_WAVE = 217384
BLAST_WAVE_HIT = 217385
BLAST_WAVE_SLOW = 217386
BLAST_WAVE_LOOK = 217387
STARVED = 217388
STARVED_HIT = 217389
WEB_FLOOR = 217390

# LethtendrisLogic.h Tune: the bars, Gorged's step, Withdrawal, the rider.
VOID_BOLT_CAST_MS = 3000
VOID_ARC_CAST_MS = 2500
VOLLEY_CAST_MS = 3000
COME_BACK_CAST_MS = 3000
BLAST_WAVE_CAST_MS = 2000
GORGED_PCT_PER_STACK = 15
GORGED_STACK_LIMIT = 255
WITHDRAWAL_MS = 20000
BLAST_WAVE_SLOW_PCT = 50
BLAST_WAVE_SLOW_MS = 6000
FLOW_MS = 60000

_ATTR1_IS_CHANNELED = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00080000
_ATTR3_SUPPRESS_TARGET_PROCS = 0x00100000
_ATTR5_ALLOW_ACTION_DURING_CHANNEL = 0x00000001
_INTERRUPT_KICK = 0x08                      # SPELL_INTERRUPT_FLAG_INTERRUPT (the bots' kick check reads it too)
_PREVENTION_SILENCE = 1
_SCHOOL_MASK_ALL = 127
_MECHANIC_SNARE = 11
_SCRIPT_AMOUNT = f'{_D3}: the amount is set by the script (CastCustomSpell base point 0)'
_SCRIPT_PCT = f'{_D3}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-07).
_ICON_VOID_BOLT = 213           # Void Bolt 22709, Shadow Bolt Volley 14887
_ICON_CHAIN = 165               # Chain Lightning 421
_ICON_ARCANE_MISSILES = 225     # Arcane Missiles 5143
_ICON_BLAST_WAVE = 292          # Blast Wave 15744
_ICON_ENLARGE = 63              # Enlarge 22710
_ICON_DRAIN_MANA = 548          # Drain Mana 5138
_ICON_SUMMON_IMP = 215          # Summon Imp 688
_ICON_MANA_BURN = 212           # Mana Burn 11981


def _kickable_bar(spell_id: int, name: str, cast_ms: int, target: int, desc: str, notes: str, *, icon: int,
                  visual: int = 0):
    """One of her three loop casts: a named DUMMY bar with no effect of its own (the registry hit lands at the bar's
    finish), kickable (InterruptFlags 0x08) and silence-preventable (PreventionType 1), Shadow. Cast triggered
    (TRIGGERED_IGNORE_GCD) so a kick's school lockout never refuses the next one (Spell::CheckCast skips
    IsSpellProhibited for a triggered cast; Spell::EffectInterruptCast still interrupts it)."""
    raw = kit_raw(desc, InterruptFlags=_INTERRUPT_KICK, PreventionType=_PREVENTION_SILENCE,
                  AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- LT2-LT4 her loop -------------------------------------------------------------------------------------------------

void_bolt_217370 = _kickable_bar(
    VOID_BOLT, 'Void Bolt', VOID_BOLT_CAST_MS, TARGET_UNIT_TARGET_ENEMY, 'Hurls a bolt of the void at the enemy.',
    f'{_D3}, LT2: the first of her three casts, a 3 s bar on her target (the tank), in a loop with no pause. On the '
    'bar\'s finish the script hits the target for 40% (heroic 50%) of the reference row times Gorged (217371). '
    'Kickable with no school lockout (the interrupt list, priority 1, the last). Void Bolt 22709\'s look (V '
    'LT_VOID_BOLT, SV 758).',
    icon=_ICON_VOID_BOLT, visual=LT_VOID_BOLT,
)

void_bolt_hit_217371 = resolve_copy(
    VOID_BOLT_HIT, 'Void Bolt', School.SHADOW, 'Struck by a bolt of the void.',
    f'{_D3}, LT2: the bolt\'s hit on the bar\'s target (the tank row on the tank): 40% (heroic 50%) x (1 + 0.15 a '
    'Gorged stack), through a registry hit. Copy of the resolve spell 205006 (Shadow). No look of its own (the bar\'s '
    'missile).',
    icon=_ICON_VOID_BOLT,
)

void_arc_217372 = _kickable_bar(
    VOID_ARC, 'Void Arc', VOID_ARC_CAST_MS, TARGET_UNIT_TARGET_ENEMY, 'Arcs void energy through a group of enemies.',
    f'{_D3}, LT3: the second cast, a 2.5 s bar on a random player (the tank included; not the last one marked while '
    'anyone else stands). On the finish the arc strikes the target (217373) and jumps to up to two more players, '
    'each the nearest one not yet struck within 10 yd of the last (217374, the look 217375). Kickable with no school '
    'lockout (the interrupt list, priority 3, the first); the ranged keep a 10 yd Spread while she is fed.',
    icon=_ICON_CHAIN,
)

void_arc_hit_217373 = resolve_copy(
    VOID_ARC_HIT, 'Void Arc', School.SHADOW, 'Struck by a void arc.',
    f'{_D3}, LT3: the arc\'s first hit: 25% (heroic 30%) x Gorged, the tank row on the tank. Copy of the resolve spell '
    '205006 (Shadow). The arc from her to the target (V LT_VOID_ARC, SV 8990; SV 36 is WRONG, a blue chain lightning).',
    icon=_ICON_CHAIN, visual=LT_VOID_ARC,
)

void_arc_jump_hit_217374 = resolve_copy(
    VOID_ARC_JUMP_HIT, 'Void Arc', School.SHADOW, 'Struck by a void arc.',
    f'{_D3}, LT3: a jump\'s hit, the same 25% (heroic 30%) x Gorged. No look of its own (cast from her: the arc is '
    'drawn player to player by 217375).',
    icon=_ICON_CHAIN,
)

void_arc_look_217375 = spell(
    id=VOID_ARC_LOOK, name='Void Arc', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CHAIN,
    notes=f'{_D3}, LT3: the jump\'s arc, cast by the struck player on the next one (triggered, original caster her), '
          'as Hamhock\'s chain jump. Visual only (V LT_VOID_ARC, SV 8990).',
    raw_overrides=kit_raw('The void arc leaps.', instant=True, SpellVisualID_1=LT_VOID_ARC,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

volley_217376 = _kickable_bar(
    VOLLEY, 'Shadow Bolt Volley', VOLLEY_CAST_MS, TARGET_UNIT_CASTER, 'Hurls shadow bolts at every enemy.',
    f'{_D3}, LT4: the third cast, a 3 s bar. On the finish every player of the fight takes 15% (heroic 20%) x Gorged '
    '(217377). Kickable with no school lockout (the interrupt list, priority 2).',
    icon=_ICON_VOID_BOLT,
)

volley_hit_217377 = resolve_copy(
    VOLLEY_HIT, 'Shadow Bolt Volley', School.SHADOW, 'Struck by a shadow bolt.',
    f'{_D3}, LT4: the volley\'s hit on every player of the fight (the tank row on the tank). Copy of the resolve spell '
    '205006 (Shadow). Shadow Bolt Volley 17228\'s bolts (V LT_VOLLEY, SV 2318).',
    icon=_ICON_VOID_BOLT, visual=LT_VOLLEY,
)

# --- LT1 the Flow and Gorged -----------------------------------------------------------------------------------------

gorged_217378 = spell(
    id=GORGED, name='Gorged', school=School.ARCANE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=GORGED_PCT_PER_STACK - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_ENLARGE,
    notes=f'{_D3}, LT1: while Pimgib lives she gains a stack every 5 s (from 5 s after the pull or the summon), no '
          'design cap (CumulativeAura 255, rule 48: the client\'s counter): +15% damage done a stack (her melee); her '
          'three casts take the same factor in the script (the resolve copies ignore caster modifiers). Emote line 1 '
          'a stack; she grows 4% a stack (up to 15 stacks, the room). Stacks set by DungeonKit::AddStacks and '
          'reasserted every second (rule 25); all spent when Pimgib dies. Not dispellable or purgeable (the kick '
          'table). Enlarge 22710\'s look (V LT_GORGED, SV 4056, a State).',
    raw_overrides=kit_raw('Gorged on stolen magic.', 'Damage dealt increased by $s1%.', instant=True,
                          SpellVisualID_1=LT_GORGED, CumulativeAura=GORGED_STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)


def _flow_channel(spell_id: int, notes: str):
    """The Flow's beam: a 60 s channel the script recasts every second while it should run (60 s only caps a lost
    handle). IS_CHANNELED + NO_THREAT, ignores LoS, suppresses procs, always hits, ALLOW_ACTION_DURING_CHANNEL (Pimgib's
    Blast Wave bar does not break it), no interrupt flags (the Voone chain precedent). Drain Mana 5138's beam (V
    LT_FLOW, SV 12657)."""
    return spell(
        id=spell_id, name='The Flow', school=School.ARCANE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=FLOW_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_DRAIN_MANA, notes=notes,
        raw_overrides=kit_raw('Draws the ruin\'s magic along the web.', 'Fed by the Web.', CastingTimeIndex=1,
                              InterruptFlags=0, AuraInterruptFlags=0, ChannelInterruptFlags=0,
                              AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_SUPPRESS_TARGET_PROCS
                              | ATTR3_ALWAYS_HIT,
                              AttributesEx4=ATTR4_NO_CAST_LOG,
                              AttributesEx5=_ATTR5_ALLOW_ACTION_DURING_CHANNEL,
                              SpellVisualID_1=LT_FLOW),
    )


flow_217379 = _flow_channel(
    FLOW,
    f'{_D3}, LT1: Pimgib\'s channel on her while he lives (in and out of combat): the beam the group reads. The stacks '
    'are the script\'s (Gorged 217378), not this aura\'s.',
)

flow_web_217380 = _flow_channel(
    FLOW_WEB,
    f'{_D3}, LT1: the Web Flow stalker (301640) channels the same beam into Pimgib while he lives, so the beam runs '
    'from the Web through him to her.',
)

# --- LT7 Withdrawal, LT8 the leak, LT9 the summon --------------------------------------------------------------------

withdrawal_217381 = spell(
    id=WITHDRAWAL, name='Withdrawal', school=School.ARCANE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=WITHDRAWAL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=0,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_AMOUNT)],
    spell_icon_id=_ICON_MANA_BURN,
    notes=f'{_D3}, LT7: when Pimgib dies she casts it on herself for 20 s: +50% damage taken for every Gorged stack '
          'she had (the script sets the amount: 50 x the stacks spent; 0 when he died before the first stack; '
          'die_sides 0 so CalcValue adds no +1 to the script\'s base point). Her three casts stop; the leak (217382) '
          'runs; at the end she summons him back (217383). Not dispellable. The shipped skull State (V LT_WITHDRAWAL, '
          'SV 90506).',
    raw_overrides=kit_raw('Starved of the flow.', 'Damage taken increased by $s1%.', instant=True,
                          SpellVisualID_1=LT_WITHDRAWAL, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

missiles_hit_217382 = resolve_copy(
    MISSILES_HIT, 'Arcane Missiles', School.ARCANE, 'Struck by leaking arcane missiles.',
    f'{_D3}, LT8: during Withdrawal a missile a second at a random player (the tank included, the tank row): 8% '
    '(heroic 12%), not scaled by stacks, unavoidable (healer work). Copy of the resolve spell 205007 (Arcane). Arcane '
    'Missiles\' bolt (V LT_MISSILES, SV 271; SV 262 is WRONG).',
    icon=_ICON_ARCANE_MISSILES, visual=LT_MISSILES,
)

come_back_217383 = cast_bar(
    COME_BACK, 'Come Back, Pimgib', COME_BACK_CAST_MS, 'Calls the imp back to the Web.',
    f'{_D3}, LT9: as Withdrawal ends she casts it (yell line 3); on the finish Pimgib stands again at the Web at full '
    'health and the Flow starts from zero. Not interruptible (InterruptFlags 0, PreventionType 0: the kick table, '
    '"resummon by script"). Arcane: never her kickable Shadow.',
    icon=_ICON_SUMMON_IMP, school=School.ARCANE,
)

# --- LT6 Blast Wave (Pimgib) ------------------------------------------------------------------------------------------

blast_wave_217384 = cast_bar(
    BLAST_WAVE, 'Blast Wave', BLAST_WAVE_CAST_MS, 'Gathers fire to blast those who come near.',
    f'{_D3}, LT6: Pimgib\'s answer to a player within 8 yd while he channels: a 2 s bar (10 s cooldown), with the '
    'registry circle (10 yd on him, drawn with the bar) that owns the hit (217385). Not interruptible (the kick table: '
    'Pimgib none). His channel stays (ALLOW_ACTION_DURING_CHANNEL on the Flow).',
    icon=_ICON_BLAST_WAVE, school=School.FIRE,
)

blast_wave_hit_217385 = resolve_copy(
    BLAST_WAVE_HIT, 'Blast Wave', School.FIRE, 'Caught in the imp\'s blast wave.',
    f'{_D3}, LT6: the circle\'s hit on every player inside it (the tank row on the tank): 50% (heroic 70%) and the '
    'slow rider 217386. Copy of the resolve spell 205003 (Fire).',
    icon=_ICON_BLAST_WAVE,
)

blast_wave_slow_217386 = spell(
    id=BLAST_WAVE_SLOW, name='Blast Wave', school=School.FIRE, dispel=0, mechanic=_MECHANIC_SNARE,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=BLAST_WAVE_SLOW_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                    base_points=-(BLAST_WAVE_SLOW_PCT + 1), die_sides=1, mechanic=_MECHANIC_SNARE,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BLAST_WAVE,
    notes=f'{_D3}, LT6: the rider on every player the blast hits: -50% movement speed for 6 s (stock Blast Wave '
          '15744\'s slow; a slow, not a loss of control). Snare mechanic: freedom effects clear it. Dispel none.',
    raw_overrides=kit_raw('Movement slowed.', 'Movement speed reduced by $s1%.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

blast_wave_look_217387 = self_visual(
    BLAST_WAVE_LOOK, 'Blast Wave', LT_BLAST_ALT,
    f'{_D3}, LT6: the burst on Pimgib as the circle lands (V LT_BLAST_ALT, SV 11220; the registry circle is the '
    'telegraph). Visual only.',
    icon=_ICON_BLAST_WAVE, school=School.FIRE,
)

# --- LT10 Starved (heroic) --------------------------------------------------------------------------------------------

starved_217388 = spell(
    id=STARVED, name='Starved', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_MANA_BURN,
    notes=f'{_D3}, LT10 (heroic, ruling 22): at 210 s she says line 4 and wears this until she dies; every second the '
          'script drains every player of the fight (217389). The hard enrage. A DUMMY aura for the look (V LT_STARVED, '
          'SV 870). Not dispellable.',
    raw_overrides=kit_raw('Starved.', 'Draining the room.', instant=True, SpellVisualID_1=LT_STARVED,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

starved_hit_217389 = resolve_copy(
    STARVED_HIT, 'Starved', School.SHADOW, 'Drained by a starving sorceress.',
    f'{_D3}, LT10 (heroic): 50% of the reference row (the tank row on the tank) to every player of the fight every '
    'second after the enrage: the group dies in a few seconds. Copy of the resolve spell 205006 (Shadow).',
    icon=_ICON_MANA_BURN,
)

# --- The Web's floor patch --------------------------------------------------------------------------------------------

web_floor_217390 = spell(
    id=WEB_FLOOR, name='The Web', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DRAIN_MANA,
    notes=f'{_D3}: the Web Flow stalker wears it (the script casts it on the stalker while she lives): the Blackrock '
          'Depths web patch on the floor under the Web (V LT_WEB_FLOOR, SV 90659, a State). Visual only.',
    raw_overrides=kit_raw('The Web.', instant=True, SpellVisualID_1=LT_WEB_FLOOR, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
