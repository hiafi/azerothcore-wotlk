"""
Dire Maul build WP-D7: Magister Kalendris (11487), West, normal and heroic
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D7 digest, s3.6; build spec
docs/dungeons/dire-maul-2-west.md "Magister Kalendris", MK1-MK9). WP-D7 owns this file: its spells sit in
kSpellsKalendris 217720-217779 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h); KalendrisLogic.h names the
same ids. The fight is boss_magister_kalendris_rework.cpp; the rev data/sql/updates/pending_db_world/
rev_magister_kalendris_dire_maul.sql drops his stock SmartAI rows 0-6 (Dominate Mind with them, ruling 45) and writes
his lines.

- 11487 Magister Kalendris: boss_magister_kalendris_rework (boss_columns: SmartAI off, INSTANCE_BIND with both assist
  flags, detection 12); HealthModifier 69.62 = 170,012 on the level 60 mage base 2,442 (s3.6; heroic 380,000 is WP-H's);
  his stock immunity set -251 kept (stun immune, interrupts work: Mend is the kick).
- 301670 Shade of Kalendris: npc_dm_shade_of_kalendris, heroic only (summoned at 75%): his display (14384, half
  transparent), Shadowform, rooted and passive, never melees. Its health is his pool's (DungeonKit::SharedHealthPool,
  sized to his max), so its own HealthModifier only sets the bar's start; its heroic row is WP-H's.

Spells. His hits are a percent of the reference row (the tank row on the tank): Mind Blast through a registry hit (a
resolve copy), Pain and Mind Flay through the kit's spell_dungeon_refflat_periodic (hundredths per tick, heroic in
EffectMiscValueB; the engine multiplies a periodic tick by the stacks, so a doubled Pain at 2 stacks ticks twice as
hard). Every bar is cast triggered (TRIGGERED_IGNORE_GCD); only Mend is kickable (InterruptFlags 0x08, PreventionType 1;
Holy, so a kick's lockout lands on a school he never uses again: the D3 pattern).

  217720  Shadowform              MK1 the shape: 40% less Physical damage taken (SV 3619)
  217721  Magister                MK1 his own shape: 40% less magic damage taken
  217722  Shadowform              MK1 the 2 s bar into Shadowform
  217723  Dispel Shadowform       MK1 the 2 s bar into his own shape
  217724  Shadow Word: Pain       MK2 the DoT: 6% / 8% every 3 s, Magic, no end, a stack per heroic doubling
  217725  Shadow Word: Pain       MK4 the cleanse that ends a Pain (look only, SV 4343)
  217726  Mind Blast              MK5 the 2.5 s bar on a random player
  217727  Mind Blast              MK5 the hit: 30% / 40% plus 15% / 20% a Pain (resolve copy, Shadow, SV 3057)
  217728  Mend the Shade          MK6 the 3 s bar (Holy, kickable)
  217729  Mend the Shade          MK6 the heal landing on him (look only, SV 57)
  217730  Mind Flay               MK7 the 3 s channel on the tank: 15% / 20% a second and a 50% slow (SV 277)
  217731  Body and Shade           MK8 heroic: the Shade's 2 s bar before a trade of places
  217732  Body and Shade           MK8 heroic: the blink at each end of a trade (look only, SV 263)
  217733  Shadow Word: Pain       MK2-MK4 a Pain landing, spreading or jumping (look only, SV 71)
  217734-217779 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT, ATTR3_ALWAYS_HIT, TARGET_UNIT_TARGET_ENEMY
from lib.dsl.dungeon_kit import self_visual
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    IMMUNITY_BOSS_STUN,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_HUMANOID,
    boss_columns,
    heroic_entry,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_KALENDRIS,
    MK_BLAST,
    MK_DISPEL,
    MK_FLAY,
    MK_MEND,
    MK_PAIN,
    MK_SHADOWFORM,
    MK_TRADE,
)

KALENDRIS = 11487
NPC_SHADE = 301670

# s3.6: 170,000 on the class 2 level 60 base 2,442 (69.62 x 2,442 = 170,012). Heroic 380,000 is WP-H's override.
HEALTH_MODIFIER_KALENDRIS = 69.62
# His stock immunity set (-251: charm, fear, root, silence, sleep, stun, ... not interrupt), kept by the build spec.
IMMUNITY_KALENDRIS = -251
FLAGS_EXTRA_NO_XP = 0x40                    # CREATURE_FLAG_EXTRA_NO_XP: the Shade's death gives no XP (R-1-W n9)

kalendris_11487 = creature_template_columns(
    KALENDRIS, **boss_columns('boss_magister_kalendris_rework', HEALTH_MODIFIER_KALENDRIS,
                              CreatureImmunitiesId=IMMUNITY_KALENDRIS))

shade_301670 = creature_template(
    NPC_SHADE, 'Shade of Kalendris',
    **{**KIT_CREATURE, 'type': TYPE_HUMANOID, 'minlevel': 60, 'maxlevel': 60, 'rank': 1, 'unit_class': 2,
       'HealthModifier': HEALTH_MODIFIER_KALENDRIS, 'CreatureImmunitiesId': IMMUNITY_BOSS_STUN,
       'flags_extra': FLAGS_EXTRA_NO_XP, 'lootid': 0, 'ScriptName': 'npc_dm_shade_of_kalendris',
       'difficulty_entry_1': heroic_entry(NPC_SHADE)},
)
creature_model(NPC_SHADE, display_id=DISPLAY_KALENDRIS)

_D7 = 'Dire Maul build WP-D7 (Magister Kalendris)'

# The spell ids (KalendrisLogic.h KalendrisSpells: kSpellsKalendris.first + n).
SHADOWFORM = 217720
MAGISTER = 217721
SHIFT_SHADOW = 217722
SHIFT_MAGISTER = 217723
PAIN = 217724
PAIN_END = 217725
MIND_BLAST = 217726
MIND_BLAST_HIT = 217727
MEND = 217728
MEND_LOOK = 217729
MIND_FLAY = 217730
TRADE_BAR = 217731
TRADE_LOOK = 217732
PAIN_LOOK = 217733

# KalendrisLogic.h Tune.
SHIFT_CAST_MS = 2000
BLAST_CAST_MS = 2500
MEND_CAST_MS = 3000
TRADE_CAST_MS = 2000
FLAY_CHANNEL_MS = 3000
FLAY_TICK_MS = 1000
FLAY_SLOW_PCT = 50
PAIN_TICK_MS = 3000
SHAPE_CUT_PCT = 40
PAIN_HUNDREDTHS = (600, 800)                # kPainPct 6% / 8% a stack, every 3 s
FLAY_HUNDREDTHS = (1500, 2000)              # kFlayPctPerSec 15% / 20% a second
PAIN_STACK_LIMIT = 255                      # CumulativeAura: the client's counter; the script holds 128 (rule 48)

_ATTR1_IS_CHANNELED = 0x00000004
_INTERRUPT_KICK = 0x08                      # SPELL_INTERRUPT_FLAG_INTERRUPT (the bots' kick check reads it too)
_PREVENTION_SILENCE = 1
_DISPEL_MAGIC = 1
_DEFENSE_MAGIC = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCHOOL_MASK_PHYSICAL = 1
_SCHOOL_MASK_MAGIC = 126
_MECHANIC_SNARE = 11
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_SCRIPT_REFFLAT = ('Dire Maul: a percent of reference health in hundredths, set per tick by the kit\'s '
                   'spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn; the tank row on the tank)')
_SCRIPT_PCT = f'{_D7}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-07).
_ICON_SHADOWFORM = 217          # Shadowform 22917
_ICON_PAIN = 234                # Shadow Word: Pain 589
_ICON_MIND_BLAST = 95           # Mind Blast 8092
_ICON_MIND_FLAY = 548           # Mind Flay 15407
_ICON_HEAL = 682                # Lesser Heal 2050
_ICON_BLINK = 1499              # Blink 1953


def _bar(spell_id: int, name: str, cast_ms: int, school: School, desc: str, notes: str, *, icon: int,
         kickable: bool, target: int = TARGET_UNIT_CASTER, visual: int = 0):
    """A named DUMMY bar with no effect of its own (the script resolves it at the finish). `kickable`: InterruptFlags
    0x08 and PreventionType 1 (Mend only); cast triggered (TRIGGERED_IGNORE_GCD) so a kick's school lockout never
    refuses the next one (Spell::CheckCast skips IsSpellProhibited for a triggered cast)."""
    raw = kit_raw(desc, InterruptFlags=_INTERRUPT_KICK if kickable else 0,
                  PreventionType=_PREVENTION_SILENCE if kickable else 0, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _shape(spell_id: int, name: str, mask: int, notes: str, aura_desc: str, *, visual: int = 0):
    """MK1 a shape aura on him: 40% less damage taken from `mask`. Kept by the script (reasserted every second)."""
    raw = kit_raw('', aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                        base_points=-(SHAPE_CUT_PCT + 1), die_sides=1, misc_value=mask,
                        implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
        spell_icon_id=_ICON_SHADOWFORM, notes=notes, raw_overrides=raw,
    )


# --- MK1 the shapes ---------------------------------------------------------------------------------------------------

shadowform_217720 = _shape(
    SHADOWFORM, 'Shadowform', _SCHOOL_MASK_PHYSICAL,
    f'{_D7}, MK1: Shadowform, at the pull and every other 25 s: 40% less Physical damage taken (no immunity). In it he '
    'casts Pain, Mind Blast and Mind Flay and does not melee. Heroic from 75% the Shade wears it. Not dispellable. '
    'Shadowform 22917\'s look (V MK_SHADOWFORM, SV 3619).',
    'Physical damage taken reduced by $s1%.', visual=MK_SHADOWFORM,
)

magister_217721 = _shape(
    MAGISTER, 'Magister', _SCHOOL_MASK_MAGIC,
    f'{_D7}, MK1: his own shape, every other 25 s (and for good from heroic 75%): 40% less magic damage taken (no '
    'immunity). In it he casts Mend the Shade and melees. Not dispellable. No look (his own model).',
    'Magic damage taken reduced by $s1%.',
)

shift_shadow_217722 = _bar(
    SHIFT_SHADOW, 'Shadowform', SHIFT_CAST_MS, School.SHADOW, 'Gives himself to the shadow.',
    f'{_D7}, MK1: the 2 s bar during the last 2 s of his own shape (line 1). The shape changes on the clock at 25 s '
    'whatever became of the bar. Not interruptible.',
    icon=_ICON_SHADOWFORM, kickable=False,
)

shift_magister_217723 = _bar(
    SHIFT_MAGISTER, 'Dispel Shadowform', SHIFT_CAST_MS, School.HOLY, 'Steps out of the shadow.',
    f'{_D7}, MK1: the 2 s bar during the last 2 s of Shadowform (line 2). Not interruptible.',
    icon=_ICON_SHADOWFORM, kickable=False,
)

# --- MK2-MK4 Shadow Word: Pain ----------------------------------------------------------------------------------------

pain_217724 = spell(
    id=PAIN, name='Shadow Word: Pain', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=PAIN_HUNDREDTHS[0] - 1, die_sides=1, amplitude=PAIN_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_PAIN,
    notes=f'{_D7}, MK2: every 10 s in Shadowform (heroic from 75%: the Shade, on the same clock) on a random player '
          'without one, the tank included: 6% (heroic 8%) of the reference row every 3 s, a stack (spell_dungeon_'
          'refflat_periodic: hundredths, heroic in MiscValueB; the engine multiplies a tick by the stacks). Never ends '
          'on its own. Every 12 s each copies itself to the nearest player without one within 8 / 12 yd (MK3). Magic: '
          'a dispel takes every stack and the script decides (MK4, spell_dm_kalendris_pain): it jumps within 15 yd or '
          'ends; heroic it doubles (a stack each, held at 128). Removed any other way, the script puts it back. The '
          'script sets the stacks (DungeonKit::AddStacks; CumulativeAura 255, the client\'s counter).',
    raw_overrides=kit_raw('Shadow Word: Pain.', '$s1 Shadow damage every $t1 sec.', CastingTimeIndex=1,
                          DefenseType=_DEFENSE_MAGIC, CumulativeAura=PAIN_STACK_LIMIT,
                          EffectMiscValueB_1=PAIN_HUNDREDTHS[1], AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(pain_217724, _REFFLAT_PERIODIC, 'spell_dm_kalendris_pain')

pain_end_217725 = self_visual(
    PAIN_END, 'Shadow Word: Pain', MK_DISPEL,
    f'{_D7}, MK4: a dispel that ends a Pain: the cleanse on the freed player (V MK_DISPEL, SV 4343). Visual only.',
    icon=_ICON_PAIN, school=School.HOLY,
)

pain_look_217733 = spell(
    id=PAIN_LOOK, name='Shadow Word: Pain', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_PAIN,
    notes=f'{_D7}, MK2-MK4: a Pain landing (from him or the Shade), spreading or jumping (from the carrier to the next '
          'player), triggered. Visual only (V MK_PAIN, SV 71).',
    raw_overrides=kit_raw('Pain spreads.', instant=True, SpellVisualID_1=MK_PAIN, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- MK5 Mind Blast ---------------------------------------------------------------------------------------------------

mind_blast_217726 = _bar(
    MIND_BLAST, 'Mind Blast', BLAST_CAST_MS, School.SHADOW, 'Blasts the target\'s mind.',
    f'{_D7}, MK5: 12 s into Shadowform, every 12 s (heroic from 75%: the Shade): a 2.5 s bar on a random player, the '
    'tank included. On the finish the script hits the target (217727). Not interruptible (only Mend is).',
    icon=_ICON_MIND_BLAST, kickable=False, target=TARGET_UNIT_TARGET_ENEMY,
)

mind_blast_hit_217727 = resolve_copy(
    MIND_BLAST_HIT, 'Mind Blast', School.SHADOW, 'Struck by a blast of shadow.',
    f'{_D7}, MK5: the blast\'s hit on the bar\'s target (the tank row on the tank): 30% (heroic 40%) plus 15% (heroic '
    '20%) for every Pain in the group, no cap, through a registry hit. Copy of the resolve spell 205006 (Shadow). Mind '
    'Blast\'s look (V MK_BLAST, SV 3057).',
    icon=_ICON_MIND_BLAST, visual=MK_BLAST,
)

# --- MK6 Mend the Shade -----------------------------------------------------------------------------------------------

mend_217728 = _bar(
    MEND, 'Mend the Shade', MEND_CAST_MS, School.HOLY, 'Knits his shadow back into his flesh.',
    f'{_D7}, MK6: 4 s into his own shape, every 8 s, three a shape (heroic from 75%: every 8 s, no pause): a 3 s bar. '
    'On the finish he heals 4% of his maximum health plus 2% (heroic 3%) for every Pain in the group (heroic split: '
    'the shared pool). Kickable with no lasting lockout (cast triggered; the interrupt list, priority 1); a kick does '
    'not move the next one.',
    icon=_ICON_HEAL, kickable=True,
)

mend_look_217729 = self_visual(
    MEND_LOOK, 'Mend the Shade', MK_MEND,
    f'{_D7}, MK6: the heal landing on him (V MK_MEND, SV 57). Visual only (the script heals).',
    icon=_ICON_HEAL, school=School.HOLY,
)

# --- MK7 Mind Flay ----------------------------------------------------------------------------------------------------

mind_flay_217730 = spell(
    id=MIND_FLAY, name='Mind Flay', school=School.SHADOW, dispel=0, mechanic=_MECHANIC_SNARE,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=FLAY_CHANNEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=FLAY_HUNDREDTHS[0] - 1, die_sides=1, amplitude=FLAY_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_REFFLAT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                    base_points=-(FLAY_SLOW_PCT + 1), die_sides=1, mechanic=_MECHANIC_SNARE,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_MIND_FLAY,
    notes=f'{_D7}, MK7: every 8 s in Shadowform from 2 s into it (heroic from 75%: the Shade, on his tank): a 3 s '
          'channel on the tank, 15% (heroic 20%) of the tank row a second (spell_dungeon_refflat_periodic: '
          'hundredths, heroic in MiscValueB) and -50% movement speed while it runs. Not interruptible (the kick '
          'table: Mend only). Not dispellable. Mind Flay\'s beam (V MK_FLAY, SV 277).',
    raw_overrides=kit_raw('Flays the target\'s mind.', '$s1 Shadow damage every $t1 sec. Movement slowed by $s2%.',
                          CastingTimeIndex=1, DefenseType=_DEFENSE_MAGIC, InterruptFlags=0, ChannelInterruptFlags=0,
                          EffectMiscValueB_1=FLAY_HUNDREDTHS[1], SpellVisualID_1=MK_FLAY,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(mind_flay_217730, _REFFLAT_PERIODIC)

# --- MK8 heroic Body and Shade ----------------------------------------------------------------------------------------

trade_bar_217731 = cast_bar(
    TRADE_BAR, 'Body and Shade', TRADE_CAST_MS, 'The body and its shade trade places.',
    f'{_D7}, MK8 (heroic from 75%): the Shade\'s 2 s bar every 25 s; on the finish the two trade places (a blink at '
    'each end, 217732). Not interruptible.',
    icon=_ICON_BLINK, school=School.SHADOW,
)

trade_look_217732 = self_visual(
    TRADE_LOOK, 'Body and Shade', MK_TRADE,
    f'{_D7}, MK8 (heroic): the blink at each end of a trade, and the Shade tearing free (V MK_TRADE, SV 263). Visual '
    'only.',
    icon=_ICON_BLINK, school=School.SHADOW,
)
