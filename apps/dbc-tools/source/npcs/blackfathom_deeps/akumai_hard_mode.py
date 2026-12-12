"""
Blackfathom Deeps build D8H, The Void: Aku'mai's hard mode (heroic only)
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D8H, s3.7; build spec
docs/dungeons/blackfathom-deeps-rework.md "Hard mode: The Void", S:1276-1308). WP-D8H owns this file: its spells sit in
kSpellsVoid 221480-221539 (modules/mod-dungeon-bosses src/BlackfathomDeeps/BlackfathomDeepsRework.h; TheVoidLogic.h
names the same ids at the same offsets, lib/test_blackfathom_deeps_the_void.py pins both sides), its creatures share
Aku'mai's 301950-301956 with D8 (301952, 301953 and 301955 are D8H's; 301956 stays spare).

The Twilight Reliquary (gameobject_template 301580, `go_twilight_reliquary`, and its heroic-only spawn, guid 3015800,
on Kelris's dais) is hand SQL in the S0 rev (data/sql/updates/pending_db_world/rev_skeleton_blackfathom_deeps.sql):
dbc-tools has no gameobject table. Its two gossip pages (npc_text 900125 and 900126, RELIQUARY_TEXTS below) are hand
SQL in the D8H rev rev_the_void_blackfathom_deeps.sql. The engine side is akumai_hard_mode.cpp (the package inside
Aku'mai's AI, the Voidspawn, the Void Globule) and go_twilight_reliquary.cpp (the instance flag DATA_VOID_ARMED 100,
saved).

Creatures (level 60: the hard mode is heroic only, so these exist only at the heroic level; no heroic copy):
- 301952 Void Globule: raised by D8's wash, one a Shadow Seep stack washed, at the pool's rim, going for its washer
  (npc_void_globule_rework: slow, melee, a kickable Shadow Bolt). 5,000 health (warrior 60 basehp0 3052 x 1.6383).
- 301953 Voidspawn: one rises from each Cleansing Pool at her 50% (npc_voidspawn_rework). 25,000 health (warrior 60
  x 8.1914; the script also sets it). A demon in the stock Voidspawn 17981's look.
- 301955 Void Stalker: the invisible helper of the pour at the Portal of Aku'Mai and a Voidspawn's sinking look.

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's
resolve copies set it per target, the Shadow Bolt's by CastCustomSpell (base point 0, DungeonKit::RefFlatOn). The kick
table (s3.5): the Void Globule's Shadow Bolt is the hard mode's one kickable cast (Shadow, InterruptFlags 15, silence
prevention; bots priority 2); Void Blast and Void Cloud are must-land bars, as hers. Shadow Seep is never dispelled
(Dispel 0): the pools wash it.

  221480  Dark Protection     on her at 50%: 99% less damage taken (aura 87, every school), V VO_PROTECTION
  221481  Shadow Seep         the stack: 10% less maximum health (aura 133) and 25% more Shadow taken (aura 87) a stack
  221482  Void Blast          the 3 s mark bar (Shadow, must land)
  221483  Void Blast          a pass of the cone: resolve copy (Shadow)
  221484  Void Blast          the breath on her (V VO_BLAST, SV 7547)
  221485  Void Fang           the look on her victim (the stack is the script's)
  221486  Void Cloud          the 1 s bar (Shadow, must land)
  221487  Void Cloud          the black fog on her as it lands (SV_MURK, 3 s)
  221488  Void Spit           the bolt in flight (the stock Shadow Bolt missile, 20 yd/s)
  221489  Void Spit           the 4 yd circle: resolve copy (Shadow)
  221490  Void Puddle         a puddle's tick: resolve copy (Shadow)
  221491  Void Puddle         the shadow on the puddle's stalker (V VO_POOL_ALT)
  221492  Void Burst          a Void Globule's burst: resolve copy (Shadow)
  221493  Shadow Bolt         the Void Globule's kickable 2 s bolt at a random player (script amount)
  221494  Wreathed in Shadow  on her while the hard mode is armed (V VO_PROTECTION_ALT_2; stays through an evade)
  221495  Reliquary's Rite    the pour at the Portal of Aku'Mai (SV_MURK, on the stalker)
  221496  Voidspawn           the rise from a pool (V VO_BLAST)
  221497  Voidspawn           the sink back into a pool (V VO_BLAST, on the stalker)
  221498  Shadow Seep         the tenth stack: death (INSTAKILL)
  221499-221539 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR3_NOT_A_PROC,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TYPE_ELEMENTAL,
    TYPE_NOT_SPECIFIED,
    aura_text,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_VOID_GLOBULE,
    DISPLAY_VOIDSPAWN,
    SV_MURK,
    VO_BLAST,
    VO_POOL_ALT,
    VO_PROTECTION,
    VO_PROTECTION_ALT_2,
    VO_SEEP,
    VOID_GLOBULE_SCALE,
)

_D8H = "Blackfathom Deeps build WP-D8H (The Void)"

# --- ids (TheVoidLogic.h TheVoidSpells: kSpellSlice.first + n) --------------------------------------------------------

SPELL_DARK_PROTECTION = 221480
SPELL_SHADOW_SEEP = 221481
SPELL_VOID_BLAST = 221482
SPELL_VOID_BLAST_HIT = 221483
SPELL_VOID_BLAST_LOOK = 221484
SPELL_VOID_FANG = 221485
SPELL_VOID_CLOUD = 221486
SPELL_VOID_CLOUD_LOOK = 221487
SPELL_VOID_SPIT_LOB = 221488
SPELL_VOID_SPIT_HIT = 221489
SPELL_VOID_PUDDLE_HIT = 221490
SPELL_VOID_PUDDLE_LOOK = 221491
SPELL_VOID_BURST_HIT = 221492
SPELL_SHADOW_BOLT = 221493
SPELL_WREATHED = 221494
SPELL_RELIQUARY_POUR = 221495
SPELL_VOIDSPAWN_RISE = 221496
SPELL_VOIDSPAWN_SINK = 221497
SPELL_SEEP_DEATH = 221498
SPELLS_USED = 19

NPC_VOID_GLOBULE = 301952
NPC_VOIDSPAWN = 301953
NPC_VOID_STALKER = 301955
LEVEL = 60
WARRIOR_60_BASE_HEALTH = 3052           # creature_classlevelstats level 60 class 1 basehp0 (SELECT 2026-12-11)
VOID_GLOBULE_HEALTH = 5000              # TheVoidLogic.h Tune::kVoidGlobuleHealth
VOID_GLOBULE_HEALTH_MODIFIER = 1.6383   # ceil(3052 x 1.6383) = 5,001 (at least 5,000, within 5)
VOID_GLOBULE_SPEED = 0.6                # slow, as the Corrosive Globule
VOID_GLOBULE_SCRIPT = 'npc_void_globule_rework'
VOIDSPAWN_HEALTH = 25000                # Tune::kVoidspawnHealth (the script sets it too)
VOIDSPAWN_HEALTH_MODIFIER = 8.1914      # ceil(3052 x 8.1914) = 25,001
VOIDSPAWN_DAMAGE_MODIFIER = 4.0         # an elite add's melee (designer question; no spec number)
VOIDSPAWN_SPEED_WALK = 1.0
VOIDSPAWN_SPEED_RUN = 0.8               # it walks to the group: ranged have time to turn on it
VOIDSPAWN_SCRIPT = 'npc_voidspawn_rework'
TYPE_DEMON = 3

# --- numbers (TheVoidLogic.h Tune and akumai.py; the DT test pins them) -----------------------------------------------

DARK_PROTECTION_PCT = -99
SEEP_HEALTH_PCT = -10
SEEP_SHADOW_TAKEN_PCT = 25
SEEP_AURA_CAP = 9                       # the aura's stacks; the tenth ledger stack is death (the script)
BLAST_CAST_MS = 3000                    # akumai.py BLAST_CAST_MS (the Void kit swaps the spell, never the timing)
CLOUD_CAST_MS = 1000                    # akumai.py CLOUD_CAST_MS
CLOUD_LOOK_MS = 3000
LOB_SPEED = 20.0                        # akumai.py LOB_SPEED (AkumaiLogic.h Tune::kGlobSpeed)
BOLT_CAST_MS = 2000                     # Tune::kBoltCastMs
BOLT_RANGE_YD = 40.0                    # Tune::kBoltRangeYd
BOLT_SPEED = 20.0                       # the stock Shadow Bolt 686's missile speed
RISE_MS = 2000                          # Tune::kVoidspawnRiseMs

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_ATTR0_CANT_CANCEL = 0x80000000                     # Shadow Seep: the player cannot right-click it off
_ATTR1_AURA_STAYS_AFTER_COMBAT = 0x02000000         # the wreath: an evade keeps it
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_AURA_MOD_INCREASE_HEALTH_PERCENT = 133             # SpellAuraDefines.h SPELL_AURA_MOD_INCREASE_HEALTH_PERCENT
_EFFECT_INSTAKILL = 1                               # SpellEffects SPELL_EFFECT_INSTAKILL
_SCHOOL_MASK_ALL = 127
_INTERRUPT_FLAGS_ALL = 15                           # movement, pushback, interrupt, abort on damage: kickable
_PREVENTION_SILENCE = 1
_TARGET_DEST_DEST = 87
_TARGET_FLAG_DEST_LOCATION = 0x40
_MELEE_RANGE = 5.0
_SV_SHADOW_BOLT = 64                                # the stock Shadow Bolt 686's look (its missile)

_SCRIPT_EXACT = f'{_D8H}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-11).
_ICON_SHADOW_BOLT = 213             # Shadow Bolt 686
_ICON_VOID_BLAST = 1468             # Void Blast 27812
_ICON_VOID_ZONE = 1939              # Void Zone 30533 (its icon only, never its look)
_ICON_SHADOWFORM = 217              # Shadowform 15473 (Dark Protection, the wreath)
_ICON_PAIN = 234                    # Shadow Word: Pain 589 (Shadow Seep, Void Fang, the Spit, the puddles)

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the Reliquary's gossip pages (npc_text, hand SQL in rev_the_void_blackfathom_deeps.sql; the DT test pins the
# rev to these): number-free (rule 99). The option and its confirm are the script's (TheVoidLogic.h). -----------------

RELIQUARY_TEXT_OPEN = 900125
RELIQUARY_TEXT_ARMED = 900126
RELIQUARY_TEXTS = {
    RELIQUARY_TEXT_OPEN: ("A reliquary of black glass, still warm from Kelris's hands. The rite inside it is not "
                          "finished. A last word would wake what sleeps below."),
    RELIQUARY_TEXT_ARMED: ("The reliquary hums. Shadow runs from it toward the Portal of Aku'Mai, and something "
                           "below drinks it in."),
}


# --- helpers ----------------------------------------------------------------------------------------------------------

def _bar(spell_id: int, name: str, cast_ms: int, desc: str, notes: str, *, icon: int):
    """A named must-land cast bar on herself with no effect of its own (D8's BarLatch lands the mechanic at its end):
    InterruptFlags 0 and PreventionType 0, DefenseType 0, her swing timer untouched. Shadow."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=0, **_RAW_BAR)
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _state_aura(spell_id: int, name: str, visual: int, duration_ms: int, notes: str, *, icon: int,
                attributes_ex: int = ATTR1_NO_THREAT, desc: str = '', aura_desc: str = '', hidden: bool = True):
    """A look that lasts: a DUMMY aura the caster puts on itself (a State visual needs an aura to show), with
    `duration_ms` (-1: until removed). Shadow, Dispel none, no immunity stops it."""
    attributes = ATTR0_NO_IMMUNITIES | (ATTR0_DO_NOT_DISPLAY if hidden else 0)
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, SpellVisualID_1=visual, AttributesEx=attributes_ex,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- the adds and the stalker -----------------------------------------------------------------------------------------

_ADD_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS
_ADD_COLUMNS = {**KIT_CREATURE, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'unit_class': 1, 'unit_flags': 0,
                'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
                'AIName': '', 'flags_extra': _ADD_FLAGS_EXTRA}

void_globule_301952 = creature_template(
    NPC_VOID_GLOBULE, 'Void Globule',
    **{**_ADD_COLUMNS, 'type': TYPE_ELEMENTAL, 'rank': 0, 'speed_walk': VOID_GLOBULE_SPEED,
       'speed_run': VOID_GLOBULE_SPEED, 'HealthModifier': VOID_GLOBULE_HEALTH_MODIFIER, 'DamageModifier': 1.0,
       'ScriptName': VOID_GLOBULE_SCRIPT},
)
creature_model(NPC_VOID_GLOBULE, display_id=DISPLAY_VOID_GLOBULE, scale=VOID_GLOBULE_SCALE)

voidspawn_301953 = creature_template(
    NPC_VOIDSPAWN, 'Voidspawn',
    **{**_ADD_COLUMNS, 'type': TYPE_DEMON, 'rank': 1, 'speed_walk': VOIDSPAWN_SPEED_WALK,
       'speed_run': VOIDSPAWN_SPEED_RUN, 'HealthModifier': VOIDSPAWN_HEALTH_MODIFIER,
       'DamageModifier': VOIDSPAWN_DAMAGE_MODIFIER, 'ScriptName': VOIDSPAWN_SCRIPT},
)
creature_model(NPC_VOIDSPAWN, display_id=DISPLAY_VOIDSPAWN, scale=1.0)

void_stalker_301955 = creature_template(
    NPC_VOID_STALKER, 'Void Stalker',
    **{**KIT_HELPER, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED},
)
creature_model(NPC_VOID_STALKER, display_id=DISPLAY_INVISIBLE_STALKER, scale=1.0)

# --- Dark Protection (ruling 48, 54, 57) ------------------------------------------------------------------------------

dark_protection_221480 = spell(
    id=SPELL_DARK_PROTECTION, name='Dark Protection', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=DARK_PROTECTION_PCT, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SHADOWFORM,
    notes=f'{_D8H}: on her at 50% health (once a pull, tag 1044, emote 3): 99% less damage taken from every school, '
          'a visible buff (ruling 54: she never stops fighting; ruling 57: not an immunity, every effect lands). '
          'Removed by the fourth Voidspawn\'s death (or the encounter\'s end). Not dispellable or stealable. V '
          'VO_PROTECTION (SV 90956, the gray shroud).',
    raw_overrides=kit_raw('Draws the darkness close.',
                          aura_text('Shielded by the darkness. Slay the Voidspawn to break it.'), instant=True,
                          SpellVisualID_1=VO_PROTECTION, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Shadow Seep (the Void kit's stack) -------------------------------------------------------------------------------

shadow_seep_221481 = spell(
    id=SPELL_SHADOW_SEEP, name='Shadow Seep', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES | _ATTR0_CANT_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_INCREASE_HEALTH_PERCENT, base_points=SEEP_HEALTH_PCT,
               die_sides=0, implicit_target_a=TARGET_UNIT_CASTER),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
               base_points=SEEP_SHADOW_TAKEN_PCT, die_sides=0, misc_value=int(School.SHADOW),
               implicit_target_a=TARGET_UNIT_CASTER),
    ],
    spell_icon_id=_ICON_PAIN,
    notes=f'{_D8H}: the Void kit\'s stack (the Season of Discovery values): 10% less maximum health and 25% more '
          'Shadow damage taken a stack (the engine multiplies both by the stacks). D8\'s ledger is the truth, the aura '
          'follows it (rule 25); the aura stops at 9 (a tenth would leave no health); the tenth stack is death '
          '(221498, the script, tag 1045). Sources: Void Blast (a pass), Void Fang, Void Cloud, Void Spit, a Void '
          'Globule\'s burst. Not dispellable and not cancelable: 2 s in a Cleansing Pool washes it, a Void Globule a '
          'stack. The bots wash at 3 (every role). V VO_SEEP (SV 94007, the shadow dots).',
    raw_overrides=kit_raw('Shadow seeps into the flesh until washed away.',
                          aura_text('Seeped in shadow. Maximum health reduced and Shadow damage taken increased for '
                                    'each application. Wash it off in a Cleansing Pool.'), instant=True,
                          CumulativeAura=SEEP_AURA_CAP, SpellVisualID_1=VO_SEEP, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

seep_death_221498 = spell(
    id=SPELL_SEEP_DEATH, name='Shadow Seep', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_ACTIVE_DEFENSE | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=_EFFECT_INSTAKILL, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_PAIN,
    notes=f'{_D8H}: the tenth Shadow Seep stack (the spec: "ten Shadow Seep is death"): cast by her on the player '
          '(triggered), the script\'s Unit::Kill behind it. Tag 1045, the log line seep-death.',
    raw_overrides=kit_raw('The shadow takes all of you.', instant=True, SpellVisualID_1=VO_BLAST,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- the Void kit (SetKit at 50%): Void Blast, Void Fang, Void Cloud, Void Spit ---------------------------------------

void_blast_221482 = _bar(
    SPELL_VOID_BLAST, 'Void Blast', BLAST_CAST_MS, 'Takes aim and breathes shadow.',
    f'{_D8H}: the Void kit\'s Corrosive Blast (D8\'s timing and marks, heroic\'s two cones): a 3 s bar, the cone '
    'resolves as it ends (tag 1030). Shadow and must land (InterruptFlags 0, PreventionType 0).',
    icon=_ICON_VOID_BLAST,
)

void_blast_hit_221483 = resolve_copy(
    SPELL_VOID_BLAST_HIT, 'Void Blast', School.SHADOW, 'Caught in a breath of shadow.',
    f'{_D8H}: the cone\'s passes (heroic\'s 20% a pass, 60% over the breath, the tank row on the tank) and a Shadow '
    'Seep stack a pass. Copy of the resolve spell (Shadow).', icon=_ICON_VOID_BLAST,
)

void_blast_look_221484 = self_visual(
    SPELL_VOID_BLAST_LOOK, 'Void Blast', VO_BLAST,
    f'{_D8H}: the breath on her as the bar lands: V VO_BLAST (SV 7547, the stock Void Blast 27812\'s shadow '
    'fissure). Look only.', icon=_ICON_VOID_BLAST, school=School.SHADOW,
)

void_fang_221485 = spell(
    id=SPELL_VOID_FANG, name='Void Fang', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_MELEE_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_PAIN,
    notes=f'{_D8H}: the Void kit\'s Corrosive Bite: every 8 s (heroic\'s) on her victim in melee: a Shadow Seep stack '
          '(the script) and this look (V VO_SEEP, SV 94007). No damage of its own. Triggered: never a bar.',
    raw_overrides=kit_raw('Bites with fangs of shadow.', instant=True, SpellVisualID_1=VO_SEEP,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS),
)

void_cloud_221486 = _bar(
    SPELL_VOID_CLOUD, 'Void Cloud', CLOUD_CAST_MS, 'Exhales a cloud of shadow.',
    f'{_D8H}: the Void kit\'s Corrosive Cloud: every 30 s a 1 s bar; as it lands every player in the fight takes a '
    'Shadow Seep stack (the script; the group\'s unavoidable stack). Shadow and must land.', icon=_ICON_VOID_ZONE,
)

void_cloud_look_221487 = _state_aura(
    SPELL_VOID_CLOUD_LOOK, 'Void Cloud', SV_MURK, CLOUD_LOOK_MS,
    f'{_D8H}: the black fog on her for 3 s as the bar lands (SV_MURK 94120, the Kelris murk\'s BlackRadiationFog; a '
    'State look, so an aura). Look only.', icon=_ICON_VOID_ZONE,
)

void_spit_lob_221488 = spell(
    id=SPELL_VOID_SPIT_LOB, name='Void Spit', school=School.SHADOW,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
    spell_icon_id=_ICON_PAIN,
    notes=f'{_D8H}: the Void kit\'s glob in flight, cast by her (triggered) at a 4 yd circle\'s center (D8\'s launch '
          'delay at 20 yd/s). The stock Shadow Bolt 686\'s missile (SV 64). Look only (the hit is 221489).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=_SV_SHADOW_BOLT, Speed=LOB_SPEED,
                          Targets=_TARGET_FLAG_DEST_LOCATION, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

void_spit_hit_221489 = resolve_copy(
    SPELL_VOID_SPIT_HIT, 'Void Spit', School.SHADOW, 'Splashed by a bolt of shadow.',
    f'{_D8H}: the Void kit\'s Corrosive Spit circle (heroic\'s 40%, the tank row on the tank) and a Shadow Seep '
    'stack (tag 1032). Copy of the resolve spell (Shadow).', icon=_ICON_PAIN,
)

void_puddle_hit_221490 = resolve_copy(
    SPELL_VOID_PUDDLE_HIT, 'Void Puddle', School.SHADOW, 'Standing in shadow.',
    f'{_D8H}: each Void Spit leaves a 4 yd puddle that stays the whole fight (D8 caps 30; tag 1043): heroic\'s 2% of '
    'the reference row a second, the tank row on the tank. No stack. Copy of the resolve spell (Shadow).',
    icon=_ICON_PAIN,
)

void_puddle_look_221491 = _state_aura(
    SPELL_VOID_PUDDLE_LOOK, 'Void Puddle', VO_POOL_ALT, -1,
    f'{_D8H}: the shadow on a Void Puddle\'s stalker (D8\'s 301954) for its life (V VO_POOL_ALT, SV 90605, the '
    'shadow puddle State). Look only.', icon=_ICON_PAIN,
)

void_burst_hit_221492 = resolve_copy(
    SPELL_VOID_BURST_HIT, 'Void Burst', School.SHADOW, 'Splashed by a bursting globule of shadow.',
    f'{_D8H}: a Void Globule alive 10 s after it rose bursts (D8\'s heroic burst, the def\'s burstSpell): 20% of the '
    'reference row to every player in the fight, the tank row on the tank, and a Shadow Seep stack each. Copy of the '
    'resolve spell (Shadow).', icon=_ICON_PAIN,
)

# --- the Void Globule's Shadow Bolt (P1: the hard mode's one kickable cast) ------------------------------------------

shadow_bolt_221493 = spell(
    id=SPELL_SHADOW_BOLT, name='Shadow Bolt', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=BOLT_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=BOLT_RANGE_YD, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_SHADOW_BOLT,
    notes=f'{_D8H}: a Void Globule\'s 2 s bolt at a random player within 40 yd, the tank included: first 2 s after it '
          'rises, then every 6 s: 10% of the reference row, the tank row on the tank (the script\'s amount at the '
          'start). Kickable (InterruptFlags 15, silence prevention; bots priority 2; P1: the kick is the reward). '
          'Seep\'s Shadow taken applies. The stock Shadow Bolt 686\'s look and missile (SV 64, 20 yd/s).',
    raw_overrides=kit_raw('Hurls a bolt of shadow at an enemy.', SpellVisualID_1=_SV_SHADOW_BOLT, Speed=BOLT_SPEED,
                          InterruptFlags=_INTERRUPT_FLAGS_ALL, PreventionType=_PREVENTION_SILENCE,
                          **{k: v for k, v in RESOLVE_RAW.items() if k != 'CastingTimeIndex'}),
)

# --- the Reliquary's looks --------------------------------------------------------------------------------------------

wreathed_221494 = _state_aura(
    SPELL_WREATHED, 'Wreathed in Shadow', VO_PROTECTION_ALT_2, -1,
    f'{_D8H}: on her while the hard mode is armed (the Reliquary\'s use, its poll every 2 s, the package at the pull; '
    'off at an undo or her death). Stays through an evade (AURA_STAYS_AFTER_COMBAT). V VO_PROTECTION_ALT_2 (SV '
    '90902, the purple ghost; the designer\'s pick for shadow-wreathed). Look only.', icon=_ICON_SHADOWFORM,
    attributes_ex=ATTR1_NO_THREAT | _ATTR1_AURA_STAYS_AFTER_COMBAT, desc='Wreathed in shadow.',
    aura_desc=aura_text("Wreathed in shadow. Kelris's rite is finished."), hidden=False,
)

reliquary_pour_221495 = _state_aura(
    SPELL_RELIQUARY_POUR, "Reliquary's Rite", SV_MURK, -1,
    f'{_D8H}: the pour at the Portal of Aku\'Mai as the rite is finished: on the Void Stalker 301955 for its 15 s '
    'life (SV_MURK 94120, the black fog). Look only.', icon=_ICON_SHADOWFORM,
)

voidspawn_rise_221496 = self_visual(
    SPELL_VOIDSPAWN_RISE, 'Voidspawn', VO_BLAST,
    f'{_D8H}: a Voidspawn rising from its pool (2 s before it walks): V VO_BLAST (SV 7547, the shadow fissure). Look '
    'only.', icon=_ICON_SHADOWFORM, school=School.SHADOW,
)

voidspawn_sink_221497 = self_visual(
    SPELL_VOIDSPAWN_SINK, 'Voidspawn', VO_BLAST,
    f'{_D8H}: a dead Voidspawn sinking back into its pool (on a Void Stalker at the pool, 3 s; the pool refills to 8): '
    'V VO_BLAST. Look only.', icon=_ICON_SHADOWFORM, school=School.SHADOW,
)
