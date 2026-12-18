"""
Stormwind Stockade build WP-D5: Hamhock (1717) (.agents/plans/stormwind-stockade-build/
stormwind-stockade-build.HANDOFF.md s3.5 D5 digest, the kick table, s3.6, s3.9 row 6, s7 #19 A, #22 A, #28 A; build spec
docs/dungeons/stormwind-stockade-rework.md "Hamhock", HH1-HH6, rulings 26-28). WP-D5 owns this file: its spells sit in
kSpellsHamhock 216810-216869 of modules/mod-dungeon-bosses src/Stockade/StockadeRework.h (HamhockLogic.h names the same
ids and holds every number); his texts are the core SQL rev rev_hamhock_stormwind_stockade.sql.

- 1717 Hamhock: boss_hamhock_rework (S0's binding, boss_columns: SmartAI off, the s3.6 normal HealthModifier 72.13 =
  44,000, the stun immunity set 1972, INSTANCE_BIND with both assist flags, detection 12; the DamageModifier stays
  stock). Heroic 312,500 is WP-H's override.
- 301525 Dead Inmate: the thrown body prop (HH2; heroic dead inmates, and the normal dead guard's body wearing the
  guard's look). A passive helper nobody targets (KIT_HELPER), the stock inmate looks; it lies in the dead stand state
  (set by the script) and goes 1.5 s after it lands. No script, no heroic template (a prop).

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry sets each target's
number from the reference row, the tank row on the tank); every damage spell ignores the caster's modifiers (rule 2).
Kick table: Hamhock has no kickable cast; Chain Lightning, the scoop and the Crush have InterruptFlags 0 (a bot's kick
does nothing). Static, Winded and Blood on the Stone cannot be dispelled (rule 27); Bloodlust is Magic (a purge reward).

  216810  Guard Toss            HH1 the 1.5 s scoop bar (Physical, InterruptFlags 0)
  216811  Guard Toss            HH1 the catcher's hit: resolve copy, Physical
  216812  Dropped Guard         HH1 an empty circle, everyone: resolve copy, Physical
  216813  Caught                HH1 the catch's dust on the guard (SV 12200)
  216814  Stone Slam            a guard, a body or the Crush hitting the stone (SV 8083)
  216815  Dropped Guard         HH1 the dropped guard's blood burst (SV 121, on him only)
  216816  Winded                HH1 heroic: the catcher cannot catch for 20 s (SV 84)
  216817  Thrown Body           HH2 a body's red circle: resolve copy, Physical
  216818  Blood on the Stone    HH1 group failure: +15% attack speed a stack, 3 stacks
  216819  Chain Lightning       HH3 the 2 s cast at a player (Nature, InterruptFlags 0, SV 36)
  216820  Chain Lightning       HH3 the target's hit: resolve copy, Nature
  216821  Chain Lightning       HH3 each jump's hit: resolve copy, Nature
  216822  Chain Lightning       HH3 the jump beam, struck player to the next (SV 36, look only)
  216823  Static                HH3 heroic: the stacks on a player (SV 6944)
  216824  Crush                 HH4 the 2 s bar (Physical, InterruptFlags 0, SV 11023)
  216825  Crush                 HH4 the 5 yd circle: resolve copy, Physical
  216826  Bloodlust             HH5 his own copy: +30% attack speed, 20 s, Magic (SV 6682)
  216827  Guard Toss            PT1 (user 2026-12-18): his charge to a guard before the scoop (Charge 100's SV 867)
  216828-216869 spare.

Looks (V, s3.10): SV 1506 (Boulder) is never wired; the landing is SV 8083 (+ SV 121 on a dropped guard only).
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
    ATTR3_NOT_A_PROC,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    HEALTH_MODIFIER,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_HUMANOID,
    boss_columns,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    DISPLAY_INMATES,
    HH_BLOOD_STONE,
    HH_BLOODLUST,
    HH_CHARGE,
    HH_CRUSH,
    HH_LAND_HARD,
    HH_LAND_HARD_BLOOD,
    HH_LAND_SOFT,
    HH_LIGHTNING,
    HH_STATIC,
    HH_WINDED,
)

_D5 = 'Stormwind Stockade build WP-D5 (Hamhock)'

# --- constants (HamhockLogic.h; lib/test_stormwind_stockade_hamhock.py pins each against the header) ------------------

HAMHOCK = 1717
DEAD_INMATE = 301525                # StockadeRework.h NPC_DEAD_INMATE
SCOOP_MS = 1500                     # Tune::kScoopMs
CHAIN_CAST_MS = 2000                # Tune::kChainCastMs
CRUSH_CAST_MS = 2000                # Tune::kCrushCastMs
WINDED_MS = 20000                   # Tune::kWindedMs
LUST_MS = 20000                     # Tune::kLustMs
LUST_HASTE_PCT = 30                 # Tune::kLustHastePct
BLOOD_STONE_PCT = 15                # Tune::kBloodStonePctPerStack
BLOOD_STONE_CAP = 3                 # Tune::kBloodStoneCap
STACK_LIMIT = 255                   # Tune::kAuraStackLimit (the client's counter)

_DISPEL_MAGIC = 1
_DEFENSE_MAGIC = 1
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # SharedDefines.h: a bar leaves his swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock DBC 2026-12-06)
_ICON_CHAIN_LIGHTNING = 165         # Chain Lightning 421
_ICON_BLOODLUST = 38                # Bloodlust 6742
_ICON_CRUSH = 2678                  # Crush 50234
_ICON_BOULDER = 2305                # Boulder 9483
_ICON_DAZED = 15                    # Dazed 1604
_ICON_LIGHTNING_SHIELD = 19         # Lightning Shield 324
_ICON_FRENZY = 95                   # Frenzy 8269
_ICON_CHARGE = 457                  # Charge 100

_RAW_HIT_ATTRS = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

hamhock_1717 = creature_template_columns(HAMHOCK, **boss_columns('boss_hamhock_rework', HEALTH_MODIFIER[HAMHOCK]))

dead_inmate_301525 = creature_template(
    DEAD_INMATE, 'Dead Inmate', **{**KIT_HELPER, 'minlevel': 25, 'maxlevel': 25, 'rank': 0, 'unit_class': 1,
                                   'type': TYPE_HUMANOID},
)
for _idx, _display in enumerate(DISPLAY_INMATES[:4]):  # creature_template_model allows Idx 0-3 (chk_1)
    creature_model(DEAD_INMATE, display_id=_display, idx=_idx)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _bar(*, spell_id: int, name: str, cast_ms: int, visual: int, icon: int, desc: str, notes: str):
    """A Physical bar the players read (DUMMY on the caster, no handler) that a kick can never stop: InterruptFlags 0,
    PreventionType 0 (the kick table). The registry shape or the toss beside it owns the hit. It leaves his swing timer
    alone."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, cast_time_ms=cast_ms, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _held(*, spell_id: int, name: str, visual: int, icon: int, target: int, debuff: bool, duration_ms: int,
          desc: str, aura_desc: str, notes: str, school: School = School.NATURE, effect: Effect | None = None,
          stack: int = STACK_LIMIT):
    """An aura the script puts on and counts (DUMMY unless `effect`), not dispellable or purgeable (Dispel 0) and
    NO_IMMUNITIES (a bubble does not strip it, rule 27); dropped on a map change. CumulativeAura `stack`."""
    attributes = ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else 0)
    eff = effect or Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                           implicit_target_a=target)
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=(RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0), duration_ms=duration_ms,
        effects=[eff], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, CumulativeAura=stack, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- HH1 Guard Toss --------------------------------------------------------------------------------------------------

