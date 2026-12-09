"""
Wailing Caverns build D3, Lord Cobrahn (3669) and the Dream Serpent (.agents/plans/wailing-caverns-build/
wailing-caverns-build.HANDOFF.md s3.5 D3 digest and the kick table, s3.6, s3.8, s3.9 rows 1 and 4, s3.10 CB, s7 / s10
#12 A, #20 A, #28 A, #29 A, #30 (d); build spec docs/dungeons/wailing-caverns-rework.md "## Lord Cobrahn"). WP-D3 owns
this file: its spells (the slice 219560-219619, kSpellsCobrahn of modules/mod-dungeon-bosses
src/WailingCaverns/WailingCavernsRework.h; the C++ names are CobrahnLogic.h CobrahnSpells, pinned both sides by
tests/wailing_caverns_cobrahn_test.cpp and lib/test_wailing_caverns_cobrahn.py), its creatures 301770-301771 and the
binding below. His texts and the Waking Light's GO template are the core SQL rev rev_lord_cobrahn_wailing_caverns.sql;
S0's rev drops his stock SmartAI (rows 0-7).

- 3669 Lord Cobrahn: WP-S0's binding (boss_columns: boss_lord_cobrahn_rework, SmartAI off, HealthModifier 73.91 =
  32,004 on the level 20 paladin base 433: the normal pool he shares with the Dream Serpent, stun immunity 1972,
  INSTANCE_BIND with both assist flags, detection 12), unchanged: the DamageModifier stays stock (s3.6). Heroic 200,000
  is WP-H's override.
- 301770 Dream Serpent: the second body (CB1), summoned on his spawn at the pull and put in the dream (phase 2) by the
  script; rooted, passive, no melee (DamageModifier 0), stun immune (1972), no regeneration (an out-of-combat tick must
  never refill it: the normal pool mirrors it, the heroic body is its own 200,000). Its AI npc_wc_dream_serpent hands
  its damage and heals to Lord Cobrahn's. CDI 4435 (V: DISPLAY_SERPENT, the green serpent x1.5, 13.5 yd long; "his
  Serpent Form model scaled up") under the ghost look 219578. Normal: level 20 elite with his HealthModifier (the pool
  mirrors the percent). Heroic: WP-H's heroic copy (level 60, 200,000, DamageModifier 0) is requested in the D3 report;
  until it exists the script sets the level and the health itself (logged "serpent-heroic-fallback").
- 301771 Waking Light: the heroic door back's look, an invisible stalker in phase 2 wearing the silver pillar (219577,
  SV 7402). KIT_HELPER; no script, no heroic template.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell. The kick table (s7 #28 A): Healing
Touch is his one kickable cast (Nature, InterruptFlags 15, silence); Lightning Bolt (Nature), Druid's Slumber (Shadow,
the stock school) and the serpent's rear are InterruptFlags 0 and PreventionType 0. Venom is Poison (a dispel reward);
the terrors are not dispellable (NO_IMMUNITIES too: a later beat needs them, rule 27).

  219560  Serpent Strike        CB2 every lane (the dream's, the shimmer, the merged): resolve copy, Nature
  219561  Serpent Strike        CB2 the serpent's 3 s rear (a bar the dreamers see; never kickable)
  219562  Recoil                CB3 both bodies +25% damage taken, 6 s (SV 90554)
  219563  The Serpent Comes Through  CB5 the merge's look on him (SV 813); the script sets CDI 4435
  219564  Venom                 CB5 normal: his bites, 1% of the tank row a second a stack, 10 s, 5 stacks, Poison
  219565  Venom                 CB2 heroic: the strike's rider, 5% a second, 10 s, Poison
  219566  Waking Nightmare      CB10 heroic: the awake terror, 1% a second a stack, no cap (SV 90554)
  219567  Deep Terrors          CB10 heroic: the dream terror, 1% a second a stack, no cap (SV 94007)
  219568  Shudder               CB11 heroic: 5% to everyone, both worlds: resolve copy, Shadow
  219569  Shudder               look: the shake (SV 8083) on both bodies
  219570  Twin Death            look: a body rises at 30% (SV 344)
  219571  One Soul              CB9 heroic: +10% damage done a stack, both bodies (SV 90554)
  219572  Healing Touch         CB6 the 2.5 s kickable bar (a copy of 5187: SV 58)
  219573  Healing Touch         CB6 the heal (instant, the amount by script; SV 58)
  219574  Lightning Bolt        CB7 the 3 s bar at his victim (a copy of 9532: SV 173); not kickable
  219575  Lightning Bolt        CB7 its hit: resolve copy, Nature
  219576  Druid's Slumber       CB4 the 2.5 s portal bar (Shadow, never kickable; SV 87, cast hands only)
  219577  Waking Light          look: the pillar on the Waking Light's stalker (SV 7402)
  219578  Dream Serpent         look: the ghost on the serpent (SV 14991)
  219579-219619 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    cast_bar,
    self_visual,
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
    HEALTH_MODIFIER,
    IMMUNITY_BOSS_STUN,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_BEAST,
    TYPE_NOT_SPECIFIED,
    boss_binding,
    heroic_entry,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    CB_BOLT,
    CB_HEAL,
    CB_MERGE,
    CB_ONE_SOUL,
    CB_RECOIL,
    CB_RISE,
    CB_SHUDDER,
    CB_TERROR_AWAKE,
    CB_TERROR_DREAM,
    CB_VENOM,
    CB_WAKING_LIGHT,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_SERPENT,
    DW_CAST,
    DW_GHOST,
)

_D3 = 'Wailing Caverns build WP-D3 (Lord Cobrahn)'

# --- constants (CobrahnLogic.h; lib/test_wailing_caverns_cobrahn.py pins each against the header) --------------------

COBRAHN = 3669
NPC_DREAM_SERPENT = 301770
NPC_WAKING_LIGHT = 301771
GO_WAKING_LIGHT = 301547            # the rev's gameobject_template (the green door, GODI 90071, in the dream)
HELPER_LEVEL = 20

SPELL_SERPENT_STRIKE = 219560
SPELL_SERPENT_REAR = 219561
SPELL_RECOIL = 219562
SPELL_SERPENT_FORM = 219563
SPELL_VENOM_BITE = 219564
SPELL_VENOM_STRIKE = 219565
SPELL_WAKING_NIGHTMARE = 219566
SPELL_DEEP_TERRORS = 219567
SPELL_SHUDDER = 219568
SPELL_SHUDDER_LOOK = 219569
SPELL_TWIN_RISE = 219570
SPELL_ONE_SOUL = 219571
SPELL_HEALING_TOUCH = 219572
SPELL_HEALING_TOUCH_HEAL = 219573
SPELL_LIGHTNING_BOLT = 219574
SPELL_LIGHTNING_BOLT_HIT = 219575
SPELL_DRUIDS_SLUMBER = 219576
SPELL_WAKING_LIGHT_LOOK = 219577
SPELL_DREAM_SERPENT_LOOK = 219578
COBRAHN_SPELLS = (219560, 219619)       # WailingCavernsRework.h kSpellsCobrahn

REAR_MS = 3000                      # Tune::kRearMs
HEAL_CAST_MS = 2500                 # Tune::kHealCastMs
BOLT_CAST_MS = 3000                 # Tune::kBoltCastMs
SLUMBER_CAST_MS = 2500              # Tune::kSlumberCastMs
RECOIL_MS = 6000                    # Tune::kRecoilMs
RECOIL_PCT = 25                     # Tune::kRecoilPct
VENOM_BITE_HUNDREDTHS = 100         # Tune::kVenomBiteHundredths: 1% of the reference row (the tank row on the tank)
VENOM_BITE_MS = 10000               # Tune::kVenomBiteMs
VENOM_BITE_CAP = 5                  # Tune::kVenomBiteCap
VENOM_STRIKE_HUNDREDTHS = 500       # Tune::kVenomStrikeHundredths
VENOM_STRIKE_MS = 10000             # Tune::kVenomStrikeMs
TERROR_HUNDREDTHS = 100             # Tune::kTerrorHundredths
TERROR_CEILING = 255                # Tune::kTerrorCeiling: no cap (spec); the client's counter (rules 25, 48)
SOUL_PCT = 10                       # Tune::kSoulStepMul: +10% damage done a stack
SOUL_CEILING = 20                   # Tune::kSoulCeiling: a 100% gap
BOLT_RANGE_YD = 40.0

_INTERRUPT_FLAGS_KICKABLE = 15      # movement, pushback, interrupt, auto attack (the stock 5187 / 9532 value)
_PREVENTION_SILENCE = 1
_TARGET_UNIT_TARGET_ENEMY = 6
_DISPEL_POISON = 4
_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Wailing Caverns drops it (rule 3)
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # a finished cast leaves his swing timer alone (s3.5)
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_SCRIPT_EXACT = 'the boss script sets the exact amount (a percent of his or the serpent\'s own health)'
_REFFLAT_EXCLUDED = ('Wailing Caverns WP-D3: a percent of the reference row (hundredths in the value; heroic the same: '
                     'EffectMiscValueB 0) through the kit\'s spell_dungeon_refflat_periodic')
_PERCENT_EXCLUDED = 'Wailing Caverns WP-D3: a flat percent aura (damage taken or done), not a damage value'

# Stock icons (Spell.dbc SpellIconID of the named spell)
_ICON_LIGHTNING_BOLT = 62           # Lightning Bolt 9532
_ICON_HEALING_TOUCH = 962           # Healing Touch 5187
_ICON_SLUMBER = 44                  # Druid's Slumber 8040
_ICON_BITE = 1680                   # Bite 17253 (the serpent's strike)
_ICON_POISON = 68                   # Poison 13298, Venom Spit 6917
_ICON_FEAR = 98                     # Fear 6215 (Spell_Shadow_Possession): the waking terror
_ICON_PAIN = 234                    # Shadow Word: Pain 589: the dream's terror
_ICON_BLOOD_LINK = 3224             # Blood Link 72202: One Soul
_ICON_CAPTURE_SOUL = 9              # Capture Soul 21054: the rise

# The serpent neither calls nor answers assistance (rule 29) and gives no XP; never INSTANCE_BIND (it carries no loot).
_SERPENT_FLAGS_EXTRA = FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS | FLAGS_EXTRA_NO_XP

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

lord_cobrahn_3669 = creature_template_columns(COBRAHN, **boss_binding(COBRAHN))

dream_serpent_301770 = creature_template(
    NPC_DREAM_SERPENT, 'Dream Serpent', **{
        **KIT_CREATURE, 'type': TYPE_BEAST, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 1,
        'unit_class': 2, 'HealthModifier': HEALTH_MODIFIER[COBRAHN], 'DamageModifier': 0.0, 'detection_range': 0.0,
        'speed_walk': 1.0, 'speed_run': 1.0, 'CreatureImmunitiesId': IMMUNITY_BOSS_STUN, 'RegenHealth': 0,
        'flags_extra': _SERPENT_FLAGS_EXTRA, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0,
        'mingold': 0, 'maxgold': 0, 'ScriptName': 'npc_wc_dream_serpent',
        'difficulty_entry_1': heroic_entry(NPC_DREAM_SERPENT),
    },
)
creature_model(NPC_DREAM_SERPENT, display_id=DISPLAY_SERPENT)

waking_light_301771 = creature_template(
    NPC_WAKING_LIGHT, 'Waking Light', **{
        **KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1,
        'type': TYPE_NOT_SPECIFIED,
    },
)
creature_model(NPC_WAKING_LIGHT, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _must_land_bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, icon: int,
                   visual: int, target: int = TARGET_UNIT_CASTER, range_yd: float = RANGE_SELF):
    """A bar that must land (s7 #28 A, rule 83): InterruptFlags 0 and PreventionType 0, so neither a kick nor a
    silence stops it; DefenseType 0 (no haste shortens it); no effect of its own (the script lands the mechanic at its
    end); his swing timer is left alone. D1's shape."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=0, SpellVisualID_1=visual, **_RAW_BAR)
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _percent_dot(spell_id: int, name: str, school: School, hundredths: int, duration_ms: int, stacks: int, *,
                 dispel: int, visual: int, icon: int, desc: str, aura_desc: str, notes: str, attributes: int):
    """A percent damage over time (SPELL_AURA_PERIODIC_DAMAGE, a tick a second): each stack deals `hundredths` of the
    reference row (the tank row on the tank) through the kit's spell_dungeon_refflat_periodic, which multiplies by the
    stack count; CumulativeAura `stacks` (0: one application, refreshed). Applied by the boss script (AddStacks, or the
    registry's rider: TARGET_UNIT_TARGET_ANY). Ignores caster modifiers; leaving the map drops it."""
    s = spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=hundredths - 1,
                        die_sides=1, amplitude=1000, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_REFFLAT_EXCLUDED)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, CumulativeAura=stacks, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                              AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )
    scripted_by(s, _REFFLAT_PERIODIC)
    return s


