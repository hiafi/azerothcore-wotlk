"""
Maraudon build D2, Razorlash (12258) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D2, s3.6; build spec
docs/dungeons/maraudon-rework.md). WP-D2 owns this file: its spells sit in 222370-222439, its creatures in 302038-302045
(modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h). The C++ names the same ids at the same offsets
(RazorlashLogic.h); lib/test_mara_razorlash.py checks both.

- 12258 Razorlash: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity 1972, INSTANCE_BIND with both assist flags, detection 12): warrior 46 base 1,919 x 104.221 = 200,001; the
  stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never declare it
  twice): a WP adds its columns to this call. The D2 rev (rev_razorlash_maraudon.sql) drops his stock SmartAI row
  (Cleave 40504, now the script's copy 222379), his template spells (12787, 40504, 15976) and his addon aura (Puncture
  21911, s10 #16 A), and adds his two boss emotes.
- 302038 Hedgeroot: the root at each hedge's middle (npc_razorlash_hedgeroot): rooted, passive, no attacks; 3,000
  health (warrior 46 base 1,919 x 1.564 = 3,002; the script sets 3,000 / heroic 9,000 through Flex::SetHealth until
  WP-H mints its heroic template: s3.6 heroic 9,000). Its death wilts the hedge. Faction 16 as Razorlash, an elemental
  (Constrictor Vine CDI 12348), no loot, no XP.
- 302039 Razor Hedge: a hedge body (kit helper, CDI 28634, the Dire Maul Thorn Bindings wall): one per 6 yd of a hedge,
  turned across its line.
- 302040 Lash Stalker: the Lash beam's ends (kit helper, the invisible stalker).

Spells (222370-222379):
  222370  Lash               the registry Line's hit (resolve copy, Nature): 40% (heroic 70%) + Weakened
  222371  Lash               the vine look: a channel (DUMMY aura on the far stalker) through the 2 s warning, SV 94006
  222372  Lacerated          the hedge's bleed: 20% (heroic 40%) of the reference row over 6 s a stack, stacking
  222373  Bristle            the pulse hit: 1.5% (heroic 2%) per living hedge (script base point)
  222374  Bristle            each Hedgeroot's flung thorns (SV 6159)
  222375  Reap               the 3 s bar (not kickable)
  222376  Reap               the registry cone's hit (resolve copy, Nature): 50% (heroic 90%)
  222377  Reap               the sweep on him as it lands (SV 94172, V mints it)
  222378  Iron Roots         a Hedgeroot's lasting roots (SV 13603)
  222379  Cleave             a copy of Cleave 40504 (rule 84): 110% weapon damage, up to 3 targets

Visual ids are VISUALS-REPORT's picks (V has not run): local constants here, the same names V's _visuals.py RAZORLASH
block will carry (the D2 report's shared-file request).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    heroic_entry,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    self_visual,
)

_D2 = 'Maraudon build WP-D2 (Razorlash)'

RAZORLASH = 12258
NPC_HEDGEROOT = 302038
NPC_HEDGE_BODY = 302039
NPC_LASH_STALKER = 302040

SPELL_LASH = 222370
SPELL_LASH_BEAM = 222371
SPELL_LACERATED = 222372
SPELL_BRISTLE = 222373
SPELL_BRISTLE_LOOK = 222374
SPELL_REAP_BAR = 222375
SPELL_REAP = 222376
SPELL_REAP_LOOK = 222377
SPELL_ROOT_LOOK = 222378
SPELL_CLEAVE = 222379
SPELLS_USED = 10

# VISUALS-REPORT picks (V's _visuals.py RAZORLASH block when V runs: LASH, HEDGE_CDI, HEDGEROOT_CDI, ROOTS, VOLLEY,
# REAP, BODY_CDI; the stalker is the shared invisible stalker).
RL_LASH = 94006                     # the Dire Maul vine channel (CHAIN 818 Beam_VineGreen), shipped
RL_HEDGE_CDI = 28634                # Roots_Brown, the Dire Maul Thorn Bindings wall (0.47 x 6.03 x 5.17 yd)
RL_HEDGEROOT_CDI = 12348            # Constrictor Vine
RL_ROOTS = 13603                    # Iron Roots
RL_VOLLEY = 6159                    # Thorn Volley 21748
RL_REAP = 94172                     # new: Cleave_Cast_Base at about x4 (V mints it)
DISPLAY_INVISIBLE_STALKER = 11686

# The C++ Tune (RazorlashLogic.h); the DT test reads both.
LASH_WARN_MS = 2000                 # Tune::kLashWarnMs
LACERATED_HUNDREDTHS = (333, 667)   # Tune::kLaceratedHundredths: 20% / 40% over 6 ticks
LACERATED_MS = 6000                 # Tune::kLaceratedMs
LACERATED_TICK_MS = 1000            # Tune::kLaceratedTickMs
LACERATED_STACKS = 255              # Tune::kLaceratedStacks (no design cap: the client's counter)
REAP_CAST_MS = 3000                 # Tune::kReapCastMs
CLEAVE_WEAPON_PCT = 110             # Tune::kCleaveWeaponPct
CLEAVE_TARGETS = 3

LEVEL = 46
HEDGEROOT_HEALTH_MODIFIER = 1.564   # warrior 46 base 1,919 x 1.564 = 3,002 (s3.6: 3,000)

FACTION_MONSTER = 16                # Razorlash's own faction

TEXTS = [
    boss_emote(0, '%s rears back, every lash spread wide!'),
    boss_emote(1, "%s's hedges are growing."),
]
TEXT_COMMENT = 'Razorlash (Maraudon build D2)'

_MECHANIC_BLEED = 15
_ATTR1_IS_CHANNELED = 0x00000004            # SPELL_ATTR1_IS_CHANNELED (the vine beam)
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_DEFENSE_MELEE = 2
_PREVENTION_PACIFY = 2
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_REFFLAT_EXCLUDED = (f'{_D2}: a percent of the reference row (hundredths in the value, heroic in EffectMiscValueB) '
                     'through the kit\'s spell_dungeon_refflat_periodic')
_SCRIPT_BASE_POINT = f'{_D2}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_HIT_RAW = {k: v for k, v in RESOLVE_RAW.items() if k != 'CastingTimeIndex'}

# Stock icons (stock Spell.dbc): Lash 59678 icon 213; Thorn Volley 21748 icon 168; Iron Roots 64229 icon 3759; Cleave
# 40504 icon 277; Rend (a bleed) 13445 icon 245.
_ICON_LASH = 213
_ICON_THORNS = 168
_ICON_ROOTS = 3759
_ICON_CLEAVE = 277
_ICON_BLEED = 245
_SV_CLEAVE = 219                    # Cleave 40504's stock look


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _helper() -> dict:
    return {**kit_helper(kit_creature(faction=FACTION_MONSTER, type=TYPE_NOT_SPECIFIED)), 'minlevel': LEVEL,
            'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'ScriptName': ''}


# --- the units --------------------------------------------------------------------------------------------------------

razorlash_12258 = creature_template_columns(RAZORLASH, **boss_binding(RAZORLASH))

hedgeroot_302038 = creature_template(
    NPC_HEDGEROOT, 'Hedgeroot',
    **{**kit_creature(faction=FACTION_MONSTER, type=TYPE_ELEMENTAL), 'minlevel': LEVEL, 'maxlevel': LEVEL,
       'rank': 0, 'unit_class': 1, 'unit_flags': 0, 'DamageModifier': 0.0,
       'HealthModifier': HEDGEROOT_HEALTH_MODIFIER, 'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0,
       'skinloot': 0, 'mingold': 0, 'maxgold': 0,
       'flags_extra': FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
       'ScriptName': 'npc_razorlash_hedgeroot', **_heroic_column(NPC_HEDGEROOT)},
)
creature_model(NPC_HEDGEROOT, display_id=RL_HEDGEROOT_CDI)

hedge_body_302039 = creature_template(NPC_HEDGE_BODY, 'Razor Hedge', **_helper())
creature_model(NPC_HEDGE_BODY, display_id=RL_HEDGE_CDI)

lash_stalker_302040 = creature_template(NPC_LASH_STALKER, 'Lash Stalker', **_helper())
creature_model(NPC_LASH_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Lash -------------------------------------------------------------------------------------------------------------

lash_222370 = resolve_copy(
    SPELL_LASH, 'Lash', School.NATURE, 'A vine slams down along the line.',
    f'{_D2}: the registry Line\'s hit (3 yd wide, from his spot through a random player, 45 yd or to the wall, 2 s '
    'warning, tag 1220): 40% (heroic 70%) of the reference row and Weakened. A copy of the mod-boss-mechanics resolve '
    'spell (Nature).',
    icon=_ICON_LASH,
)

lash_beam_222371 = spell(
    id=SPELL_LASH_BEAM, name='Lash', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_DO_NOT_DISPLAY,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=LASH_WARN_MS + 500,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_LASH,
    notes=f'{_D2}: the vine raised over the Lash line through its 2 s warning: a channel (DUMMY aura on the far '
          'stalker) the Lash Stalker 302040 at his spot casts (triggered) at the one at the line\'s end; both despawn '
          'as it lands. V RL_LASH = SV 94006 (the Dire Maul vine channel, CHAIN 818 Beam_VineGreen), not Lash '
          '59678\'s SV 9256 (a black smoke beam to the target only, VISUALS-REPORT). The BM Line is the hitbox; this '
          'is the look only.',
    raw_overrides=kit_raw(CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=RL_LASH, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Razor Hedge ------------------------------------------------------------------------------------------------------

lacerated_222372 = spell(
    id=SPELL_LACERATED, name='Lacerated', school=School.NATURE, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=LACERATED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=LACERATED_HUNDREDTHS[0], die_sides=0, amplitude=LACERATED_TICK_MS,
                    mechanic=_MECHANIC_BLEED, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_REFFLAT_EXCLUDED)],
    spell_icon_id=_ICON_BLEED,
    notes=f'{_D2}: the hedge\'s bleed. A touch (the script\'s 200 ms swept poll) adds a stack, at most one a second '
          '(standing inside: one a second), cast (triggered) by Razorlash; each stack ticks 3.33% (heroic 6.67%: '
          'EffectMiscValueB) of the reference row every 1 s for 6 s (20% / 40% a stack, the tank row on the tank) '
          'through spell_dungeon_refflat_periodic; a new stack refreshes the duration. No Weakened (damage over '
          'time). Nature (rule 2: no armor on a per-stack tick), a bleed, not dispellable; no stack cap (the '
          'counter\'s 255). Removed when the fight ends.',
    raw_overrides=kit_raw('Cut by razor thorns.', aura_text('Bleeding from razor thorns.'), instant=True,
                          CumulativeAura=LACERATED_STACKS, EffectMiscValueB_1=LACERATED_HUNDREDTHS[1],
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(lacerated_222372, _REFFLAT_PERIODIC)

# --- Bristle ----------------------------------------------------------------------------------------------------------

bristle_222373 = spell(
    id=SPELL_BRISTLE, name='Bristle', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BASE_POINT)],
    spell_icon_id=_ICON_THORNS,
    notes=f'{_D2}: every 5 s each living hedge flings thorns at everyone: one hit per fight player of 1.5% (heroic '
          '2%) of the reference row per living hedge (no cap on either difficulty), cast (triggered) by Razorlash with '
          'the base point the script computes (RefFlatOn: the tank row on the tank). Nature. The look is each '
          'Hedgeroot\'s 222374.',
    raw_overrides=kit_raw('Thorns fling from every hedge.', **_SCRIPT_HIT_RAW),
)

bristle_look_222374 = self_visual(
    SPELL_BRISTLE_LOOK, 'Bristle', RL_VOLLEY,
    f'{_D2}: each Hedgeroot\'s flung thorns as Bristle pulses. V RL_VOLLEY = Thorn Volley 21748\'s SV 6159.',
    icon=_ICON_THORNS, school=School.NATURE,
)

# --- Reap -------------------------------------------------------------------------------------------------------------

reap_bar_222375 = cast_bar(
    SPELL_REAP_BAR, 'Reap', REAP_CAST_MS, 'Rears back to sweep every lash wide.',
    f'{_D2}: the 3 s bar (the emote "rears back, every lash spread wide!") toward a random player, the tank '
    'included; the 120 degree 25 yd registry cone (tag 1222) is locked on its aim as the bar starts. Not '
    'interruptible (the cone is the warning). Never starts within 3 s of a Lash.',
    icon=_ICON_LASH, school=School.NATURE,
)

reap_222376 = resolve_copy(
    SPELL_REAP, 'Reap', School.NATURE, 'Every lash sweeps the cone.',
    f'{_D2}: the registry cone\'s hit (120 degrees, 25 yd, tag 1222): 50% (heroic 90%) of the reference row, no '
    'Weakened (a large hit). A copy of the mod-boss-mechanics resolve spell (Nature).',
    icon=_ICON_LASH,
)

reap_look_222377 = self_visual(
    SPELL_REAP_LOOK, 'Reap', RL_REAP,
    f'{_D2}: the sweep on him as the Reap lands. V RL_REAP = SV 94172, a new copy of Cleave_Cast_Base at about x4 '
    '(VISUALS-REPORT: the stock crescent is 2.2 yd); V mints it in patch-M. Look only.',
    icon=_ICON_LASH, school=School.NATURE,
)

# --- the Hedgeroot ----------------------------------------------------------------------------------------------------

root_look_222378 = spell(
    id=SPELL_ROOT_LOOK, name='Iron Roots', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ROOTS,
    notes=f'{_D2}: a Hedgeroot\'s lasting roots (it casts it on itself at spawn; the script roots it). V RL_ROOTS = '
          'Iron Roots 64229\'s SV 13603. Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=RL_ROOTS, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Cleave -----------------------------------------------------------------------------------------------------------

cleave_222379 = spell(
    id=SPELL_CLEAVE, name='Cleave', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=5.0, duration_ms=0,
    effects=[Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=CLEAVE_WEAPON_PCT,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, chain_targets=CLEAVE_TARGETS)],
    spell_icon_id=_ICON_CLEAVE,
    notes=f'{_D2}: a copy of the stock Cleave 40504 (rule 84; kept, s3.5): 110% weapon damage on his victim and up to '
          '2 more beside it, every 7 to 11 s (the script; the stock SmartAI row goes in the D2 rev). Melee, pacify '
          'prevents it. Stock look SV 219.',
    raw_overrides=kit_raw('Inflicts $s1% weapon damage to an enemy and its nearest allies.', instant=True,
                          DefenseType=_DEFENSE_MELEE, PreventionType=_PREVENTION_PACIFY,
                          SpellVisualID_1=_SV_CLEAVE),
)
