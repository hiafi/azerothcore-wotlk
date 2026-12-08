"""
Dire Maul build WP-D2: Hydrospawn (13280), "Ride the Geyser" (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
s3.5 D2 digest, s3.6, s3.8, s3.9 row 2, s7 #12 and #23 A; build spec docs/dungeons/dire-maul-1-east.md "Hydrospawn",
HS1-HS8, hub rulings 17-21 and 130). WP-D2 owns this file: its spells sit in kSpellsHydrospawn 217310-217369 of
modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h (HydrospawnLogic.h names the same ids and holds every number);
his texts and the spawn's wander are the core SQL rev rev_hydrospawn_dire_maul.sql.

- 13280 Hydrospawn: boss_hydrospawn_rework (boss_columns: SmartAI off, the s3.6 normal HealthModifier 65.11 = 145,000,
  INSTANCE_BIND with both assist flags, detection 12). His stock immunity set -253 stays (the digest: "set -253 kept",
  not the kit's 1972). MovementType 0 (the stock wander 5 ends; the rev clears the spawn's). Heroic 245,000 is WP-H's.
- 14350 Hydroling: npc_hydroling_rework (SmartAI off), HealthModifier 0.431 = 1,200 at level 57 (R1 B; heroic 1,300
  WP-H's), 6 yd per second (speed_run 0.857: HS4's walk, HydrospawnLogic.h Tune::kHydrolingRunYdPerSec), no immunity
  set (CreatureImmunitiesId 0: the stock -6 is Frost school immunity, SchoolMask 16, which turned off Frost Nova,
  Frost Trap, Chains of Ice and every Frost hit; the spec's "slows, roots and stuns work", R-1-E MINOR-6).
- 14122 Massive Geyser: SmartAI off (no longer summoned: the geyser is a registry circle).
- 301635 Waterspout, 301636 Water Stalker: passive helpers nobody targets (KIT_HELPER), the invisible stalker.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell; the script's own hits (the wave, the
lift, the bolt) are SCHOOL_DAMAGE with the script's exact amount (CastCustomSpell base point 0, RefFlatOn: the Dextren
bite pattern). Every damage spell ignores the caster's modifiers (rule 2). No kickable cast (InterruptFlags 0).
Submersion is Magic (the descriptor's dispel); Riding the Spout is not dispellable.

  217310  Flash Flood            HS1 normal: the 5 s bar (Frost look, DUMMY)
  217311  Wave After Wave        HS1 heroic: the self channel through every wave (the script ends it)
  217312  Flash Flood            HS1 a wave on a grounded player: the script's amount, Frost
  217313  Flash Flood            HS1 the wave rolling out of him (SV 94001 on a Water Stalker)
  217314  Waterspout             HS2 the lasting spout on its Waterspout (SV 94000)
  217315  Waterspout             HS2 the erupt's splash, once (SV 8331)
  217316  Waterspout             HS2 a rider's 10%: the script's amount, Frost
  217317  Riding the Spout       HS2 the rider's 2 s mark: the flood passes under it
  217318  Massive Geyser         HS3 the 5 yd circle: resolve copy, Frost
  217319  Massive Geyser         HS3 the burst at the circle (SV 6501, on a Water Stalker)
  217320  Drink the Spout        HS4 a Hydroling drinks its spout (SV 6499, look)
  217321  Riptide                HS5 the 2 s bar (SV 5939)
  217322  Riptide                HS5 the 10 yd circle: resolve copy, Frost
  217323  Submersion             HS6 a Magic slow: the script's amount (-30% / -70%), 10 s
  217324  Water Bolt             HS7 the bolt: the script's amount, Frost (SV 7774)
  217325-217369 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    MECHANIC_SNARE,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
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
    HS_BOLT,
    HS_DRINK,
    HS_FLOOD_CAST,
    HS_FLOOD_WAVE,
    HS_GEYSER,
    HS_RIPTIDE,
    HS_SPOUT,
    HS_SPOUT_ERUPT,
    HS_SUBMERSION,
)

_D2 = 'Dire Maul build WP-D2 (Hydrospawn)'

# --- constants (HydrospawnLogic.h; lib/test_dire_maul_hydrospawn.py pins each against the header) --------------------

HYDROSPAWN = 13280
HYDROLING = 14350
MASSIVE_GEYSER = 14122
WATERSPOUT = 301635                 # NPC_WATERSPOUT
WATER_STALKER = 301636              # NPC_WATER_STALKER

FLOOD_CAST_MS = 5000                # Tune::kFirstWaveMs (the normal bar ends as the wave lands)
CHANNEL_MS = 60000                  # Tune::kChannelMs (covers the 12-wave technical ceiling, 49 s)
RIDING_MS = 2000                    # Tune::kRidingMs
RIPTIDE_CAST_MS = 2000              # Tune::kRiptideCastMs
SUBMERSION_MS = 10000               # Tune::kSubmersionMs

HEALTH_MODIFIER_HYDROSPAWN = 65.11  # 145,000 / 2,227 (class 2, level 57)
HEALTH_MODIFIER_HYDROLING = 0.431   # 1,200 / 2,784 (class 1, level 57; Tune::kHydrolingHealth, R1 B)
HYDROLING_SPEED_RUN = 0.857         # 6 yd/s / 7: Tune::kHydrolingRunYdPerSec
STOCK_IMMUNITY_SET = -253           # the digest: "set -253 kept"

_DISPEL_MAGIC = 1
_DEFENSE_MAGIC = 1
_ATTR1_IS_SELF_CHANNELED = 0x00000040       # SPELL_ATTR1_IS_SELF_CHANNELED (Targorr's Execution precedent)
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

_SCRIPT_EXACT = 'Dire Maul D2: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'

# Stock icons (Spell.dbc SpellIconID of the named spell)
_ICON_FROST = 188                   # Frostbolt 116
_ICON_WATER = 1528                  # Water Bolt 31707
_ICON_GEYSER = 2135                 # Massive Geyser 22421
_ICON_SLOW = 27                     # Slow 246

# --- the creatures ---------------------------------------------------------------------------------------------------

hydrospawn_13280 = creature_template_columns(HYDROSPAWN, **boss_columns(
    'boss_hydrospawn_rework', HEALTH_MODIFIER_HYDROSPAWN, CreatureImmunitiesId=STOCK_IMMUNITY_SET, MovementType=0))

hydroling_14350 = creature_template_columns(
    HYDROLING, ScriptName='npc_hydroling_rework', AIName='', HealthModifier=HEALTH_MODIFIER_HYDROLING,
    speed_run=HYDROLING_SPEED_RUN, CreatureImmunitiesId=0,
)

massive_geyser_14122 = creature_template_columns(MASSIVE_GEYSER, AIName='')

waterspout_301635 = creature_template(
    WATERSPOUT, 'Waterspout', **{**KIT_HELPER, 'minlevel': 57, 'maxlevel': 57, 'rank': 0, 'unit_class': 1},
)
creature_model(WATERSPOUT, display_id=DISPLAY_INVISIBLE_STALKER)

water_stalker_301636 = creature_template(
    WATER_STALKER, 'Water Stalker', **{**KIT_HELPER, 'minlevel': 57, 'maxlevel': 57, 'rank': 0, 'unit_class': 1},
)
creature_model(WATER_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _script_hit(*, spell_id: int, name: str, school: School, desc: str, notes: str, icon: int, visual: int = 0):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank) with the resolve attribute set: no threat, always hits, cannot crit, ignores his
    modifiers and line of sight (the Dextren bite pattern)."""
    raw = kit_raw(desc, **RESOLVE_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _look(*, spell_id: int, name: str, visual: int, notes: str, icon: int, aura_ms: int = 0):
    """Look only, cast triggered by a stalker (or a Hydroling) on itself: DO_NOT_DISPLAY | DO_NOT_LOG. `aura_ms` > 0
    makes it a lasting DUMMY aura (the spout's State look), else an instant DUMMY."""
    if aura_ms:
        eff = Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                     implicit_target_a=TARGET_UNIT_CASTER)
    else:
        eff = Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)
    return spell(
        id=spell_id, name=name, school=School.FROST, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=aura_ms, effects=[eff], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- HS1 Flash Flood -------------------------------------------------------------------------------------------------

flood_bar_217310 = cast_bar(
    217310, 'Flash Flood', FLOOD_CAST_MS, 'Hydrospawn draws the cavern\'s water up.',
    f'{_D2}, HS1 normal: boss emote 0 and a 5 s bar at 20 s, then every 30 s; the wave lands as it ends (the script\'s '
    'clock owns the timeline: 217312 on every grounded player within 60 yd). Not interruptible. SV 6779 (Tidal '
    'Surge\'s swell) on the cast.',
    icon=_ICON_WATER, visual=HS_FLOOD_CAST, school=School.FROST,
)

flood_channel_217311 = spell(
    id=217311, name='Wave After Wave', school=School.FROST, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=CHANNEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_WATER,
    notes=f'{_D2}, HS1 heroic: the self channel through every wave of a cast (n waves on the n-th cast, 4 s apart, no '
          'design cap, the technical ceiling 12 = 49 s); the script interrupts it after the last wave, so the 60 s '
          'duration is only an upper bound. Not interruptible by players (InterruptFlags 0, ChannelInterruptFlags '
          '0). Leaves his swing timer alone.',
    raw_overrides=kit_raw('Wave after wave.', 'Drawing the water up.', CastingTimeIndex=1,
                          AttributesEx=_ATTR1_IS_SELF_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=HS_FLOOD_CAST),
)

flood_wave_217312 = _script_hit(
    spell_id=217312, name='Flash Flood', school=School.FROST, icon=_ICON_WATER,
    desc='The cavern\'s water crashes over you.',
    notes=f'{_D2}, HS1: each wave on every player of the fight on the ground within 60 yd (a rider in the air, '
          'Riding the Spout 217317, is spared): normal 75% of the reference row (the tank row on the tank) and a 15 yd '
          'sweep away from him; heroic lethal (the kit\'s FinishLethalStrike after the hit, user ruling F-2). No '
          'registry shape (a 60 yd zone nobody can leave would walk bots out of the leash); drill tags 487 / 491 '
          'are read from the wave\'s log line.',
)

flood_look_217313 = _look(
    spell_id=217313, name='Flash Flood', visual=HS_FLOOD_WAVE, icon=_ICON_WATER,
    notes=f'{_D2}, HS1: the wave rolling out of him, cast by a Water Stalker 301636 at his feet (V: SV 94001, the '
          'Ascension water wave at 1.5; the fallback SV 6779). Look only.',
)

# --- HS2 Waterspouts -------------------------------------------------------------------------------------------------

spout_217314 = _look(
    spell_id=217314, name='Waterspout', visual=HS_SPOUT, icon=_ICON_GEYSER, aura_ms=-1,
    notes=f'{_D2}, HS2: the lasting spout on its Waterspout 301635 (V: SV 94000, the Ascension water tornado at 1.2), '
          'under the registry\'s blue Soak circle (white once its seats are taken). Removed at the erupt.',
)

spout_erupt_217315 = _look(
    spell_id=217315, name='Waterspout', visual=HS_SPOUT_ERUPT, icon=_ICON_GEYSER,
    notes=f'{_D2}, HS2: the erupt\'s splash, once per spout (SV 8331: fine as a one-shot, never as a lasting look).',
)

spout_lift_217316 = _script_hit(
    spell_id=217316, name='Waterspout', school=School.FROST, icon=_ICON_GEYSER,
    desc='The spout throws you into the air.',
    notes=f'{_D2}, HS2: a rider (a claimer still on the spout 0.5 s before the wave): 10% of the reference row, then '
          'thrown straight up (19.6 yd/s: about 10 yd, 2 s, under the fall damage line).',
)

riding_217317 = spell(
    id=217317, name='Riding the Spout', school=School.FROST, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=RIDING_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_GEYSER,
    notes=f'{_D2}, HS2: the rider\'s 2 s mark; the wave 0.5 s later passes under it (bots have no client arc, so the '
          'mark, not the height, is what spares them). Not dispellable; dropped on a map change.',
    raw_overrides=kit_raw('Riding the spout.', 'Riding the spout above the flood.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- HS3 Massive Geyser ----------------------------------------------------------------------------------------------

geyser_hit_217318 = resolve_copy(
    217318, 'Massive Geyser', School.FROST, 'A geyser bursts under you.',
    f'{_D2}, HS3: two red 5 yd circles under random players on ground (tank included, never on a spout), 2 s: 50% '
    '(heroic 70%) of the reference row, the tank row on the tank, then a 12 yd launch straight up (no fall damage). '
    'Registry tag 488. Copy of the resolve spell 205005 (Frost).',
    icon=_ICON_GEYSER,
)

geyser_look_217319 = _look(
    spell_id=217319, name='Massive Geyser', visual=HS_GEYSER, icon=_ICON_GEYSER,
    notes=f'{_D2}, HS3: the burst at the circle as it resolves (SV 6501), cast by a Water Stalker 301636. Look only.',
)

# --- HS4 Thirsty Hydroling -------------------------------------------------------------------------------------------

drink_217320 = _look(
    spell_id=217320, name='Drink the Spout', visual=HS_DRINK, icon=_ICON_WATER,
    notes=f'{_D2}, HS4: a Hydroling 14350 reaches its spout and drinks it dry (SV 6499); the spout is gone. Look only.',
)

# --- HS5 Riptide -----------------------------------------------------------------------------------------------------

riptide_bar_217321 = spell(
    id=217321, name='Riptide', school=School.FROST, cast_time_ms=RIPTIDE_CAST_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_WATER,
    notes=f'{_D2}, HS5: a 2 s bar at 12 s, then every 15 s, never during a flood; the 10 yd circle on him (217322) is '
          'the registry\'s. Not interruptible. SV 5939. Leaves his swing timer alone.',
    raw_overrides=kit_raw('The water pulls away from Hydrospawn.', InterruptFlags=0, PreventionType=0,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          SpellVisualID_1=HS_RIPTIDE),
)

riptide_hit_217322 = resolve_copy(
    217322, 'Riptide', School.FROST, 'The riptide throws you back.',
    f'{_D2}, HS5: everyone within 10 yd of him, the tank included: 50% (heroic 70%) of the reference row, the tank '
    'row on the tank, then a 15 yd knockback away from him. Registry tag 489. Copy of the resolve spell 205005 '
    '(Frost).',
    icon=_ICON_WATER,
)

# --- HS6 Submersion --------------------------------------------------------------------------------------------------

submersion_217323 = spell(
    id=217323, name='Submersion', school=School.FROST, dispel=_DISPEL_MAGIC, mechanic=MECHANIC_SNARE,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=SUBMERSION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED, base_points=0,
                    die_sides=0, mechanic=MECHANIC_SNARE, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_SLOW,
    notes=f'{_D2}, HS6: 8 s before each flood, one random player (tank included): movement slowed by the script\'s '
          'amount (-30%, heroic -70%) for 10 s. Magic: the descriptor\'s dispel (priority 2), so a healer can free '
          'the player before the spouts rise. SV 6499.',
    raw_overrides=kit_raw('Movement slowed.', 'Movement slowed.', instant=True, SpellVisualID_1=HS_SUBMERSION,
                          DefenseType=_DEFENSE_MAGIC, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- HS7 Water Bolt --------------------------------------------------------------------------------------------------

water_bolt_217324 = _script_hit(
    spell_id=217324, name='Water Bolt', school=School.FROST, icon=_ICON_WATER, visual=HS_BOLT,
    desc='A bolt of water.',
    notes=f'{_D2}, HS7: a random player every 3 s outside his bars: 10% (heroic 15%) of the reference row, the tank '
          'row on the tank. SV 7774.',
)
