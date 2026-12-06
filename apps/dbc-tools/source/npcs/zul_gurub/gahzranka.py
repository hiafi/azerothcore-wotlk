"""
Zul'Gurub build WP-D7: Gahz'ranka (15114), The Tide (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.7,
s3.5 rules 1-40, s7 #15 A, Df-13, Df-16, Df-36; build spec docs/dungeons/zul-gurub-rework.md "## Gahz'ranka
(optional)", GZ1-GZ13). WP-D7 owns this file: its spells are kSpellsGahzranka 215970-216039 of
modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h (GahzrankaLogic.h names the same ids at the same offsets and
holds every number; lib/test_zul_gurub_gahzranka.py pins both sides), its creatures 301467-301468. His texts and the
removal of the 17 stock spawns on the bank (s7 #15 A) are the D7 rev
(data/sql/updates/pending_db_world/rev_gahzranka_zul_gurub.sql).

Wave 2 (behind BIND_WAVE_2, W2-SETUP flips it): only then is 15114 bound to boss_gahzranka_rework (SmartAI off, S0's
boss_columns) and the lure 24325 rebound from the stock spell_pagles_point_cast to spell_zg_pagles_point_cast (the one
summon path, Df-16 / Df-36). The spells and the two creatures below carry no ScriptName of this WP's, so they are
declared now (nothing summons them until the boss is bound).

- 15114 Gahz'ranka: health from the raid frame (per player x the held count), HealthModifier stays stock; immunities
  stay stock (Df-12, -273); flags_extra (INSTANCE_BIND) never named (s7 #1 B).
- 301467 Ice Block: the ice round a Frozen player (GZ3), 10,000 flat (heroic 15,000, set by script); NullCreatureAI (it
  never moves or swings; the boss frees the player when it dies); Sindragosa's Ice Tomb display at 0.35 (VR GZ3).
- 301468 Gahz'ranka's Tide: a passive look stalker (the invisible skin) the script dresses as a puddle's water disc, a
  floe's frost disc or a geyser's column.

Spells. His percent hits are the kit's generic spells (spell_dungeon_refflat_damage / _periodic: the percent in
hundredths in the effect's value, the heroic one in EffectMiscValueB), registry hits copies of the mod-boss-mechanics
resolve spell; every damage spell ignores the caster's modifiers and cannot be redirected or reflected (rule 2). Kept
stock spells the spec rescales are copies here (rule 22, Df-13): Frost Breath, Massive Geyser, Slam, Splash. Thrash
3417 is used as it is. Nothing of his is kickable: the bars have InterruptFlags 0 and are cast with the flag that skips
the school lockout.

  215970  Drenched            GZ2 in water and 8 s after (9 s, refreshed every second in water); cold freezes
  215971  Flooded             GZ1 / GZ5 / GZ9 flooded ground: -30% speed for 2 s, refreshed every second in water
  215972  Frozen              GZ3 stunned 10 s, 5% Frost a second, Magic (normal)
  215973  Frozen              GZ3 (heroic) stunned until freed, 10% Frost a second, Magic
  215974  Massive Geyser      GZ4 the 5 yd circle: resolve copy, Frost, 30% (heroic 50%: the registry's value)
  215975  Massive Geyser      GZ4 the column at the spot (SV 6501, look only)
  215976  Cold Snap           GZ6 the 3 s bar (SV 8782)
  215977  Cold Snap           GZ6 15% (heroic 25%) Frost to a dry player
  215978  Frost Breath        GZ7 the 2 s bar (SV 632: the breath from the mouth at its end)
  215979  Frost Breath        GZ7 the cone: resolve copy, Frost, 40% (heroic 60%: the registry's value)
  215980  Frost Breath        GZ7 the same on his tank: 40% (heroic 60%) of the tank row
  215981  Frost Breath        GZ7 -50% speed for 6 s (the cone's rider, and on the tank)
  215982  Frostbite           GZ7 Frost damage taken +50% for 30 s on the tank (the taunt swap)
  215983  Gahz'ranka Slam     GZ8 20% (heroic 30%), physical, armor ignored; the 10 yd push is the script's
  215984  Riptide             GZ9 10% Frost a second in the Deep
  215985  Splash              his surfacing at the bank's water edge (SV 7294, look only)
  215986  Undertow            GZ12 (heroic) the drag's look on the player (SV 7294)
  215987  Thrashing Frenzy    GZ13 the hard enrage: +300% damage done
  215988-216039 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_NOT_A_PROC,
    self_visual,
    standing_in_it,
)
from lib.dsl.registry import (
    creature_model,
    creature_template,
    creature_template_columns,
    custom_attr,
    scripted_by,
    spell,
    unbind_script,
)

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    BIND_WAVE_2,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_ICE_TOMB,
    DISPLAY_INVISIBLE_STALKER,
    GZ_BREATH,
    GZ_COLD_SNAP,
    GZ_FROSTBITE,
    GZ_GEYSER,
    GZ_LURE,
    GZ_RIPTIDE,
    GZ_SLAM,
    GZ_UNDERTOW,
    ICE_TOMB_SCALE,
)

_D7 = "Zul'Gurub WP-D7 (Gahz'ranka)"

# --- ids (GahzrankaLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) --------------

SPELL_DRENCHED = 215970
SPELL_FLOODED = 215971
SPELL_FROZEN = 215972
SPELL_FROZEN_HEROIC = 215973
SPELL_GEYSER_HIT = 215974
SPELL_GEYSER_LOOK = 215975
SPELL_COLD_SNAP_BAR = 215976
SPELL_COLD_SNAP_HIT = 215977
SPELL_FROST_BREATH_BAR = 215978
SPELL_FROST_BREATH_HIT = 215979
SPELL_FROST_BREATH_TANK = 215980
SPELL_FROST_BREATH_SLOW = 215981
SPELL_FROSTBITE = 215982
SPELL_SLAM = 215983
SPELL_RIPTIDE = 215984
SPELL_SPLASH = 215985
SPELL_UNDERTOW = 215986
SPELL_HARD_ENRAGE = 215987

GAHZRANKA = 15114
NPC_ICE_BLOCK = 301467
NPC_WATER = 301468
SCRIPT_BOSS = 'boss_gahzranka_rework'
LURE_SPELL = 24325                  # Pagle's Point Cast (item 19974 Mudskunk Lure)
SCRIPT_LURE_STOCK = 'spell_pagles_point_cast'
SCRIPT_LURE = 'spell_zg_pagles_point_cast'

# --- numbers (GahzrankaLogic.h Tune: the test pins each pair) ---------------------------------------------------------

DRENCHED_MS = 9000                  # 8 s after the water + one beat (refreshed every second in water)
FLOODED_SLOW_PCT = 30
FLOODED_MS = 2000
FROZEN_MS = 10000
FROZEN_TICK_HUNDREDTHS = 500        # 5% a second
FROZEN_HEROIC_TICK_HUNDREDTHS = 1000    # 10% a second
COLD_SNAP_CAST_MS = 3000
COLD_SNAP_HUNDREDTHS = 1500         # 15%
COLD_SNAP_HEROIC_HUNDREDTHS = 2500  # 25%
BREATH_CAST_MS = 2000
BREATH_HUNDREDTHS = 4000            # 40% (the tank's hit; the cone's is the registry's)
BREATH_HEROIC_HUNDREDTHS = 6000     # 60%
BREATH_SLOW_PCT = 50
BREATH_SLOW_MS = 6000
FROSTBITE_PCT = 50
FROSTBITE_MS = 30000
SLAM_HUNDREDTHS = 2000              # 20%
SLAM_HEROIC_HUNDREDTHS = 3000       # 30%
RIPTIDE_HUNDREDTHS = 1000           # 10% a second
ENRAGE_PCT = 300

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_TARGET_UNIT_TARGET_ENEMY = 6
_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_SCHOOL_MASK_FROST = 16
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_CU_IGNORE_ARMOR = 0x00008000               # SPELL_ATTR0_CU_IGNORE_ARMOR: the Slam's percent is exact on any armor
_FLAGS_EXTRA_NO_XP = 0x40
_TYPE_NOT_SPECIFIED = 10

_ICON_GEYSER = 94                   # Massive Geyser 22421
_ICON_FROST_BREATH = 193            # Frost Breath 16099
_ICON_SLAM = 166                    # Gahz'ranka Slam 24326
_ICON_LURE = 1724                   # Pagle's Point Cast 24325 / Splash 24593
_ICON_FRENZY = 95                   # Frenzy 8269

_SCRIPT_EXCLUDED = ('Zul\'Gurub WP-D7: a percent of the reference row (hundredths in the value, the heroic one in '
                    'EffectMiscValueB) through the kit\'s spell_dungeon_refflat_damage / _periodic')
_STUN_EXCLUDED = 'Zul\'Gurub WP-D7: the stun of Frozen, no damage value'
_TAKEN_EXCLUDED = 'Zul\'Gurub WP-D7: Frostbite is a flat +50% Frost damage taken, not a damage value'
_DONE_EXCLUDED = 'Zul\'Gurub WP-D7: the hard enrage is a flat +300% damage done, not a damage value'
_REFFLAT_DAMAGE = 'spell_dungeon_refflat_damage'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'

# --- the boss and the lure (wave 2) -----------------------------------------------------------------------------------

if BIND_WAVE_2:
    gahzranka_15114 = creature_template_columns(GAHZRANKA, **boss_columns(SCRIPT_BOSS))
    # The lure: the stock script summons him 9 yd under the lakebed and outside the instance's path; the rework's goes
    # through ZulGurubKit::SummonEncounter (Df-16, Df-36).
    unbind_script(LURE_SPELL, SCRIPT_LURE_STOCK)
    scripted_by(LURE_SPELL, SCRIPT_LURE)

# --- the creatures ----------------------------------------------------------------------------------------------------

ice_block_301467 = creature_template(
    NPC_ICE_BLOCK, 'Ice Block',
    **{**KIT_CREATURE, 'type': _TYPE_NOT_SPECIFIED, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1,
       'HealthModifier': 1.0, 'DamageModifier': 0.0, 'ArmorModifier': 0.0, 'detection_range': 0.0,
       'RegenHealth': 0, 'flags_extra': _FLAGS_EXTRA_NO_XP, 'AIName': 'NullCreatureAI', 'ScriptName': ''},
)
creature_model(NPC_ICE_BLOCK, display_id=DISPLAY_ICE_TOMB, scale=ICE_TOMB_SCALE)

water_301468 = creature_template(
    NPC_WATER, "Gahz'ranka's Tide",
    **{**KIT_HELPER, 'type': _TYPE_NOT_SPECIFIED, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_WATER, display_id=DISPLAY_INVISIBLE_STALKER)


# --- builders ---------------------------------------------------------------------------------------------------------

def _raw(desc: str, aura_desc: str = '', **more) -> dict:
    """His spells' common columns (rule 2): ignores caster modifiers, not redirected or reflected, no threat, cannot
    crit, ignores line of sight, instant, no cast log."""
    columns = dict(AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                   AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                   AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                   AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DEFENSE_MAGIC)
    columns.update(more)
    return kit_raw(desc, aura_desc, instant=True, **columns)


def _hit(spell_id: int, name: str, school: School, hundredths: int, desc: str, notes: str, *, icon: int,
         visual: int = 0, heroic_hundredths: int = 0):
    """A percent hit of his on one enemy (SCHOOL_DAMAGE), set at launch by spell_dungeon_refflat_damage (the tank row
    on the tank). Physical ignores armor (the percent is exact)."""
    more = {'SpellVisualID_1': visual} if visual else {}
    if heroic_hundredths:
        more['EffectMiscValueB_1'] = heroic_hundredths
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_ACTIVE_DEFENSE,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=_raw(desc, AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT
                                                            | ATTR3_IGNORE_CASTER_MODIFIERS, **more),
    )
    scripted_by(s, _REFFLAT_DAMAGE)
    if school == School.NORMAL:
        custom_attr(s, _CU_IGNORE_ARMOR)
    return s


def _frozen(spell_id: int, duration_ms: int, tick_hundredths: int, notes: str, aura_desc: str):
    """GZ3: stunned in the ice and a percent of the reference row a second (spell_dungeon_refflat_periodic), Magic.
    Mechanic none: a trinket or a stun break does not free the player (the dispel or the ice does)."""
    s = spell(
        id=spell_id, name='Frozen', school=School.FROST, dispel=_DISPEL_MAGIC, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_STUN_EXCLUDED),
                 Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                        base_points=tick_hundredths - 1, die_sides=1, amplitude=1000,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=_ICON_FROST_BREATH, notes=notes,
        raw_overrides=_raw('Frozen solid in the ice.', aura_desc, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )
    scripted_by(s, _REFFLAT_PERIODIC)
    return s


# --- GZ2 Drenched and GZ1 flooded ground ------------------------------------------------------------------------------

drenched_215970 = spell(
    id=SPELL_DRENCHED, name='Drenched', school=School.FROST, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=DRENCHED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_GEYSER,
    notes=f'{_D7}, GZ2: the state everything reads. Laid by the boss script every second a player stands in water (a '
          'flooded band, a puddle, the Deep) and by a geyser\'s hit; it lasts 8 s after the water (9 s, refreshed). It '
          'does nothing by itself: any of his cold on a Drenched player (Frost Breath, Cold Snap) freezes them (GZ3). '
          'No dispel (step out and wait). Icon only (VR GZ2). Leaving the instance drops it.',
    raw_overrides=kit_raw('Soaked through. His cold will freeze you solid.',
                          'Soaked through: Frost Breath or Cold Snap freezes you. Dry off out of the water.',
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

flooded_215971 = standing_in_it(
    SPELL_FLOODED,
    f'{_D7}, GZ1 / GZ5 / GZ9: flooded ground slows by 30% (the spec); laid every second while a player stands in water '
    'by the boss script, so it ends within 2 s of stepping out.',
    name='Flooded', slow_pct=FLOODED_SLOW_PCT, duration_ms=FLOODED_MS, desc='Wading through water.',
    aura_desc='Movement speed reduced by $s1%.', icon=_ICON_GEYSER,
)

# --- GZ3 Frozen -------------------------------------------------------------------------------------------------------

frozen_215972 = _frozen(
    SPELL_FROZEN, FROZEN_MS, FROZEN_TICK_HUNDREDTHS,
    f'{_D7}, GZ3 (normal): his cold on a Drenched player. Locked in ice for 10 s (stunned), 5% of the reference row a '
    'second. A Magic dispel frees them (the bots: an urgent dispel entry); so does the Ice Block (301467, 10,000) '
    'round them dying. Ruling 15: answerable, so past the 2 s rule.',
    'Frozen: stunned, taking $o2 Frost damage over $d. Dispel the Magic or break the ice.',
)

frozen_heroic_215973 = _frozen(
    SPELL_FROZEN_HEROIC, -1, FROZEN_HEROIC_TICK_HUNDREDTHS,
    f'{_D7}, GZ3 (heroic): no timer: the ice holds until a Magic dispel or until its block (15,000) dies; 10% of the '
    'reference row a second.',
    'Frozen: stunned, taking $s2 Frost damage a second until freed. Dispel the Magic or break the ice.',
)

# --- GZ4 Massive Geyser -----------------------------------------------------------------------------------------------

geyser_hit_215974 = resolve_copy(
    SPELL_GEYSER_HIT, 'Massive Geyser', School.FROST, 'A geyser erupts beneath you.',
    f'{_D7}, GZ4: every 20 s (0, 20, 40 into the cycle) a 5 yd circle under 1 per 5 random players on the shore '
    '(heroic 1 per 4), 2 s: 30% (heroic 50%) of the reference row, the tank row on a tank. The script then Drenches '
    'whoever it hit and throws them 20 yd toward the middle of the shore (always onto the shore, rule 19), and '
    'leaves a 5 yd puddle at the spot. A copy of the resolve spell (Frost); the stock geyser summoned a Hydrospawn, '
    'gone.',
    icon=_ICON_GEYSER,
)

geyser_look_215975 = self_visual(
    SPELL_GEYSER_LOOK, 'Massive Geyser', GZ_GEYSER,
    f'{_D7}, GZ4: the water column a look stalker (301468) casts at the geyser\'s spot as it lands (Massive Geyser '
    '22421\'s SV 6501). Look only.',
    icon=_ICON_GEYSER, school=School.FROST,
)

# --- GZ6 Cold Snap ----------------------------------------------------------------------------------------------------

cold_snap_bar_215976 = cast_bar(
    SPELL_COLD_SNAP_BAR, 'Cold Snap', COLD_SNAP_CAST_MS, 'Gahz\'ranka draws in the cold.',
    f'{_D7}, GZ6: at 40 s into every cycle, at high tide, the 3 s bar with the raid emote (group 2). Not interruptible '
    '(InterruptFlags 0, cast with the flag that skips the school lockout). At its end every Drenched player in the '
    'room is Frozen and every dry one takes 215977. SV 8782.',
    icon=_ICON_FROST_BREATH, visual=GZ_COLD_SNAP, school=School.FROST,
)

cold_snap_hit_215977 = _hit(
    SPELL_COLD_SNAP_HIT, 'Cold Snap', School.FROST, COLD_SNAP_HUNDREDTHS, 'The cold bites.',
    f'{_D7}, GZ6: a dry player at the Cold Snap\'s end: 15% (heroic 25%: EffectMiscValueB 2500) of the reference row, '
    'the tank row on the tank. A Drenched one is Frozen instead (no hit).',
    icon=_ICON_FROST_BREATH, heroic_hundredths=COLD_SNAP_HEROIC_HUNDREDTHS,
)

# --- GZ7 Frost Breath -------------------------------------------------------------------------------------------------

frost_breath_bar_215978 = cast_bar(
    SPELL_FROST_BREATH_BAR, 'Frost Breath', BREATH_CAST_MS, 'Gahz\'ranka breathes frost.',
    f'{_D7}, GZ7: at 10, 30 and 50 s into every cycle, on his tank: the 2 s bar facing the tank (Frost Breath 16099\'s '
    'SV 632: the breath from the mouth as it ends). The cone is a registry Frontal (30 yd, 60 degrees, tag 336) the '
    'tank is exempt from; the tank takes 215980. Not interruptible.',
    icon=_ICON_FROST_BREATH, visual=GZ_BREATH, school=School.FROST,
)

frost_breath_hit_215979 = resolve_copy(
    SPELL_FROST_BREATH_HIT, 'Frost Breath', School.FROST, 'Frost Breath washes over you.',
    f'{_D7}, GZ7: the cone in front of him (everyone but his tank): 40% (heroic 60%) of the reference row, the 50% '
    'slow (215981, its rider) and, on a Drenched player, Frozen (the script). A copy of the resolve spell (Frost); '
    'no mana burn (the stock 16099\'s is gone).',
    icon=_ICON_FROST_BREATH,
)

frost_breath_tank_215980 = _hit(
    SPELL_FROST_BREATH_TANK, 'Frost Breath', School.FROST, BREATH_HUNDREDTHS, 'Frost Breath washes over you.',
    f'{_D7}, GZ7: the Breath on his tank (the tank row): 40% (heroic 60%: EffectMiscValueB 6000), then the slow, '
    'Frostbite and, when Drenched, Frozen ("a tank standing in water is a frozen tank").',
    icon=_ICON_FROST_BREATH, heroic_hundredths=BREATH_HEROIC_HUNDREDTHS,
)

frost_breath_slow_215981 = standing_in_it(
    SPELL_FROST_BREATH_SLOW,
    f'{_D7}, GZ7: the Breath\'s 50% slow for 6 s (the cone\'s registry rider; the script lays it on the tank).',
    name='Frost Breath', slow_pct=BREATH_SLOW_PCT, duration_ms=BREATH_SLOW_MS, desc='Chilled by Frost Breath.',
    aura_desc='Movement speed reduced by $s1%.', icon=_ICON_FROST_BREATH,
)

frostbite_215982 = spell(
    id=SPELL_FROSTBITE, name='Frostbite', school=School.FROST, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=FROSTBITE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=FROSTBITE_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_FROST,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_TAKEN_EXCLUDED)],
    spell_icon_id=_ICON_FROST_BREATH,
    notes=f'{_D7}, GZ7: every Frost Breath leaves it on his tank: Frost damage taken +50% for 30 s, so the other tank '
          'takes him (the bots: a taunt swap entry at 1 stack). No dispel. SV 5939 (a frost State on the tank).',
    raw_overrides=kit_raw('Frost damage taken increased.', 'Frost damage taken increased by $s1%.', instant=True,
                          SpellVisualID_1=GZ_FROSTBITE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- GZ8 Slam ---------------------------------------------------------------------------------------------------------

slam_215983 = _hit(
    SPELL_SLAM, 'Gahz\'ranka Slam', School.NORMAL, SLAM_HUNDREDTHS, 'Gahz\'ranka slams the shore.',
    f'{_D7}, GZ8: at 5 and 30 s into every cycle (heroic 5 and 37): 20% (heroic 30%: EffectMiscValueB 3000) of the '
    'reference row to everyone in the fight, the tank row on the tank, physical with armor ignored; the script then '
    'pushes each 10 yd away from him (Unit::KnockbackFrom). No threat is lost (ruling 16: the stock spell\'s threat '
    'wipe is gone). Gahz\'ranka Slam 24326\'s SV 2377.',
    icon=_ICON_SLAM, visual=GZ_SLAM, heroic_hundredths=SLAM_HEROIC_HUNDREDTHS,
)

# --- GZ9 the Deep -----------------------------------------------------------------------------------------------------

riptide_215984 = _hit(
    SPELL_RIPTIDE, 'Riptide', School.FROST, RIPTIDE_HUNDREDTHS, 'The river\'s current drags at you.',
    f'{_D7}, GZ9: every second a player stands in the Deep (anywhere outside the 82 by 89 yd arena, or below its '
    'floor in the channel): 10% of the reference row (the tank row on the tank), Drenched and Flooded besides. After '
    '5 s out there the arena guard brings them back to him. SV 5939.',
    icon=_ICON_GEYSER, visual=GZ_RIPTIDE,
)

# --- the surfacing and GZ12 Undertow ----------------------------------------------------------------------------------

splash_215985 = self_visual(
    SPELL_SPLASH, 'Splash',
    GZ_LURE,
    f'{_D7}: he comes up at the bank\'s water edge (s7 #15 A) with Splash 24593\'s SV 7294, then leaps onto the bank '
    '(his home). Look only.',
    icon=_ICON_LURE, school=School.FROST,
)

undertow_215986 = spell(
    id=SPELL_UNDERTOW, name='Undertow', school=School.FROST, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_LURE,
    notes=f'{_D7}, GZ12 (heroic): at the ebb everyone standing in water is dragged 15 yd toward the lake, one jump '
          'to a point (DungeonKit::JumpTo, the Spell::EffectPullTowards arc); the Frozen stay in their ice (as for '
          'the Slam and the geysers; review fix R-W2-A m3). This is the look he casts on each (SV 7294). No effect.',
    raw_overrides=kit_raw('The undertow drags you toward the river.', instant=True, SpellVisualID_1=GZ_UNDERTOW,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- GZ13 the hard enrage ---------------------------------------------------------------------------------------------

hard_enrage_215987 = spell(
    id=SPELL_HARD_ENRAGE, name='Thrashing Frenzy', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=ENRAGE_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_DONE_EXCLUDED)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D7}, GZ13: the hard enrage at 6:30: +300% damage done, with the raid emote (group 6). His percent hits '
          'ignore caster modifiers, so it lands on his melee and Thrash. No dispel type (Purge cannot take it).',
    raw_overrides=kit_raw('Gahz\'ranka thrashes in a frenzy.', 'Damage done increased by $s1%.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# Kept as it is (rule 22: the spec keeps Thrash unchanged; on at the pull, as stock).
STOCK_THRASH = 3417
