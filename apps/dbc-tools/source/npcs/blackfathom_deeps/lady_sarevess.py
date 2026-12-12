"""
Blackfathom Deeps build D3, Lady Sarevess (4831), normal and heroic
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D3 digest, s3.6, s3.9 row 4, s10;
build spec docs/dungeons/blackfathom-deeps-rework.md "Lady Sarevess", S:472-606). WP-D3 owns this file: its spells sit
in 221120-221179, its creatures in 301930-301933 (modules/mod-dungeon-bosses src/BlackfathomDeeps/
BlackfathomDeepsRework.h); LadySarevessLogic.h names the same ids at the same offsets
(lib/test_blackfathom_deeps_lady_sarevess.py pins both sides).

- 4831 Lady Sarevess: WP-S0's binding (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): paladin 23 base
  533 x 82.56 = 44,005; the stock DamageModifier 1.7 and faction 128 stay. Heroic 205,000 is WP-H's. The S0 rev moves
  her spawn (guid 26129) to the island. One creature_template_columns call per entry (never declare it twice).
- 301930 Lightning Rod: a Cold Arrow standing where it landed (V's naga trident CDI 90730 at ROD_SCALE). A helper
  nobody targets (KIT_HELPER: not selectable, not attackable, no XP); summoned by her, shattered at the strike.
- 301931 Tornado (heroic): an invisible stalker carrying the Dire Maul water tornado State look (SV 94000) as a lasting
  aura; she walks it about the floor and owns its touch (a registry circle). A helper (KIT_HELPER).
- 301932-301933 spare. Neither helper gets a heroic template (handoff s3.2: helpers nobody targets get none).

Spells. The burst, the lines and the touch are resolve copies the registry fires; the own arrow hit and the thunder are
script hits (an exact amount: RefFlatOn with her as the owner). Every damage spell ignores caster modifiers (rule 2).
Nothing is kickable (the Forked Lightning bar must land, InterruptFlags 0).

  221120  Cold Arrow            SA1 the 3 s mark on each target (a timer debuff)
  221121  Cold Arrow            SA1 the marked player's own hit, 10% / 15% (script hit, Frost; Frost Arrow's bolt)
  221122  Cold Arrow            SA1 the 8 yd burst on anyone else, 20% / 40% and Weakened (resolve copy, Frost)
  221123  Chilled               SA1 the burst's rider: 50% slow, Magic, 6 s (normal)
  221124  Chilled               SA1 heroic: until dispelled
  221125  Forked Lightning      SA2 the 3 s bar (8435's look, must land)
  221126  Forked Lightning      SA2 a line's hit at the strike, 45% / 80% and Weakened (resolve copy, Nature)
  221127  Thunder               SA2 the strike's thunder to everyone, 8% / 10% (script hit, Nature)
  221128  Struck                SA2 the line hit's rider: a hidden 1 s lockout (one line hit a strike)
  221129  Lightning Rod         SA2 a rod shatters at the strike (look on the rod)
  221130  Tornado               SA3 the tornado's lasting look on its stalker (SV 94000)
  221131  Tornado               SA3 the touch, 40% and Weakened (resolve copy, Nature)
  221132  Tornado               SA3 the touch's rider: a 1.5 s knock up and a hidden 2 s lockout
  221133-221179 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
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
    ICON_SLOW,
    MECHANIC_SNARE,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
    timer_aura,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_SAREVESS_ROD,
    ROD_SCALE,
    SA_CHILLED,
    SA_FORKED,
    SA_FROST_ARROW,
    SA_TORNADO,
)

_D3 = 'Blackfathom Deeps build WP-D3 (Lady Sarevess)'

# --- ids (LadySarevessLogic.h: the same names at the same offsets) ----------------------------------------------------

LADY_SAREVESS = 4831
NPC_SA_ROD = 301930
NPC_SA_TORNADO = 301931

SPELL_SA_MARK = 221120
SPELL_SA_ARROW = 221121
SPELL_SA_BURST = 221122
SPELL_SA_CHILLED = 221123
SPELL_SA_CHILLED_H = 221124
SPELL_SA_FORK_CAST = 221125
SPELL_SA_FORK_LINE = 221126
SPELL_SA_THUNDER = 221127
SPELL_SA_STRUCK = 221128
SPELL_SA_ROD_SHATTER = 221129
SPELL_SA_TORNADO_LOOK = 221130
SPELL_SA_TORNADO_HIT = 221131
SPELL_SA_TORNADO_TOSS = 221132
SPELLS_USED = 13

# --- numbers (LadySarevessLogic.h Tune; the test pins them) -----------------------------------------------------------

MARK_MS = 3000                      # Tune::kMarkMs
CAST_MS = 3000                      # Tune::kCastMs
CHILLED_MS = 6000                   # Tune::kChilledMs
CHILLED_SLOW_PCT = 50               # Tune::kChilledSlowPct
STRUCK_MS = 1000                    # Tune::kStruckMs
TOSS_LOCK_MS = 2000                 # Tune::kTossLockMs
TOSS_SPEED_Z = 15                   # Tune::kTossSpeedZ: KNOCK_BACK's vertical speed is the value / 10
HELPER_LEVEL = 23                   # her normal level (the helpers deal nothing: the registry hits are hers)

# --- texts (creature_text 4831; LadySarevessLogic.h LadySarevessTexts). Groups 0 and 1 are the stock yells, kept
# (S:495); the hand rev rev_lady_sarevess_blackfathom_deeps.sql carries
# creature_text_sql(LADY_SAREVESS, TEXTS, TEXT_COMMENT) verbatim (the DT test checks it).

TEXTS = [
    boss_emote(2, '%s calls the storm down through her arrows!'),
]
TEXT_COMMENT = 'Lady Sarevess - Forked Lightning (Blackfathom Deeps build D3)'

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_DISPEL_MAGIC = 1
_DMG_CLASS_MAGIC = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # the bar every 20 s leaves her swing timer alone

_SCRIPT_EXACT = (f'{_D3}: an exact amount from the script (CastCustomSpell base point 0, DungeonKit::RefFlatOn with '
                 'her as the owner)')

_ICON = 1


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(*, spell_id: int, name: str, school: School, desc: str, notes: str, visual: int = 0):
    """A hit whose amount the script sets (the Aggem / Dire Maul _script_hit pattern): single target, no threat,
    always hits, cannot crit, ignores the caster's modifiers and line of sight."""
    raw = kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                  AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DMG_CLASS_MAGIC)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=_ICON, notes=notes, raw_overrides=raw,
    )


