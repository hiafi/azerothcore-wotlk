"""
Maraudon build D7, Landslide (12203) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D7, s3.6; build spec
docs/dungeons/maraudon-rework.md). WP-D7 owns this file: its spells sit in 222690-222759, its creatures in 302076-302083
(modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h). The C++ names the same ids at the same offsets
(LandslideLogic.h); lib/test_mara_landslide.py checks both.

- 12203 Landslide: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity 1972, INSTANCE_BIND with both assist flags, detection 12): warrior 48 base 2,062 x 82.445 = 170,002; the
  stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never declare it
  twice): a WP adds its columns to this call. The D7 rev (rev_landslide_maraudon.sql) drops his four stock SmartAI rows
  (Landslide 21808, Knock Away 10101, Trample 5568, the minions' despawn: the script replaces each) and adds his four
  boss emotes.
- 302076 Theradrim Shardling: the Debris (npc_theradrim_shardling), the look of 11783 (CDI 12310; 11783 itself stays
  stock: the inner caves' Theradrim Guardians summon it). Level 45, 1,000 health (warrior 45 base 1,848 x 0.5412 =
  1,001; the script sets 1,000 / heroic 3,000 through Flex::SetHealth until WP-H mints its heroic template, and x2 a
  Compacted ride). Its swing is the script's (the Strike copy, 1.5% / 3% of the reference row every 2 s), so the
  template does no melee damage (DamageModifier 0). Landslide's faction 91, an elemental, no loot, no XP.
- 302077 Avalanche Boulder: a rolling boulder (npc_avalanche_boulder; kit helper, the invisible stalker wearing the
  State 94179 body: Fiery Boulder's CDI 15435 is InvisibleMan, VISUALS-REPORT).
- 302078 Avalanche Dust: the dust stalker along a rolling lane through the cast (kit helper, the invisible stalker).

Spells (222690-222704):
  222690  Avalanche          the 3 s bar facing the north wall (SV 94177)
  222691  Avalanche          a lane's hit (resolve copy, Physical): 40% (heroic 80%) and the knockdown rider
  222692  Knocked Down       the lane's rider: a 2 s stun (it stands in for Weakened)
  222693  Tremor             the slide's first break: 6% (heroic 12%) to everyone (script base point)
  222694  Roll Back In       a Shardling riding the slide: 3 s, SV 12187 (Cosmetic - Boulder State 55766)
  222695  Compacted          heroic: a Shardling that rode, x2 health and damage a stack (5 the ceiling), 15% larger
  222696  Trample            the 2 s bar, head lowered
  222697  Trample            the line's and the circle's hit (resolve copy, Physical): 35% (heroic 70%) + Weakened
  222698  Trample            the charge trail (SV 867)
  222699  Knock Away         a copy of Knock Away 10101 (rule 84): 15% (heroic 30%) and a 25 yd throw, no threat effect
  222700  Strike             a Shardling's swing (rule 84, after Strike 13584): 1.5% (heroic 3%) every 2 s
  222701  Avalanche          the boulder's body: a State on the stalker (SV 94179)
  222702  Avalanche          the dust along a rolling lane (SV 94178)
  222703  Avalanche          the rock he tears loose, a missile to each lane's head (SV 10475)
  222704  Avalanche          a boulder breaking (SV 12200)

Visual ids are VISUALS-REPORT's picks: local constants here under the names V's _visuals.py LS block carries (the D7
report's shared-file request: import them from there once V's file lands).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    heroic_entry,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    self_visual,
)

_D7 = 'Maraudon build WP-D7 (Landslide)'

LANDSLIDE = 12203
NPC_THERADRIM_SHARDLING = 302076
NPC_AVALANCHE_BOULDER = 302077
NPC_LANE_DUST = 302078

SPELL_AVALANCHE_BAR = 222690
SPELL_BOULDER_HIT = 222691
SPELL_KNOCKDOWN = 222692
SPELL_TREMOR = 222693
SPELL_ROLL_BACK_IN = 222694
SPELL_COMPACTED = 222695
SPELL_TRAMPLE_BAR = 222696
SPELL_TRAMPLE_HIT = 222697
SPELL_TRAMPLE_LOOK = 222698
SPELL_KNOCK_AWAY = 222699
SPELL_STRIKE = 222700
SPELL_BOULDER_BODY = 222701
SPELL_LANE_DUST = 222702
SPELL_ROCK_THROW = 222703
SPELL_BREAK = 222704
SPELLS_USED = 15

# VISUALS-REPORT picks (the names of V's _visuals.py LS block: LS_BODY_CDI 12293 is his own display, untouched here).
LS_SHARD_CDI = 12310                # ElementalEarth x0.5, the look of Theradrim Shardling 11783
LS_STALKER_CDI = 11686              # the invisible stalker
LS_BOULDER = 94179                  # new: Boulder_Missile at 8.0 as a State on a stalker (about 4.2 yd; V mints it)
LS_ROCK = 10475                     # the thrown boulder (x2.25 missile on an arc)
LS_AVALANCHE = 94177                # new: Landslide 21808's SV 6199 without its StunSwirl, shake kept (V mints it)
LS_LANE = 94178                     # new: grounddust at 1.5 as a State (not Cave In's SV 8455; V mints it)
LS_BREAK = 12200                    # DustCloud x2
LS_TRAMPLE = 867                    # ChargeTrail (Trample 5568's SV 672 is only a shout ring)
LS_KNOCK = 2069                     # Knock Away 10101
LS_ROLL_BACK = 12187                # Cosmetic - Boulder State 55766
LS_STRIKE = 39                      # Strike 13584

# The C++ Tune (LandslideLogic.h); the DT test reads both.
AVALANCHE_CAST_MS = 3000            # Tune::kAvalancheCastMs
KNOCKDOWN_MS = 2000                 # Tune::kKnockdownMs
ROLL_BACK_MS = 3000                 # Tune::kRollBackMs
COMPACTED_CEILING = 5               # Tune::kCompactedCeiling
COMPACTED_SCALE_PCT = 15            # Tune::kCompactedScalePct
TRAMPLE_CAST_MS = 2000              # Tune::kTrampleCastMs
KNOCK_MISC_VALUE = 200              # Tune::kKnockMiscValue: 20 yd/s across
KNOCK_BASE_POINTS = 120             # Tune::kKnockBasePoints: 12 yd/s up (BasePoints 119 + DieSides 1)
ROCK_SPEED = 20.0                   # the thrown rock's missile speed (a look only)

LEVEL_BOSS = 48
LEVEL_SHARDLING = 45
SHARDLING_HEALTH_MODIFIER = 0.5412  # warrior 45 base 1,848 x 0.5412 = 1,000.1 -> 1,001 (s3.6: 1,000)

FACTION_LANDSLIDE = 91              # 12203's stock faction

TEXTS = [
    boss_emote(0, '%s tears at the wall. The cave begins to slide!'),
    boss_emote(1, '%s drags the debris back into the slide!'),
    boss_emote(2, '%s lowers his head at $n!'),
    boss_emote(3, '%s roars. Every wall is coming down!'),
]
TEXT_COMMENT = 'Landslide (Maraudon build D7)'

# Stock icons (stock Spell.dbc SpellIconID): Landslide 21808 and Ground Tremor 6524 icon 66; Trample 5568 icon 168;
# Knock Away 10101 icon 314; Strike 13584 icon 856; Cave In 36240 and Boulder Impact 46895 icon 132.
_ICON_LANDSLIDE = 66
_ICON_TRAMPLE = 168
_ICON_KNOCK = 314
_ICON_STRIKE = 856
_ICON_BOULDER = 132

_MECHANIC_STUN = 12
_DEFENSE_MELEE = 2
_PREVENTION_PACIFY = 2
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map
_SCRIPT_BASE_POINT = f'{_D7}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_HIT_RAW = {k: v for k, v in RESOLVE_RAW.items() if k != 'CastingTimeIndex'}
_ADD_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _helper(script: str = '') -> dict:
    return {**kit_helper(kit_creature(faction=FACTION_LANDSLIDE, type=TYPE_NOT_SPECIFIED)), 'minlevel': LEVEL_BOSS,
            'maxlevel': LEVEL_BOSS, 'rank': 0, 'unit_class': 1, 'ScriptName': script}


def _lasting_look(spell_id: int, visual: int, notes: str):
    """A lasting DUMMY aura the caster puts on itself (no handler): the State visual plays while it is up."""
    return spell(
        id=spell_id, name='Avalanche', school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON_BOULDER, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A hit the script casts triggered with its own amount (CastCustomSpell bp0 = RefFlatOn): an exact number, no
    crit, always hits, ignores caster modifiers and line of sight, no threat."""
    raw = kit_raw(desc, **_SCRIPT_HIT_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BASE_POINT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the units --------------------------------------------------------------------------------------------------------

landslide_12203 = creature_template_columns(LANDSLIDE, **boss_binding(LANDSLIDE))

shardling_302076 = creature_template(
    NPC_THERADRIM_SHARDLING, 'Theradrim Shardling',
    **{**kit_creature(faction=FACTION_LANDSLIDE, type=TYPE_ELEMENTAL), 'minlevel': LEVEL_SHARDLING,
       'maxlevel': LEVEL_SHARDLING, 'rank': 0, 'unit_class': 1, 'unit_flags': 0, 'DamageModifier': 0.0,
       'HealthModifier': SHARDLING_HEALTH_MODIFIER, 'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0,
       'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'flags_extra': _ADD_FLAGS_EXTRA,
       'ScriptName': 'npc_theradrim_shardling', **_heroic_column(NPC_THERADRIM_SHARDLING)},
)
creature_model(NPC_THERADRIM_SHARDLING, display_id=LS_SHARD_CDI)

boulder_302077 = creature_template(NPC_AVALANCHE_BOULDER, 'Avalanche Boulder', **_helper('npc_avalanche_boulder'))
creature_model(NPC_AVALANCHE_BOULDER, display_id=LS_STALKER_CDI)

dust_302078 = creature_template(NPC_LANE_DUST, 'Avalanche Dust', **_helper())
creature_model(NPC_LANE_DUST, display_id=LS_STALKER_CDI)

# --- Avalanche --------------------------------------------------------------------------------------------------------

avalanche_bar_222690 = cast_bar(
    SPELL_AVALANCHE_BAR, 'Avalanche', AVALANCHE_CAST_MS, 'Tears at the wall. The cave begins to slide.',
    f'{_D7}: the 3 s bar facing the north wall (the emote "tears at the wall. The cave begins to slide!"); the rolling '
    'lanes are registry lanes on the fixed frame (BM LaneBuilder::Pattern, tags 1320 and heroic 1321) whose warning '
    'is this bar; the dust falls along them and a rock is thrown to each lane\'s head as it starts. Not interruptible '
    '(the lanes are the warning). V LS_AVALANCHE = SV 94177 (Landslide 21808\'s SV 6199 without its StunSwirl).',
    icon=_ICON_LANDSLIDE, visual=LS_AVALANCHE,
)

boulder_hit_222691 = resolve_copy(
    SPELL_BOULDER_HIT, 'Avalanche', School.NORMAL, 'A boulder rolls over you.',
    f'{_D7}: a lane\'s hit as its boulder passes (the registry projectile tracking the boulder): 40% (heroic 80%) of '
    'the reference row, the tank row on the tank, and the 2 s knockdown 222692 (it stands in for Weakened). A player '
    'where two heroic boulders cross takes both. A copy of the mod-boss-mechanics resolve spell (Physical).',
    icon=_ICON_BOULDER,
)

knockdown_222692 = spell(
    id=SPELL_KNOCKDOWN, name='Knocked Down', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=KNOCKDOWN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    mechanic=_MECHANIC_STUN, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BOULDER,
    notes=f'{_D7}: the boulder\'s rider (the registry casts it on every player a lane hits, the tank too): 2 s, the '
          'nod to the stock Landslide stun; it stands in for Weakened. A stun (Mechanic 12), so stun breakers work; '
          'the 2 s limit (spec Loss of control). Not dispellable.',
    raw_overrides=kit_raw('Knocked down by a boulder.', aura_text('Knocked down.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

tremor_222693 = _script_hit(
    SPELL_TREMOR, 'Tremor', School.NATURE, 'The cave shakes as a boulder breaks.',
    f'{_D7}: the first boulder of each slide to break shakes the cave: one hit on every fight player of 6% (heroic '
    '12%) of the reference row (RefFlatOn: the tank row on the tank), cast (triggered) by Landslide with the base '
    'point the script computes. Nature (an exact amount, no armor; Ground Tremor 6524\'s icon). Live-only tag 1325.',
    icon=_ICON_LANDSLIDE,
)

roll_back_in_222694 = spell(
    id=SPELL_ROLL_BACK_IN, name='Roll Back In', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=ROLL_BACK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    mechanic=_MECHANIC_STUN, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BOULDER,
    notes=f'{_D7}: a Shardling riding the slide (the Shardlings alive at an Avalanche cast that close a lane): it '
          'curls into a boulder for the 3 s bar and comes out alive where it stood (heroic: Compacted 222695). V '
          'LS_ROLL_BACK = SV 12187 (Cosmetic - Boulder State 55766). It casts it on itself (triggered).',
    raw_overrides=kit_raw('Rolls back into the slide.', aura_text('Riding the slide.'), instant=True,
                          SpellVisualID_1=LS_ROLL_BACK, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

compacted_222695 = spell(
    id=SPELL_COMPACTED, name='Compacted', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=COMPACTED_SCALE_PCT,
                    die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=f'{_D7}: a size per stack, not a damage or heal value')],
    spell_icon_id=_ICON_LANDSLIDE,
    notes=f'{_D7}: heroic, a Shardling that rode a slide comes out compacted: the script doubles its health '
          '(Flex::SetHealth, the percent kept) and its swing each ride; this stack is the look and the count, 15% '
          'larger a stack. No design cap: 5 stacks (x32) is the technical ceiling (logged, rule 48) and the visual '
          'cap (RB-121). Not dispellable.',
    raw_overrides=kit_raw('Packed harder by the slide.', aura_text('Compacted. Health and damage doubled each ride.'),
                          instant=True, CumulativeAura=COMPACTED_CEILING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Trample ----------------------------------------------------------------------------------------------------------

trample_bar_222696 = cast_bar(
    SPELL_TRAMPLE_BAR, 'Trample', TRAMPLE_CAST_MS, 'Lowers his head to charge.',
    f'{_D7}: the 2 s bar 10 s after each Avalanche cast (the emote "lowers his head at $n!"): the 8 yd registry line '
    'from him to the farthest player beyond 15 yd (the kit\'s LaneCharge, tag 1323), or a 10 yd circle round him '
    '(tag 1324) when nobody is. Not interruptible.',
    icon=_ICON_TRAMPLE,
)

trample_hit_222697 = resolve_copy(
    SPELL_TRAMPLE_HIT, 'Trample', School.NORMAL, 'Trampled.',
    f'{_D7}: Trample\'s line and circle hit: 35% (heroic 70%) of the reference row and Weakened. Shardlings on the '
    'line are crushed by the script as it lands. A copy of the mod-boss-mechanics resolve spell (Physical).',
    icon=_ICON_TRAMPLE,
)

trample_look_222698 = self_visual(
    SPELL_TRAMPLE_LOOK, 'Trample', LS_TRAMPLE,
    f'{_D7}: the trail on him as he charges down the line. V LS_TRAMPLE = SV 867 (ChargeTrail; Trample 5568\'s SV 672 '
    'is only a shout ring). Look only.',
    icon=_ICON_TRAMPLE,
)

# --- Knock Away -------------------------------------------------------------------------------------------------------

knock_away_222699 = spell(
    id=SPELL_KNOCK_AWAY, name='Knock Away', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BASE_POINT),
             Effect(type=EffectType.KNOCK_BACK, base_points=KNOCK_BASE_POINTS - 1, die_sides=1,
                    misc_value=KNOCK_MISC_VALUE, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_KNOCK,
    notes=f'{_D7}: a copy of Knock Away 10101 (rule 84) without its threat effect and without spell_gen_knock_away: '
          'as the Avalanche bar starts, every second slide (heroic every slide), 15% (heroic 30%) of the tank row on '
          'his target (the script\'s base point, RefFlatOn) and a throw straight away from him: MiscValue 200 = 20 '
          'yd/s across, BasePoints 119 + DieSides 1 = 12 yd/s up, about 25 yd on flat floor (less with a wall behind). '
          'Physical, an exact amount. V LS_KNOCK = SV 2069.',
    raw_overrides=kit_raw('Knocks the target away.', SpellVisualID_1=LS_KNOCK, **_SCRIPT_HIT_RAW),
)

# --- the Shardling ----------------------------------------------------------------------------------------------------

strike_222700 = spell(
    id=SPELL_STRIKE, name='Strike', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=5.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BASE_POINT)],
    spell_icon_id=_ICON_STRIKE,
    notes=f'{_D7}: a Shardling\'s swing, after the stock Strike 13584 (rule 84; designer question 3: the stock 5-11 s '
          'Strike becomes its 2 s swing): 1.5% (heroic 3%) of the reference row every 2 s on its target in melee range '
          '(the script\'s base point, RefFlatOn; x2 a Compacted ride). Physical, a melee attack (it can be dodged or '
          'parried; pacify prevents it). Stock look SV 39.',
    raw_overrides=kit_raw('A heavy blow.', instant=True, DefenseType=_DEFENSE_MELEE, PreventionType=_PREVENTION_PACIFY,
                          SpellVisualID_1=LS_STRIKE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- the boulder's looks ----------------------------------------------------------------------------------------------

boulder_body_222701 = _lasting_look(
    SPELL_BOULDER_BODY, LS_BOULDER,
    f'{_D7}: the boulder\'s body: the Avalanche Boulder 302077 (the invisible stalker) wears it from its spawn at the '
    'lane\'s head until it breaks. V LS_BOULDER = SV 94179 (Boulder_Missile at 8.0 as a State, about 4.2 yd; V mints '
    'it in patch-M). Look only.',
)

lane_dust_222702 = _lasting_look(
    SPELL_LANE_DUST, LS_LANE,
    f'{_D7}: the dust and pebbles falling along a rolling lane through the 3 s bar: each Avalanche Dust 302078 (one '
    'every 14 yd of the lane\'s path, 40 standing at most) wears it until it despawns as the bar ends. V LS_LANE = SV '
    '94178 (grounddust at 1.5 as a State; Cave In\'s SV 8455 is WRONG). Look only.',
)

rock_throw_222703 = spell(
    id=SPELL_ROCK_THROW, name='Avalanche', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BOULDER,
    notes=f'{_D7}: the rock he tears loose as the bar starts, a missile from him to each boulder at its lane\'s head. '
          'V LS_ROCK = SV 10475 (the thrown boulder). Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=LS_ROCK, Speed=ROCK_SPEED, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

break_222704 = self_visual(
    SPELL_BREAK, 'Avalanche', LS_BREAK,
    f'{_D7}: a boulder breaking at its lane\'s end (the Debris and, the slide\'s first, Tremor). V LS_BREAK = SV 12200 '
    '(DustCloud x2). Look only.',
    icon=_ICON_BOULDER,
)
