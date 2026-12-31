"""
Sunken Temple build D3, Morphaz (5719) and Hazzas (5722), normal and heroic
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D3, s3.6, s3.11 P1, P2, P7, P9, P13; build spec
docs/dungeons/sunken-temple-rework.md "Morphaz and Hazzas", S:757-925). WP-D3 owns this file: its spells sit in
223760-223859, its creatures in 302135-302144 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h);
MorphazHazzasLogic.h names the same ids at the same offsets (lib/test_sunk_morphaz_hazzas.py pins both sides).

- 5719 Morphaz: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity -325 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 50 base 2,215 x 153.499 =
  340,001 (the pool); the stock DamageModifier, level, rank and faction stay. The script puts him in the dream (phase
  2) and in his dream body (CDI 12820 at scale 0.667, VR) at every reset, and his corpse back in phase 1 as himself
  (rule 150); the spawn row stays phase 1 (rule 159).
- 5722 Hazzas: WP-S0's binding below, the same numbers; he leads the fight (the pool, the dream, every timer).
- 302135 Animate Flame: a fire's stalker (kit_helper, invisible), wearing the fire's look for its 40 s. No heroic
  template (scenery nobody targets).

One creature_template_columns call per entry (never declare it twice): D3 adds nothing to the two rows. The S0 rev
moves spawns 33657 and 33658 to the ring (kPairSpot, phase 1, no path, no formation); the D3 rev
(rev_morphaz_hazzas_sunken_temple.sql) drops their stock SmartAI rows and adds the texts. KT-ST's dreamer stand-in is
302124 (instance.py; StandInSpec::entry).

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's resolve
copies set it per target; the tank's breath is a script hit (CastCustomSpell base point 0, DungeonKit::RefFlatOn).
Nothing here carries a damage number. The kick table (s3.5): none. No dispel.

  223760  Dreaming             the dream: phase 2 (aura 261), +100% damage done, the ghost (SV 14991); 16 s, one more
                               than the kit's 15 s clock (rule 146)
  223761  Dream Overlay        its screen effect (382, the lit ring's 45% green); 16 s
  223762  Wake                 a clean wake's look (SV 58): Wake Up
  223763  Lucid Dreaming       Hazzas's 4 s bar (SV 15011)
  223764  On Fire!!            the marker of a player who stayed awake in a fire (15 s, the dream it skipped)
  223765  Corrupted Breath     Hazzas's 2 s bar (SV 7335)
  223766  Corrupted Breath     the Frontal's hit: resolve copy (Nature; tag 1450)
  223767  Corrupted Breath     the tank's hit: script hit (Nature; tag 1450)
  223768  Animate Flame        the 5 yd burst: resolve copy (Fire; tag 1451; SV 94143)
  223769  Animate Flame        the fire's ticks: resolve copy (Fire; tag 1451)
  223770  Animate Flame        the fire on its stalker (SV 90651; Flame Patch 35383 is never wired)
  223771  Eternal Slumber      Morphaz's 12 s bar
  223772  Eternal Slumber      the shell's look on Morphaz (SV 94118); 13 s, one more than the bar
  223773  Eternal Slumber      the burst: resolve copy (Nature; tag 1455)
  223774  Falling Rocks        the dream's circle: resolve copy (Physical; tag 1453; SV 94178)
  223775  Corrupted Breath     nobody awake, the breath on the sleepers: resolve copy (Nature; tag 1457)
  223776  Nightmare's Fury     heroic: +10% damage done a stack on both drakes, no cap (CumulativeAura 255)
  223777-223859 spare.

Visual ids are WP-V's, imported from ._visuals (MH_*). Every look is unconfirmed until seen in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR0_DO_NOT_DISPLAY, ATTR0_DO_NOT_LOG, ATTR1_NO_THREAT, RESOLVE_RAW
from lib.dsl.dungeon_kit import TARGET_UNIT_TARGET_ENEMY
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    MH_BREATH,
    MH_BURST,
    MH_CAVE_IN,
    MH_DREAM_BODY_CDI,
    MH_DREAM_BODY_SCALE,
    MH_DREAM_STATE,
    MH_FLAME,
    MH_LUCID,
    MH_SCREEN_EFFECT_LIT,
    MH_SHELL,
    MH_WAKE,
)

MORPHAZ = 5719
HAZZAS = 5722

morphaz_5719 = creature_template_columns(MORPHAZ, **boss_binding(MORPHAZ))
hazzas_5722 = creature_template_columns(HAZZAS, **boss_binding(HAZZAS))

_D3 = 'Sunken Temple build WP-D3 (Morphaz and Hazzas)'

# --- ids (MorphazHazzasLogic.h MorphazHazzasSpells: kSpellSlice.first + n) -------------------------------------------

SPELL_DREAMING = 223760
SPELL_DREAM_OVERLAY = 223761
SPELL_DREAM_WAKE = 223762
SPELL_LUCID_DREAMING = 223763
SPELL_ON_FIRE = 223764
SPELL_CORRUPTED_BREATH = 223765
SPELL_CORRUPTED_BREATH_HIT = 223766
SPELL_CORRUPTED_BREATH_TANK = 223767
SPELL_ANIMATE_FLAME_HIT = 223768
SPELL_ANIMATE_FLAME_FIRE = 223769
SPELL_ANIMATE_FLAME_LOOK = 223770
SPELL_ETERNAL_SLUMBER = 223771
SPELL_SLUMBER_SHELL = 223772
SPELL_SLUMBER_BURST = 223773
SPELL_FALLING_ROCKS = 223774
SPELL_SLEEPER_BREATH = 223775
SPELL_NIGHTMARES_FURY = 223776
SPELLS_USED = 17

NPC_ANIMATE_FLAME = 302135
HELPER_LEVEL = 50

# --- numbers (MorphazHazzasLogic.h Tune; the DT test pins them) -------------------------------------------------------

DREAM_MS = 15000                    # Tune::kDreamMs (the kit's clock)
DREAM_AURA_MS = DREAM_MS + 1000     # Tune::kDreamAuraMs: rule 146, the aura outlives its clock
DREAM_BONUS_PCT = 100               # Tune::kDreamBonusPct
ON_FIRE_MS = DREAM_MS               # Tune::kOnFireMs
LUCID_CAST_MS = 4000                # Tune::kLucidCastMs
BREATH_CAST_MS = 2000               # Tune::kBreathCastMs
SLUMBER_CAST_MS = 12000             # Tune::kSlumberCastMs
SHELL_LOOK_MS = SLUMBER_CAST_MS + 1000  # the look outlives the bar (the script removes it at the end)
FURY_PCT = 10                       # Tune::kFuryPct
FURY_STACK_LIMIT = 255              # CumulativeAura: Tune::kFuryCeiling (heroic has no design cap)
DREAM_BODY_CDI = MH_DREAM_BODY_CDI  # Tune::kDreamBodyDisplay (VR)
DREAM_BODY_SCALE = MH_DREAM_BODY_SCALE  # Tune::kDreamBodyScale (VR)
PHASE_DREAM = 2                     # DungeonKit::kDreamPhase
SCHOOL_MASK_ALL = 127

_SCRIPT_EXACT = f'{_D3}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_FIXED_PCT = f'{_D3}: a flat percent of a stat, not a damage or heal value'

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_AURA_SCREEN_EFFECT = 260           # SPELL_AURA_SCREEN_EFFECT (misc = a ScreenEffect.dbc id)
_AURA_PHASE = 261                   # SPELL_AURA_PHASE (misc = the phase mask)
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR5_DO_NOT_DISPLAY_DURATION = 0x00000400
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, as the other build files read them).
_ICON_DREAM = 2174                  # Dream State 70766
_ICON_SLEEP = 44                    # Sleep 12098
_ICON_BREATH = 636                  # Acid Breath 12884
_ICON_FLAME = 876                   # Flame Patch 35383
_ICON_SHELL = 1588                  # Shell Shield 26064
_ICON_CAVE_IN = 132                 # Cave In 36240
_ICON_FIRE_NOVA = 33                # Fire Nova 17366

# --- texts (rule 99; the spec's Lines table: hand SQL in rev_morphaz_hazzas_sunken_temple.sql, rendered by
# _common.creature_text_sql(HAZZAS, TEXTS_HAZZAS, TEXT_COMMENT) and (MORPHAZ, TEXTS_MORPHAZ, TEXT_COMMENT);
# MorphazHazzasLogic.h MorphazHazzasTexts names the groups). Neither drake has stock text. -----------------------------

TEXT_COMMENT = 'Morphaz and Hazzas (Sunken Temple build D3)'
TEXTS_HAZZAS = [
    yell(0, 'You should not be awake.'),
    yell(1, 'Sleep. The Dreamer wills it.'),
    boss_emote(2, '%s sings you to sleep. Stand in fire to stay awake!'),
    yell(3, 'The Dreamer... will remember you...'),
]
TEXTS_MORPHAZ = [
    boss_emote(0, '%s begins Eternal Slumber. Break his shell!'),
    yell(1, 'No! This dream is not yours!'),
    yell(2, 'Sleep, and do not wake.'),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _worn_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int, duration_ms: int = -1,
               school: School = School.NATURE):
    """A look a unit wears on itself until the script removes it (or `duration_ms` runs out): a DUMMY aura, no
    handler; the State kit draws on the unit. Hidden from the log and the aura bar."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- the fire's stalker -----------------------------------------------------------------------------------------------

