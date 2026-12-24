"""
Molten Core build D6: Baron Geddon (12056), docs/dungeons/molten-core-baron-geddon-rework.md. Spells 225320-225338 of
the slice 225320-225399 (`._common` SPELL_SLICES); no creature: the lava's tiles are the kit's stalker (302254) and the
bots' markers are registry shapes. The C++ twin is modules/mod-dungeon-bosses src/MoltenCore/GeddonLogic.h (ids and
numbers) and boss_baron_geddon_rework.cpp; lib/test_mcore_geddon.py pins both sides. The texts and the end of his
patrol are rev_geddon_molten_core.sql.

Health is the script's (the raid frame's). His immunity row goes from -312 to -311: the same mechanics (snare, root and
freeze with them, for a boss who is walked), without the Fire immunity. The Fire resistance that takes its place (50,
s7 #22 A) and the heroic template are WP H's.

Every percent hit is a copy of the registry's resolve spell (Fire); the script multiplies Inspire's +25% in.

  225320  Living Bomb           the 8 s fuse on a carrier
  225321  Living Bomb           60% within 15 yd, not to the carrier
  225322  Living Bomb           30% to the carrier
  225323  Living Bomb           5% to the raid, every Explosion of a bomb that jumps
  225324  Explosion             on the carrier (look)
  225325  Living Bomb           its flight to the next carrier (look)
  225326  Scorched              20 s: the bomb cannot jump to them
  225327  Ignite                3% of health and of mana every 2 s for 20 s, Magic
  225328  Seared                8% more Fire taken a stack, 15 s
  225329  Inferno               the 8 s on him (look)
  225330  Inferno               a pulse (look)
  225331  Inferno               5 to 50% within 20 yd
  225332  Armageddon            the 8 s bar
  225333  Armageddon            100% within 30 yd
  225334  Armageddon            the burst (look)
  225335  Lava Wave             heroic: he breathes it out (look)
  225336  Lava Wave             heroic: 30% a second in the flooded third
  225337  Lava Wave             heroic: a 17 yd tile of lava (look)
  225338  Lava Wave             heroic: a 12 yd tile (look)
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT
from lib.dsl.registry import creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    aura_text,
    boss_binding,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    GED_SV_ARMAGEDDON,
    GED_SV_ARMAGEDDON_NOVA,
    GED_SV_BOMB,
    GED_SV_EXPLOSION,
    GED_SV_INFERNO,
    GED_SV_INFERNO_PULSE,
    GED_SV_JUMP,
    GED_SV_LAVA_BREATH,
    GED_SV_LAVA_FLOOR,
    GED_SV_LAVA_FLOOR_SMALL,
    GED_SV_SCORCHED,
)

_D6 = 'Molten Core WP D6, Baron Geddon'

# --- ids (GeddonLogic.h: the same names; the test pins them) ----------------------------------------------------------

GEDDON = 12056
SCRIPT_IGNITE = 'spell_mcore_geddon_ignite'

SPELL_BOMB = 225320
SPELL_BOMB_BLAST = 225321
SPELL_BOMB_SELF = 225322
SPELL_BOMB_RAID = 225323
SPELL_BOMB_LOOK = 225324
SPELL_BOMB_JUMP = 225325
SPELL_SCORCHED = 225326
SPELL_IGNITE = 225327
SPELL_SEARED = 225328
SPELL_INFERNO = 225329
SPELL_INFERNO_PULSE = 225330
SPELL_INFERNO_HIT = 225331
SPELL_ARMAGEDDON = 225332
SPELL_ARMAGEDDON_HIT = 225333
SPELL_ARMAGEDDON_LOOK = 225334
SPELL_WAVE_LOOK = 225335
SPELL_LAVA_HIT = 225336
SPELL_LAVA_FLOOR = 225337
SPELL_LAVA_FLOOR_SMALL = 225338

# --- numbers (GeddonLogic.h Tune; the test pins each pair) ------------------------------------------------------------

IMMUNITY_ROW = -311                 # -312 without its Fire immunity
FUSE_MS = 8000
SCORCHED_MS = 20000
IGNITE_MS = 20000
IGNITE_TICK_MS = 2000
SEARED_PCT = 8                      # a stack
SEARED_MS = 15000
SEARED_MAX = 50                     # a ceiling, not a rule of the fight
INFERNO_MS = 8000
ARMAGEDDON_MS = 8000
JUMP_SPEED = 24.0

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_SCHOOL_MASK_FIRE = 4
_DEFENSE_NONE = 0                   # its cast time ignores cast speed
_DEFENSE_MAGIC = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Stock icons (client Spell.dbc).
_ICON_BOMB = 1646                   # Living Bomb 20475
_ICON_EXPLOSION = 37                # Explosion 20476, Armageddon 20478
_ICON_FIRE = 937                    # Inferno 19695, Ignite Mana 19659
_ICON_SCORCHED = 816                # Scorch 2948
_ICON_SEARED = 31                   # Searing Flames 9552
_ICON_LAVA = 1197                   # Lava Breath 19272

_FIXED_PCT = f'{_D6}: a flat percent the design fixes, not a damage or healing value'
_SCRIPT_AMOUNT = f'{_D6}: the script sets the amount from the reference row'


# --- the creature -----------------------------------------------------------------------------------------------------

geddon_12056 = creature_template_columns(GEDDON, **boss_binding(GEDDON, CreatureImmunitiesId=IMMUNITY_ROW))


# --- builders ---------------------------------------------------------------------------------------------------------

def _on_player(spell_id: int, name: str, duration_ms: int, effect: Effect, visual: int, desc: str, text: str,
               notes: str, *, icon: int, attributes: int = ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, dispel: int = 0,
               **raw):
    """A debuff the script puts on the player it names."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=dispel, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0,
        duration_ms=duration_ms, effects=[effect], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_text(text), instant=True, **{
            'SpellVisualID_1': visual, 'AttributesEx': ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
            'AttributesEx2': ATTR2_IGNORE_LINE_OF_SIGHT, 'AttributesEx3': ATTR3_ALWAYS_HIT,
            'AttributesEx4': ATTR4_NO_CAST_LOG, 'AuraInterruptFlags': _AURA_INTERRUPT_CHANGE_MAP, **raw}),
    )


