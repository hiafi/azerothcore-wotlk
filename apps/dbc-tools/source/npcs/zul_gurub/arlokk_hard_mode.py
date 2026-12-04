"""
Zul'Gurub build WP-D5H: High Priestess Arlokk's hard mode, Bethekk (heroic only; .agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.5, s3.5 rule 32; build spec docs/dungeons/zul-gurub-rework.md "## High Priestess
Arlokk", "Hard mode", rulings 104 and 106-108, the Build spec's HM columns AR6, AR12-AR18). WP-D5H owns this file;
WP-S0 wrote the stub. The engine side is modules/mod-dungeon-bosses src/ZulGurub/arlokk_hard_mode.cpp (on D5's
ArlokkFight.h hooks), the pure rules ArlokkHardModeLogic.h (lib/test_zul_gurub_arlokk_hard_mode.py pins both sides).
Her four new lines (groups 14-17) are data/sql/updates/pending_db_world/rev_arlokk_hard_mode_zul_gurub.sql. The
trigger, the kill slot and the GM arming are S0's (the instance, the altar of Bethekk, `.dbtest zg hardmode arlokk
on`).

Bethekk is Arlokk's own body (ruling 104: "she dies and the loa takes the body"): the script sets the panther display
(_visuals DISPLAY_BETHEKK 15013 at BETHEKK_OBJECT_SCALE 1.5, the row's x2 making x3) and her max health; no new
creature for her. Phase 1 reuses D5's spells (the Shadow Burst at 50% through the hook, the hard enrage at 8:00).

- 301452 Shroud of Bethekk: the cloud's helper (AR16), on the invisible stalker skin, wearing the darkshade look.

Spells (the slice 215870-215899; 215883-215899 spare):

  215870  Bethekk               AR17 the loa's red ghost aura on the panther (SV 90901, look only)
  215871  Mark of Bethekk       AR14 the first Mark's color (SV 90903, CatMark red), 31 s
  215872  Mark of Bethekk       AR14 the second (SV 90904, blue)
  215873  Mark of Bethekk       AR14 the third (SV 90905, green)
  215874  Bethekk's Feast       AR15 the Gaze at 100: an outright kill of one Mark (INSTAKILL + lethal strike)
  215875  Fed                   AR15 +25% damage done a stack, 10 at most, the rest of the fight
  215876  Shroud of Bethekk     AR16 the carrier's tell for the 2 s warning
  215877  Shroud of Bethekk     AR16 the cloud's look on its helper (SV 10294, darkshade)
  215878  Shroud of Bethekk     AR16 the cloud's tick on the unmarked: resolve copy, Shadow (6% a second)
  215879  Shroud of Bethekk     AR16 the cloud's tick on a Mark hiding in it: 6% Shadow a second
  215880  Rend Flesh            AR17 the stacking bleed on Bethekk's tank: 2% a second a stack, 10 s, 10 stacks
  215881  Death of the Pack      AR12 HM: every prowler that dies, 5% Shadow to everyone fighting
  215882  Bethekk's Gaze        AR13 the Gaze as her aura's stack count (the power bar's fallback, KT-R)
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR0_DO_NOT_DISPLAY, ATTR0_NO_ACTIVE_DEFENSE, ATTR2_IGNORE_LINE_OF_SIGHT, \
    ATTR3_NOT_A_PROC, TARGET_UNIT_TARGET_ENEMY
from lib.dsl.registry import creature_model, creature_template, scripted_by, spell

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
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    AR_MARK_BLUE,
    AR_MARK_GREEN,
    AR_MARK_RED,
    AR_REND,
    AR_SHROUD,
    DISPLAY_INVISIBLE_STALKER,
    SV_GHOST_AURA_RED,
)

_D5H = "Zul'Gurub WP-D5H (Arlokk's hard mode, Bethekk)"

# --- ids (ArlokkHardModeLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) ---------

SPELL_BETHEKK_LOOK = 215870
SPELL_MARK_RED = 215871
SPELL_MARK_BLUE = 215872
SPELL_MARK_GREEN = 215873
SPELL_FEAST = 215874
SPELL_FED = 215875
SPELL_SHROUD_TELL = 215876
SPELL_SHROUD_LOOK = 215877
SPELL_SHROUD_HIT = 215878
SPELL_SHROUD_MARK_HIT = 215879
SPELL_REND = 215880
SPELL_PACK_DEATH = 215881
SPELL_GAZE_MIRROR = 215882

NPC_SHROUD = 301452

# --- numbers (ArlokkHardModeLogic.h Tune: the test pins each pair) ----------------------------------------------------

MARK_MS = 31000                     # Tune::kMarkAuraMs: the 30 s pass + 1 s (rule 31)
FED_PCT = 25                        # Tune::kFedPct
FED_CAP = 10                        # Tune::kFedCap
SHROUD_TELL_MS = 2500               # Tune::kShroudWarnMs 2 s + 0.5 s
SHROUD_HUNDREDTHS = 600             # Tune::kShroudPct 6
REND_TICK_HUNDREDTHS = 200          # Tune::kRendTickPct 2
REND_TICK_MS = 1000
REND_MS = 10000                     # Tune::kRendMs
REND_CAP = 10                       # Tune::kRendCap
PACK_DEATH_HUNDREDTHS = 500         # Tune::kPackDeathPct 5
GAZE_MAX = 100                      # Tune::kGazeMax: the mirror's stack count

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_EFFECT_INSTAKILL = 1               # SPELL_EFFECT_INSTAKILL (not in lib/dsl's EffectType subset)
_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_MECHANIC_BLEED = 15
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_TYPE_NOT_SPECIFIED = 10

_ICON_MARK = 538                    # Mark of Arlokk 24210
_ICON_RAVAGE = 108                  # Ravage 24213
_ICON_SHADOW = 234                  # Shadow Word: Pain 24212
_ICON_FRENZY = 95                   # Frenzy 8269
_ICON_TRANSFORM = 90                # Arlokk Transform 24190
_ICON_GAZE = _ICON_MARK

_REFFLAT_DAMAGE = 'spell_dungeon_refflat_damage'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_LETHAL_STRIKE = 'spell_dungeon_lethal_strike'
_SCRIPT_EXCLUDED = (f'{_D5H}: a percent of the reference row (hundredths in the value) through the kit\'s '
                    'spell_dungeon_refflat_damage / _periodic')
_DONE_EXCLUDED = f'{_D5H}: Fed is a flat +25% damage done a stack, not a damage value'

_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
)

# --- the creature -----------------------------------------------------------------------------------------------------

shroud_301452 = creature_template(
    NPC_SHROUD, 'Shroud of Bethekk',
    **{**KIT_HELPER, 'type': _TYPE_NOT_SPECIFIED, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_SHROUD, display_id=DISPLAY_INVISIBLE_STALKER)


# --- builders ---------------------------------------------------------------------------------------------------------

def _look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look a unit wears on itself (a State visual) until it despawns or the script takes it off. No dispel."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _mark(spell_id: int, visual: int, color: str):
    return spell(
        id=spell_id, name='Mark of Bethekk', school=School.SHADOW, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=MARK_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_MARK,
        notes=f'{_D5H}, AR14: phase 2, 1 player per 7 is marked (3 at 20), never Bethekk\'s tank, passed to new '
              f'players every 30 s (31 s, rule 31); this is the {color} one (VR: three colored CatMarks). Every beat '
              'a Mark in the open fills the Gaze by 1, a Mark inside a Shroud by 0.25; the Feast at 100 kills one. '
              'The bots read it as an eligibility set (the Shroud\'s Zone leaves the Marks out, its newest cloud is '
              'their Stack point). No dispel. Leaving Zul\'Gurub drops it.',
        raw_overrides=kit_raw('Bethekk hunts you.', 'Bethekk hunts you. Hide in the Shroud.', instant=True,
                              SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _hit(spell_id: int, name: str, hundredths: int, desc: str, notes: str, *, icon: int):
    """A percent Shadow hit of hers on one player (SCHOOL_DAMAGE), set at launch by spell_dungeon_refflat_damage (the
    tank row on the tank)."""
    s = spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_ACTIVE_DEFENSE,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, instant=True, **_RAW_HIT),
    )
    scripted_by(s, _REFFLAT_DAMAGE)
    return s


# --- AR17 Bethekk -----------------------------------------------------------------------------------------------------

bethekk_look_215870 = _look(
    SPELL_BETHEKK_LOOK, 'Bethekk', SV_GHOST_AURA_RED,
    f'{_D5H}, AR17: from her first death the loa wears her body: the panther (CDI 15013 at object scale 1.5, x3 in '
    'all, set by the script) with the red ghost aura (SV 90901, RedGhost_state), reasserted every beat. Look only.',
    icon=_ICON_TRANSFORM,
)

# --- AR14 the Marks ---------------------------------------------------------------------------------------------------

mark_red_215871 = _mark(SPELL_MARK_RED, AR_MARK_RED, 'red')
mark_blue_215872 = _mark(SPELL_MARK_BLUE, AR_MARK_BLUE, 'blue')
mark_green_215873 = _mark(SPELL_MARK_GREEN, AR_MARK_GREEN, 'green')

# --- AR15 the Feast ---------------------------------------------------------------------------------------------------

feast_215874 = spell(
    id=SPELL_FEAST, name='Bethekk\'s Feast', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_ACTIVE_DEFENSE | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=_EFFECT_INSTAKILL, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_RAVAGE,
    notes=f'{_D5H}, AR15: the Gaze at 100: she leaps (SV 29, D5\'s 215821) to one Mark, one in the open if there is '
          'one, and 0.5 s later kills them ("Bethekk feasts on $n!", group 16): an outright kill '
          '(SPELL_EFFECT_INSTAKILL, no absorb or reduction applies; spell_dungeon_lethal_strike kills a survivor '
          'after the hit; NO_IMMUNITIES, ALWAYS_HIT). A raise in place brings the player back. SV 802 on the '
          'victim.',
    raw_overrides=kit_raw('Bethekk feasts.', instant=True, SpellVisualID_1=AR_REND, **_RAW_HIT),
)
scripted_by(feast_215874, _LETHAL_STRIKE)

fed_215875 = spell(
    id=SPELL_FED, name='Fed', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=FED_PCT - 1,
                    die_sides=1, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_DONE_EXCLUDED)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D5H}, AR15: every Feast leaves Bethekk a stack, +25% damage done each, for the rest of the fight (the '
          'soft clock), 10 stacks at most (rule 26). Her percent hits ignore caster modifiers (rule 2), so it raises '
          'her melee (designer question 5). Reasserted each beat. No dispel.',
    raw_overrides=kit_raw('Bethekk has fed.', 'Damage done increased by $s1%.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG, CumulativeAura=FED_CAP),
)

# --- AR16 the Shroud of Bethekk ---------------------------------------------------------------------------------------

shroud_tell_215876 = spell(
    id=SPELL_SHROUD_TELL, name='Shroud of Bethekk', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=SHROUD_TELL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SHADOW,
    notes=f'{_D5H}, AR16: every 15 s a random unmarked player (not Bethekk\'s tank) carries the next cloud for 2 s '
          '(the registry\'s black 10 yd ring on them; the bots\' carrier walks it to a spot 15 yd from her, off the '
          'live clouds); it lands where they stand. The script takes it off at the landing. No dispel.',
    raw_overrides=kit_raw('', 'Darkness gathers on you. Where you stand, the Shroud will fall.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

shroud_look_215877 = _look(
    SPELL_SHROUD_LOOK, 'Shroud of Bethekk', AR_SHROUD,
    f'{_D5H}, AR16: the cloud\'s helper 301452 wears darkshade (Kil\'jaeden\'s Darkness pre-effect SV 10294, scale 5) '
    'for its 20 s, over the registry\'s black 10 yd disc. Look only.',
    icon=_ICON_SHADOW,
)

shroud_hit_215878 = resolve_copy(
    SPELL_SHROUD_HIT, 'Shroud of Bethekk', School.SHADOW, 'The darkness eats at you.',
    f'{_D5H}, AR16: the cloud as a lasting registry Zone (tag 305, 20 s, a tick every 1 s): 6% of the reference row '
    '(the tank row on a tank) to everyone inside who is not a Mark. A copy of the resolve spell (Shadow).',
    icon=_ICON_SHADOW,
)

shroud_mark_hit_215879 = _hit(
    SPELL_SHROUD_MARK_HIT, 'Shroud of Bethekk', SHROUD_HUNDREDTHS, 'The darkness hides you and eats at you.',
    f'{_D5H}, AR16: a Mark inside a cloud takes the same 6% of the reference row each beat (the script\'s, once per '
    'cloud they stand in, as the registry ticks the unmarked): hiding slows the Gaze and costs health (ruling 106). '
    'Shadow.',
    icon=_ICON_SHADOW,
)

# --- AR17 Rend Flesh --------------------------------------------------------------------------------------------------

rend_215880 = spell(
    id=SPELL_REND, name='Rend Flesh', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=REND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=REND_TICK_HUNDREDTHS - 1, die_sides=1, amplitude=REND_TICK_MS,
                    mechanic=_MECHANIC_BLEED, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_EXCLUDED)],
    spell_icon_id=_ICON_RAVAGE,
    notes=f'{_D5H}, AR17 (ruling 108): a stack on Bethekk\'s tank every 5 s, each 2% of the tank row a second '
          '(spell_dungeon_refflat_periodic, the engine multiplies by the stacks), every stack refreshing 10 s, 10 at '
          'most (rule 26); the bots swap at 3 (TauntSwapEntry 14515, 215880, 3), and a tank\'s stacks are gone by its '
          'next turn. The spec gives no number (designer question 6). A bleed, no dispel. SV 802.',
    raw_overrides=kit_raw('Rends the flesh.', 'Bleeding for $o1 over $d.', instant=True, SpellVisualID_1=AR_REND,
                          CumulativeAura=REND_CAP, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, **_RAW_HIT),
)
scripted_by(rend_215880, _REFFLAT_PERIODIC)

# --- AR12 HM Death of the Pack ----------------------------------------------------------------------------------------

pack_death_215881 = _hit(
    SPELL_PACK_DEATH, 'Death of the Pack', PACK_DEATH_HUNDREDTHS, 'A prowler\'s death echoes through the raid.',
    f'{_D5H}, AR12 HM (rulings 106, 107): every Zulian Prowler that dies in phase 1 deals 5% of the reference row to '
    'everyone fighting (45% a cycle at 20), beside its 50% Shadow Burst. Shadow.',
    icon=_ICON_SHADOW,
)

# --- AR13 the Gaze's mirror -------------------------------------------------------------------------------------------

gaze_mirror_215882 = spell(
    id=SPELL_GAZE_MIRROR, name='Bethekk\'s Gaze', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GAZE,
    notes=f'{_D5H}, AR13: the Gaze (0-100) is Bethekk\'s power bar (KT-R PowerMeter, energy); its stack count mirrors '
          'the value (the fallback if the client draws no non-mana bar on a boss frame: the playtest checks it). It '
          'never falls; the emote at 75 (group 15); the Feast at 100, then 0. Nothing it does on its own.',
    raw_overrides=kit_raw('', 'Bethekk sees the marked. At 100 she feasts.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG, CumulativeAura=GAZE_MAX),
)
