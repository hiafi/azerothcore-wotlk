"""
Stormwind Stockade build WP-D1: Targorr the Dread (1696), "Death Row", normal and heroic
(.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md s3.5 D1 digest, s3.6; build spec
docs/dungeons/stormwind-stockade-rework.md "Targorr the Dread", TG1-TG6). WP-D1 owns this file: its spells sit in
kSpellsTargorr 216580-216639 (modules/mod-dungeon-bosses src/Stockade/StockadeRework.h); TargorrLogic.h names the same
ids. The Execution's spells (216582-216587, 216591) are the shared hostage trick's (HostageTrickExecution.cpp): the hard
mode's Headsman (D6H) casts the same ones.

- 1696 Targorr the Dread: boss_targorr_rework, bound by WP-S0 (boss_columns: SmartAI off, the S0 rev drops rows 0-2;
  HealthModifier 56.84 = 37,003 on the level 24 warrior base 651, s3.6 x2.0; heroic 375,000 is WP-H's override; stun
  immunity 1972 in place of the stock -93; INSTANCE_BIND with both assist flags; detection 12). DamageModifier stays the
  stock 1.7 (TG6). Dual Wield 674 and Enrage 8599 are cast by the script (stock rows 0-1); Thrash 3417 stays on his
  creature_template_addon (s7 #30 a).
- No new creatures: his hostages are WP-S0's Captured Stockade Guard 301520 (trio 0) and the wall's Chain Anchor 301536.

Spells. His hits are a percent of the reference row (the tank row on the tank): the lanes through the registry (a
resolve copy), the heroic shatter through the kit's spell_dungeon_refflat_damage. Every damage spell ignores caster
modifiers (rule 2). The kick table (s3.5): the Execution channel is his only Shadow spell and his only kickable one;
the Chop's bar must land.

  216580  Executioner's Chop      TG1 the 2 s bar (Physical, InterruptFlags 0)
  216581  Executioner's Chop      TG1 / TG4 the lane's hit: 40% / 60% and Weakened (resolve copy, Physical)
  216582  Headsman's Guard        TG2 the absorb on him (script amount: 740, heroic 2% + 0.5% a round), SV 8024
  216583  Headsman's Guard        TG2 the raise (SV 345, a one-shot)
  216584  Execution               TG3 the 5 s Shadow self channel: a kick or silence once the shield is down
  216585  Execution               TG3 the blow on the victim at the channel's end (SV 121)
  216586  Staggered               TG3 3 s on him after a kick (DUMMY: the stun is SetControlled), SV 6859
  216587  Staggered               TG3 the knockdown shake (SV 522)
  216588  Blood on the Axe        TG3 +15% damage done a stack (cap 3 by script; heroic none)
  216589  Dragged to the Block    TG3 heroic: the grip's chain look (SV 10906)
  216590  Dragged to the Block    TG3 heroic: 2 s stun on the gripped player
  216591  On the Block            TG3 the victim's 5 s mark (a clock)
  216592  Shattered Guard         TG2 heroic: 15% to every player at the break
  216593  Shattered Guard         TG2 heroic: the Ground Slam ring on him (SV 8083)
  216594-216639 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_REDIRECTION, ATTR1_NO_REFLECTION, ATTR1_NO_THREAT, ATTR2_CANT_CRIT
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT, ATTR3_ALWAYS_HIT
from lib.dsl.registry import creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    HEALTH_MODIFIER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
    timer_aura,
)
from ._visuals import (
    TG_BLOOD_AXE,
    TG_CHOP_IMPACT,
    TG_EXECUTION_CHANNEL,
    TG_EXECUTION_KILL,
    TG_GRIP,
    TG_SHATTER_PULSE,
    TG_SHIELD,
    TG_SHIELD_START,
    TG_STAGGER,
    TG_STAGGER_SHAKE,
)

TARGORR = 1696

targorr_1696 = creature_template_columns(TARGORR, **boss_columns('boss_targorr_rework', HEALTH_MODIFIER[TARGORR]))

_D1 = 'Stormwind Stockade build WP-D1 (Targorr the Dread)'

# The spell ids (TargorrLogic.h TargorrSpells: kSpellsTargorr.first + n).
CHOP_CAST = 216580
CHOP_HIT = 216581
HEADSMANS_GUARD = 216582
GUARD_RAISE = 216583
EXECUTION = 216584
EXECUTION_KILL = 216585
STAGGERED = 216586
STAGGER_SHAKE = 216587
BLOOD_ON_THE_AXE = 216588
DRAGGED_GRIP = 216589
DRAGGED_STUN = 216590
ON_THE_BLOCK = 216591
SHATTER = 216592
SHATTER_LOOK = 216593

# TargorrLogic.h Tune: kChopCastMs, kChannelMs, kStaggerMs, kGripStunMs, kShatterPct (hundredths), kBloodPctPerStack,
# kBloodTechnicalCeiling. The shield's duration covers the run's timeout, the channel's give-up and the channel itself
# (the script removes it at every end).
CHOP_CAST_MS = 2000
CHANNEL_MS = 5000
STAGGER_MS = 3000
GRIP_STUN_MS = 2000
SHATTER_HUNDREDTHS = 1500
BLOOD_PCT_PER_STACK = 15
BLOOD_STACK_LIMIT = 255
SHIELD_MS = 4000 + 3000 + CHANNEL_MS

_ATTR1_IS_SELF_CHANNELED = 0x00000040       # SPELL_ATTR1_IS_SELF_CHANNELED (Evocation 12051; Timmy's Patty Cake)
_CHANNEL_INTERRUPT_KICK = 0x08              # CHANNEL_INTERRUPT_FLAG_INTERRUPT: a kick stops the channel
_INTERRUPT_KICK = 0x08                      # SPELL_INTERRUPT_FLAG_INTERRUPT (the bots' kick check reads this too)
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCHOOL_MASK_ALL = 127
_DEFENSE_MAGIC = 1
_REFFLAT = 'spell_dungeon_refflat_damage'
_SCRIPT_AMOUNT = f'{_D1}: the amount is set by the script (CastCustomSpell base point 0)'
_SCRIPT_REFFLAT = f'{_D1}: a percent of the reference row (the kit\'s spell_dungeon_refflat_damage, hundredths)'
_SCRIPT_PCT = f'{_D1}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID).
_ICON_EXECUTE = 1648            # Execute 5308
_ICON_SHIELD_WALL = 281         # Shield Wall 871
_ICON_REND = 245                # Rend 772 (the blood)
_ICON_HAMMER_OF_JUSTICE = 302   # Hammer of Justice 13005 (a stun)
_ICON_GROUND_SLAM = 2144        # Ground Slam 33525
_ICON_MORTAL_STRIKE = 564       # Mortal Strike 16856

# --- TG1 Executioner's Chop ------------------------------------------------------------------------------------------

chop_cast_216580 = cast_bar(
    CHOP_CAST, 'Executioner\'s Chop', CHOP_CAST_MS, 'Raises both axes over a lane of the floor.',
    f'{_D1}, TG1: the 2 s bar at 8 s, then every 12 s (8 s after TG5), held while an Execution runs. He turns to a '
    'random player (the tank included) and says emote line 1; the registry lane registered with it (5 x 20 from him '
    'through that player\'s spot at the bar\'s start, clipped to the room) owns the hit (216581). Physical and not '
    'interruptible (InterruptFlags 0, PreventionType 0): it must land, and it never shares the Execution\'s Shadow '
    'school (the kick lockout, rule 26). No look on the bar (SV 250\'s impact would burst on him at the bar\'s end).',
    icon=_ICON_EXECUTE, school=School.NORMAL,
)

chop_hit_216581 = resolve_copy(
    CHOP_HIT, 'Executioner\'s Chop', School.NORMAL, 'Cut down by the executioner\'s axes.',
    f'{_D1}, TG1 / TG4: the lane\'s hit on every player in it, the tank included (its own row): 40% (heroic 60%) of '
    'the reference row plus Weakened, through the registry Line. Heroic TG4: three chained lanes inside each Execution '
    'channel, 1.5 s apart, the same hit. Copy of the resolve spell 205001 (Physical). Execute 7160\'s impact (V '
    'TG_CHOP_IMPACT, SV 250: the cast anim 57 and a chest BloodyExplosion) on every player hit.',
    icon=_ICON_EXECUTE, visual=TG_CHOP_IMPACT,
)

# --- TG2 Headsman's Guard ---------------------------------------------------------------------------------------------

headsmans_guard_216582 = spell(
    id=HEADSMANS_GUARD, name='Headsman\'s Guard', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=SHIELD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, base_points=0, die_sides=1,
                    misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_AMOUNT)],
    spell_icon_id=_ICON_SHIELD_WALL,
    notes=f'{_D1}, TG2: raised as each Execution\'s channel starts (emote line 3), an absorb of every school whose '
          'amount the script sets: a flat 740 (user ruling 2026-12-06, the spec\'s number), heroic 2% plus 0.5% per '
          'earlier Execution, no cap (7,500, 9,375, 11,250 ... at 375,000); the hard mode\'s Headsman a flat 5,000. '
          'While it holds the script makes him immune to kicks, the interrupt and the silence mechanics (item procs '
          'too, SG G9; spell_stockade_headsmans_guard drops the immunity with the aura), and the bots hold their kicks '
          '(HoldEntry::Interrupts on this aura). Removed at the channel\'s '
          'end, a kick, a stop or a reset. Heroic: its break pulses 216592. Not dispellable, NO_IMMUNITIES. The '
          'lasting Spell Shield State (V TG_SHIELD, SV 8024; SV 345 alone is a flash).',
    raw_overrides=kit_raw('Braced behind his guard.', 'Absorbs damage. The Execution cannot be interrupted while it '
                          'holds.', instant=True, SpellVisualID_1=TG_SHIELD, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# The aura's removal drops the trick's kick immunity in the same call (R-1-A m1): boss_targorr_rework.cpp.
scripted_by(headsmans_guard_216582, 'spell_stockade_headsmans_guard')

guard_raise_216583 = self_visual(
    GUARD_RAISE, 'Headsman\'s Guard', TG_SHIELD_START,
    f'{_D1}, TG2: the raise, a one-shot DefensiveStance impact on him (V TG_SHIELD_START, SV 345, Shield Wall 871\'s) '
    'beside the lasting shield (216582). Visual only.',
    icon=_ICON_SHIELD_WALL,
)

# --- TG3 Execution ---------------------------------------------------------------------------------------------------

execution_216584 = spell(
    id=EXECUTION, name='Execution', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=CHANNEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_EXECUTE,
    notes=f'{_D1}, TG3 (ruling 13: the interrupt check that saves a guard): the 5 s channel he starts in front of '
          'his victim (a chained guard, left to right; heroic a player on the block), behind Headsman\'s Guard. A self '
          'channel (SPELL_ATTR1_IS_SELF_CHANNELED, like Evocation 12051), not triggered, so the bar shows. Kickable '
          '(ChannelInterruptFlags 0x08; InterruptFlags 0x08 for the bots\' kick check) and silence-preventable '
          '(PreventionType 1) once the shield is down: a kick then staggers him 3 s and the victim lives. Shadow: '
          'his only Shadow spell, so a kick\'s school lockout touches nothing else of his (rule 26). The script owns '
          'the clock: at 5 s the victim dies (216585). The descriptor\'s interrupt list, priority 3. Bloodlust\'s '
          'red hands while it runs (V TG_EXECUTION_CHANNEL, SV 6682; SV 121 as a channel is WRONG).',
    raw_overrides=kit_raw('Executes the one on the block.', 'Executing.', CastingTimeIndex=1,
                          AttributesEx=_ATTR1_IS_SELF_CHANNELED | ATTR1_NO_THREAT,
                          ChannelInterruptFlags=_CHANNEL_INTERRUPT_KICK, InterruptFlags=_INTERRUPT_KICK,
                          PreventionType=_PREVENTION_SILENCE, SpellVisualID_1=TG_EXECUTION_CHANNEL),
)

execution_kill_216585 = spell(
    id=EXECUTION_KILL, name='Execution', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_EXECUTE,
    notes=f'{_D1}, TG3: the blow at the channel\'s end, cast by him (triggered) on his victim for the look (V '
          'TG_EXECUTION_KILL, SV 121: the blood burst); the script then kills a guard by DealDamage with skipCombat '
          '(rule 30: no player death, no failed encounter) and a player by the kit\'s lethal strike '
          '(DungeonKit::FinishLethalStrike: the heroic "dies if the channel completes").',
    raw_overrides=kit_raw('The axe falls.', instant=True, SpellVisualID_1=TG_EXECUTION_KILL,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

staggered_216586 = spell(
    id=STAGGERED, name='Staggered', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=STAGGER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_HAMMER_OF_JUSTICE,
    notes=f'{_D1}, TG3: a kick after the break staggers him 3 s (the trick casts it on him, triggered). A DUMMY aura '
          'for the look and the buff bar: the stun itself is Unit::SetControlled (rule 8: no stun-mechanic aura, so '
          'his immunity set 1972 never refuses it). StunSwirl over the head (V TG_STAGGER, SV 6859).',
    raw_overrides=kit_raw('Staggered.', 'Staggered by the interrupt.', instant=True, SpellVisualID_1=TG_STAGGER,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

stagger_shake_216587 = self_visual(
    STAGGER_SHAKE, 'Staggered', TG_STAGGER_SHAKE,
    f'{_D1}, TG3: the shake as the stagger lands (V TG_STAGGER_SHAKE, SV 522, Knockdown 5164\'s). Visual only.',
    icon=_ICON_HAMMER_OF_JUSTICE,
)

blood_on_the_axe_216588 = spell(
    id=BLOOD_ON_THE_AXE, name='Blood on the Axe', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=BLOOD_PCT_PER_STACK - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_REND,
    notes=f'{_D1}, TG3: every completed Execution (a guard or, on heroic, a player) adds a stack on him: +15% damage '
          'done a stack for the rest of the fight. The script caps it at 3 on normal (the three guards) and lets it '
          'grow on heroic up to the client\'s counter (CumulativeAura 255, rule 48: the technical ceiling, logged). '
          'Stacks set by DungeonKit::AddStacks and reasserted every second (rule 25). Not dispellable. The shipped red '
          'aura (V TG_BLOOD_AXE, SV 90554), apart from the Frenzy\'s tint.',
    raw_overrides=kit_raw('Each head taken drives him on.', 'Damage dealt increased by $s1%.', instant=True,
                          SpellVisualID_1=TG_BLOOD_AXE, CumulativeAura=BLOOD_STACK_LIMIT,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- TG3 heroic: a player on the block -------------------------------------------------------------------------------

dragged_grip_216589 = spell(
    id=DRAGGED_GRIP, name='Dragged to the Block', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_MORTAL_STRIKE,
    notes=f'{_D1}, TG3 heroic: when no guard is chained, a random player (the tank included) is dragged to the block '
          '(guard 1\'s spot, inside his room, rule 44): the jump is DungeonKit::JumpTo (the arc of Death Grip 49576\'s '
          'pull) and this is its look, cast by him on the player (V TG_GRIP, SV 10906: the Death Grip chain). Emote '
          'line 6. Visual only.',
    raw_overrides=kit_raw('Dragged to the block.', instant=True, SpellVisualID_1=TG_GRIP,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

dragged_stun_216590 = spell(
    id=DRAGGED_STUN, name='Dragged to the Block', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=GRIP_STUN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HAMMER_OF_JUSTICE,
    notes=f'{_D1}, TG3 heroic: the gripped player is stunned 2 s on the block; the shield and the channel follow (the '
          'channel follows the mark, On the Block 216591: running after the stun does not help). Not dispellable, '
          'NO_IMMUNITIES, mechanic none (rule 27); leaving the map drops it.',
    raw_overrides=kit_raw('On the block.', 'Stunned.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

on_the_block_216591 = timer_aura(
    ON_THE_BLOCK, 'On the Block', CHANNEL_MS, 'The axe is raised over you.',
    'The executioner\'s axe falls when this ends, unless he is interrupted.',
    f'{_D1}, TG3: the victim\'s mark for the channel\'s 5 s (the clock: the warning of the heroic player\'s kill, SP '
    '"a 5 sec warning"), cast by the executioner (triggered) as the channel starts, removed by a kick, a stop or the '
    'blow. A DUMMY debuff with a clock, NO_IMMUNITIES, not dispellable (rule 27).',
    icon=_ICON_EXECUTE,
)

# --- TG2 heroic: the shatter -----------------------------------------------------------------------------------------

shatter_216592 = spell(
    id=SHATTER, name='Shattered Guard', school=School.ARCANE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=SHATTER_HUNDREDTHS - 1, die_sides=1,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_GROUND_SLAM,
    notes=f'{_D1}, TG2 heroic: the shield\'s break pulses 15% of the reference row (the tank row on the tank) to every '
          'player on his threat list (the script casts it on each, triggered): unavoidable healer work, no Weakened '
          '(the heroic\'s group damage floor). The kit\'s spell_dungeon_refflat_damage (1500 hundredths; heroic in '
          'EffectMiscValueB, 0 = as normal). Arcane: not Shadow (the kick lockout, rule 26) and not Physical (armor). '
          'No look on the hit (216593 is the ring on him).',
    raw_overrides=kit_raw('The shattered guard tears at everyone.', instant=True, DefenseType=_DEFENSE_MAGIC,
                          AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                          AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, InterruptFlags=0, PreventionType=0),
)
scripted_by(shatter_216592, _REFFLAT)

shatter_look_216593 = self_visual(
    SHATTER_LOOK, 'Shattered Guard', TG_SHATTER_PULSE,
    f'{_D1}, TG2 heroic: the Ground Slam ring on him as the shield breaks (V TG_SHATTER_PULSE, SV 8083). Visual only.',
    icon=_ICON_GROUND_SLAM,
)
