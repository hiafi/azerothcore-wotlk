"""
Maraudon build D1, Noxxion (13282), normal and heroic (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D1,
s3.6, s3.11 P2-P5 and P7, s10 #20 A; build spec docs/dungeons/maraudon-rework.md "Noxxion"). WP-D1 owns this file: its
spells sit in 222300-222369, its creatures in 302030-302037 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h);
NoxxionLogic.h names the same ids at the same offsets (lib/test_mara_noxxion.py pins both sides).

- 13282 Noxxion: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity -66 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 46 base 1,919 x 91.715 =
  176,002; the stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never
  declare it twice): D1 adds nothing to the row.
- 13456 Noxxion's Spawn (stock, summon only, no spawns): the script npc_noxxion_spawn (it never attacks; it crawls at
  him on the Chaser ramp), SmartAI off (D1's rev drops its stock death-counter row), HealthModifier 0.974 (s3.6's
  1,800: warrior 45 base 1,848 x 0.974 = 1,800; the stock levels 44-46 give 1,736-1,869), immunity 0 (the stock -6,
  Frost immune, is dropped: slows and roots are the counterplay) and both assist flags (rule 29). Its heroic copy
  (4,500 at 60) is WP-H's `extra=` (a Shared-file request in D1's report).
- 302030 Slime Puddle: a puddle's stalker (KIT_HELPER, invisible), wearing the goo while the puddle lives. No heroic
  template (scenery nobody targets).

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's resolve
copies set it per target, the script hits by CastCustomSpell (base point 0, DungeonKit::RefFlatOn). Nothing here
carries a damage number. The kick table (s3.5): none (no bar). The one dispel: Toxic Volley's Poison (the descriptor's
priority 1, a reward).

  222300  Shed               the glob in flight to a landing (DEST, Speed 10; SV 14765)
  222301  Shed               the burst where a Spawn lands or sinks into him (SV 94171, V's new row)
  222302  Shed               the 5 yd landing: resolve copy (Nature; tag 1200)
  222303  Rupture            the five 5 yd circles: resolve copy (Nature; tag 1201)
  222304  Engorged           +10% damage done a stack (Feast's stack spell; cap 5, heroic none)
  222305  Slime Puddle       the puddle's ticks: script hit (Nature; tag 1202)
  222306  Slime Puddle       the goo on a puddle's stalker (SV 90343)
  222307  Toxic Volley       the hit and the 10 s Poison on each player within 45 yd (SV 4202; tag 1205)
  222308-222369 spare.

Visual ids are WP-V's once _visuals.py exists (a Shared-file request in D1's report); until then the constants below
are local and carry V's research ids. Every look is unconfirmed until seen in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_NOT_A_PROC,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    TARGET_UNIT_CASTER,
    TYPE_NOT_SPECIFIED,
    add_binding,
    aura_text,
    boss_binding,
    boss_emote,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    self_visual,
)

NOXXION = 13282
NOXXIONS_SPAWN = 13456

noxxion_13282 = creature_template_columns(NOXXION, **boss_binding(NOXXION))

_D1 = 'Maraudon build WP-D1 (Noxxion)'

# --- ids (NoxxionLogic.h NoxxionSpells: kSpellSlice.first + n) -------------------------------------------------------

SPELL_SHED_LOB = 222300
SPELL_SHED_LAND_LOOK = 222301
SPELL_SHED_HIT = 222302
SPELL_RUPTURE_HIT = 222303
SPELL_ENGORGED = 222304
SPELL_PUDDLE_HIT = 222305
SPELL_PUDDLE_LOOK = 222306
SPELL_TOXIC_VOLLEY = 222307
SPELLS_USED = 8

NPC_SLIME_PUDDLE = 302030
HELPER_LEVEL = 46

# --- numbers (NoxxionLogic.h Tune; the DT test pins them) -------------------------------------------------------------

SPAWN_HEALTH_MODIFIER = 0.974       # warrior 45 base 1,848 x 0.974 = 1,800 (Tune::kSpawnHealth.normal)
LOB_SPEED = 10.0                    # Tune::kLobSpeed
ENGORGED_PCT = 10                   # Tune::kEngorgedPct
STACK_LIMIT = 255                   # CumulativeAura: Tune::kEngorgedCeiling (heroic has no design cap)
SCHOOL_MASK_ALL = 127
VOLLEY_MS = 10000                   # Tune::kVolleyPoisonMs
VOLLEY_TICK_MS = 2000               # Tune::kVolleyPoisonTickMs
VOLLEY_SPEED = 40.0                 # the stock 21687's
DISPEL_POISON = 4

_SCRIPT_EXACT = f'{_D1}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_FIXED_PCT = f'{_D1}: a flat percent of a stat, not a damage or heal value'

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_TARGET_DEST_DEST = 87
_TARGET_FLAG_DEST_LOCATION = 0x40

# --- looks (V's research ids; WP-V's _visuals.py names them once it exists) ------------------------------------------

NX_SHED = 14765                     # SlimeLesserExplode's lob (69832's SV)
NX_SHED_LAND = 94171                # V's new row: BloodyExplosionGreen x2
NX_PUDDLE_STATE = 90343             # the shipped Deadmines goo, State (on the stalker); never SV 14860 (47.8 yd)
NX_VOLLEY = 4202                    # Toxic Volley 21687's own
DISPLAY_INVISIBLE_STALKER = 11686

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-17).
_ICON_VOLLEY = 68                   # Toxic Volley 21687
_ICON_SHED = 1960                   # 69832 (the slime lob)

# --- texts (rule 99: boss emotes type 41; hand SQL in rev_noxxion_maraudon.sql, rendered by
# _common.creature_text_sql(NOXXION, TEXTS, TEXT_COMMENT); NoxxionLogic.h NoxxionTexts names the groups). He has no
# stock text. ----------------------------------------------------------------------------------------------------------

TEXT_COMMENT = 'Noxxion (Maraudon build D1)'
TEXTS = [
    boss_emote(0, '%s swells and begins to come apart!'),
    boss_emote(1, '%s draws a piece of himself back in.'),
    boss_emote(2, "%s's spilled slime begins to stir."),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _worn_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look a unit wears on itself until the script removes it (duration -1, DUMMY aura, no handler): the State kit
    draws on the unit. Hidden from the log and the aura bar."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- the Spawn and the puddle's stalker -------------------------------------------------------------------------------

noxxions_spawn_13456 = creature_template_columns(NOXXIONS_SPAWN, **add_binding(
    NOXXIONS_SPAWN, 'npc_noxxion_spawn', HealthModifier=SPAWN_HEALTH_MODIFIER, CreatureImmunitiesId=0,
    flags_extra=FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
))

_HELPER = kit_helper(kit_creature(faction=14, type=TYPE_NOT_SPECIFIED), minlevel=HELPER_LEVEL,
                     maxlevel=HELPER_LEVEL, rank=0, unit_class=1)

slime_puddle_302030 = creature_template(NPC_SLIME_PUDDLE, 'Slime Puddle', **_HELPER)
creature_model(NPC_SLIME_PUDDLE, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Shed and Rupture -------------------------------------------------------------------------------------------------

shed_lob_222300 = spell(
    id=SPELL_SHED_LOB, name='Shed', school=School.NATURE, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
    spell_icon_id=_ICON_SHED,
    notes=f'{_D1}: the glob in flight, cast by him (triggered) at a Shed or Rupture landing, launched so it lands as '
          'the warning ends (NoxxionLogic.h LobLaunchDelayMs). SV 14765 (SlimeLesserExplode\'s lob) at 10 yd/s. Look '
          'only (the hit is 222302 or 222303).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=NX_SHED, Speed=LOB_SPEED, Targets=_TARGET_FLAG_DEST_LOCATION,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

shed_land_look_222301 = self_visual(
    SPELL_SHED_LAND_LOOK, 'Shed', NX_SHED_LAND,
    f'{_D1}: on a Spawn as it lands from a Shed, and as it sinks into him at a Reabsorb. SV 94171 (V\'s new row: '
    'BloodyExplosionGreen twice). Visual only.', icon=_ICON_SHED, school=School.NATURE,
)

shed_hit_222302 = resolve_copy(
    SPELL_SHED_HIT, 'Shed', School.NATURE, 'Struck by a falling glob of slime.',
    f'{_D1}: every 5% of his health taken a Spawn tears off: a 5 yd circle 18-22 yd out on the line to a random player '
    'beyond 15 yd, 2 s warning (tag 1200): 35% (heroic 60%) of the reference row, the tank row on the tank, and '
    'Weakened. Copy of the resolve spell (Nature).', icon=_ICON_SHED,
)

rupture_hit_222303 = resolve_copy(
    SPELL_RUPTURE_HIT, 'Rupture', School.NATURE, 'Struck by a falling glob of slime.',
    f'{_D1}: once, at 50% health: five 5 yd circles evenly spaced 20 yd round him, 3 s warning (tag 1201), each a '
    'Spawn: 35% (heroic 60%) of the reference row, the tank row on the tank, and Weakened. Copy of the resolve spell '
    '(Nature).', icon=_ICON_SHED,
)

# --- Engorged ---------------------------------------------------------------------------------------------------------

engorged_222304 = spell(
    id=SPELL_ENGORGED, name='Engorged', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=ENGORGED_PCT,
                    die_sides=0, misc_value=SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_VOLLEY,
    notes=f'{_D1}: one stack each Spawn he reabsorbs (the kit Feast\'s stack spell): +10% damage done a stack (his '
          'melee and Uppercut; the script adds the same to Toxic Volley), cap 5 (heroic none: CumulativeAura 255 is '
          'the ceiling, logged); he grows 5% a stack to a visual cap of 1.25. Removed on his reset, evade or death.',
    raw_overrides=kit_raw('Damage done increased.', aura_text('Engorged on his own slime. Hits harder.'),
                          instant=True, CumulativeAura=STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Slime Puddle -----------------------------------------------------------------------------------------------------

puddle_hit_222305 = spell(
    id=SPELL_PUDDLE_HIT, name='Slime Puddle', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_VOLLEY,
    notes=f'{_D1}: the 4 yd puddle a dead Spawn leaves for 20 s (heroic 30 s, then a Spawn re-forms there; tag 1202): '
          '5% (heroic 20%) of the reference row a second to anyone in it, the tank row on the tank. No Weakened '
          '(lingering). Exact amount from the script.',
    raw_overrides=kit_raw('Standing in slime.', **RESOLVE_RAW),
)

puddle_look_222306 = _worn_look(
    SPELL_PUDDLE_LOOK, 'Slime Puddle', NX_PUDDLE_STATE,
    f'{_D1}: the goo on a puddle\'s stalker (302030) while the puddle lives. SV 90343 (the shipped Deadmines goo, '
    '4 yd); the 47.8 yd Goo_Flow_State (SV 14860) is never wired.', icon=_ICON_VOLLEY,
)

# --- Toxic Volley -----------------------------------------------------------------------------------------------------

toxic_volley_222307 = spell(
    id=SPELL_TOXIC_VOLLEY, name='Toxic Volley', school=School.NATURE, dispel=DISPEL_POISON, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | RESOLVE_RAW['Attributes'], cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=VOLLEY_MS,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
               potency_excluded=_SCRIPT_EXACT),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=0, die_sides=0,
               amplitude=VOLLEY_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT),
    ],
    spell_icon_id=_ICON_VOLLEY,
    notes=f'{_D1}: the stock 21687\'s timers (4-8 s, then every 13 s) on everyone in the fight within 45 yd, the tank '
          'included (tag 1205): the hit 12% (heroic 20%) and a Poison of 10% (heroic 20%) over 10 s in five 2 s '
          'ticks, each of the reference row (the tank row on the tank), raised 10% an Engorged stack. Both amounts '
          'from the script (CastCustomSpell base points 0 and 1). Poison: the descriptor\'s dispel (priority 1). The '
          'stock look SV 4202 at 40 yd/s.',
    raw_overrides=kit_raw('Spews toxic slime on nearby enemies.', aura_text('Poisoned. Damage over time.'),
                          SpellVisualID_1=NX_VOLLEY, Speed=VOLLEY_SPEED,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                          AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, CastingTimeIndex=1, DefenseType=1),
)
