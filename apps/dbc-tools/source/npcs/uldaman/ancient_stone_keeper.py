"""
Uldaman build WP-D5: the Ancient Stone Keeper (7206) (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D5
and its kick and dispel table, s3.6, s3.8, s3.9 row 6, s7 #10 A, #19 A, #23 A, #24 A, #25 A, #26 (h), (i) A, #27 A;
build spec docs/dungeons/uldaman-rework.md "## Ancient Stone Keeper", AK0-AK4, rulings 19 and 36). WP-D5 owns this
file (its spells: kSpellsStoneKeeper 214910-214949 of modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h only;
AncientStoneKeeperLogic.h names the same ids and holds every number; his texts, the drop of his SmartAI and the storm's
stock aura are the core SQL rev rev_ancient_stone_keeper_uldaman.sql).

- 7206 the Ancient Stone Keeper: bound here (the second half binds its own bosses, _common.py):
  boss_ancient_stone_keeper_rework, SmartAI off (the rev drops his three smart_scripts rows: Sand Storms 10132 and
  10094 retired as casts, the storm's random move is the script's), the normal health of s3.6, 105,000 =
  HealthModifier 68.90 on the level 40 warrior base 1,524 (UldamanRework.h HealthModifier::kAncientStoneKeeper), stun
  immunity 1972 (stock -93), INSTANCE_BIND with both assist flags, detection range 12, the stock DamageModifier 2.4
  (AK0: stock melee on normal). His patrol (path 275530 on guid 27553) stays out of combat. Heroic 433,333 and its
  melee (about 10% of the tank row a hit) are WP-H's overrides. His loot is untouched (L-1).
- 7226 Sand Storm (stock, summoned only by him: 0 spawns; the SmartAI casts this rev drops were its only source): not
  attackable and not selectable (SP: "Bots should not spend DPS on weather"). Its stock aura 10092 (Harsh Winds 10093
  every second, the 10134 self-confuse proc) goes with the rev's addon edit; the script strips it too and wears the
  cyclone 214914 instead. Its stock invisible display 11686, NullCreatureAI, faction 14 and speeds stay. No heroic
  template (a trigger, WP-H).
- 301230 Wind Stalker: a passive helper (the invisible stalker skin). The boss summons a row along a gale's side (the
  wall of sand, each wearing the cyclone 214912) that runs across the hall at the landing, and one under each storm
  wearing the sand disc (V: CDI 90873 at 1.04, set by the script); each tracked by guid (rule 32). No script, no heroic
  template (H: helpers get none).

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry sets each target's
number: a percent of the reference row, the tank row on a tank); every damage spell is Nature (sand) and ignores the
caster's modifiers (rule 2). The kick table: the Keeper has no kickable cast; his two bars (Dust Gale 5 s, Scouring
Sands 2 s) have InterruptFlags 0. Dust Devil is the expected Magic dispel (s7 #10 A); Harsh Winds cannot be dispelled.
Rule 40: Harsh Winds 10093 is shared with the Swirling Vortex 9377 and Sand Storm 10092 with nothing else, but both are
copies here, never edits.

  214910  Dust Gale            AK1 the 5 s bar (no effect; the Hides own the hit)
  214911  Dust Gale            AK1 / AK1b the sweep: resolve copy, Nature
  214912  Wall of Sand         AK1 the cyclone on each wind stalker of the wall (SV 1803)
  214913  Dust Gale            AK1 the dust ring where a stalker's run ends (SV 13495)
  214914  Sand Storm           AK2 the cyclone on the storm 7226 (SV 1803; the stock 10092's look)
  214915  Sand Storm           AK2 the lasting 5 yd zone's tick: resolve copy, Nature
  214916  Harsh Winds          AK2 the rider: -50% speed and a 1 s silence (copy of 10093)
  214917  Scouring Sands       AK3 the 2 s bar at his target
  214918  Scouring Sands       AK3 the 60 degree cone and his target's share: resolve copy, Nature
  214919  Scouring Sands       AK3 the sand blast at the resolve (SV 7431)
  214920  Dust Devil           AK4 Magic, 10 s, the small cyclone on the player (SV 90813)
  214921  Dust Devil           AK4 the 2 s tick: resolve copy, Nature
  214922-214949 spare.

Looks (V, s3.10, s7 #27 A): Gale 56861's SV 9248 (a blue water wave) is never wired: the sweep is the wall's run with
the dust ring; the wall is the stock cyclone SV 1803 on stalkers (Sand Storm 25160's SV 7437 is particles only, V's
alternate); Dust Cloud 7272's SV 804 lasts nothing: the debuff wears V's minted small cyclone SV 90813.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    MECHANIC_SNARE,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    AK_DEVIL,
    AK_SANDS,
    AK_STORM,
    AK_SWEEP_END,
    AK_WALL,
    DISPLAY_INVISIBLE_STALKER,
)

_D5 = 'Uldaman build WP-D5 (the Ancient Stone Keeper)'

# --- constants (AncientStoneKeeperLogic.h; lib/test_uldaman_keeper.py pins each against the header) ------------------

ANCIENT_STONE_KEEPER = 7206
SAND_STORM = 7226                   # UldamanRework.h NPC_SAND_STORM (stock)
WIND_STALKER = 301230               # UldamanRework.h NPC_WIND_STALKER
HEALTH_MODIFIER = 68.90             # UldamanRework.h HealthModifier::kAncientStoneKeeper
GALE_CAST_MS = 5000                 # Tune::kGaleCastMs
SANDS_CAST_MS = 2000                # Tune::kSandsCastMs
DEVIL_MS = 10000                    # Tune::kDevilMs
HARSH_WINDS_MS = 1000               # Tune::kHarshWindsMs
HARSH_WINDS_SLOW_PCT = 50           # Tune::kHarshWindsSlowPct

_DISPEL_MAGIC = 1
_UNIT_FLAGS_HELD = 0x2 | 0x02000000     # UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE

# Stock icons (Spell.dbc SpellIconID of the named spell)
_ICON_SAND_STORM = 174              # Sand Storm 10092, Harsh Winds 10093, Sand Storms 10094 / 10132
_ICON_SAND_BLAST = 220              # Sand Blast 26102, Gale 56861
_ICON_DUST_CLOUD = 157              # Dust Cloud 7272

# --- the creatures ---------------------------------------------------------------------------------------------------

ancient_stone_keeper_7206 = creature_template_columns(
    ANCIENT_STONE_KEEPER, **boss_columns('boss_ancient_stone_keeper_rework', HEALTH_MODIFIER))

# Not attackable, not selectable: the bots spend nothing on weather (SP stock kit). Only these columns are owned.
sand_storm_7226 = creature_template_columns(SAND_STORM, unit_flags=_UNIT_FLAGS_HELD)

wind_stalker_301230 = creature_template(
    WIND_STALKER, 'Wind Stalker', **{**KIT_HELPER, 'minlevel': 40, 'maxlevel': 40, 'rank': 0, 'unit_class': 1,
                                     'type': TYPE_ELEMENTAL},
)
creature_model(WIND_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _state(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look that lasts: a DUMMY state aura (no end by itself) a unit wears on itself (the wall's cyclones, the
    storm's), triggered. Not purgeable; gone with the unit."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- AK1 Dust Gale, AK1b the Veering Gale ----------------------------------------------------------------------------

dust_gale_cast_214910 = cast_bar(
    214910, 'Dust Gale', GALE_CAST_MS, 'The Keeper turns the wind. Hide behind a pillar.',
    f'{_D5}, AK1: the 5 s bar with the side\'s emote (lines 1-4; heroic veering lines 5-12) and the wall of sand. No '
    'effect: the registry Hides registered at its start own the hit, landing at its end and (heroic) every 3 s after. '
    'Not interruptible (the kick table: no kick on him).',
    icon=_ICON_SAND_BLAST, school=School.NATURE,
)

dust_gale_214911 = resolve_copy(
    214911, 'Dust Gale', School.NATURE, 'The gale sweeps the hall.',
    f'{_D5}, AK1 / AK1b: everyone the gale\'s source (1 yd inside the middle of its side, s7 #23 A) can see at a '
    'landing: 60% (heroic 90%), the tank row on the tank, no Weakened (SP: the hit is the penalty; registry Hide, tags '
    '70 and 71). A copy of the resolve spell (Nature).',
    icon=_ICON_SAND_BLAST,
)

wall_of_sand_214912 = _state(
    214912, 'Wall of Sand', AK_WALL,
    f'{_D5}, AK1: the wall of sand along the wind\'s side, worn by each Wind Stalker 301230 of the row (every 5 yd) '
    'from 5 s before its side lands until its run across the hall ends. V: Sand Storm 10092\'s SV 1803 (Cyclone_State, '
    'a 5 by 7 yd cyclone mesh). Look only.',
    icon=_ICON_SAND_STORM,
)

gale_sweep_look_214913 = self_visual(
    214913, 'Dust Gale', AK_SWEEP_END,
    f'{_D5}, AK1: the dust ring each stalker of the wall casts where its run across the hall ends. V: Falling Rubble '
    '63821\'s SV 13495 (dustnova_cast_base; Gale 56861\'s SV 9248 is a blue water wave, WRONG, never wired). Look '
    'only.',
    icon=_ICON_SAND_BLAST, school=School.NATURE,
)

# --- AK2 Sand Storms -------------------------------------------------------------------------------------------------

sand_storm_look_214914 = _state(
    214914, 'Sand Storm', AK_STORM,
    f'{_D5}, AK2: the storm\'s cyclone, worn by the Sand Storm 7226 for its 30 s (the stock 10092\'s SV 1803 without '
    'its Harsh Winds pulse and confuse proc). The script also puts the sand disc (CDI 90873) on a Wind Stalker under '
    'it. Look only.',
    icon=_ICON_SAND_STORM,
)

sand_storm_214915 = resolve_copy(
    214915, 'Sand Storm', School.NATURE, 'Sand scours you.',
    f'{_D5}, AK2: the storm\'s lasting 5 yd zone on the moving storm, every second from its rise (2 s): 3% (heroic '
    '5%), the tank row on the tank, no Weakened (lingering), with the Harsh Winds rider 214916 (registry tag 72, '
    'persistent). A copy of the resolve spell (Nature).',
    icon=_ICON_SAND_STORM,
)

harsh_winds_214916 = spell(
    id=214916, name='Harsh Winds', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=HARSH_WINDS_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
               base_points=-(HARSH_WINDS_SLOW_PCT + 1), mechanic=MECHANIC_SNARE,
               implicit_target_a=TARGET_UNIT_TARGET_ANY),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SILENCE, base_points=0,
               implicit_target_a=TARGET_UNIT_TARGET_ANY),
    ],
    spell_icon_id=_ICON_SAND_STORM,
    notes=f'{_D5}, AK2: the storm\'s rider, re-applied by every tick that hits: -50% speed and a 1 s silence a pulse '
          '(SP: the stock -85% made a storm a trap on the run to a pillar; the silence is the storm\'s flavor). Not '
          'dispellable (the kick and dispel table). A copy of the stock Harsh Winds 10093 (shared with the Swirling '
          'Vortex 9377: rule 40), never an edit of it.',
    raw_overrides=kit_raw('Harsh winds slow and silence you. Lasts $d.', 'Movement slowed. Silenced.',
                          CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AK3 Scouring Sands ----------------------------------------------------------------------------------------------

scouring_sands_cast_214917 = cast_bar(
    214917, 'Scouring Sands', SANDS_CAST_MS, 'The Keeper scours the ground in front of him.',
    f'{_D5}, AK3: the 2 s bar at his target, every 12 s from 6 s, never during a gale. No effect: the registry Frontal '
    '(60 degrees, 10 yd) and his target\'s hit own the damage. Not interruptible (the kick table: no kick on him).',
    icon=_ICON_SAND_BLAST, school=School.NATURE,
)

scouring_sands_214918 = resolve_copy(
    214918, 'Scouring Sands', School.NATURE, 'Scouring sand blasts the front of the Keeper.',
    f'{_D5}, AK3: anyone but his target in the 10 yd, 60 degree cone at the bar\'s end: 40% (heroic 60%) (registry '
    'Frontal, tag 73); his target: 20% of the tank row (tag 75). No Weakened (SP: the hit). A copy of the resolve '
    'spell (Nature).',
    icon=_ICON_SAND_BLAST,
)

scouring_sands_look_214919 = self_visual(
    214919, 'Scouring Sands', AK_SANDS,
    f'{_D5}, AK3: the sand blast he casts on himself (triggered) as the cone lands. V: Sand Blast 26102\'s SV 7431 '
    '(Ouro\'s corrosive sand breath burst, a sap impact and an earth cyclone; the BM 60 degree cone is exact). Look '
    'only.',
    icon=_ICON_SAND_BLAST, school=School.NATURE,
)

# --- AK4 Dust Devil --------------------------------------------------------------------------------------------------

dust_devil_214920 = spell(
    id=214920, name='Dust Devil', school=School.NATURE, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=DEVIL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DUST_CLOUD,
    notes=f'{_D5}, AK4: every 20 s from 12 s on 1 (heroic 2) random players in his hall, the tank included (cast '
          'triggered: no bar, nothing to kick): Magic, 10 s; the script deals 3% (heroic 5%) Nature every 2 s while '
          'it holds (214921). Dispelled: gone. Expired: a Sand Storm rises at the player\'s spot (the script reads '
          'the aura\'s time left). The expected dispel (s7 #10 A, the descriptor\'s dispel list, priority 2); a '
          'bubble may clear it like any Magic debuff (no storm). V: the minted SV 90813 (a small cyclone on the '
          'player; Dust Cloud 7272\'s SV 804 lasts nothing).',
    raw_overrides=kit_raw('A dust devil whirls around the target.',
                          'Nature damage every 2 sec. When it ends, a sand storm rises where you stand.',
                          CastingTimeIndex=1, SpellVisualID_1=AK_DEVIL,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

dust_devil_tick_214921 = resolve_copy(
    214921, 'Dust Devil', School.NATURE, 'The dust devil scours you.',
    f'{_D5}, AK4: every 2 s while a player carries Dust Devil 214920 from him: 3% (heroic 5%), the tank row on the '
    'tank, no Weakened (a DoT; registry tag 74). A copy of the resolve spell (Nature).',
    icon=_ICON_DUST_CLOUD,
)