def _look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A State look a unit wears on itself for its life (the Venoxis `_look` shape): a DUMMY aura, no dispel,
    DO_NOT_DISPLAY."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- CB2 Serpent Strike and CB3 the stagger --------------------------------------------------------------------------

serpent_strike_219560 = resolve_copy(
    SPELL_SERPENT_STRIKE, 'Serpent Strike', School.NATURE, 'The Dream Serpent strikes down its lane.',
    f'{_D3}, CB2: every 10 s the serpent rears (219561) and strikes an 8 yd lane from its spot through a random player '
    'of either world (the tank included) to the cavern\'s wall: the dream\'s lane drawn the whole 3 s rear (tag 670, '
    'dream only), the awake one the last 1.5 s (tag 671, the shimmer, awake only); both land together, 30% (heroic 60% '
    'x One Soul) of the reference row, the tank row on the tank, and Weakened; heroic leaves Venom (219565). With '
    'nobody dreaming on heroic it strikes twice as often. After the normal merge: a plain lane from him, 2 s, 40% + '
    'Weakened (tag 672); also the hard mode\'s echo (CobrahnLogic.h kSerpentEcho, D9H). A copy of the resolve spell '
    '(Nature).',
    icon=_ICON_BITE)

serpent_rear_219561 = cast_bar(
    SPELL_SERPENT_REAR, 'Serpent Strike', REAR_MS, 'The Dream Serpent rears to strike.',
    f'{_D3}, CB2: the serpent\'s 3 s rear, cast by the Dream Serpent 301770 on itself (its emote state 474, anim 52, '
    'is the pose). The bar only: the lanes run on the script\'s clock (a refused bar is logged, the strike still '
    'comes). Never kickable (InterruptFlags 0; the kick table: the rear must land unless staggered: 180 / 3,750 damage '
    'to the serpent inside it cancels the strike).',
    icon=_ICON_BITE, school=School.NATURE)

