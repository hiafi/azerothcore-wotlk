"""
Razorfen Downs build D6H, The Long Cold: Amnennar's hard mode (heroic only)
(.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D6H, s3.7; build spec
docs/dungeons/razorfen-downs-rework.md "Hard mode: The Long Cold"). WP-D6H owns this file: its spells sit in
kSpellsLongCold 221980-222079 (8 used, 221980-221987), its creatures in 301992-301995
(modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h); TheLongColdLogic.h names the same ids at the
same offsets, pinned both sides by tests/razorfen_downs_the_long_cold_test.cpp and
lib/test_razorfen_downs_the_long_cold.py.

The Coldbringer's Phylactery (gameobject_template 301590, `go_coldbringers_phylactery`, and its heroic-only spawn,
guid 3015900, at the climb's second landing) is hand SQL in the S0 rev
(data/sql/updates/pending_db_world/rev_skeleton_razorfen_downs.sql): dbc-tools has no gameobject table. Its two gossip
pages (npc_text 900190 and 900191, PHYLACTERY_TEXTS below) and Amnennar's four new lines (TEXTS, groups 10-13) are
hand SQL in the D6H rev rev_the_long_cold_razorfen_downs.sql. The engine side is amnennar_hard_mode.cpp (the package on
D6's AmnennarFight hooks) and go_coldbringers_phylactery.cpp (the instance flag DATA_LONG_COLD_ARMED 100, saved).

Creatures (kit helpers, level 37; the hard mode is heroic only):
- 301992 Blizzard: a ramp storm's stalker (LC3): the storm look rides it while it drifts wall to wall at its station.
- 301995 Coldbringer's Phylactery: the armed Phylactery's glow stalker (the GO cannot carry an aura).
- 301993 and 301994 stay reserved, undeclared: the ramp spectres are D6's Frost Spectre 8585 (its passive script, the
  shadow kind a CDI swap and D6's Shadow-Touched aura), and the landings need no stalker (the climb teleports to a
  point).

Spells. Registry hits are resolve copies (the registry's script sets the damage per target; nothing here carries a
number). Texts carry no number (rule 99).
  221980  Cast Down        the look on each player at the cast-down (Blink's SV 263; the teleport is the script's)
  221981  Deepening Cold   the climb's stack: movement -2% a stack, CumulativeAura 255 (the aura's ceiling: "no cap"),
                           30 s refreshed by every stack; the climb clears it at the summit. Dispel none, mechanic none.
                           A unit aura on the player, so the hard mode's Longclimb Greaves cut its slow (HM-Q1 A).
  221982  Deepening Cold   its second's tick: resolve copy (Frost; 1% of the reference row a stack, tag 1174)
  221983  Blizzard         the ramp storm on its stalker (look; V LC_STORM)
  221984  Blizzard         the ramp storm's tick: resolve copy (Frost; 12% a second, tag 1170)
  221985  Blizzard         its 30% slow, 1.5 s, re-applied every tick (per player: the Greaves cut it, HM-Q1 A)
  221986  The Long Cold    his channel on himself while the group climbs (look; V AM_FROST_SLOW)
  221987  Coldbringer's Phylactery  the armed glow on its stalker (look; V LC_PHYLACTERY_GLOW)
  221988-222079 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT, standing_in_it
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_emote,
    kit_raw,
    resolve_copy,
    yell,
)
from ._visuals import (
    AM_FROST_SLOW,
    DISPLAY_INVISIBLE_STALKER,
    LC_CAST_DOWN,
    LC_DEEPENING_COLD,
    LC_PHYLACTERY_GLOW,
    LC_STORM,
)

AMNENNAR = 7358
RAMP_STORM = 301992
PHYLACTERY_GLOW_STALKER = 301995

_D6H = 'Razorfen Downs build WP-D6H (The Long Cold)'

# The spell ids (TheLongColdLogic.h TheLongColdSpells: kSpellSlice.first + n). lib/test_razorfen_downs_the_long_cold.py
# pins them.
CAST_DOWN = 221980
DEEPENING_COLD = 221981
COLD_HIT = 221982
RAMP_STORM_LOOK = 221983
RAMP_STORM_HIT = 221984
RAMP_STORM_CHILL = 221985
COLD_CHANNEL = 221986
PHYLACTERY_GLOW = 221987

LONG_COLD_SPELLS = (221980, 222079)     # RazorfenDownsRework.h kSpellsLongCold

# TheLongColdLogic.h Tune (lib/test_razorfen_downs_the_long_cold.py reads each back from the header).
COLD_SLOW_PCT_PER_STACK = 2             # kColdSlowPctPerStack
COLD_STACK_AMOUNT = 255                 # kColdStackAmount
COLD_AURA_MS = 30000                    # kColdAuraMs
RAMP_STORM_SLOW_PCT = 30                # kRampStormSlowPct
RAMP_STORM_SLOW_MS = 1500               # kRampStormSlowMs

# The Phylactery's gossip pages (TheLongColdLogic.h kPhylacteryTextOpen / kPhylacteryTextArmed; the D6H rev writes
# them; rule 99: no number).
PHYLACTERY_TEXT_OPEN = 900190
PHYLACTERY_TEXT_ARMED = 900191
PHYLACTERY_TEXTS = {
    PHYLACTERY_TEXT_OPEN: ("A phylactery of rimed bone sits where the spiral ends. The Coldbringer's cold seeps from "
                           "it, patient as the grave. Crack it, and what it keeps goes back to its master."),
    PHYLACTERY_TEXT_ARMED: ("The phylactery is cracked. Its cold has gone up the hill, and the Coldbringer waits for "
                            "you whole."),
}

# Stock (Spell.dbc 3.3.5): Amnennar's Wrath 13009 icon 246; Frost Armor 12556 icon 181; Frost Nova 15531 icon 193;
# Blizzard 10 icon 285.
_ICON_WRATH = 246
_ICON_FROST_ARMOR = 181
_ICON_FROST_NOVA = 193
_ICON_BLIZZARD = 285

_CAST_DOWN_RANGE_YD = 200.0             # the summit to every player in the instance's upper half
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000             # dropped on a map change (the skum.py precedent)


def _look(spell_id: int, name: str, visual: int, desc: str, notes: str, *, icon: int,
          school: School = School.FROST):
    """A look aura a unit casts on itself (triggered): DUMMY, permanent until the script removes it or the unit goes,
    not a debuff, Dispel none."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_text(desc), instant=True, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- the creatures ---------------------------------------------------------------------------------------------------