scoop_216810 = _bar(
    spell_id=216810, name='Guard Toss', cast_ms=SCOOP_MS, visual=0, icon=_ICON_BOULDER,
    desc='Hamhock grabs a guard and hurls him.',
    notes=f'{_D5}, HH1: the 1.5 s scoop (the emote, line 1) before a guard flies 3.5 s to a 3 yd gold circle 8 to 18 '
          'yd from the nearest player (s7 #19 A). Normal one guard every 15 s from 10 s; heroic two every 12 s from '
          '10 s (two GuardToss helpers share this one bar). Also the bar of a bodies-only volley. Physical, not '
          'interruptible. The hard mode\'s Brute (D6H) casts it through the same trick.',
)

catch_hit_216811 = resolve_copy(
    216811, 'Guard Toss', School.NORMAL, 'Catching a thrown guard hurts.',
    f'{_D5}, HH1: the catcher (the eligible player in the gold circle nearest its center): 20% (heroic 25%) of the '
    'reference row, the tank row on the tank, no Weakened (a done job). Registry tag 481. Copy of the resolve spell '
    '205001 (Physical).',
    icon=_ICON_BOULDER,
)

drop_hit_216812 = resolve_copy(
    216812, 'Dropped Guard', School.NORMAL, 'A guard hits the stone and the hall shakes.',
    f'{_D5}, HH1: an empty gold circle: the guard dies on the stone and every player in the fight takes 15% (heroic '
    '30%), the tank row on the tank, no Weakened; Hamhock gains Blood on the Stone. Registry tag 480. Copy of the '
    'resolve spell 205001 (Physical).',
    icon=_ICON_BOULDER,
)