def _worn_look(spell_id: int, name: str, duration_ms: int, visual: int, notes: str, *, icon: int):
    """A look a unit wears on itself (a DUMMY aura): no effect."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms, effects=[_dummy(TARGET_UNIT_CASTER)], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, InterruptFlags=0, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _dummy(target: int) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, implicit_target_a=target)


# --- N1 to N3, H7: the bombs ------------------------------------------------------------------------------------------

bomb_225320 = _on_player(
    SPELL_BOMB, 'Living Bomb', FUSE_MS, _dummy(TARGET_UNIT_TARGET_ANY), GED_SV_BOMB, 'You are a living bomb.',
    'You are a living bomb.',
    f'{_D6}, N1 and H7: the fuse on a carrier, for the bomb that jumps and for the ones a mistake makes; the script '
    'sets its time (3 s when it went astray). Never the brand of Zeth\'s (224829). The stock look (SV 11840).',
    icon=_ICON_BOMB,
)

bomb_blast_225321 = resolve_copy(
    SPELL_BOMB_BLAST, 'Living Bomb', School.FIRE, 'The Living Bomb explodes.',
    f'{_D6}, N1 and H7: 60% of the reference row to everyone within 15 yd of the carrier but the carrier, tanks too; '
    'not Weakened. A copy of the resolve spell (Fire).', icon=_ICON_BOMB,
)

bomb_self_225322 = resolve_copy(
    SPELL_BOMB_SELF, 'Living Bomb', School.FIRE, 'The Living Bomb explodes.',
    f'{_D6}, N1 and H7: 30% of the reference row to its carrier. A copy of the resolve spell (Fire).', icon=_ICON_BOMB,
)

bomb_raid_225323 = resolve_copy(
    SPELL_BOMB_RAID, 'Living Bomb', School.FIRE, 'The Explosion rolls over the raid.',
    f'{_D6}, N1: 5% of the reference row to every player, each time a bomb that jumps explodes; never Weakened. A copy '
    'of the resolve spell (Fire).', icon=_ICON_EXPLOSION,
)

bomb_look_225324 = self_visual(
    SPELL_BOMB_LOOK, 'Explosion', GED_SV_EXPLOSION,
    f'{_D6}, N1: the Explosion, on its carrier (the stock 20476\'s look, SV 5679). Look only.', icon=_ICON_EXPLOSION,
    school=School.FIRE,
)

bomb_jump_225325 = spell(
    id=SPELL_BOMB_JUMP, name='Living Bomb', school=School.FIRE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BOMB,
    notes=f'{_D6}, N2: the bomb\'s flight from the old carrier to the next one (Fireball\'s missile, SV 67) at 24 yd a '
          'second. A DUMMY with no handler: look only, the bomb is on them already.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=GED_SV_JUMP, Speed=JUMP_SPEED,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

scorched_225326 = _on_player(
    SPELL_SCORCHED, 'Scorched', SCORCHED_MS, _dummy(TARGET_UNIT_TARGET_ANY), GED_SV_SCORCHED,
    'A Living Bomb cannot jump to you.', 'A Living Bomb cannot jump to you.',
    f'{_D6}, N2: on whoever carried a bomb that jumps, from its Explosion, 20 s on heroic too: four carriers a bomb. A '
    'mistake bomb still lands on them. Not dispellable. Ignite\'s look (SV 764).',
    icon=_ICON_SCORCHED,
)

# --- N4 Ignite --------------------------------------------------------------------------------------------------------

ignite_225327 = _on_player(
    SPELL_IGNITE, 'Ignite', IGNITE_MS,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=0, die_sides=1,
           amplitude=IGNITE_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_AMOUNT),
    GED_SV_SCORCHED, 'Burns health and mana every $t1 sec. Lasts $d.', 'Burning away health and mana.',
    f'{_D6}, N4: 3% of the reference row every 2 s for 20 s and as much of the player\'s own mana (the aura\'s '
    'script), on 1 per 5 players every 30 s, tanks too (s7 #26 A). Magic: the dispel of the fight. The stock Ignite '
    'Mana 19659 burns everyone in 45 yd for 5 min.',
    icon=_ICON_FIRE, attributes=ATTR0_AURA_IS_DEBUFF, dispel=_DISPEL_MAGIC, DefenseType=_DEFENSE_MAGIC,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
)
scripted_by(ignite_225327, SCRIPT_IGNITE)

# --- N5 Seared --------------------------------------------------------------------------------------------------------

seared_225328 = _on_player(
    SPELL_SEARED, 'Seared', SEARED_MS,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=SEARED_PCT,
           die_sides=0, misc_value=_SCHOOL_MASK_FIRE, implicit_target_a=TARGET_UNIT_TARGET_ANY,
           potency_excluded=_FIXED_PCT),
    GED_SV_SCORCHED, 'Fire damage taken increased by $s1%. Stacks.', 'Fire damage taken increased.',
    f'{_D6}, N5: a stack from each of his melee hits (all Fire) on whoever he hits, 8% more Fire taken each, 15 s from '
    'the last one; the tanks trade at 5. The design has no cap: the 50 here are a ceiling. Not dispellable.',
    icon=_ICON_SEARED, CumulativeAura=SEARED_MAX,
)

# --- N7 Inferno -------------------------------------------------------------------------------------------------------

inferno_225329 = _worn_look(
    SPELL_INFERNO, 'Inferno', INFERNO_MS, GED_SV_INFERNO,
    f'{_D6}, N7: on him for the 8 s he stands rooted and pulses (the stock 19695\'s look, SV 781). Look only: the '
    'script roots him and lands the pulses.', icon=_ICON_FIRE,
)

inferno_pulse_225330 = self_visual(
    SPELL_INFERNO_PULSE, 'Inferno', GED_SV_INFERNO_PULSE,
    f'{_D6}, N7: one pulse (the stock 19698\'s look, SV 5728). Look only.', icon=_ICON_FIRE, school=School.FIRE,
)

inferno_hit_225331 = resolve_copy(
    SPELL_INFERNO_HIT, 'Inferno', School.FIRE, 'Fire pours out of him.',
    f'{_D6}, N7: 5, 5, 10, 10, 20, 20, 30 and 50% of the reference row within 20 yd, one a second, his tank too. A '
    'copy of the resolve spell (Fire).', icon=_ICON_FIRE,
)

# --- N6 Armageddon ----------------------------------------------------------------------------------------------------

armageddon_225332 = spell(
    id=SPELL_ARMAGEDDON, name='Armageddon', school=School.FIRE, cast_time_ms=ARMAGEDDON_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_EXPLOSION,
    notes=f'{_D6}, N6: the 8 s bar at no health left; the hit is 225333 and he dies with it. Not interruptible, and '
          'nothing shortens it. The stock 20478\'s look (SV 4486).',
    raw_overrides=kit_raw('Gives himself to the fire.', InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_NONE,
                          SpellVisualID_1=GED_SV_ARMAGEDDON_NOVA, AttributesEx4=ATTR4_NO_CAST_LOG),
)

armageddon_hit_225333 = resolve_copy(
    SPELL_ARMAGEDDON_HIT, 'Armageddon', School.FIRE, 'He bursts.',
    f'{_D6}, N6: 100% of the reference row within 30 yd, tanks too. A copy of the resolve spell (Fire).',
    icon=_ICON_EXPLOSION,
)

armageddon_look_225334 = self_visual(
    SPELL_ARMAGEDDON_LOOK, 'Armageddon', GED_SV_ARMAGEDDON,
    f'{_D6}, N6: the burst and its shake (the stock 20479\'s look, SV 5419). Look only.', icon=_ICON_EXPLOSION,
    school=School.FIRE,
)

# --- H8 Lava Wave -----------------------------------------------------------------------------------------------------

wave_look_225335 = self_visual(
    SPELL_WAVE_LOOK, 'Lava Wave', GED_SV_LAVA_BREATH,
    f'{_D6}, H8, heroic: he breathes the wave out as the third floods (Lava Breath\'s, SV 4062). Look only.',
    icon=_ICON_LAVA, school=School.FIRE,
)

lava_hit_225336 = resolve_copy(
    SPELL_LAVA_HIT, 'Lava Wave', School.FIRE, 'You stand in lava.',
    f'{_D6}, H8, heroic: 30% of the reference row a second in the flooded 120 degree sector, 20 s of every 30. A copy '
    'of the resolve spell (Fire).', icon=_ICON_LAVA,
)

lava_floor_225337 = _worn_look(
    SPELL_LAVA_FLOOR, 'Lava', -1, GED_SV_LAVA_FLOOR,
    f'{_D6}, H8, heroic: a 17 yd tile of lava, worn by the kit\'s stalker while the third is flooded (SV 94266, WP '
    'V\'s). The registry\'s sector shows the exact edge. Look only.', icon=_ICON_LAVA,
)

lava_floor_small_225338 = _worn_look(
    SPELL_LAVA_FLOOR_SMALL, 'Lava', -1, GED_SV_LAVA_FLOOR_SMALL,
    f'{_D6}, H8, heroic: the 12 yd tile near him (SV 94267). Look only.', icon=_ICON_LAVA,
)