_HELPER = {**KIT_HELPER, 'minlevel': 37, 'maxlevel': 37, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED,
           'ScriptName': ''}

ramp_storm_301992 = creature_template(RAMP_STORM, 'Blizzard', **_HELPER)
creature_model(RAMP_STORM, display_id=DISPLAY_INVISIBLE_STALKER)

phylactery_glow_301995 = creature_template(PHYLACTERY_GLOW_STALKER, "Coldbringer's Phylactery", **_HELPER)
creature_model(PHYLACTERY_GLOW_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- LC1 Cast Down, LC2 Deepening Cold -------------------------------------------------------------------------------

cast_down_221980 = spell(
    id=CAST_DOWN, name='Cast Down', school=School.FROST, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_CAST_DOWN_RANGE_YD, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_WRATH,
    notes=f'{_D6H}: LC1, at 40 s of the fight, then 52 s after climb 1 ends (section 10 #55 B, never mid-climb): 2 s '
          'after his yell KT-RFD\'s Climb casts this (triggered) on every living player, then teleports each to the '
          'landing (the script\'s NearTeleportTo; their pets and guardians follow, rule 110). Look only: V '
          'LC_CAST_DOWN (stock Blink, SV 263).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=LC_CAST_DOWN, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

deepening_cold_221981 = spell(
    id=DEEPENING_COLD, name='Deepening Cold', school=School.FROST, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=COLD_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                    base_points=-(COLD_SLOW_PCT_PER_STACK + 1), implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FROST_ARMOR,
    notes=f'{_D6H}: LC2, the climb\'s stack (KT-RFD\'s Climb, DungeonKit::AddStacks with the boss as caster): one 5 s '
          'after a player lands, then one every 5 s until the player reaches the summit (the climb removes it there, '
          'on death or on leaving). Movement -2% a stack (BasePoints -3 + DieSides 1), CumulativeAura 255 (the '
          'ceiling of an aura\'s stack count: the spec\'s "no cap"), 30 s refreshed by every stack. Each second the '
          'package hits every stacked player for 1% of the reference row a stack (221982, tag 1174). Dispel none, '
          'mechanic none (a freedom effect does not clear the climb). A unit aura owned by the player: the hard '
          'mode\'s Longclimb Greaves cut its slow (gear HM-Q1 A). V LC_DEEPENING_COLD (SV 90856).',
    raw_overrides=kit_raw('The cold deepens with every step of the climb.',
                          aura_text('Movement slowed. Frost damage every second, more with each stack.'),
                          instant=True, CumulativeAura=COLD_STACK_AMOUNT, SpellVisualID_1=LC_DEEPENING_COLD,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

cold_hit_221982 = resolve_copy(
    COLD_HIT, 'Deepening Cold', School.FROST, 'The deepening cold bites you.',
    f'{_D6H}: LC2, Deepening Cold\'s second: 1% of the reference row a stack (the tank row on the tank), no Weakened '
    '(tag 1174, live only). A copy of the resolve spell (Frost).',
    icon=_ICON_FROST_ARMOR)

# --- LC3 the ramp storms ---------------------------------------------------------------------------------------------

ramp_storm_look_221983 = _look(
    RAMP_STORM_LOOK, 'Blizzard', LC_STORM, 'A drifting storm.',
    f'{_D6H}: LC3, the ramp storm on its stalker (301992), cast by the stalker on itself at its summon. V LC_STORM '
    '(SV 94147, scaled 0.235 by the patch script so it reads 5 yd across, section 7 #25 A).',
    icon=_ICON_BLIZZARD)

ramp_storm_hit_221984 = resolve_copy(
    RAMP_STORM_HIT, 'Blizzard', School.FROST, 'The storm freezes you.',
    f'{_D6H}: LC3, a ramp storm\'s tick: 5 yd across (radius 2.5, section 7 #25 A), every second, 12% of the '
    'reference row (the heroic storm\'s), the tank included, no Weakened, then the slow (221985; tag 1170). A copy of '
    'the resolve spell (Frost).',
    icon=_ICON_BLIZZARD)

ramp_storm_chill_221985 = standing_in_it(
    RAMP_STORM_CHILL,
    f'{_D6H}: LC3, the ramp storm\'s rider: movement -30% for 1.5 s, re-applied by every tick that hits. Cast per '
    'player (the registry\'s rider: a unit aura owned by the player), so the hard mode\'s Longclimb Greaves cut it '
    '(gear HM-Q1 A). Dispel none, snare mechanic.',
    name='Blizzard', slow_pct=RAMP_STORM_SLOW_PCT, duration_ms=RAMP_STORM_SLOW_MS, desc='Slowed by the storm.',
    aura_desc='Slowed by the storm.', icon=_ICON_BLIZZARD)

# --- his channel, the Phylactery's glow ------------------------------------------------------------------------------

cold_channel_221986 = _look(
    COLD_CHANNEL, 'The Long Cold', AM_FROST_SLOW, 'The Coldbringer gathers the cold.',
    f'{_D6H}: LC1, his look while he holds at the summit (D6\'s Hold: no casts, melee or movement), from the Cast '
    'Down\'s yell until the first player is back within 15 yd of him (or the climb ends). V AM_FROST_SLOW (SV 90856).',
    icon=_ICON_FROST_NOVA)

phylactery_glow_221987 = _look(
    PHYLACTERY_GLOW, "Coldbringer's Phylactery", LC_PHYLACTERY_GLOW, 'The phylactery is cracked.',
    f'{_D6H}: the armed Phylactery\'s glow on its stalker (301995) while the next pull is The Long Cold (heroic, the '
    'flag set, Amnennar not dead; go_coldbringers_phylactery\'s 2 s poll). V LC_PHYLACTERY_GLOW (SV 2335).',
    icon=_ICON_FROST_NOVA)

# --- creature_text (rule 99: no number; the hand rev renders these with creature_text_sql) ---------------------------
# D6's groups 0-7 stay; D6H's are 10-19 (AmnennarLogic.h kTextGroupHardModeFirst / Last).

TEXTS = [
    yell(10, 'Who cracks my phylactery? Come up the hill, then. The cold will meet you on the way!'),
    yell(11, 'Down you go! Climb back to me, if the cold allows it.'),
    yell(12, 'Again! The long cold does not let go.'),
    boss_emote(13, '%s turns his frozen gaze back on the living.'),
]
TEXT_COMMENT = 'Amnennar the Coldbringer (The Long Cold)'
