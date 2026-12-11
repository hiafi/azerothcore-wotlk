"""
Razorfen Kraul build D2, Death Speaker Jargba (4428), "Fight Yourself" (normal) and "No Body Is Yours" (heroic)
(.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D2 digest and the kick table, s3.6, s3.9 row
3, s7 #4 A, #10 A, #32 A, #33 A, #35 A; build spec docs/dungeons/razorfen-kraul-rework.md "Death Speaker Jargba",
S:246-411). WP-D2 owns this file: its spells sit in kSpellsJargba 220490-220549 (modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h), its creatures in 301882-301883; JargbaLogic.h JargbaSpells names the same ids
at the same offsets (lib/test_razorfen_kraul_jargba.py pins both sides). His texts are hand SQL
(rev_death_speaker_jargba_razorfen_kraul.sql, rendered by TEXTS below); the S0 rev drops his stock SmartAI rows.

- 4428 Death Speaker Jargba: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier 81.16 = 56,001 on the level 27 paladin base 690, immunity 1977, INSTANCE_BIND with both assist flags,
  detection 12), unchanged. One creature_template_columns call per entry (never declare it twice).
- 301882 Stolen Body: npc_rfk_stolen_body (registered by the boss file; inert until Jargba arms it, so the `.dbtest
  kraul body` probe can summon it). The script sets its level (his) and its health (its owner's maximum); LethalGuard
  keeps it alive; its swing and every hit it lands are script amounts (DamageModifier 0); stun immune (1977, taunt
  works); no regeneration, no XP, no loot, never INSTANCE_BIND. Its look is Clone Me! 45204 cast by its player (s7
  #10 A); the template's display (his own quilboar, DISPLAY_JARGBA) shows only if both the clone and the script's
  fallback fail. No heroic template: the script sets everything a heroic copy would.
- 301883: spare.

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the shapes through the
registry (resolve copies), the rest through the script (CastCustomSpell base point 0 from DungeonKit::RefFlatOn), so
nothing here carries a damage number. The kick table (s3.5): Borrowed Mending is the one kickable cast (Holy,
InterruptFlags 15, silence); Dominate Mind, Shadow Bolt and the other body kits are InterruptFlags 0 and PreventionType
0 and none is Holy. Out of Body is not dispellable.

  220490  Dominate Mind         the 2 s bar at a player (Shadow, must land; a copy of 14515, SV 137)
  220491  Out of Body           the spirit: +100% damage and healing done, a 4 s aura kept up (SV 886)
  220492  Step Out              the body stepping out (look, SV 7964)
  220493  Stolen Body           the red State on the body (SV 90554)
  220494  Borrowed Might        the tank body's 2 s wind-up (Physical, must land, SV 219)
  220495  Borrowed Might        the 90 degree, 8 yd cone: resolve copy (Physical)
  220496  Borrowed Might        its own target's tank hit (script amount, Physical)
  220497  Borrowed Mending      the healer body's 2.5 s kickable bar (Holy, SV 57)
  220498  Borrowed Mending      the heal on him (script amount)
  220499  Borrowed Fury         the melee body's 2 s spin-up (Physical, must land, SV 8377)
  220500  Borrowed Fury         the 8 yd circle on the body: resolve copy (Physical)
  220501  Borrowed Aim          the ranged body's 2 s aim (Arcane, must land, SV 3299)
  220502  Borrowed Aim          the 5 yd circle at a player's feet: resolve copy (Arcane)
  220503  Shared Wounds         the body's wounds on its owner (script amount, Shadow)
  220504  Reel                  a broken hold: +25% damage taken, 5 s (SV 3239)
  220505  Whole Again           Reclaim: +20% damage and healing done, 10 s (SV 6682)
  220506  The Dead Listen       the pulse while a body is out (script amount, Shadow)
  220507  The Fifth Body        heroic: the kill on every spirit (INSTAKILL, spell_dungeon_lethal_strike)
  220508  The Fifth Body        heroic: his slam as he speaks (look, SV 8083)
  220509  Shadow Bolt           the 3 s bar at his victim (Shadow, must land; a copy of 9613, SV 64)
  220510  Shadow Bolt           its landing (script amount, Shadow)
  220511  Stolen Strike         the body's swing (script amount, Physical)
  220512-220549 spare.

Visual ids are WP-V's (._visuals), but Shadow Bolt's stock SV 64 (the copied spell's own look, rule 84). Every look is
unconfirmed until seen in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_NOT_A_PROC,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    IMMUNITY_RFK_BOSS,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    aura_text,
    boss_binding,
    boss_emote,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    DISPLAY_JARGBA,
    JA_AIM,
    JA_BODY_MARK,
    JA_DOMINATE,
    JA_FIFTH,
    JA_FURY,
    JA_MENDING,
    JA_MIGHT,
    JA_REEL,
    JA_SPIRIT,
    JA_STEP_OUT,
    JA_WHOLE,
)

_D2 = 'Razorfen Kraul build WP-D2 (Death Speaker Jargba)'

# --- constants (JargbaLogic.h; lib/test_razorfen_kraul_jargba.py pins each against the header) -----------------------

DEATH_SPEAKER_JARGBA = 4428
NPC_STOLEN_BODY = 301882
BODY_LEVEL = 27                     # the script sets his level on each body (heroic too)

SPELL_DOMINATE_MIND = 220490
SPELL_OUT_OF_BODY = 220491
SPELL_STEP_OUT = 220492
SPELL_BODY_MARK = 220493
SPELL_MIGHT = 220494
SPELL_MIGHT_HIT = 220495
SPELL_MIGHT_TANK_HIT = 220496
SPELL_MENDING = 220497
SPELL_MENDING_HEAL = 220498
SPELL_FURY = 220499
SPELL_FURY_HIT = 220500
SPELL_AIM = 220501
SPELL_AIM_HIT = 220502
SPELL_SHARED_WOUNDS = 220503
SPELL_REEL = 220504
SPELL_WHOLE_AGAIN = 220505
SPELL_DEAD_LISTEN = 220506
SPELL_FIFTH_BODY = 220507
SPELL_FIFTH_BODY_LOOK = 220508
SPELL_SHADOW_BOLT = 220509
SPELL_SHADOW_BOLT_HIT = 220510
SPELL_STOLEN_STRIKE = 220511
JARGBA_SPELLS = (220490, 220549)    # RazorfenKraulRework.h kSpellsJargba

DOMINATE_CAST_MS = 2000             # Tune::kDominateCastMs
KIT_CAST_MS = 2000                  # Tune::kKitCastMs (Might, Fury, Aim)
MENDING_CAST_MS = 2500              # Tune::kMendingCastMs
BOLT_CAST_MS = 3000                 # Tune::kBoltCastMs
SPIRIT_AURA_MS = 4000               # Tune::kSpiritAuraMs (re-applied every second while the hold lasts)
REEL_PCT = 25                       # Tune::kReelPct
REEL_MS = 5000                      # Tune::kReelMs
WHOLE_AGAIN_PCT = 20                # Tune::kWholeAgainPct
WHOLE_AGAIN_MS = 10000              # Tune::kWholeAgainMs
SPIRIT_PCT = 100                    # the spirit deals double damage and healing (spec)
DOMINATE_RANGE_YD = 100.0           # Tune::kDominateRangeYd
BOLT_RANGE_YD = 40.0

_INTERRUPT_FLAGS_KICKABLE = 15      # movement, pushback, interrupt, auto attack (the stock 2060 value)
_PREVENTION_SILENCE = 1
_SCHOOL_MASK_ALL = 127
_EFFECT_INSTAKILL = 1               # SPELL_EFFECT_INSTAKILL (not in lib/dsl's EffectType subset)
_DEFENSE_MAGIC = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Razorfen Kraul drops it (rule 3)
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # a finished cast leaves the swing timer alone (s3.5)
_FLAGS_EXTRA_INSTANCE_BIND = 0x1
_LETHAL_STRIKE = 'spell_dungeon_lethal_strike'
_SCRIPT_AMOUNT = f'{_D2}: the amount is set by the script (CastCustomSpell base point 0, DungeonKit::RefFlatOn)'
_PERCENT_EXCLUDED = f'{_D2}: a flat percent aura (damage or healing done or taken), not a damage value'

# Stock visual (rule 84: the copy keeps the copied spell's look; not a WP-V constant).
_SV_SHADOW_BOLT = 64                # Shadow Bolt 9613

# Stock icons (Spell.dbc SpellIconID of the named spell)
_ICON_DOMINATE = 235                # Dominate Mind 14515
_ICON_GHOST = 143                   # Ghost Visual 9617
_ICON_CLEAVE = 277                  # Cleave 845
_ICON_GREATER_HEAL = 241            # Greater Heal 2060
_ICON_WHIRLWIND = 83                # Whirlwind 13736
_ICON_ARCANE_SHOT = 218             # Arcane Shot 3044
_ICON_MARK = 538                    # Hunter's Mark 1130 (the reel)
_ICON_REDEMPTION = 1654             # Spirit of Redemption 20711 (Whole Again)
_ICON_FEAR = 98                     # Fear 5782 (the Dead Listen, the fifth body)
_ICON_SHADOW_BOLT = 213             # Shadow Bolt 9613
_ICON_STRIKE = 1                    # generic

# The body neither calls nor answers assistance (rule 29) and gives no XP; never INSTANCE_BIND (it carries no loot).
_BODY_FLAGS_EXTRA = FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS | FLAGS_EXTRA_NO_XP

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
)

# --- texts (rule 99: yells type 14, boss emotes type 41; the rev holds creature_text_sql of these) --------------------

TEXTS = [
    yell(0, 'The dead have spoken your names.'),
    yell(1, 'Your flesh is mine. Keep the rest.'),
    boss_emote(2, "%s takes $N's body!"),
    yell(3, 'No! Be still!'),
    yell(4, 'I hear them... calling.'),
    yell(5, 'No body left to go home to. Hush, little spirits.'),
]
TEXT_COMMENT = 'Death Speaker Jargba'

# --- the creatures ---------------------------------------------------------------------------------------------------

death_speaker_jargba_4428 = creature_template_columns(DEATH_SPEAKER_JARGBA, **boss_binding(DEATH_SPEAKER_JARGBA))

stolen_body_301882 = creature_template(
    NPC_STOLEN_BODY, 'Stolen Body', **{
        **KIT_CREATURE, 'minlevel': BODY_LEVEL, 'maxlevel': BODY_LEVEL, 'rank': 1, 'unit_class': 1,
        'HealthModifier': 1.0, 'DamageModifier': 0.0, 'detection_range': 0.0, 'BaseAttackTime': 2000,
        'CreatureImmunitiesId': IMMUNITY_RFK_BOSS, 'RegenHealth': 0, 'flags_extra': _BODY_FLAGS_EXTRA,
        'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
        'ScriptName': 'npc_rfk_stolen_body',
    },
)
creature_model(NPC_STOLEN_BODY, display_id=DISPLAY_JARGBA)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _must_land_bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, icon: int,
                   visual: int, target: int = TARGET_UNIT_CASTER, range_yd: float = RANGE_SELF,
                   raw: dict | None = None):
    """A bar that must land (the kick table): InterruptFlags 0 and PreventionType 0, so neither a kick nor a silence
    stops it; DefenseType 0 (no haste shortens it); no effect of its own (the script lands the mechanic at its end);
    the caster's swing timer is left alone."""
    extra = dict(_RAW_BAR, **(raw or {}))
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=0, SpellVisualID_1=visual,
                              **extra),
    )


