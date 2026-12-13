"""
Razorfen Downs build D2, Tuten'kash (7355) (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D2,
s3.6; build spec docs/dungeons/razorfen-downs-rework.md). WP-D2 owns this file: its spells sit in 221700-221759, its
creatures in 301976-301978 (modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h). The C++ names the
same ids at the same offsets (TutenkashLogic.h); lib/test_razorfen_downs_tutenkash.py checks both.

- 7355 Tuten'kash: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 37 base
  1,336 x 74.851 = 100,001; the stock DamageModifier, level and faction 152 stay. One creature_template_columns call per
  entry (never declare it twice): a WP adds its columns to this call.
- 7349 Tomb Fiend and 7351 Tomb Reaver (stock, summons only: the gong's group and his own): bound to D2's add scripts
  (npc_tomb_fiend_rework, npc_tomb_reaver_rework), SmartAI off; s3.6 normal health 1,500 / 4,000 (warrior 35 base
  1,220 x 1.23 = 1,501; warrior 36 base 1,277 x 3.133 = 4,001). The scripts set both difficulties' health (heroic
  3,000 / 20,000; the Fiend's 3,000 by the user 2026-12-13, at most 3 a round on heroic) through Flex::SetHealth.
- 301976 Strand Anchor: a KIT_HELPER at each strand end (the invisible stalker); anchor A channels the strand look
  (221700) at anchor B. 301977 and 301978 (the stalkers) stay unused.

He is a summon: the gong's one ring (the S0 rev's summon group 1 of GO 148917) brings him to his fight spot in the room
west of the gong (HANDOFF section 10 #14 A) with its Fiends and Reavers.

Spells (221700-221712):
  221700  Web Strand          the cord look: a channel (DUMMY aura on anchor B), SV 94144 (V SV_STRAND). The GM smoke
                              step's <STRAND_SPELL> (GM-TASKS (c) 1b).
  221701  Tugged              hidden 3 s lockout on the tugged player (one tug a touch; out of the random picks)
  221702  Tugged              normal: the tug, 30% slower movement, 2 s (SV 684, the Web look)
  221703  Tugged              heroic: the tug, rooted 2 s (SV 684)
  221704  Pounce              the registry resolve copy (Physical)
  221705  Pounce              the landing look on himself (SV 94145, V SV_POUNCE; never SV 3942)
  221706  Curse of Tuten'kash normal: 10% slower attacks and casts a stack, 30 s, 3 stacks, Curse
  221707  Curse of Tuten'kash heroic: the same, no cap (the counter's 255)
  221708  Web Spray           the marked player's 2 s clock
  221709  Web Spray           the registry resolve copy (Nature, SV 684)
  221710  Web Spray           the cone's 2 s root rider (SV 684)
  221711  Spin                a Reaver's 3 s kickable bar (the kit's BarLatch; the landed Spin strings a strand)
  221712  Virulent Poison     a copy of 12251 (rule 84): 1% of the reference row per 3 s, 30 s, Poison
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    add_binding,
    aura_text,
    boss_binding,
    boss_emote,
    kit_raw,
    resolve_copy,
    self_visual,
    timer_aura,
)
from ._visuals import DISPLAY_INVISIBLE_STALKER, TK_CURSE, TK_POUNCE, TK_STRAND, TK_WEB

_D2 = "Razorfen Downs build WP-D2 (Tuten'kash)"

TUTENKASH = 7355
TOMB_FIEND = 7349
TOMB_REAVER = 7351
NPC_STRAND_ANCHOR = 301976

SPELL_STRAND = 221700
SPELL_TUGGED = 221701
SPELL_TUG_SLOW = 221702
SPELL_TUG_ROOT = 221703
SPELL_POUNCE = 221704
SPELL_POUNCE_LOOK = 221705
SPELL_CURSE = 221706
SPELL_CURSE_H = 221707
SPELL_SPRAY_MARK = 221708
SPELL_WEB_SPRAY = 221709
SPELL_SPRAY_ROOT = 221710
SPELL_SPIN = 221711
SPELL_VIRULENT = 221712
SPELLS_USED = 13

# The C++ Tune (TutenkashLogic.h); the DT test reads both.
TUGGED_MS = 3000                    # Tune::kTuggedMs
TUG_MS = 2000                       # Tune::kTugMs
TUG_SLOW_PCT = 30                   # Tune::kTugSlowPct
CURSE_PCT_PER_STACK = 10            # Tune::kCursePctPerStack
CURSE_MS = 30000                    # Tune::kCurseMs
CURSE_STACKS = 3                    # Tune::kCurseCap.normal
CURSE_STACKS_H = 255                # Tune::kCurseCap.heroic (no design cap: the client's counter)
SPRAY_WARN_MS = 2000                # Tune::kSprayWarnMs
SPRAY_ROOT_MS = 2000                # Tune::kSprayRootMs
SPIN_CAST_MS = 3000                 # Tune::kSpinCastMs
POISON_HUNDREDTHS = 100             # Tune::kPoisonHundredthsPerTick: 1% of the reference row a tick
POISON_TICK_MS = 3000               # Tune::kPoisonTickMs
POISON_MS = 30000                   # Tune::kPoisonMs

FIEND_HEALTH_MODIFIER = 1.23        # warrior 35 base 1,220 x 1.23 = 1,501 (s3.6: 1,500)
REAVER_HEALTH_MODIFIER = 3.133      # warrior 36 base 1,277 x 3.133 = 4,001 (s3.6: 4,000)
HELPER_LEVEL = 37                   # his level (the anchors deal nothing)

TEXTS = [
    boss_emote(0, '%s stirs in the web. The tomb answers.'),
    boss_emote(1, '%s feels the web tremble.'),
    boss_emote(2, '%s rears back to spray $n with webbing!'),
]
TEXT_COMMENT = "Tuten'kash (RFD build D2)"

_DISPEL_CURSE = 2
_DISPEL_POISON = 4
_ATTR1_IS_CHANNELED = 0x00000004                    # SPELL_ATTR1_IS_CHANNELED (the strand cord)
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished bar leaves the caster's swing timer alone
_INTERRUPT_FLAGS_KICKABLE = 15                      # movement, pushback, interrupt, auto attack
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_REFFLAT_EXCLUDED = (f'{_D2}: a percent of the reference row (hundredths in the value) through the kit\'s '
                     'spell_dungeon_refflat_periodic')
_FIXED_PCT = f'{_D2}: a flat percent aura (movement or haste), not a damage value'

# Stock icons (stock Spell.dbc): Web 745 icon 69; Curse of Weakness 18267 icon 543; Poison 13298 icon 68; Whirlwind
# 1680 icon 83; Feral Charge - Bear 16979 icon 1559.
_ICON_WEB = 69
_ICON_CURSE = 543
_ICON_POISON = 68
_ICON_SPIN = 83
_ICON_POUNCE = 1559


def _helper() -> dict:
    return {**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1,
            'type': TYPE_NOT_SPECIFIED, 'ScriptName': ''}


def _hidden_lockout(spell_id: int, name: str, duration_ms: int, notes: str):
    """A hidden DUMMY aura on the player (DO_NOT_DISPLAY | DO_NOT_LOG): a script key, no effect of its own."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_WEB, notes=notes,
        raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _debuff(spell_id: int, name: str, effect: Effect, duration_ms: int, desc: str, aura_desc: str, notes: str, *,
            visual: int, icon: int, dispel: int = 0, stacks: int = 0, school: School = School.NATURE):
    """A visible debuff the script casts (triggered) on the player: no threat, ignores line of sight."""
    raw = kit_raw(desc, aura_text(aura_desc), instant=True, SpellVisualID_1=visual,
                  AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms, effects=[effect], spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _curse(spell_id: int, *, heroic: bool):
    stacks = CURSE_STACKS_H if heroic else CURSE_STACKS
    return _debuff(
        spell_id, "Curse of Tuten'kash",
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.HASTE_ALL, base_points=-(CURSE_PCT_PER_STACK + 1),
               implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT),
        CURSE_MS, 'Curses the target, slowing its attacks and casts.', 'Attack and casting speed reduced.',
        f'{_D2}: the tug\'s Curse on the tugger (the script\'s AddStacks): 10% slower attacks and casts a stack (aura '
        f'193, attack and cast speed), 30 s, {"no cap (the counter 255)" if heroic else "3 stacks"}. Curse: the '
        'descriptor\'s cure. V TK_CURSE (the shipped curse head look).',
        visual=TK_CURSE, icon=_ICON_CURSE, dispel=_DISPEL_CURSE, stacks=stacks, school=School.SHADOW,
    )


