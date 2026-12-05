"""
Zul'Gurub build WP-D3: High Priestess Mar'li (14510), normal and heroic (.agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.3, s3.5 rules 1-40, s7 #20 A, #26 A, Df-31; build spec docs/dungeons/zul-gurub-rework.md
"High Priestess Mar'li", ML1-ML14 and ML20). WP-D3 owns this file: spells 215600-215623 of the slice 215600-215669
(215624-215669 spare; the hard mode D3H has 215670-215699 in marli_hard_mode.py) and creatures 301420-301424 (D3H takes
the top of 301420-301434). modules/mod-dungeon-bosses src/ZulGurub/MarliLogic.h names the same ids and holds every
number; lib/test_zul_gurub_marli.py pins both sides. Her new texts (groups 5-9) and the stock eggs made dressing are
the D3 rev (data/sql/updates/pending_db_world/rev_1796343203042161016.sql).

- 14510 High Priestess Mar'li: bound here (boss_marli_rework, SmartAI off); health from the raid frame (210,000 a
  player, heroic 215,000), so her HealthModifier stays stock; flags_extra (INSTANCE_BIND) never named (s7 #1 B).
- 15041 Spawn of Mar'li (stock): bound to npc_marli_brood_rework and run 8.3 yd/s (speed_run 1.19: "about 6 sec away
  at 50 yd"); 5,000 flat at the pull's test scale (the script), 15,000 Full Grown (GAP-1, rule 20 B).
- 301420 Silk Cocoon: the vehicle (s7 #26 A: Vehicle 531, the Strangulate seat 6166: uncontrolled, no attack,
  selectable, so the player inside is healed by frame) on Cocoon.mdx CDI 16213 at 0.8; 10,000 flat (the script); never
  fights (npc_marli_cocoon_rework, NullCreatureAI); walks 2.5 yd/s (normal drag) and runs 3.15 yd/s (heroic, GAP-1).
- 301421 Hatchling (H): 2,000 flat (GAP-1), CDI 957; the brood AI (feeds, never grows).
- 301422 Brood Webber (H): 30,000 flat, CDI 23569; never melees; Web Pull and Wrap are kickable.
- 301423 Brood Burster (H): 20,000 flat, CDI 963; no threat list, half a player's run (speed_run 0.5).
- 301424 Brood Leaper (H): 25,000 flat, CDI 18831; no threat list, leaps.

Percent hits are the kit's spell_dungeon_refflat_damage / _periodic (the percent in hundredths in the effect, heroic in
EffectMiscValueB; RefFlatOn: the tank row on a tank) with the caster as owner (BM's MapTiers pin 309:60h for every
owner on the map). Area hits add spell_zg_marli_fight_only (s3.5 rule 14: units fighting the caster, never a wrapped
player). Kicks: Drain Life (Shadow) and Enlarge (Arcane) are hers, Web Pull and Wrap (Nature) the Webber's; her
must-land hits are triggered instants (Nature), so no kick locks one out (rule 20). Dispels: the Volley's poison and
Brood Venom (a reward); Corrosive Poison, Silk Wrap and the eggs cannot be dispelled.

  215600  Silk Wrap               ML2 the wrapped player's aura (Web Wrap 28622's SV 7610)
  215601  Poison Bolt Volley      ML7 20% and 15% over 10 s, Poison
  215602  Drain Life              ML8 7 s channel, 12% a second, kick
  215603  Drain Life              ML8 the heal on her, 0.5% of her health a tick (script amount)
  215604  Enlarge                 ML8 2 s cast on a Spawn, +50% damage done, Magic (purge)
  215605  Corrosive Poison        ML5 20% over 30 s, armor -20% a stack, 5 stacks
  215606  Poison Shock            ML6 the Spread's resolve copy (Nature)
  215607  Web Spray               ML4 her spray look
  215608  Webbed                  ML4 the lane's rider: 30% speed
  215609  Feed                    ML3 a brood unit's bite on the wrapped: 5% (H 8%)
  215610  Latched                 ML3 a feeding brood unit (the bots' kill order reads it)
  215611  Feeding                 ML3 the blood chain to the wrapped (SV 7270)
  215612  Full Grown              ML3 +100% damage done, +50% attack speed
  215613  The Brood Wakes         ML20 +200% damage done
  215614  Hatch                   the egg's burst on a hatched unit (SV 7204)
  215615  Egg Carrier             ML9 (H) 1 egg per 2 s inside, 20 at most
  215616  Brood Venom             ML11, ML12 (H) 5% a second for 6 s, Poison
  215617  Burst                   ML11 (H) 8 yd, 30%
  215618  Burst                   ML11 (H) killed on the way: 4 yd, 30%
  215619  Leap                    ML12 (H) 15%
  215620  Web Pull                ML10 (H) 2 s cast, kick
  215621  Wrap                    ML10 (H) 5 s channel, kick
  215622  Feed                    ML13 (H) her bite on the wrapped: 20%
  215623  Feed                    ML13 (H) the heal on her, 1% of her health a tick (script amount)
  215624-215669 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    IMMUNITY_BOSS_STUN,
    TARGET_SRC_CASTER,
    TARGET_UNIT_SRC_AREA_ENEMY,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
    standing_in_it,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    COCOON_SCALE,
    DISPLAY_BURSTER,
    DISPLAY_COCOON,
    DISPLAY_HATCHLING,
    DISPLAY_LEAPER,
    DISPLAY_WEBBER,
    ML_BURST,
    ML_CORROSIVE,
    ML_DRAIN,
    ML_ENLARGE,
    ML_ENRAGE,
    ML_FEED,
    ML_SHOCK,
    ML_VOLLEY,
    ML_WEB_SPRAY,
    ML_WRAP,
    ML_WRAP_ALT,
    VEHICLE_COCOON,
)

_D3 = "Zul'Gurub WP-D3 (High Priestess Mar'li)"

# --- constants (MarliLogic.h; lib/test_zul_gurub_marli.py pins each against the header) ------------------------------

MARLI = 14510
SPAWN_OF_MARLI = 15041
SILK_COCOON = 301420                # MarliLogic.h NPC_SILK_COCOON
HATCHLING = 301421                  # NPC_HATCHLING
BROOD_WEBBER = 301422               # NPC_BROOD_WEBBER
BROOD_BURSTER = 301423              # NPC_BROOD_BURSTER
BROOD_LEAPER = 301424               # NPC_BROOD_LEAPER

# Tune:: percents in hundredths (the kit's refflat spells).
VOLLEY_PCT = 2000                   # kVolleyPct 20
VOLLEY_DOT_TICK_PCT = 300           # kVolleyDotPct 15 over 10 s: 3% each 2 s
VOLLEY_DOT_MS = 10000               # kVolleyDotMs
VOLLEY_DOT_TICK_MS = 2000           # kVolleyDotTickMs
VOLLEY_RANGE_YD = 100.0             # kVolleyRangeYd
DRAIN_TICK_PCT = 1200               # kDrainPct 12 a second
DRAIN_MS = 7000                     # kDrainMs
DRAIN_RANGE_YD = 30.0               # kDrainRangeYd
ENLARGE_CAST_MS = 2000              # kEnlargeCastMs
ENLARGE_DAMAGE_PCT = 50             # kEnlargeDamagePct
ENLARGE_SCALE_PCT = 60              # the stock 24109's MOD_SCALE (a look)
ENLARGE_MS = 60000                  # kEnlargeMs
CORROSIVE_TICK_PCT = 200            # kCorrosivePct 20 over 30 s: 2% each 3 s
CORROSIVE_MS = 30000                # kCorrosiveMs
CORROSIVE_TICK_MS = 3000            # kCorrosiveTickMs
CORROSIVE_ARMOR_PCT = 20            # kCorrosiveArmorPct a stack
CORROSIVE_MAX_STACKS = 5            # kCorrosiveMaxStacks
WEBBED_SLOW_PCT = 70                # kWebbedSlowPct: "move at 30% speed"
FEED_PCT = 500                      # kFeedPct 5 a second (GAP-1, rule 20 B)
FEED_HEROIC_PCT = 800               # kHeroicFeedPct 8
FEEDING_MS = 21000                  # the chain: the normal 20 s to Full Grown + 1 s (rule 31)
FULL_GROWN_DAMAGE_PCT = 100         # kFullGrownDamagePct
FULL_GROWN_HASTE_PCT = 50           # kFullGrownHastePct
ENRAGE_DAMAGE_PCT = 200             # kEnrageDamagePct
EGG_CAP = 20                        # kEggCap
VENOM_TICK_PCT = 500                # kVenomPct 5 a second
VENOM_MS = 6000                     # kVenomMs
BURST_PCT = 3000                    # kBurstPct 30
BURST_YD = 8.0                      # kBurstYd
BURST_SMALL_YD = 4.0                # kBurstSmallYd
LEAP_PCT = 1500                     # kLeapPct 15
WEB_PULL_CAST_MS = 2000             # kWebPullCastMs
WEB_PULL_RANGE_YD = 60.0            # kWebPullRangeYd
WEBBER_WRAP_MS = 5000               # kWebberWrapMs
MOTHER_FEED_PCT = 2000              # kMotherFeedPct 20

# Template health (a GM spawn's; every fight sets the flat values by script): level 60 warrior base 3,052
# (creature_classlevelstats basehp0, the T1 world bosses' basis).
_BASE_HP_60 = 3052
COCOON_HEALTH = 10000               # kCocoonHealth (GAP-1, rule 20 B)
HATCHLING_HEALTH = 2000             # kHatchlingHealth
WEBBER_HEALTH = 30000               # kWebberHealth
BURSTER_HEALTH = 20000              # kBursterHealth
LEAPER_HEALTH = 25000               # kLeaperHealth
BROOD_RUN_RATE = 1.19               # kBroodRunRate: 8.3 yd/s
BURSTER_RUN_RATE = 0.5              # kBursterRunRate: half a player's 7 yd/s
DRAG_WALK_RATE = 1.0                # kDragWalkRate: 2.5 yd/s
DRAG_RUN_RATE = 0.45                # kDragRunRate: 3.15 yd/s (GAP-1, rule 20 B)
# Designer question (report): the adds' melee. Level 60 base damage with these modifiers is about the stock Spawn's
# (DamageModifier 4.85); the Hatchling a third of it.
HATCHLING_DAMAGE_MODIFIER = 1.5

_SCHOOL_MASK_ALL = 127
_SCHOOL_MASK_NORMAL = 1             # MOD_RESISTANCE_PCT on armor
_DISPEL_MAGIC = 1
_DISPEL_POISON = 4
_MECHANIC_ROOT = 7
_DEFENSE_MAGIC = 1
_TARGET_UNIT_TARGET_ALLY = 21
_ATTR1_IS_CHANNELED = 0x00000004    # SPELL_ATTR1_IS_CHANNELED
_CHANNEL_INTERRUPT_KICK = 0x08      # CHANNEL_INTERRUPT_FLAG_INTERRUPT: a kick stops the channel (no movement flag:
#                                     RB-12, a chasing caster would cancel its own channel)
_INTERRUPT_FLAGS_STANDARD = 15      # movement, pushback, interrupt, auto-attack: a kickable cast
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_FLAGS_EXTRA_NO_XP = 0x40
_TYPE_BEAST = 1
_TYPE_NOT_SPECIFIED = 10

# Stock icons (client Spell.dbc SpellIconID of the named spell, read 2026-12-03).
_ICON_POISON = 68                   # Poison Bolt Volley 24099, Corrosive Poison 24111
_ICON_DRAIN_LIFE = 546              # Drain Life 24300
_ICON_ENLARGE = 63                  # Enlarge 24109, Full Grown 24088
_ICON_POISON_SHOCK = 636            # Poison Shock 24112
_ICON_WEB = 272                     # Web Spray 29484, Web Wrap 28622
_ICON_FRENZY = 95                   # Frenzy 24318
_ICON_CHARGE = 457                  # Charge 22911

_EXCLUDED_REFFLAT = ("Zul'Gurub D3: a percent of the reference row (the kit's spell_dungeon_refflat_damage / "
                     "_periodic, DungeonKit::RefFlatOn from the percent in hundredths)")
_EXCLUDED_SCRIPT_HEAL = "Zul'Gurub D3: a heal of a percent of her max health, set by the script (CastCustomSpell)"
_EXCLUDED_MODIFIER = "Zul'Gurub D3: a flat modifier percent, not a damage or heal value"
_REFFLAT = 'spell_dungeon_refflat_damage'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_FIGHT_ONLY = 'spell_zg_marli_fight_only'
_VENOM_RIDER = 'spell_zg_marli_venom_rider'

_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
    InterruptFlags=0,
    PreventionType=0,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

marli_14510 = creature_template_columns(MARLI, **boss_columns('boss_marli_rework'))

# ML3: the stock Spawn of Mar'li on the rework's brood AI, at the spec's run speed (MarliLogic.h kBroodRunRate).
spawn_of_marli_15041 = creature_template_columns(SPAWN_OF_MARLI, ScriptName='npc_marli_brood_rework',
                                                 speed_run=BROOD_RUN_RATE)


def _add(entry: int, name: str, health: int, display: int, script: str, *, scale: float = 1.0, rank: int = 1,
         creature_type: int = _TYPE_BEAST, **more) -> dict:
    """A Mar'li add: level 60, the Gurubashi faction, health set by the script (flat, at the pull's test scale; the
    template's for a GM spawn only), no loot, no XP."""
    row = creature_template(
        entry, name, **{**KIT_CREATURE, 'type': creature_type, 'minlevel': 60, 'maxlevel': 60, 'rank': rank,
                        'unit_class': 1, 'HealthModifier': round(health / _BASE_HP_60, 2), 'lootid': 0,
                        'flags_extra': _FLAGS_EXTRA_NO_XP, 'ScriptName': script, **more},
    )
    creature_model(entry, display_id=display, scale=scale)
    return row


