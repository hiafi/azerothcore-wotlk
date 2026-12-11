"""
Wailing Caverns build D5, Skum (3674) (.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.5 D5 and
its kick, dispel and immunity table, s3.6, s3.8, s3.9 row 6, s7 #19 A, #28 A, s10; build spec
docs/dungeons/wailing-caverns-rework.md "Skum", rulings 40-43). WP-D5 owns this file: its spells kSpellsSkum
219670-219709 and creatures 301780-301784 of modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h only;
SkumLogic.h names the same ids and holds every number. His stalagmite GOs (301551, 301552) are the core SQL rev
rev_skum_wailing_caverns.sql. He has no text (S: "a thunder lizard, no text").

- 3674 Skum: WP-S0's binding (boss_skum_rework, SmartAI off: the S0 rev drops his row 0, Chained Bolt 6254; the s3.6
  normal health 30,004 = HealthModifier 61.99 on the level 20 warrior base 484; stun immunity 1977, no interrupt
  immunity: Chained Bolt can be kicked; INSTANCE_BIND with both assist flags; detection 12; faction 14 kept). D5 adds
  nothing to it. Heroic 400,000 is WP-H's override (source/world/dungeons/wailing_caverns.py).
- 301780 Skum Stalker: a passive helper (KIT_HELPER, the invisible stalker) summoned for 3 s to play a look where it
  lands (a discharge, a falling stalagmite's impact, a stalagmite broken or spent). No script, no heroic template.
- 301781 Sparking Pool: a passive helper on V's lightning disc (CDI 90832 at disc_scale(4)) under a Sparking Pool for
  its 20 s. No script, no heroic template.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry sets each target's
number: a percent of the reference row, the tank row on a tank, times his Charged multiplier on heroic); every one is
Nature (the reference ladder holds on any armor; rule 2). The kick table (s7 #28 A): Chained Bolt is his one
kickable cast (Nature, the reward on normal, expected on heroic); the Stampede's paw is a Physical bar with
InterruptFlags 0, so a kick's Nature lockout never swallows it (rule 26); every look is triggered. Static and Charged
cannot be dispelled, purged or stripped by a bubble (rule 27).

  219670  Static                a player's meter (stacks, SV 7867), the script sets the count
  219671  Static                his own meter when dragged (stacks, SV 90751)
  219672  Charged               heroic: +5% damage done a stack (his melee; the registry hits multiply in script)
  219673  Discharge             a player's discharge on the carrier: resolve copy
  219674  Discharge             the discharge's bolt on the others: resolve copy (SV 36)
  219675  Discharge             the look on a stalker (SV 3)
  219676  Discharge             his own discharge on the room: resolve copy
  219677  Stampede              the 2.5 s paw (Physical, not interruptible)
  219678  Stampede              a pass: resolve copy
  219679  Stampede              the trail on him at each run (SV 867)
  219680  Stampede              dust (SV 12200): the paw, a stalagmite broken or spent
  219681  Sparking Pool         the landing: resolve copy
  219682  Sparking Pool         its 20 s: resolve copy
  219683  Chained Bolt          the 1.8 s cast at a player (Nature, kickable, SV 36)
  219684  Chained Bolt          each struck player: resolve copy (SV 36)
  219685  Falling Stalagmite    heroic: the 4 yd impact: resolve copy
  219686  Falling Stalagmite    heroic: the impact look on a stalker (SV 8083)
  219687  Live Floor            heroic: going live: resolve copy
  219688  Live Floor            heroic: its 6 s: resolve copy
  219689-219709 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    boss_binding,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    SHIPPED_LIGHTNING_DISC_DISPLAY,
    SK_BOLT,
    SK_DISCHARGE,
    SK_DUST,
    SK_LANE,
    SK_QUAKE,
    SK_STATIC,
    SK_STATIC_BIG,
    disc_scale,
)

_D5 = 'Wailing Caverns build WP-D5 (Skum)'

# --- constants (SkumLogic.h; lib/test_wailing_caverns_skum.py pins each against the header) -------------------------

SKUM = 3674
SKUM_STALKER = 301780               # SkumLogic.h NPC_SKUM_STALKER
SPARK_DISC = 301781                 # SkumLogic.h NPC_SPARK_DISC
PAW_MS = 2500                       # Tune::kPawMs
BOLT_CAST_MS = 1800                 # Tune::kBoltCastMs
POOL_RADIUS_YD = 4.0                # Tune::kPoolRadiusYd
STACK_LIMIT = 255                   # Tune::kStackLimit (the client's counter)
STATIC_MS = 5000                    # Tune::kStaticAuraMs: the player aura's life, refreshed while it shows
CHARGED_DAMAGE_PCT = 5              # Tune::kChargedDamagePct (R-C6 A, CLEAR4: was 10)

_DEFENSE_MAGIC = 1
_PREVENTION_SILENCE = 1
_INTERRUPT_FLAGS_KICKABLE = 15                  # the electrocutioner.py / whitemane.py recipe
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # SharedDefines.h: the cast leaves his swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP
_SCHOOL_MASK_ALL = 127

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock DBC 2026-12-08)
_ICON_CHAINED_BOLT = 165            # Chained Bolt 6254
_ICON_STATIC_CHARGE = 122           # Static Charge 31715
_ICON_LIGHTNING_SHIELD = 19         # Lightning Shield 324
_ICON_SUPERCHARGE = 320             # Ramstein's Lightning Bolts 17668 (Supercharge's icon)
_ICON_TRAMPLE = 168                 # Trample 5568
_ICON_THUNDERCLAP = 199             # Thunderclap 8147
_ICON_LANDSLIDE = 66                # Landslide 21808

_RAW_HIT_ATTRS = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

# S0's binding, unchanged (one creature_template_columns call per entry: never declare 3674 twice).
skum_3674 = creature_template_columns(SKUM, **boss_binding(SKUM))

skum_stalker_301780 = creature_template(
    SKUM_STALKER, 'Skum Stalker', **{**KIT_HELPER, 'minlevel': 20, 'maxlevel': 20, 'rank': 0, 'unit_class': 1,
                                     'type': TYPE_NOT_SPECIFIED},
)
creature_model(SKUM_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

spark_disc_301781 = creature_template(
    SPARK_DISC, 'Sparking Pool', **{**KIT_HELPER, 'minlevel': 20, 'maxlevel': 20, 'rank': 0, 'unit_class': 1,
                                    'type': TYPE_NOT_SPECIFIED},
)
creature_model(SPARK_DISC, display_id=SHIPPED_LIGHTNING_DISC_DISPLAY, scale=disc_scale(POOL_RADIUS_YD))


# --- helpers ---------------------------------------------------------------------------------------------------------

def _stacks(*, spell_id: int, name: str, visual: int, icon: int, target: int, debuff: bool, duration_ms: int,
            desc: str, aura_desc: str, notes: str):
    """A DUMMY aura whose stack count the script sets (CumulativeAura 255, the client's counter), not dispellable or
    purgeable (Dispel 0) and NO_IMMUNITIES (a bubble or Ice Block does not strip it, rule 27); dropped on a map
    change."""
    attributes = ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else 0)
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=(RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0), duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=target)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, CumulativeAura=STACK_LIMIT, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- Static ----------------------------------------------------------------------------------------------------------

static_219670 = _stacks(
    spell_id=219670, name='Static', visual=SK_STATIC, icon=_ICON_STATIC_CHARGE, target=TARGET_UNIT_TARGET_ANY,
    debuff=True, duration_ms=STATIC_MS,
    desc='Every step builds static. At 20 it discharges.',
    aura_desc='Moving builds static. At 20 it discharges into you and the allies near you.',
    notes=f'{_D5}, Static: one stack per yard the player moved on his room\'s floor (horizontal; a teleport adds '
          'none), from 5 s after the pull; normal drains 2 a second standing still, heroic never (only a stalagmite, '
          '5 a second within 3 yd). Set by the script every 250 ms (its life refreshed while it shows, so one left by '
          'a crash runs out). At 20 the player discharges (219673, 219674) and it resets. The descriptor\'s move cost '
          'reads this count on normal only (bots above 12 make no optional move; heroic none, R-C8 B); heroic drain '
          'trips start above 4 (R-C3 C). Not dispellable, NO_IMMUNITIES. Static Charge 31715\'s SV 7867 (V '
          'SK_STATIC). Removed on his reset, evade or death.',
)

skum_static_219671 = _stacks(
    spell_id=219671, name='Static', visual=SK_STATIC_BIG, icon=_ICON_LIGHTNING_SHIELD, target=TARGET_UNIT_CASTER,
    debuff=False, duration_ms=-1,
    desc='Every yard Skum is dragged builds static. At 20 it discharges on the room.',
    aura_desc='Dragged, Skum builds static. At 20 it discharges on everyone.',
    notes=f'{_D5}, Skum\'s Static: his own meter, the yards he is dragged (never a Stampede), the same rules as a '
          'player\'s. At 20 he discharges on the room (219676) and it resets. Gnomeregan\'s big voltage SV 90751 (V '
          'SK_STATIC_BIG; small orbs would vanish on a 12 yd lizard). Gone on his reset, evade or death.',
)

charged_219672 = spell(
    id=219672, name='Charged', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=CHARGED_DAMAGE_PCT, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SUPERCHARGE,
    notes=f'{_D5}, heroic Charged: one stack per discharge, a player\'s or his own, no cap (the client shows up to '
          '255; the script\'s count goes on). Each stack is +5% damage done (SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, '
          'every school: his melee; his registry hits ignore caster modifiers and take the same multiplier in script, '
          'so the reference hits stay exact) and his periods 5% shorter (script). Reasserted every second (rule 25). '
          'Not purgeable; gone on his reset, evade or death. No look of its own (his big Static stays on him).',
    raw_overrides=kit_raw('Damage dealt increased by $s1% and every attack comes faster.',
                          'Damage dealt increased by $s1% per application.', instant=True, CumulativeAura=STACK_LIMIT,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

discharge_hit_219673 = resolve_copy(
    219673, 'Discharge', School.NATURE, 'Built-up static discharges.',
    f'{_D5}, a player\'s discharge at 20 Static: 30% (heroic 50%, times Charged) of the reference row to the carrier '
    'with Weakened, the tank row on a tank. Registry tag 694. Copy of the resolve spell 205001 (Nature).',
    icon=_ICON_STATIC_CHARGE,
)

discharge_bolt_219674 = resolve_copy(
    219674, 'Discharge', School.NATURE, 'The discharge leaps to nearby allies.',
    f'{_D5}, the discharge\'s bolt: normal 15% to every other player within 8 yd of the carrier; heroic a chain from '
    'the carrier to the nearest player within 8 yd of the last, no limit, 25% on the first and each jump 25% more '
    '(times Charged). No Weakened. Registry tag 694. Copy of the resolve spell 205001 (Nature), Chained Bolt\'s SV 36.',
    icon=_ICON_CHAINED_BOLT, visual=SK_BOLT,
)

discharge_look_219675 = self_visual(
    219675, 'Discharge', SK_DISCHARGE,
    f'{_D5}, a discharge\'s look, cast by a Skum Stalker 301780 (triggered) at the carrier\'s feet, or at his for his '
    'own. SV 3 (V SK_DISCHARGE). Look only.',
    icon=_ICON_STATIC_CHARGE, school=School.NATURE,
)

skum_discharge_219676 = resolve_copy(
    219676, 'Discharge', School.NATURE, 'Skum\'s static discharges through the cavern.',
    f'{_D5}, his own discharge at 20 Static: 15% (heroic 25%, times Charged) of the reference row to every player, the '
    'tank row on the tank, no Weakened (a group failure; on normal at most one each 15 s, rule 81). Registry tag 695. '
    'Copy of the resolve spell 205001 (Nature).',
    icon=_ICON_LIGHTNING_SHIELD,
)

# --- Stampede --------------------------------------------------------------------------------------------------------

stampede_paw_219677 = spell(
    id=219677, name='Stampede', school=School.NORMAL, cast_time_ms=PAW_MS, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_TRAMPLE,
    notes=f'{_D5}, the Stampede\'s paw: a 2.5 s bar (every 20 s, 10 s under 25%; R-C9 B) while the lane through a '
          'random player toward the wall (at most 15 yd, R-C9 A) is drawn. Physical and not interruptible '
          '(InterruptFlags 0, PreventionType 0): his kickable Chained Bolt locks Nature only (rule 26). No visual of '
          'its own: he paws with emote state 474 and the dust 219680. The tracked registry Line beside it is the hit. '
          'Leaves his swing timer alone.',
    raw_overrides=kit_raw('Skum paws the ground, then charges.', InterruptFlags=0, PreventionType=0,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

stampede_hit_219678 = resolve_copy(
    219678, 'Stampede', School.NATURE, 'Trampled by a charging thunder lizard.',
    f'{_D5}, a Stampede pass: the 8 yd lane out (to the wall, at most 15 yd) and back, once per pass, 40% (heroic '
    '60%, times Charged) of the reference row and Weakened, the tank row on the tank. Registry tag 690. Copy of the '
    'resolve spell 205001 (Nature: the ladder holds on any armor).',
    icon=_ICON_TRAMPLE,
)

stampede_look_219679 = self_visual(
    219679, 'Stampede', SK_LANE,
    f'{_D5}, the Stampede\'s trail, cast on himself (triggered) as each run starts. Charge\'s SV 867 (V SK_LANE). Look '
    'only.',
    icon=_ICON_TRAMPLE,
)

dust_219680 = self_visual(
    219680, 'Stampede', SK_DUST,
    f'{_D5}, dust: the paw (on him), the wall impact (on him), a stalagmite broken or spent (on a Skum Stalker). SV '
    '12200 (V SK_DUST). Look only.',
    icon=_ICON_TRAMPLE,
)

# --- Sparking Pool ---------------------------------------------------------------------------------------------------

pool_hit_219681 = resolve_copy(
    219681, 'Sparking Pool', School.NATURE, 'Lightning gathers underfoot.',
    f'{_D5}, Sparking Pool lands: first at 5 s, then every 10 s, a 4 yd circle under a random player on a 2 s marker, '
    '20% (heroic 50%, times Charged) and Weakened, the tank row on the tank. Registry tag 691. Copy of the resolve '
    'spell 205001 (Nature).',
    icon=_ICON_STATIC_CHARGE,
)

pool_linger_219682 = resolve_copy(
    219682, 'Sparking Pool', School.NATURE, 'The ground crackles.',
    f'{_D5}, the pool\'s 20 s under a Sparking Pool disc 301781: 5% (heroic 20%, times Charged) a second, no Weakened. '
    'At most 2 live (a third ends the oldest). Registry tag 691. Copy of the resolve spell 205001 (Nature).',
    icon=_ICON_STATIC_CHARGE,
)

# --- Chained Bolt ----------------------------------------------------------------------------------------------------

chained_bolt_219683 = spell(
    id=219683, name='Chained Bolt', school=School.NATURE, cast_time_ms=BOLT_CAST_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_CHAINED_BOLT,
    notes=f'{_D5}, Chained Bolt (kept, ruling 41; a copy, rule 84: the stock 6254 stays for the Druid trash): first at '
          '8 s, then every 12 s, a 1.8 s cast at a random player, tank included. His one kickable cast (s7 #28 A: '
          'InterruptFlags 15, silence; Nature): the reward on normal, expected on heroic (the descriptor\'s '
          'interrupt). When it lands the script strikes the target and jumps (219684). Chained Bolt 6254\'s SV 36. '
          'Ignores line of sight; leaves his swing timer alone.',
    raw_overrides=kit_raw('A bolt of lightning that leaps to nearby enemies.', DefenseType=_DEFENSE_MAGIC,
                          SpellVisualID_1=SK_BOLT, PreventionType=_PREVENTION_SILENCE,
                          InterruptFlags=_INTERRUPT_FLAGS_KICKABLE, **_RAW_HIT_ATTRS),
)

chained_bolt_hit_219684 = resolve_copy(
    219684, 'Chained Bolt', School.NATURE, 'The bolt leaps to the nearest ally.',
    f'{_D5}, each player the bolt strikes: the target, then the nearest player within 8 yd of the last one struck, at '
    'most 2 jumps (heroic no limit). 15% each (heroic 30% on the target and each jump 25% more than the last, times '
    'Charged), the tank row on the tank, no Weakened. Registry tag 693. Copy of the resolve spell 205001 (Nature), SV '
    '36.',
    icon=_ICON_CHAINED_BOLT, visual=SK_BOLT,
)

# --- heroic: the stalagmites and the Live Floor ----------------------------------------------------------------------

stalactite_hit_219685 = resolve_copy(
    219685, 'Falling Stalagmite', School.NATURE, 'The ceiling gives way.',
    f'{_D5}, heroic: each Stampede wall impact drops two stalagmites (U6 B) at marked spots (uniform over the floor '
    'cells, 6 yd from the others): a 2 s, 4 yd marker, 50% (times Charged) and Weakened, the tank row on the tank. '
    'Registry tag 692. Copy of the resolve spell 205001 (Nature).',
    icon=_ICON_LANDSLIDE,
)

stalactite_look_219686 = self_visual(
    219686, 'Falling Stalagmite', SK_QUAKE,
    f'{_D5}, heroic: the falling stalagmite\'s impact, cast by a Skum Stalker 301780 (triggered). SV 8083 (V '
    'SK_QUAKE). Look only.',
    icon=_ICON_LANDSLIDE,
)

live_floor_hit_219687 = resolve_copy(
    219687, 'Live Floor', School.NATURE, 'The floor comes alive with lightning.',
    f'{_D5}, heroic Live Floor: first at 20 s, then every 40 s, three of the room\'s four quarters on a 4 s warning '
    '(the safe one drawn blue, never the last one): 60% (times Charged) and Weakened as they go live, the tank row on '
    'the tank. Registry tag 698. Copy of the resolve spell 205001 (Nature).',
    icon=_ICON_THUNDERCLAP,
)

live_floor_burn_219688 = resolve_copy(
    219688, 'Live Floor', School.NATURE, 'The floor burns with lightning.',
    f'{_D5}, heroic Live Floor: the three live quarters for 6 s, 30% (times Charged) a second, no Weakened. Registry '
    'tag 698. Copy of the resolve spell 205001 (Nature).',
    icon=_ICON_THUNDERCLAP,
)