def _chilled(spell_id: int, heroic: bool):
    which = 'heroic' if heroic else 'normal'
    return spell(
        id=spell_id, name='Chilled', school=School.FROST, dispel=_DISPEL_MAGIC, mechanic=MECHANIC_SNARE,
        attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=-1 if heroic else CHILLED_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                        base_points=-(CHILLED_SLOW_PCT + 1), mechanic=MECHANIC_SNARE,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=ICON_SLOW,
        notes=f'{_D3}, SA1 ({which}): the Cold Arrow burst\'s rider (the registry casts it on every player the 8 yd '
              'burst hits, the marked player never: a Spread spares its carrier). Movement slowed 50% (base -51 + 1 '
              'die side). Magic: her dispel list holds it (rewarded on normal, priority 1; expected on heroic, '
              'priority 2). ' + ('Heroic: never fades by itself; cleared at every end of the pull. ' if heroic
                                 else 'Normal: 6 s. ')
              + 'V SA_CHILLED (SV 675, Chilled 6136\'s look) [unverified in game]. Dropped on a map change.',
        raw_overrides=kit_raw('Chilled by a cold arrow, slowing movement.',
                              aura_text('Movement slowed.'), CastingTimeIndex=1, SpellVisualID_1=SA_CHILLED,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _hidden_lockout(spell_id: int, name: str, duration_ms: int, notes: str, extra_effects: list | None = None):
    """A hidden DUMMY aura on the hit player (DO_NOT_DISPLAY | DO_NOT_LOG): a registry Eligible.excludeAuras key, no
    effect of its own. `extra_effects` go before it (the knock up)."""
    effects = list(extra_effects or []) + [
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
               implicit_target_a=TARGET_UNIT_TARGET_ANY)]
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=effects, spell_icon_id=_ICON, notes=notes,
        raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _helper() -> dict:
    return {**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1,
            'type': TYPE_NOT_SPECIFIED, 'ScriptName': ''}


# --- the units --------------------------------------------------------------------------------------------------------

lady_sarevess_4831 = creature_template_columns(LADY_SAREVESS, **boss_binding(LADY_SAREVESS))

lightning_rod_301930 = creature_template(NPC_SA_ROD, 'Lightning Rod', **_helper())
creature_model(NPC_SA_ROD, display_id=DISPLAY_SAREVESS_ROD, scale=ROD_SCALE)
tornado_301931 = creature_template(NPC_SA_TORNADO, 'Tornado', **_helper())
creature_model(NPC_SA_TORNADO, display_id=DISPLAY_INVISIBLE_STALKER)

# --- SA1 Cold Arrows --------------------------------------------------------------------------------------------------

mark_221120 = timer_aura(
    SPELL_SA_MARK, 'Cold Arrow', MARK_MS, 'Marked for a cold arrow.',
    aura_text('A cold arrow is coming. Move away from allies.'),
    f'{_D3}, SA1: the 3 s mark on 3 (heroic 5) random players, the tank included, 3 s into each 20 s cycle. The '
    'registry\'s 8 yd Spread (tag 940) lands with it; then the own hit (221121) and a Lightning Rod (301930) at their '
    'feet. A timer only (no effect); cleared at every end of the pull.',
    school=School.FROST,
)

arrow_221121 = _script_hit(
    spell_id=SPELL_SA_ARROW, name='Cold Arrow', school=School.FROST, desc='Struck by a cold arrow.',
    notes=f'{_D3}, SA1: the marked player\'s own hit as the arrow lands: 10% (heroic 15%) of the reference row (the '
          'tank row on the tank), not avoidable, no Weakened (Build spec). V SA_FROST_ARROW (SV 13, Frost Arrow '
          '29502\'s bolt) [unverified in game].',
    visual=SA_FROST_ARROW,
)

burst_221122 = resolve_copy(
    SPELL_SA_BURST, 'Cold Arrow', School.FROST, 'Caught in a cold arrow\'s burst.',
    f'{_D3}, SA1: the registry Spread\'s hit (tag 940): anyone else within 8 yd of a marked player when the arrows '
    'land takes 20% (heroic 40%) of the reference row, Chilled (221123 / 221124) and Weakened. A copy of the '
    'mod-boss-mechanics resolve spell (Frost).',
)

chilled_221123 = _chilled(SPELL_SA_CHILLED, heroic=False)
chilled_heroic_221124 = _chilled(SPELL_SA_CHILLED_H, heroic=True)

# --- SA2 Forked Lightning ---------------------------------------------------------------------------------------------

fork_bar_221125 = spell(
    id=SPELL_SA_FORK_CAST, name='Forked Lightning', school=School.NATURE, cast_time_ms=CAST_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON,
    notes=f'{_D3}, SA2: the 3 s bar 10 s into each 20 s cycle, with boss emote 2; the registry\'s lines (221126) are '
          'drawn for the whole cast and strike as it ends, with the thunder (221127). Keeps the stock name and the '
          'look of Forked Lightning 8435 (V SA_FORKED, SV 944), never the stock row. Must land: not kickable '
          '(InterruptFlags 0; "No interrupt", S:525) through the kit\'s BarLatch (rule 86). Leaves her swing timer '
          'alone.',
    raw_overrides=kit_raw('Calls lightning down through the standing arrows.', InterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=SA_FORKED, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

fork_line_221126 = resolve_copy(
    SPELL_SA_FORK_LINE, 'Forked Lightning', School.NATURE, 'Struck by forked lightning.',
    f'{_D3}, SA2: a 3 yd line\'s hit at the strike: 45% (heroic 80%) of the reference row and Weakened. Normal: her '
    'to the nearest rod, then that rod to each other rod (tag 942); heroic: her to the nearest rod and every rod and '
    'tornado to every other (943; 944 with a tornado end, live length). One line hit a strike: the rider 221128 and '
    'Eligible.excludeAuras. A copy of the mod-boss-mechanics resolve spell (Nature). V SA_FORKED (SV 944) on the hit '
    '[unverified in game].',
    visual=SA_FORKED,
)

thunder_221127 = _script_hit(
    spell_id=SPELL_SA_THUNDER, name='Thunder', school=School.NATURE, desc='The thunder of her forked lightning.',
    notes=f'{_D3}, SA2: at every strike, 8% (heroic 10%) of the reference row to every player in the fight (the tank '
          'row on the tank). Not avoidable, no Weakened.',
)

struck_221128 = _hidden_lockout(
    SPELL_SA_STRUCK, 'Struck', STRUCK_MS,
    f'{_D3}, SA2: the line hit\'s rider, a hidden 1 s DUMMY. Every line excludes a player bearing it '
    '(Eligible.excludeAuras), so a player takes one line hit a strike (designer question 2) [unverified in game: it '
    'relies on the rider landing before the next line of the same strike is judged]. Cleared at every end of the '
    'pull.',
)

rod_shatter_221129 = self_visual(
    SPELL_SA_ROD_SHATTER, 'Lightning Rod', SA_FORKED,
    f'{_D3}, SA2: a rod shatters at the strike (the bolt\'s impact on the rod itself, V SA_FORKED, SV 944); the rod '
    'despawns 0.6 s later. Visual only [unverified in game].',
    school=School.NATURE,
)

# --- SA3 heroic Tornado -----------------------------------------------------------------------------------------------

tornado_look_221130 = spell(
    id=SPELL_SA_TORNADO_LOOK, name='Tornado', school=School.NATURE, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON,
    notes=f'{_D3}, SA3: the tornado\'s look, a lasting DUMMY aura its stalker (301931) casts on itself as it appears: '
          'V SA_TORNADO (SV 94000, the Dire Maul water tornado State; the Hydrospawn Waterspout 217314 precedent) '
          '[unverified in game: on a moving stalker].',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=SA_TORNADO, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

tornado_hit_221131 = resolve_copy(
    SPELL_SA_TORNADO_HIT, 'Tornado', School.NATURE, 'Caught in a tornado.',
    f'{_D3}, SA3: a tornado\'s touch (a 4 yd registry circle on the stalker, every 0.5 s, tag 945): 40% of the '
    'reference row, the knock up (221132) and Weakened. A player is touched again only after the 2 s lockout. A copy '
    'of the mod-boss-mechanics resolve spell (Nature).',
)

tornado_toss_221132 = _hidden_lockout(
    SPELL_SA_TORNADO_TOSS, 'Tornado', TOSS_LOCK_MS,
    f'{_D3}, SA3: the touch\'s rider: a straight knock up (KNOCK_BACK, horizontal 0, vertical {TOSS_SPEED_Z} yd/s: '
    'about 1.5 s in the air) and a hidden 2 s DUMMY the tornado circles exclude (Eligible.excludeAuras), so one '
    'touch is not a hit every tick [unverified in game].',
    extra_effects=[Effect(type=EffectType.KNOCK_BACK, base_points=TOSS_SPEED_Z * 10 - 1, die_sides=1,
                          misc_value=0, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)