# --- the units --------------------------------------------------------------------------------------------------------

tutenkash_7355 = creature_template_columns(TUTENKASH, **boss_binding(TUTENKASH))

tomb_fiend_7349 = creature_template_columns(
    TOMB_FIEND, **add_binding(TOMB_FIEND, 'npc_tomb_fiend_rework', HealthModifier=FIEND_HEALTH_MODIFIER))
tomb_reaver_7351 = creature_template_columns(
    TOMB_REAVER, **add_binding(TOMB_REAVER, 'npc_tomb_reaver_rework', HealthModifier=REAVER_HEALTH_MODIFIER))

strand_anchor_301976 = creature_template(NPC_STRAND_ANCHOR, 'Strand Anchor', **_helper())
creature_model(NPC_STRAND_ANCHOR, display_id=DISPLAY_INVISIBLE_STALKER)

# --- the strand -------------------------------------------------------------------------------------------------------

strand_221700 = spell(
    id=SPELL_STRAND, name='Web Strand', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_DO_NOT_DISPLAY,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_WEB,
    notes=f'{_D2}: the strand\'s cord (s7 #31 A), a channel (DUMMY aura on the far anchor) a Strand Anchor 301976 at '
          'one end casts (triggered) at the anchor at the other end, so the cord draws between them for as long as '
          'the strand stands (infinite: the anchors despawn with it). V SV_STRAND 94144 (a ChannelKit copy of Web Beam '
          'SV 14782). The BM Line (yellow, 2 yd) is the hitbox; this is the look only. The GM smoke step '
          '(GM-TASKS (c) 1b): `.cast back 221700` from a stalker.',
    raw_overrides=kit_raw(CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=TK_STRAND, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

tugged_221701 = _hidden_lockout(
    SPELL_TUGGED, 'Tugged', TUGGED_MS,
    f'{_D2}: the tug\'s hidden 3 s lockout on the toucher: one tug a touch, and out of every random pick (rule 114). '
    'No effect of its own.')

tug_slow_221702 = _debuff(
    SPELL_TUG_SLOW, 'Tugged',
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED, base_points=-(TUG_SLOW_PCT + 1),
           implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT),
    TUG_MS, 'Caught in a strand.', 'Caught in a strand. Movement slowed.',
    f'{_D2}: normal, the tug: 30% slower movement for 2 s (the Pounce lands on the spot 2 s later). Not dispellable. '
    'V TK_WEB (SV 684, Web 745\'s look).',
    visual=TK_WEB, icon=_ICON_WEB,
)

tug_root_221703 = _debuff(
    SPELL_TUG_ROOT, 'Tugged',
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0,
           implicit_target_a=TARGET_UNIT_TARGET_ANY),
    TUG_MS, 'Caught in a strand.', 'Caught in a strand. Rooted.',
    f'{_D2}: heroic, the tug: rooted 2 s (the Pounce lands on the spot; the tugger takes its own 50% share, no '
    'Weakened). Not dispellable. The bots pre-heal a carrier (P8 PreHeal). V TK_WEB (SV 684).',
    visual=TK_WEB, icon=_ICON_WEB,
)

