"""
Wailing Caverns build D9H, Wake Him All at Once: Mutanus the Devourer's heroic hard mode
(.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.5 D9H digest, s3.7, s3.9 row 10, s7 #9 A,
#12 A; build spec docs/dungeons/wailing-caverns-rework.md "### Hard mode" and the Build spec's HM rows). WP-D9H owns
this file: the spells 219890-219896 (the slice 219890-219949, kSpellsWakeAll of modules/mod-dungeon-bosses
src/WailingCaverns/WailingCavernsRework.h; the C++ names are MutanusHardModeLogic.h WakeAllSpells, pinned both sides by
tests/wailing_caverns_mutanus_hard_mode_test.cpp and lib/test_wailing_caverns_mutanus_hard_mode.py) and the units
301825-301827 (301828-301834 spare). The engine side is mutanus_hard_mode.cpp, the package D9's Mutanus builds at an
armed pull. The Disciple's two hard mode lines are D9's rev (creature_text 3678 groups 14 and 15); D9 owns Fed's hard
mode copy 219838 and every other hard mode number of his own kit. The echoes hit with their lords' own resolve copies
(D1 219479, D4 219622, D7 219731-219733, D3 219560), named in the C++ from the lords' Logic headers.

The arm, the loot bit and slot 9 are the instance's (S0); the hard mode's three items drop from the LootMode 2 group
on Mutanus's heroic lootid (WP-L). Bots never arm it (the Disciple never offers option 1 to a bot) and never attack a
Fragment (s7 #12 A); nothing here is a target.

- 301825 Nightmare Shade: echo 3's pet (V: DISPLAY_SHADE, CDI 10553, the Nightmare Phantasm shade). It blinks beside
  the named player and answers with the cone, the circle or the lane. KIT_HELPER: never selected or attacked.
- 301826 Nightmare Serpent: echo 4, Cobrahn's serpent under the ghost (V: DISPLAY_ECHO_SERPENT, CDI 4435; the ghost
  look 219895). It rears 20-28 yd from the bed and strikes the 8 yd lane. KIT_HELPER.
- 301827 Devoured Dream: the swallow's danger floor (V: DISPLAY_SWALLOW_DISC, Zul'Gurub's void disc CDI 90927 at
  SWALLOW_DISC_SCALE 6.9, a 66 yd quad) under the bed in the dream for the 45 s hold. KIT_HELPER.

Spells:

  219890  Swallowed Whole      the 3 s pull: Death Grip's chain from him to each player (a look)
  219891  Hold the Way         the Disciple's 45 s channel while he holds the way out (a look)
  219892  Devoured Dream       the burning donut outside the safe ring: resolve copy (Shadow), 30% a second
  219893  Pulled Out           out of time: 50% to each dreamer (the script's amount; SV 263's blink)
  219894  Gorged               +25% damage done a stack, one per failed swallow
  219895  Nightmare Echo       the ghost on the serpent echo (a look)
  219896  Swallowed Whole      the hold's 45 s clock on each dreamer
  219897-219949 spare.

Visual ids are WP-V's (._visuals MU_* and DISPLAY_*); every look is unconfirmed until seen in game. No new text.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    kit_raw,
    resolve_copy,
    timer_aura,
)
from ._visuals import (
    DISPLAY_ECHO_SERPENT,
    DISPLAY_SHADE,
    DISPLAY_SWALLOW_DISC,
    DW_GHOST,
    MU_AWAKENING,
    MU_GORGED,
    MU_OUT,
    MU_SWALLOW_PULL,
    SWALLOW_DISC_SCALE,
)

_D9H = 'Wailing Caverns build WP-D9H (Wake Him All at Once, Mutanus\'s hard mode)'
_SCRIPT_EXACT = f'{_D9H}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_PCT = 'a percent aura, not a damage effect'

# --- constants (MutanusHardModeLogic.h; lib/test_wailing_caverns_mutanus_hard_mode.py pins each against the header) --

NIGHTMARE_SHADE = 301825            # NPC_NIGHTMARE_SHADE
NIGHTMARE_SERPENT = 301826          # NPC_NIGHTMARE_SERPENT
DEVOURED_DREAM = 301827             # NPC_DEVOURED_DREAM
HELPER_LEVEL = 60                   # heroic only (no heroic copy: helpers nobody targets get none)

SPELL_SWALLOW_PULL = 219890
SPELL_HOLD_THE_WAY = 219891
SPELL_DEVOURED_FLOOR = 219892
SPELL_PULLED_OUT = 219893
SPELL_GORGED = 219894
SPELL_ECHO_GHOST = 219895
SPELL_SWALLOWED_TIMER = 219896
WAKE_ALL_SPELLS = (219890, 219949)  # WailingCavernsRework.h kSpellsWakeAll

PULL_MS = 3000                      # Tune::kPullMs
HOLD_MS = 45000                     # Tune::kHoldMs
BURN_PCT = 30                       # Tune::kBurnPct, a second outside the ring
PULL_OUT_PCT = 50                   # Tune::kPullOutPct
GORGED_PCT = 25                     # Tune::kGorgedPct
STACK_LIMIT = 255                   # Tune::kGorgedCeiling (the client's counter)

_SCHOOL_MASK_ALL = 127
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00080000
_ATTR3_SUPPRESS_TARGET_PROCS = 0x00100000
_ATTR5_ALLOW_ACTION_DURING_CHANNEL = 0x00000001
_ATTR7_DONT_CAUSE_SPELL_PUSHBACK = 0x00000040
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock client 2026-12-08; D9's set)
_ICON_NIGHTMARE = 44                # Naralex's Nightmare 7967
_ICON_SHADOW_WEAVING = 9            # Shadow Weaving 15258
_ICON_CANNIBALIZE = 146             # Cannibalize 20577
_ICON_DEATH_GRIP = 2723             # Death Grip 49576

# --- the units ------------------------------------------------------------------------------------------------------


def _piece(entry: int, name: str, display: int, scale: float):
    """A set piece nobody targets: KIT_HELPER's columns (not selectable or attackable, hostile 14, no melee, no loot,
    no XP) at level 60 with its own look; the script keeps it passive and puts it in its world."""
    row = creature_template(
        entry, name, **{**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1,
                        'type': TYPE_NOT_SPECIFIED, 'RegenHealth': 0},
    )
    creature_model(entry, display_id=display, scale=scale)
    return row


nightmare_shade_301825 = _piece(NIGHTMARE_SHADE, 'Nightmare Shade', DISPLAY_SHADE, 1.0)
nightmare_serpent_301826 = _piece(NIGHTMARE_SERPENT, 'Nightmare Serpent', DISPLAY_ECHO_SERPENT, 1.0)
devoured_dream_301827 = _piece(DEVOURED_DREAM, 'Devoured Dream', DISPLAY_SWALLOW_DISC, SWALLOW_DISC_SCALE)

# --- layer 2, Swallowed Whole ---------------------------------------------------------------------------------------

swallow_pull_219890 = spell(
    id=SPELL_SWALLOW_PULL, name='Swallowed Whole', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DEATH_GRIP,
    notes=f'{_D9H}, Swallowed Whole: at 20% (and every later crossing) Mutanus swallows Naralex and a 3 s scripted '
          'pull takes every player into the nightmare: this is its look, Death Grip\'s chain from him to each player '
          '(V: MU_SWALLOW_PULL, SV 10906), cast by him on each fight player, triggered. No effect; the dream is '
          'KT-WC\'s DreamWorld (the pull\'s end).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=MU_SWALLOW_PULL, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

hold_the_way_219891 = spell(
    id=SPELL_HOLD_THE_WAY, name='Hold the Way', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=HOLD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_NIGHTMARE,
    notes=f'{_D9H}, Swallowed Whole: the Disciple of Naralex holds the way out for the 45 s hold, shown as his channel '
          '(S:1694; V: MU_AWAKENING, SV 274, Rejuvenation\'s impact and the channel anim). He casts it on himself, '
          'triggered, at the dream\'s entry; the package puts him in both worlds for the hold so the dreamers see it '
          'and takes it off at the pull-out, his death or a wipe. A look only: the DUMMY aura has no handler. Nothing '
          'interrupts it (InterruptFlags 0, ChannelInterruptFlags 0).',
    raw_overrides=kit_raw('Holds the way out of the nightmare.', 'Holding the way out.', CastingTimeIndex=1,
                          InterruptFlags=0, ChannelInterruptFlags=0, SpellVisualID_1=MU_AWAKENING,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_SUPPRESS_TARGET_PROCS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_ALLOW_ACTION_DURING_CHANNEL),
)

devoured_floor_219892 = resolve_copy(
    SPELL_DEVOURED_FLOOR, 'Devoured Dream', School.SHADOW, 'He eats the dream from the edges in.',
    f'{_D9H}, Swallowed Whole: the floor outside the safe circle on Naralex\'s bed (30 yd down to 8 yd over the 45 s '
    'hold) is devoured: a donut re-registered every second (tag 731, dream only: rule 78, BM-W1 PhaseMask 2; not '
    'drawn: BM donuts stop at ratio 0.75, the blue ring is drawn instead), 30% of the reference row (the tank row on '
    'the tank) to everyone outside at each second. No Weakened (the Build spec\'s penalty is the pull-out). A copy of '
    'the resolve spell (Shadow).',
    icon=_ICON_SHADOW_WEAVING)

pulled_out_219893 = spell(
    id=SPELL_PULLED_OUT, name='Pulled Out', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_NIGHTMARE,
    notes=f'{_D9H}, Swallowed Whole: out of time (the 45 s hold ends with Mutanus alive) the Disciple pulls everyone '
          'out (S:1696): 50% of the reference row (the tank row on the tank) to each dreamer, cast by Mutanus (in '
          'both worlds then) before the wake, with SV 263\'s blink (V: MU_OUT). The script\'s amount (CastCustomSpell, '
          'RefFlatOn with him as the owner, rule 2) with the resolve attribute set: no caster modifiers (Fed and '
          'Gorged never raise it), never misses, never redirected or reflected. He then heals to 40% and keeps a '
          'stack of Gorged (219894).',
    raw_overrides=kit_raw('Torn out of the nightmare.', **{**RESOLVE_RAW, 'SpellVisualID_1': MU_OUT},
                          AttributesEx7=_ATTR7_DONT_CAUSE_SPELL_PUSHBACK),
)

gorged_219894 = spell(
    id=SPELL_GORGED, name='Gorged', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=GORGED_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_CANNIBALIZE,
    notes=f'{_D9H}, Swallowed Whole: each failed swallow (out of time) leaves Mutanus a stack: +25% damage done a '
          'stack (his melee; his registry hits ignore caster modifiers), V: MU_GORGED (SV 4056\'s red State). The '
          'client\'s counter 255 (rule 48: a technical ceiling). Not purgeable; gone on his reset, evade or death.',
    raw_overrides=kit_raw('Damage dealt increased by $s1%.', 'Damage dealt increased by $s1% per application.',
                          instant=True, CumulativeAura=STACK_LIMIT, SpellVisualID_1=MU_GORGED,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

swallowed_timer_219896 = timer_aura(
    SPELL_SWALLOWED_TIMER, 'Swallowed Whole', HOLD_MS, 'Swallowed by the Devourer.',
    'The Disciple holds the way out. Stay on the bed.',
    f'{_D9H}, Swallowed Whole: the hold\'s clock on each dreamer (45 s; a late entry gets the time left). A DUMMY '
    'debuff with no effect, taken off at the pull-out, his death or a wipe.',
    icon=_ICON_NIGHTMARE, school=School.SHADOW)

# --- layer 1, the echoes ---------------------------------------------------------------------------------------------

echo_ghost_219895 = spell(
    id=SPELL_ECHO_GHOST, name='Nightmare Echo', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_NIGHTMARE,
    notes=f'{_D9H}, echo 4: the ghost (V: DW_GHOST, SV 14991, Dream State\'s green ghost) on Cobrahn\'s serpent echo '
          '301826 for its life. Look only; never Fitful Dream\'s sleep pose.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=DW_GHOST, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
