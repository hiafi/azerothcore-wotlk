"""
Razorfen Kraul build D5, Earthcaller Halmgar (4842), the 30% rare, and his own Stone Rumbler and Earthbind Totem
(.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D5 digest, s3.6, s3.8, s3.9 row 6, s7 #12 A,
#17 A, #21 A and #33 A; build spec docs/dungeons/razorfen-kraul-rework.md "Earthcaller Halmgar (rare)", S:721-780).
WP-D5 owns this file: its spells sit in kSpellsHalmgar 220650-220669 and its creatures are 301889 and 301890 of
301870-301919 (modules/mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h); HalmgarLogic.h names the same ids at
the same offsets, pinned both sides by tests/razorfen_kraul_halmgar_test.cpp and lib/test_razorfen_kraul_halmgar.py.

- 4842 Earthcaller Halmgar: WP-S0's binding (boss_binding: boss_earthcaller_halmgar_rework, SmartAI off (the S0 rev
  drops the stock rows: the 70% despawn at init and the flee), the s3.6 normal HealthModifier 49.28 = 34,004 on the
  level 27 paladin base 690, immunity 1977 (stun immune), INSTANCE_BIND with both assist flags, detection 12),
  unchanged: the DamageModifier stays stock (7.5). Heroic 250,000 is WP-H's override. His 30% roll is the instance's
  (s7 #17 A, saved once per instance): his Reset() and respawn read it and send him away when it is absent; the C++
  never rolls.
- 301889 Stone Rumbler (s7 #12 A: its own entry, so the stock 4528 the Geomancers keep as a pet is untouched): the
  stock look (CDI 9589), an elemental, level 27, 12,000 health (HealthModifier 15.00 on the warrior base 800),
  DamageModifier 5.0 [placeholder, stock 4528 is 1.0 at level 21-23], boss immunity 1977 (its wind-up bar cannot be
  stunned away), no loot, no XP, never assists. One AI, npc_rfk_stone_rumbler_rework. Heroic: a level 60 copy with
  150,000 health is WP-H's (`extra=`); until it exists the script sets the heroic health itself.
- 301890 Earthbind Totem (s7 #12 A, #33 A: its own entry, the stock player totem 2630 untouched): the stock totem look
  (CDI 4588), a totem, level 27, 100 health (HealthModifier 0.125 on the warrior base 800), no melee, rooted and passive
  (one AI, npc_rfk_earthbind_totem_rework). Heroic 4,000 health is a script number until WP-H's copy exists.

Spells. The two hits are a percent of the reference row (the tank row on the tank) through the registry: resolve
copies of the resolve spell, so the damage is set per target by the registry's script and nothing here carries a
number. Weakened is the registry's own (rule 22). The slow is a short rider the script re-applies every 0.5 s to
everyone inside a totem's area (the kit's standing_in_it shape: snare, Dispel none), so it ends a moment after a
player steps out. Texts carry no number (rule 99).

  220650  Lightning Bolt     the 3 s bar at his victim (a copy of 9532: SV 173); not kickable, he has no interrupt list
  220651  Lightning Bolt     its hit: 5% (heroic 8%) of the tank row on the tank, the non-tank row on anyone else
  220652  Earthbind Totem    the totem set down (SV 12200, a dust poof), cast by the totem on itself
  220653  Earthbind          the totem's slow, normal: movement -50% for 1 s, refreshed every 0.5 s inside the area
  220654  Earthbind          the same, heroic: -70%
  220655  Ground Slam        the Rumbler's wind-up bar, normal: 3 s (SV 858, the shake); the registry circle
                             owns the hit
  220656  Ground Slam        heroic, the first slam: 4 s (s7 #21 A: the 70% walk-out is 3.8 s, a 3 s bar would not do)
  220657  Ground Slam        heroic, the second slam: a 2 s bar that starts when the first lands (slammed 2 s apart)
  220658  Ground Slam        the slam's hit: 40% (heroic 60%) and Weakened to everyone in the 8 yd circle (Physical)
  220659  Summon Earth Rumbler  the Rumbler called up (SV 1643), cast by Halmgar on himself; the summon is the script's
  220660  Ground Slam        the impact on the totem's spot (SV 94051, Wailing Caverns' Ground Slam copy), by the totem
  220661  Earthbind          the slow area's pulse (SV 145), by the totem on itself every 3 s
  220662-220669 spare.

Visual ids are WP-V's (._visuals) except the stock Lightning Bolt look 173 (see _SV_LIGHTNING_BOLT).
"""