catch_look_216813 = self_visual(
    216813, 'Caught', HH_LAND_SOFT,
    f'{_D5}, HH1: a caught guard lands (Jump Land\'s dust, SV 12200), cast by the guard on himself. Look only.',
    icon=_ICON_BOULDER,
)

slam_look_216814 = self_visual(
    216814, 'Stone Slam', HH_LAND_HARD,
    f'{_D5}: something heavy hits the stone (Ground Slam\'s ring and shake, SV 8083): a dropped guard, a thrown body '
    '(Dead Inmate 301525) as it lands, and the Crush\'s spot (a shared Cloud Stalker 301537 for 2.5 s). Look only; SV '
    '1506 (Boulder) is never wired.',
    icon=_ICON_CRUSH,
)

blood_look_216815 = self_visual(
    216815, 'Dropped Guard', HH_LAND_HARD_BLOOD,
    f'{_D5}, HH1: the blood burst on a dropped guard (SV 121), never on a bystander. Look only.',
    icon=_ICON_BOULDER,
)

winded_216816 = _held(
    spell_id=216816, name='Winded', visual=HH_WINDED, icon=_ICON_DAZED, target=TARGET_UNIT_TARGET_ANY, debuff=True,
    duration_ms=WINDED_MS, stack=0, school=School.NORMAL,
    desc='Cannot catch.', aura_desc='Cannot catch.',
    notes=f'{_D5}, HH1 heroic: the catcher is Winded for 20 s: not eligible for the gold Soak (BM excludeAuras), so '
          'a Winded player in the circle drops the guard. Dazed\'s stars (SV 84). Not dispellable (rule 27).',
)

# --- HH2 bodies ------------------------------------------------------------------------------------------------------

body_hit_216817 = resolve_copy(
    216817, 'Thrown Body', School.NORMAL, 'A body comes down on you.',
    f'{_D5}, HH2: a body\'s red circle as it lands after a 3.5 s flight. Normal: a dead guard thrown in place of a '
    'live one, 8 yd at a random player\'s spot, 40% and Weakened. Heroic: dead inmates with every volley (0, then one '
    'more each, technical ceiling 12), 6 yd clear of the gold circles, 60%, no Weakened (s7 #28 A). The tank row on '
    'the tank. Registry tag 467. Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_BOULDER,
)

blood_stone_216818 = _held(
    spell_id=216818, name='Blood on the Stone', visual=HH_BLOOD_STONE, icon=_ICON_FRENZY, target=TARGET_UNIT_CASTER,
    debuff=False, duration_ms=-1, stack=BLOOD_STONE_CAP, school=School.NORMAL,
    desc='Attack speed increased.', aura_desc='Attack speed increased by 15% per guard lost.',
    effect=Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=BLOOD_STONE_PCT - 1,
                  die_sides=1, implicit_target_a=TARGET_UNIT_CASTER),
    notes=f'{_D5}, HH1: one stack per dead guard of his pile, +15% attack speed a stack (the aura amount times the '
          'stacks), 3 stacks at most (the three guards), for the rest of the fight. The script sets the count and '
          'reasserts it every second (rule 25). The red aura (Scarlet Monastery\'s SV 90554). Not dispellable.',
)

# --- HH3 Chain Lightning and Static ----------------------------------------------------------------------------------

chain_216819 = spell(
    id=216819, name='Chain Lightning', school=School.NATURE, cast_time_ms=CHAIN_CAST_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_CHAIN_LIGHTNING,
    notes=f'{_D5}, HH3: a 2 s cast at a random player, tank included, named in the emote (line 2); first at 5 s, then '
          'every 10 s, every 6 s under Bloodlust. Not interruptible (InterruptFlags 0: a bot\'s kick does nothing). '
          'When it lands the script strikes the target (216820) and jumps (216821). Chain Lightning 421\'s SV 36; 421 '
          'itself (a live shaman overlay) is never edited (rule 16). Ignores line of sight; leaves his swing timer '
          'alone.',
    raw_overrides=kit_raw('Lightning that leaps to anyone standing too close.', DefenseType=_DEFENSE_MAGIC,
                          SpellVisualID_1=HH_LIGHTNING, InterruptFlags=0, PreventionType=0, **_RAW_HIT_ATTRS),
)

chain_target_hit_216820 = resolve_copy(
    216820, 'Chain Lightning', School.NATURE, 'A bolt of lightning.',
    f'{_D5}, HH3: the target: 20% (heroic 30%) of the reference row whatever they do, the tank row on the tank, no '
    'Weakened. Registry tag 482. Copy of the resolve spell 205004 (Nature).',
    icon=_ICON_CHAIN_LIGHTNING,
)

