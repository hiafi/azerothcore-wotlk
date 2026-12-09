"""
Wailing Caverns build D4, Lord Pythas (3670) (.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md
s3.5 D4 digest and the kick table, s3.6, s3.8, s3.9 rows 1 and 5, s3.10 PY, s7 #12 A, #21 A, #28 A; build spec
docs/dungeons/wailing-caverns-rework.md "## Lord Pythas"). WP-D4 owns this file: its spells (the slice 219620-219669,
kSpellsPythas of modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h; the C++ names are PythasLogic.h
PythasSpells, pinned both sides by tests/wailing_caverns_pythas_test.cpp and lib/test_wailing_caverns_pythas.py), its
helpers 301775-301777 and the binding below. His texts and the two Lightning Rod GO templates are the core SQL rev
rev_lord_pythas_wailing_caverns.sql; S0's rev drops his stock SmartAI (Healing Touch is removed: ruling 35).

- 3670 Lord Pythas: WP-S0's binding (boss_columns: boss_lord_pythas_rework, SmartAI off, HealthModifier 62.36 = 27,002
  on the level 20 paladin base 433, stun immunity 1977, INSTANCE_BIND with both assist flags, detection 12), unchanged:
  the DamageModifier and the 2 s swing stay stock (s3.6; his swing is the storm's clock). Heroic 380,000 is WP-H's
  override.
- 301775 Rod Anchor: the planted rod's foot in the waking world (phase 1): the rod's orbs (219633), the strike looks and
  the heroic overload's blast. KIT_HELPER; no script, no heroic template.
- 301776 Storm Cloud: the cloud's stalker in the dream (phase 2) over the rod (219632, SV 8999). KIT_HELPER.
- 301777 Storm Disc: a circle's ground, the lightning disc (V: SHIPPED_LIGHTNING_DISC_DISPLAY 90832) the script scales
  to the circle (DiscScale = radius / 4.8: 5 yd, the overload's 15 yd) and puts in phase 3 (both worlds), 2 (the heroic
  dream's extras) or 1 (the overload); it casts the strike's look at the landing. KIT_HELPER.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (Nature). The kick table (s7 #28 A): no
kickable cast on this boss; Druid's Slumber (Shadow, the stock school), the Thunderclap wind-up, Storm Leap and the Eye
of the Storm are InterruptFlags 0 and PreventionType 0, so a kick or a silence never stops them (rule 83 for the
Slumber). The Thunderclap slow is Magic (a dispel is the reward); nothing else of his is dispellable.

  219620  Gathering Storm       PY1 a stack a swing, landed or thrown (CumulativeAura 3), SV 90800 (a hand glow)
  219621  Gathering Storm       PY1 the orbs from the second stack (SV 37)
  219622  Thunderstorm          PY1 a 5 yd circle's landing: resolve copy
  219623  Charged Ground        PY1 heroic: the circle's 5 s ground, 20% a second: resolve copy
  219624  Thunderstorm          look: the strike at a landing (SV 90702) on the circle's disc
  219625  Thunderclap           PY2 the 2 s wind-up bar (SV 145, a copy of 8147's look); not kickable
  219626  Thunderclap           PY2 the clap, 10 yd round him: resolve copy
  219627  Thunderclap           PY2 the rider: 6 s, -40% movement, -43% attack speed, Magic (8147's numbers)
  219628  Druid's Slumber       PY3 the 2.5 s portal bar (Shadow, never kickable; SV 87, cast hands only)
  219629  Lightning Bolt        PY5 the thrown swing (a copy of 9532: instant, a swing's damage by script, SV 173)
  219630  Plant the Rod         PY3 a dreaming human's 1 s use of the rod (go_wc_dwell_object)
  219631  Rod Planted           PY3 its hidden 2 s marker (the job's poll)
  219632  Storm Cloud           look: the cloud over the rod in the dream (SV 8999) on its stalker
  219633  Lightning Rod         look: the planted rod's orbs (SV 37) on its anchor
  219634  The Storm Never Ends  PY1 heroic: +5% attack speed a stack, a stack after every storm (CumulativeAura 255)
  219635  Rod Overload          PY3 heroic: the 15 yd blast after the rod's third storm: resolve copy
  219636  Storm Leap            PY2 heroic: the 1.5 s leap bar (the Bait's warning); not kickable
  219637  Storm Leap            look: the landing's dust (SV 12500) on him
  219638  Eye of the Storm      PY4 heroic: the 2.5 s spin bar; not kickable (the whirl is his emote state 382)
  219639  Eye of the Storm      PY4 heroic: the 6-25 yd donut round him: resolve copy
  219640-219669 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    MECHANIC_SNARE,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_binding,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    DW_CAST,
    PY_BOLT,
    PY_CLAP,
    PY_CLOUD,
    PY_LEAP,
    PY_STORM_ORBS,
    PY_STORM_STACK,
    PY_STRIKE,
    SHIPPED_LIGHTNING_DISC_DISPLAY,
)

_D4 = 'Wailing Caverns build WP-D4 (Lord Pythas)'

# --- constants (PythasLogic.h; lib/test_wailing_caverns_pythas.py pins each against the header) ----------------------

PYTHAS = 3670
ROD_ANCHOR = 301775                 # NPC_ROD_ANCHOR
STORM_CLOUD = 301776                # NPC_STORM_CLOUD
STORM_DISC = 301777                 # NPC_STORM_DISC
GO_LIGHTNING_ROD = 301549           # the rev's gameobject_template (in the dream, usable)
GO_PLANTED_ROD = 301550             # the rev's gameobject_template (waking world, not usable)
HELPER_LEVEL = 20

SPELL_GATHERING_STORM = 219620
SPELL_GATHERING_STORM_ORBS = 219621
SPELL_THUNDERSTORM = 219622
SPELL_CHARGED_GROUND = 219623
SPELL_STORM_STRIKE_LOOK = 219624
SPELL_THUNDERCLAP = 219625
SPELL_THUNDERCLAP_HIT = 219626
SPELL_THUNDERCLAP_SLOW = 219627
SPELL_DRUIDS_SLUMBER = 219628
SPELL_LIGHTNING_BOLT = 219629
SPELL_PLANT_THE_ROD = 219630
SPELL_ROD_PLANTED = 219631
SPELL_STORM_CLOUD = 219632
SPELL_ROD_CHARGE = 219633
SPELL_THE_STORM_NEVER_ENDS = 219634
SPELL_ROD_OVERLOAD = 219635
SPELL_STORM_LEAP = 219636
SPELL_STORM_LEAP_LAND = 219637
SPELL_EYE_OF_THE_STORM = 219638
SPELL_EYE_HIT = 219639
PYTHAS_SPELLS = (219620, 219669)    # WailingCavernsRework.h kSpellsPythas

SWINGS_PER_STORM = 3                # Tune::kSwingsPerStorm (Gathering Storm's CumulativeAura)
HASTE_PCT_PER_STORM = 5             # Tune::kHastePctPerStorm
HASTE_STACK_CEILING = 255           # Tune::kHasteStackCeiling (the client's counter; never reached)
CLAP_WINDUP_MS = 2000               # Tune::kClapWindupMs
CLAP_SLOW_MS = 6000                 # Tune::kClapSlowMs
CLAP_SLOW_MOVE_PCT = 40             # 8147: -40% movement
CLAP_SLOW_ATTACK_PCT = 43           # 8147: -43% attack speed
SLUMBER_CAST_MS = 2500              # Tune::kSlumberCastMs
ROD_USE_MS = 1000                   # Tune::kRodUseMs (the bots' held Soak matches)
ROD_MARKER_MS = 2000
LEAP_BAR_MS = 1500                  # Tune::kLeapBarMs
EYE_CAST_MS = 2500                  # Tune::kEyeCastMs
BOLT_RANGE_YD = 40.0
BOLT_SPEED = 24.0                   # 9532's missile speed

_DISPEL_MAGIC = 1
_INTERRUPT_MOVE_INTERRUPT = 13      # InterruptFlags: movement, the interrupt, the auto attack (no pushback)
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # a finished bar leaves his swing clock alone (s3.5)
_SCRIPT_EXACT = 'the boss script sets the exact amount (his swing\'s damage)'

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock client 2026-12-08)
_ICON_LIGHTNING_SHIELD = 19         # Lightning Shield 324
_ICON_LIGHTNING_BOLT = 62           # Lightning Bolt 9532
_ICON_CHAIN_LIGHTNING = 165         # Chain Lightning 421
_ICON_THUNDERCLAP = 199             # Thunderclap 8147
_ICON_SLUMBER = 44                  # Druid's Slumber 8040
_ICON_CHARGE = 457                  # Charge 100
_ICON_WHIRLWIND = 83                # Whirlwind 1680
_ICON_RAGE = 2024                   # Shamanistic Rage 30823
_ICON_EARTHBIND = 686               # Earthbind Totem 2484 (the rod)

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

lord_pythas_3670 = creature_template_columns(PYTHAS, **boss_binding(PYTHAS))


def _helper(entry: int, name: str, display: int):
    row = creature_template(
        entry, name, **{**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1},
    )
    creature_model(entry, display_id=display)
    return row


rod_anchor_301775 = _helper(ROD_ANCHOR, 'Rod Anchor', DISPLAY_INVISIBLE_STALKER)
storm_cloud_301776 = _helper(STORM_CLOUD, 'Storm Cloud', DISPLAY_INVISIBLE_STALKER)
storm_disc_301777 = _helper(STORM_DISC, 'Storm Disc', SHIPPED_LIGHTNING_DISC_DISPLAY)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _must_land_bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, icon: int,
                   visual: int = 0):
    """A bar that must land (s7 #28 A, rule 83): InterruptFlags 0 and PreventionType 0, so neither a kick nor a
    silence stops it; DefenseType 0 (no haste shortens it against its registry timing); no effect of its own (the
    script and the registry land the mechanic at its end); his swing clock is left alone
    (DO_NOT_RESET_COMBAT_TIMERS)."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=0, **_RAW_BAR)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _look_aura(spell_id: int, name: str, visual: int, notes: str, *, icon: int, stacks: int = 0,
               buff_text: str = ''):
    """A lasting look: a DUMMY aura on the caster carrying a SpellVisual (its State kit), no effect, not dispellable;
    hidden unless `buff_text` (then shown with it); `stacks` sets CumulativeAura (the client's counter)."""
    more = dict(SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if stacks:
        more['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | (0 if buff_text else ATTR0_DO_NOT_DISPLAY), cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(buff_text, buff_text, instant=True, **more),
    )


# --- PY1 Thunder on the Third Strike ---------------------------------------------------------------------------------

gathering_storm_219620 = _look_aura(
    SPELL_GATHERING_STORM, 'Gathering Storm', PY_STORM_STACK,
    f'{_D4}, PY1: a stack on him at every swing, landed or thrown as a Lightning Bolt (the script\'s swing clock, '
    'F37); the third swing clears it and starts a Thunderstorm. V: PY_STORM_STACK, SV 90800 (a cyan hand glow: no '
    'weapon crackle exists). Not dispellable or purgeable.',
    icon=_ICON_LIGHTNING_SHIELD, stacks=SWINGS_PER_STORM,
    buff_text='The storm answers his weapon. On the third swing, it breaks.')

gathering_storm_orbs_219621 = _look_aura(
    SPELL_GATHERING_STORM_ORBS, 'Gathering Storm', PY_STORM_ORBS,
    f'{_D4}, PY1: the second tier of the look, from the second stack until the storm breaks (V: PY_STORM_ORBS, '
    'Lightning Shield\'s orbs SV 37). Look only, not shown.',
    icon=_ICON_LIGHTNING_SHIELD)

thunderstorm_219622 = resolve_copy(
    SPELL_THUNDERSTORM, 'Thunderstorm', School.NATURE, 'Lightning strikes from the storm.',
    f'{_D4}, PY1: a 5 yd circle, 2 s of warning, in both worlds (registry tag 680, phase 3: the storm falls in the '
    'dream too): every third swing a storm drops 6 (heroic 5 + N on storm N, no cap) one each 0.5 s within 20 yd of '
    'him on floor (s7 #21 A), 2 of them at players\' feet (the tank included); while a Lightning Rod stands, the '
    'next 3 storms pour every circle onto it. Heroic: as many again in the dream only (tag 681). 20% (heroic 50%) of '
    'the reference row, the tank row on the tank, and Weakened. A copy of the resolve spell (Nature). Also the hard '
    'mode\'s storm echo (PythasLogic.h kStormEcho, D9H).',
    icon=_ICON_CHAIN_LIGHTNING)

charged_ground_219623 = resolve_copy(
    SPELL_CHARGED_GROUND, 'Charged Ground', School.NATURE, 'The ground crackles with the storm.',
    f'{_D4}, PY1 heroic: every landed circle leaves 5 s of charged ground in its world, 5 yd, ticking each second: 20% '
    'of the reference row, the tank row on the tank, no Weakened (tag 682). A copy of the resolve spell (Nature).',
    icon=_ICON_CHAIN_LIGHTNING)

storm_strike_look_219624 = self_visual(
    SPELL_STORM_STRIKE_LOOK, 'Thunderstorm', PY_STRIKE,
    f'{_D4}, PY1 / PY3: the strike at a circle\'s landing, cast by its disc 301777, and the overload\'s burst on the '
    'rod anchor 301775 (V: PY_STRIKE, SV 90702, Zul\'Farrak\'s call lightning). Look only.',
    icon=_ICON_CHAIN_LIGHTNING, school=School.NATURE)

the_storm_never_ends_219634 = spell(
    id=SPELL_THE_STORM_NEVER_ENDS, name='The Storm Never Ends', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=HASTE_PCT_PER_STORM,
                    die_sides=0, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_RAGE,
    notes=f'{_D4}, PY1 heroic: a stack after every storm, no cap (the client counts to 255; a 2 s swing reaches storm '
          '25 near 110 s): each stack is +5% attack speed (SPELL_AURA_MOD_MELEE_HASTE, amount 5 x stacks: his '
          'attack time is divided by 1 + 5% x stacks). His weapon is the storm\'s clock, so this is the enrage. Not '
          'purgeable; gone on his reset, evade or death.',
    raw_overrides=kit_raw('Attack speed increased by $s1% per application.',
                          'Attack speed increased by $s1% per application. The storm only speeds up.', instant=True,
                          CumulativeAura=HASTE_STACK_CEILING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- PY2 Thunderclap and heroic Storm Leap ---------------------------------------------------------------------------

thunderclap_219625 = _must_land_bar(
    SPELL_THUNDERCLAP, 'Thunderclap', School.NATURE, CLAP_WINDUP_MS, 'Raises his weapon to bring down the thunder.',
    f'{_D4}, PY2: a copy of 8147 (rule 84) as a 2 s wind-up: he stands still (it is not a swing), then claps 10 yd '
    'round him (219626, the registry\'s RunOut measured from him, tag 683, awake only). Normal every 20 s from 10 s; '
    'heroic after each Storm Leap, at 10 s and every 30 s. Not kickable (s7 #28 A). SV 145 (PY_CLAP: the raised '
    'weapon, the ring at the clap).',
    icon=_ICON_THUNDERCLAP, visual=PY_CLAP)

thunderclap_hit_219626 = resolve_copy(
    SPELL_THUNDERCLAP_HIT, 'Thunderclap', School.NATURE, 'The thunder strikes those close to him.',
    f'{_D4}, PY2: 10 yd round him at the end of the wind-up: 30% (heroic 60%) of the reference row, the tank row on '
    'the tank, Weakened, and the slow 219627 as its rider. Awake players only (rule 78). A copy of the resolve spell '
    '(Nature).',
    icon=_ICON_THUNDERCLAP)

thunderclap_slow_219627 = spell(
    id=SPELL_THUNDERCLAP_SLOW, name='Thunderclap', school=School.NATURE, dispel=_DISPEL_MAGIC,
    mechanic=MECHANIC_SNARE, attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=CLAP_SLOW_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
               base_points=-(CLAP_SLOW_MOVE_PCT + 1), die_sides=1, mechanic=MECHANIC_SNARE,
               implicit_target_a=TARGET_UNIT_TARGET_ANY),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE,
               base_points=-(CLAP_SLOW_ATTACK_PCT + 1), die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY),
    ],
    spell_icon_id=_ICON_THUNDERCLAP,
    notes=f'{_D4}, PY2: the clap\'s rider on every player it hits: the stock slow of 8147 (-40% movement, -43% attack '
          'speed) for 6 s. Magic: a dispel is the reward (s7 #28 A, the descriptor\'s dispel list, priority 1). '
          'V: SV 145\'s Slow_Impact_Base State (PY_CLAP).',
    raw_overrides=kit_raw('Movement slowed by $s1% and attack speed by $s2%. Lasts $d.',
                          'Movement slowed by $s1%. Attack speed slowed by $s2%.', instant=True,
                          SpellVisualID_1=PY_CLAP, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

storm_leap_219636 = _must_land_bar(
    SPELL_STORM_LEAP, 'Storm Leap', School.NATURE, LEAP_BAR_MS, 'Crouches to leap at the farthest enemy.',
    f'{_D4}, PY2 heroic: the 1.5 s bar of the Storm Leap\'s Bait (tag 684: the farthest awake player; everyone else '
    'within 30 yd of him): at its end he leaps to them, and the Thunderclap\'s 2 s wind-up starts where he lands. At '
    '10 s and every 30 s. Not kickable.',
    icon=_ICON_CHARGE)

storm_leap_land_219637 = self_visual(
    SPELL_STORM_LEAP_LAND, 'Storm Leap', PY_LEAP,
    f'{_D4}, PY2 heroic: the dust of his landing (V: PY_LEAP, SV 12500), cast on himself. Look only.',
    icon=_ICON_CHARGE, school=School.NATURE)

# --- PY3 Druid's Slumber and the Lightning Rod -----------------------------------------------------------------------

druids_slumber_219628 = _must_land_bar(
    SPELL_DRUIDS_SLUMBER, "Druid's Slumber", School.SHADOW, SLUMBER_CAST_MS, 'Opens a door into the dream.',
    f'{_D4}, PY3: a copy of 8040 (rule 84) that sleeps nobody: the 2.5 s bar with his emote and yell (lines 1 and 2); '
    'at its end the Dream Portal opens 15 yd from him (the kit\'s DreamFight, FangLordDream.h: 1 place, from 15 s '
    'every 30 s, open 10 s, a dream up to 12 s), and the storm cloud with the Lightning Rod lies 20-25 yd from him in '
    'the dream. Never interruptible (rule 83, ruling 14): InterruptFlags 0, PreventionType 0, Shadow (the stock '
    'school). SV 87 (DW_CAST: cast hands only, never a State on him).',
    icon=_ICON_SLUMBER, visual=DW_CAST)

plant_the_rod_219630 = spell(
    id=SPELL_PLANT_THE_ROD, name='Plant the Rod', school=School.NATURE, dispel=0, mechanic=0, attributes=0,
    cast_time_ms=ROD_USE_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.TRIGGER_SPELL, trigger_spell=SPELL_ROD_PLANTED,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_EARTHBIND,
    notes=f'{_D4}, PY3 (ruling 37): a dreaming human\'s 1 s use of the Lightning Rod in the dream (GO 301549, '
          'go_wc_dwell_object, a DungeonKit::JobObjectAI armed by the fight\'s ObjectJobs, made a dream job by '
          'FangLordDream.h DreamJob): cast on themselves, not triggered, the bar shows; moving or an interrupt breaks '
          'it, damage never pushes it back (InterruptFlags 13). Finished, it triggers the marker 219631; the job\'s '
          'poll finds it within 8 yd of the rod, the planter wakes clean and the rod stands in the waking world for '
          'the next 3 storms. Dreaming bots hold a 1 s Soak at the rod instead (tag 687). The Dire Maul kit\'s Forge '
          'the Chain 217225 is the pattern.',
    raw_overrides=kit_raw('Plant the Lightning Rod beneath the storm.', InterruptFlags=_INTERRUPT_MOVE_INTERRUPT,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

rod_planted_219631 = spell(
    id=SPELL_ROD_PLANTED, name='Rod Planted', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=ROD_MARKER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_EARTHBIND,
    notes=f'{_D4}, PY3: the hidden 2 s DUMMY marker a finished Plant the Rod 219630 leaves on the player. '
          'DungeonKit::ObjectJobs polls it every 250 ms on the rod\'s users and removes it when it counts the job. No '
          'effect, not shown.',
    raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

storm_cloud_219632 = _look_aura(
    SPELL_STORM_CLOUD, 'Storm Cloud', PY_CLOUD,
    f'{_D4}, PY3: the storm hanging over the rod in the dream, on the cloud\'s stalker 301776 in phase 2 (V: PY_CLOUD, '
    'LightningStorm_Cloud_State SV 8999, 16 x 16 x 15 yd). Look only.',
    icon=_ICON_CHAIN_LIGHTNING)

rod_charge_219633 = _look_aura(
    SPELL_ROD_CHARGE, 'Lightning Rod', PY_STORM_ORBS,
    f'{_D4}, PY3: the planted rod\'s charge, Lightning Shield\'s orbs (SV 37) on its anchor 301775 at the rod\'s foot '
    'in the waking world while it swallows its 3 storms. Look only.',
    icon=_ICON_EARTHBIND)

rod_overload_219635 = resolve_copy(
    SPELL_ROD_OVERLOAD, 'Rod Overload', School.NATURE, 'The Lightning Rod bursts.',
    f'{_D4}, PY3 heroic: after the rod has swallowed its third storm it overloads: a 15 yd circle on it, 3 s of '
    'warning, never landing within 3 s of the Eye of the Storm (either side): 60% of the reference row, the tank row '
    'on the tank, and Weakened (tag 686, awake only: the rod stands in the waking world). A copy of the resolve spell '
    '(Nature).',
    icon=_ICON_EARTHBIND)

# --- PY4 heroic Eye of the Storm -------------------------------------------------------------------------------------

eye_of_the_storm_219638 = _must_land_bar(
    SPELL_EYE_OF_THE_STORM, 'Eye of the Storm', School.NATURE, EYE_CAST_MS, 'Spins his weapon. Only his feet are safe.',
    f'{_D4}, PY4 heroic: a 2.5 s spin (his emote state 382, the whirl; V\'s pick, SV 8377 the alternate), at 25 s and '
    'every 30 s, delayed when it would land within 3 s of a rod overload: then 6-25 yd round him (219639). Not '
    'kickable.',
    icon=_ICON_WHIRLWIND)

eye_hit_219639 = resolve_copy(
    SPELL_EYE_HIT, 'Eye of the Storm', School.NATURE, 'The storm tears at everything around him.',
    f'{_D4}, PY4 heroic: a donut from 6 to 25 yd round him at the end of the spin (drawn at ratio 0.20, VR flag 12): '
    '60% of the reference row, the tank row on the tank, and Weakened (tag 685, awake only). A copy of the resolve '
    'spell (Nature).',
    icon=_ICON_WHIRLWIND)

# --- PY5 Lightning Bolt (the thrown swing) ---------------------------------------------------------------------------

lightning_bolt_219629 = spell(
    id=SPELL_LIGHTNING_BOLT, name='Lightning Bolt', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=BOLT_RANGE_YD, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_LIGHTNING_BOLT,
    notes=f'{_D4}, PY5: a copy of 9532 (rule 84) thrown in place of a swing when nobody is in his reach: instant, '
          'triggered, at his victim, for a swing\'s damage (the script\'s CalculateDamage of his main hand). It still '
          'counts on the storm\'s clock, so kiting him does not stop the storm. The healer\'s to cover. '
          'IGNORE_CASTER_MODIFIERS (the amount is exact); SV 173 (PY_BOLT) at 9532\'s missile speed.',
    raw_overrides=kit_raw('Hurls a bolt of lightning at an enemy.', instant=True, SpellVisualID_1=PY_BOLT,
                          Speed=BOLT_SPEED, AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)