from lib.dsl import Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    TARGET_UNIT_TARGET_ENEMY,
    standing_in_it,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR4_NO_CAST_LOG,
    FACTION_QUILBOAR,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    IMMUNITY_RFK_BOSS,
    KIT_CREATURE,
    aura_text,
    boss_binding,
    cast_bar,
    heroic_entry,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    DISPLAY_RUMBLER,
    DISPLAY_TOTEM,
    HA_RESUMMON,
    HA_SLAM,
    HA_SLOW,
    HA_TOTEM_LAND,
    HA_TREMOR,
)

EARTHCALLER_HALMGAR = 4842
STONE_RUMBLER = 301889
EARTHBIND_TOTEM = 301890

_D5 = 'Razorfen Kraul build WP-D5 (Earthcaller Halmgar)'

# The spell ids (HalmgarLogic.h HalmgarSpells: kSpellSlice.first + n). lib/test_razorfen_kraul_halmgar.py pins them.
LIGHTNING_BOLT = 220650
LIGHTNING_BOLT_HIT = 220651
TOTEM_LAND = 220652
SLOW = 220653
SLOW_HEROIC = 220654
SLAM_WINDUP = 220655
SLAM_WINDUP_HEROIC = 220656
SLAM_WINDUP_SECOND = 220657
GROUND_SLAM_HIT = 220658
SUMMON_RUMBLER = 220659
SLAM_LOOK = 220660
SLOW_LOOK = 220661
HALMGAR_SPELLS = (220650, 220669)       # RazorfenKraulRework.h kSpellsHalmgar

# HalmgarLogic.h Tune (lib/test_razorfen_kraul_halmgar.py reads each back from the header).
BOLT_CAST_MS = 3000                     # kBoltCastMs
WINDUP_NORMAL_MS = 3000                 # kWindupMs.normal
WINDUP_HEROIC_MS = 4000                 # kWindupMs.heroic (s7 #21 A)
WINDUP_SECOND_MS = 2000                 # kSlamApartMs
SLOW_NORMAL_PCT = 50                    # kSlowPct.normal
SLOW_HEROIC_PCT = 70                    # kSlowPct.heroic
SLOW_RIDER_MS = 1000                    # kSlowRiderMs
BOLT_RANGE_YD = 40.0

# Level 27: the normal bodies of the two adds against creature_classlevelstats basehp0 (warrior 800, SELECT
# 2026-12-10): 800 x 15.00 = 12,000 and 800 x 0.125 = 100 (RazorfenKraulRework.h Health::kStoneRumbler,
# kEarthbindTotem).
LEVEL = 27
RUMBLER_HEALTH_MODIFIER = 15.0
TOTEM_HEALTH_MODIFIER = 0.125
RUMBLER_DAMAGE_MODIFIER = 5.0           # placeholder (a level 27 warrior base of 12.62 gives about 63 a swing)

TYPE_ELEMENTAL = 4                      # the stock Stone Rumbler 4528's type
TYPE_TOTEM = 11                         # the stock Earthbind Totem 2630's type

# Stock Lightning Bolt 9532's SpellVisual (the same id Wailing Caverns' LS_BOLT wires). WP-V's table has no HA_ row for
# the bolt; the report asks for an HA_BOLT = 173 there.
_SV_LIGHTNING_BOLT = 173
_ICON_LIGHTNING_BOLT = 62               # Lightning Bolt 9532 (stock Spell.dbc, read by the WC build)

_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished cast leaves his swing timer alone

# --- the creatures ---------------------------------------------------------------------------------------------------

earthcaller_halmgar_4842 = creature_template_columns(EARTHCALLER_HALMGAR, **boss_binding(EARTHCALLER_HALMGAR))


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic numbers itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