recoil_219562 = spell(
    id=SPELL_RECOIL, name='Recoil', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=RECOIL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=RECOIL_PCT,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_PERCENT_EXCLUDED)],
    spell_icon_id=_ICON_SLUMBER,
    notes=f'{_D3}, CB3: a staggered strike: each body casts it on itself (triggered), +25% damage taken from every '
          'school for 6 s (normal: both feed the one pool). Not dispellable or purgeable. V: CB_RECOIL (SV 90554, the '
          'red State).',
    raw_overrides=kit_raw('', 'Damage taken increased by $s1%.', instant=True, SpellVisualID_1=CB_RECOIL,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- CB5 the merge (normal) ------------------------------------------------------------------------------------------

serpent_form_219563 = self_visual(
    SPELL_SERPENT_FORM, 'The Serpent Comes Through', CB_MERGE,
    f'{_D3}, CB5: the normal merge at 30% (Cobrahn Serpent Form 7965\'s SV 813, DruidMorph_Impact_Base), cast on '
    'himself; the script then sets the serpent\'s display (CDI 4435) and restores his own on a reset. Look only: no '
    'stock damage or attack speed change (designer question).',
    icon=_ICON_BITE, school=School.NATURE)

venom_bite_219564 = _percent_dot(
    SPELL_VENOM_BITE, 'Venom', School.NATURE, VENOM_BITE_HUNDREDTHS, VENOM_BITE_MS, VENOM_BITE_CAP,
    dispel=_DISPEL_POISON, visual=CB_VENOM, icon=_ICON_POISON, desc='Venom courses through you.',
    aura_desc='$o1 Nature damage over $d a stack.',
    notes=f'{_D3}, CB5: after the normal merge each of his landed bites on his victim adds a stack (the script), 1% of '
          'the tank row a second a stack for 10 s, 5 stacks at most (cap 5: CumulativeAura). Poison: a cure is the '
          'reward (the descriptor\'s dispel list). Replaces Poison Proc 3616 / Poison 744. V: CB_VENOM (SV 10683, the '
          'green State).',
    attributes=ATTR0_AURA_IS_DEBUFF)

venom_strike_219565 = _percent_dot(
    SPELL_VENOM_STRIKE, 'Venom', School.NATURE, VENOM_STRIKE_HUNDREDTHS, VENOM_STRIKE_MS, 0,
    dispel=_DISPEL_POISON, visual=CB_VENOM, icon=_ICON_POISON, desc='Venom courses through you.',
    aura_desc='$o1 Nature damage over $d.',
    notes=f'{_D3}, CB2 heroic: a Serpent Strike that lands leaves it on everyone it hits, in either world (the '
          'registry\'s rider): 5% of the reference row a second for 10 s (the tank row on the tank), one application '
          'refreshed. Poison: a cure is the reward (heals and cures never cross worlds). V: CB_VENOM (SV 10683).',
    attributes=ATTR0_AURA_IS_DEBUFF)

# --- heroic: CB10 the terrors, CB11 Shudder, CB8 the rise, CB9 One Soul ----------------------------------------------

waking_nightmare_219566 = _percent_dot(
    SPELL_WAKING_NIGHTMARE, 'Waking Nightmare', School.SHADOW, TERROR_HUNDREDTHS, -1, TERROR_CEILING,
    dispel=0, visual=CB_TERROR_AWAKE, icon=_ICON_FEAR, desc='The waking world will not let you stay.',
    aura_desc='$o1 Shadow damage a second a stack. Cross into the dream to shake it.',
    notes=f'{_D3}, CB10 heroic: every 5 s a player stays awake (the script, each player\'s own clock) adds a stack, 1% '
          'of the reference row a second a stack; no cap (the technical ceiling 255, the client counter: logged). A '
          'crossing (either door) removes it. Not dispellable, NO_IMMUNITIES (a later beat needs it, rule 27). V: '
          'CB_TERROR_AWAKE (SV 90554, red).',
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES)

deep_terrors_219567 = _percent_dot(
    SPELL_DEEP_TERRORS, 'Deep Terrors', School.SHADOW, TERROR_HUNDREDTHS, -1, TERROR_CEILING,
    dispel=0, visual=CB_TERROR_DREAM, icon=_ICON_PAIN, desc='The dream will not let you stay.',
    aura_desc='$o1 Shadow damage a second a stack. Step into the Waking Light to shake it.',
    notes=f'{_D3}, CB10 heroic: as Waking Nightmare, for a player in the dream. Two looks for two worlds: V '
          'CB_TERROR_DREAM (SV 94007, Dire Maul\'s shadow dots).',
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES)

shudder_219568 = resolve_copy(
    SPELL_SHUDDER, 'Shudder', School.SHADOW, 'Both worlds shudder as someone crosses between them.',
    f'{_D3}, CB11 heroic: every crossing (the portal or the Waking Light, a bot\'s too) hits everyone of the fight in '
    'both worlds for 5% of the reference row (the tank row on the tank), no Weakened (tag 674: a RunOut on exactly '
    'those players, its resolve caster in phase 3). A copy of the resolve spell (Shadow).',
    icon=_ICON_FEAR)

shudder_look_219569 = self_visual(
    SPELL_SHUDDER_LOOK, 'Shudder', CB_SHUDDER,
    f'{_D3}, CB11: the shake (V: CB_SHUDDER, SV 8083) cast by each body at a crossing. Look only.',
    icon=_ICON_FEAR, school=School.SHADOW)

twin_rise_219570 = self_visual(
    SPELL_TWIN_RISE, 'Twin Death', CB_RISE,
    f'{_D3}, CB8 heroic: a body down for 10 s while the other stood rises at 30% (V: CB_RISE, SV 344, '
    'Resurrection_Low_Base), with the emote line 5. Look only.',
    icon=_ICON_CAPTURE_SOUL, school=School.NATURE)

one_soul_219571 = spell(
    id=SPELL_ONE_SOUL, name='One Soul', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=SOUL_PCT,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_PERCENT_EXCLUDED)],
    spell_icon_id=_ICON_BLOOD_LINK,
    notes=f'{_D3}, CB9 heroic: on both bodies, one stack per 5% between their health (reasserted every second, rule '
          '25; 20 stacks at a full gap): +10% damage done a stack (his melee); the script multiplies his percent hits '
          '(Serpent Strike, Lightning Bolt: they ignore caster modifiers) and the strike\'s speed by 1 + 0.1 a stack. '
          'Not dispellable or purgeable. V: CB_ONE_SOUL (SV 90554).',
    raw_overrides=kit_raw('', 'Damage dealt increased by $s1%.', instant=True, CumulativeAura=SOUL_CEILING,
                          SpellVisualID_1=CB_ONE_SOUL, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- CB6 Healing Touch, CB7 Lightning Bolt, CB4 Druid's Slumber ------------------------------------------------------

healing_touch_219572 = spell(
    id=SPELL_HEALING_TOUCH, name='Healing Touch', school=School.NATURE, dispel=0, mechanic=0,
    cast_time_ms=HEAL_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_HEALING_TOUCH,
    notes=f'{_D3}, CB6: a copy of 5187 (rule 84): from 12 s every 20 s, a 2.5 s bar on himself (the druid body; on '
          'normal never after the merge). Landed, the script heals (219573): normal 5% of his max health (the pool), '
          'heroic the standing body with less health 10% of its own. Kickable (InterruptFlags 15, silence) and on the '
          'descriptor\'s interrupt list (priority 1): normal a reward, heroic expected (s7 #28 A). Nature: a kick '
          'locks his Lightning Bolt too, never Druid\'s Slumber (Shadow). SV 58 (CB_HEAL).',
    raw_overrides=kit_raw('Heals the caster or his other body.', InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=0, SpellVisualID_1=CB_HEAL, **_RAW_BAR),
)

healing_touch_heal_219573 = spell(
    id=SPELL_HEALING_TOUCH_HEAL, name='Healing Touch', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_HEALING_TOUCH,
    notes=f'{_D3}, CB6: the landed Healing Touch: the healed body casts it on itself (triggered) with the amount '
          '(normal 5% of his max into the pool, about 1,600; heroic 10% of the lower body\'s, 20,000). Not a cast '
          'anyone can kick (the bar 219572 is). IGNORE_CASTER_MODIFIERS (the amount is exact). SV 58 (CB_HEAL).',
    raw_overrides=kit_raw('Heals the caster.', instant=True, InterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=CB_HEAL, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

lightning_bolt_219574 = _must_land_bar(
    SPELL_LIGHTNING_BOLT, 'Lightning Bolt', School.NATURE, BOLT_CAST_MS, 'Hurls a bolt of lightning at an enemy.',
    f'{_D3}, CB7: a copy of 9532 (rule 84): a 3 s bar at his victim (a player), from 2 s and every 6 s from a cast\'s '
    'start, between his other bars (the druid body; none after the normal merge); he melees between casts. Not '
    'kickable (s7 #28 A: Healing Touch is his one kick). Landed, the script hits the target with 219575. SV 173 '
    '(CB_BOLT).',
    icon=_ICON_LIGHTNING_BOLT, visual=CB_BOLT, target=_TARGET_UNIT_TARGET_ENEMY, range_yd=BOLT_RANGE_YD)

lightning_bolt_hit_219575 = resolve_copy(
    SPELL_LIGHTNING_BOLT_HIT, 'Lightning Bolt', School.NATURE, 'A bolt of lightning strikes you.',
    f'{_D3}, CB7: the landed bolt: 8% (heroic 16% x One Soul) of the tank row on the tank (s7 #29 A, a guess retuned '
    'after the clears), the non-tank row on anyone else, no Weakened (tag 673). Never on a dreamer (it crossed during '
    'the bar: no hit). A copy of the resolve spell (Nature).',
    icon=_ICON_LIGHTNING_BOLT)

druids_slumber_219576 = _must_land_bar(
    SPELL_DRUIDS_SLUMBER, "Druid's Slumber", School.SHADOW, SLUMBER_CAST_MS, 'Opens a door into the dream.',
    f'{_D3}, CB4 normal: a copy of 8040 (rule 84) that sleeps nobody: the 2.5 s bar with his emote (line 1); at its '
    'end the Dream Portal opens 15 yd north of his spawn (-136.1, 414.4, -71.9; s7 #20 A) through the kit\'s '
    'DreamFight (FangLordDream.h: 1 place, from 15 s, every 30 s; open 10 s, the dream 20 s). Heroic has no bar: the '
    'door is open from the pull. Never interruptible (rule 83, ruling 14): InterruptFlags 0, PreventionType 0, Shadow '
    '(the stock school), so Healing Touch\'s Nature lockout never touches it (rule 26). SV 87 (DW_CAST: cast hands '
    'only).',
    icon=_ICON_SLUMBER, visual=DW_CAST)

# --- looks on the helpers --------------------------------------------------------------------------------------------

waking_light_look_219577 = _look(
    SPELL_WAKING_LIGHT_LOOK, 'Waking Light', CB_WAKING_LIGHT,
    f'{_D3}, CB4 heroic: the Waking Light\'s silver pillar (V: CB_WAKING_LIGHT, SV 7402 MoonBeam_Impact_Base, 7 yd '
    'wide, 20 yd tall), worn by its stalker 301771 in the dream on the portal\'s spot. The click is the GO 301547.',
    icon=_ICON_SLUMBER)

dream_serpent_look_219578 = _look(
    SPELL_DREAM_SERPENT_LOOK, 'Dream Serpent', DW_GHOST,
    f'{_D3}, CB1: the ghost on the Dream Serpent 301770 (V: DW_GHOST, SV 14991, Dream State\'s green ghost: "CDI 4435 '
    'under the ghost aura"). Look only; never Fitful Dream\'s SV 12437.',
    icon=_ICON_SLUMBER)