chain_jump_hit_216821 = resolve_copy(
    216821, 'Chain Lightning', School.NATURE, 'The bolt leaps to you.',
    f'{_D5}, HH3: each jump, breadth first to every player within the jump range of a struck one (8 yd; heroic the '
    'larger of the two players\' 8 + 1.2 a Static stack, s7 #19 A, #22 A; the Spread\'s own rule): 30% (heroic 50%) '
    'and Weakened, the tank row on the tank. Registry tag 468 (heroic 469). Copy of the resolve spell 205004 '
    '(Nature).',
    icon=_ICON_CHAIN_LIGHTNING,
)

chain_jump_look_216822 = spell(
    id=216822, name='Chain Lightning', school=School.NATURE, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CHAIN_LIGHTNING,
    notes=f'{_D5}, HH3: the jump beam, cast triggered by the struck player on the next one with Hamhock as the '
          'original caster (V: SV 36 struck-to-next). Look only: no threat, not a proc, ignores line of sight.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=HH_LIGHTNING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_NOT_A_PROC,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

static_216823 = _held(
    spell_id=216823, name='Static', visual=HH_STATIC, icon=_ICON_LIGHTNING_SHIELD, target=TARGET_UNIT_TARGET_ANY,
    debuff=True, duration_ms=-1,
    desc='Lightning arcs to you from farther away.', aura_desc='Lightning arcs to you from farther away.',
    notes=f'{_D5}, HH3 heroic: every Chain Lightning that lands adds a stack on every player; each adds 1.2 yd to the '
          'jump range to or from that player (s7 #19 A), read by the registry Spread (BM-S RadiusPerStack) and the '
          'jumps. No design cap; a technical ceiling at 25 stacks (38 yd, past the hall, rule 48). A catch clears '
          'the catcher\'s. Three blue orbs (SV 6944, right here, WRONG on Kam). Not dispellable (rule 27).',
)

# --- HH4 Crush -------------------------------------------------------------------------------------------------------

crush_bar_216824 = _bar(
    spell_id=216824, name='Crush', cast_ms=CRUSH_CAST_MS, visual=HH_CRUSH, icon=_ICON_CRUSH,
    desc='Hamhock raises both fists.',
    notes=f'{_D5}, HH4: "I\'ll crush you!" (the stock yell, group 0) and a 2 s bar, both fists raised (Crush 50234\'s '
          'SV 11023, the cast only); the 5 yd circle on the tank\'s spot (heroic: on the tank for the first 1 s) is '
          'the registry\'s. First at 15 s, then every 20 s. Physical, not interruptible.',
)

crush_hit_216825 = resolve_copy(
    216825, 'Crush', School.NORMAL, 'Hamhock crushes the ground.',
    f'{_D5}, HH4: the 5 yd circle as the bar ends: 40% (heroic 60%) and Weakened, the tank row on the tank. Registry '
    'tag 483. Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_CRUSH,
)

# --- HH5 Bloodlust ---------------------------------------------------------------------------------------------------

bloodlust_216826 = spell(
    id=216826, name='Bloodlust', school=School.NATURE, dispel=_DISPEL_MAGIC, mechanic=0, attributes=0,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=LUST_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=LUST_HASTE_PCT - 1,
                    die_sides=1, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BLOODLUST,
    notes=f'{_D5}, HH5: on himself only, 20 s every 40 s from 20 s (the emote, line 3): +30% attack speed, and his '
          'Chain Lightning every 6 s while it is up. Magic: a purge or an offensive dispel strips it (the '
          'descriptor\'s purge, a reward). Bloodlust 6742\'s SV 6682; 6742 itself is never edited (rule 16).',
    raw_overrides=kit_raw('Attack speed increased by 30%.', 'Attack speed increased by 30%.', instant=True,
                          SpellVisualID_1=HH_BLOODLUST, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- PT1 the charge to a guard ---------------------------------------------------------------------------------------

charge_look_216827 = self_visual(
    216827, 'Guard Toss', HH_CHARGE,
    f'Stockade playtest PT1 (user 2026-12-18), {_D5}, HH1: the look of his charge to each guard of a volley in turn '
    '(the move is the script\'s MoveCharge; he scoops and throws there, then the next guard, then back to his victim, '
    'threat unchanged). Charge 100\'s trail and landing dust (V HH_CHARGE, SV 867, as Bruegal\'s lunge). Look only.',
    icon=_ICON_CHARGE,
)
