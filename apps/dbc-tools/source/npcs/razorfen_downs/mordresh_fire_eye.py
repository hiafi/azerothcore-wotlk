"""
Razorfen Downs build D3, Mordresh Fire Eye (7357) (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md
s3.5 D3, s3.6; build spec docs/dungeons/razorfen-downs-rework.md S:464-600). WP-D3 owns this file: its spells sit in
221760-221819, its creatures in 301979-301981 (modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h;
MordreshLogic.h names the same ids; the texts are the core SQL rev rev_mordresh_fire_eye_razorfen_downs.sql).

- 7357 Mordresh Fire Eye: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): mage 37
  base 970 x 90.722 = 88,001; the stock DamageModifier, level and faction 152 stay. One creature_template_columns call
  per entry (never declare it twice). His heroic 150,000 (user 2026-12-13) is WP-H's override
  (source/world/dungeons/razorfen_downs.py).
- 301979 Faithful Skeleton: the flock's unlit skeleton. Stands still and never fights (its script); 1,000 health
  (warrior 37 base 1,336 x 0.749), level 37, undead, the Splinterbone look. KillCredit1 7343 (Den of Evil's
  Splinterbone Skeleton, s7 #40 A). No XP (a Rise every 30 s would otherwise be a farm).
- 301980 Flaming Skeleton: a lit skeleton. Fights the nearest player; 2,000 health (x 1.498), the black skeleton look
  with On Fire, Fire melee. KillCredit1 7343, no XP.
- 301981 the burst stalker: Bone Burst's look on a corpse (a helper nobody targets; no heroic template).

The two skeletons are combat adds: WP-H lists them in `extra=` (heroic 4,000 and 8,000 at level 60, s3.6); until it
mints their heroic entries the script sets the heroic health itself and _heroic_column adds nothing.

Spells. The Fireball bar is his one kickable cast (Fire); the Fire Nova bar is Physical and not interruptible, so no
lockout from a kick on the Fireball ever stops a Nova (rule 124). The hits are cast triggered by the script.

  221760  Fireball          MO1 the 2.5 s bar at the first marked player; kickable (InterruptFlags 15), Fire, SV 516
  221761  Fireball          MO1 the mark on each marked player (a clock, 3 s; the script takes it off as it lands)
  221762  Fireball          MO1 the marked player's own hit: 15% (heroic 25%) of the reference row (script base point)
  221763  Fireball          MO1 the 5 yd splash on everyone else (resolve copy, Fire): 30% (heroic 50%), Weakened
  221764  Fire Nova         MO2 the 2 s bar after his step (must land: InterruptFlags 0, Physical)
  221765  Fire Nova         MO2 the 10 yd nova on him (resolve copy, Fire, SV 963): 30% (heroic 50%), Weakened
  221766  Step Through Flame  MO2 his step to the cluster (look only, SV 263)
  221767  On Fire           a lit skeleton's lasting look (SV 4101)
  221768  Bone Burst        MO3 the 5 yd circle on a Flaming Skeleton's corpse (resolve copy, Fire): 30% (heroic 50%)
  221769  Bone Burst        MO3 the look on the burst's stalker (SV 94143, about 5 yd)
  221770  Rise, Brethren    MO4 a risen skeleton's look (SV 634)
  221771-221819 spare.

Mordresh's Fire Nova is his own copy: stock Fire Nova 12470 (and Fireball 12466) is never cast or edited (s7 #30).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FACTION_RAZORFEN,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TEXT_TYPE_EMOTE,
    TYPE_NOT_SPECIFIED,
    TYPE_UNDEAD,
    boss_binding,
    heroic_entry,
    kit_raw,
    resolve_copy,
    say,
    timer_aura,
    yell,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_SKELETON_1,
    DISPLAY_SKELETON_3,
    MO_BLINK,
    MO_BONE_BURST,
    MO_FIREBALL,
    MO_NOVA,
    MO_ON_FIRE,
    MO_RISE,
)

MORDRESH = 7357
FAITHFUL_SKELETON = 301979
FLAMING_SKELETON = 301980
BURST_STALKER = 301981
SPLINTERBONE = 7343                 # Den of Evil's count (s7 #40 A)

mordresh_fire_eye_7357 = creature_template_columns(MORDRESH, **boss_binding(MORDRESH))

_D3 = 'Razorfen Downs build WP-D3 (Mordresh Fire Eye)'
_SCRIPT_BP = ('Razorfen Downs Mordresh: a percent of reference health the script sets as the base point '
              '(DungeonKit::RefFlatOn, the tank row on the tank)')

# --- constants (MordreshLogic.h Tune; lib/test_razorfen_downs_mordresh_fire_eye.py pins each against the header) -----

LEVEL = 37
FIREBALL_CAST_MS = 2500             # kFireballCastMs
FIREBALL_MARK_MS = 3000             # the mark outlasts the bar by 0.5 s (kFireballClearMs); the script removes it
NOVA_CAST_MS = 2000                 # kNovaCastMs
CAST_RANGE = 100.0                  # the marked player may stand anywhere in the room

# creature_classlevelstats basehp0, warrior level 37 (RazorfenDownsRework.h kBaseHealthWarrior37): 1,336.
FAITHFUL_HEALTH_MODIFIER = 0.749    # 1,000.7 -> 1,001 (kFaithfulHealth normal 1,000)
FLAMING_HEALTH_MODIFIER = 1.498     # 2,001.3 -> 2,002 (kFlamingHealth normal 2,000)

# Stock icons (Spell.dbc SpellIconID of the named spell).
_ICON_FIREBALL = 185                # Fireball Volley 11988
_ICON_FIRE_NOVA = 33                # Fire Nova 11969
_ICON_IMMOLATE = 31                 # Immolate 20800

_DEFENSE_MAGIC = 1
_PREVENTION_SILENCE = 1
_INTERRUPT_FLAGS_KICKABLE = 15
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # the bars leave his swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map
_DAMAGE_SCHOOL_FIRE = 2

_FLOCK_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


# --- creatures -------------------------------------------------------------------------------------------------------

_FLOCK = {**KIT_CREATURE, 'faction': FACTION_RAZORFEN, 'type': TYPE_UNDEAD, 'minlevel': LEVEL, 'maxlevel': LEVEL,
          'unit_class': 1, 'rank': 0, 'unit_flags': 0, 'DamageModifier': 1.0, 'detection_range': 0.0, 'lootid': 0,
          'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'flags_extra': _FLOCK_FLAGS_EXTRA,
          'KillCredit1': SPLINTERBONE}

faithful_skeleton_301979 = creature_template(
    FAITHFUL_SKELETON, 'Faithful Skeleton',
    **{**_FLOCK, 'HealthModifier': FAITHFUL_HEALTH_MODIFIER, 'ScriptName': 'npc_rfd_faithful_skeleton_rework',
       **_heroic_column(FAITHFUL_SKELETON)},
)
creature_model(FAITHFUL_SKELETON, display_id=DISPLAY_SKELETON_1)

flaming_skeleton_301980 = creature_template(
    FLAMING_SKELETON, 'Flaming Skeleton',
    **{**_FLOCK, 'HealthModifier': FLAMING_HEALTH_MODIFIER, 'dmgschool': _DAMAGE_SCHOOL_FIRE,
       'ScriptName': 'npc_rfd_flaming_skeleton_rework', **_heroic_column(FLAMING_SKELETON)},
)
creature_model(FLAMING_SKELETON, display_id=DISPLAY_SKELETON_3)

burst_stalker_301981 = creature_template(
    BURST_STALKER, 'Bone Burst',
    **{**KIT_HELPER, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED,
       'ScriptName': ''},
)
creature_model(BURST_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- MO1 Fireball ----------------------------------------------------------------------------------------------------

fireball_221760 = spell(
    id=221760, name='Fireball', school=School.FIRE, dispel=0, mechanic=0, cast_time_ms=FIREBALL_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=CAST_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_FIREBALL,
    notes=f'{_D3}, MO1: every 8 s from 4 s: the 2.5 s bar at the first marked player (heroic two marks; the tank '
          'can be one, s7 #34 A). The bar itself does nothing: the marks carry the hit (221762) and the splash '
          '(221763), which the script lands as the bar ends. Cast for real (the bar shows), 100 yd, no line of '
          'sight needed, interruptible and silence-preventable (InterruptFlags 15, PreventionType silence; his '
          'immunity set 1977 holds no interrupt or silence): the descriptor\'s interrupt list, priority 1 normal (a '
          'reward), 2 heroic (expected). A kick takes the marks and splashes away. Fire: the Physical Nova bar never '
          'shares its lockout (rule 124). Leaves his swing timer alone. Fireball 12466\'s SV 516 (V MO_FIREBALL); '
          '12466 is never cast.',
    raw_overrides=kit_raw('Hurls a fiery ball at the marked.', InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=MO_FIREBALL,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT
                          | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

fireball_mark_221761 = timer_aura(
    221761, 'Fireball', FIREBALL_MARK_MS, 'Marked by Mordresh\'s Fireball.',
    'A Fireball is coming. Move away from the others and the skeletons.',
    f'{_D3}, MO1: the mark on each marked player for the bar (3 s: the bar\'s 2.5 s and a margin; the script takes it '
    'off as the Fireball lands or is kicked). The registry\'s carried 5 yd circle (tag 1101) follows the player until '
    'the bar ends. A clock only.',
    icon=_ICON_FIREBALL, school=School.FIRE,
)

fireball_hit_221762 = spell(
    id=221762, name='Fireball', school=School.FIRE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=CAST_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BP)],
    spell_icon_id=_ICON_FIREBALL,
    notes=f'{_D3}, MO1: the marked player\'s own hit as the bar lands: 15% (heroic 25%) of the reference row, the tank '
          'row on the tank (the script\'s base point). Unavoidable (the mark is the warning; the splash is what '
          'moving away saves). Cast triggered by the script; ignores caster modifiers, no crit. SV 516.',
    raw_overrides=kit_raw('Fire damage.', instant=True, InterruptFlags=0, PreventionType=0,
                          DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=MO_FIREBALL, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_CANT_CRIT | ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

splash_221763 = resolve_copy(
    221763, 'Fireball', School.FIRE, 'Splashed by a Fireball.',
    f'{_D3}, MO1: the 5 yd splash around each marked player on every other player inside as the bar lands: 30% '
    '(heroic 50%) of the reference row (the tank row on the tank) and 1 Weakened (tag 1101). It also lights every '
    'Faithful Skeleton within 5 yd (the script). Copy of the resolve spell 205001 (Fire).',
    icon=_ICON_FIREBALL,
)

# --- MO2 Fire Nova ---------------------------------------------------------------------------------------------------

nova_bar_221764 = spell(
    id=221764, name='Fire Nova', school=School.NORMAL, cast_time_ms=NOVA_CAST_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FIRE_NOVA,
    notes=f'{_D3}, MO2: every 20 s from 15 s: a sermon line, his step into the cluster with the most unlit skeletons, '
          'then this 2 s bar; the registry\'s 10 yd RunOut on him (221765, tag 1102) lands as it ends and lights every '
          'skeleton inside. Must land: not kickable (InterruptFlags 0) through the kit\'s BarLatch (rule 86). '
          'Physical, so a kick on the Fire Fireball never locks it out (rule 124). Leaves his swing timer alone. His '
          'own copy: stock Fire Nova 12470 is never cast or edited (s7 #30).',
    raw_overrides=kit_raw('Gathers flame to erupt in a nova.', InterruptFlags=0, PreventionType=0,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

nova_221765 = resolve_copy(
    221765, 'Fire Nova', School.FIRE, 'Burned by Mordresh\'s Fire Nova.',
    f'{_D3}, MO2: the 10 yd nova on him as the bar ends: 30% (heroic 50%) of the reference row (the tank row on the '
    'tank) and 1 Weakened on every player inside (tag 1102); every Faithful Skeleton inside becomes a Flaming '
    'one. Copy of the resolve spell 205001 (Fire). Fire Nova 12470\'s SV 963 (V MO_NOVA); 12470 itself is never '
    'cast (s7 #30).',
    icon=_ICON_FIRE_NOVA, visual=MO_NOVA,
)

step_221766 = self_visual(
    221766, 'Step Through Flame', MO_BLINK,
    f'{_D3}, MO2: his step to the cluster before a Nova (and back to the foot at the pull), cast at both ends. Blink '
    '1953\'s SV 263 (V MO_BLINK). Visual only.',
    school=School.FIRE,
)

on_fire_221767 = spell(
    id=221767, name='On Fire', school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_IMMOLATE,
    notes=f'{_D3}: a Flaming Skeleton\'s lasting look, cast on itself as it is summoned (a DUMMY aura, no handler). '
          'On Fire 36301\'s SV 4101 (V MO_ON_FIRE: Immolate_State_Base and an orange tint).',
    raw_overrides=kit_raw('Burning.', 'Burning.', instant=True, SpellVisualID_1=MO_ON_FIRE,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- MO3 Bone Burst --------------------------------------------------------------------------------------------------

burst_221768 = resolve_copy(
    221768, 'Bone Burst', School.FIRE, 'Burned by a bursting skeleton.',
    f'{_D3}, MO3: 2 s after a Flaming Skeleton dies, 5 yd on its corpse: 30% (heroic 50%) of the reference row (the '
    'tank row on the tank) and 1 Weakened (tag 1104). Heroic: it also lights every Faithful Skeleton inside, and a '
    'Flaming Skeleton burns out (dies, then bursts) 12 s after it is lit. Copy of the resolve spell 205001 (Fire).',
    icon=_ICON_FIRE_NOVA,
)

burst_look_221769 = self_visual(
    221769, 'Bone Burst', MO_BONE_BURST,
    f'{_D3}, MO3: the burst\'s look, cast by its stalker (301981) on itself on the corpse as the circle lands (V '
    'MO_BONE_BURST, SV 94143: SV 963\'s ring at 0.45, about 5 yd). Visual only.',
    icon=_ICON_FIRE_NOVA, school=School.FIRE,
)

# --- MO4 Rise, Brethren ----------------------------------------------------------------------------------------------

rise_221770 = self_visual(
    221770, 'Rise, Brethren', MO_RISE,
    f'{_D3}, MO4: every 30 s from 30 s, each risen Faithful Skeleton casts it on itself as it stands (his yell "Slay '
    'them, my brethren! For the Scourge!" goes with it). Raise Dead 17475\'s SV 634 (V MO_RISE). Visual only.',
)

# --- texts (hand SQL in rev_mordresh_fire_eye_razorfen_downs.sql, rendered by _common.creature_text_sql;
# MordreshLogic.h MordreshTexts names the groups). His stock groups 0-3 (three sermon says, the aggro yell) stay; the
# rev adds group 4 (the death line, N20: text approval) and the Flaming Skeleton's emote (type 16, the first of a batch
# only). ---------------------------------------------------------------------------------------------------------------

TEXT_COMMENT = 'Mordresh Fire Eye (Razorfen Downs build D3)'
TEXTS = [
    yell(4, 'The Scourge... will rise... again...'),
]
FLAMING_TEXT_COMMENT = 'Flaming Skeleton (Razorfen Downs build D3)'
FLAMING_TEXTS = [
    {**say(0, '%s catches fire!'), 'type': TEXT_TYPE_EMOTE},
]

# The stock lines the script uses (creature_text 7357, SELECT 2026-12-12; never rewritten by this WP).
STOCK_TEXTS = [
    say(0, 'We will enslave the quilboar!', sound=5819),
    say(1, 'We will spread across this barren land!', sound=5820),
    say(2, 'Soon, the Scourge will rule the world!', sound=5821),
    yell(3, 'Slay them, my brethren! For the Scourge!', sound=5822),
]