def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A hit on one target whose amount the script sets (CastCustomSpell base point 0: a percent of the reference row
    from DungeonKit::RefFlatOn); exact (ignores the caster's modifiers), always hits, never crits or procs."""
    raw = kit_raw(desc, instant=True, **_RAW_HIT)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_NO_ACTIVE_DEFENSE | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_AMOUNT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A State look a unit wears on itself for its life: a DUMMY aura, no dispel, DO_NOT_DISPLAY."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _done_aura(pct: int) -> list:
    """+pct% damage done (every school) and +pct% healing done."""
    return [
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=pct,
               die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
               potency_excluded=_PERCENT_EXCLUDED),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT, base_points=pct,
               die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_PERCENT_EXCLUDED),
    ]


# --- Dominate Mind, the spirit and the body --------------------------------------------------------------------------

dominate_mind_220490 = _must_land_bar(
    SPELL_DOMINATE_MIND, 'Dominate Mind', School.SHADOW, DOMINATE_CAST_MS, 'Takes the target\'s body.',
    f'{_D2}: a copy of 14515 (rule 84) that charms nobody: the 2 s bar at a random player who still has a body (tank '
    'and healer included), first at 10 s, then every 30 s (heroic 20 s), with his yell (text 1); landed, the script '
    'takes the body (two from 50%). Must land (the kick table): InterruptFlags 0, PreventionType 0, Shadow (never the '
    'kick\'s Holy). Ignores line of sight. V: JA_DOMINATE (SV 137).',
    icon=_ICON_DOMINATE, visual=JA_DOMINATE, target=TARGET_UNIT_TARGET_ENEMY, range_yd=DOMINATE_RANGE_YD,
    raw={'AttributesEx2': _ATTR2_DO_NOT_RESET_COMBAT_TIMERS | ATTR2_IGNORE_LINE_OF_SIGHT},
)