# --- Pounce -----------------------------------------------------------------------------------------------------------

pounce_221704 = resolve_copy(
    SPELL_POUNCE, 'Pounce', School.NORMAL, 'Tuten\'kash pounces on the tug.',
    f'{_D2}: the registry Circle\'s hit (5 yd on the tug spot, tag 1084): 30% (heroic 50%) of the reference row and '
    'Weakened; heroic the rooted tugger\'s own share (tag 1091) is 50% with no Weakened. A copy of the '
    'mod-boss-mechanics resolve spell (Physical).',
    icon=_ICON_POUNCE,
)

pounce_look_221705 = self_visual(
    SPELL_POUNCE_LOOK, 'Pounce', TK_POUNCE,
    f'{_D2}: the landing look on himself as he lands on the tug spot. V SV_POUNCE 94145 (SV 3942 without its stun '
    'swirl; never SV 3942 itself).',
    icon=_ICON_POUNCE,
)

curse_221706 = _curse(SPELL_CURSE, heroic=False)
curse_221707 = _curse(SPELL_CURSE_H, heroic=True)

# --- Web Spray --------------------------------------------------------------------------------------------------------

spray_mark_221708 = timer_aura(
    SPELL_SPRAY_MARK, 'Web Spray', SPRAY_WARN_MS, 'Marked for a web spray.',
    aura_text('Tuten\'kash is about to spray webbing at you. Move out of the cone.'),
    f'{_D2}: the marked player\'s 2 s clock (a random player, the tank included, never a held one); the registry '
    'cone (20 yd, 60 degrees, tag 1085) locks on them as it starts.',
    icon=_ICON_WEB,
)

