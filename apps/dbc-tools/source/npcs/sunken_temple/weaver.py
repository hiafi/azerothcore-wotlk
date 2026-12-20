"""
Sunken Temple build D2, Weaver (5720) (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D2,
s3.6; build spec docs/dungeons/sunken-temple-rework.md). WP-D2 owns this file: its spells sit in 223680-223759, its
creatures in 302130-302134 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h). The C++ names the same
ids at the same offsets (WeaverLogic.h); lib/test_sunk_weaver.py checks both.

- 5720 Weaver: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity -325 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 50 base 2,215 x 126.411 =
  280,001; the stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never
  declare it twice): a WP adds its columns to this call. The S0 rev moves her spawn 239021 to the ring (kWeaverSpot,
  phase 1, no formation); the D2 rev (rev_weaver_sunken_temple.sql) drops her stock SmartAI rows (Wing Flap 12882,
  Acid Breath 12884, the phase flip and its condition, the call for help) and adds her texts.
- 302130 Acid Pool: a pool's look (kit helper, the invisible stalker wearing the goo State 223686 for its life).
- 302131 Fate Stalker: the beams' caster (kit helper, the invisible stalker): the thread kept on one bound player, the
  Lance from her spot to its target and from the target to the partner.

Spells (223680-223693):
  223680  Bound Fates     the debuff on both bound players (16 s, the script removes it as the thread ends)
  223681  Fate Thread     the thread: the Fate Stalker's channel at the partner (SV 7859)
  223682  Acid Spit       the 2 s bar (not kickable)
  223683  Acid Spit       the registry Spreads' hit (resolve copy, Nature): 40% (heroic 50%) + Weakened
  223684  Acid Spit       the carrier's 15% (script base point, Nature)
  223685  Acid Pool       the pools' tick (resolve copy, Nature): 5% a second
  223686  Acid Pool       a pool's lasting look on its helper (SV 90343)
  223687  Dream Lance     the 3 s bar (not kickable)
  223688  Dream Lance     the beam: a Fate Stalker's channel (SV 94211)
  223689  Dream Lance     a share of the Lance (script base point, Nature)
  223690  Lanced          5 s: the next Lance's share is x6 (script clock; the aura is the look)
  223691  Wing Buffet     the 2 s bar (not kickable; SV 94210)
  223692  Wing Buffet     the registry Spreads' hit (resolve copy, Nature): 40% (heroic 50%) + Weakened + the throw
  223693  Wing Buffet     the carrier's 15% (script base point, Nature; SV 94210)

Visual ids are VISUALS-REPORT's picks, imported from ._visuals (WV_*; the stalker is the shared invisible stalker).
"""

from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    yell,
)
from ._visuals import DISPLAY_INVISIBLE_STALKER, WV_BEAM, WV_LANCE, WV_SPIT_STATE, WV_WING_BUFFET

_D2 = 'Sunken Temple build WP-D2 (Weaver)'

WEAVER = 5720
NPC_ACID_POOL = 302130
NPC_FATE_STALKER = 302131

SPELL_BOUND_FATES = 223680
SPELL_FATE_THREAD = 223681
SPELL_SPIT_BAR = 223682
SPELL_SPIT = 223683
SPELL_SPIT_SPLASH = 223684
SPELL_SPIT_POOL = 223685
SPELL_SPIT_POOL_LOOK = 223686
SPELL_LANCE_BAR = 223687
SPELL_LANCE_BEAM = 223688
SPELL_LANCE = 223689
SPELL_LANCED = 223690
SPELL_BUFFET_BAR = 223691
SPELL_BUFFET = 223692
SPELL_BUFFET_SPLASH = 223693
SPELLS_USED = 14

# The C++ Tune (WeaverLogic.h); the DT test reads both.
THREAD_MS = 15000                   # Tune::kThreadMs
BOUND_AURA_MS = THREAD_MS + 1000    # Tune::kBoundAuraMs
SPIT_CAST_MS = 2000                 # Tune::kSpitCastMs
LANCE_CAST_MS = 3000                # Tune::kLanceCastMs
BUFFET_CAST_MS = 2000               # Tune::kBuffetCastMs
LANCED_MS = 5000                    # Tune::kLancedMs

LEVEL = 50
FACTION_WEAVER = 50                 # her stock faction (SELECT 2026-12-19); kit_helper sets 14 on the helpers

TEXTS = [
    yell(0, 'Hold still. I am not finished with you.'),
    boss_emote(1, '%s draws a Dream Lance. Share it with one other, and only once!'),
    yell(2, 'One thread, pulled twice.'),
    yell(3, 'The cloth... unravels...'),
]
TEXT_COMMENT = 'Weaver (Sunken Temple build D2)'

_ATTR1_IS_CHANNELED = 0x00000004            # SPELL_ATTR1_IS_CHANNELED (the beams)
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCRIPT_BASE_POINT = f'{_D2}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_HIT_RAW = {k: v for k, v in RESOLVE_RAW.items() if k != 'CastingTimeIndex'}

