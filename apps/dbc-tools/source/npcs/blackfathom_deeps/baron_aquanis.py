"""
Blackfathom Deeps build D1, Baron Aquanis (12876)
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D1, s3.6, s3.9 row 1, s7 #11, #16, #26,
#27; build spec docs/dungeons/blackfathom-deeps-rework.md "Baron Aquanis", S:117-301). WP-D1 owns this file: its spells
sit in 221000-221059, its creatures in 301922-301925 (the rock stalkers) (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h); BaronAquanisLogic.h names the same ids at the same offsets.

- 12876 Baron Aquanis: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): level 23
  elite (stock 24 rare elite), paladin 23 base 533 x 67.55 = 36,005; DamageModifier 1.7 (stock 7.5, about 52 DPS on
  the tank from a rooted 2 s swing; D1 Q5, user ruling 2026-12-11, HANDOFF s10 "Boss-wave tuning"; the npcs test
  exempts him from the stock-melee pin); the stock faction 91 stays.
  His spawn (guid 3019580) is the S0 rev's. One creature_template_columns call per entry (never declare it twice).
  His model row: display 110 at V's BARON_SCALE 5 (s7 #26 A), so he spawns at his size; the script sets his combat
  reach to 15 after it (Creature::SetObjectScale rewrites the reach) and keeps him rooted with gravity off. The hover
  needs a creature_template_movement row (Flight 1, Rooted 1; Creature::UpdateMovementFlags turns gravity back on
  without one): hand SQL in the D1 rev with his texts (rev_baron_aquanis_blackfathom_deeps.sql).
- 301922 Baron's Rock: the invisible stalker the script puts on each rock; it carries the flooded rock's look (the
  water disc display and the flood wave) and the calm rock's bubble.

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's resolve
copies take it from the reference-health provider, the script hits from the script (CastCustomSpell base point 0,
DungeonKit::RefFlatOn); nothing here carries a damage number. Weakened is the registry's own stack (rule 22).

  221000  Swell               the hit on a marked rock: resolve copy (Frost), Geyser 37427's burst (V BA_SWELL_BURST)
  221001  Flooded Rock        the flooded rock's look on its stalker (V BA_SWELL, the flood wave State)
  221002  Surge               the 6 s bar: Physical, not kickable (it must land; never Frost, rule 26)
  221003  Surge               the hit on every rock but the calm one: resolve copy (Frost), the wave (V BA_SURGE)
  221004  Calm Water          the calm rock's look on its stalker (V BA_CALM, the water bubble)
  221005  Frostbolt           the 3 s bar at a player: Frost, kickable (InterruptFlags 15, silence prevention)
  221006  Frostbolt           its landing: an exact script hit (Frost)
  221007  Frostbolt           the 50% slow, 4 s (Magic; the dispel)
  221008  Frostbolt           heroic: the 50% slow until dispelled (Magic)
  221009  Spat Back           the fling's splash, cast by the flung body on itself (V BA_SPAT)
  221010  Waterlogged         heroic: a stack per fling, for the fight, no cap by design (counter 255)
  221011  Waterlogged         heroic: the stacks' surcharge on a Swell or Surge hit, an exact script hit (Frost)
  221012-221059 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game). The registry draws the rocks: the
Swell's red box, the flood's yellow box, the Surge's red boxes and the calm rock's blue box.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    MECHANIC_SNARE,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ANY,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    BA_CALM,
    BA_CHILLED,
    BA_FROSTBOLT,
    BA_SPAT,
    BA_SPAT_BUBBLE,
    BA_SURGE,
    BA_SWELL,
    BA_SWELL_BURST,
    BARON_SCALE,
    DISPLAY_BARON,
    DISPLAY_INVISIBLE_STALKER,
)

BARON_AQUANIS = 12876

# D1 Q5 (user 2026-12-11): melee DamageModifier 1.7, not the stock 7.5.
BARON_DAMAGE_MODIFIER = 1.7
baron_aquanis_12876 = creature_template_columns(
    BARON_AQUANIS, **boss_binding(BARON_AQUANIS, damage_modifier=BARON_DAMAGE_MODIFIER))
creature_model(BARON_AQUANIS, display_id=DISPLAY_BARON, scale=BARON_SCALE, idx=0)

_D1 = 'Blackfathom Deeps build WP-D1 (Baron Aquanis)'

# The spell ids (BaronAquanisLogic.h BaronAquanisSpells: kSpellSlice.first + n).
SWELL_HIT = 221000
FLOOD_LOOK = 221001
SURGE_BAR = 221002
SURGE_HIT = 221003
CALM_LOOK = 221004
FROSTBOLT = 221005
FROSTBOLT_HIT = 221006
FROSTBOLT_SLOW = 221007
FROSTBOLT_SLOW_HEROIC = 221008
SPAT_BACK = 221009
WATERLOGGED = 221010
WATERLOGGED_HIT = 221011

NPC_ROCK_STALKER = 301922

# BaronAquanisLogic.h Tune: kSurgeBarMs, kFrostboltCastMs, kSlowPct, kSlowMs, kWaterloggedCeiling.
SURGE_BAR_MS = 6000
FROSTBOLT_CAST_MS = 3000
SLOW_PCT = 50
SLOW_MS = 4000
WATERLOGGED_CEILING = 255
HELPER_LEVEL = 23

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished cast leaves his swing timer alone
_INTERRUPT_FLAGS_ALL = 15                           # movement, pushback, interrupt, abort on damage: kickable
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_DISPEL_MAGIC = 1

_SCRIPT_EXACT = f'{_D1}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-11).
_ICON_FROSTBOLT = 188               # Frostbolt 15043
_ICON_TIDAL_WAVE = 187              # Tidal Wave 37730 (Swell)
_ICON_CRASHING_WAVE = 2356          # Crashing Wave 40100 (Surge; its icon only, never its green look)
_ICON_WATER_BUBBLE = 2255           # Water Bubble 35929 (the calm rock)
_ICON_WATERY_GRAVE = 545            # Watery Grave 37850 (Waterlogged)
_ICON_WATER_SPOUT = 94              # Water Spout 35499 (Spat Back)
_ICON_CHILLED = 181                 # Chilled 6136 (the slow)

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- texts (rule 99; the spec's Text table): hand SQL in the D1 rev, rendered by _common.creature_text_sql (the D1
# DT test pins the rev to it). BaronAquanisLogic.h BaronAquanisTexts names the groups. The stock line (group 0, "%s
# emerges to protect the Fathom Stone!", the spawn emote the spec removes) is replaced by the aggro yell. ------------

TEXT_COMMENT = 'Baron Aquanis (Blackfathom Deeps build D1)'
TEXTS = [
    yell(0, 'The deeps are closed to you.'),                                        # aggro
    boss_emote(1, '%s raises the pool over the rock beneath you!'),                 # Swell
    yell(2, 'Drown, all of you!'),                                                  # Surge
    boss_emote(3, '%s gathers the whole pool into one wave. Reach the calm rock!'),  # Surge
    yell(4, 'The water... remembers...'),                                           # death
]


# --- helpers ----------------------------------------------------------------------------------------------------------


def _bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, icon: int, visual: int = 0,
         target: int, range_yd: float, kickable: bool = False):
    """A named cast bar with no effect of its own (the script lands the mechanic at its end, DungeonKit::BarLatch).
    The must-land bar: InterruptFlags 0 and PreventionType 0 (neither a kick nor a silence stops it). The kickable one
    (Frostbolt): InterruptFlags 15 and the silence prevention. DefenseType 0: no melee haste shortens it."""
    raw = kit_raw(desc, InterruptFlags=_INTERRUPT_FLAGS_ALL if kickable else 0,
                  PreventionType=_PREVENTION_SILENCE if kickable else 0, DefenseType=0, **_RAW_BAR)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank) with the resolve attribute set: no active defense, no redirection or reflection,
    no threat, cannot crit, always hits, ignores line of sight and caster modifiers."""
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