silk_cocoon_301420 = _add(
    SILK_COCOON, 'Silk Cocoon', COCOON_HEALTH, DISPLAY_COCOON, 'npc_marli_cocoon_rework', scale=COCOON_SCALE,
    creature_type=_TYPE_NOT_SPECIFIED, VehicleId=VEHICLE_COCOON, DamageModifier=0.0, speed_walk=DRAG_WALK_RATE,
    speed_run=DRAG_RUN_RATE, detection_range=0.0, CreatureImmunitiesId=IMMUNITY_BOSS_STUN,
)
hatchling_301421 = _add(HATCHLING, 'Hatchling', HATCHLING_HEALTH, DISPLAY_HATCHLING, 'npc_marli_brood_rework',
                        rank=0, DamageModifier=HATCHLING_DAMAGE_MODIFIER, speed_run=BROOD_RUN_RATE)
brood_webber_301422 = _add(BROOD_WEBBER, 'Brood Webber', WEBBER_HEALTH, DISPLAY_WEBBER, 'npc_marli_webber_rework',
                           DamageModifier=0.0, detection_range=0.0)
brood_burster_301423 = _add(BROOD_BURSTER, 'Brood Burster', BURSTER_HEALTH, DISPLAY_BURSTER,
                            'npc_marli_burster_rework', DamageModifier=0.0, speed_run=BURSTER_RUN_RATE,
                            speed_walk=BURSTER_RUN_RATE, detection_range=0.0)