# Stock icons (stock Spell.dbc): Green Beam 31628 icon 96; Acid Breath 12884 icon 636; Nature's Fury 62589 icon 3059;
# Wing Buffet 18500 icon 1618.
_ICON_THREAD = 96
_ICON_ACID = 636
_ICON_LANCE = 3059
_ICON_BUFFET = 1618


def _helper() -> dict:
    return {**kit_helper(kit_creature(faction=FACTION_WEAVER, type=TYPE_NOT_SPECIFIED)), 'minlevel': LEVEL,
            'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'ScriptName': ''}


def _beam(spell_id: int, name: str, visual: int, duration_ms: int, icon: int, notes: str):
    """A look-only channel (DUMMY aura on the far end) a Fate Stalker casts (triggered) at a player."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_DO_NOT_DISPLAY,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                              SpellVisualID_1=visual, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _script_hit(spell_id: int, name: str, desc: str, icon: int, notes: str, *, visual: int = 0):
    """A hit of exactly the amount the script computes (CastCustomSpell base point 0), Nature."""
    raw = kit_raw(desc, **_SCRIPT_HIT_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BASE_POINT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _debuff(spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, icon: int, notes: str):
    """A DUMMY debuff the script reads by its own clock: lands through immunities, not dispellable, gone on a map
    change."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_text(aura_desc), CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- the units --------------------------------------------------------------------------------------------------------

weaver_5720 = creature_template_columns(WEAVER, **boss_binding(WEAVER))

acid_pool_302130 = creature_template(NPC_ACID_POOL, 'Acid Pool', **_helper())
creature_model(NPC_ACID_POOL, display_id=DISPLAY_INVISIBLE_STALKER)

fate_stalker_302131 = creature_template(NPC_FATE_STALKER, 'Fate Stalker', **_helper())
creature_model(NPC_FATE_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Bound Fates ------------------------------------------------------------------------------------------------------

bound_fates_223680 = _debuff(
    SPELL_BOUND_FATES, 'Bound Fates', BOUND_AURA_MS, 'Two fates are bound together.',
    'Bound to another. Her spells land on you, then on them.', _ICON_THREAD,
    f'{_D2}: the debuff on both bound players (Weaver casts it, triggered, at the pull and every 15 s on one pair; '
    'heroic two pairs). It outlasts the 15 s thread by 1 s and the script removes it as the next thread binds, at '
    'her death, wipe or evade (tag 1435, live-only). Look and label only: the script keeps the pairs.',
)

fate_thread_223681 = _beam(
    SPELL_FATE_THREAD, 'Fate Thread', WV_BEAM, THREAD_MS + 500, _ICON_THREAD,
    f'{_D2}: the thread between a bound pair: the Fate Stalker 302131 kept on one of them (a snap past 1 yd, 250 ms '
    'poll) channels at the other for the thread\'s 15 s. V WV_BEAM = Green Beam 31628\'s SV 7859 (the thin green '
    'thread). Look only.',
)

# --- Acid Spit --------------------------------------------------------------------------------------------------------

spit_bar_223682 = cast_bar(
    SPELL_SPIT_BAR, 'Acid Spit', SPIT_CAST_MS, 'Spits acid on a bound player, then on the other.',
    f'{_D2}: the 2 s bar (the kit BarLatch, tag 1437 live-only). The two 5 yd Spreads (tag 1430) are registered as it '
    'starts: the target\'s lands as the bar ends, the partner\'s 2 s later. Not interruptible (her immunity -325; the '
    'circles are the warning). No cast look (no V pick for Acid Breath 12884; rule 4: none rather than a guess).',
    icon=_ICON_ACID, school=School.NATURE,
)

spit_223683 = resolve_copy(
    SPELL_SPIT, 'Acid Spit', School.NATURE, 'Acid splashes everyone beside the target.',
    f'{_D2}: the registry Spreads\' hit (5 yd around each carrier, tag 1430): 40% (heroic 50%) of the reference row '
    'and Weakened on everyone else inside, the tank row on the tank. A copy of the mod-boss-mechanics resolve spell '
    '(Nature).',
    icon=_ICON_ACID,
)

spit_splash_223684 = _script_hit(
    SPELL_SPIT_SPLASH, 'Acid Spit', 'Acid splashes the target.', _ICON_ACID,
    f'{_D2}: the carrier\'s own 15% of the reference row as each Spit lands (unavoidable, no Weakened), cast '
    '(triggered) by Weaver with the base point the script computes (RefFlatOn: the tank row on the tank). Nature.',
)

spit_pool_223685 = resolve_copy(
    SPELL_SPIT_POOL, 'Acid Pool', School.NATURE, 'A pool of acid burns everyone inside.',
    f'{_D2}: the pools\' tick: one ZoneSet for every pool (rule 154; tag 1431), a 4 yd circle where each Spit\'s '
    'carrier stood, 5% of the reference row a second, the tank row on the tank, no Weakened. Normal pools last 45 s; '
    'heroic pools last the fight (a ceiling of 40, the oldest goes). A copy of the mod-boss-mechanics resolve spell '
    '(Nature).',
    icon=_ICON_ACID,
)

spit_pool_look_223686 = spell(
    id=SPELL_SPIT_POOL_LOOK, name='Acid Pool', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ACID,
    notes=f'{_D2}: a pool\'s lasting look: the Acid Pool helper 302130 casts it on itself as it spawns and wears it '
          'until it despawns (45 s, heroic the fight or the ceiling). V WV_SPIT_STATE = SV 90343, the shipped 8 yd '
          'green goo State (a 4 yd radius). Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=WV_SPIT_STATE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Dream Lance ------------------------------------------------------------------------------------------------------

lance_bar_223687 = cast_bar(
    SPELL_LANCE_BAR, 'Dream Lance', LANCE_CAST_MS, 'Draws a Dream Lance on a bound player, then on the other.',
    f'{_D2}: the 3 s bar with the boss emote (tag 1438 live-only). The two count-1 helper Soaks (5 yd, tag 1432; '
    'heroic echo 1434) are registered as it starts: the target\'s lands as the bar ends, the partner\'s 2 s later. '
    'Not interruptible (her immunity -325). Heroic: the bar of both pairs\' cast when one of them is a Lance.',
    icon=_ICON_LANCE, school=School.NATURE,
)

lance_beam_223688 = _beam(
    SPELL_LANCE_BEAM, 'Dream Lance', WV_LANCE, LANCE_CAST_MS + 500, _ICON_LANCE,
    f'{_D2}: the Lance\'s beam: a Fate Stalker at her spot channels at the target through the 3 s bar; at the first '
    'landing one at the target channels at the partner through the echo\'s 2 s. V WV_LANCE = SV 94211 (V\'s copy of '
    'SV 8940, a thick green beam). Look only.',
)

lance_223689 = _script_hit(
    SPELL_LANCE, 'Dream Lance', 'The Dream Lance strikes everyone sharing it.', _ICON_LANCE,
    f'{_D2}: a share of the Lance: 50% of the reference row split among everyone within 5 yd of its anchor (the '
    'anchor included; alone 50%, heroic 75%), x6 on a Lanced player, cast (triggered) by Weaver with the base point '
    'the script computes (RefFlatOn). Nature. Done right: 25% each; a helper who shares both 25% then 150%.',
)

lanced_223690 = _debuff(
    SPELL_LANCED, 'Lanced', LANCED_MS, 'Struck by a Dream Lance.',
    'Struck by a Dream Lance. The next one hurts far more.', _ICON_LANCE,
    f'{_D2}: on everyone a Lance hit, 5 s (tag 1436 live-only): the next Lance\'s share is x6 (the script\'s own '
    'clock; the aura is the look and the Soaks\' excludeAuras, so a bot never helps twice). Not dispellable.',
)

# --- Wing Buffet ------------------------------------------------------------------------------------------------------

buffet_bar_223691 = cast_bar(
    SPELL_BUFFET_BAR, 'Wing Buffet', BUFFET_CAST_MS, 'Beats her wings at a bound player, then at the other.',
    f'{_D2}: the 2 s bar (tag 1439 live-only). The two 8 yd Spreads (tag 1433) are registered as it starts: the '
    'target\'s lands as the bar ends, the partner\'s 2 s later. Not interruptible (her immunity -325). V '
    'WV_WING_BUFFET = SV 94210 (Wing Buffet without its healing ring) as the precast.',
    icon=_ICON_BUFFET, visual=WV_WING_BUFFET, school=School.NATURE,
)

buffet_223692 = resolve_copy(
    SPELL_BUFFET, 'Wing Buffet', School.NATURE, 'A gust hurls everyone beside the target away.',
    f'{_D2}: the registry Spreads\' hit (8 yd around each carrier, tag 1433): 40% (heroic 50%) of the reference row '
    'and Weakened on everyone else inside, the tank row on the tank; the script then throws each of them 15 yd '
    'straight away from that carrier (S0 ThrowFrom, cut short of a wall). Nature (a gust, not armor). A copy of the '
    'mod-boss-mechanics resolve spell.',
    icon=_ICON_BUFFET,
)

buffet_splash_223693 = _script_hit(
    SPELL_BUFFET_SPLASH, 'Wing Buffet', 'A gust strikes the target.', _ICON_BUFFET,
    f'{_D2}: the carrier\'s own 15% of the reference row as each Buffet lands (unavoidable, no Weakened, not '
    'thrown), cast (triggered) by Weaver with the base point the script computes (RefFlatOn). Nature. V '
    'WV_WING_BUFFET = SV 94210.',
    visual=WV_WING_BUFFET,
)