_ADD = {
    **KIT_CREATURE, 'faction': FACTION_QUILBOAR, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'unit_class': 1,
    'unit_flags': 0, 'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0,
    'maxgold': 0, 'AIName': '',
    'flags_extra': FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
}

stone_rumbler_301889 = creature_template(
    STONE_RUMBLER, 'Stone Rumbler',
    **{**_ADD, 'type': TYPE_ELEMENTAL, 'rank': 1, 'HealthModifier': RUMBLER_HEALTH_MODIFIER,
       'DamageModifier': RUMBLER_DAMAGE_MODIFIER, 'CreatureImmunitiesId': IMMUNITY_RFK_BOSS,
       'ScriptName': 'npc_rfk_stone_rumbler_rework', **_heroic_column(STONE_RUMBLER)},
)
creature_model(STONE_RUMBLER, display_id=DISPLAY_RUMBLER)

earthbind_totem_301890 = creature_template(
    EARTHBIND_TOTEM, 'Earthbind Totem',
    **{**_ADD, 'type': TYPE_TOTEM, 'rank': 0, 'HealthModifier': TOTEM_HEALTH_MODIFIER, 'DamageModifier': 0.0,
       'ScriptName': 'npc_rfk_earthbind_totem_rework', **_heroic_column(EARTHBIND_TOTEM)},
)
creature_model(EARTHBIND_TOTEM, display_id=DISPLAY_TOTEM)

# --- Lightning Bolt (stock, kept) ------------------------------------------------------------------------------------