out_of_body_220491 = spell(
    id=SPELL_OUT_OF_BODY, name='Out of Body', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=SPIRIT_AURA_MS,
    effects=_done_aura(SPIRIT_PCT),
    spell_icon_id=_ICON_GHOST,
    notes=f'{_D2}: the spirit of a player whose body Jargba holds: +100% damage and healing done (spec: double), cast '
          'by him on the player (triggered) and re-applied every second while the hold lasts (a 4 s aura, rule 25: '
          'a lost script never leaves it on); removed at the break, the normal 15 s end and every cleanup. Not '
          'dispellable (the kick table), NO_IMMUNITIES (Divine Shield does not refuse it), always hits and ignores '
          'line of sight (RB-86: a re-apply never misses), leaving the map drops it. V: JA_SPIRIT (SV 886, Ghost '
          'Visual 9617\'s look).',
    raw_overrides=kit_raw(aura_text('Your body fights for Jargba. Hurt him or heal your friends to break his hold.'),
                          aura_text('Out of your body: damage and healing done doubled.'), instant=True,
                          SpellVisualID_1=JA_SPIRIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_NOT_A_PROC,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

step_out_220492 = self_visual(
    SPELL_STEP_OUT, 'Step Out', JA_STEP_OUT,
    f'{_D2}: the Stolen Body stepping out of its player, cast by the body on itself at the summon (V: JA_STEP_OUT, SV '
    '7964, the fade). Look only.',
    icon=_ICON_GHOST, school=School.SHADOW)

body_mark_220493 = _look(
    SPELL_BODY_MARK, 'Stolen Body', JA_BODY_MARK,
    f'{_D2}: the red State on every Stolen Body (V: JA_BODY_MARK, SV 90554), worn for its life over the Clone Me! '
    'look. Look only.',
    icon=_ICON_GHOST)

# --- the body kits ---------------------------------------------------------------------------------------------------

might_220494 = _must_land_bar(
    SPELL_MIGHT, 'Borrowed Might', School.NORMAL, KIT_CAST_MS, 'The stolen body winds up a mighty swing.',
    f'{_D2}: the tank\'s body\'s move: a 2 s wind-up on itself, 3 s after it steps out and every 6 s; the 90 degree, '
    '8 yd Frontal (tag 772) is registered at the start and lands 220495; its own target takes 220496. Must land. V: '
    'JA_MIGHT (SV 219, Cleave).',
    icon=_ICON_CLEAVE, visual=JA_MIGHT)

might_hit_220495 = resolve_copy(
    SPELL_MIGHT_HIT, 'Borrowed Might', School.NORMAL, 'A stolen body cleaves in front of it.',
    f'{_D2}: Borrowed Might\'s cone, 40% (heroic 70%) of the reference row and Weakened to everyone in it but the '
    'body\'s own target (TankExempt). A copy of the resolve spell (Physical).',
    icon=_ICON_CLEAVE)

might_tank_hit_220496 = _script_hit(
    SPELL_MIGHT_TANK_HIT, 'Borrowed Might', School.NORMAL, 'A stolen body strikes its target.',
    f'{_D2}: Borrowed Might on the body\'s own target: a tank hit, 15% (heroic 20%) of the reference row (the tank row '
    'on the tank; designer question 1), cast by the body when the wind-up lands.',
    icon=_ICON_CLEAVE)

mending_220497 = spell(
    id=SPELL_MENDING, name='Borrowed Mending', school=School.HOLY, dispel=0, mechanic=0,
    cast_time_ms=MENDING_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GREATER_HEAL,
    notes=f'{_D2}: the healer\'s body\'s move: a 2.5 s bar 3 s after it steps out, then every 6 s (heroic 10 s); '
          'landed, Jargba heals 3% of his health (heroic 10%) through 220498, two per hold on normal (no cap on '
          'heroic). The one kickable cast (InterruptFlags 15, silence) and the descriptor\'s interrupt (priority 1, '
          'heroic 2): a reward on normal, expected on heroic. Holy: no other bar of the fight shares it. V: '
          'JA_MENDING (SV 57, Greater Heal).',
    raw_overrides=kit_raw('Heals Death Speaker Jargba.', InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=0, SpellVisualID_1=JA_MENDING, **_RAW_BAR),
)

mending_heal_220498 = spell(
    id=SPELL_MENDING_HEAL, name='Borrowed Mending', school=School.HOLY, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=f'{_D2}: the script sets the exact amount (a percent of his own health)')],
    spell_icon_id=_ICON_GREATER_HEAL,
    notes=f'{_D2}: a landed Borrowed Mending: Jargba casts it on himself (triggered) with the amount (3%, heroic 10% '
          'of his maximum). Nobody kicks it (the bar 220497 is the kick). IGNORE_CASTER_MODIFIERS (exact). SV 57.',
    raw_overrides=kit_raw('Heals the caster.', instant=True, InterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=JA_MENDING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

fury_220499 = _must_land_bar(
    SPELL_FURY, 'Borrowed Fury', School.NORMAL, KIT_CAST_MS, 'The stolen body spins up a whirlwind.',
    f'{_D2}: a melee player\'s body\'s move: a 2 s spin-up on itself (rooted while it spins), 3 s after it steps out '
    'and every 6 s; the 8 yd circle on the body (tag 773) lands 220500. Must land. V: JA_FURY (SV 8377, Whirlwind).',
    icon=_ICON_WHIRLWIND, visual=JA_FURY)

fury_hit_220500 = resolve_copy(
    SPELL_FURY_HIT, 'Borrowed Fury', School.NORMAL, 'A stolen body whirls.',
    f'{_D2}: Borrowed Fury\'s 8 yd circle on the body, 40% (heroic 70%) of the reference row and Weakened, the tank '
    'included. A copy of the resolve spell (Physical).',
    icon=_ICON_WHIRLWIND)

aim_220501 = _must_land_bar(
    SPELL_AIM, 'Borrowed Aim', School.ARCANE, KIT_CAST_MS, 'The stolen body takes aim.',
    f'{_D2}: a ranged player\'s body\'s move: a 2 s aim on itself, 3 s after it steps out and every 6 s; the 5 yd '
    'circle at a random player\'s feet (tag 775, the spot fixed at the start) lands 220502. Must land. V: JA_AIM (SV '
    '3299, Arcane Shot).',
    icon=_ICON_ARCANE_SHOT, visual=JA_AIM)

aim_hit_220502 = resolve_copy(
    SPELL_AIM_HIT, 'Borrowed Aim', School.ARCANE, 'A stolen body\'s shot lands.',
    f'{_D2}: Borrowed Aim\'s 5 yd circle, 30% (heroic 50%) of the reference row and Weakened. A copy of the resolve '
    'spell (Arcane).',
    icon=_ICON_ARCANE_SHOT)

# --- the hold's ends -------------------------------------------------------------------------------------------------

shared_wounds_220503 = _script_hit(
    SPELL_SHARED_WOUNDS, 'Shared Wounds', School.SHADOW, 'Your stolen body\'s wounds are yours.',
    f'{_D2}: half of the damage the body takes (heroic all of it), cast by the body on its owner each tick it took '
    'any; at most 50% of the reference row a hold on normal (no cap on heroic).',
    icon=_ICON_GHOST)

reel_220504 = spell(
    id=SPELL_REEL, name='Reel', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=REEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=REEL_PCT,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_PERCENT_EXCLUDED)],
    spell_icon_id=_ICON_MARK,
    notes=f'{_D2}: a broken hold: Jargba casts it on himself (triggered), +25% damage taken from every school for 5 s '
          '(a second break refreshes it). Not dispellable. V: JA_REEL (SV 3239).',
    raw_overrides=kit_raw('', aura_text('The hold broke. Damage taken increased.'), instant=True,
                          SpellVisualID_1=JA_REEL, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

whole_again_220505 = spell(
    id=SPELL_WHOLE_AGAIN, name='Whole Again', school=School.HOLY, dispel=0, mechanic=0, attributes=0,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=WHOLE_AGAIN_MS,
    effects=_done_aura(WHOLE_AGAIN_PCT),
    spell_icon_id=_ICON_REDEMPTION,
    notes=f'{_D2}: Reclaim\'s reward (s7 #33 A): the owner walks into its fallen body within 6 s and casts it on '
          'itself (triggered): +20% damage and healing done for 10 s. A buff (dispel none). V: JA_WHOLE (SV 6682).',
    raw_overrides=kit_raw('', aura_text('Back in your own body. Damage and healing done increased.'), instant=True,
                          SpellVisualID_1=JA_WHOLE, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

dead_listen_220506 = _script_hit(
    SPELL_DEAD_LISTEN, 'The Dead Listen', School.SHADOW, 'The dead listen.',
    f'{_D2}: every 3 s while any body is out, Jargba hits every living player within 100 yd for 3% (heroic 5%) of '
    'the reference row (the tank row on the tank). Unavoidable: the healer\'s job.',
    icon=_ICON_FEAR)

fifth_body_220507 = spell(
    id=SPELL_FIFTH_BODY, name='The Fifth Body', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_ACTIVE_DEFENSE | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
    effects=[Effect(type=_EFFECT_INSTAKILL, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_FEAR,
    notes=f'{_D2}: heroic (ruling 12): when no living player still has a body he yells (text 5) and 3 s later kills '
          'every spirit (SPELL_EFFECT_INSTAKILL; spell_dungeon_lethal_strike finishes a survivor). Rechecked at the '
          'kill: a body won back in those 3 s stops it.',
    raw_overrides=kit_raw('The dead take the rest.', instant=True, **_RAW_HIT),
)
scripted_by(fifth_body_220507, _LETHAL_STRIKE)

fifth_body_look_220508 = self_visual(
    SPELL_FIFTH_BODY_LOOK, 'The Fifth Body', JA_FIFTH,
    f'{_D2}: heroic: his slam as he speaks the fifth body\'s yell (V: JA_FIFTH, SV 8083). Look only.',
    icon=_ICON_FEAR, school=School.SHADOW)

# --- Shadow Bolt (a copy of 9613) and the body's swing ---------------------------------------------------------------

shadow_bolt_220509 = _must_land_bar(
    SPELL_SHADOW_BOLT, 'Shadow Bolt', School.SHADOW, BOLT_CAST_MS, 'Sends a shadowy bolt at the enemy.',
    f'{_D2}: a copy of 9613 (rule 84): a 3 s bar at his victim from 5 s and every 8 s, between his other casts; '
    'landed, the script hits the target with 220510. Not kickable (the kick table: Borrowed Mending is the one kick). '
    'SV 64 (the stock Shadow Bolt\'s own look).',
    icon=_ICON_SHADOW_BOLT, visual=_SV_SHADOW_BOLT, target=TARGET_UNIT_TARGET_ENEMY, range_yd=BOLT_RANGE_YD)

shadow_bolt_hit_220510 = _script_hit(
    SPELL_SHADOW_BOLT_HIT, 'Shadow Bolt', School.SHADOW, 'A shadowy bolt strikes you.',
    f'{_D2}: the landed bolt: 4.6% of the reference row on normal (the stock 65-87, mean 76, over the level 27 tank '
    'row 1,655), heroic 8% (the spec\'s guess), the tank row on the tank.',
    icon=_ICON_SHADOW_BOLT, visual=_SV_SHADOW_BOLT)

stolen_strike_220511 = _script_hit(
    SPELL_STOLEN_STRIKE, 'Stolen Strike', School.NORMAL, 'A stolen body strikes you.',
    f'{_D2}: the Stolen Body\'s swing, every 2 s in melee range: 8% of the reference row (the tank row on the tank; '
    'the spec\'s "about 8% of tank reference per swing"). Physical: armor applies.',
    icon=_ICON_STRIKE)