web_spray_221709 = resolve_copy(
    SPELL_WEB_SPRAY, 'Web Spray', School.NATURE, 'Sprayed with webbing.',
    f'{_D2}: the registry cone\'s hit (tag 1085): 30% (heroic 50%) of the reference row, Weakened and the 2 s root '
    '(221710). A copy of the mod-boss-mechanics resolve spell (Nature). V TK_WEB (SV 684).',
    icon=_ICON_WEB, visual=TK_WEB,
)

spray_root_221710 = _debuff(
    SPELL_SPRAY_ROOT, 'Web Spray',
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0,
           implicit_target_a=TARGET_UNIT_TARGET_ANY),
    SPRAY_ROOT_MS, 'Webbed in place.', 'Webbed in place.',
    f'{_D2}: the Spray\'s rider: rooted 2 s (the fan\'s strands go live 3 s after the Spray, after the root). Not '
    'dispellable. V TK_WEB (SV 684).',
    visual=TK_WEB, icon=_ICON_WEB,
)

# --- the Reavers' Spin ------------------------------------------------------------------------------------------------

spin_221711 = spell(
    id=SPELL_SPIN, name='Spin', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=SPIN_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SPIN,
    notes=f'{_D2}: a Tomb Reaver\'s 3 s bar (his own Reavers, from 60%): every 10 s (heroic staggered 3 s a Reaver). '
          'Kickable (InterruptFlags 15, silence): a kick is the reward; a Spin that lands strings one strand through a '
          'random player (the script, the kit\'s BarLatch). DefenseType 0 (no haste shortens it). V TK_WEB.',
    raw_overrides=kit_raw('Spins a strand of web.', DefenseType=0, SpellVisualID_1=TK_WEB,
                          InterruptFlags=_INTERRUPT_FLAGS_KICKABLE, PreventionType=_PREVENTION_SILENCE,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Virulent Poison --------------------------------------------------------------------------------------------------

virulent_221712 = spell(
    id=SPELL_VIRULENT, name='Virulent Poison', school=School.NATURE, dispel=_DISPEL_POISON, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=POISON_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=POISON_HUNDREDTHS - 1, die_sides=1, amplitude=POISON_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_REFFLAT_EXCLUDED)],
    spell_icon_id=_ICON_POISON,
    notes=f'{_D2}: a copy of 12251 (rule 84) on 15% of Tuten\'kash\'s and the Fiends\' melee hits (the script; the '
          'D2 rev drops the stock proc aura 12254 from 7355 and 3616 from 7349): 1% of the reference row (the tank row '
          'on the tank) every 3 s for 30 s, refreshed, through spell_dungeon_refflat_periodic. Poison (the '
          'descriptor\'s cure). Stock look (none).',
    raw_overrides=kit_raw('Poisons the target.', aura_text('Poisoned. Damage over time.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(virulent_221712, _REFFLAT_PERIODIC)