brood_leaper_301424 = _add(BROOD_LEAPER, 'Brood Leaper', LEAPER_HEALTH, DISPLAY_LEAPER, 'npc_marli_leaper_rework',
                           DamageModifier=0.0, detection_range=0.0)


# --- builders --------------------------------------------------------------------------------------------------------

def _refflat_area(spell_id: int, name: str, school: School, hundredths: int, radius: float, visual: int, icon: int,
                  desc: str, notes: str, *, more_effects: tuple[Effect, ...] = (), duration_ms: int = 0,
                  dispel: int = 0, aura_desc: str = '', scripts: tuple[str, ...] = (), heroic: int = 0):
    """A hit on every unit fighting the caster within `radius` of it (cast on itself, triggered): the kit's percent
    spell (hundredths in the effect) plus the fight filter (rule 14)."""
    raw = kit_raw(desc, aura_desc, instant=True, SpellVisualID_1=visual, **_RAW_HIT)
    if heroic:
        raw['EffectMiscValueB_1'] = heroic
    s = spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF if duration_ms else 0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=TARGET_SRC_CASTER, implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY,
                        radius_yards=radius, potency_excluded=_EXCLUDED_REFFLAT), *more_effects],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, _REFFLAT, _FIGHT_ONLY, *scripts)
    return s