def _look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A lasting look on a stalker (a DUMMY aura it casts on itself, until the script removes it): its State visual is
    the look. Not shown, not logged, no immunities."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _slow(spell_id: int, duration_ms: int, notes: str):
    """Frostbolt's slow: movement -50% (BasePoints -(pct + 1) + DieSides 1), a Magic debuff (the healers' dispel),
    the snare mechanic, cast by him on the bolt's target."""
    aura_desc = aura_text('Movement slowed. Too slow to clear a gap.')
    return spell(
        id=spell_id, name='Frostbolt', school=School.FROST, dispel=_DISPEL_MAGIC, mechanic=MECHANIC_SNARE,
        attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                        base_points=-(SLOW_PCT + 1), die_sides=1, mechanic=MECHANIC_SNARE,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=_ICON_CHILLED, notes=notes,
        raw_overrides=kit_raw('Slows the target.', aura_desc, instant=True, SpellVisualID_1=BA_CHILLED,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- the rock stalker -------------------------------------------------------------------------------------------------

_HELPER_COLUMNS = {**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1,
                   'type': TYPE_NOT_SPECIFIED}

baron_rock_301922 = creature_template(NPC_ROCK_STALKER, "Baron's Rock", **_HELPER_COLUMNS)
creature_model(NPC_ROCK_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Swell and the flood ----------------------------------------------------------------------------------------------

swell_hit_221000 = resolve_copy(
    SWELL_HIT, 'Swell', School.FROST, 'The pool rises over the rock.',
    f'{_D1}: the registry Zone on a marked rock (BM-B1\'s island box, tags 900-902) after its 3 s warning: 30% '
    '(heroic 60%) of the reference row, the tank row on the tank, and Weakened (the registry); the script then washes '
    'the player into the water. Heroic: each Waterlogged stack adds 50% (221011). Frost. Geyser 37427\'s burst (V '
    'BA_SWELL_BURST, SV 8773). Copy of the resolve spell.',
    icon=_ICON_TIDAL_WAVE, visual=BA_SWELL_BURST,
)

flood_look_221001 = _look(
    FLOOD_LOOK, 'Flooded Rock', BA_SWELL,
    f'{_D1}: a flooded rock\'s look on its stalker while the flood holds (10 s; heroic until the next Swell lands): '
    'the flood wave State (V BA_SWELL, SV 94110, the Ascension wave at 0.7); the stalker also shows the water disc '
    '(V DISPLAY_ROCK_FLOOD_DISC) scaled to the rock. The registry\'s yellow box (tag 907) is the wash-off.',
    icon=_ICON_TIDAL_WAVE,
)

# --- Surge ------------------------------------------------------------------------------------------------------------

surge_bar_221002 = _bar(
    SURGE_BAR, 'Surge', School.NORMAL, SURGE_BAR_MS, 'Gathers the whole pool into one wave.',
    f'{_D1}: every third slot (38 s, then every 45 s; heroic on the shrinking slots) the yell, the emote and this 6 s '
    'bar; the registry Stack on the calm rock (tag 903, blue) and the Zones on the other rocks (tag 906) resolve as it '
    'ends. Physical and must land (InterruptFlags 0, PreventionType 0; bots priority 0): never Frost, so a kick on '
    'Frostbolt never locks it (rule 26).',
    icon=_ICON_CRASHING_WAVE, target=TARGET_UNIT_CASTER, range_yd=RANGE_SELF,
)

surge_hit_221003 = resolve_copy(
    SURGE_HIT, 'Surge', School.FROST, 'Caught by the wave.',
    f'{_D1}: the Surge\'s hit on every rock but the calm one: 50% (heroic 150%) of the reference row, the tank row on '
    'the tank, no Weakened (the larger hit is its own penalty); the script washes the player off. Heroic: each '
    'Waterlogged stack adds 50% (221011). Frost. The blue wave missile (V BA_SURGE, SV 94111). Copy of the resolve '
    'spell.',
    icon=_ICON_CRASHING_WAVE, visual=BA_SURGE,
)

calm_look_221004 = _look(
    CALM_LOOK, 'Calm Water', BA_CALM,
    f'{_D1}: the calm rock\'s garnish on its stalker for the Surge bar: the water bubble (V BA_CALM, SV 94114); the '
    'registry\'s blue Stack box is the marker.',
    icon=_ICON_WATER_BUBBLE,
)

# --- Frostbolt --------------------------------------------------------------------------------------------------------

frostbolt_221005 = _bar(
    FROSTBOLT, 'Frostbolt', School.FROST, FROSTBOLT_CAST_MS, 'Hurls a bolt of frost at an enemy.',
    f'{_D1}: the stock Frostbolt 15043\'s copy (rule 84). A 3 s bar at a random player, the tank included: on normal '
    'one after each Swell or Surge lands, on heroic every 12 s; also his filler at his victim while nobody stands in '
    'his reach. His one kickable cast: Frost, InterruptFlags 15, silence prevention (bots priority 1, heroic 2). The '
    'stock look (V BA_FROSTBOLT, SV 13).',
    icon=_ICON_FROSTBOLT, visual=BA_FROSTBOLT, target=TARGET_UNIT_TARGET_ENEMY, range_yd=100.0, kickable=True,
)

frostbolt_hit_221006 = _script_hit(
    FROSTBOLT_HIT, 'Frostbolt', School.FROST, 'Struck by a bolt of frost.',
    f'{_D1}: the bolt\'s landing on its target: 25% (heroic 40%) of the reference row, the tank row on the tank. Exact '
    'amount from the script.', icon=_ICON_FROSTBOLT,
)

frostbolt_slow_221007 = _slow(
    FROSTBOLT_SLOW, SLOW_MS,
    f'{_D1}: the bolt\'s slow, 4 s: half speed, so a jump falls short of every gap (the slowed bot\'s hop is refused, '
    'BM-B1). Magic: the dispel is the reward (bots priority 1). Chilled 6136\'s tint (V BA_CHILLED, SV 675).',
)

frostbolt_slow_heroic_221008 = _slow(
    FROSTBOLT_SLOW_HEROIC, -1,
    f'{_D1}, heroic: the bolt\'s slow until dispelled (bots priority 2, urgent): a missed dispel leaves a player who '
    'cannot hop. Removed at the fight\'s end. Chilled 6136\'s tint (V BA_CHILLED, SV 675).',
)

# --- Spat Back and Waterlogged ----------------------------------------------------------------------------------------

spat_back_221009 = self_visual(
    SPAT_BACK, 'Spat Back', BA_SPAT,
    f'{_D1}: a body under the pool\'s surface for 1.5 s is flung (MoveJump) onto the nearest dry spot of a rock that '
    'is neither flooded nor about to be hit; the flung body casts this on itself: the Water Spout splash (V BA_SPAT, '
    'SV 94112). Triggered, visual only.',
    icon=_ICON_WATER_SPOUT, school=School.FROST,
)

waterlogged_221010 = spell(
    id=WATERLOGGED, name='Waterlogged', school=School.FROST, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_WATERY_GRAVE,
    notes=f'{_D1}, heroic: a stack for every fling (a missed jump included), for the fight, no cap by design: each '
          'stack is 50% more Swell and Surge damage (the script\'s surcharge, 221011; 60, 90, 120% for a Swell). '
          'CumulativeAura 255 is the counter and the technical ceiling (logged when reached). Not dispellable; '
          'removed at the fight\'s end and on leaving the map. The water bubble State (V BA_SPAT_BUBBLE, SV 94113).',
    raw_overrides=kit_raw(aura_text('Soaked through. Swell and Surge hit harder.'),
                          aura_text('Soaked through. Swell and Surge hit harder.'), instant=True,
                          CumulativeAura=WATERLOGGED_CEILING, SpellVisualID_1=BA_SPAT_BUBBLE,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

waterlogged_hit_221011 = _script_hit(
    WATERLOGGED_HIT, 'Waterlogged', School.FROST, 'The soaked body takes the wave harder.',
    f'{_D1}, heroic: on a Swell or Surge hit, the Waterlogged stacks\' share on top of the registry\'s hit: the base '
    'percent x 0.5 x stacks of the reference row (the tank row on the tank). Exact amount from the script.',
    icon=_ICON_WATERY_GRAVE,
)