lightning_bolt_220650 = spell(
    id=LIGHTNING_BOLT, name='Lightning Bolt', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=BOLT_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=BOLT_RANGE_YD, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_LIGHTNING_BOLT,
    notes=f'{_D5}: a copy of 9532 (rule 84): a 3 s bar at his victim, every 3 to 3.5 s from a cast\'s start. Not '
          'kickable (InterruptFlags 0, PreventionType 0: the spec has no interrupt list for him), so it must land; '
          'DefenseType 0; his swing timer is left alone. No effect of its own: landed, the script hits the target '
          'through the registry with 220651. Stock look SV 173.',
    raw_overrides=kit_raw('Hurls a bolt of lightning at an enemy.', InterruptFlags=0, PreventionType=0, DefenseType=0,
                          SpellVisualID_1=_SV_LIGHTNING_BOLT,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

lightning_bolt_hit_220651 = resolve_copy(
    LIGHTNING_BOLT_HIT, 'Lightning Bolt', School.NATURE, 'A bolt of lightning strikes you.',
    f'{_D5}: the landed bolt: 5% (heroic 8%, s7 #33 A "heroic fillers 8% of the tank row"; the normal value is this '
    'WP\'s placeholder) of the tank row on the tank, the non-tank row on anyone else, no Weakened (tag 804). A copy of '
    'the resolve spell (Nature).',
    icon=_ICON_LIGHTNING_BOLT)

# --- the Earthbind Totem and its slow --------------------------------------------------------------------------------

totem_land_220652 = self_visual(
    TOTEM_LAND, 'Earthbind Totem', HA_TOTEM_LAND,
    f'{_D5}: the totem set down at a random player\'s feet (V HA_TOTEM_LAND, SV 12200: a dust poof), cast by the totem '
    'on itself, triggered. Visual only.',
    school=School.NATURE)

slow_220653 = standing_in_it(
    SLOW,
    f'{_D5}: the Earthbind Totem\'s slow, normal: movement -50% (BasePoints -51 + DieSides 1) for 1 s, re-applied by '
    'the script every 0.5 s to every player inside the totem\'s 8 yd area (the kit\'s PuddleField tick), so it ends a '
    'moment after a player steps out. Snare, Dispel none (designer question 6: the spec has no dispel list for him), '
    'caster Halmgar. At half speed the edge of the 8 yd circle is just reachable from the middle inside the 3 s '
    'wind-up '
    '(2.3 s).',
    name='Earthbind', slow_pct=SLOW_NORMAL_PCT, duration_ms=SLOW_RIDER_MS,
    desc=aura_text('A totem binds your feet to the earth.'), aura_desc=aura_text('Slowed by an earthbind totem.'))

slow_heroic_220654 = standing_in_it(
    SLOW_HEROIC,
    f'{_D5}: the same slow on heroic: movement -70% (BasePoints -71 + DieSides 1). The walk out of the 8 yd circle '
    'from '
    'the middle takes 3.8 s: the heroic wind-up is 4 s (s7 #21 A) so the edge stays just reachable.',
    name='Earthbind', slow_pct=SLOW_HEROIC_PCT, duration_ms=SLOW_RIDER_MS,
    desc=aura_text('A totem binds your feet to the earth.'), aura_desc=aura_text('Slowed by an earthbind totem.'))

slow_look_220661 = self_visual(
    SLOW_LOOK, 'Earthbind', HA_SLOW,
    f'{_D5}: the slow area\'s pulse (V HA_SLOW, SV 145), cast by the totem on itself every 3 s while it stands. Visual '
    'only; the area itself is the registry\'s yellow lingering marker (tag 803).',
    school=School.NATURE)

# --- Ground Slam -----------------------------------------------------------------------------------------------------

slam_windup_220655 = cast_bar(
    SLAM_WINDUP, 'Ground Slam', WINDUP_NORMAL_MS, 'The Stone Rumbler raises its fists.',
    f'{_D5}: the Rumbler\'s wind-up bar, normal: 3 s (rule 81 teaching tier: a 3 s warning allows up to 50%, the slam '
    'is 40%). It turns to the totem and casts on itself; not interruptible (InterruptFlags 0, PreventionType 0), no '
    'effect of its own: the registry Circle (8 yd on the totem, tag 802, 220658) owns the hit. '
    'The shake is V HA_TREMOR '
    '(SV 858).',
    visual=HA_TREMOR)

slam_windup_heroic_220656 = cast_bar(
    SLAM_WINDUP_HEROIC, 'Ground Slam', WINDUP_HEROIC_MS, 'The Stone Rumbler raises its fists.',
    f'{_D5}: the heroic wind-up of the first slam: 4 s (s7 #21 A: walking out of the 8 yd circle at the 70% slow takes '
    '3.8 s, a 3 s bar would leave it unreachable). Same shape as 220655.',
    visual=HA_TREMOR)

slam_windup_second_220657 = cast_bar(
    SLAM_WINDUP_SECOND, 'Ground Slam', WINDUP_SECOND_MS, 'The Stone Rumbler raises its fists again.',
    f'{_D5}: heroic, the second totem\'s slam: a 2 s bar that starts when the first slam lands, so the two slams are 2 '
    's apart (S:746). Same shape as 220655.',
    visual=HA_TREMOR)

ground_slam_hit_220658 = resolve_copy(
    GROUND_SLAM_HIT, 'Ground Slam', School.NORMAL, 'Caught in the ground slam.',
    f'{_D5}: the slam\'s hit on every player inside the 8 yd circle on the totem, the tank included (its own row): 40% '
    '(heroic 60%) of the reference row plus Weakened. A copy of the resolve spell (Physical).')

slam_look_220660 = self_visual(
    SLAM_LOOK, 'Ground Slam', HA_SLAM,
    f'{_D5}: the impact on the totem\'s spot (V HA_SLAM, SV 94051: Wailing Caverns\' Ground Slam copy, a ring 6.9 yd '
    'under the 8 yd circle; the alternate is SV 8083), cast by the totem on itself as the slam lands. A killed totem '
    'plays none. Visual only.',
    school=School.NORMAL)

# --- the Rumbler called up -------------------------------------------------------------------------------------------

summon_rumbler_220659 = self_visual(
    SUMMON_RUMBLER, 'Summon Earth Rumbler', HA_RESUMMON,
    f'{_D5}: the look of the Rumbler called up (V HA_RESUMMON, SV 1643), cast by Halmgar on himself, triggered, out of '
    'combat and again 5 s after the Rumbler\'s death. The summon itself is the script\'s (SummonCreature 301889): a '
    'copy of 8270\'s effect would need a summon properties row of its own.',
    school=School.NATURE)