def _refflat_hit(spell_id: int, name: str, school: School, hundredths: int, visual: int, icon: int, desc: str,
                 notes: str, *, heroic: int = 0, range_yd: float = 30.0, scripts: tuple[str, ...] = ()):
    """One hit at a percent of the reference row on one target (cast triggered by the script)."""
    raw = kit_raw(desc, instant=True, **_RAW_HIT)
    if visual:
        raw['SpellVisualID_1'] = visual
    if heroic:
        raw['EffectMiscValueB_1'] = heroic
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_EXCLUDED_REFFLAT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, _REFFLAT, *scripts)
    return s


def _script_heal(spell_id: int, name: str, school: School, icon: int, desc: str, notes: str):
    """A heal on the caster whose amount the script sets (CastCustomSpell base point 0): a percent of her health."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_EXCLUDED_SCRIPT_HEAL)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, InterruptFlags=0, PreventionType=0, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _state(spell_id: int, name: str, icon: int, desc: str, aura_desc: str, notes: str, *, visual: int = 0,
           target: int = TARGET_UNIT_TARGET_ANY, debuff: bool = True, stacks: int = 0,
           effects: list[Effect] | None = None, shown: bool = True):
    """A lasting aura with no end of its own (the script removes it): a marker, a carrier count or a buff."""
    raw = kit_raw(desc, aura_desc, CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    attributes = ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else 0) | (0 if shown else ATTR0_DO_NOT_DISPLAY)
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0, duration_ms=-1,
        effects=effects or [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                                   implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- ML2 Cocoon ------------------------------------------------------------------------------------------------------

silk_wrap_215600 = _state(
    215600, 'Silk Wrap', _ICON_WEB, 'Wrapped in silk.', 'Wrapped in a cocoon. Your allies must cut you out.',
    f'{_D3}, ML2: on each player she wraps (1 per 5 at every wrap, at most one tank) while they ride a Silk Cocoon '
    '(301420, Vehicle 531). A marker the script and the registry read: picks, Spreads, lanes and area hits skip a '
    'wrapped player (rule 14). Not dispellable (NO_IMMUNITIES, Dispel none); the script removes it when the cocoon '
    'opens. Web Wrap 28622\'s SV 7610 (V ML_WRAP).', visual=ML_WRAP,
)

# --- ML7 Poison Bolt Volley ------------------------------------------------------------------------------------------

poison_bolt_volley_215601 = _refflat_area(
    215601, 'Poison Bolt Volley', School.NATURE, VOLLEY_PCT, VOLLEY_RANGE_YD, ML_VOLLEY, _ICON_POISON,
    'Poison bolts strike everyone fighting High Priestess Mar\'li.',
    f'{_D3}, ML7: as a troll at cycle offsets 10 s and 30 s: 20% of the reference row (the tank row on a tank) to '
    'everyone fighting her within 100 yd but the wrapped, and 15% more over 10 s (3% each 2 s, the kit\'s periodic '
    'percent spell). Poison: removal is a reward (the bots\' dispel list). A copy of 24099 (rescaled, rule 22), its '
    'SV 7200.',
    more_effects=(Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                         base_points=VOLLEY_DOT_TICK_PCT - 1, die_sides=1, amplitude=VOLLEY_DOT_TICK_MS,
                         implicit_target_a=TARGET_SRC_CASTER, implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY,
                         radius_yards=VOLLEY_RANGE_YD, potency_excluded=_EXCLUDED_REFFLAT),),
    duration_ms=VOLLEY_DOT_MS, dispel=_DISPEL_POISON, aura_desc='Taking Nature damage every $t2 sec.',
    scripts=(_REFFLAT_PERIODIC,),
)

# --- ML8 Drain Life and Enlarge --------------------------------------------------------------------------------------

drain_life_215602 = spell(
    id=215602, name='Drain Life', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=DRAIN_RANGE_YD,
    duration_ms=DRAIN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=DRAIN_TICK_PCT - 1,
                    die_sides=1, amplitude=1000, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    potency_excluded=_EXCLUDED_REFFLAT)],
    spell_icon_id=_ICON_DRAIN_LIFE,
    notes=f'{_D3}, ML8: as a troll at cycle offsets 15 s and 35 s, a 7 s channel on a random player of the fight '
          'within 30 yd: 12% of the reference row a second (the tank row on a tank; the kit\'s periodic percent '
          'spell), and each tick heals her 0.5% of her health (215603, spell_zg_marli_drain_life). Kickable '
          '(ChannelInterruptFlags kick, PreventionType silence; no movement flag, RB-12): the bots\' interrupt list, '
          'priority 3. Shadow: no '
          'must-land cast of hers is Shadow (rule 20). Not dispellable (the kick is the answer). A copy of 24300, its '
          'SV 7595.',
    raw_overrides=kit_raw('Drains life from an enemy, healing High Priestess Mar\'li.', 'Taking Shadow damage every '
                          '$t1 sec.', CastingTimeIndex=1, SpellVisualID_1=ML_DRAIN,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          ChannelInterruptFlags=_CHANNEL_INTERRUPT_KICK, InterruptFlags=_INTERRUPT_FLAGS_STANDARD,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=_DEFENSE_MAGIC,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(drain_life_215602, _REFFLAT_PERIODIC, 'spell_zg_marli_drain_life')

drain_life_heal_215603 = _script_heal(
    215603, 'Drain Life', School.SHADOW, _ICON_DRAIN_LIFE, 'High Priestess Mar\'li drinks the stolen life.',
    f'{_D3}, ML8: each Drain Life tick heals her 0.5% of her max health (MarliLogic.h PctOfMax, rounded down; '
    'CastCustomSpell base point 0). A plain heal: healing reduction on her cuts it.',
)

enlarge_215604 = spell(
    id=215604, name='Enlarge', school=School.ARCANE, dispel=_DISPEL_MAGIC, mechanic=0, cast_time_ms=ENLARGE_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=VOLLEY_RANGE_YD,
    duration_ms=ENLARGE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=ENLARGE_DAMAGE_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY, potency_excluded=_EXCLUDED_MODIFIER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=ENLARGE_SCALE_PCT - 1,
                    die_sides=1, implicit_target_a=_TARGET_UNIT_TARGET_ALLY, potency_excluded=_EXCLUDED_MODIFIER)],
    spell_icon_id=_ICON_ENLARGE,
    notes=f'{_D3}, ML8: as a troll at cycle offsets 25 s and 45 s, a 2 s cast on a living Spawn of Mar\'li without it: '
          '+50% damage done for 60 s, Magic. Kick the cast (InterruptFlags 15, PreventionType silence; the bots\' '
          'interrupt list, priority 2) or purge the buff (the purge list). Arcane: no must-land cast of hers is Arcane '
          '(rule 20). A copy of 24109 (its +60% scale kept as the look), its SV 905.',
    raw_overrides=kit_raw('Enlarges a spider, increasing its damage.', 'Damage done increased by $s1%.',
                          SpellVisualID_1=ML_ENLARGE, InterruptFlags=_INTERRUPT_FLAGS_STANDARD,
                          PreventionType=_PREVENTION_SILENCE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- ML5 Corrosive Poison --------------------------------------------------------------------------------------------

corrosive_poison_215605 = spell(
    id=215605, name='Corrosive Poison', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=30.0, duration_ms=CORROSIVE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=CORROSIVE_TICK_PCT - 1, die_sides=1, amplitude=CORROSIVE_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_EXCLUDED_REFFLAT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RESISTANCE_PCT,
                    base_points=-(CORROSIVE_ARMOR_PCT + 1), die_sides=1, misc_value=_SCHOOL_MASK_NORMAL,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_EXCLUDED_MODIFIER)],
    spell_icon_id=_ICON_POISON,
    notes=f'{_D3}, ML5: as the spider, on her tank every 8 s (H: three at once when she leaves to feed, ML13): 20% of '
          'the tank row over 30 s (2% each 3 s, the kit\'s periodic percent spell) and armor -20%, a stack each, 5 at '
          'most (rule 26: armor 0, never below). The taunt swap\'s debuff (her form change swaps the tanks). Not '
          'dispellable (the swap is the answer). A copy of 24111 (rescaled), its SV 835.',
    raw_overrides=kit_raw('Corrodes the target\'s armor.', 'Armor reduced by $s2%. Taking Nature damage every $t1 '
                          'sec.', CastingTimeIndex=1, SpellVisualID_1=ML_CORROSIVE, CumulativeAura=CORROSIVE_MAX_STACKS,
                          AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(corrosive_poison_215605, _REFFLAT_PERIODIC)

# --- ML6 Poison Shock, ML4 Web Spray ---------------------------------------------------------------------------------

poison_shock_215606 = resolve_copy(
    215606, 'Poison Shock', School.NATURE, 'Poison bursts from the target.',
    f'{_D3}, ML6: as the spider every 8 s, a 10 yd Spread on a random player of the fight (the registry, tag 255): 25% '
    'of the reference row to everyone inside, the tank row on a tank. A copy of the resolve spell 205004 (Nature); '
    'Poison Shock 24112\'s SV 7204.', icon=_ICON_POISON_SHOCK, visual=ML_SHOCK,
)

web_spray_215607 = self_visual(
    215607, 'Web Spray', ML_WEB_SPRAY,
    f'{_D3}, ML4: her look as the lanes go down (1 per 10 players, H 1 per 5: registry Lines 8 by 40 yd from her '
    'toward random players, 2 s marker, 40 s, H 60 s, white, tag 253). Web Spray 29484\'s SV 7613.',
    icon=_ICON_WEB, school=School.NATURE,
)

webbed_215608 = standing_in_it(
    215608, f'{_D3}, ML4: the lane\'s rider (every 1 s tick on players inside): 30% speed for 2 s, so it ends soon '
            'after the player steps out; the brood runs the lanes freely (players only). Snare: freedom effects clear '
            'it.', name='Webbed', slow_pct=WEBBED_SLOW_PCT, duration_ms=2000,
    desc='Caught in the web. Movement speed reduced by 70%.', aura_desc='Movement speed reduced by 70%.',
    icon=_ICON_WEB,
)

# --- ML3 the brood feeds ---------------------------------------------------------------------------------------------

feed_215609 = _refflat_hit(
    215609, 'Feed', School.NATURE, FEED_PCT, 0, _ICON_POISON_SHOCK, 'The brood feeds.',
    f'{_D3}, ML3: a latched Spawn or Hatchling bites the player inside its cocoon each second it is not held: 5% of '
    'the reference row (heroic 8%: EffectMiscValueB), the tank row on a tank. Each feeding unit bites on its own.',
    heroic=FEED_HEROIC_PCT, range_yd=20.0,
)

latched_215610 = _state(
    215610, 'Latched', _ICON_ENLARGE, 'Latched on to a cocoon.', 'Feeding on a wrapped enemy.',
    f'{_D3}, ML3: on a brood unit while it is latched to a cocoon (the bots\' kill order puts a feeding Spawn first: '
    'Condition::HasAura). Removed by the script when it lets go.', target=TARGET_UNIT_CASTER, debuff=False,
)

feeding_215611 = spell(
    id=215611, name='Feeding', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=20.0, duration_ms=FEEDING_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_POISON_SHOCK,
    notes=f'{_D3}, ML3: the look of a latched unit feeding: a channel to the player inside (the blood chain, VR ML3 '
          'SV 7270, V ML_FEED), 21 s (the normal 20 s to Full Grown + 1 s, GAP-1); recast by the script while it '
          'feeds. No kick (the kill, a root or a stun is the answer: a stun breaks it).',
    raw_overrides=kit_raw('Feeding.', 'A spider feeds on you.', CastingTimeIndex=1, SpellVisualID_1=ML_FEED,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT, ChannelInterruptFlags=0,
                          InterruptFlags=0, PreventionType=0, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

full_grown_215612 = _state(
    215612, 'Full Grown', _ICON_ENLARGE, 'Fully grown.', 'Damage done increased by $s1%. Attack speed increased by '
    '$s2%.',
    f'{_D3}, ML3: a Spawn fed 20 s (heroic 15 s, GAP-1) is Full Grown: +100% damage done and +50% attack speed (its '
    'health 15,000 and its scale are the script\'s). Not purgeable (NO_IMMUNITIES, Dispel none). Full Grown '
    '24088\'s SV 870.',
    visual=ML_ENRAGE, target=TARGET_UNIT_CASTER, debuff=False,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=FULL_GROWN_DAMAGE_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_EXCLUDED_MODIFIER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE,
                    base_points=FULL_GROWN_HASTE_PCT - 1, die_sides=1, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_EXCLUDED_MODIFIER)],
)

brood_wakes_215613 = _state(
    215613, 'The Brood Wakes', _ICON_FRENZY, 'The whole brood wakes.', 'Damage done increased by $s1%.',
    f'{_D3}, ML20: the hard enrage at 6:30 (ruling 66; the hard mode 8:00): +200% damage done on her until the fight '
    'ends, as the 17 eggs of the field (s7 #20 A) hatch. Not purgeable. SV 870 (V ML_ENRAGE).',
    visual=ML_ENRAGE, target=TARGET_UNIT_CASTER, debuff=False,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=ENRAGE_DAMAGE_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_EXCLUDED_MODIFIER)],
)

hatch_215614 = self_visual(
    215614, 'Hatch', ML_SHOCK,
    f'{_D3}: the egg\'s burst on each brood unit as it hatches (the field centroid, the enrage\'s eggs, a carrier\'s '
    'Hatchlings, the mixed wave). Poison Shock\'s SV 7204 (VR ML9 "egg hatch").', icon=_ICON_POISON_SHOCK,
    school=School.NATURE,
)

# --- heroic: ML9 Egg carriers, ML10-ML12 the mixed brood, ML13 the mother feeds --------------------------------------

egg_carrier_215615 = _state(
    215615, 'Egg Carrier', _ICON_WEB, 'Spider eggs cling to you.', 'Carrying spider eggs. They hatch 8 sec after you '
    'are cut out.',
    f'{_D3}, ML9 (heroic): a wrapped player gains an egg each 2 s inside (the stack count, set by the script; rule 26 '
    'ceiling 20, a designer question: the spec says no cap). Cut out alive, the eggs hatch 8 s later where the player '
    'stands as Hatchlings (301421), one each; meanwhile a RunOut to the off tank (tag 258). Not dispellable. Web '
    'Wrap\'s SV 7610 on the carrier (VR ML9).', visual=ML_WRAP, stacks=EGG_CAP,
)

brood_venom_215616 = spell(
    id=215616, name='Brood Venom', school=School.NATURE, dispel=_DISPEL_POISON, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=VENOM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=VENOM_TICK_PCT - 1,
                    die_sides=1, amplitude=1000, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_EXCLUDED_REFFLAT)],
    spell_icon_id=_ICON_POISON,
    notes=f'{_D3}, ML11, ML12 (heroic): left by a Burster\'s burst or a Leaper\'s landing: 5% of the reference row a '
          'second for 6 s, Poison (removal is the reward: the bots\' dispel list). Refreshed, never stacked (one '
          'stack; '
          'spell_zg_marli_venom_rider casts it with Mar\'li as the original caster, so every brood unit refreshes the '
          'same aura). Venoxis owns stacking venom.',
    raw_overrides=kit_raw('Brood venom.', 'Taking Nature damage every $t1 sec.', CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          DefenseType=_DEFENSE_MAGIC, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(brood_venom_215616, _REFFLAT_PERIODIC)

burst_215617 = _refflat_area(
    215617, 'Burst', School.NATURE, BURST_PCT, BURST_YD, ML_BURST, _ICON_POISON_SHOCK, 'The Burster bursts.',
    f'{_D3}, ML11 (heroic): a Burster that reaches the largest group bursts: 30% of the reference row to everyone '
    'fighting it within 8 yd (the tank row on a tank) and Brood Venom. Never the cocoons (enemies only). SV 11510 '
    '(VR ML11).', scripts=(_VENOM_RIDER,),
)

burst_small_215618 = _refflat_area(
    215618, 'Burst', School.NATURE, BURST_PCT, BURST_SMALL_YD, ML_BURST, _ICON_POISON_SHOCK, 'The Burster bursts.',
    f'{_D3}, ML11 (heroic): a Burster killed on its way bursts for 4 yd only (the same 30% and Brood Venom): ranged '
    'kill it early, melee stand clear. SV 11510.', scripts=(_VENOM_RIDER,),
)

leap_215619 = _refflat_hit(
    215619, 'Leap', School.NATURE, LEAP_PCT, 0, _ICON_CHARGE, 'The Leaper lands on its prey.',
    f'{_D3}, ML12 (heroic): a Leaper lands on a player 10 to 40 yd from it (egg carriers first): 15% of the reference '
    'row (the tank row on a tank) and Brood Venom. The leap is the look.', range_yd=10.0, scripts=(_VENOM_RIDER,),
)

web_pull_215620 = spell(
    id=215620, name='Web Pull', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=WEB_PULL_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=WEB_PULL_RANGE_YD,
    duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_WEB,
    notes=f'{_D3}, ML10 (heroic): a Webber\'s 2 s cast on a random player of the fight within 60 yd (never a tank, '
          'rule 25): when it finishes the script grips the player to 3 yd in front of the Webber at the nest '
          '(DungeonKit::JumpTo) and the Webber starts Wrap. Kickable (InterruptFlags 15, PreventionType silence): the '
          'bots\' interrupt list, priority 3. VR ML10 Web Pull: SV 11417 (V ML_WRAP_ALT).',
    raw_overrides=kit_raw('Pulls an enemy into the egg field.', SpellVisualID_1=ML_WRAP_ALT,
                          InterruptFlags=_INTERRUPT_FLAGS_STANDARD, PreventionType=_PREVENTION_SILENCE,
                          AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION, AttributesEx4=ATTR4_NO_CAST_LOG),
)

webber_wrap_215621 = spell(
    id=215621, name='Wrap', school=School.NATURE, dispel=0, mechanic=_MECHANIC_ROOT,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=15.0, duration_ms=WEBBER_WRAP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0, mechanic=_MECHANIC_ROOT,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_WEB,
    notes=f'{_D3}, ML10 (heroic): the Webber wraps the gripped player over 5 s, a channel that roots them: finished, '
          'the player is in a cocoon at the nest (no drag; the brood on it at once). Kick it (ChannelInterruptFlags '
          'kick, PreventionType silence: the interrupt list, priority 3) or kill the Webber; a freedom effect also '
          'breaks the root. Web Wrap\'s SV 7610.',
    raw_overrides=kit_raw('Wraps an enemy in silk.', 'Being wrapped in silk.', CastingTimeIndex=1,
                          SpellVisualID_1=ML_WRAP, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_REDIRECTION
                          | ATTR1_NO_REFLECTION, ChannelInterruptFlags=_CHANNEL_INTERRUPT_KICK,
                          InterruptFlags=_INTERRUPT_FLAGS_STANDARD, PreventionType=_PREVENTION_SILENCE,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

mother_feed_215622 = _refflat_hit(
    215622, 'Feed', School.NATURE, MOTHER_FEED_PCT, ML_FEED, _ICON_POISON_SHOCK, 'High Priestess Mar\'li feeds.',
    f'{_D3}, ML13 (heroic): as the spider she bites her tank for three Corrosive stacks, leaves it and feeds on a '
    'cocoon herself: 20% of the reference row to the player inside each second (no taunt moves her), until the '
    'cocoon opens or its player dies; each bite heals her 1% (215623). Her cocoon is first on the bots\' kill order. '
    'The blood chain SV 7270.', range_yd=20.0,
)

mother_feed_heal_215623 = _script_heal(
    215623, 'Feed', School.NATURE, _ICON_POISON_SHOCK, 'High Priestess Mar\'li feeds on the wrapped.',
    f'{_D3}, ML13 (heroic): each bite heals her 1% of her max health (MarliLogic.h PctOfMax, rounded down; '
    'CastCustomSpell base point 0). A plain heal: healing reduction on her cuts it.',
)