_HELPER = kit_helper(kit_creature(faction=14, type=TYPE_NOT_SPECIFIED), minlevel=HELPER_LEVEL,
                     maxlevel=HELPER_LEVEL, rank=0, unit_class=1)

animate_flame_302135 = creature_template(NPC_ANIMATE_FLAME, 'Animate Flame', **_HELPER)
creature_model(NPC_ANIMATE_FLAME, display_id=DISPLAY_INVISIBLE_STALKER)

# --- the dream --------------------------------------------------------------------------------------------------------

dreaming_223760 = spell(
    id=SPELL_DREAMING, name='Dreaming', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=DREAM_AURA_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_PHASE, misc_value=PHASE_DREAM,
               implicit_target_a=TARGET_UNIT_CASTER),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=DREAM_BONUS_PCT,
               die_sides=0, misc_value=SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
               potency_excluded=_FIXED_PCT),
    ],
    spell_icon_id=_ICON_DREAM,
    notes=f'{_D3}, S:812, rules 77, 78 and 146: Lucid Dreaming\'s sleep. SPELL_AURA_PHASE (261) with misc '
          f'{PHASE_DREAM}: the player\'s phase becomes the dream\'s only, a pet follows its owner, heals and attacks '
          'never cross; and +100% damage done (the dream\'s bonus: Morphaz, the only target there, takes double). '
          'The ghost is Dream State\'s SV 14991 (MH_DREAM_STATE), never its fly aura. Cast by the player on itself, '
          'triggered, only by DungeonKit::DreamWorld::Enter (Hazzas\'s dream, 15 s); removed by the kit on every end '
          'path (the clock, Wake Up, the Slumber\'s burst, the fight\'s end, evade, reset, death) and swept at login, '
          'logout, map change and death. 16 s: one more than the kit\'s clock, so a missed wake still ends (rule '
          '146). Buff, Dispel none, NO_AURA_CANCEL, NO_IMMUNITIES. The registry keys every side on this one id.',
    raw_overrides=kit_raw('Fall into the dream.', aura_text('Dreaming: you walk the dream and deal more damage. Only '
                          'other dreamers can see, heal or help you.'), instant=True, SpellVisualID_1=MH_DREAM_STATE,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AttributesEx5=_ATTR5_DO_NOT_DISPLAY_DURATION,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

dream_overlay_223761 = spell(
    id=SPELL_DREAM_OVERLAY, name='Lucid Dream', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=DREAM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_SCREEN_EFFECT, misc_value=MH_SCREEN_EFFECT_LIT,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DREAM,
    notes=f'{_D3}: the dream\'s screen effect, ScreenEffect {MH_SCREEN_EFFECT_LIT} (the lit ring\'s 45% green, '
          'MH_SCREEN_EFFECT_LIT) through aura 260, worn with Dreaming and removed with it (DungeonKit::DreamWorld; '
          'the sweeps remove it). It is the dreamer\'s timer: a debuff that shows its 15 s, the kit\'s clock to the '
          'second (Dreaming keeps the phase one second longer, rule 146, and hides its duration). NO_AURA_CANCEL, '
          'CHANGE_MAP.',
    raw_overrides=kit_raw('Shows how long the dream lasts.', aura_text('You wake up when this ends.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

dream_wake_223762 = self_visual(
    SPELL_DREAM_WAKE, 'Wake', MH_WAKE,
    f'{_D3}: Wake Up\'s look (SV 58, Healing Touch\'s impact, MH_WAKE): a dreamer woken by an awake player\'s touch '
    '(KT-ST\'s stand-in, DreamWake::Job) casts it on itself; the clock, the burst and the fight\'s end wake '
    'without it.',
    icon=_ICON_DREAM, school=School.NATURE,
)

lucid_dreaming_223763 = cast_bar(
    SPELL_LUCID_DREAMING, 'Lucid Dreaming', LUCID_CAST_MS,
    'Sings everyone to sleep. Only those standing in fire stay awake.',
    f'{_D3}, S:801: Hazzas\'s 4 s bar, first at 20 s, then every 40 s, with a yell and a boss emote (tag 1452: the '
    'bots\' Soak of 2, tank and healer, on the fire nearest him). At its end everyone present not in a live fire '
    'dreams 15 s (223760); the others get On Fire!! (223764). Not interruptible (no kick in boss data). SV 15011 '
    '(MH_LUCID).', icon=_ICON_SLEEP, visual=MH_LUCID, school=School.NATURE,
)

on_fire_223764 = spell(
    id=SPELL_ON_FIRE, name='On Fire!!', school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=ON_FIRE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FIRE_NOVA,
    notes=f'{_D3}, S:801: the marker of a player standing in a live fire when Lucid Dreaming lands: they stayed '
          'awake. Hazzas adds it (Unit::AddAura); it does nothing (the fire\'s own ticks are the price) and lasts '
          'the 15 s dream it skipped.',
    raw_overrides=kit_raw('Burning, but awake.', aura_text('On Fire!! You stayed awake.'), CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Corrupted Breath -------------------------------------------------------------------------------------------------

corrupted_breath_223765 = cast_bar(
    SPELL_CORRUPTED_BREATH, 'Corrupted Breath', BREATH_CAST_MS,
    'Breathes corruption at the enemies in front.',
    f'{_D3}, S:799: Hazzas\'s 2 s bar, first at 5 s, then every 10 s, at his victim; the registry\'s 45 x 12 yd '
    'Frontal (tag 1450) owns the hit (223766) and the tank\'s (223767). SV 7335 (acidcloudbreath, MH_BREATH).',
    icon=_ICON_BREATH, visual=MH_BREATH, school=School.NATURE,
)

corrupted_breath_hit_223766 = resolve_copy(
    SPELL_CORRUPTED_BREATH_HIT, 'Corrupted Breath', School.NATURE, 'Caught in the breath.',
    f'{_D3}: the Frontal on everyone but the tank in his front, 45 x 12 yd, 2 s (tag 1450): 40% (heroic 50%, grown '
    '10% a Nightmare\'s Fury stack) of the reference row and Weakened. Copy of the resolve spell (Nature).',
    icon=_ICON_BREATH,
)

corrupted_breath_tank_223767 = spell(
    id=SPELL_CORRUPTED_BREATH_TANK, name='Corrupted Breath', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_BREATH,
    notes=f'{_D3}: the breath on the tank (the Frontal skips the tank): at its end, the tank still in his front takes '
          '40% (heroic 50%, grown by Nightmare\'s Fury) of the tank row. No Weakened (the tank\'s hit is the job). '
          'Exact amount from the script.',
    raw_overrides=kit_raw('Breathed on.', **RESOLVE_RAW),
)

# --- Animate Flame ----------------------------------------------------------------------------------------------------

animate_flame_hit_223768 = resolve_copy(
    SPELL_ANIMATE_FLAME_HIT, 'Animate Flame', School.FIRE, 'Caught in the flame.',
    f'{_D3}, S:800: every 15 s from 5 s, a 5 yd circle under a random awake player, the tank included, 2 s (tag '
    '1451): 40% (heroic 50%, grown by Nightmare\'s Fury) of the reference row, the tank row on the tank, and '
    'Weakened. The fire stays (223769). Copy of the resolve spell (Fire); the burst SV 94143 (MH_BURST).',
    icon=_ICON_FLAME, visual=MH_BURST,
)

animate_flame_fire_223769 = resolve_copy(
    SPELL_ANIMATE_FLAME_FIRE, 'Animate Flame', School.FIRE, 'Standing in fire.',
    f'{_D3}, S:800: the fire each burst leaves for 40 s, one ZoneSet for the fight (rule 154; tag 1451), a tick every '
    'second: 5% of the reference row (the tank row on the tank), awake side only, never grown (designer question 2). '
    'A player in it when Lucid Dreaming lands stays awake. Copy of the resolve spell (Fire).',
    icon=_ICON_FLAME,
)

animate_flame_look_223770 = _worn_look(
    SPELL_ANIMATE_FLAME_LOOK, 'Animate Flame', MH_FLAME,
    f'{_D3}: the fire on its stalker (302135) from the landing for its 40 s (the stalker despawns with it). SV 90651 '
    '(BRD groundcrack_fire_state x0.35, about 10 yd across, MH_FLAME); Flame Patch 35383 (a 23 yd one-shot) is '
    'never wired.', icon=_ICON_FLAME, school=School.FIRE,
)

# --- Eternal Slumber --------------------------------------------------------------------------------------------------

eternal_slumber_223771 = cast_bar(
    SPELL_ETERNAL_SLUMBER, 'Eternal Slumber', SLUMBER_CAST_MS,
    'Puts the dreamers to sleep for good unless his shell is broken.',
    f'{_D3}, S:802: Morphaz\'s 12 s bar in the dream from each Lucid Dreaming\'s landing, behind a shell (13,000 / '
    '50,000, the script\'s, taken before the shared pool; tag 1454). The shell broken stops it; Hazzas\'s clock '
    'ends it otherwise: the burst (223773). Not interruptible (no kick in boss data).',
    icon=_ICON_SLEEP, school=School.NATURE,
)

slumber_shell_223772 = _worn_look(
    SPELL_SLUMBER_SHELL, 'Eternal Slumber', MH_SHELL,
    f'{_D3}: the shell\'s look on Morphaz while it stands (Build spec gap 6): SV 94118 (Blackfathom\'s '
    'ShellShield_State_Base x2.7, MH_SHELL). The script removes it when the shell breaks, the bar ends or the fight '
    'does; 13 s, one more than the bar, so a missed removal still ends.', icon=_ICON_SHELL,
    duration_ms=SHELL_LOOK_MS,
)

slumber_burst_223773 = resolve_copy(
    SPELL_SLUMBER_BURST, 'Eternal Slumber', School.NATURE, 'The Slumber finished.',
    f'{_D3}, S:802 and S:870: the shell stood to the bar\'s end (tag 1455, HitBothWorlds): normal 50% of the '
    'reference row to each dreamer, who wake; heroic 40% grown by Nightmare\'s Fury (52%, 68%, 84% at 36, 76 and '
    '116 s) to everyone in both worlds. The pool heals 5% (normal 3 times at most). Copy of the resolve spell '
    '(Nature).', icon=_ICON_SLEEP,
)

# --- the dream's side -------------------------------------------------------------------------------------------------

falling_rocks_223774 = resolve_copy(
    SPELL_FALLING_ROCKS, 'Falling Rocks', School.NORMAL, 'Struck by falling rocks.',
    f'{_D3}, S:803: in the dream, 2 s after the dreamers arrive and every 4 s while anyone dreams, a 4 yd circle on '
    'a random dreamer, 2 s (tag 1453, the dream side only): 40% (heroic 50%, grown by Nightmare\'s Fury) of the '
    'reference row and Weakened. Copy of the resolve spell (Physical); the cave-in SV 94178 (MH_CAVE_IN).',
    icon=_ICON_CAVE_IN, visual=MH_CAVE_IN,
)

sleeper_breath_223775 = resolve_copy(
    SPELL_SLEEPER_BREATH, 'Corrupted Breath', School.NATURE, 'Breathed on in your sleep.',
    f'{_D3}, S:801: nobody awake (every present player dreams): Hazzas breathes on the sleepers, 10% of the '
    'reference row (grown by Nightmare\'s Fury) to each dreamer every 2 s (tag 1457, HitBothWorlds) until someone is '
    'awake again or the dream ends. Copy of the resolve spell (Nature).', icon=_ICON_BREATH,
)

# --- Nightmare's Fury (heroic) ----------------------------------------------------------------------------------------

nightmares_fury_223776 = spell(
    id=SPELL_NIGHTMARES_FURY, name="Nightmare's Fury", school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=FURY_PCT,
                    die_sides=0, misc_value=SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_DREAM,
    notes=f'{_D3}, S:875 (decision 29 A, the enrage): heroic, a stack on both drakes every 10 s (DungeonKit::'
          'AddStacks), +10% damage done a stack (their swings; the script grows every registry hit by the same, rule '
          '148, the fires excepted), no cap: CumulativeAura 255 is the ceiling, logged once. Removed at the reset, '
          'evade or death.',
    raw_overrides=kit_raw('Damage done increased.', aura_text('The nightmare grows. Hits harder.'), instant=True,
                          CumulativeAura=FURY_STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
