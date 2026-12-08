"""
Dire Maul build WP-D8: Prince Tortheldrin (11486), West, normal and heroic
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D8 digest, s3.6; build spec
docs/dungeons/dire-maul-2-west.md "Prince Tortheldrin", PT1-PT7; hub rulings 47-50, 112, 114, 130). WP-D8 owns this
file: its spells sit in kSpellsPrince 217780-217839 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h);
PrinceLogic.h names the same ids. The fight is boss_prince_tortheldrin_rework.cpp; the rev
data/sql/updates/pending_db_world/rev_prince_tortheldrin_dire_maul.sql drops his stock SmartAI rows 2-7 (S0's rev took
rows 0-1 and the gossip gate) and writes his lines 1-8 (line 0 is the stock aggro yell, kept).

- 11486 Prince Tortheldrin: boss_prince_tortheldrin_rework (boss_columns: SmartAI off, INSTANCE_BIND with both assist
  flags, detection 12); HealthModifier 73.16 = 230,015 on the level 61 warrior base 3,144 (s3.6; heroic 460,000 is
  WP-H's); his stock immunity set -251 kept. The script keeps his stock Dual Wield 674 and Thrash 3417.
- 301675 Stream Source: the Draught's source, summoned by the script on the marked spot (one, heroic two): the kit's
  not selectable helper with the invisible stalker's display; it wears the spot (217804) and channels the beam
  (217794) into him or into the player standing in it.

Spells. His finishers and Counterspell are registry hits (resolve copies; Borrowed Power and the heroic numbers are
the script's percent, so the copies ignore caster modifiers). The fire burn is the kit's spell_dungeon_refflat_periodic
(hundredths per tick, heroic in EffectMiscValueB). The bars are cast triggered (TRIGGERED_IGNORE_GCD) and are not
kickable (the spec has no kick on him).

  217780  Fire Enchant            PT1 the fire blades (glow, SV 90802); his melee leaves the burn
  217781  Frost Enchant           PT1 the frost blades (glow, SV 90850); his melee leaves the chill
  217782  Arcane Enchant          PT1 the arcane blades (glow, SV 90804): his melee ignores armor
  217783  Burning Blades          PT1 fire: 2% / 3% of the tank row a second for 4 s (refreshed by each hit)
  217784  Frozen Blades           PT1 frost: -30% movement for 4 s
  217785  Flame Sweep             PT2 the 2 s bar (SV 94003)
  217786  Flame Sweep             PT2 the hit: 60% / 90% Fire (resolve copy)
  217787  Frost Lance             PT3 the 2 s bar
  217788  Frost Lance             PT3 the hit: 50% / 80% Frost (resolve copy, SV 7906)
  217789  Frost Lance             PT3 the rider: -50% movement for 4 s
  217790  Arcane Step             PT4 the blink's look (SV 263)
  217791  Arcane Step             PT4 the 2 s whirlwind bar (SV 8377)
  217792  Arcane Step             PT4 the hit: 60% / 90% Arcane (resolve copy)
  217793  Draught of the Demon    PT5 his 8 s drink (a channel on himself)
  217794  Draught of the Demon    PT5 the source's beam (SV 12657)
  217795  Draught of the Demon    PT6 the stream on a blocker: 10% / 15% a second (resolve copy, Arcane)
  217796  Borrowed Power          PT5 +15% damage a stack, no end (SV 4370)
  217797  Stolen Power            PT6 the thief: +20% damage and healing done, 15 s
  217798  Overcharged             PT6 the thief: 60 s (the script cuts it to 45 s on normal); a second stream kills
  217799  Starved                 PT6 him: +25% damage taken a stack, 8 s (heroic up to 2)
  217800  Counterspell            PT7 the 2 s bar
  217801  Counterspell            PT7 normal: the interrupt and its 4 s school lockout
  217802  Counterspell            PT7 heroic: the interrupt and its 6 s school lockout
  217803  Counterspell            PT7 the hit on those caught: 30% / 50% Arcane (resolve copy)
  217804  Draught of the Demon    PT5 the marked spot on the source (SV 90800)
  217805-217839 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT, ATTR3_ALWAYS_HIT, TARGET_UNIT_TARGET_ENEMY
from lib.dsl.dungeon_kit import self_visual, standing_in_it
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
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
    PT_ARCANE,
    PT_ARCANE_ALT,
    PT_BLINK,
    PT_BORROWED,
    PT_FIRE,
    PT_FROST,
    PT_LANCE,
    PT_OVERCHARGED,
    PT_STARVED,
    PT_STOLEN,
    PT_STREAM,
    PT_SWEEP,
    PT_WHIRL,
)
PRINCE = 11486
NPC_STREAM_SOURCE = 301675

# s3.6: 230,000 on the class 1 level 61 base 3,144 (73.16 x 3,144 = 230,015). Heroic 460,000 is WP-H's override.
HEALTH_MODIFIER_PRINCE = 73.16
# His stock immunity set (-251), kept: stun immune, interrupts work (he has no kickable bar).
IMMUNITY_PRINCE = -251

prince_11486 = creature_template_columns(
    PRINCE, **boss_columns('boss_prince_tortheldrin_rework', HEALTH_MODIFIER_PRINCE,
                           CreatureImmunitiesId=IMMUNITY_PRINCE))

stream_source_301675 = creature_template(
    NPC_STREAM_SOURCE, 'Stream Source',
    **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_STREAM_SOURCE, display_id=DISPLAY_INVISIBLE_STALKER)

_D8 = 'Dire Maul build WP-D8 (Prince Tortheldrin)'

# The spell ids (PrinceLogic.h PrinceSpells: kSpellsPrince.first + n).
ENCHANT_FIRE = 217780
ENCHANT_FROST = 217781
ENCHANT_ARCANE = 217782
BLADE_BURN = 217783
BLADE_CHILL = 217784
FLAME_SWEEP = 217785
FLAME_SWEEP_HIT = 217786
FROST_LANCE = 217787
FROST_LANCE_HIT = 217788
FROST_LANCE_SLOW = 217789
ARCANE_STEP_BLINK = 217790
ARCANE_STEP = 217791
ARCANE_STEP_HIT = 217792
DRAUGHT = 217793
STREAM_BEAM = 217794
STREAM_HIT = 217795
BORROWED_POWER = 217796
STOLEN_POWER = 217797
OVERCHARGED = 217798
STARVED = 217799
COUNTERSPELL = 217800
COUNTER_LOCK = 217801
COUNTER_LOCK_H = 217802
COUNTER_HIT = 217803
STREAM_SPOT = 217804

# PrinceLogic.h Tune.
FINISHER_CAST_MS = 2000
DRAUGHT_MS = 8000
BEAM_MS = 10000                             # the 8 s stream plus slack; the script stops it at the stream's end
SPOT_MS = 12000                             # the 2 s mark plus the stream plus slack; the source despawns first
COUNTER_CAST_MS = 2000
COUNTER_LOCK_MS = (4000, 6000)
BURN_HUNDREDTHS = (200, 300)                # kBurnPctPerSec 2% / 3% a second
BURN_MS = 4000
BURN_TICK_MS = 1000
CHILL_PCT = 30
CHILL_MS = 4000
LANCE_SLOW_PCT = 50
LANCE_SLOW_MS = 4000
BORROWED_PCT = 15
STOLEN_PCT = 20
STOLEN_MS = 15000
OVERCHARGED_MS = 60000
STARVED_PCT = 25
STARVED_MS = 8000
STARVED_STACKS = 2                          # heroic: one a blocked stream
CLIENT_STACK_CAP = 255
ARMOR_IGNORED = -100000                     # far past any armor: the engine floors armor at 0

_AURA_MOD_TARGET_RESISTANCE = 123           # SPELL_AURA_MOD_TARGET_RESISTANCE (no AuraType member)
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00080000
_ATTR3_SUPPRESS_TARGET_PROCS = 0x00100000
_ATTR5_ALLOW_ACTION_DURING_CHANNEL = 0x00000001
_DEFENSE_MAGIC = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCHOOL_MASK_PHYSICAL = 1
_SCHOOL_MASK_ALL = 127
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_SCRIPT_REFFLAT = ('Dire Maul: a percent of reference health in hundredths, set per tick by the kit\'s '
                   'spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn; the tank row on the tank)')
_SCRIPT_PCT = f'{_D8}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-07).
_ICON_FLAMETONGUE = 679         # Flametongue Weapon
_ICON_FROSTBRAND = 681          # Frostbrand Weapon
_ICON_ARCANE_POWER = 62         # Arcane Power 12042
_ICON_FIRE = 679
_ICON_ICE_LANCE = 186           # Frost Lance stand-in
_ICON_BLINK = 1499              # Blink 1953
_ICON_WHIRLWIND = 83            # Whirlwind 1680
_ICON_DRAIN_MANA = 548          # Drain Mana 5138
_ICON_COUNTERSPELL = 17         # Counterspell 2139
_ICON_ARCANE_BLAST = 169        # Arcane Blast 30451


def _self_aura(spell_id: int, name: str, notes: str, desc: str, aura_desc: str, *, icon: int, school: School,
               duration_ms: int = -1, visual: int = 0, effect: Effect | None = None, **raw_more):
    """An aura on the caster (his enchants and buffs, the source's spot). A DUMMY aura unless `effect` is given. Not
    dispellable; the script keeps it (rule 25: reasserted every second where it matters)."""
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  **raw_more)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms,
        effects=[effect or Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                                  implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _player_aura(spell_id: int, name: str, notes: str, desc: str, aura_desc: str, *, icon: int, school: School,
                 duration_ms: int, effects: list, debuff: bool, visual: int = 0):
    """An aura the script puts on a player (triggered, any target): not dispellable, ends on a map change."""
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else 0), cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- PT1 Spellblade ---------------------------------------------------------------------------------------------------

enchant_fire_217780 = _self_aura(
    ENCHANT_FIRE, 'Fire Enchant',
    f'{_D8}, PT1: the fire blades, at the pull and every 36 s after (12 s each, fire, frost, arcane). His melee hits '
    'leave Burning Blades (217783) on the target. The glow (V PT_FIRE, SV 90802) and emote line 1.',
    'His blades burn.', 'Melee hits burn the target.', icon=_ICON_FLAMETONGUE, school=School.FIRE, visual=PT_FIRE,
)

enchant_frost_217781 = _self_aura(
    ENCHANT_FROST, 'Frost Enchant',
    f'{_D8}, PT1: the frost blades, 12 s. His melee hits leave Frozen Blades (217784). The glow (V PT_FROST, SV '
    '90850) and emote line 2.',
    'His blades frost over.', 'Melee hits slow the target.', icon=_ICON_FROSTBRAND, school=School.FROST,
    visual=PT_FROST,
)

enchant_arcane_217782 = _self_aura(
    ENCHANT_ARCANE, 'Arcane Enchant',
    f'{_D8}, PT1: the arcane blades, 12 s: his melee ignores armor (SPELL_AURA_MOD_TARGET_RESISTANCE on Physical, far '
    'past any armor; the engine floors armor at 0). His finishers are magic and untouched. The glow (V PT_ARCANE, SV '
    '90804) and emote line 3.',
    'His blades hum with arcane force.', 'Melee hits ignore armor.', icon=_ICON_ARCANE_POWER, school=School.ARCANE,
    visual=PT_ARCANE,
    effect=Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_TARGET_RESISTANCE, base_points=ARMOR_IGNORED - 1,
                  die_sides=1, misc_value=_SCHOOL_MASK_PHYSICAL, implicit_target_a=TARGET_UNIT_CASTER,
                  potency_excluded=f'{_D8}: armor ignored, not a damage value'),
)

blade_burn_217783 = spell(
    id=BLADE_BURN, name='Burning Blades', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=BURN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=BURN_HUNDREDTHS[0] - 1, die_sides=1, amplitude=BURN_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_FIRE,
    notes=f'{_D8}, PT1 fire: each melee hit in the fire enchant (refreshed, one stack): 2% (heroic 3%) of the tank row '
          'every second for 4 s (spell_dungeon_refflat_periodic: hundredths, heroic in MiscValueB). Not dispellable. '
          'The numbers are unruled (designer question 2).',
    raw_overrides=kit_raw('Burned by his blades.', '$s1 Fire damage every $t1 sec.', CastingTimeIndex=1,
                          DefenseType=_DEFENSE_MAGIC, EffectMiscValueB_1=BURN_HUNDREDTHS[1],
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(blade_burn_217783, _REFFLAT_PERIODIC)

blade_chill_217784 = standing_in_it(
    BLADE_CHILL,
    f'{_D8}, PT1 frost: each melee hit in the frost enchant: -30% movement for 4 s (refreshed). Not dispellable.',
    name='Frozen Blades', slow_pct=CHILL_PCT, duration_ms=CHILL_MS, desc='Slowed by his blades. Lasts $d.',
    aura_desc='Movement slowed by $s1%.', icon=_ICON_FROSTBRAND,
)

# --- PT2-PT4 the finishers --------------------------------------------------------------------------------------------

flame_sweep_217785 = cast_bar(
    FLAME_SWEEP, 'Flame Sweep', FINISHER_CAST_MS, 'Sweeps his burning blades through everything in front of him.',
    f'{_D8}, PT2: the fire finisher\'s 2 s bar (one plus one per Borrowed Power a fire enchant, 1.5 s apart). The '
    'registry Cone (180 degrees, 10 yd) owns the hit (217786). Not interruptible. V PT_SWEEP (SV 94003).',
    icon=_ICON_FLAMETONGUE, visual=PT_SWEEP, school=School.FIRE,
)

flame_sweep_hit_217786 = resolve_copy(
    FLAME_SWEEP_HIT, 'Flame Sweep', School.FIRE, 'Seared by the sweep.',
    f'{_D8}, PT2: the cone\'s hit, 60% (heroic 90%) of the reference row times Borrowed Power, the tank included (his '
    'row; R2 B). Copy of the resolve spell 205002 (Fire).',
    icon=_ICON_FLAMETONGUE,
)

frost_lance_217787 = cast_bar(
    FROST_LANCE, 'Frost Lance', FINISHER_CAST_MS, 'Hurls a lance of frost down a line.',
    f'{_D8}, PT3: the frost finisher\'s 2 s bar toward his target. The registry Line (30 by 4 yd) owns the hit '
    '(217788) and the slow (217789). Not interruptible.',
    icon=_ICON_ICE_LANCE, school=School.FROST,
)

frost_lance_hit_217788 = resolve_copy(
    FROST_LANCE_HIT, 'Frost Lance', School.FROST, 'Pierced by a lance of frost.',
    f'{_D8}, PT3: the line\'s hit, 50% (heroic 80%) of the reference row (the tank row on the tank) times Borrowed '
    'Power. Copy of the resolve spell 205004 (Frost). V PT_LANCE (SV 7906).',
    icon=_ICON_ICE_LANCE, visual=PT_LANCE,
)

frost_lance_slow_217789 = standing_in_it(
    FROST_LANCE_SLOW,
    f'{_D8}, PT3: the lance\'s rider on everyone it hits: -50% movement for 4 s. Not dispellable.',
    name='Frost Lance', slow_pct=LANCE_SLOW_PCT, duration_ms=LANCE_SLOW_MS, desc='Slowed by frost. Lasts $d.',
    aura_desc='Movement slowed by $s1%.', icon=_ICON_ICE_LANCE,
)

arcane_step_blink_217790 = self_visual(
    ARCANE_STEP_BLINK, 'Arcane Step', PT_BLINK,
    f'{_D8}, PT4: the blink at each end of his step to the farthest player (V PT_BLINK, SV 263). Visual only (the '
    'script moves him).',
    icon=_ICON_BLINK, school=School.ARCANE,
)

arcane_step_217791 = cast_bar(
    ARCANE_STEP, 'Arcane Step', FINISHER_CAST_MS, 'Steps through the arcane and whirls.',
    f'{_D8}, PT4: the arcane finisher\'s 2 s whirlwind bar where he lands. The registry Circle (8 yd) owns the hit '
    '(217792). Not interruptible. V PT_WHIRL (SV 8377; never SV 227).',
    icon=_ICON_WHIRLWIND, visual=PT_WHIRL, school=School.ARCANE,
)

arcane_step_hit_217792 = resolve_copy(
    ARCANE_STEP_HIT, 'Arcane Step', School.ARCANE, 'Cut by the whirling blades.',
    f'{_D8}, PT4: the circle\'s hit, 60% (heroic 90%) of the reference row times Borrowed Power. Copy of the resolve '
    'spell 205007 (Arcane).',
    icon=_ICON_WHIRLWIND,
)

# --- PT5-PT6 Draught of the Demon -------------------------------------------------------------------------------------

draught_217793 = spell(
    id=DRAUGHT, name='Draught of the Demon', school=School.ARCANE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=DRAUGHT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DRAIN_MANA,
    notes=f'{_D8}, PT5: his 8 s drink, from 20 s and every 30 s (heroic 25 s), 2 s after the spot is marked (yell line '
          '4). Rooted, no melee, no finishers while it runs. Not interruptible.',
    raw_overrides=kit_raw('Drinks the demon\'s power.', 'Drinking.', CastingTimeIndex=1, InterruptFlags=0,
                          AuraInterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

stream_beam_217794 = spell(
    id=STREAM_BEAM, name='Draught of the Demon', school=School.ARCANE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=BEAM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DRAIN_MANA,
    notes=f'{_D8}, PT5: the source\'s beam into him, or into the nearest player standing in it (the script recasts it '
          'on a change and stops it at the stream\'s end). Drain Mana 5138\'s beam (V PT_STREAM, SV 12657), the D3 '
          'Flow precedent. Visual only.',
    raw_overrides=kit_raw('Draws the demon\'s power.', 'Fed by the stream.', CastingTimeIndex=1, InterruptFlags=0,
                          AuraInterruptFlags=0, ChannelInterruptFlags=0,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_SUPPRESS_TARGET_PROCS
                          | ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_ALLOW_ACTION_DURING_CHANNEL,
                          SpellVisualID_1=PT_STREAM),
)

stream_hit_217795 = resolve_copy(
    STREAM_HIT, 'Draught of the Demon', School.ARCANE, 'Burned by the demon\'s power.',
    f'{_D8}, PT6: the stream on the players standing in it, every second: 10% (heroic 15%) of the reference row (not '
    'scaled by Borrowed Power). An Overcharged player it touches dies instead (the kit\'s lethal strike). Copy of the '
    'resolve spell 205007 (Arcane).',
    icon=_ICON_DRAIN_MANA,
)

borrowed_power_217796 = _self_aura(
    BORROWED_POWER, 'Borrowed Power',
    f'{_D8}, PT5: a stream that reaches him: +15% damage done a stack (his melee; the script multiplies his finishers '
    'and Counterspell itself, their copies ignore caster modifiers) and one more finisher an enchant. No end, no cap '
    '(the client counter shows at most 255; the script counts on). Not dispellable. V PT_BORROWED (SV 4370).',
    'Gorged on stolen power.', 'Damage done increased by $s1%.', icon=_ICON_DRAIN_MANA, school=School.ARCANE,
    visual=PT_BORROWED, CumulativeAura=CLIENT_STACK_CAP,
    effect=Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                  base_points=BORROWED_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                  implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT),
)

stolen_power_217797 = _player_aura(
    STOLEN_POWER, 'Stolen Power',
    f'{_D8}, PT6: the thief (the player who held the stream longest once it was held 5 s): +20% damage and healing '
    'done for 15 s. V PT_STOLEN (SV 90804).',
    'The Prince\'s power, stolen.', 'Damage and healing done increased by $s1%.', icon=_ICON_ARCANE_POWER,
    school=School.ARCANE, duration_ms=STOLEN_MS, debuff=False, visual=PT_STOLEN,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=STOLEN_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_PCT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT,
                    base_points=STOLEN_PCT - 1, die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_PCT)],
)

overcharged_217798 = _player_aura(
    OVERCHARGED, 'Overcharged',
    f'{_D8}, PT6: the thief, 60 s (the script cuts it to 45 s on normal): the stream no longer counts this player as '
    'a blocker, and a stream tick that touches them kills them. Not dispellable. V PT_OVERCHARGED (SV 4370).',
    'Overloaded with stolen power.', 'Touching another stream is fatal.', icon=_ICON_ARCANE_BLAST,
    school=School.ARCANE, duration_ms=OVERCHARGED_MS, debuff=True, visual=PT_OVERCHARGED,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)

starved_217799 = _self_aura(
    STARVED, 'Starved',
    f'{_D8}, PT6: a stolen stream: +25% damage taken for 8 s, one stack (heroic: one a stolen stream, up to 2). Not '
    'dispellable. V PT_STARVED (SV 90506).',
    'Starved of the demon\'s power.', 'Damage taken increased by $s1%.', icon=_ICON_DRAIN_MANA,
    school=School.ARCANE, duration_ms=STARVED_MS, visual=PT_STARVED, CumulativeAura=STARVED_STACKS,
    effect=Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                  base_points=STARVED_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                  implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT),
)

stream_spot_217804 = _self_aura(
    STREAM_SPOT, 'Draught of the Demon',
    f'{_D8}, PT5: the marked spot on the source, 2 s before the stream and through it (the source despawns at the '
    'end). Visual only (V PT_ARCANE_ALT, SV 90800).',
    'The demon\'s power wells up here.', '', icon=_ICON_DRAIN_MANA, school=School.ARCANE, duration_ms=SPOT_MS,
    visual=PT_ARCANE_ALT,
)

# --- PT7 Counterspell -------------------------------------------------------------------------------------------------

counterspell_217800 = cast_bar(
    COUNTERSPELL, 'Counterspell', COUNTER_CAST_MS, 'Counters every spell being cast around him.',
    f'{_D8}, PT7: from 14 s, every 20 s, only where it fits between finishers and draughts: a 2 s bar (yell line 7). '
    'On the finish every player in the room casting or channeling is caught (217801 / 217802 and 217803). Not '
    'interruptible. The registry Quiet window marks it for the bots.',
    icon=_ICON_COUNTERSPELL, school=School.ARCANE,
)


def _counter_lock(spell_id: int, lock_ms: int, mode: str):
    """PT7 the interrupt and its school lockout: SPELL_EFFECT_INTERRUPT_CAST locks the interrupted spell's school for
    this spell's duration (Spell::EffectInterruptCast). Cast triggered on each player caught."""
    return spell(
        id=spell_id, name='Counterspell', school=School.ARCANE, dispel=0, mechanic=0, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=lock_ms,
        effects=[Effect(type=EffectType.INTERRUPT_CAST, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=_ICON_COUNTERSPELL,
        notes=f'{_D8}, PT7 {mode}: the interrupt on a player caught casting and a {lock_ms // 1000} s lockout of that '
              'school. A cast the effect cannot take (no silence prevention) is stopped by the script with no '
              'lockout (designer question 14).',
        raw_overrides=kit_raw('Counters the target\'s spell.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


counter_lock_217801 = _counter_lock(COUNTER_LOCK, COUNTER_LOCK_MS[0], 'normal')
counter_lock_h_217802 = _counter_lock(COUNTER_LOCK_H, COUNTER_LOCK_MS[1], 'heroic')

counter_hit_217803 = resolve_copy(
    COUNTER_HIT, 'Counterspell', School.ARCANE, 'Punished for casting.',
    f'{_D8}, PT7: the hit on everyone caught: 30% (heroic 50%) of the reference row times Borrowed Power. Copy of the '
    'resolve spell 205007 (Arcane).',
    icon=_ICON_COUNTERSPELL,
)
